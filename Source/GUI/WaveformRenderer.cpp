#include "GUI/WaveformRenderer.h"
#include "GUI/LookAndFeel.h"

namespace glitchwiz::ui
{

WaveformRenderer::WaveformRenderer(GlitchWizAudioProcessor& proc)
    : processor_(proc)
{
    sliceBadge_.setFont(juce::FontOptions(12.5f, juce::Font::bold));
    sliceBadge_.setColour(juce::Label::textColourId, colors::cyan);
    addAndMakeVisible(sliceBadge_);

    auto setupBtn = [&](juce::TextButton& b, juce::Colour col) {
        b.setColour(juce::TextButton::buttonColourId, col.withAlpha(0.22f));
        b.setColour(juce::TextButton::textColourOffId, col.brighter(0.3f));
        addAndMakeVisible(b);
    };
    setupBtn(auditionBtn_, colors::emerald);
    setupBtn(addSliceBtn_, colors::cyan);
    setupBtn(delSliceBtn_, colors::magenta);
    setupBtn(reanalyzeBtn_, colors::violet);

    auditionBtn_.onClick = [this] { processor_.auditionSlice(selectedSlice_); };
    addSliceBtn_.onClick = [this] {
        auto slices = processor_.getAudioEngine().getSlicesCopy();
        if (!slices.empty() && selectedSlice_ >= 0 && selectedSlice_ < static_cast<int>(slices.size()))
        {
            const auto& s = slices[static_cast<size_t>(selectedSlice_)];
            const float total = static_cast<float>(std::max<int64_t>(1, processor_.getAudioEngine().getNumSampleFrames()));
            processor_.getAudioEngine().addSliceAtNormalized(static_cast<float>((s.startSample + s.endSample) / 2) / total);
            refreshFromProcessor();
        }
    };
    delSliceBtn_.onClick = [this] {
        if (processor_.getAudioEngine().removeSlice(selectedSlice_))
        {
            selectedSlice_ = std::max(0, selectedSlice_ - 1);
            refreshFromProcessor();
        }
    };
    reanalyzeBtn_.onClick = [this] {
        processor_.reanalyzeSample();
        refreshFromProcessor();
    };

    for (auto* t : { &reverseBtn_, &lockBtn_, &favBtn_ })
    {
        t->onClick = [this] { applySliceEditorChange(); };
        addAndMakeVisible(t);
    }

    auto initSlider = [&](juce::Slider& s, double lo, double hi, double step, const juce::String& suffix, juce::Colour col) {
        s.setSliderStyle(juce::Slider::LinearHorizontal);
        s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 44, 18);
        s.setRange(lo, hi, step);
        s.setTextValueSuffix(suffix);
        s.setColour(juce::Slider::trackColourId, col);
        s.onValueChange = [this] { if (!updatingControls_) applySliceEditorChange(); };
        addAndMakeVisible(s);
    };

    initSlider(fadeInSlider_,  1.0, 120.0, 1.0, "ms", colors::cyan);
    initSlider(fadeOutSlider_, 1.0, 200.0, 1.0, "ms", colors::cyan);
    initSlider(gainSlider_,   -18.0, 12.0, 0.5, "dB", colors::emerald);
    initSlider(panSlider_,     -1.0,  1.0, 0.05, "",  colors::amber);
    initSlider(pitchSlider_,  -24.0, 24.0, 1.0, "st", colors::violet);
    initSlider(probSlider_,     0.0,  1.0, 0.05, "",  colors::magenta);

    for (int i = 0; i < static_cast<int>(PlaybackSpeed::Count); ++i)
        speedBox_.addItem(playbackSpeedName(static_cast<PlaybackSpeed>(i)), i + 1);
    speedBox_.onChange = [this] { if (!updatingControls_) applySliceEditorChange(); };
    addAndMakeVisible(speedBox_);

    syncSliceEditorControls();
}

void WaveformRenderer::setShowSliceEditorBar(bool show)
{
    showEditorBar_ = show;
    for (auto* c : getChildren())
        c->setVisible(show);
    resized();
    repaint();
}

juce::Rectangle<int> WaveformRenderer::getWaveArea() const noexcept
{
    auto b = getLocalBounds().reduced(6);
    if (showEditorBar_)
        b.removeFromBottom(66);
    return b;
}

void WaveformRenderer::refreshFromProcessor()
{
    syncSliceEditorControls();
    repaint();
}

