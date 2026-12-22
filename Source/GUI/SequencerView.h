#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include <memory>

namespace glitchwiz::ui
{

/**
 * Interactive 32-Step Glitch Sequencer View.
 * Shows all 32 steps visually with active state, slice number, repeat count,
 * reverse flag, and animated playhead; includes per-step inspector & Copy/Paste/Dup/Clear/Rand.
 */
class SequencerView final : public juce::Component
{
public:
    explicit SequencerView(GlitchWizAudioProcessor& processor);

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;

    void refreshFromProcessor();

private:
    juce::Rectangle<int> getGridArea() const noexcept;
    void syncInspector();
    void applyInspectorChange();

    GlitchWizAudioProcessor& processor_;
    int selectedStep_ = 0;
    bool updating_ = false;

    // Toolbar controls
    juce::TextButton copyBtn_ { "COPY" };
    juce::TextButton pasteBtn_ { "PASTE" };
    juce::TextButton dupBtn_ { "DUP 2X" };
    juce::TextButton clearBtn_ { "CLEAR" };
    juce::TextButton randBtn_ { "RAND SEQ" };
    juce::ToggleButton tripletsBtn_ { "TRIPLETS" };
    juce::ComboBox rateBox_;
    juce::Slider swingSlider_, shuffleSlider_, lenSlider_;

    // Per-step inspector
    juce::Label stepTitle_;
    juce::ToggleButton activeBtn_ { "ON" };
    juce::ToggleButton revBtn_ { "REV" };
    juce::ToggleButton holdBtn_ { "HOLD" };
    juce::Slider sliceSlider_, repeatSlider_, gateSlider_, pitchSlider_, panSlider_, volSlider_, probSlider_, humSlider_, stutterSlider_, jumpSlider_;
    juce::ComboBox speedBox_, glitchBox_, repModeBox_;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> swingAtt_, shuffleAtt_, lenAtt_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> tripletsAtt_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> rateAtt_;
};

} // namespace glitchwiz::ui
