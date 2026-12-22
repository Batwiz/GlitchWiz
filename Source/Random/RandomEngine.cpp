#include "Random/RandomEngine.h"
#include "Core/SeededRng.h"

#include <algorithm>
#include <numeric>

namespace glitchwiz
{

GlitchDna RandomEngine::randomizeAll(std::vector<SliceInfo>& slices,
                                     SequencerEngine& sequencer,
                                     MidiProcessor& midi,
                                     const std::array<EffectSlotParams, kNumEffects>& currentFx,
                                     const std::array<int, kNumEffects>& fxOrder,
                                     const RandomSettings& settings,
                                     const SampleAnalysis& analysis) const
{
    const float str = std::clamp(settings.strength, 0.0f, 1.0f);
    SeededRng rng(settings.seed);

    static constexpr PlaybackSpeed kMusicalSpeeds[] = {
        PlaybackSpeed::S_1_4, PlaybackSpeed::S_1_2, PlaybackSpeed::S_1x,
        PlaybackSpeed::S_1x, PlaybackSpeed::S_1x, PlaybackSpeed::S_2x, PlaybackSpeed::S_4x
    };
    static constexpr float kMusicalPitchPool[] = {
        -12.0f, -7.0f, -5.0f, 0.0f, 0.0f, 0.0f, 3.0f, 5.0f, 7.0f, 12.0f
    };

    // Randomize unlocked slice properties
    std::vector<int> selection;
    std::vector<int> order;
    for (auto& sl : slices)
    {
        if (!sl.isSilent || slices.size() <= 2)
            selection.push_back(sl.index);
        order.push_back(sl.index);

        if (sl.locked || str <= 0.001f)
            continue;

        if (rng.chance(str * 0.7f))
            sl.reverse = rng.chance(settings.reverseChance * str);
        if (rng.chance(str * 0.65f))
            sl.speed = kMusicalSpeeds[rng.rangeInt(0, 6)];
        if (rng.chance(str * 0.55f))
            sl.pitchSemitones = std::clamp(kMusicalPitchPool[rng.rangeInt(0, 9)],
                                           -settings.pitchRangeSemitones, settings.pitchRangeSemitones);
        if (rng.chance(str * 0.8f))
            sl.pan = rng.nextBipolar() * settings.panSpread * str;
        if (rng.chance(str * 0.8f))
            sl.gainDb = rng.nextBipolar() * 6.0f * settings.volumeVariation * str;
        if (rng.chance(str * 0.75f))
            sl.probability = rng.chance(0.65f) ? 1.0f : rng.range(0.5f, 0.98f);
    }

    // Shuffle slice order according to strength
    if (order.size() > 1 && str > 0.01f)
    {
        const int swaps = std::max(1, static_cast<int>(order.size() * str));
        for (int i = 0; i < swaps; ++i)
        {
            const int a = rng.rangeInt(0, static_cast<int>(order.size()) - 1);
            const int b = rng.rangeInt(0, static_cast<int>(order.size()) - 1);
            std::swap(order[static_cast<size_t>(a)], order[static_cast<size_t>(b)]);
        }
    }

    // Randomize 32-step Sequencer & per-key MIDI mappings
    sequencer.randomizePattern(slices, settings.seed ^ 0x13579BDF2468ACE0ULL, str,
                               settings.avoidSilence, settings.favorTransients);
    midi.generateKeyMappings(slices, settings.seed ^ 0xFEDCBA9876543210ULL, str,
                             settings.avoidSilence, settings.favorTransients);

    // Build and return a fresh Glitch DNA™ capturing the entire randomized state
    GlitchDna dna;
    dna.name = "Random Chop";
    dna.genre = "Glitch";
    dna.mood = (str > 0.7f) ? "Chaotic" : "Groovy";
    dna.folder = "Generated";
    dna.collection = "Sessions";
    dna.tags = { "Glitch", "Vocal", "Experimental" };
    dna.randomSeed = settings.seed;
    dna.sliceSelection = std::move(selection);
    dna.sliceOrder = std::move(order);
    dna.baseSpeed = kMusicalSpeeds[rng.rangeInt(1, 5)];
    dna.speedMode = static_cast<SpeedMode>(rng.rangeInt(0, static_cast<int>(SpeedMode::Count) - 1));
    dna.glitchMode = static_cast<GlitchMode>(rng.rangeInt(0, static_cast<int>(GlitchMode::Count) - 1));
    dna.swing = rng.range(0.0f, 0.45f * str);
    dna.shuffle = rng.range(0.0f, 0.35f * str);
    dna.triplets = rng.chance(0.12f * str);
    dna.grooveAmount = rng.range(0.15f, 0.85f);
    dna.humanization = std::clamp(settings.humanization * rng.range(0.6f, 1.4f), 0.0f, 1.0f);
    dna.gateLength = std::clamp(settings.gateLength * rng.range(0.55f, 1.15f), 0.2f, 1.0f);
    dna.timeStretch = std::clamp(settings.timeStretch * rng.range(0.75f, 1.35f), 0.5f, 2.0f);
    dna.grainSizeMs = std::clamp(settings.grainSizeMs * rng.range(0.5f, 1.8f), 12.0f, 150.0f);
    dna.reverseProbability = std::clamp(settings.reverseChance * rng.range(0.5f, 1.5f), 0.0f, 0.85f);
    dna.pitchVariation = rng.range(0.15f, 0.75f * str + 0.15f);
    dna.repeatIntensity = rng.range(0.1f, 0.85f * str + 0.1f);
    dna.repeatMode = static_cast<RepeatMode>(rng.rangeInt(0, 3));
    dna.seqLength = sequencer.getPatternLength();
    dna.sequencerSteps = sequencer.getSteps();
    dna.keyMappings = midi.getAllKeyMappings();
    dna.fxOrder = fxOrder;
    dna.fxSlots = currentFx;
    dna.bpm = analysis.estimatedBpm > 60.0f ? analysis.estimatedBpm : 128.0f;
    dna.energy = std::clamp(0.45f + analysis.averageEnergy * 0.5f, 0.1f, 1.0f);
    dna.complexity = std::clamp(0.3f + str * 0.65f, 0.1f, 1.0f);
    dna.aiEstimatedBpm = analysis.estimatedBpm;
    dna.aiSilenceRatio = analysis.silenceRatio;
    dna.aiAverageEnergy = analysis.averageEnergy;
    dna.aiDynamicRangeDb = analysis.dynamicRangeDb;
    dna.aiGrooveFactor = analysis.grooveFactor;
    dna.macros.values = {
        str, rng.range(0.1f, 0.8f * str), rng.range(0.4f, 0.9f),
        0.5f, 0.5f, dna.reverseProbability, dna.repeatIntensity, rng.range(0.25f, 0.75f)
    };
    dna.createdEpoch = GlitchDna::currentEpochSeconds();
    dna.recomputeSignature();
    return dna;
}

} // namespace glitchwiz