void WaveformRenderer::syncSliceEditorControls()
{
    auto slices = processor_.getAudioEngine().getSlicesCopy();
    if (slices.empty())
    {
        sliceBadge_.setText("NO SLICE", juce::dontSendNotification);
        return;
    }
    selectedSlice_ = std::clamp(selectedSlice_, 0, static_cast<int>(slices.size()) - 1);
    const auto& s = slices[static_cast<size_t>(selectedSlice_)];

    updatingControls_ = true;
    sliceBadge_.setText("SLICE " + juce::String(s.index + 1) + "/" + juce::String(slices.size())
                            + (s.isVocalPhrase ? "  [VOX]" : "")
                            + (s.isSilent ? "  [SILENT]" : ""),
                        juce::dontSendNotification);
    reverseBtn_.setToggleState(s.reverse, juce::dontSendNotification);
    lockBtn_.setToggleState(s.locked, juce::dontSendNotification);
    favBtn_.setToggleState(s.favorite, juce::dontSendNotification);
    fadeInSlider_.setValue(s.fadeInMs, juce::dontSendNotification);
    fadeOutSlider_.setValue(s.fadeOutMs, juce::dontSendNotification);
    gainSlider_.setValue(s.gainDb, juce::dontSendNotification);
    panSlider_.setValue(s.pan, juce::dontSendNotification);
    pitchSlider_.setValue(s.pitchSemitones, juce::dontSendNotification);
    probSlider_.setValue(s.probability, juce::dontSendNotification);
    speedBox_.setSelectedId(static_cast<int>(s.speed) + 1, juce::dontSendNotification);
    updatingControls_ = false;
}

void WaveformRenderer::applySliceEditorChange()
{
    auto slices = processor_.getAudioEngine().getSlicesCopy();
    if (selectedSlice_ < 0 || selectedSlice_ >= static_cast<int>(slices.size()))
        return;

    auto s = slices[static_cast<size_t>(selectedSlice_)];
    s.reverse = reverseBtn_.getToggleState();
    s.locked = lockBtn_.getToggleState();
    s.favorite = favBtn_.getToggleState();
    s.fadeInMs = static_cast<float>(fadeInSlider_.getValue());
    s.fadeOutMs = static_cast<float>(fadeOutSlider_.getValue());
    s.gainDb = static_cast<float>(gainSlider_.getValue());
    s.pan = static_cast<float>(panSlider_.getValue());
    s.pitchSemitones = static_cast<float>(pitchSlider_.getValue());
    s.probability = static_cast<float>(probSlider_.getValue());
    s.speed = static_cast<PlaybackSpeed>(std::max(0, speedBox_.getSelectedId() - 1));
    processor_.getAudioEngine().updateSlice(selectedSlice_, s);
    repaint();
}

void WaveformRenderer::resized()
{
    if (!showEditorBar_)
        return;

    auto bar = getLocalBounds().reduced(8).removeFromBottom(60);
    auto row1 = bar.removeFromTop(26);
    sliceBadge_.setBounds(row1.removeFromLeft(190));
    auditionBtn_.setBounds(row1.removeFromLeft(56).reduced(2));
    reverseBtn_.setBounds(row1.removeFromLeft(58));
    lockBtn_.setBounds(row1.removeFromLeft(62));
    favBtn_.setBounds(row1.removeFromLeft(56));
    speedBox_.setBounds(row1.removeFromLeft(78).reduced(2));

    reanalyzeBtn_.setBounds(row1.removeFromRight(96).reduced(2));
    delSliceBtn_.setBounds(row1.removeFromRight(62).reduced(2));
    addSliceBtn_.setBounds(row1.removeFromRight(68).reduced(2));

    bar.removeFromTop(4);
    auto row2 = bar;
    const int cw = row2.getWidth() / 6;
    fadeInSlider_.setBounds(row2.removeFromLeft(cw).reduced(2));
    fadeOutSlider_.setBounds(row2.removeFromLeft(cw).reduced(2));
    gainSlider_.setBounds(row2.removeFromLeft(cw).reduced(2));
    panSlider_.setBounds(row2.removeFromLeft(cw).reduced(2));
    pitchSlider_.setBounds(row2.removeFromLeft(cw).reduced(2));
    probSlider_.setBounds(row2.reduced(2));
}

