#include "AI/AiGlitchEngine.h"
#include "Core/SeededRng.h"

#include <algorithm>
#include <cmath>

namespace glitchwiz
{

AiGlitchEngine::AiReport AiGlitchEngine::inspectSample(const SampleAnalysis& analysis,
                                                       const std::vector<SliceInfo>& slices) const
{
    AiReport report;
    for (const auto& s : slices)
    {
        if (s.isVocalPhrase) ++report.vocalSliceCount;
        if (s.transientScore > 0.55f && !s.isSilent) ++report.transientSliceCount;
    }

    report.energyRating = std::clamp(analysis.averageEnergy * 1.15f + (1.0f - analysis.silenceRatio) * 0.2f, 0.0f, 1.0f);
    report.grooveRating = std::clamp(analysis.grooveFactor * 1.4f, 0.0f, 1.0f);
    report.complexityRating = std::clamp(static_cast<float>(slices.size()) / 24.0f, 0.1f, 1.0f);

    if (analysis.estimatedBpm >= 160.0f)
    {
        report.styleDetected = "High-Energy Break / Hyperpop";
        report.suggestedGenre = "Drum & Bass";
    }
    else if (analysis.estimatedBpm >= 136.0f)
    {
        report.styleDetected = (report.vocalSliceCount > 2) ? "Vocal Future Bass / Trap" : "Peak Club Glitch";
        report.suggestedGenre = (report.vocalSliceCount > 2) ? "Future Bass" : "Trap";
    }
    else if (analysis.estimatedBpm >= 115.0f)
    {
        report.styleDetected = (report.vocalSliceCount > 2) ? "Melodic House Vocal" : "Groove Electro";
        report.suggestedGenre = "House";
    }
    else
    {
        report.styleDetected = "Ambient / LoFi Vocal Chop";
        report.suggestedGenre = "Ambient";
    }

    return report;
}

GlitchDna AiGlitchEngine::generateMusicalGlitch(const SampleAnalysis& analysis,
                                                const std::vector<SliceInfo>& slices,
                                                SequencerEngine& sequencer,
                                                MidiProcessor& midi,
                                                const std::array<EffectSlotParams, kNumEffects>& currentFx,
                                                const std::array<int, kNumEffects>& fxOrder,
                                                uint64_t seed) const
{
    SeededRng rng(seed);
    const auto report = inspectSample(analysis, slices);

    // Rank slices into musical roles: punchy anchors (transients), melodic body (vocal phrases), fills
    std::vector<int> anchors;
    std::vector<int> vocals;
    std::vector<int> allActive;

    for (const auto& s : slices)
    {
        if (s.isSilent && slices.size() > 2) continue;
        allActive.push_back(s.index);
        if (s.transientScore >= 0.52f) anchors.push_back(s.index);
        if (s.isVocalPhrase) vocals.push_back(s.index);
    }

    if (allActive.empty())
    {
        const int n = std::max(1, static_cast<int>(slices.size()));
        for (int i = 0; i < n; ++i) allActive.push_back(i);
    }
    if (anchors.empty()) anchors = allActive;
    if (vocals.empty()) vocals = allActive;

    auto pick = [&](const std::vector<int>& pool) {
        return pool[static_cast<size_t>(rng.rangeInt(0, static_cast<int>(pool.size()) - 1))];
    };

    // Build a structured 32-step call-and-response vocal chop groove
    // Motif A (steps 0..7), Variation A' (8..15), Motif B (16..23), Turnaround Fill (24..31)
    std::array<SequencerStep, kNumSequencerSteps> steps {};
    const int anchor0 = pick(anchors);
    const int anchor1 = pick(anchors);
    const int vox0 = pick(vocals);
    const int vox1 = pick(vocals);
    const int vox2 = pick(vocals);

    const bool highEnergy = (report.energyRating > 0.62f);
    const float swing = std::clamp(analysis.grooveFactor * 0.42f, 0.0f, 0.35f);
    sequencer.setSwing(swing);
    sequencer.setPatternLength(highEnergy ? 32 : 16);

    static constexpr float kPentatonic[] = { 0.0f, 0.0f, 3.0f, 5.0f, 7.0f, 12.0f, -5.0f };

    for (int i = 0; i < kNumSequencerSteps; ++i)
    {
        SequencerStep st;
        const int barPos = i % 8;
        const bool isFill = (i >= 12 && i <= 15) || (i >= 28);

        if (barPos == 0)
        {
            st.active = true;
            st.sliceIndex = (i % 16 == 0) ? anchor0 : anchor1;
            st.volume = 0.96f;
            st.gate = 0.9f;
        }
        else if (barPos == 3 || barPos == 6)
        {
            st.active = true;
            st.sliceIndex = (barPos == 3) ? vox0 : vox1;
            st.volume = 0.85f;
            st.pan = (barPos == 3) ? -0.32f : 0.32f;
            st.gate = 0.78f;
        }
        else if (barPos == 4)
        {
            st.active = true;
            st.sliceIndex = vox2;
            st.pitchSemitones = kPentatonic[rng.rangeInt(0, 6)];
            st.volume = 0.88f;
        }
        else if (isFill)
        {
            st.active = rng.chance(0.88f);
            st.sliceIndex = pick(allActive);
            st.repeatCount = (i % 2 == 1) ? (highEnergy ? 8 : 4) : 2;
            st.repeatMode = (i == 15 || i == 31) ? RepeatMode::MachineGun : RepeatMode::Ratchet;
            st.reverse = (i == 14 || i == 30);
            st.glitchMode = (i == 15 || i == 31) ? GlitchMode::TapeStop : GlitchMode::Stutter;
            st.stutterAmount = 0.68f;
            st.volume = 0.76f + (barPos * 0.025f);
            st.pan = rng.nextBipolar() * 0.55f;
        }
        else
        {
            st.active = rng.chance(highEnergy ? 0.52f : 0.32f);
            st.sliceIndex = pick(vocals);
            st.volume = rng.range(0.55f, 0.82f);
            st.gate = rng.range(0.45f, 0.85f);
            st.pan = rng.nextBipolar() * 0.35f;
        }

        // Gentle humanization tied to dynamic groove analysis
        st.humanizeMs = rng.range(0.0f, 10.0f * (0.3f + report.grooveRating));
        st.probability = isFill ? 0.92f : (barPos == 0 ? 1.0f : rng.range(0.75f, 1.0f));
        steps[static_cast<size_t>(i)] = st;
    }

    sequencer.setSteps(steps);
    midi.generateKeyMappings(slices, seed ^ 0xA1B2C3D4E5F60718ULL, 0.85f, true, true);

    // Tailor FX slots subtly to detected style
    auto fx = currentFx;
    fx[static_cast<size_t>(EffectType::Reverb)].enabled = true;
    fx[static_cast<size_t>(EffectType::Reverb)].mix = highEnergy ? 0.22f : 0.42f;
    fx[static_cast<size_t>(EffectType::Delay)].enabled = true;
    fx[static_cast<size_t>(EffectType::Delay)].mix = 0.26f;
    fx[static_cast<size_t>(EffectType::StereoWidth)].enabled = true;
    fx[static_cast<size_t>(EffectType::StereoWidth)].param1 = 0.68f;
    if (highEnergy)
    {
        fx[static_cast<size_t>(EffectType::Compressor)].enabled = true;
        fx[static_cast<size_t>(EffectType::Compressor)].mix = 0.65f;
    }
    else
    {
        fx[static_cast<size_t>(EffectType::TapeSaturation)].enabled = true;
        fx[static_cast<size_t>(EffectType::TapeSaturation)].mix = 0.45f;
    }

    GlitchDna dna;
    dna.name = "AI " + report.suggestedGenre + " Chop";
    dna.genre = report.suggestedGenre;
    dna.mood = highEnergy ? "Energetic" : "Dreamy";
    dna.folder = "AI Generated";
    dna.collection = "AI Sessions";
    dna.colorLabel = "#A855F7";
    dna.tags = { report.suggestedGenre, "Vocal", "Glitch", "AI" };
    dna.randomSeed = seed;
    dna.sliceSelection = allActive;
    dna.sliceOrder = vocals;
    dna.bpm = analysis.estimatedBpm > 60.0f ? analysis.estimatedBpm : 128.0f;
    dna.energy = report.energyRating;
    dna.complexity = report.complexityRating;
    dna.grooveAmount = report.grooveRating;
    dna.swing = swing;
    dna.humanization = 0.22f + report.grooveRating * 0.3f;
    dna.reverseProbability = 0.22f;
    dna.repeatIntensity = highEnergy ? 0.55f : 0.3f;
    dna.glitchMode = highEnergy ? GlitchMode::Stutter : GlitchMode::TapeStop;
    dna.seqLength = sequencer.getPatternLength();
    dna.sequencerSteps = steps;
    dna.keyMappings = midi.getAllKeyMappings();
    dna.fxOrder = fxOrder;
    dna.fxSlots = fx;
    dna.aiEstimatedBpm = analysis.estimatedBpm;
    dna.aiSilenceRatio = analysis.silenceRatio;
    dna.aiAverageEnergy = analysis.averageEnergy;
    dna.aiDynamicRangeDb = analysis.dynamicRangeDb;
    dna.aiGrooveFactor = analysis.grooveFactor;
    dna.createdEpoch = GlitchDna::currentEpochSeconds();
    dna.recomputeSignature();
    return dna;
}

} // namespace glitchwiz
