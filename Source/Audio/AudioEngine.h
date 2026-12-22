#pragma once

#include "Audio/GlitchVoice.h"
#include "Audio/SliceDetector.h"
#include "Core/Types.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <array>
#include <mutex>
#include <string>
#include <vector>

namespace glitchwiz
{

/**
 * Manages sample loading (WAV, AIFF, FLAC, MP3), built-in demo vocal chop sample,
 * automatic analysis & slice management, and polyphonic zero-click voice rendering.
 */
class AudioEngine
{
public:
    AudioEngine();

    void prepare(double sampleRate, int maxBlockSize);
    void setMaxPolyphony(int poly) noexcept { maxPolyphony_ = std::clamp(poly, 1, kMaxVoices); }

    // Load WAV / AIFF / FLAC / MP3 from disk
    bool loadSampleFile(const juce::File& file, const SliceDetectionConfig& config = {});
    void loadDemoSample(const SliceDetectionConfig& config = {});
    void reanalyzeSlices(const SliceDetectionConfig& config);

    bool hasSample() const noexcept;
    std::string getSampleName() const;
    double getSampleFileRate() const noexcept { return fileSampleRate_; }
    int64_t getNumSampleFrames() const noexcept { return static_cast<int64_t>(sampleL_.size()); }

    const std::vector<float>& getLeftChannel() const noexcept { return sampleL_; }
    const std::vector<float>& getRightChannel() const noexcept { return sampleR_; }
    const SampleAnalysis& getAnalysis() const noexcept { return analysis_; }

    std::vector<SliceInfo> getSlicesCopy() const;
    void setSlices(const std::vector<SliceInfo>& slices);
    void updateSlice(int index, const SliceInfo& info);
    int addSliceAtNormalized(float normPos);
    bool removeSlice(int index);
    void moveSliceBoundaryNormalized(int boundaryIndex, float normPos);

    // Triggering & release
    void triggerVoice(const GlitchVoice::TriggerParams& params);
    void releaseNote(int midiNote, bool sustainHeld);
    void releaseSustainedNotes();
    void stopAllVoices(bool immediate = false);

    // Render all active voices into stereo output buffers (additive)
    void renderBlock(float* outL, float* outR, int numSamples);

    // Live UI telemetry
    int getActiveVoiceCount() const noexcept;
    int getLastTriggeredSlice() const noexcept { return lastSliceIndex_.load(std::memory_order_relaxed); }
    float getPrimaryPlayhead() const noexcept;
    float getMasterPeak() const noexcept { return masterPeak_.load(std::memory_order_relaxed); }

private:
    juce::AudioFormatManager formatManager_;
    double hostSampleRate_ = 44100.0;
    double fileSampleRate_ = 44100.0;
    int maxPolyphony_ = 12;

    mutable std::mutex dataMutex_;
    std::string sampleName_ = "Demo Vocal Chop";
    std::vector<float> sampleL_;
    std::vector<float> sampleR_;
    SampleAnalysis analysis_;
    std::vector<SliceInfo> slices_;

    std::array<GlitchVoice, kMaxVoices> voices_;
    SliceDetector detector_;
    std::atomic<int> lastSliceIndex_ { -1 };
    std::atomic<float> masterPeak_ { 0.0f };
};

} // namespace glitchwiz
