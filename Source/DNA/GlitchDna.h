#pragma once

#include "Core/Types.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace glitchwiz
{

/**
 * Complete Glitch DNA™ object storing the entire musical identity
 * of any generated pattern independently from presets.
 */
struct GlitchDna
{
    // Identity & Browser Metadata
    std::string id;                // Unique UUID-like ID
    std::string signature;         // Human-readable DNA Signature (e.g., "GW-A3F1-98C2-04")
    std::string name = "Untitled DNA";
    std::string genre = "Glitch";
    std::string mood = "Experimental";
    std::string musicalKey = "C";
    std::string scale = "Minor";
    std::string folder = "Factory";
    std::string collection = "Core Glitch";
    std::string colorLabel = "#00E5FF";
    std::vector<std::string> tags;
    float bpm = 128.0f;
    float energy = 0.65f;          // 0..1
    float complexity = 0.55f;      // 0..1
    int starRating = 4;            // 0..5
    bool favorite = false;
    int useCount = 0;
    int64_t lastUsedEpoch = 0;
    int64_t createdEpoch = 0;
    std::string parentASignature;
    std::string parentBSignature;
    int generation = 0;

    // Trait Lock bitmask (DnaTraitBit)
    uint32_t lockedTraits = 0;

    // Core DNA Genes
    uint64_t randomSeed = 0x517CC1B727220A95ULL;
    std::vector<int> sliceSelection;
    std::vector<int> sliceOrder;
    PlaybackSpeed baseSpeed = PlaybackSpeed::S_1x;
    SpeedMode speedMode = SpeedMode::Normal;
    GlitchMode glitchMode = GlitchMode::None;

    // Timing / Groove / Humanization
    float swing = 0.0f;            // 0..1
    float shuffle = 0.0f;          // 0..1
    bool triplets = false;
    float grooveAmount = 0.25f;    // 0..1
    float humanization = 0.15f;    // 0..1
    float gateLength = 0.8f;       // 0..1
    float timeStretch = 1.0f;      // 0.25..4.0
    float grainSizeMs = 45.0f;

    // Musical Probabilities & Variation
    float reverseProbability = 0.2f;
    float pitchVariation = 0.35f;
    float globalPitchSemitones = 0.0f;
    float velocityCurve = 0.7f;    // 0..1
    float velocityMin = 0.35f;
    float velocityMax = 1.0f;
    float globalProbability = 0.9f;
    float repeatIntensity = 0.25f;
    RepeatMode repeatMode = RepeatMode::Ratchet;

    // Sequencer & MIDI Key Sequences
    int seqLength = 16;
    std::array<SequencerStep, kNumSequencerSteps> sequencerSteps {};
    std::array<KeySequence, kNumMidiKeys> keyMappings {};

    // FX Routing & Parameters
    std::array<int, kNumEffects> fxOrder {};
    std::array<EffectSlotParams, kNumEffects> fxSlots {};

    // Macros & Assignments
    MacroValues macros {};
    std::array<std::string, kNumMacros> macroAssignments {
        "Random Amount", "Chaos", "Density", "Speed",
        "Pitch", "Reverse Chance", "Repeat Amount", "FX Mix"
    };

    // AI Analysis Summary snapshot
    float aiEstimatedBpm = 120.0f;
    float aiSilenceRatio = 0.0f;
    float aiAverageEnergy = 0.5f;
    float aiDynamicRangeDb = 12.0f;
    float aiGrooveFactor = 0.5f;

    // Compute deterministic unique DNA Signature hash from genetic traits
    void recomputeSignature();
    bool isTraitLocked(DnaTraitBit bit) const noexcept { return (lockedTraits & bit) != 0; }
    void setTraitLocked(DnaTraitBit bit, bool locked) noexcept
    {
        if (locked) lockedTraits |= bit;
        else lockedTraits &= ~bit;
    }

    // Dependency-free JSON export/import for cross-project sharing
    std::string toJson() const;
    static bool fromJson(const std::string& json, GlitchDna& outDna);

    static std::string generateUuid(uint64_t seed);
    static int64_t currentEpochSeconds();
};

} // namespace glitchwiz
