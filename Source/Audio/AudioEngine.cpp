#include "Audio/AudioEngine.h"

#include <algorithm>
#include <cmath>

namespace glitchwiz
{

AudioEngine::AudioEngine()
{
    formatManager_.registerBasicFormats(); // WAV, AIFF, FLAC, Ogg, plus MP3 if enabled
    loadDemoSample();
}

void AudioEngine::prepare(double sampleRate, int /*maxBlockSize*/)
{
    hostSampleRate_ = std::max(8000.0, sampleRate);
    stopAllVoices(true);
}

void AudioEngine::loadDemoSample(const SliceDetectionConfig& config)
{
    // Synthesize a rich 3-second stereo formant-filtered vocal-like chop phrase
    // so the plugin is immediately musical and testable before dropping user audio!
    constexpr double kSr = 44100.0;
    constexpr int64_t kFrames = static_cast<int64_t>(kSr * 3.2);
    std::vector<float> L(static_cast<size_t>(kFrames), 0.0f);
    std::vector<float> R(static_cast<size_t>(kFrames), 0.0f);

    struct PhraseNote { double start; double dur; double freq; double f1; double f2; float pan; };
    static constexpr PhraseNote kNotes[] = {
        { 0.00, 0.24, 220.0, 520.0, 1450.0, -0.2f },
        { 0.28, 0.22, 261.6, 680.0, 1180.0,  0.2f },
        { 0.56, 0.30, 329.6, 400.0, 2100.0, -0.1f },
        { 0.92, 0.20, 293.7, 740.0, 1600.0,  0.3f },
        { 1.18, 0.34, 220.0, 500.0, 1320.0, -0.3f },
        { 1.60, 0.24, 392.0, 620.0, 1980.0,  0.2f },
        { 1.90, 0.22, 329.6, 450.0, 1720.0, -0.2f },
        { 2.18, 0.36, 261.6, 700.0, 1280.0,  0.1f },
        { 2.62, 0.42, 440.0, 580.0, 2200.0,  0.0f },
    };

    constexpr double kTwoPi = 6.28318530717958647692;
    for (const auto& n : kNotes)
    {
        const int64_t i0 = static_cast<int64_t>(n.start * kSr);
        const int64_t i1 = std::min(kFrames, i0 + static_cast<int64_t>(n.dur * kSr));
        for (int64_t i = i0; i < i1; ++i)
        {
            const double t = static_cast<double>(i - i0) / kSr;
            const double norm = static_cast<double>(i - i0) / std::max<int64_t>(1, i1 - i0);
            const double env = std::sin(3.14159265 * std::pow(norm, 0.45)) * (1.0 - 0.35 * norm);
            const double vib = 1.0 + 0.008 * std::sin(kTwoPi * 5.2 * t);
            const double f0 = n.freq * vib;

            double sig = 0.0;
            for (int h = 1; h <= 14; ++h)
            {
                const double hf = f0 * h;
                const double d1 = (hf - n.f1) / 140.0;
                const double d2 = (hf - n.f2) / 220.0;
                const double form = std::exp(-0.5 * d1 * d1) + 0.65 * std::exp(-0.5 * d2 * d2) + 0.08 / h;
                sig += std::sin(kTwoPi * hf * t) * form / std::sqrt(static_cast<double>(h));
            }
            const float v = static_cast<float>(std::tanh(sig * 0.45) * env * 0.85);
            L[static_cast<size_t>(i)] += v * (0.75f - 0.25f * n.pan);
            R[static_cast<size_t>(i)] += v * (0.75f + 0.25f * n.pan);
        }
    }

    const auto analysis = detector_.analyze(L.data(), R.data(), kFrames, kSr, config);
    const auto slices = detector_.createSlices(L.data(), R.data(), kFrames, kSr, analysis, config);

    {
        std::lock_guard<std::mutex> lock(dataMutex_);
        sampleName_ = "GlitchWiz Demo Vox";
        fileSampleRate_ = kSr;
        sampleL_ = std::move(L);
        sampleR_ = std::move(R);
        analysis_ = analysis;
        slices_ = slices;
    }
    stopAllVoices(true);
}

bool AudioEngine::loadSampleFile(const juce::File& file, const SliceDetectionConfig& config)
{
    if (!file.existsAsFile())
        return false;

    std::unique_ptr<juce::AudioFormatReader> reader(formatManager_.createReaderFor(file));
    if (!reader || reader->lengthInSamples <= 0)
        return false;

    // Limit to 3 minutes max to keep memory responsive
    const int64_t maxFrames = static_cast<int64_t>(reader->sampleRate * 180.0);
    const int64_t numFrames = std::min<int64_t>(reader->lengthInSamples, maxFrames);
    const int numCh = std::min<int>(2, static_cast<int>(reader->numChannels));

    juce::AudioBuffer<float> buf(std::max(1, numCh), static_cast<int>(numFrames));
    if (!reader->read(&buf, 0, static_cast<int>(numFrames), 0, true, numCh >= 2))
        return false;

    std::vector<float> L(static_cast<size_t>(numFrames));
    std::vector<float> R(static_cast<size_t>(numFrames));
    const float* srcL = buf.getReadPointer(0);
    const float* srcR = (numCh >= 2) ? buf.getReadPointer(1) : srcL;
    std::copy(srcL, srcL + numFrames, L.begin());
    std::copy(srcR, srcR + numFrames, R.begin());

    const auto analysis = detector_.analyze(L.data(), R.data(), numFrames, reader->sampleRate, config);
    const auto slices = detector_.createSlices(L.data(), R.data(), numFrames, reader->sampleRate, analysis, config);

    {
        std::lock_guard<std::mutex> lock(dataMutex_);
        sampleName_ = file.getFileNameWithoutExtension().toStdString();
        fileSampleRate_ = reader->sampleRate;
        sampleL_ = std::move(L);
        sampleR_ = std::move(R);
        analysis_ = analysis;
        slices_ = slices;
    }

    stopAllVoices(true);
    return true;
}

void AudioEngine::reanalyzeSlices(const SliceDetectionConfig& config)
{
    std::lock_guard<std::mutex> lock(dataMutex_);
    if (sampleL_.empty())
        return;
    const int64_t frames = static_cast<int64_t>(sampleL_.size());
    analysis_ = detector_.analyze(sampleL_.data(), sampleR_.data(), frames, fileSampleRate_, config);
    slices_ = detector_.createSlices(sampleL_.data(), sampleR_.data(), frames, fileSampleRate_, analysis_, config);
}

bool AudioEngine::hasSample() const noexcept
{
    std::lock_guard<std::mutex> lock(dataMutex_);
    return !sampleL_.empty();
}

std::string AudioEngine::getSampleName() const
{
    std::lock_guard<std::mutex> lock(dataMutex_);
    return sampleName_;
}

std::vector<SliceInfo> AudioEngine::getSlicesCopy() const
{
    std::lock_guard<std::mutex> lock(dataMutex_);
    return slices_;
}

void AudioEngine::setSlices(const std::vector<SliceInfo>& slices)
{
    std::lock_guard<std::mutex> lock(dataMutex_);
    slices_ = slices;
    SliceDetector::reindexSlices(slices_);
}

void AudioEngine::updateSlice(int index, const SliceInfo& info)
{
    std::lock_guard<std::mutex> lock(dataMutex_);
    if (index >= 0 && index < static_cast<int>(slices_.size()))
    {
        slices_[static_cast<size_t>(index)] = info;
        slices_[static_cast<size_t>(index)].index = index;
    }
}

int AudioEngine::addSliceAtNormalized(float normPos)
{
    std::lock_guard<std::mutex> lock(dataMutex_);
    if (sampleL_.empty()) return -1;
    const int64_t pos = static_cast<int64_t>(std::clamp(normPos, 0.0f, 1.0f) * static_cast<float>(sampleL_.size()));
    return SliceDetector::addSliceAt(slices_, pos, static_cast<int64_t>(sampleL_.size()), fileSampleRate_);
}

bool AudioEngine::removeSlice(int index)
{
    std::lock_guard<std::mutex> lock(dataMutex_);
    return SliceDetector::removeSlice(slices_, index);
}

void AudioEngine::moveSliceBoundaryNormalized(int boundaryIndex, float normPos)
{
    std::lock_guard<std::mutex> lock(dataMutex_);
    if (sampleL_.empty()) return;
    const int64_t pos = static_cast<int64_t>(std::clamp(normPos, 0.0f, 1.0f) * static_cast<float>(sampleL_.size()));
    SliceDetector::moveSliceBoundary(slices_, boundaryIndex, pos, static_cast<int64_t>(sampleL_.size()));
}

void AudioEngine::triggerVoice(const GlitchVoice::TriggerParams& params)
{
    // Pick a free voice slot within maxPolyphony_
    int slot = -1;
    for (int i = 0; i < maxPolyphony_; ++i)
    {
        if (!voices_[static_cast<size_t>(i)].isActive())
        {
            slot = i;
            break;
        }
    }
    if (slot < 0)
    {
        // Steal a releasing voice first, else voice 0
        slot = 0;
        for (int i = 0; i < maxPolyphony_; ++i)
        {
            if (voices_[static_cast<size_t>(i)].isReleasing())
            {
                slot = i;
                break;
            }
        }
    }

    voices_[static_cast<size_t>(slot)].start(params, hostSampleRate_, fileSampleRate_);
    lastSliceIndex_.store(params.slice.index, std::memory_order_relaxed);
}

void AudioEngine::releaseNote(int midiNote, bool sustainHeld)
{
    for (auto& v : voices_)
    {
        if (v.isActive() && v.getMidiNote() == midiNote)
        {
            if (sustainHeld)
                v.setSustained(true);
            else
                v.release(false);
        }
    }
}

void AudioEngine::releaseSustainedNotes()
{
    for (auto& v : voices_)
        if (v.isActive() && v.isSustained())
            v.release(false);
}

void AudioEngine::stopAllVoices(bool immediate)
{
    for (auto& v : voices_)
        if (v.isActive())
            v.release(immediate);
}

void AudioEngine::renderBlock(float* outL, float* outR, int numSamples)
{
    if (!outL || !outR || numSamples <= 0)
        return;

    std::unique_lock<std::mutex> lock(dataMutex_, std::try_to_lock);
    if (!lock.owns_lock() || sampleL_.empty())
        return;

    const float* L = sampleL_.data();
    const float* R = sampleR_.data();
    const int64_t total = static_cast<int64_t>(sampleL_.size());

    float peak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        float sL = 0.0f, sR = 0.0f;
        for (auto& v : voices_)
        {
            if (v.isActive())
                v.renderSample(L, R, total, slices_, sL, sR);
        }
        outL[i] += sL;
        outR[i] += sR;
        peak = std::max(peak, std::max(std::abs(outL[i]), std::abs(outR[i])));
    }
    masterPeak_.store(peak, std::memory_order_relaxed);
}

int AudioEngine::getActiveVoiceCount() const noexcept
{
    int count = 0;
    for (const auto& v : voices_)
        if (v.isActive())
            ++count;
    return count;
}

float AudioEngine::getPrimaryPlayhead() const noexcept
{
    const int64_t total = static_cast<int64_t>(sampleL_.size());
    for (const auto& v : voices_)
        if (v.isActive())
            return static_cast<float>(v.getNormalizedPlayhead(total));
    return -1.0f;
}

} // namespace glitchwiz
