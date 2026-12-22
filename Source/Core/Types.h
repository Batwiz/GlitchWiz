#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace glitchwiz
{

inline constexpr int kMaxSlices = 64;
inline constexpr int kNumSequencerSteps = 32;
inline constexpr int kNumMidiKeys = 128;
inline constexpr int kMaxKeySequenceLen = 8;
inline constexpr int kNumMacros = 8;
inline constexpr int kNumEffects = 16;
inline constexpr int kMaxVoices = 16;

enum class PlaybackSpeed : int
{
    S_1_64 = 0,
    S_1_32,
    S_1_16,
    S_1_8,
    S_1_4,
    S_1_2,
    S_1x,
    S_2x,
    S_4x,
    Count
};

inline double playbackSpeedToRatio(PlaybackSpeed speed) noexcept
{
    switch (speed)
    {
        case PlaybackSpeed::S_1_64: return 1.0 / 64.0;
        case PlaybackSpeed::S_1_32: return 1.0 / 32.0;
        case PlaybackSpeed::S_1_16: return 1.0 / 16.0;
        case PlaybackSpeed::S_1_8:  return 1.0 / 8.0;
        case PlaybackSpeed::S_1_4:  return 1.0 / 4.0;
        case PlaybackSpeed::S_1_2:  return 1.0 / 2.0;
        case PlaybackSpeed::S_1x:   return 1.0;
        case PlaybackSpeed::S_2x:   return 2.0;
        case PlaybackSpeed::S_4x:   return 4.0;
        case PlaybackSpeed::Count:
        default:                    return 1.0;
    }
}

inline const char* playbackSpeedName(PlaybackSpeed speed) noexcept
{
    static constexpr const char* kNames[] = {
        "1/64", "1/32", "1/16", "1/8", "1/4", "1/2", "1x", "2x", "4x"
    };
    const int idx = static_cast<int>(speed);
    return (idx >= 0 && idx < static_cast<int>(PlaybackSpeed::Count)) ? kNames[idx] : "1x";
}

enum class SpeedMode : int
{
    Normal = 0,
    Reverse,
    TapeSlow,
    TapeSpeedUp,
    GranularStretch,
    TimeStretch,
    Count
};

inline const char* speedModeName(SpeedMode mode) noexcept
{
    static constexpr const char* kNames[] = {
        "Normal", "Reverse", "Tape Slow", "Tape Speed Up", "Granular Stretch", "Time Stretch"
    };
    const int idx = static_cast<int>(mode);
    return (idx >= 0 && idx < static_cast<int>(SpeedMode::Count)) ? kNames[idx] : "Normal";
}

enum class RepeatMode : int
{
    Ratchet = 0,
    MachineGun,
    Triplets,
    SwingRepeat,
    Count
};

inline const char* repeatModeName(RepeatMode mode) noexcept
{
    static constexpr const char* kNames[] = {
        "Ratchet", "Machine Gun", "Triplets", "Swing Repeat"
    };
    const int idx = static_cast<int>(mode);
    return (idx >= 0 && idx < static_cast<int>(RepeatMode::Count)) ? kNames[idx] : "Ratchet";
}

inline int repeatCountFromIndex(int idx) noexcept
{
    static constexpr int kCounts[] = { 1, 2, 4, 8, 16 };
    if (idx < 0) return 1;
    if (idx > 4) return 16;
    return kCounts[idx];
}

enum class GlitchMode : int
{
    None = 0,
    Reverse,
    TapeStop,
    VinylStop,
    BufferRepeat,
    Freeze,
    Granular,
    Retrigger,
    Stutter,
    Scratch,
    BeatSkip,
    RandomJump,
    Shuffle,
    ReverseLoop,
    MicroLoop,
    Count
};

inline const char* glitchModeName(GlitchMode mode) noexcept
{
    static constexpr const char* kNames[] = {
        "Clean", "Reverse", "Tape Stop", "Vinyl Stop", "Buffer Repeat",
        "Freeze", "Granular", "Retrigger", "Stutter", "Scratch",
        "Beat Skip", "Random Jump", "Shuffle", "Reverse Loop", "Micro Loop"
    };
    const int idx = static_cast<int>(mode);
    return (idx >= 0 && idx < static_cast<int>(GlitchMode::Count)) ? kNames[idx] : "Clean";
}

enum class EffectType : int
{
    Filter = 0,
    Delay,
    Reverb,
    Compressor,
    Distortion,
    Bitcrusher,
    Chorus,
    Phaser,
    Flanger,
    FrequencyShifter,
    RingModulator,
    LoFi,
    TapeSaturation,
    VinylNoise,
    StereoWidth,
    Limiter,
    Count
};

inline const char* effectTypeName(EffectType type) noexcept
{
    static constexpr const char* kNames[] = {
        "Filter", "Delay", "Reverb", "Compressor",
        "Distortion", "Bitcrusher", "Chorus", "Phaser",
        "Flanger", "Freq Shifter", "Ring Mod", "LoFi",
        "Tape Sat", "Vinyl Noise", "Stereo Width", "Limiter"
    };
    const int idx = static_cast<int>(type);
    return (idx >= 0 && idx < static_cast<int>(EffectType::Count)) ? kNames[idx] : "Filter";
}

enum class RandomStrength : int
{
    S_0 = 0,
    S_25 = 25,
    S_50 = 50,
    S_75 = 75,
    S_100 = 100
};

enum class FusionMode : int
{
    Balanced = 0,
    DominantA,
    DominantB,
    Random,
    Musical,
    Experimental,
    Chaos,
    Count
};

inline const char* fusionModeName(FusionMode mode) noexcept
{
    static constexpr const char* kNames[] = {
        "Balanced", "Dominant A", "Dominant B", "Random",
        "Musical", "Experimental", "Chaos"
    };
    const int idx = static_cast<int>(mode);
    return (idx >= 0 && idx < static_cast<int>(FusionMode::Count)) ? kNames[idx] : "Balanced";
}

enum DnaTraitBit : uint32_t
{
    TraitSliceSelection = 1u << 0,
    TraitSliceOrder     = 1u << 1,
    TraitTiming         = 1u << 2,
    TraitGroove         = 1u << 3,
    TraitFX             = 1u << 4,
    TraitPitch          = 1u << 5,
    TraitReverse        = 1u << 6,
    TraitRepeats        = 1u << 7,
    TraitSpeed          = 1u << 8,
    TraitHumanization   = 1u << 9,
    TraitAll            = 0x3FFu
};

struct SliceInfo
{
    int index = 0;
    int64_t startSample = 0;
    int64_t endSample = 0;
    float fadeInMs = 3.0f;
    float fadeOutMs = 6.0f;
    float gainDb = 0.0f;
    float pan = 0.0f;              // -1..1
    bool reverse = false;
    float pitchSemitones = 0.0f;   // -24..+24
    PlaybackSpeed speed = PlaybackSpeed::S_1x;
    SpeedMode speedMode = SpeedMode::Normal;
    float probability = 1.0f;      // 0..1
    bool locked = false;
    bool favorite = false;
    bool isSilent = false;
    bool isVocalPhrase = false;
    float transientScore = 0.5f;   // 0..1
    float peakLevel = 0.0f;        // 0..1
};

struct SampleAnalysis
{
    double sampleRate = 44100.0;
    int64_t numSamples = 0;
    int numChannels = 2;
    float estimatedBpm = 120.0f;
    float silenceRatio = 0.0f;
    float averageEnergy = 0.0f;
    float dynamicRangeDb = 0.0f;
    float grooveFactor = 0.5f;
    float peakDb = -60.0f;
    std::vector<int64_t> transients;
    std::vector<std::pair<int64_t, int64_t>> silentRegions;
    std::vector<std::pair<int64_t, int64_t>> vocalPhrases;
    std::vector<float> energyEnvelope; // Downsampled 0..1 envelope
};

struct SequencerStep
{
    bool active = true;
    int sliceIndex = 0;
    PlaybackSpeed speed = PlaybackSpeed::S_1x;
    SpeedMode speedMode = SpeedMode::Normal;
    bool reverse = false;
    int repeatCount = 1;           // 1, 2, 4, 8, 16
    RepeatMode repeatMode = RepeatMode::Ratchet;
    float gate = 0.85f;            // 0.05..1.0
    float pitchSemitones = 0.0f;   // -24..+24
    float pan = 0.0f;              // -1..1
    float volume = 0.9f;           // 0..1
    float probability = 1.0f;      // 0..1
    float humanizeMs = 0.0f;       // 0..40ms
    int jumpStep = -1;             // -1 = no jump, 0..31 target step
    bool hold = false;
    float stutterAmount = 0.0f;    // 0..1
    GlitchMode glitchMode = GlitchMode::None;
};

struct KeySequence
{
    std::array<int, kMaxKeySequenceLen> slices {};
    int length = 4;
    PlaybackSpeed speed = PlaybackSpeed::S_1x;
    float reverseChance = 0.15f;
    float pitchOffset = 0.0f;
    int repeatCount = 1;
    GlitchMode glitchMode = GlitchMode::None;
};

struct EffectSlotParams
{
    EffectType type = EffectType::Filter;
    bool enabled = false;
    float mix = 0.5f;       // 0..1
    float param1 = 0.5f;    // Generic normalized parameter 1
    float param2 = 0.5f;    // Generic normalized parameter 2
    float param3 = 0.5f;    // Generic normalized parameter 3
};

struct RandomSettings
{
    float strength = 0.75f;        // 0..1
    float reverseChance = 0.25f;
    float pitchRangeSemitones = 12.0f;
    float grainSizeMs = 45.0f;
    float gateLength = 0.75f;
    float timeStretch = 1.0f;
    float offsetMax = 0.15f;
    float humanization = 0.2f;
    float panSpread = 0.45f;
    float volumeVariation = 0.2f;
    bool avoidSilence = true;
    bool favorTransients = true;
    uint64_t seed = 0x517CC1B727220A95ULL;
};

struct MacroValues
{
    std::array<float, kNumMacros> values { 0.5f, 0.25f, 0.65f, 0.5f, 0.5f, 0.2f, 0.25f, 0.45f };
    // 0: Random Amount, 1: Chaos, 2: Density, 3: Speed, 4: Pitch, 5: Reverse Chance, 6: Repeat Amount, 7: FX Mix
};

} // namespace glitchwiz
