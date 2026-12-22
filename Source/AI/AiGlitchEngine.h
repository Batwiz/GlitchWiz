#pragma once

#include "Core/Types.h"
#include "DNA/GlitchDna.h"
#include "Midi/MidiProcessor.h"
#include "Sequencer/SequencerEngine.h"
#include <vector>

namespace glitchwiz
{

/**
 * AI-powered Glitch Generator.
 * Analyzes transients, rhythm, vocal phrasing, silence, energy, groove, and dynamics
 * to synthesize musical, performance-ready vocal chop patterns and Glitch DNA™ objects.
 */
class AiGlitchEngine
{
public:
    struct AiReport
    {
        std::string styleDetected;
        std::string suggestedGenre;
        float energyRating = 0.0f;
        float grooveRating = 0.0f;
        float complexityRating = 0.0f;
        int vocalSliceCount = 0;
        int transientSliceCount = 0;
    };

    AiReport inspectSample(const SampleAnalysis& analysis,
                           const std::vector<SliceInfo>& slices) const;

    GlitchDna generateMusicalGlitch(const SampleAnalysis& analysis,
                                    const std::vector<SliceInfo>& slices,
                                    SequencerEngine& sequencer,
                                    MidiProcessor& midi,
                                    const std::array<EffectSlotParams, kNumEffects>& currentFx,
                                    const std::array<int, kNumEffects>& fxOrder,
                                    uint64_t seed) const;
};

} // namespace glitchwiz
