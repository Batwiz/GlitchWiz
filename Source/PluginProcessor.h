#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "AI/AiGlitchEngine.h"
#include "Audio/AudioEngine.h"
#include "Core/ParameterIDs.h"
#include "Core/ParameterLayout.h"
#include "DNA/DnaBrowser.h"
#include "DNA/DnaEngine.h"
#include "DSP/DspEngine.h"
#include "Midi/MidiProcessor.h"
#include "Presets/PresetManager.h"
#include "Random/RandomEngine.h"
#include "Sequencer/SequencerEngine.h"

#include <atomic>
#include <mutex>

namespace glitchwiz
{

/**
 * Main JUCE AudioProcessor for GlitchWiz (VST3 / AU / Standalone).
 * Connects all modular engines with full DAW automation, host transport sync,
 * Glitch DNA™ lifecycle, AI Glitch Generation, and thread-safe UI snapshots.
 */
class GlitchWizAudioProcessor final : public juce::AudioProcessor
{
public:
    GlitchWizAudioProcessor();
    ~GlitchWizAudioProcessor() override = default;

    // AudioProcessor overrides
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "GlitchWiz"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.5; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // Public Engine Access (used by GUI & automation)
    juce::AudioProcessorValueTreeState& getApvts() noexcept { return apvts_; }
    AudioEngine& getAudioEngine() noexcept { return audioEngine_; }
    MidiProcessor& getMidiProcessor() noexcept { return midiProcessor_; }
    SequencerEngine& getSequencer() noexcept { return sequencer_; }
    DspEngine& getDspEngine() noexcept { return dspEngine_; }
    RandomEngine& getRandomEngine() noexcept { return randomEngine_; }
    AiGlitchEngine& getAiEngine() noexcept { return aiEngine_; }
    DnaEngine& getDnaEngine() noexcept { return dnaEngine_; }
    PresetManager& getPresetManager() noexcept { return presetManager_; }

    // High-level creative actions
    bool loadSampleFromFile(const juce::File& file);
    void reanalyzeSample();
    void triggerRandomize();
    void triggerAiGenerate();
    void mutateDna(float evolutionAmount);
    void fuseDna(const GlitchDna& parentA, const GlitchDna& parentB, FusionMode mode);
    void applyDnaToEngines(const GlitchDna& dna);
    void captureCurrentStateIntoDna(GlitchDna& dna) const;
    void undoDna();
    void redoDna();
    void loadPreset(int index);
    void saveUserPreset(const juce::String& name, const juce::String& category);
    void auditionSlice(int sliceIndex);
    void auditionMidiNote(int midiNote);

    double getCurrentBpm() const noexcept { return currentBpm_.load(std::memory_order_relaxed); }
    int getDisplayStep() const noexcept { return displayStep_.load(std::memory_order_relaxed); }
    int getLastMidiNote() const noexcept { return lastMidiNote_.load(std::memory_order_relaxed); }
    juce::String getLastAiReport() const;
    uint32_t getStateRevision() const noexcept { return stateRevision_.load(std::memory_order_relaxed); }
    void bumpStateRevision() noexcept { stateRevision_.fetch_add(1, std::memory_order_relaxed); }

    std::recursive_mutex& getEngineLock() noexcept { return engineLock_; }

private:
    float getParamFloat(const char* id) const noexcept;
    int getParamChoice(const char* id) const noexcept;
    bool getParamBool(const char* id) const noexcept;
    uint64_t nextSeed() noexcept;
    SliceDetectionConfig currentSliceConfig() const noexcept;

    juce::AudioProcessorValueTreeState apvts_;
    std::recursive_mutex engineLock_;

    AudioEngine audioEngine_;
    MidiProcessor midiProcessor_;
    SequencerEngine sequencer_;
    DspEngine dspEngine_;
    RandomEngine randomEngine_;
    AiGlitchEngine aiEngine_;
    DnaEngine dnaEngine_;
    PresetManager presetManager_;

    double sampleRate_ = 44100.0;
    double stepSamplesRemaining_ = 0.0;
    std::atomic<double> currentBpm_ { 128.0 };
    std::atomic<int> displayStep_ { 0 };
    std::atomic<int> lastMidiNote_ { 60 };
    std::atomic<uint64_t> seedCounter_ { 0x9E3779B97F4A7C15ULL };
    std::atomic<uint32_t> stateRevision_ { 1 };

    mutable std::mutex reportMutex_;
    juce::String lastAiReport_ { "Ready — Drag & drop WAV / AIFF / FLAC / MP3 or hit AI Generate." };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GlitchWizAudioProcessor)
};

} // namespace glitchwiz
