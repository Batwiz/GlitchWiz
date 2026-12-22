#include "Audio/GlitchVoice.h"

#include <algorithm>
#include <cmath>

namespace glitchwiz
{

namespace
{
constexpr double kTwoPi = 6.28318530717958647692;
}

void GlitchVoice::start(const TriggerParams& params, double hostSampleRate, double fileSampleRate) noexcept
{
    active_ = true;
    releasing_ = false;
    sustained_ = false;
    midiNote_ = params.midiNote;
    velocity_ = std::clamp(params.velocity, 0.01f, 1.0f);
    pan_ = std::clamp(params.pan + params.slice.pan, -1.0f, 1.0f);
    const float sliceGainLin = std::pow(10.0f, params.slice.gainDb / 20.0f);
    gain_ = params.gain * sliceGainLin;

    currentSlice_ = params.slice;
    keySeq_ = params.keySequence;
    useKeySeq_ = params.useKeySequence && params.keySequence.length > 0;
    keySeqPos_ = 0;

    speed_ = params.speedOverride;
    speedMode_ = params.speedMode;
    glitchMode_ = params.glitchMode;
    repeatMode_ = params.repeatMode;
    totalRepeats_ = std::max(1, params.repeatCount);
    repeatIndex_ = 0;

    hostSampleRate_ = std::max(8000.0, hostSampleRate);
    fileSampleRate_ = std::max(8000.0, fileSampleRate);
    timeStretch_ = std::clamp(static_cast<double>(params.timeStretch), 0.25, 4.0);
    stutterAmount_ = std::clamp(params.stutterAmount, 0.0f, 1.0f);
    grainSizeSamples_ = std::max(128.0, (params.grainSizeMs * 0.001) * fileSampleRate_);
    grainPhase_ = 0.0;
    scratchPhase_ = 0.0;
    rng_.reseed(params.seed ^ static_cast<uint64_t>(params.midiNote + 13));

    const float totalPitch = params.pitchSemitones + params.slice.pitchSemitones + (useKeySeq_ ? params.keySequence.pitchOffset : 0.0f);
    const double pitchRatio = std::pow(2.0, static_cast<double>(totalPitch) / 12.0);
    const double spdRatio = playbackSpeedToRatio(speed_) * playbackSpeedToRatio(currentSlice_.speed);
    playRate_ = (fileSampleRate_ / hostSampleRate_) * pitchRatio * std::clamp(spdRatio, 0.0625, 4.0);

    reversed_ = currentSlice_.reverse || speedMode_ == SpeedMode::Reverse ||
                glitchMode_ == GlitchMode::Reverse || glitchMode_ == GlitchMode::ReverseLoop;

    const int64_t len = std::max<int64_t>(64, currentSlice_.endSample - currentSlice_.startSample);
    readPos_ = reversed_ ? static_cast<double>(currentSlice_.endSample - 1)
                         : static_cast<double>(currentSlice_.startSample);

    elapsedSamples_ = 0;
    repeatElapsed_ = 0;

    const double baseStep = std::max(256.0, params.stepDurationSamples);
    double repDiv = static_cast<double>(totalRepeats_);
    if (repeatMode_ == RepeatMode::Triplets) repDiv *= 1.5;
    repeatLenSamples_ = std::max<int64_t>(128, static_cast<int64_t>(baseStep / repDiv));

    const double maxDur = std::max(static_cast<double>(len) / std::max(0.1, playRate_), baseStep);
    gateSamples_ = std::max<int64_t>(256, static_cast<int64_t>(maxDur * std::clamp(params.gateLength, 0.05f, 1.0f) * timeStretch_));

    // Smooth zero-click fade in / out envelopes
    const double fadeInSec = std::max(0.002, params.slice.fadeInMs * 0.001);
    const double fadeOutSec = std::max(0.004, params.slice.fadeOutMs * 0.001);
    attackRate_ = static_cast<float>(1.0 / std::max(8.0, fadeInSec * hostSampleRate_));
    releaseRate_ = static_cast<float>(1.0 / std::max(16.0, fadeOutSec * hostSampleRate_));
    env_ = 0.0f;
}

void GlitchVoice::release(bool immediate) noexcept
{
    releasing_ = true;
    sustained_ = false;
    if (immediate)
        releaseRate_ = static_cast<float>(1.0 / std::max(16.0, 0.003 * hostSampleRate_));
}

double GlitchVoice::getNormalizedPlayhead(int64_t totalSamples) const noexcept
{
    if (!active_ || totalSamples <= 1) return -1.0;
    return std::clamp(readPos_ / static_cast<double>(totalSamples - 1), 0.0, 1.0);
}

float GlitchVoice::readInterpolated(const float* data, int64_t totalSamples, double pos) const noexcept
{
    if (!data || totalSamples <= 1) return 0.0f;
    const double clamped = std::clamp(pos, 0.0, static_cast<double>(totalSamples - 2));
    const int64_t i0 = static_cast<int64_t>(clamped);
    const float frac = static_cast<float>(clamped - static_cast<double>(i0));
    return data[i0] + (data[i0 + 1] - data[i0]) * frac;
}

void GlitchVoice::renderSample(const float* sampleL,
                               const float* sampleR,
                               int64_t totalSamples,
                               const std::vector<SliceInfo>& allSlices,
                               float& outL,
                               float& outR) noexcept
{
    if (!active_ || totalSamples <= 1 || !sampleL)
    {
        active_ = false;
        return;
    }

    const int64_t sStart = std::clamp<int64_t>(currentSlice_.startSample, 0, totalSamples - 2);
    const int64_t sEnd = std::clamp<int64_t>(currentSlice_.endSample, sStart + 16, totalSamples - 1);
    const double sLen = static_cast<double>(sEnd - sStart);

    // Handle repeat / stutter retriggering
    if (totalRepeats_ > 1 || glitchMode_ == GlitchMode::BufferRepeat || glitchMode_ == GlitchMode::Stutter || glitchMode_ == GlitchMode::Retrigger)
    {
        int64_t curRepLen = repeatLenSamples_;
        if (repeatMode_ == RepeatMode::SwingRepeat && (repeatIndex_ % 2 == 1))
            curRepLen = std::max<int64_t>(96, static_cast<int64_t>(curRepLen * 0.72));
        else if (repeatMode_ == RepeatMode::MachineGun)
            curRepLen = std::max<int64_t>(96, static_cast<int64_t>(repeatLenSamples_ * 0.65));

        if (repeatElapsed_ >= curRepLen)
        {
            repeatElapsed_ = 0;
            ++repeatIndex_;

            // If playing a MIDI key sequence, step through the key's unique slice chain!
            if (useKeySeq_ && !allSlices.empty() && keySeq_.length > 0)
            {
                keySeqPos_ = (keySeqPos_ + 1) % keySeq_.length;
                const int nextIdx = std::clamp(keySeq_.slices[static_cast<size_t>(keySeqPos_)], 0, static_cast<int>(allSlices.size()) - 1);
                currentSlice_ = allSlices[static_cast<size_t>(nextIdx)];
            }
            else if (glitchMode_ == GlitchMode::RandomJump && !allSlices.empty())
            {
                const int nextIdx = rng_.rangeInt(0, static_cast<int>(allSlices.size()) - 1);
                currentSlice_ = allSlices[static_cast<size_t>(nextIdx)];
            }
            else if (glitchMode_ == GlitchMode::Shuffle && !allSlices.empty())
            {
                const int nextIdx = (currentSlice_.index + 3) % static_cast<int>(allSlices.size());
                currentSlice_ = allSlices[static_cast<size_t>(nextIdx)];
            }
            else if (glitchMode_ == GlitchMode::BeatSkip)
            {
                readPos_ += sLen * 0.33;
            }

            if (glitchMode_ == GlitchMode::ReverseLoop)
                reversed_ = !reversed_;

            readPos_ = reversed_ ? static_cast<double>(currentSlice_.endSample - 1)
                                 : static_cast<double>(currentSlice_.startSample);

            if (totalRepeats_ > 1 && repeatIndex_ >= totalRepeats_ && !useKeySeq_)
                releasing_ = true;
        }
    }

    // Dynamic rate modulation for Glitch & Speed Modes
    double instRate = playRate_;
    const double progress = std::clamp(static_cast<double>(elapsedSamples_) / std::max(1.0, static_cast<double>(gateSamples_)), 0.0, 1.0);

    if (speedMode_ == SpeedMode::TapeSlow || glitchMode_ == GlitchMode::TapeStop)
        instRate *= std::max(0.02, 1.0 - progress * 0.96);
    else if (glitchMode_ == GlitchMode::VinylStop)
        instRate *= std::max(0.0, std::pow(1.0 - progress, 2.2));
    else if (speedMode_ == SpeedMode::TapeSpeedUp)
        instRate *= (0.45 + progress * 1.45);
    else if (glitchMode_ == GlitchMode::Scratch)
    {
        scratchPhase_ += (kTwoPi * 7.5) / hostSampleRate_;
        instRate *= std::sin(scratchPhase_) * 1.85;
    }
    else if (glitchMode_ == GlitchMode::Freeze)
    {
        instRate *= 0.0;
    }

    // Granular windowing for Freeze / Granular / MicroLoop
    float grainEnv = 1.0f;
    if (speedMode_ == SpeedMode::GranularStretch || speedMode_ == SpeedMode::TimeStretch ||
        glitchMode_ == GlitchMode::Granular || glitchMode_ == GlitchMode::Freeze || glitchMode_ == GlitchMode::MicroLoop)
    {
        const double gLen = (glitchMode_ == GlitchMode::MicroLoop) ? std::max(128.0, grainSizeSamples_ * 0.5) : grainSizeSamples_;
        grainPhase_ += 1.0;
        const double gNorm = std::fmod(grainPhase_, gLen) / gLen;
        grainEnv = static_cast<float>(0.5 - 0.5 * std::cos(kTwoPi * gNorm));
        if (grainPhase_ >= gLen)
        {
            grainPhase_ = 0.0;
            const double targetOffset = (glitchMode_ == GlitchMode::Freeze)
                                            ? (sLen * 0.25)
                                            : std::fmod(elapsedSamples_ * playRate_ / timeStretch_, std::max(1.0, sLen));
            readPos_ = static_cast<double>(sStart) + targetOffset;
        }
    }

    // Sample lookup with linear interpolation
    const float rawL = readInterpolated(sampleL, totalSamples, readPos_);
    const float rawR = sampleR ? readInterpolated(sampleR, totalSamples, readPos_) : rawL;

    // Advance read position
    readPos_ += reversed_ ? -instRate : instRate;
    if (readPos_ < static_cast<double>(sStart) || readPos_ >= static_cast<double>(sEnd))
    {
        if (useKeySeq_ && !allSlices.empty() && keySeqPos_ + 1 < keySeq_.length)
        {
            ++keySeqPos_;
            const int nextIdx = std::clamp(keySeq_.slices[static_cast<size_t>(keySeqPos_)], 0, static_cast<int>(allSlices.size()) - 1);
            currentSlice_ = allSlices[static_cast<size_t>(nextIdx)];
            readPos_ = reversed_ ? static_cast<double>(currentSlice_.endSample - 1)
                                 : static_cast<double>(currentSlice_.startSample);
        }
        else if (glitchMode_ == GlitchMode::ReverseLoop || glitchMode_ == GlitchMode::MicroLoop || glitchMode_ == GlitchMode::BufferRepeat)
        {
            readPos_ = reversed_ ? static_cast<double>(sEnd - 1) : static_cast<double>(sStart);
        }
        else
        {
            releasing_ = true;
            readPos_ = std::clamp(readPos_, static_cast<double>(sStart), static_cast<double>(sEnd - 1));
        }
    }

    // Zero-click envelope
    if (!releasing_)
        env_ = std::min(1.0f, env_ + attackRate_);
    else
    {
        env_ -= releaseRate_;
        if (env_ <= 0.0f)
        {
            env_ = 0.0f;
            active_ = false;
            return;
        }
    }

    // Optional stutter amplitude gate
    float stutterGate = 1.0f;
    if (stutterAmount_ > 0.05f)
    {
        const double stFreq = 12.0 + stutterAmount_ * 34.0;
        const double ph = std::fmod(elapsedSamples_ * stFreq / hostSampleRate_, 1.0);
        stutterGate = (ph < (1.0 - stutterAmount_ * 0.55)) ? 1.0f : 0.08f;
    }

    const float amp = env_ * grainEnv * stutterGate * velocity_ * gain_;
    const float panAngle = (pan_ + 1.0f) * 0.25f * 3.14159265f; // constant-power pan
    outL += rawL * amp * std::cos(panAngle) * 1.414f;
    outR += rawR * amp * std::sin(panAngle) * 1.414f;

    ++elapsedSamples_;
    ++repeatElapsed_;
    if (elapsedSamples_ >= gateSamples_ && !sustained_)
        releasing_ = true;
}

} // namespace glitchwiz
