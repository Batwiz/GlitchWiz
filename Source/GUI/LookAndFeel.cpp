#include "GUI/LookAndFeel.h"

namespace glitchwiz::ui
{

GlitchWizLookAndFeel::GlitchWizLookAndFeel()
{
    setColour(juce::ResizableWindow::backgroundColourId, colors::bgDark);
    setColour(juce::Label::textColourId, colors::textPrimary);
    setColour(juce::TextButton::buttonColourId, colors::bgElevated);
    setColour(juce::TextButton::textColourOffId, colors::textPrimary);
    setColour(juce::TextButton::textColourOnId, colors::bgDark);
    setColour(juce::ComboBox::backgroundColourId, colors::bgElevated);
    setColour(juce::ComboBox::textColourId, colors::textPrimary);
    setColour(juce::ComboBox::outlineColourId, colors::border);
    setColour(juce::PopupMenu::backgroundColourId, colors::bgCard);
    setColour(juce::PopupMenu::textColourId, colors::textPrimary);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, colors::cyan.withAlpha(0.25f));
    setColour(juce::PopupMenu::highlightedTextColourId, colors::textPrimary);
    setColour(juce::TextEditor::backgroundColourId, colors::bgDark);
    setColour(juce::TextEditor::textColourId, colors::textPrimary);
    setColour(juce::TextEditor::outlineColourId, colors::border);
    setColour(juce::Slider::thumbColourId, colors::cyan);
    setColour(juce::Slider::trackColourId, colors::cyan);
    setColour(juce::Slider::backgroundColourId, colors::bgDark);
}

