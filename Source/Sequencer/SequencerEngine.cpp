#include "Sequencer/SequencerEngine.h"
#include "Core/SeededRng.h"

#include <algorithm>
#include <numeric>

namespace glitchwiz
{

SequencerEngine::SequencerEngine()
{
    for (int i = 0; i < kNumSequencerSteps; ++i)
    {
        SequencerStep st;
        st.active = (i % 2 == 0) || (i % 8 == 7);
        st.sliceIndex = i % 8;
        st.speed = PlaybackSpeed::S_1x;
        st.reverse = (i == 7 || i == 15 || i == 27);
        st.repeatCount = (i % 8 == 6) ? 2 : ((i % 16 == 15) ? 4 : 1);
        st.gate = 0.8f;
        st.volume = (i % 4 == 0) ? 0.95f : 0.78f;
        st.probability = 1.0f;
        st.pan = (i % 2 == 0) ? -0.15f : 0.15f;
        steps_[static_cast<size_t>(i)] = st;
    }
}

void SequencerEngine::reset() noexcept
{
    currentStep_ = 0;
    lastSyncedStep_ = -1;
    advanceCounter_ = 0;
}

double SequencerEngine::getStepDurationBeats() const noexcept
{
    double beats = 0.25; // 1/16 note
    if (rateIndex_ == 0) beats = 0.5;       // 1/8
    else if (rateIndex_ == 2) beats = 0.125; // 1/32
    if (triplets_) beats *= (2.0 / 3.0);
    return beats;
}

double SequencerEngine::getStepDurationSamples(double bpm, double sampleRate, int stepIndex) const noexcept
{
    const double safeBpm = std::max(20.0, bpm);
    const double safeSr = std::max(8000.0, sampleRate);
    double beats = getStepDurationBeats();

    // Swing/Shuffle lengthens even steps and shortens odd steps while preserving bar duration
    const double groove = std::clamp(static_cast<double>(swing_ * 0.5f + shuffle_ * 0.35f), 0.0, 0.45);
    if (groove > 0.001)
        beats *= (stepIndex % 2 == 0) ? (1.0 + groove * 0.6) : (1.0 - groove * 0.6);

    return (60.0 / safeBpm) * beats * safeSr;
}

SequencerStep& SequencerEngine::getStep(int idx) noexcept
{
    return steps_[static_cast<size_t>(std::clamp(idx, 0, kNumSequencerSteps - 1))];
}

const SequencerStep& SequencerEngine::getStep(int idx) const noexcept
{
    return steps_[static_cast<size_t>(std::clamp(idx, 0, kNumSequencerSteps - 1))];
}

SequencerEngine::StepTrigger SequencerEngine::advance(uint64_t rngSeed,
                                                      float densityMacro,
                                                      float reverseMacro,
                                                      float repeatMacro) noexcept
{
    StepTrigger out;
    out.stepIndex = currentStep_;
    const auto& step = steps_[static_cast<size_t>(currentStep_)];
    out.step = step;

    SeededRng rng(rngSeed ^ (static_cast<uint64_t>(advanceCounter_++) * 0xBF58476D1CE4E5B9ULL) ^ (static_cast<uint64_t>(currentStep_) + 17));

    if (step.active && !step.hold)
    {
        const float effectiveProb = std::clamp(step.probability * (0.25f + densityMacro * 0.9f), 0.0f, 1.0f);
        if (rng.chance(effectiveProb))
        {
            out.triggered = true;
            if (reverseMacro > 0.01f && !out.step.reverse && rng.chance(reverseMacro * 0.85f))
                out.step.reverse = true;
            if (repeatMacro > 0.35f && out.step.repeatCount == 1 && rng.chance((repeatMacro - 0.35f) * 1.1f))
                out.step.repeatCount = (repeatMacro > 0.78f) ? 8 : ((repeatMacro > 0.58f) ? 4 : 2);
        }
    }

    // Advance pointer respecting Jump
    if (step.jumpStep >= 0 && step.jumpStep < length_)
        currentStep_ = step.jumpStep;
    else
        currentStep_ = (currentStep_ + 1) % length_;

    return out;
}

void SequencerEngine::syncToPpq(double ppqPosition, int& outStep) noexcept
{
    const double stepBeats = getStepDurationBeats();
    if (stepBeats <= 0.0)
        return;
    const int64_t totalSteps = static_cast<int64_t>(std::floor(std::max(0.0, ppqPosition) / stepBeats));
    const int step = static_cast<int>(totalSteps % length_);
    outStep = step;
    if (step != lastSyncedStep_)
    {
        lastSyncedStep_ = step;
        currentStep_ = step;
    }
}

void SequencerEngine::copyPattern()
{
    clipboard_ = steps_;
    hasClipboard_ = true;
}

void SequencerEngine::pastePattern()
{
    if (hasClipboard_)
        steps_ = clipboard_;
}

void SequencerEngine::duplicateFirstHalf()
{
    const int half = std::max(1, length_ / 2);
    for (int i = 0; i < half && (i + half) < kNumSequencerSteps; ++i)
        steps_[static_cast<size_t>(i + half)] = steps_[static_cast<size_t>(i)];
    if (length_ < kNumSequencerSteps)
        length_ = std::min(kNumSequencerSteps, half * 2);
}

void SequencerEngine::clearPattern()
{
    for (auto& s : steps_)
    {
        s.active = false;
        s.repeatCount = 1;
        s.reverse = false;
        s.pitchSemitones = 0.0f;
        s.stutterAmount = 0.0f;
        s.jumpStep = -1;
        s.hold = false;
        s.glitchMode = GlitchMode::None;
    }
}

void SequencerEngine::randomizePattern(const std::vector<SliceInfo>& slices,
                                       uint64_t seed,
                                       float strength,
                                       bool avoidSilence,
                                       bool favorTransients)
{
    SeededRng rng(seed);
    const int numSlices = static_cast<int>(slices.size());
    const int safeNumSlices = std::max(1, numSlices);

    std::vector<int> pool;
    std::vector<float> weights;
    for (const auto& s : slices)
    {
        if (avoidSilence && s.isSilent && numSlices > 2)
            continue;
        float w = 1.0f;
        if (favorTransients) w += s.transientScore * 2.8f;
        if (s.isVocalPhrase) w += 1.2f;
        if (s.favorite) w += 2.0f;
        pool.push_back(s.index);
        weights.push_back(w);
    }
    if (pool.empty())
    {
        for (int i = 0; i < safeNumSlices; ++i)
        {
            pool.push_back(i);
            weights.push_back(1.0f);
        }
    }
    const float totalW = std::max(1e-5f, std::accumulate(weights.begin(), weights.end(), 0.0f));

    auto pickWeighted = [&]() -> int {
        float r = rng.nextFloat() * totalW;
        float acc = 0.0f;
        for (size_t i = 0; i < pool.size(); ++i)
        {
            acc += weights[i];
            if (r <= acc)
                return pool[i];
        }
        return pool.back();
    };

    static constexpr PlaybackSpeed kSpeeds[] = {
        PlaybackSpeed::S_1_2, PlaybackSpeed::S_1x, PlaybackSpeed::S_1x,
        PlaybackSpeed::S_1x, PlaybackSpeed::S_2x, PlaybackSpeed::S_1_4
    };
    static constexpr float kPitches[] = { -12.0f, -7.0f, -5.0f, 0.0f, 0.0f, 0.0f, 0.0f, 3.0f, 5.0f, 7.0f, 12.0f };
    static constexpr int kReps[] = { 1, 1, 1, 2, 4, 8, 16 };
    static constexpr GlitchMode kGlitches[] = {
        GlitchMode::None, GlitchMode::None, GlitchMode::None,
        GlitchMode::Stutter, GlitchMode::Reverse, GlitchMode::BufferRepeat,
        GlitchMode::Retrigger, GlitchMode::MicroLoop, GlitchMode::TapeStop,
        GlitchMode::Granular, GlitchMode::Scratch
    };

    int prevSlice = -1;
    for (int i = 0; i < kNumSequencerSteps; ++i)
    {
        if (!rng.chance(strength) && strength < 0.99f)
            continue;

        auto& st = steps_[static_cast<size_t>(i)];
        // Musical rhythm weighting: stronger chance on downbeats and syncopations
        const bool isDownbeat = (i % 4 == 0);
        const bool isOffbeat = (i % 2 == 1);
        const float activeChance = isDownbeat ? 0.88f : (isOffbeat ? 0.45f : 0.68f);
        st.active = rng.chance(activeChance);

        // Avoid repetitive consecutive slices
        int chosen = pickWeighted();
        if (chosen == prevSlice && pool.size() > 1)
            chosen = pickWeighted();
        st.sliceIndex = chosen;
        prevSlice = chosen;

        st.speed = kSpeeds[rng.rangeInt(0, 5)];
        st.reverse = rng.chance(0.22f * strength);
        st.repeatCount = kReps[rng.rangeInt(0, isOffbeat ? 6 : 4)];
        st.repeatMode = static_cast<RepeatMode>(rng.rangeInt(0, 3));
        st.gate = rng.range(0.35f, 1.0f);
        st.pitchSemitones = kPitches[rng.rangeInt(0, 10)];
        st.pan = rng.range(-0.65f * strength, 0.65f * strength);
        st.volume = isDownbeat ? rng.range(0.82f, 1.0f) : rng.range(0.55f, 0.92f);
        st.probability = rng.chance(0.7f) ? 1.0f : rng.range(0.45f, 0.95f);
        st.humanizeMs = rng.range(0.0f, 16.0f * strength);
        st.jumpStep = rng.chance(0.08f * strength) ? rng.rangeInt(0, std::max(1, length_ - 1)) : -1;
        st.hold = rng.chance(0.06f * strength);
        st.stutterAmount = rng.chance(0.32f * strength) ? rng.range(0.2f, 0.95f) : 0.0f;
        st.glitchMode = kGlitches[rng.rangeInt(0, 10)];
    }
}

} // namespace glitchwiz
