#include "Core/ParameterLayout.h"
#include "Core/ParameterIDs.h"
#include "Core/Types.h"

namespace glitchwiz
{

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace params;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { kMasterGain, 1 }, "Master Gain",
        juce::NormalisableRange<float>(-36.0f, 6.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { kPlayMode, 1 }, "Play Mode",
        juce::StringArray { "MIDI Slices", "Sequencer", "Hybrid" }, 2));

    juce::StringArray glitchNames;
    for (int i = 0; i < static_cast<int>(GlitchMode::Count); ++i)
        glitchNames.add(glitchModeName(static_cast<GlitchMode>(i)));
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { kGlitchMode, 1 }, "Glitch Mode", glitchNames, 0));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { kTempoSync, 1 }, "Tempo Sync", true));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { kInternalBpm, 1 }, "BPM",
        juce::NormalisableRange<float>(50.0f, 220.0f, 0.1f), 128.0f));
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { kSequencerActive, 1 }, "Sequencer Active", false));
    layout.add(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID { kSeqLength, 1 }, "Seq Length", 1, kNumSequencerSteps, 16));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { kSeqSwing, 1 }, "Swing",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.1f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { kSeqShuffle, 1 }, "Shuffle",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { kSeqTriplets, 1 }, "Triplets", false));
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { kSeqRate, 1 }, "Seq Rate",
        juce::StringArray { "1/8", "1/16", "1/32" }, 1));

    layout.add(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID { kPolyphony, 1 }, "Polyphony", 1, kMaxVoices, 12));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { kGrainSizeMs, 1 }, "Grain Size",
        juce::NormalisableRange<float>(10.0f, 200.0f, 0.5f), 45.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms")));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { kTimeStretch, 1 }, "Time Stretch",
        juce::NormalisableRange<float>(0.25f, 4.0f, 0.01f), 1.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { kGlobalPitch, 1 }, "Pitch",
        juce::NormalisableRange<float>(-24.0f, 24.0f, 1.0f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("st")));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { kGateLength, 1 }, "Gate",
        juce::NormalisableRange<float>(0.05f, 1.0f, 0.01f), 0.85f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { kHumanize, 1 }, "Humanize",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.15f));

    juce::StringArray repNames;
    for (int i = 0; i < static_cast<int>(RepeatMode::Count); ++i)
        repNames.add(repeatModeName(static_cast<RepeatMode>(i)));
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { kRepeatMode, 1 }, "Repeat Mode", repNames, 0));

    // Random & DNA
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { kRandomStrength, 1 }, "Random Strength",
        juce::StringArray { "0%", "25%", "50%", "75%", "100%" }, 3));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { kEvolutionAmount, 1 }, "DNA Evolution",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.1f), 0.4f));

    // 8 Macro Controls
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { kMacro1Random, 1 }, "Macro 1: Random Amount", 0.0f, 1.0f, 0.65f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { kMacro2Chaos, 1 }, "Macro 2: Chaos", 0.0f, 1.0f, 0.25f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { kMacro3Density, 1 }, "Macro 3: Density", 0.0f, 1.0f, 0.72f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { kMacro4Speed, 1 }, "Macro 4: Speed", 0.0f, 1.0f, 0.50f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { kMacro5Pitch, 1 }, "Macro 5: Pitch", 0.0f, 1.0f, 0.50f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { kMacro6Reverse, 1 }, "Macro 6: Reverse Chance", 0.0f, 1.0f, 0.20f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { kMacro7Repeat, 1 }, "Macro 7: Repeat Amount", 0.0f, 1.0f, 0.28f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { kMacro8FxMix, 1 }, "Macro 8: FX Mix", 0.0f, 1.0f, 0.55f));

    // Slice Detection
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { kTransientSens, 1 }, "Transient Sensitivity", 0.0f, 1.0f, 0.55f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { kSilenceThreshDb, 1 }, "Silence Threshold",
        juce::NormalisableRange<float>(-72.0f, -12.0f, 1.0f), -42.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { kMinSliceMs, 1 }, "Min Slice Length",
        juce::NormalisableRange<float>(20.0f, 350.0f, 5.0f), 60.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms")));

    return layout;
}

} // namespace glitchwiz
