#include "GUI/SequencerView.h"
#include "GUI/LookAndFeel.h"

namespace glitchwiz::ui
{

SequencerView::SequencerView(GlitchWizAudioProcessor& proc)
    : processor_(proc)
{
    auto setupBtn = [&](juce::TextButton& b, juce::Colour col) {
        b.setColour(juce::TextButton::buttonColourId, col.withAlpha(0.22f));
        b.setColour(juce::TextButton::textColourOffId, col.brighter(0.3f));
        addAndMakeVisible(b);
    };
    setupBtn(copyBtn_, colors::cyan);
    setupBtn(pasteBtn_, colors::cyan);
    setupBtn(dupBtn_, colors::violet);
    setupBtn(clearBtn_, colors::textMuted);
    setupBtn(randBtn_, colors::magenta);

    copyBtn_.onClick = [this] { processor_.getSequencer().copyPattern(); };
    pasteBtn_.onClick = [this] { processor_.getSequencer().pastePattern(); refreshFromProcessor(); };
    dupBtn_.onClick = [this] { processor_.getSequencer().duplicateFirstHalf(); refreshFromProcessor(); };
    clearBtn_.onClick = [this] { processor_.getSequencer().clearPattern(); refreshFromProcessor(); };
    randBtn_.onClick = [this] {
        auto slices = processor_.getAudioEngine().getSlicesCopy();
        processor_.getSequencer().randomizePattern(slices, static_cast<uint64_t>(juce::Time::currentTimeMillis()), 0.85f, true, true);
        refreshFromProcessor();
    };

    addAndMakeVisible(tripletsBtn_);
    rateBox_.addItemList({ "1/8", "1/16", "1/32" }, 1);
    addAndMakeVisible(rateBox_);

    auto setupTopSlider = [&](juce::Slider& s, const juce::String& suffix, juce::Colour col) {
        s.setSliderStyle(juce::Slider::LinearHorizontal);
        s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 38, 18);
        s.setTextValueSuffix(suffix);
        s.setColour(juce::Slider::trackColourId, col);
        addAndMakeVisible(s);
    };
    setupTopSlider(lenSlider_, " st", colors::cyan);
    setupTopSlider(swingSlider_, "", colors::amber);
    setupTopSlider(shuffleSlider_, "", colors::amber);

    swingAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor_.getApvts(), params::kSeqSwing, swingSlider_);
    shuffleAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor_.getApvts(), params::kSeqShuffle, shuffleSlider_);
    lenAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor_.getApvts(), params::kSeqLength, lenSlider_);
    tripletsAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor_.getApvts(), params::kSeqTriplets, tripletsBtn_);
    rateAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor_.getApvts(), params::kSeqRate, rateBox_);

    // Inspector
    stepTitle_.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    stepTitle_.setColour(juce::Label::textColourId, colors::cyan);
    addAndMakeVisible(stepTitle_);

    for (auto* t : { &activeBtn_, &revBtn_, &holdBtn_ })
    {
        t->onClick = [this] { if (!updating_) applyInspectorChange(); };
        addAndMakeVisible(t);
    }

    auto initSl = [&](juce::Slider& s, double lo, double hi, double step, juce::Colour col) {
        s.setSliderStyle(juce::Slider::LinearHorizontal);
        s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 40, 18);
        s.setRange(lo, hi, step);
        s.setColour(juce::Slider::trackColourId, col);
        s.onValueChange = [this] { if (!updating_) applyInspectorChange(); };
        addAndMakeVisible(s);
    };
    initSl(sliceSlider_,   0, 63, 1, colors::cyan);
    initSl(repeatSlider_,  0, 4, 1, colors::amber);
    initSl(gateSlider_,    0.05, 1.0, 0.05, colors::emerald);
    initSl(pitchSlider_,  -24, 24, 1, colors::violet);
    initSl(panSlider_,    -1.0, 1.0, 0.05, colors::cyan);
    initSl(volSlider_,     0.0, 1.0, 0.05, colors::emerald);
    initSl(probSlider_,    0.0, 1.0, 0.05, colors::magenta);
    initSl(humSlider_,     0.0, 40.0, 1.0, colors::amber);
    initSl(stutterSlider_, 0.0, 1.0, 0.05, colors::magenta);
    initSl(jumpSlider_,   -1, 31, 1, colors::violet);

    for (int i = 0; i < static_cast<int>(PlaybackSpeed::Count); ++i)
        speedBox_.addItem(playbackSpeedName(static_cast<PlaybackSpeed>(i)), i + 1);
    for (int i = 0; i < static_cast<int>(GlitchMode::Count); ++i)
        glitchBox_.addItem(glitchModeName(static_cast<GlitchMode>(i)), i + 1);
    for (int i = 0; i < static_cast<int>(RepeatMode::Count); ++i)
        repModeBox_.addItem(repeatModeName(static_cast<RepeatMode>(i)), i + 1);

    for (auto* cb : { &speedBox_, &glitchBox_, &repModeBox_ })
    {
        cb->onChange = [this] { if (!updating_) applyInspectorChange(); };
        addAndMakeVisible(cb);
    }

    syncInspector();
}

