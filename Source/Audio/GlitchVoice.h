#pragma once

#include "Core/Types.h"
#include "Core/SeededRng.h"
#include <cstdint>
#include <vector>

namespace glitchwiz
{

/**
 * Zero-click polyphonic glitch slice voice.
 * Supports playback speeds (1/64..4x), reverse, tape/vinyl stop, granular stretch,
 * buffer repeat, freeze, micro loop, scratch, beat skip, random jump, shuffle,
 * reverse loop, and ratchet/machine-gun/triplet/swing repeats.
 */
class GlitchVoice
{
public:
    struct TriggerParams
    {
        int midiNote = -1;
        float velocity = 1.0f;
        SliceInfo slice {};
        KeySequence keySequence {};
        bool useKeySequence = false;
        PlaybackSpeed speedOverride = PlaybackSpeed::S_1x;
        SpeedMode speedMode = SpeedMode::Normal;
        GlitchMode glitchMode = GlitchMode::None;
        int repeatCount = 1;
        RepeatMode repeatMode = RepeatMode::Ratchet;
        float pitchSemitones = 0.0f;
        float pan = 0.0f;
        float gain = 1.0f;
        float gateLength = 0.85f;
        float grainSizeMs = 45.0f;
        float timeStretch = 1.0f;
        float stutterAmount = 0.0f;
        double stepDurationSamples = 5512.0;
        uint64_t seed = 1;
    };

    void start(const TriggerParams& params, double hostSampleRate, double sampleRate) noexcept;
    void release(bool immediate = false) noexcept;
    bool isActive() const noexcept { return active_; }
    bool isReleasing() const noexcept { return releasing_; }
    int getMidiNote() const noexcept { return midiNote_; }
    bool isSustained() const noexcept { return sustained_; }
    void setSustained(bool s) noexcept { sustained_ = s; }
    int getCurrentSliceIndex() const noexcept { return currentSlice_.index; }
    double getNormalizedPlayhead(int64_t totalSamples) const noexcept;

    void renderSample(const float* sampleL,
                      const float* sampleR,
                      int64_t totalSamples,
                      const std::vector<SliceInfo>& allSlices,
                      float& outL,
                      float& outR) noexcept;

private:
    float readInterpolated(const float* data, int64_t totalSamples, double pos) const noexcept;

    bool active_ = false;
    bool releasing_ = false;
    bool sustained_ = false;
    int midiNote_ = -1;
    float velocity_ = 1.0f;
    float pan_ = 0.0f;
    float gain_ = 1.0f;

    SliceInfo currentSlice_ {};
    KeySequence keySeq_ {};
    bool useKeySeq_ = false;
    int keySeqPos_ = 0;

    PlaybackSpeed speed_ = PlaybackSpeed::S_1x;
    SpeedMode speedMode_ = SpeedMode::Normal;
    GlitchMode glitchMode_ = GlitchMode::None;
    RepeatMode repeatMode_ = RepeatMode::Ratchet;
    int totalRepeats_ = 1;
    int repeatIndex_ = 0;

    double hostSampleRate_ = 44100.0;
    double fileSampleRate_ = 44100.0;
    double readPos_ = 0.0;
    double playRate_ = 1.0;
    bool reversed_ = false;

    int64_t elapsedSamples_ = 0;
    int64_t repeatLenSamples_ = 5512;
    int64_t repeatElapsed_ = 0;
    int64_t gateSamples_ = 5512;
    double grainSizeSamples_ = 2000.0;
    double grainPhase_ = 0.0;
    double scratchPhase_ = 0.0;
    double timeStretch_ = 1.0;
    float stutterAmount_ = 0.0f;

    float env_ = 0.0f;
    float releaseRate_ = 0.005f;
    float attackRate_ = 0.02f;

    SeededRng rng_;
};

} // namespace glitchwiz