void GlitchWizLookAndFeel::drawRotarySlider(juce::Graphics& g,
                                            int x, int y, int width, int height,
                                            float sliderPos,
                                            float startAngle, float endAngle,
                                            juce::Slider& slider)
{
    const float radius = juce::jmin(static_cast<float>(width), static_cast<float>(height)) * 0.42f;
    const float cx = static_cast<float>(x) + static_cast<float>(width) * 0.5f;
    const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
    const float angle = startAngle + sliderPos * (endAngle - startAngle);
    const auto accent = slider.findColour(juce::Slider::rotarySliderFillColourId);

    // Outer recessed track
    juce::Path bgArc;
    bgArc.addCentredArc(cx, cy, radius, radius, 0.0f, startAngle, endAngle, true);
    g.setColour(colors::bgDark.brighter(0.12f));
    g.strokePath(bgArc, juce::PathStrokeType(4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Active neon arc
    if (sliderPos > 0.002f)
    {
        juce::Path valArc;
        valArc.addCentredArc(cx, cy, radius, radius, 0.0f, startAngle, angle, true);
        g.setColour(accent.withAlpha(0.28f));
        g.strokePath(valArc, juce::PathStrokeType(7.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(accent);
        g.strokePath(valArc, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Center knob cap
    const float innerR = radius * 0.72f;
    juce::ColourGradient grad(colors::bgElevated.brighter(0.18f), cx, cy - innerR,
                              colors::bgDark.brighter(0.05f), cx, cy + innerR, false);
    g.setGradientFill(grad);
    g.fillEllipse(cx - innerR, cy - innerR, innerR * 2.0f, innerR * 2.0f);
    g.setColour(colors::border);
    g.drawEllipse(cx - innerR, cy - innerR, innerR * 2.0f, innerR * 2.0f, 1.2f);

    // Pointer indicator
    juce::Path ptr;
    ptr.addRoundedRectangle(-1.8f, -innerR * 0.88f, 3.6f, innerR * 0.44f, 1.8f);
    ptr.applyTransform(juce::AffineTransform::rotation(angle).translated(cx, cy));
    g.setColour(accent.brighter(0.3f));
    g.fillPath(ptr);
}

void GlitchWizLookAndFeel::drawLinearSlider(juce::Graphics& g,
                                            int x, int y, int width, int height,
                                            float sliderPos, float, float,
                                            juce::Slider::SliderStyle style,
                                            juce::Slider& slider)
{
    const auto accent = slider.findColour(juce::Slider::trackColourId);
    if (style == juce::Slider::LinearHorizontal)
    {
        const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
        const float th = 5.0f;
        g.setColour(colors::bgDark);
        g.fillRoundedRectangle(static_cast<float>(x), cy - th * 0.5f, static_cast<float>(width), th, th * 0.5f);

        const float fillW = juce::jmax(0.0f, sliderPos - static_cast<float>(x));
        g.setColour(accent);
        g.fillRoundedRectangle(static_cast<float>(x), cy - th * 0.5f, fillW, th, th * 0.5f);

        g.setColour(colors::textPrimary);
        g.fillEllipse(sliderPos - 6.0f, cy - 6.0f, 12.0f, 12.0f);
        g.setColour(accent);
        g.drawEllipse(sliderPos - 6.0f, cy - 6.0f, 12.0f, 12.0f, 1.8f);
    }
    else
    {
        LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, 0.0f, 0.0f, style, slider);
    }
}

void GlitchWizLookAndFeel::drawButtonBackground(juce::Graphics& g,
                                                juce::Button& button,
                                                const juce::Colour& bgColour,
                                                bool highlighted,
                                                bool down)
{
    auto bounds = button.getLocalBounds().toFloat().reduced(0.8f);
    auto col = bgColour;
    if (down) col = col.brighter(0.18f);
    else if (highlighted) col = col.brighter(0.09f);

    if (button.getToggleState())
        col = button.findColour(juce::TextButton::buttonOnColourId);

    g.setColour(col);
    g.fillRoundedRectangle(bounds, 6.0f);
    g.setColour(button.getToggleState() ? col.brighter(0.35f) : colors::border);
    g.drawRoundedRectangle(bounds, 6.0f, 1.0f);
}

void GlitchWizLookAndFeel::drawComboBox(juce::Graphics& g, int width, int height,
                                        bool, int, int, int, int, juce::ComboBox&)
{
    auto bounds = juce::Rectangle<float>(0.5f, 0.5f, static_cast<float>(width - 1), static_cast<float>(height - 1));
    g.setColour(colors::bgElevated);
    g.fillRoundedRectangle(bounds, 5.0f);
    g.setColour(colors::border);
    g.drawRoundedRectangle(bounds, 5.0f, 1.0f);

    juce::Path arrow;
    const float ax = static_cast<float>(width - 14);
    const float ay = static_cast<float>(height) * 0.5f;
    arrow.startNewSubPath(ax - 4.0f, ay - 2.0f);
    arrow.lineTo(ax, ay + 2.5f);
    arrow.lineTo(ax + 4.0f, ay - 2.0f);
    g.setColour(colors::textMuted);
    g.strokePath(arrow, juce::PathStrokeType(1.6f));
}

void GlitchWizLookAndFeel::drawToggleButton(juce::Graphics& g,
                                            juce::ToggleButton& button,
                                            bool highlighted,
                                            bool)
{
    auto b = button.getLocalBounds().toFloat();
    const float boxSz = 14.0f;
    const juce::Rectangle<float> box(2.0f, (b.getHeight() - boxSz) * 0.5f, boxSz, boxSz);
    const bool on = button.getToggleState();

    g.setColour(on ? colors::violet : (highlighted ? colors::bgElevated.brighter(0.1f) : colors::bgDark));
    g.fillRoundedRectangle(box, 3.5f);
    g.setColour(on ? colors::violet.brighter(0.3f) : colors::border);
    g.drawRoundedRectangle(box, 3.5f, 1.2f);

    if (on)
    {
        juce::Path tick;
        tick.startNewSubPath(box.getX() + 3.0f, box.getCentreY());
        tick.lineTo(box.getX() + 6.0f, box.getBottom() - 3.5f);
        tick.lineTo(box.getRight() - 3.0f, box.getY() + 3.5f);
        g.setColour(colors::textPrimary);
        g.strokePath(tick, juce::PathStrokeType(1.8f));
    }

    g.setColour(on ? colors::textPrimary : colors::textMuted);
    g.setFont(12.0f);
    g.drawText(button.getButtonText(),
               static_cast<int>(box.getRight() + 6.0f), 0,
               button.getWidth() - static_cast<int>(box.getRight() + 8.0f),
               button.getHeight(), juce::Justification::centredLeft);
}

} // namespace glitchwiz::ui