juce::Rectangle<int> SequencerView::getGridArea() const noexcept
{
    auto b = getLocalBounds().reduced(10);
    b.removeFromTop(38);
    b.removeFromBottom(112);
    return b;
}

void SequencerView::refreshFromProcessor()
{
    syncInspector();
    repaint();
}

void SequencerView::syncInspector()
{
    const auto& st = processor_.getSequencer().getStep(selectedStep_);
    updating_ = true;
    stepTitle_.setText("STEP " + juce::String(selectedStep_ + 1) + " INSPECTOR", juce::dontSendNotification);
    activeBtn_.setToggleState(st.active, juce::dontSendNotification);
    revBtn_.setToggleState(st.reverse, juce::dontSendNotification);
    holdBtn_.setToggleState(st.hold, juce::dontSendNotification);
    sliceSlider_.setValue(st.sliceIndex, juce::dontSendNotification);
    int repIdx = 0;
    if (st.repeatCount >= 16) repIdx = 4;
    else if (st.repeatCount >= 8) repIdx = 3;
    else if (st.repeatCount >= 4) repIdx = 2;
    else if (st.repeatCount >= 2) repIdx = 1;
    repeatSlider_.setValue(repIdx, juce::dontSendNotification);
    gateSlider_.setValue(st.gate, juce::dontSendNotification);
    pitchSlider_.setValue(st.pitchSemitones, juce::dontSendNotification);
    panSlider_.setValue(st.pan, juce::dontSendNotification);
    volSlider_.setValue(st.volume, juce::dontSendNotification);
    probSlider_.setValue(st.probability, juce::dontSendNotification);
    humSlider_.setValue(st.humanizeMs, juce::dontSendNotification);
    stutterSlider_.setValue(st.stutterAmount, juce::dontSendNotification);
    jumpSlider_.setValue(st.jumpStep, juce::dontSendNotification);
    speedBox_.setSelectedId(static_cast<int>(st.speed) + 1, juce::dontSendNotification);
    glitchBox_.setSelectedId(static_cast<int>(st.glitchMode) + 1, juce::dontSendNotification);
    repModeBox_.setSelectedId(static_cast<int>(st.repeatMode) + 1, juce::dontSendNotification);
    updating_ = false;
}

void SequencerView::applyInspectorChange()
{
    auto& st = processor_.getSequencer().getStep(selectedStep_);
    st.active = activeBtn_.getToggleState();
    st.reverse = revBtn_.getToggleState();
    st.hold = holdBtn_.getToggleState();
    st.sliceIndex = static_cast<int>(sliceSlider_.getValue());
    st.repeatCount = repeatCountFromIndex(static_cast<int>(repeatSlider_.getValue()));
    st.gate = static_cast<float>(gateSlider_.getValue());
    st.pitchSemitones = static_cast<float>(pitchSlider_.getValue());
    st.pan = static_cast<float>(panSlider_.getValue());
    st.volume = static_cast<float>(volSlider_.getValue());
    st.probability = static_cast<float>(probSlider_.getValue());
    st.humanizeMs = static_cast<float>(humSlider_.getValue());
    st.stutterAmount = static_cast<float>(stutterSlider_.getValue());
    st.jumpStep = static_cast<int>(jumpSlider_.getValue());
    st.speed = static_cast<PlaybackSpeed>(std::max(0, speedBox_.getSelectedId() - 1));
    st.glitchMode = static_cast<GlitchMode>(std::max(0, glitchBox_.getSelectedId() - 1));
    st.repeatMode = static_cast<RepeatMode>(std::max(0, repModeBox_.getSelectedId() - 1));
    repaint();
}

