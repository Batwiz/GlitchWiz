#pragma once

#include "Core/Types.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

namespace glitchwiz
{

/**
 * 32-step sample-accurate GlitchWiz Sequencer.
 * Supports Copy, Paste, Duplicate, Clear, Randomize, Swing, Shuffle, Triplets,
 * Jump, Hold, Stutter, Ratchet/Machine Gun/Triplets/Swing Repeat, and Host Sync.
 */
class SequencerEngine
{
public:
    SequencerEngine();

    void reset() noexcept;

    void setPatternLength(int length) noexcept { length_ = std::clamp(length, 1, kNumSequencerSteps); }
    int getPatternLength() const noexcept { return length_; }

    void setSwing(float swing01) noexcept { swing_ = std::clamp(swing01, 0.0f, 1.0f); }
    float getSwing() const noexcept { return swing_; }

    void setShuffle(float shuffle01) noexcept { shuffle_ = std::clamp(shuffle01, 0.0f, 1.0f); }
    float getShuffle() const noexcept { return shuffle_; }

    void setTriplets(bool enabled) noexcept { triplets_ = enabled; }
    bool isTriplets() const noexcept { return triplets_; }

    void setStepRateIndex(int idx) noexcept { rateIndex_ = std::clamp(idx, 0, 2); } // 0=1/8, 1=1/16, 2=1/32
    int getStepRateIndex() const noexcept { return rateIndex_; }

    double getStepDurationBeats() const noexcept;
    double getStepDurationSamples(double bpm, double sampleRate, int stepIndex) const noexcept;

    SequencerStep& getStep(int idx) noexcept;
    const SequencerStep& getStep(int idx) const noexcept;

    const std::array<SequencerStep, kNumSequencerSteps>& getSteps() const noexcept { return steps_; }
    void setSteps(const std::array<SequencerStep, kNumSequencerSteps>& steps) noexcept { steps_ = steps; }

    int getCurrentStep() const noexcept { return currentStep_; }

    // Advances the sequencer by one step, honoring Jump, Hold, and Probability.
    // Returns true if the step should trigger a slice.
    struct StepTrigger
    {
        bool triggered = false;
        int stepIndex = 0;
        SequencerStep step {};
    };

    StepTrigger advance(uint64_t rngSeed, float densityMacro = 0.65f, float reverseMacro = 0.0f, float repeatMacro = 0.0f) noexcept;
    void syncToPpq(double ppqPosition, int& outStep) noexcept;

    // Pattern editing operations
    void copyPattern();
    void pastePattern();
    bool hasClipboard() const noexcept { return hasClipboard_; }
    void duplicateFirstHalf();
    void clearPattern();
    void randomizePattern(const std::vector<SliceInfo>& slices,
                          uint64_t seed,
                          float strength = 0.75f,
                          bool avoidSilence = true,
                          bool favorTransients = true);

private:
    std::array<SequencerStep, kNumSequencerSteps> steps_ {};
    std::array<SequencerStep, kNumSequencerSteps> clipboard_ {};
    bool hasClipboard_ = false;
    int length_ = 16;
    int currentStep_ = 0;
    int lastSyncedStep_ = -1;
    uint32_t advanceCounter_ = 0;
    float swing_ = 0.0f;
    float shuffle_ = 0.0f;
    bool triplets_ = false;
    int rateIndex_ = 1; // 1/16
};

} // namespace glitchwiz
