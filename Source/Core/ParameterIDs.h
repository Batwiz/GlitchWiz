#pragma once

namespace glitchwiz::params
{

// Master & Playback
inline constexpr const char* kMasterGain       = "masterGain";
inline constexpr const char* kPlayMode         = "playMode";        // 0: MIDI Slices, 1: Sequencer, 2: Hybrid
inline constexpr const char* kGlitchMode       = "glitchMode";
inline constexpr const char* kTempoSync        = "tempoSync";
inline constexpr const char* kInternalBpm      = "internalBpm";
inline constexpr const char* kSequencerActive  = "seqActive";
inline constexpr const char* kSeqLength        = "seqLength";
inline constexpr const char* kSeqSwing         = "seqSwing";
inline constexpr const char* kSeqShuffle       = "seqShuffle";
inline constexpr const char* kSeqTriplets      = "seqTriplets";
inline constexpr const char* kSeqRate          = "seqRate";         // 0: 1/8, 1: 1/16, 2: 1/32
inline constexpr const char* kPolyphony        = "polyphony";
inline constexpr const char* kGrainSizeMs      = "grainSizeMs";
inline constexpr const char* kTimeStretch      = "timeStretch";
inline constexpr const char* kGlobalPitch      = "globalPitch";
inline constexpr const char* kGateLength       = "gateLength";
inline constexpr const char* kHumanize         = "humanize";
inline constexpr const char* kRepeatMode       = "repeatMode";

// Randomization & DNA
inline constexpr const char* kRandomStrength   = "randomStrength";
inline constexpr const char* kEvolutionAmount  = "dnaEvolution";

// 8 Macro Controls
inline constexpr const char* kMacro1Random     = "macro1Random";
inline constexpr const char* kMacro2Chaos      = "macro2Chaos";
inline constexpr const char* kMacro3Density    = "macro3Density";
inline constexpr const char* kMacro4Speed      = "macro4Speed";
inline constexpr const char* kMacro5Pitch      = "macro5Pitch";
inline constexpr const char* kMacro6Reverse    = "macro6Reverse";
inline constexpr const char* kMacro7Repeat     = "macro7Repeat";
inline constexpr const char* kMacro8FxMix      = "macro8FxMix";

// Slice Detection
inline constexpr const char* kTransientSens    = "transientSens";
inline constexpr const char* kSilenceThreshDb  = "silenceThreshDb";
inline constexpr const char* kMinSliceMs       = "minSliceMs";

} // namespace glitchwiz::params