void SequencerView::resized()
{
    auto b = getLocalBounds().reduced(10);
    auto top = b.removeFromTop(30);
    copyBtn_.setBounds(top.removeFromLeft(62).reduced(2));
    pasteBtn_.setBounds(top.removeFromLeft(62).reduced(2));
    dupBtn_.setBounds(top.removeFromLeft(70).reduced(2));
    clearBtn_.setBounds(top.removeFromLeft(62).reduced(2));
    randBtn_.setBounds(top.removeFromLeft(88).reduced(2));
    top.removeFromLeft(12);
    rateBox_.setBounds(top.removeFromLeft(68).reduced(2));
    tripletsBtn_.setBounds(top.removeFromLeft(84));
    lenSlider_.setBounds(top.removeFromLeft(140).reduced(2));
    swingSlider_.setBounds(top.removeFromLeft(130).reduced(2));
    shuffleSlider_.setBounds(top.removeFromLeft(130).reduced(2));

    auto insp = b.removeFromBottom(104).reduced(6);
    auto r0 = insp.removeFromTop(24);
    stepTitle_.setBounds(r0.removeFromLeft(160));
    activeBtn_.setBounds(r0.removeFromLeft(54));
    revBtn_.setBounds(r0.removeFromLeft(56));
    holdBtn_.setBounds(r0.removeFromLeft(66));
    speedBox_.setBounds(r0.removeFromLeft(88).reduced(2));
    repModeBox_.setBounds(r0.removeFromLeft(112).reduced(2));
    glitchBox_.setBounds(r0.removeFromLeft(128).reduced(2));

    insp.removeFromTop(14);
    auto r1 = insp.removeFromTop(22);
    const int w5 = r1.getWidth() / 5;
    sliceSlider_.setBounds(r1.removeFromLeft(w5).reduced(2));
    repeatSlider_.setBounds(r1.removeFromLeft(w5).reduced(2));
    gateSlider_.setBounds(r1.removeFromLeft(w5).reduced(2));
    pitchSlider_.setBounds(r1.removeFromLeft(w5).reduced(2));
    panSlider_.setBounds(r1.reduced(2));

    insp.removeFromTop(16);
    auto r2 = insp.removeFromTop(22);
    volSlider_.setBounds(r2.removeFromLeft(w5).reduced(2));
    probSlider_.setBounds(r2.removeFromLeft(w5).reduced(2));
    humSlider_.setBounds(r2.removeFromLeft(w5).reduced(2));
    stutterSlider_.setBounds(r2.removeFromLeft(w5).reduced(2));
    jumpSlider_.setBounds(r2.reduced(2));
}

