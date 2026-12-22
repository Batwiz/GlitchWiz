#include "AI/AiGlitchEngine.h"
#include "Audio/GlitchVoice.h"
#include "Audio/SliceDetector.h"
#include "DNA/DnaBrowser.h"
#include "DNA/DnaEngine.h"
#include "DNA/DnaEvolutionEngine.h"
#include "DNA/GlitchDna.h"
#include "DSP/DspEngine.h"
#include "Midi/MidiProcessor.h"
#include "Presets/PresetManager.h"
#include "Random/RandomEngine.h"
#include "Sequencer/SequencerEngine.h"

#include <cmath>
#include <iostream>
#include <vector>

using namespace glitchwiz;

static int gPassed = 0;
static int gFailed = 0;

#define EXPECT(cond, msg)                                                      \
    do {                                                                       \
        if (cond) {                                                            \
            ++gPassed;                                                         \
        } else {                                                               \
            ++gFailed;                                                         \
            std::cerr << "[FAIL] " << msg << " (line " << __LINE__ << ")\n";   \
        }                                                                      \
    } while (0)

int main()
{
    std::cout << "=== GlitchWiz C++20 Verification Suite ===\n";

    // 1. Synthesize test audio with vocal-like bursts and silence gaps
    constexpr double kSr = 44100.0;
    constexpr int64_t kFrames = static_cast<int64_t>(kSr * 2.5);
    std::vector<float> L(static_cast<size_t>(kFrames), 0.0f);
    std::vector<float> R(static_cast<size_t>(kFrames), 0.0f);

    const double burstStarts[] = { 0.05, 0.45, 0.90, 1.35, 1.85 };
    for (double bs : burstStarts)
    {
        const int64_t i0 = static_cast<int64_t>(bs * kSr);
        const int64_t i1 = std::min(kFrames, i0 + static_cast<int64_t>(0.24 * kSr));
        for (int64_t i = i0; i < i1; ++i)
        {
            const double t = static_cast<double>(i - i0) / kSr;
            const double env = std::exp(-t * 6.0);
            const float v = static_cast<float>(std::sin(2.0 * 3.14159265 * 280.0 * t) * env * 0.85);
            L[static_cast<size_t>(i)] = v;
            R[static_cast<size_t>(i)] = v * 0.9f;
        }
    }

    // Test SliceDetector
    SliceDetector detector;
    auto analysis = detector.analyze(L.data(), R.data(), kFrames, kSr);
    EXPECT(analysis.transients.size() >= 3, "Transient detector found bursts");
    EXPECT(!analysis.silentRegions.empty(), "Silence detector found gaps");
    EXPECT(!analysis.vocalPhrases.empty(), "Vocal phrase detector found phrases");
    auto slices = detector.createSlices(L.data(), R.data(), kFrames, kSr, analysis);
    EXPECT(slices.size() >= 4, "Created multiple slices from analysis");

    // Manual slice editing
    const size_t beforeCount = slices.size();
    const int added = SliceDetector::addSliceAt(slices, slices[0].startSample + 2000, kFrames, kSr);
    if (added >= 0)
    {
        EXPECT(slices.size() == beforeCount + 1, "Manual slice split added slice");
        EXPECT(SliceDetector::removeSlice(slices, added), "Manual slice remove succeeded");
        EXPECT(slices.size() == beforeCount, "Manual slice count restored");
    }

    // 2. Test MidiProcessor
    MidiProcessor midi;
    midi.generateKeyMappings(slices, 0xCAFEBABEULL, 1.0f, true, true);
    const auto& seqC3 = midi.getSequenceForNote(60);
    const auto& seqD3 = midi.getSequenceForNote(62);
    bool diff = false;
    for (int i = 0; i < kMaxKeySequenceLen; ++i)
        if (seqC3.slices[static_cast<size_t>(i)] != seqD3.slices[static_cast<size_t>(i)])
            diff = true;
    EXPECT(diff, "C3 and D3 have unique randomized slice sequences");
    midi.startMidiLearn("macro2Chaos");
    EXPECT(midi.handleController(21) == "macro2Chaos", "MIDI Learn binds CC21 to macro2Chaos");
    EXPECT(midi.handleController(21) == "macro2Chaos", "MIDI CC21 recalls bound parameter");
    EXPECT(MidiProcessor::noteNumberToName(60) == "C4", "MIDI note name conversion works");

    // 3. Test SequencerEngine
    SequencerEngine seq;
    seq.setPatternLength(32);
    seq.copyPattern();
    seq.clearPattern();
    EXPECT(!seq.getStep(0).active, "Clear pattern deactivated step 0");
    seq.pastePattern();
    EXPECT(seq.getStep(0).active, "Paste pattern restored step 0");
    seq.setSwing(0.4f);
    EXPECT(seq.getStepDurationSamples(128.0, kSr, 0) > seq.getStepDurationSamples(128.0, kSr, 1), "Swing stretches even step vs odd step");
    seq.setTriplets(true);
    EXPECT(seq.getStepDurationBeats() < 0.2, "Triplets mode shortens step beats");
    seq.randomizePattern(slices, 42, 0.9f, true, true);

    // 4. Test all 16 reorderable DSP effects
    DspEngine dsp;
    dsp.prepare(kSr, 512);
    std::vector<float> bufL(512), bufR(512);
    for (int i = 0; i < 512; ++i)
    {
        bufL[static_cast<size_t>(i)] = std::sin(static_cast<float>(i) * 0.1f) * 0.5f;
        bufR[static_cast<size_t>(i)] = std::cos(static_cast<float>(i) * 0.1f) * 0.5f;
    }
    for (int e = 0; e < kNumEffects; ++e)
    {
        auto& ep = dsp.getEffectParams(static_cast<EffectType>(e));
        ep.enabled = true;
        ep.mix = 0.65f;
    }
    dsp.moveSlot(15, 0);
    EXPECT(dsp.getOrder()[0] == 15, "DSP rack moveSlot reorders signal chain");
    dsp.process(bufL.data(), bufR.data(), 512, 1.0f);
    bool finiteOk = true;
    for (int i = 0; i < 512; ++i)
        if (!std::isfinite(bufL[static_cast<size_t>(i)]) || !std::isfinite(bufR[static_cast<size_t>(i)]))
            finiteOk = false;
    EXPECT(finiteOk, "All 16 DSP effects produce finite output with zero NaN/Inf");

    // 5. Test GlitchVoice across all glitch modes
    GlitchVoice voice;
    bool voiceFinite = true;
    for (int gm = 0; gm < static_cast<int>(GlitchMode::Count); ++gm)
    {
        GlitchVoice::TriggerParams tp;
        tp.slice = slices.front();
        tp.glitchMode = static_cast<GlitchMode>(gm);
        tp.repeatCount = 4;
        tp.repeatMode = static_cast<RepeatMode>(gm % 4);
        tp.speedOverride = static_cast<PlaybackSpeed>(gm % static_cast<int>(PlaybackSpeed::Count));
        tp.stepDurationSamples = 2048.0;
        voice.start(tp, kSr, kSr);
        for (int i = 0; i < 256; ++i)
        {
            float oL = 0.0f, oR = 0.0f;
            voice.renderSample(L.data(), R.data(), kFrames, slices, oL, oR);
            if (!std::isfinite(oL) || !std::isfinite(oR)) voiceFinite = false;
        }
    }
    EXPECT(voiceFinite, "GlitchVoice renders all 14 glitch modes cleanly without NaN");

    // 6. Test Glitch DNA™, Trait Locks, Evolution 0-100%, Fusion, Undo/Redo, JSON round-trip
    DnaEngine dnaEngine;
    const auto baseDna = dnaEngine.getCurrent();
    EXPECT(baseDna.signature.rfind("GW-", 0) == 0, "DNA signature has GW- prefix");

    // JSON round-trip
    const std::string json = baseDna.toJson();
    GlitchDna restored;
    EXPECT(GlitchDna::fromJson(json, restored), "DNA JSON deserialization succeeds");
    EXPECT(restored.signature == baseDna.signature, "DNA JSON preserves signature");
    EXPECT(restored.name == baseDna.name, "DNA JSON preserves name");

    // 0% evolution = identical
    auto evo0 = dnaEngine.getEvolutionEngine().mutate(baseDna, 0.0f, slices, 999);
    EXPECT(evo0.signature == baseDna.signature, "0% Evolution leaves DNA identical");

    // Trait locks strictly preserve locked traits during 100% mutation!
    GlitchDna lockedSrc = baseDna;
    lockedSrc.setTraitLocked(TraitGroove, true);
    lockedSrc.setTraitLocked(TraitPitch, true);
    lockedSrc.swing = 0.37f;
    lockedSrc.sequencerSteps[0].pitchSemitones = 7.0f;
    auto mutated = dnaEngine.getEvolutionEngine().mutate(lockedSrc, 1.0f, slices, 777777);
    EXPECT(std::abs(mutated.swing - 0.37f) < 1e-4f, "Locked Groove trait preserved during 100% mutation");
    EXPECT(std::abs(mutated.sequencerSteps[0].pitchSemitones - 7.0f) < 1e-4f, "Locked Pitch trait preserved during 100% mutation");
    EXPECT(mutated.generation == lockedSrc.generation + 1, "Mutation increments generation");

    // DNA Fusion across all 7 modes
    const auto& lib = dnaEngine.getLibrary();
    EXPECT(lib.size() >= 8, "Factory Glitch DNA library populated");
    for (int fm = 0; fm < static_cast<int>(FusionMode::Count); ++fm)
    {
        auto child = dnaEngine.fuseIntoCurrent(lib[0], lib[1], static_cast<FusionMode>(fm), 1000 + fm);
        EXPECT(child.parentASignature == lib[0].signature, "Fusion records Parent A signature");
        EXPECT(child.parentBSignature == lib[1].signature, "Fusion records Parent B signature");
        EXPECT(!child.signature.empty(), "Fusion generates child signature");
    }

    // Undo / Redo history
    const auto sigBeforeUndo = dnaEngine.getCurrent().signature;
    EXPECT(dnaEngine.undo(), "DNA Undo succeeds");
    EXPECT(dnaEngine.getCurrent().signature != sigBeforeUndo, "DNA Undo changes active DNA");
    EXPECT(dnaEngine.redo(), "DNA Redo succeeds");
    EXPECT(dnaEngine.getCurrent().signature == sigBeforeUndo, "DNA Redo restores DNA");

    // Browser query
    DnaFilter filter;
    filter.tag = "Trap";
    auto trapResults = DnaBrowser::query(dnaEngine.getLibrary(), filter);
    EXPECT(!trapResults.empty(), "DNA Browser tag filter finds Trap DNA");
    filter.tag.clear();
    filter.favoritesOnly = true;
    auto favResults = DnaBrowser::query(dnaEngine.getLibrary(), filter);
    EXPECT(!favResults.empty(), "DNA Browser favorites filter works");

    // 7. Test RandomEngine & AiGlitchEngine
    RandomEngine randEng;
    RandomSettings rs;
    rs.strength = 0.75f;
    rs.seed = 0xDEADBEEF;
    auto randDna = randEng.randomizeAll(slices, seq, midi, dsp.getSlotParams(), dsp.getOrder(), rs, analysis);
    EXPECT(randDna.signature.rfind("GW-", 0) == 0, "RandomEngine outputs valid Glitch DNA");

    AiGlitchEngine ai;
    auto report = ai.inspectSample(analysis, slices);
    EXPECT(!report.styleDetected.empty(), "AI Glitch Engine detects musical style");
    auto aiDna = ai.generateMusicalGlitch(analysis, slices, seq, midi, dsp.getSlotParams(), dsp.getOrder(), 0xA1A1A1);
    EXPECT(aiDna.signature.rfind("GW-", 0) == 0, "AI Glitch Engine outputs valid Glitch DNA");

    // 8. Test PresetManager
    PresetManager pm;
    EXPECT(pm.getPresets().size() >= 7, "Factory multi-DNA presets seeded");
    const int userIdx = pm.saveUserPreset("My Vocal Hook", "Vocal", aiDna);
    EXPECT(userIdx >= 0, "User preset saved");
    const std::string pJson = pm.exportPresetJson(userIdx);
    EXPECT(pm.importPresetJson(pJson) >= 0, "Preset JSON round-trip import succeeded");
    EXPECT(pm.deleteUserPreset(userIdx), "User preset deletion succeeded");

    std::cout << "Passed: " << gPassed << "  Failed: " << gFailed << "\n";
    return gFailed == 0 ? 0 : 1;
}
