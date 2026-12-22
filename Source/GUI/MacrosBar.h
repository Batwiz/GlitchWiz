#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include <array>
#include <memory>

namespace glitchwiz::ui
{

/**
 * Bottom Performance Dock:
 * Large RANDOM button, Strength selector (0/25/50/75/100%), AI GENERATE GLITCH button,
 * 8 Macro knobs, Glitch Mode selector, and live Stereo Peak Meter.
 */
class MacrosBar final : public juce::Component
{
public:
    explicit MacrosBar(GlitchWizAudioProcessor& processor);

    void paint(juce::Graphics& g) override;
    void resized() override;
    void setPeakLevel(float peak) noexcept { peakLevel_ = peak; repaint(); }

private:
    GlitchWizAudioProcessor& processor_;
    float peakLevel_ = 0.0f;

    juce::TextButton randomBtn_ { "RANDOM" };
    juce::ComboBox strengthBox_;
    juce::TextButton aiGenBtn_ { "AI GENERATE GLITCH" };
    juce::ComboBox glitchModeBox_;

    std::array<juce::Slider, kNumMacros> macroSliders_;
    std::array<juce::Label, kNumMacros> macroLabels_;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, kNumMacros> macroAttachments_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> strengthAtt_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> glitchAtt_;
};

} // namespace glitchwiz::ui
