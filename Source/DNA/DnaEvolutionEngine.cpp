#include "DNA/DnaEvolutionEngine.h"
#include "Core/SeededRng.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace glitchwiz
{

GlitchDna DnaEvolutionEngine::mutate(const GlitchDna& source,
                                     float evolutionAmount,
                                     const std::vector<SliceInfo>& slices,
                                     uint64_t newSeed) const
{
    const float evo = std::clamp(evolutionAmount, 0.0f, 1.0f);
    if (evo <= 0.0001f)
        return source; // 0% = strictly identical!

    GlitchDna child = source;
    child.parentASignature = source.signature;
    child.parentBSignature.clear();
    child.generation = source.generation + 1;
    child.randomSeed = newSeed;
    child.id.clear();

    SeededRng rng(newSeed);
    const int numSlices = std::max(1, static_cast<int>(slices.size()));

    // Build musical non-silent slice pool
    std::vector<int> pool;
    for (const auto& s : slices)
        if (!s.isSilent || numSlices <= 2)
            pool.push_back(s.index);
    if (pool.empty())
        for (int i = 0; i < numSlices; ++i)
            pool.push_back(i);

    auto pickSlice = [&]() -> int {
        return pool[static_cast<size_t>(rng.rangeInt(0, static_cast<int>(pool.size()) - 1))];
    };

    // 1. Slice Selection
    if (!source.isTraitLocked(TraitSliceSelection))
    {
        if (child.sliceSelection.empty())
            child.sliceSelection = pool;
        for (size_t i = 0; i < child.sliceSelection.size(); ++i)
            if (rng.chance(evo * 0.85f))
                child.sliceSelection[i] = pickSlice();

        for (int i = 0; i < kNumSequencerSteps; ++i)
            if (rng.chance(evo * 0.75f))
                child.sequencerSteps[static_cast<size_t>(i)].sliceIndex = pickSlice();

        for (int k = 0; k < kNumMidiKeys; ++k)
        {
            auto& seq = child.keyMappings[static_cast<size_t>(k)];
            for (int j = 0; j < seq.length; ++j)
                if (rng.chance(evo * 0.6f))
                    seq.slices[static_cast<size_t>(j)] = pickSlice();
        }
    }

    // 2. Slice Order
    if (!source.isTraitLocked(TraitSliceOrder))
    {
        if (child.sliceOrder.size() > 1)
        {
            const int swaps = std::max(1, static_cast<int>(child.sliceOrder.size() * evo));
            for (int s = 0; s < swaps; ++s)
            {
                const int a = rng.rangeInt(0, static_cast<int>(child.sliceOrder.size()) - 1);
                const int b = rng.rangeInt(0, static_cast<int>(child.sliceOrder.size()) - 1);
                std::swap(child.sliceOrder[static_cast<size_t>(a)], child.sliceOrder[static_cast<size_t>(b)]);
            }
        }
        // Rotate or swap sequencer step slice assignments
        const int stepSwaps = static_cast<int>(evo * 12.0f);
        for (int s = 0; s < stepSwaps; ++s)
        {
            const int a = rng.rangeInt(0, std::max(0, child.seqLength - 1));
            const int b = rng.rangeInt(0, std::max(0, child.seqLength - 1));
            std::swap(child.sequencerSteps[static_cast<size_t>(a)].sliceIndex,
                      child.sequencerSteps[static_cast<size_t>(b)].sliceIndex);
        }
    }

    // 3. Timing
    if (!source.isTraitLocked(TraitTiming))
    {
        child.gateLength = std::clamp(child.gateLength + rng.nextBipolar() * 0.45f * evo, 0.15f, 1.0f);
        child.timeStretch = std::clamp(child.timeStretch + rng.nextBipolar() * 0.6f * evo, 0.5f, 2.0f);
        child.grainSizeMs = std::clamp(child.grainSizeMs + rng.nextBipolar() * 45.0f * evo, 10.0f, 160.0f);
        for (int i = 0; i < kNumSequencerSteps; ++i)
        {
            if (rng.chance(evo * 0.55f))
                child.sequencerSteps[static_cast<size_t>(i)].active = rng.chance((i % 4 == 0) ? 0.85f : 0.55f);
            if (rng.chance(evo * 0.65f))
                child.sequencerSteps[static_cast<size_t>(i)].gate = std::clamp(
                    child.sequencerSteps[static_cast<size_t>(i)].gate + rng.nextBipolar() * 0.4f * evo, 0.1f, 1.0f);
        }
    }

    // 4. Groove
    if (!source.isTraitLocked(TraitGroove))
    {
        child.swing = std::clamp(child.swing + rng.nextBipolar() * 0.65f * evo, 0.0f, 1.0f);
        child.shuffle = std::clamp(child.shuffle + rng.nextBipolar() * 0.5f * evo, 0.0f, 1.0f);
        child.grooveAmount = std::clamp(child.grooveAmount + rng.nextBipolar() * 0.5f * evo, 0.0f, 1.0f);
        if (rng.chance(evo * 0.25f))
            child.triplets = !child.triplets;
    }

    // 5. FX
    if (!source.isTraitLocked(TraitFX))
    {
        for (int i = 0; i < kNumEffects; ++i)
        {
            auto& slot = child.fxSlots[static_cast<size_t>(i)];
            if (rng.chance(evo * 0.35f) && slot.type != EffectType::Limiter)
                slot.enabled = !slot.enabled;
            if (rng.chance(evo * 0.7f))
            {
                slot.mix = std::clamp(slot.mix + rng.nextBipolar() * 0.45f * evo, 0.0f, 1.0f);
                slot.param1 = std::clamp(slot.param1 + rng.nextBipolar() * 0.5f * evo, 0.0f, 1.0f);
                slot.param2 = std::clamp(slot.param2 + rng.nextBipolar() * 0.5f * evo, 0.0f, 1.0f);
                slot.param3 = std::clamp(slot.param3 + rng.nextBipolar() * 0.5f * evo, 0.0f, 1.0f);
            }
        }
        if (evo > 0.35f && rng.chance(evo * 0.5f))
        {
            const int a = rng.rangeInt(0, kNumEffects - 2);
            const int b = rng.rangeInt(0, kNumEffects - 2);
            std::swap(child.fxOrder[static_cast<size_t>(a)], child.fxOrder[static_cast<size_t>(b)]);
        }
    }

    // 6. Pitch
    if (!source.isTraitLocked(TraitPitch))
    {
        static constexpr float kMusicalPitches[] = { -12.0f, -7.0f, -5.0f, 0.0f, 0.0f, 3.0f, 5.0f, 7.0f, 12.0f };
        child.pitchVariation = std::clamp(child.pitchVariation + rng.nextBipolar() * 0.5f * evo, 0.0f, 1.0f);
        for (int i = 0; i < kNumSequencerSteps; ++i)
            if (rng.chance(evo * 0.6f))
                child.sequencerSteps[static_cast<size_t>(i)].pitchSemitones = kMusicalPitches[rng.rangeInt(0, 8)];
    }

    // 7. Reverse
    if (!source.isTraitLocked(TraitReverse))
    {
        child.reverseProbability = std::clamp(child.reverseProbability + rng.nextBipolar() * 0.5f * evo, 0.0f, 1.0f);
        for (int i = 0; i < kNumSequencerSteps; ++i)
            if (rng.chance(evo * 0.45f))
                child.sequencerSteps[static_cast<size_t>(i)].reverse = rng.chance(child.reverseProbability);
    }

    // 8. Repeats
    if (!source.isTraitLocked(TraitRepeats))
    {
        static constexpr int kReps[] = { 1, 1, 2, 4, 8, 16 };
        child.repeatIntensity = std::clamp(child.repeatIntensity + rng.nextBipolar() * 0.6f * evo, 0.0f, 1.0f);
        if (rng.chance(evo * 0.4f))
            child.repeatMode = static_cast<RepeatMode>(rng.rangeInt(0, 3));
        for (int i = 0; i < kNumSequencerSteps; ++i)
            if (rng.chance(evo * 0.55f))
                child.sequencerSteps[static_cast<size_t>(i)].repeatCount = kReps[rng.rangeInt(0, 5)];
    }

    // 9. Speed
    if (!source.isTraitLocked(TraitSpeed))
    {
        static constexpr PlaybackSpeed kSpeeds[] = {
            PlaybackSpeed::S_1_4, PlaybackSpeed::S_1_2, PlaybackSpeed::S_1x,
            PlaybackSpeed::S_1x, PlaybackSpeed::S_2x, PlaybackSpeed::S_4x
        };
        if (rng.chance(evo * 0.6f))
            child.baseSpeed = kSpeeds[rng.rangeInt(0, 5)];
        if (rng.chance(evo * 0.45f))
            child.speedMode = static_cast<SpeedMode>(rng.rangeInt(0, static_cast<int>(SpeedMode::Count) - 1));
        for (int i = 0; i < kNumSequencerSteps; ++i)
            if (rng.chance(evo * 0.55f))
                child.sequencerSteps[static_cast<size_t>(i)].speed = kSpeeds[rng.rangeInt(0, 5)];
    }

    // 10. Humanization
    if (!source.isTraitLocked(TraitHumanization))
    {
        child.humanization = std::clamp(child.humanization + rng.nextBipolar() * 0.55f * evo, 0.0f, 1.0f);
        for (int i = 0; i < kNumSequencerSteps; ++i)
            if (rng.chance(evo * 0.6f))
                child.sequencerSteps[static_cast<size_t>(i)].humanizeMs = rng.range(0.0f, 25.0f * child.humanization);
    }

    child.complexity = std::clamp(child.complexity + rng.nextBipolar() * 0.25f * evo, 0.05f, 1.0f);
    child.energy = std::clamp(child.energy + rng.nextBipolar() * 0.2f * evo, 0.05f, 1.0f);
    child.name = source.name + " v" + std::to_string(child.generation + 1);
    child.createdEpoch = GlitchDna::currentEpochSeconds();
    child.recomputeSignature();
    return child;
}

GlitchDna DnaEvolutionEngine::fuse(const GlitchDna& a,
                                   const GlitchDna& b,
                                   FusionMode mode,
                                   uint64_t newSeed) const
{
    SeededRng rng(newSeed);
    float weightB = 0.5f;
    float chaosJitter = 0.0f;

    switch (mode)
    {
        case FusionMode::Balanced:     weightB = 0.5f; break;
        case FusionMode::DominantA:    weightB = 0.25f; break;
        case FusionMode::DominantB:    weightB = 0.75f; break;
        case FusionMode::Random:       weightB = rng.range(0.15f, 0.85f); break;
        case FusionMode::Musical:      weightB = 0.45f; chaosJitter = 0.08f; break;
        case FusionMode::Experimental: weightB = 0.5f; chaosJitter = 0.25f; break;
        case FusionMode::Chaos:        weightB = 0.5f; chaosJitter = 0.55f; break;
        default:                       weightB = 0.5f; break;
    }

    auto pickFromB = [&]() { return rng.chance(weightB); };
    auto blendF = [&](float va, float vb, float lo, float hi) {
        float t = (mode == FusionMode::Random) ? rng.nextFloat() : weightB;
        float v = va * (1.0f - t) + vb * t;
        if (chaosJitter > 0.0f) v += rng.nextBipolar() * chaosJitter * (hi - lo);
        return std::clamp(v, lo, hi);
    };

    GlitchDna child = pickFromB() ? b : a;
    child.id.clear();
    child.parentASignature = a.signature;
    child.parentBSignature = b.signature;
    child.generation = std::max(a.generation, b.generation) + 1;
    child.randomSeed = newSeed;
    child.name = a.name.substr(0, 10) + " × " + b.name.substr(0, 10);
    child.bpm = std::round(blendF(a.bpm, b.bpm, 60.0f, 190.0f));
    child.energy = blendF(a.energy, b.energy, 0.05f, 1.0f);
    child.complexity = blendF(a.complexity, b.complexity, 0.05f, 1.0f);
    child.swing = blendF(a.swing, b.swing, 0.0f, 1.0f);
    child.shuffle = blendF(a.shuffle, b.shuffle, 0.0f, 1.0f);
    child.grooveAmount = blendF(a.grooveAmount, b.grooveAmount, 0.0f, 1.0f);
    child.humanization = blendF(a.humanization, b.humanization, 0.0f, 1.0f);
    child.gateLength = blendF(a.gateLength, b.gateLength, 0.1f, 1.0f);
    child.timeStretch = blendF(a.timeStretch, b.timeStretch, 0.5f, 2.0f);
    child.grainSizeMs = blendF(a.grainSizeMs, b.grainSizeMs, 10.0f, 180.0f);
    child.reverseProbability = blendF(a.reverseProbability, b.reverseProbability, 0.0f, 1.0f);
    child.pitchVariation = blendF(a.pitchVariation, b.pitchVariation, 0.0f, 1.0f);
    child.repeatIntensity = blendF(a.repeatIntensity, b.repeatIntensity, 0.0f, 1.0f);

    if (mode == FusionMode::Musical)
    {
        // Keep groove/timing from A, texture/FX/repeats from B
        child.swing = a.swing;
        child.grooveAmount = a.grooveAmount;
        child.seqLength = a.seqLength;
        child.fxOrder = b.fxOrder;
        child.fxSlots = b.fxSlots;
    }
    else
    {
        child.fxOrder = pickFromB() ? b.fxOrder : a.fxOrder;
        for (int i = 0; i < kNumEffects; ++i)
            child.fxSlots[static_cast<size_t>(i)] = pickFromB() ? b.fxSlots[static_cast<size_t>(i)] : a.fxSlots[static_cast<size_t>(i)];
    }

    // Crossover sequencer steps
    for (int i = 0; i < kNumSequencerSteps; ++i)
    {
        const bool fromB = (mode == FusionMode::Musical) ? (i % 4 == 2 || i % 4 == 3) : pickFromB();
        auto step = fromB ? b.sequencerSteps[static_cast<size_t>(i)] : a.sequencerSteps[static_cast<size_t>(i)];
        if (chaosJitter > 0.2f && rng.chance(chaosJitter))
        {
            step.reverse = !step.reverse;
            step.glitchMode = static_cast<GlitchMode>(rng.rangeInt(0, static_cast<int>(GlitchMode::Count) - 1));
        }
        child.sequencerSteps[static_cast<size_t>(i)] = step;
    }

    // Crossover MIDI key mappings
    for (int k = 0; k < kNumMidiKeys; ++k)
        child.keyMappings[static_cast<size_t>(k)] = pickFromB() ? b.keyMappings[static_cast<size_t>(k)] : a.keyMappings[static_cast<size_t>(k)];

    // Blend Macros
    for (int m = 0; m < kNumMacros; ++m)
        child.macros.values[static_cast<size_t>(m)] = blendF(a.macros.values[static_cast<size_t>(m)], b.macros.values[static_cast<size_t>(m)], 0.0f, 1.0f);

    // Combine tags uniquely
    child.tags = a.tags;
    for (const auto& t : b.tags)
        if (std::find(child.tags.begin(), child.tags.end(), t) == child.tags.end())
            child.tags.push_back(t);

    child.lockedTraits = 0;
    child.createdEpoch = GlitchDna::currentEpochSeconds();
    child.recomputeSignature();
    return child;
}

float DnaEvolutionEngine::computeSimilarity(const GlitchDna& a, const GlitchDna& b) noexcept
{
    float score = 0.0f;
    float weight = 0.0f;

    auto cmpF = [&](float va, float vb, float span, float w) {
        score += (1.0f - std::clamp(std::abs(va - vb) / std::max(0.001f, span), 0.0f, 1.0f)) * w;
        weight += w;
    };

    cmpF(a.swing, b.swing, 1.0f, 1.0f);
    cmpF(a.grooveAmount, b.grooveAmount, 1.0f, 1.0f);
    cmpF(a.humanization, b.humanization, 1.0f, 1.0f);
    cmpF(a.reverseProbability, b.reverseProbability, 1.0f, 1.5f);
    cmpF(a.pitchVariation, b.pitchVariation, 1.0f, 1.5f);
    cmpF(a.repeatIntensity, b.repeatIntensity, 1.0f, 1.5f);
    cmpF(a.energy, b.energy, 1.0f, 1.0f);
    cmpF(a.complexity, b.complexity, 1.0f, 1.0f);

    int sameSteps = 0;
    for (int i = 0; i < kNumSequencerSteps; ++i)
    {
        const auto& sa = a.sequencerSteps[static_cast<size_t>(i)];
        const auto& sb = b.sequencerSteps[static_cast<size_t>(i)];
        if (sa.active == sb.active && sa.sliceIndex == sb.sliceIndex)
            ++sameSteps;
    }
    score += (static_cast<float>(sameSteps) / static_cast<float>(kNumSequencerSteps)) * 4.0f;
    weight += 4.0f;

    return weight > 0.0f ? std::clamp(score / weight, 0.0f, 1.0f) : 1.0f;
}

} // namespace glitchwiz
