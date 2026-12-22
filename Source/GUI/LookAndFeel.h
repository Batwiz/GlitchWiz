#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace glitchwiz::ui
{

namespace colors
{
inline const juce::Colour bgDark      { 0xFF0A0D14 };
inline const juce::Colour bgPanel     { 0xFF121722 };
inline const juce::Colour bgCard      { 0xFF181F2E };
inline const juce::Colour bgElevated  { 0xFF1E273A };
inline const juce::Colour border      { 0xFF28344B };
inline const juce::Colour textPrimary { 0xFFE8EEF8 };
inline const juce::Colour textMuted   { 0xFF8392AD };
inline const juce::Colour cyan        { 0xFF00E5FF };
inline const juce::Colour violet      { 0xFFA855F7 };
inline const juce::Colour magenta     { 0xFFFF3D81 };
inline const juce::Colour amber       { 0xFFF59E0B };
inline const juce::Colour emerald     { 0xFF10B981 };
} // namespace colors

class GlitchWizLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    GlitchWizLookAndFeel();

    void drawRotarySlider(juce::Graphics& g,
                          int x, int y, int width, int height,
                          float sliderPosProportional,
                          float rotaryStartAngle, float rotaryEndAngle,
                          juce::Slider& slider) override;

    void drawLinearSlider(juce::Graphics& g,
                          int x, int y, int width, int height,
                          float sliderPos, float minSliderPos, float maxSliderPos,
                          juce::Slider::SliderStyle style,
                          juce::Slider& slider) override;

    void drawButtonBackground(juce::Graphics& g,
                              juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override;

    void drawComboBox(juce::Graphics& g,
                      int width, int height,
                      bool isButtonDown,
                      int buttonX, int buttonY, int buttonW, int buttonH,
                      juce::ComboBox& box) override;

    void drawToggleButton(juce::Graphics& g,
                          juce::ToggleButton& button,
                          bool shouldDrawButtonAsHighlighted,
                          bool shouldDrawButtonAsDown) override;
};

} // namespace glitchwiz::ui
