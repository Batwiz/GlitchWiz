#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include <array>

namespace glitchwiz::ui
{

/**
 * Reorderable 16-Slot Built-in DSP Effects Rack.
 * Move effects up/down to change signal routing order in real time.
 */
class FxRackView final : public juce::Component
{
public:
    explicit FxRackView(GlitchWizAudioProcessor& processor);

    void paint(juce::Graphics& g) override;
    void resized() override;
    void refreshFromProcessor();

private:
    struct SlotRow : public juce::Component
    {
        int orderIndex = 0;
        EffectType type = EffectType::Filter;
        juce::ToggleButton bypassBtn;
        juce::TextButton upBtn { "▲" };
        juce::TextButton downBtn { "▼" };
        juce::Slider mixSlider, p1Slider, p2Slider, p3Slider;
        juce::Label mixLbl, p1Lbl, p2Lbl, p3Lbl;

        void resized() override;
    };

    void rebuildSlots();

    GlitchWizAudioProcessor& processor_;
    juce::Viewport viewport_;
    juce::Component container_;
    std::array<SlotRow, kNumEffects> rows_;
    bool updating_ = false;
};

} // namespace glitchwiz::ui
