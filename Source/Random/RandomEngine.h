#pragma once

#include "Core/Types.h"
#include "DNA/GlitchDna.h"
#include "Midi/MidiProcessor.h"
#include "Sequencer/SequencerEngine.h"
#include <vector>

namespace glitchwiz
{

/**
 * Musical randomization engine for the large RANDOM button.
 * Randomizes slice order, selection, playback speed, reverse, pitch, time stretch,
 * grain size, gate length, repeat count, probability, offset, humanization, pan,
 * volume variation, and random seed while avoiding silence and favoring transients.
 */
class RandomEngine
{
public:
    GlitchDna randomizeAll(std::vector<SliceInfo>& slices,
                           SequencerEngine& sequencer,
                           MidiProcessor& midi,
                           const std::array<EffectSlotParams, kNumEffects>& currentFx,
                           const std::array<int, kNumEffects>& fxOrder,
                           const RandomSettings& settings,
                           const SampleAnalysis& analysis) const;
};

} // namespace glitchwiz
