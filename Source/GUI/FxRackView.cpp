#include "GUI/FxRackView.h"
#include "GUI/LookAndFeel.h"

namespace glitchwiz::ui
{

void FxRackView::SlotRow::resized()
{
    auto b = getLocalBounds().reduced(6, 3);
    upBtn.setBounds(b.removeFromLeft(24).reduced(1));
    downBtn.setBounds(b.removeFromLeft(24).reduced(1));
    b.removeFromLeft(4);
    bypassBtn.setBounds(b.removeFromLeft(132));

    const int cw = b.getWidth() / 4;
    auto layoutSl = [&](juce::Label& l, juce::Slider& s) {
        auto cell = b.removeFromLeft(cw).reduced(4, 0);
        l.setBounds(cell.removeFromLeft(56));
        s.setBounds(cell);
    };
    layoutSl(mixLbl, mixSlider);
    layoutSl(p1Lbl, p1Slider);
    layoutSl(p2Lbl, p2Slider);
    layoutSl(p3Lbl, p3Slider);
}

FxRackView::FxRackView(GlitchWizAudioProcessor& proc)
    : processor_(proc)
{
    viewport_.setViewedComponent(&container_, false);
    viewport_.setScrollBarsShown(true, false);
    addAndMakeVisible(viewport_);

    for (int i = 0; i < kNumEffects; ++i)
    {
        auto& r = rows_[static_cast<size_t>(i)];
        r.orderIndex = i;
        container_.addAndMakeVisible(r);

        r.addAndMakeVisible(r.upBtn);
        r.addAndMakeVisible(r.downBtn);
        r.addAndMakeVisible(r.bypassBtn);

        auto initSl = [&](juce::Slider& s, juce::Label& l, juce::Colour col) {
            s.setSliderStyle(juce::Slider::LinearHorizontal);
            s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            s.setRange(0.0, 1.0, 0.01);
            s.setColour(juce::Slider::trackColourId, col);
            r.addAndMakeVisible(s);

            l.setFont(10.0f);
            l.setColour(juce::Label::textColourId, colors::textMuted);
            r.addAndMakeVisible(l);
        };
        initSl(r.mixSlider, r.mixLbl, colors::emerald);
        initSl(r.p1Slider,  r.p1Lbl,  colors::cyan);
        initSl(r.p2Slider,  r.p2Lbl,  colors::violet);
        initSl(r.p3Slider,  r.p3Lbl,  colors::amber);

        r.mixLbl.setText("MIX", juce::dontSendNotification);

        r.upBtn.onClick = [this, i] {
            if (i > 0)
            {
                processor_.getDspEngine().moveSlot(i, i - 1);
                rebuildSlots();
            }
        };
        r.downBtn.onClick = [this, i] {
            if (i + 1 < kNumEffects)
            {
                processor_.getDspEngine().moveSlot(i, i + 1);
                rebuildSlots();
            }
        };
        r.bypassBtn.onClick = [this, i] {
            if (updating_) return;
            auto& p = processor_.getDspEngine().getEffectParams(rows_[static_cast<size_t>(i)].type);
            p.enabled = rows_[static_cast<size_t>(i)].bypassBtn.getToggleState();
        };
        auto bindSl = [this, i](juce::Slider& s, int paramIdx) {
            s.onValueChange = [this, i, paramIdx, &s] {
                if (updating_) return;
                auto& p = processor_.getDspEngine().getEffectParams(rows_[static_cast<size_t>(i)].type);
                const float v = static_cast<float>(s.getValue());
                if (paramIdx == 0) p.mix = v;
                else if (paramIdx == 1) p.param1 = v;
                else if (paramIdx == 2) p.param2 = v;
                else p.param3 = v;
            };
        };
        bindSl(r.mixSlider, 0);
        bindSl(r.p1Slider,  1);
        bindSl(r.p2Slider,  2);
        bindSl(r.p3Slider,  3);
    }

    rebuildSlots();
}

void FxRackView::rebuildSlots()
{
    updating_ = true;
    const auto order = processor_.getDspEngine().getOrder();
    for (int i = 0; i < kNumEffects; ++i)
    {
        auto& r = rows_[static_cast<size_t>(i)];
        const auto type = static_cast<EffectType>(order[static_cast<size_t>(i)]);
        r.type = type;
        const auto& p = processor_.getDspEngine().getEffectParams(type);
        const auto* fx = processor_.getDspEngine().getEffect(type);

        r.bypassBtn.setButtonText(juce::String(i + 1) + ". " + juce::String(effectTypeName(type)));
        r.bypassBtn.setToggleState(p.enabled, juce::dontSendNotification);
        r.mixSlider.setValue(p.mix, juce::dontSendNotification);
        r.p1Slider.setValue(p.param1, juce::dontSendNotification);
        r.p2Slider.setValue(p.param2, juce::dontSendNotification);
        r.p3Slider.setValue(p.param3, juce::dontSendNotification);

        if (fx)
        {
            r.p1Lbl.setText(fx->getParam1Label(), juce::dontSendNotification);
            r.p2Lbl.setText(fx->getParam2Label(), juce::dontSendNotification);
            r.p3Lbl.setText(fx->getParam3Label(), juce::dontSendNotification);
        }
    }
    updating_ = false;
    resized();
    repaint();
}

void FxRackView::refreshFromProcessor()
{
    rebuildSlots();
}

void FxRackView::resized()
{
    auto b = getLocalBounds().reduced(10);
    b.removeFromTop(24);
    viewport_.setBounds(b);
    const int rowH = 34;
    container_.setSize(std::max(600, b.getWidth() - 18), rowH * kNumEffects + 6);
    for (int i = 0; i < kNumEffects; ++i)
        rows_[static_cast<size_t>(i)].setBounds(2, i * rowH + 2, container_.getWidth() - 4, rowH - 3);
}

void FxRackView::paint(juce::Graphics& g)
{
    g.setColour(colors::bgCard);
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 8.0f);
    g.setColour(colors::border);
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), 8.0f, 1.0f);

    g.setColour(colors::emerald);
    g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    g.drawText("REORDERABLE 16-EFFECT DSP RACK  (▲ / ▼ TO REORDER SIGNAL CHAIN)",
               16, 10, getWidth() - 32, 20, juce::Justification::centredLeft);
}

} // namespace glitchwiz::ui