void WaveformRenderer::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour(colors::bgCard);
    g.fillRoundedRectangle(bounds, 8.0f);
    g.setColour(colors::border);
    g.drawRoundedRectangle(bounds.reduced(0.5f), 8.0f, 1.0f);

    const auto wave = getWaveArea().toFloat();
    g.setColour(colors::bgDark);
    g.fillRoundedRectangle(wave, 6.0f);

    const auto& L = processor_.getAudioEngine().getLeftChannel();
    const auto& analysis = processor_.getAudioEngine().getAnalysis();
    const auto slices = processor_.getAudioEngine().getSlicesCopy();
    const int64_t total = static_cast<int64_t>(L.size());

    if (total <= 1)
    {
        g.setColour(colors::textMuted);
        g.setFont(16.0f);
        g.drawText("DRAG & DROP AUDIO SAMPLE (WAV / AIFF / FLAC / MP3)", wave, juce::Justification::centred);
        return;
    }

    const int activeSlice = processor_.getAudioEngine().getLastTriggeredSlice();

    // Silence overlays & vocal phrase ribbons
    for (const auto& sil : analysis.silentRegions)
    {
        const float x0 = wave.getX() + (static_cast<float>(sil.first) / total) * wave.getWidth();
        const float x1 = wave.getX() + (static_cast<float>(sil.second) / total) * wave.getWidth();
        g.setColour(juce::Colours::red.withAlpha(0.08f));
        g.fillRect(x0, wave.getY(), x1 - x0, wave.getHeight());
    }
    for (const auto& ph : analysis.vocalPhrases)
    {
        const float x0 = wave.getX() + (static_cast<float>(ph.first) / total) * wave.getWidth();
        const float x1 = wave.getX() + (static_cast<float>(ph.second) / total) * wave.getWidth();
        g.setColour(colors::violet.withAlpha(0.10f));
        g.fillRect(x0, wave.getY(), x1 - x0, wave.getHeight());
        g.setColour(colors::violet.withAlpha(0.55f));
        g.fillRect(x0, wave.getY(), x1 - x0, 3.0f);
    }

    // Selected & active slice highlights
    for (const auto& s : slices)
    {
        const float x0 = wave.getX() + (static_cast<float>(s.startSample) / total) * wave.getWidth();
        const float x1 = wave.getX() + (static_cast<float>(s.endSample) / total) * wave.getWidth();
        if (s.index == selectedSlice_)
        {
            g.setColour(colors::cyan.withAlpha(0.13f));
            g.fillRect(x0, wave.getY(), x1 - x0, wave.getHeight());
        }
        if (s.index == activeSlice)
        {
            g.setColour(colors::magenta.withAlpha(0.16f));
            g.fillRect(x0, wave.getY(), x1 - x0, wave.getHeight());
        }
    }

    // Waveform path
    const int numPx = std::max(1, static_cast<int>(wave.getWidth()));
    const float midY = wave.getCentreY();
    const float halfH = wave.getHeight() * 0.42f;
    juce::Path upper, lower;
    for (int px = 0; px < numPx; ++px)
    {
        const int64_t i0 = (static_cast<int64_t>(px) * total) / numPx;
        const int64_t i1 = std::min(total, std::max(i0 + 1, (static_cast<int64_t>(px + 1) * total) / numPx));
        float pk = 0.0f;
        const int64_t step = std::max<int64_t>(1, (i1 - i0) / 32);
        for (int64_t i = i0; i < i1; i += step)
            pk = std::max(pk, std::abs(L[static_cast<size_t>(i)]));

        const float x = wave.getX() + static_cast<float>(px);
        const float yTop = midY - pk * halfH;
        const float yBot = midY + pk * halfH;
        if (px == 0)
        {
            upper.startNewSubPath(x, yTop);
            lower.startNewSubPath(x, yBot);
        }
        else
        {
            upper.lineTo(x, yTop);
            lower.lineTo(x, yBot);
        }
    }

    juce::ColourGradient wGrad(colors::cyan, wave.getX(), wave.getY(),
                               colors::violet, wave.getRight(), wave.getBottom(), false);
    g.setGradientFill(wGrad);
    g.strokePath(upper, juce::PathStrokeType(1.4f));
    g.strokePath(lower, juce::PathStrokeType(1.4f));

    // Transient markers (small amber ticks at bottom)
    g.setColour(colors::amber.withAlpha(0.75f));
    for (int64_t t : analysis.transients)
    {
        const float tx = wave.getX() + (static_cast<float>(t) / total) * wave.getWidth();
        g.drawVerticalLine(static_cast<int>(tx), wave.getBottom() - 8.0f, wave.getBottom());
    }

    // Slice markers & labels
    g.setFont(10.0f);
    for (size_t i = 0; i < slices.size(); ++i)
    {
        const auto& s = slices[i];
        const float x0 = wave.getX() + (static_cast<float>(s.startSample) / total) * wave.getWidth();
        g.setColour(s.locked ? colors::amber : (s.favorite ? colors::magenta : colors::cyan.withAlpha(0.7f)));
        g.drawVerticalLine(static_cast<int>(x0), wave.getY(), wave.getBottom());
        if (slices.size() <= 32 || i % 2 == 0)
        {
            g.setColour(s.index == selectedSlice_ ? colors::textPrimary : colors::textMuted);
            g.drawText(juce::String(s.index + 1), static_cast<int>(x0 + 3), static_cast<int>(wave.getY() + 4), 22, 12, juce::Justification::left);
        }
    }

    // Playhead
    const float ph = processor_.getAudioEngine().getPrimaryPlayhead();
    if (ph >= 0.0f)
    {
        const float px = wave.getX() + ph * wave.getWidth();
        g.setColour(colors::textPrimary);
        g.drawLine(px, wave.getY(), px, wave.getBottom(), 2.0f);
    }

    // Sample name overlay badge
    g.setColour(colors::bgDark.withAlpha(0.72f));
    g.fillRoundedRectangle(wave.getRight() - 250.0f, wave.getY() + 6.0f, 242.0f, 20.0f, 4.0f);
    g.setColour(colors::textPrimary);
    g.setFont(11.0f);
    g.drawText(juce::String(processor_.getAudioEngine().getSampleName()) + "  •  "
                   + juce::String(slices.size()) + " slices  •  ~"
                   + juce::String(static_cast<int>(analysis.estimatedBpm)) + " BPM",
               wave.getRight() - 246.0f, wave.getY() + 6.0f, 234.0f, 20.0f, juce::Justification::centredRight);

    if (showEditorBar_)
    {
        auto row2 = getLocalBounds().reduced(8).removeFromBottom(30);
        const int cw = row2.getWidth() / 6;
        static constexpr const char* kLabels[] = { "FADE IN", "FADE OUT", "GAIN", "PAN", "PITCH", "PROB" };
        g.setColour(colors::textMuted);
        g.setFont(9.5f);
        for (int i = 0; i < 6; ++i)
            g.drawText(kLabels[i], row2.getX() + i * cw + 2, row2.getY() - 10, 65, 11, juce::Justification::left);
    }
}