void SequencerView::paint(juce::Graphics& g)
{
    g.setColour(colors::bgCard);
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 8.0f);
    g.setColour(colors::border);
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), 8.0f, 1.0f);

    const auto grid = getGridArea();
    const int playStep = processor_.getDisplayStep();
    const int len = processor_.getSequencer().getPatternLength();

    const int cols = 16;
    const int cellW = grid.getWidth() / cols;
    const int cellH = grid.getHeight() / 2;

    for (int i = 0; i < kNumSequencerSteps; ++i)
    {
        const int r = i / cols;
        const int c = i % cols;
        auto cell = juce::Rectangle<int>(grid.getX() + c * cellW, grid.getY() + r * cellH, cellW, cellH).reduced(2).toFloat();
        const auto& st = processor_.getSequencer().getStep(i);
        const bool inRange = (i < len);
        const bool isPlayhead = (i == playStep);
        const bool isSelected = (i == selectedStep_);

        juce::Colour fill = colors::bgDark;
        if (st.active && inRange)
            fill = (c % 4 == 0) ? colors::cyan.withAlpha(0.28f) : colors::violet.withAlpha(0.25f);
        if (!inRange)
            fill = colors::bgDark.withAlpha(0.5f);

        g.setColour(fill);
        g.fillRoundedRectangle(cell, 5.0f);

        if (st.active && inRange)
        {
            const float barH = (cell.getHeight() - 18.0f) * st.volume;
            auto bar = juce::Rectangle<float>(cell.getX() + 4.0f, cell.getBottom() - barH - 4.0f, cell.getWidth() - 8.0f, barH);
            g.setColour(st.reverse ? colors::amber.withAlpha(0.55f) : (st.repeatCount > 1 ? colors::magenta.withAlpha(0.55f) : colors::cyan.withAlpha(0.45f)));
            g.fillRoundedRectangle(bar, 3.0f);
        }

        g.setColour(isPlayhead ? colors::emerald : (isSelected ? colors::textPrimary : colors::border));
        g.drawRoundedRectangle(cell, 5.0f, isPlayhead || isSelected ? 2.0f : 1.0f);

        g.setColour(inRange ? colors::textPrimary : colors::textMuted);
        g.setFont(10.0f);
        g.drawText(juce::String(i + 1), cell.reduced(3).toNearestInt(), juce::Justification::topLeft);

        if (st.active)
        {
            g.setFont(juce::FontOptions(11.5f, juce::Font::bold));
            g.drawText("S" + juce::String(st.sliceIndex + 1), cell.toNearestInt(), juce::Justification::centred);
            juce::String tag;
            if (st.repeatCount > 1) tag += juce::String(st.repeatCount) + "x ";
            if (st.reverse) tag += "REV";
            if (st.jumpStep >= 0) tag += "J" + juce::String(st.jumpStep + 1);
            if (tag.isNotEmpty())
            {
                g.setColour(colors::amber);
                g.setFont(9.0f);
                g.drawText(tag.trim(), cell.reduced(2).toNearestInt(), juce::Justification::centredBottom);
            }
        }
    }

    auto insp = getLocalBounds().reduced(10).removeFromBottom(104).toFloat();
    g.setColour(colors::bgPanel);
    g.fillRoundedRectangle(insp, 6.0f);
    g.setColour(colors::border);
    g.drawRoundedRectangle(insp, 6.0f, 1.0f);

    const auto lbArea = insp.reduced(6).toNearestInt();
    const int w5 = lbArea.getWidth() / 5;
    static constexpr const char* kL1[] = { "SLICE", "REPEAT (1-16x)", "GATE", "PITCH (st)", "PAN" };
    static constexpr const char* kL2[] = { "VOLUME", "PROBABILITY", "HUMANIZE (ms)", "STUTTER", "JUMP (-1=off)" };
    g.setColour(colors::textMuted);
    g.setFont(9.5f);
    for (int i = 0; i < 5; ++i)
    {
        g.drawText(kL1[i], lbArea.getX() + i * w5 + 4, lbArea.getY() + 26, w5 - 6, 12, juce::Justification::left);
        g.drawText(kL2[i], lbArea.getX() + i * w5 + 4, lbArea.getY() + 64, w5 - 6, 12, juce::Justification::left);
    }
}

void SequencerView::mouseDown(const juce::MouseEvent& e)
{
    const auto grid = getGridArea();
    if (!grid.contains(e.getPosition()))
        return;

    const int cols = 16;
    const int col = std::clamp((e.x - grid.getX()) * cols / std::max(1, grid.getWidth()), 0, cols - 1);
    const int row = std::clamp((e.y - grid.getY()) * 2 / std::max(1, grid.getHeight()), 0, 1);
    const int idx = row * cols + col;
    if (idx >= 0 && idx < kNumSequencerSteps)
    {
        if (idx == selectedStep_ || e.mods.isRightButtonDown())
            processor_.getSequencer().getStep(idx).active = !processor_.getSequencer().getStep(idx).active;
        selectedStep_ = idx;
        syncInspector();
        repaint();
    }
}

} // namespace glitchwiz::ui
