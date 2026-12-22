#include "GUI/MacrosBar.h"
#include "GUI/LookAndFeel.h"

namespace glitchwiz::ui
{

MacrosBar::MacrosBar(GlitchWizAudioProcessor& proc)
    : processor_(proc)
{
    randomBtn_.setColour(juce::TextButton::buttonColourId, colors::magenta);
    randomBtn_.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    randomBtn_.onClick = [this] { processor_.triggerRandomize(); };
    addAndMakeVisible(randomBtn_);

    strengthBox_.addItemList({ "0%", "25%", "50%", "75%", "100%" }, 1);
    addAndMakeVisible(strengthBox_);
    strengthAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        processor_.getApvts(), params::kRandomStrength, strengthBox_);

    aiGenBtn_.setColour(juce::TextButton::buttonColourId, colors::violet);
    aiGenBtn_.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    aiGenBtn_.onClick = [this] { processor_.triggerAiGenerate(); };
    addAndMakeVisible(aiGenBtn_);

    for (int i = 0; i < static_cast<int>(GlitchMode::Count); ++i)
        glitchModeBox_.addItem(glitchModeName(static_cast<GlitchMode>(i)), i + 1);
    addAndMakeVisible(glitchModeBox_);
    glitchAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        processor_.getApvts(), params::kGlitchMode, glitchModeBox_);

    static constexpr const char* kIds[kNumMacros] = {
        params::kMacro1Random, params::kMacro2Chaos, params::kMacro3Density, params::kMacro4Speed,
        params::kMacro5Pitch,  params::kMacro6Reverse, params::kMacro7Repeat, params::kMacro8FxMix
    };
    static constexpr const char* kNames[kNumMacros] = {
        "RANDOM", "CHAOS", "DENSITY", "SPEED", "PITCH", "REVERSE", "REPEAT", "FX MIX"
    };
    const juce::Colour kCols[kNumMacros] = {
        colors::magenta, colors::magenta, colors::cyan, colors::cyan,
        colors::violet, colors::amber, colors::amber, colors::emerald
    };

    for (int i = 0; i < kNumMacros; ++i)
    {
        auto& sl = macroSliders_[static_cast<size_t>(i)];
        sl.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        sl.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        sl.setColour(juce::Slider::rotarySliderFillColourId, kCols[i]);
        addAndMakeVisible(sl);

        auto& lb = macroLabels_[static_cast<size_t>(i)];
        lb.setText(kNames[i], juce::dontSendNotification);
        lb.setJustificationType(juce::Justification::centred);
        lb.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        lb.setColour(juce::Label::textColourId, colors::textMuted);
        addAndMakeVisible(lb);

        macroAttachments_[static_cast<size_t>(i)] =
            std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                processor_.getApvts(), kIds[i], sl);
    }
}

void MacrosBar::resized()
{
    auto b = getLocalBounds().reduced(10, 6);

    auto left = b.removeFromLeft(185);
    randomBtn_.setBounds(left.removeFromTop(48).reduced(2));
    left.removeFromTop(4);
    strengthBox_.setBounds(left.reduced(2));

    b.removeFromLeft(10);
    auto midLeft = b.removeFromLeft(165);
    aiGenBtn_.setBounds(midLeft.removeFromTop(40).reduced(2));
    midLeft.removeFromTop(6);
    glitchModeBox_.setBounds(midLeft.removeFromTop(26).reduced(2));

    b.removeFromLeft(12);
    auto meterArea = b.removeFromRight(28);
    juce::ignoreUnused(meterArea);

    const int kw = b.getWidth() / kNumMacros;
    for (int i = 0; i < kNumMacros; ++i)
    {
        auto cell = b.removeFromLeft(kw);
        macroLabels_[static_cast<size_t>(i)].setBounds(cell.removeFromBottom(16));
        macroSliders_[static_cast<size_t>(i)].setBounds(cell.reduced(2));
    }
}

void MacrosBar::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour(colors::bgPanel);
    g.fillRoundedRectangle(bounds, 8.0f);
    g.setColour(colors::border);
    g.drawRoundedRectangle(bounds.reduced(0.5f), 8.0f, 1.0f);

    // Stereo peak meter
    auto meter = getLocalBounds().reduced(10, 10).removeFromRight(14).toFloat();
    g.setColour(colors::bgDark);
    g.fillRoundedRectangle(meter, 4.0f);
    const float lvl = std::clamp(peakLevel_, 0.0f, 1.0f);
    const float mh = meter.getHeight() * lvl;
    juce::ColourGradient mg(colors::emerald, meter.getX(), meter.getBottom(),
                            colors::magenta, meter.getX(), meter.getY(), false);
    g.setGradientFill(mg);
    g.fillRoundedRectangle(meter.getX(), meter.getBottom() - mh, meter.getWidth(), mh, 3.0f);
}

} // namespace glitchwiz::ui