void WaveformRenderer::mouseDown(const juce::MouseEvent& e)
{
    const auto wave = getWaveArea();
    if (!wave.contains(e.getPosition()))
        return;

    const auto slices = processor_.getAudioEngine().getSlicesCopy();
    const int64_t total = std::max<int64_t>(1, processor_.getAudioEngine().getNumSampleFrames());
    const float normX = std::clamp(static_cast<float>(e.x - wave.getX()) / static_cast<float>(std::max(1, wave.getWidth())), 0.0f, 1.0f);

    // Check if grabbing near an internal slice boundary
    draggingBoundary_ = -1;
    for (size_t i = 1; i < slices.size(); ++i)
    {
        const float bx = wave.getX() + (static_cast<float>(slices[i].startSample) / total) * wave.getWidth();
        if (std::abs(static_cast<float>(e.x) - bx) < 6.0f)
        {
            draggingBoundary_ = static_cast<int>(i);
            return;
        }
    }

    // Select & audition clicked slice
    const int64_t clickSamp = static_cast<int64_t>(normX * total);
    for (const auto& s : slices)
    {
        if (clickSamp >= s.startSample && clickSamp <= s.endSample)
        {
            selectedSlice_ = s.index;
            syncSliceEditorControls();
            processor_.auditionSlice(selectedSlice_);
            repaint();
            break;
        }
    }
}

void WaveformRenderer::mouseDrag(const juce::MouseEvent& e)
{
    if (draggingBoundary_ <= 0)
        return;
    const auto wave = getWaveArea();
    const float normX = std::clamp(static_cast<float>(e.x - wave.getX()) / static_cast<float>(std::max(1, wave.getWidth())), 0.0f, 1.0f);
    processor_.getAudioEngine().moveSliceBoundaryNormalized(draggingBoundary_, normX);
    repaint();
}

void WaveformRenderer::mouseUp(const juce::MouseEvent&)
{
    draggingBoundary_ = -1;
}

void WaveformRenderer::mouseDoubleClick(const juce::MouseEvent& e)
{
    const auto wave = getWaveArea();
    if (!wave.contains(e.getPosition()))
        return;
    const float normX = std::clamp(static_cast<float>(e.x - wave.getX()) / static_cast<float>(std::max(1, wave.getWidth())), 0.0f, 1.0f);
    const int added = processor_.getAudioEngine().addSliceAtNormalized(normX);
    if (added >= 0)
    {
        selectedSlice_ = added;
        refreshFromProcessor();
    }
}

} // namespace glitchwiz::ui
