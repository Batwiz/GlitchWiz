#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "GUI/LookAndFeel.h"
#include "GUI/WaveformRenderer.h"
#include "GUI/SequencerView.h"
#include "GUI/DnaView.h"
#include "GUI/FxRackView.h"
#include "GUI/MacrosBar.h"

#include <array>
#include <memory>

namespace glitchwiz
{

/**
 * Flagship GlitchWiz Plugin Editor (VST3 / AU / Standalone).
 * Supports drag & drop for WAV/AIFF/FLAC/MP3, 4-tab creative workspace,
 * live MIDI key sequence pads (C3..B3), active Glitch DNA™ pill, and 8 Macros.
 */
class GlitchWizAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                            public juce::FileDragAndDropTarget,
                                            private juce::Timer
{
public:
    explicit GlitchWizAudioProcessorEditor(GlitchWizAudioProcessor& processor);
    ~GlitchWizAudioProcessorEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

    // Drag & drop support for WAV, AIFF, FLAC, MP3
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void fileDragEnter(const juce::StringArray& files, int x, int y) override;
    void fileDragExit(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;

private:
    enum class Tab { Perform = 0, Sequencer, Dna, FxRack };

    void timerCallback() override;
    void setActiveTab(Tab tab);
    void refreshPresetCombo();
    void refreshAllViews();

    GlitchWizAudioProcessor& processor_;
    ui::GlitchWizLookAndFeel lnf_;

    Tab activeTab_ = Tab::Perform;
    bool isDraggingFile_ = false;
    uint32_t lastSeenRevision_ = 0;

    // Top Header Bar
    juce::Label brandLabel_;
    juce::Label dnaPill_;
    juce::TextButton loadSampleBtn_ { "LOAD SAMPLE" };
    juce::ComboBox presetBox_;
    juce::TextButton savePresetBtn_ { "SAVE" };
    juce::ToggleButton seqPlayBtn_ { "SEQ PLAY" };
    juce::ToggleButton syncBtn_ { "SYNC" };
    juce::Label bpmLabel_;

    // Tab Switcher
    std::array<juce::TextButton, 4> tabButtons_;

    // Views
    ui::WaveformRenderer waveformView_;
    ui::SequencerView sequencerView_;
    ui::DnaView dnaView_;
    ui::FxRackView fxRackView_;
    ui::MacrosBar macrosBar_;

    // Interactive MIDI Slice-Sequence Pads (C3..B3)
    std::array<juce::TextButton, 12> midiPads_;
    juce::Label statusBar_;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> seqPlayAtt_, syncAtt_;
    std::unique_ptr<juce::FileChooser> fileChooser_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GlitchWizAudioProcessorEditor)
};

} // namespace glitchwiz
