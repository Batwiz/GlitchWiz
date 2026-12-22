#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

namespace glitchwiz::ui
{

/**
 * Interactive Waveform Display & Per-Slice Editor.
 * Shows stereo waveform, detected transients, silence zones, vocal phrase ribbons,
 * draggable slice markers, animated playhead, and full per-slice controls.
 */
class WaveformRenderer final : public juce::Component
{
public:
    explicit WaveformRenderer(GlitchWizAudioProcessor& processor);

    void paint(juce::Graphics& g) override;
    void resized() override;

    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;

    void setShowSliceEditorBar(bool show);
    void refreshFromProcessor();
    int getSelectedSlice() const noexcept { return selectedSlice_; }

private:
    juce::Rectangle<int> getWaveArea() const noexcept;
    void syncSliceEditorControls();
    void applySliceEditorChange();

    GlitchWizAudioProcessor& processor_;
    bool showEditorBar_ = true;
    int selectedSlice_ = 0;
    int draggingBoundary_ = -1;

    // Slice editor controls
    juce::Label sliceBadge_;
    juce::TextButton auditionBtn_ { "PLAY" };
    juce::ToggleButton reverseBtn_ { "REV" };
    juce::ToggleButton lockBtn_ { "LOCK" };
    juce::ToggleButton favBtn_ { "FAV" };
    juce::Slider fadeInSlider_, fadeOutSlider_, gainSlider_, panSlider_, pitchSlider_, probSlider_;
    juce::ComboBox speedBox_;
    juce::TextButton addSliceBtn_ { "+ SPLIT" };
    juce::TextButton delSliceBtn_ { "- DEL" };
    juce::TextButton reanalyzeBtn_ { "RE-ANALYZE" };

    bool updatingControls_ = false;
};

} // namespace glitchwiz::ui
