#include "PluginEditor.h"

namespace glitchwiz
{

GlitchWizAudioProcessorEditor::GlitchWizAudioProcessorEditor(GlitchWizAudioProcessor& p)
    : AudioProcessorEditor(&p),
      processor_(p),
      waveformView_(p),
      sequencerView_(p),
      dnaView_(p),
      fxRackView_(p),
      macrosBar_(p)
{
    setLookAndFeel(&lnf_);

    // Header
    brandLabel_.setText("GLITCHWIZ", juce::dontSendNotification);
    brandLabel_.setFont(juce::FontOptions(22.0f, juce::Font::bold));
    brandLabel_.setColour(juce::Label::textColourId, ui::colors::cyan);
    addAndMakeVisible(brandLabel_);

    dnaPill_.setFont(juce::FontOptions(11.5f, juce::Font::bold));
    dnaPill_.setColour(juce::Label::textColourId, ui::colors::violet.brighter(0.3f));
    dnaPill_.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(dnaPill_);

    loadSampleBtn_.setColour(juce::TextButton::buttonColourId, ui::colors::cyan.withAlpha(0.24f));
    loadSampleBtn_.setColour(juce::TextButton::textColourOffId, ui::colors::cyan.brighter(0.3f));
    loadSampleBtn_.onClick = [this] {
        fileChooser_ = std::make_unique<juce::FileChooser>(
            "Load Audio Sample (WAV / AIFF / FLAC / MP3)", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3");
        fileChooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this](const juce::FileChooser& fc) {
                auto file = fc.getResult();
                if (file.existsAsFile())
                {
                    processor_.loadSampleFromFile(file);
                    refreshAllViews();
                }
            });
    };
    addAndMakeVisible(loadSampleBtn_);

    presetBox_.onChange = [this] {
        const int idx = presetBox_.getSelectedId() - 1;
        if (idx >= 0)
        {
            processor_.loadPreset(idx);
            refreshAllViews();
        }
    };
    addAndMakeVisible(presetBox_);

    savePresetBtn_.setColour(juce::TextButton::buttonColourId, ui::colors::emerald.withAlpha(0.24f));
    savePresetBtn_.setColour(juce::TextButton::textColourOffId, ui::colors::emerald.brighter(0.3f));
    savePresetBtn_.onClick = [this] {
        auto* dlg = new juce::AlertWindow("Save User Preset", "Enter preset name:", juce::MessageBoxIconType::NoIcon);
        dlg->addTextEditor("name", juce::String(processor_.getDnaEngine().getCurrent().name), "Name:");
        dlg->addTextEditor("cat", "Vocal Chops", "Category:");
        dlg->addButton("Save", 1);
        dlg->addButton("Cancel", 0);
        dlg->enterModalState(true, juce::ModalCallbackFunction::create([this, dlg](int result) {
            if (result == 1)
            {
                processor_.saveUserPreset(dlg->getTextEditorContents("name"), dlg->getTextEditorContents("cat"));
                refreshPresetCombo();
            }
        }), true);
    };
    addAndMakeVisible(savePresetBtn_);

    seqPlayBtn_.setColour(juce::ToggleButton::tickColourId, ui::colors::emerald);
    addAndMakeVisible(seqPlayBtn_);
    addAndMakeVisible(syncBtn_);

    seqPlayAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        processor_.getApvts(), params::kSequencerActive, seqPlayBtn_);
    syncAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        processor_.getApvts(), params::kTempoSync, syncBtn_);

    bpmLabel_.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    bpmLabel_.setColour(juce::Label::textColourId, ui::colors::amber);
    bpmLabel_.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(bpmLabel_);

    // Tab buttons
    static constexpr const char* kTabs[4] = { "PERFORM & SLICES", "32-STEP SEQUENCER", "GLITCH DNA™", "FX RACK (16)" };
    for (int i = 0; i < 4; ++i)
    {
        auto& tb = tabButtons_[static_cast<size_t>(i)];
        tb.setButtonText(kTabs[i]);
        tb.setClickingTogglesState(false);
        tb.onClick = [this, i] { setActiveTab(static_cast<Tab>(i)); };
        addAndMakeVisible(tb);
    }

    // Main Views
    addAndMakeVisible(waveformView_);
    addChildComponent(sequencerView_);
    addChildComponent(dnaView_);
    addChildComponent(fxRackView_);
    addAndMakeVisible(macrosBar_);

    // Interactive MIDI audition pads (C3..B3 = notes 60..71)
    for (int i = 0; i < 12; ++i)
    {
        const int note = 60 + i;
        auto& pad = midiPads_[static_cast<size_t>(i)];
        pad.setColour(juce::TextButton::buttonColourId, ui::colors::bgElevated);
        pad.onClick = [this, note] { processor_.auditionMidiNote(note); };
        addAndMakeVisible(pad);
    }

    statusBar_.setFont(11.0f);
    statusBar_.setColour(juce::Label::textColourId, ui::colors::textMuted);
    addAndMakeVisible(statusBar_);

    refreshPresetCombo();
    setActiveTab(Tab::Perform);
    refreshAllViews();

    setResizable(true, true);
    setResizeLimits(1060, 700, 1920, 1200);
    setSize(1280, 820);
    startTimerHz(20);
}

GlitchWizAudioProcessorEditor::~GlitchWizAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void GlitchWizAudioProcessorEditor::setActiveTab(Tab tab)
{
    activeTab_ = tab;
    waveformView_.setVisible(tab == Tab::Perform);
    sequencerView_.setVisible(tab == Tab::Sequencer);
    dnaView_.setVisible(tab == Tab::Dna);
    fxRackView_.setVisible(tab == Tab::FxRack);

    for (int i = 0; i < 4; ++i)
    {
        const bool active = (i == static_cast<int>(tab));
        auto& tb = tabButtons_[static_cast<size_t>(i)];
        const juce::Colour accent = (i == 2) ? ui::colors::violet : (i == 3 ? ui::colors::emerald : ui::colors::cyan);
        tb.setColour(juce::TextButton::buttonColourId, active ? accent.withAlpha(0.32f) : ui::colors::bgCard);
        tb.setColour(juce::TextButton::textColourOffId, active ? ui::colors::textPrimary : ui::colors::textMuted);
    }
    refreshAllViews();
}

void GlitchWizAudioProcessorEditor::refreshPresetCombo()
{
    presetBox_.clear(juce::dontSendNotification);
    const auto& presets = processor_.getPresetManager().getPresets();
    for (size_t i = 0; i < presets.size(); ++i)
    {
        const juce::String label = (presets[i].favorite ? "★ " : "") + juce::String(presets[i].name);
        presetBox_.addItem(label, static_cast<int>(i + 1));
    }
    presetBox_.setSelectedId(processor_.getPresetManager().getCurrentIndex() + 1, juce::dontSendNotification);
}

void GlitchWizAudioProcessorEditor::refreshAllViews()
{
    const auto& dna = processor_.getDnaEngine().getCurrent();
    dnaPill_.setText("DNA: " + juce::String(dna.signature), juce::dontSendNotification);
    statusBar_.setText(processor_.getLastAiReport(), juce::dontSendNotification);

    // Update MIDI pad labels showing unique slice chain per key!
    for (int i = 0; i < 12; ++i)
    {
        const int note = 60 + i;
        const auto& seq = processor_.getMidiProcessor().getSequenceForNote(note);
        juce::String chain;
        const int showLen = std::min(4, seq.length);
        for (int j = 0; j < showLen; ++j)
            chain += (j ? "-" : "") + juce::String(seq.slices[static_cast<size_t>(j)] + 1);
        midiPads_[static_cast<size_t>(i)].setButtonText(
            juce::String(MidiProcessor::noteNumberToName(note)) + "\n[" + chain + "]");
    }

    waveformView_.refreshFromProcessor();
    sequencerView_.refreshFromProcessor();
    dnaView_.refreshFromProcessor();
    fxRackView_.refreshFromProcessor();
    lastSeenRevision_ = processor_.getStateRevision();
}

void GlitchWizAudioProcessorEditor::timerCallback()
{
    bpmLabel_.setText(juce::String(static_cast<int>(processor_.getCurrentBpm())) + " BPM", juce::dontSendNotification);
    macrosBar_.setPeakLevel(processor_.getAudioEngine().getMasterPeak());

    if (processor_.getStateRevision() != lastSeenRevision_)
        refreshAllViews();
    else
    {
        if (activeTab_ == Tab::Perform) waveformView_.repaint();
        else if (activeTab_ == Tab::Sequencer) sequencerView_.repaint();
    }
}

bool GlitchWizAudioProcessorEditor::isInterestedInFileDrag(const juce::StringArray& files)
{
    for (const auto& f : files)
    {
        const auto ext = juce::File(f).getFileExtension().toLowerCase();
        if (ext == ".wav" || ext == ".aif" || ext == ".aiff" || ext == ".flac" || ext == ".mp3")
            return true;
    }
    return false;
}

void GlitchWizAudioProcessorEditor::fileDragEnter(const juce::StringArray&, int, int)
{
    isDraggingFile_ = true;
    repaint();
}

void GlitchWizAudioProcessorEditor::fileDragExit(const juce::StringArray&)
{
    isDraggingFile_ = false;
    repaint();
}

void GlitchWizAudioProcessorEditor::filesDropped(const juce::StringArray& files, int, int)
{
    isDraggingFile_ = false;
    for (const auto& f : files)
    {
        juce::File file(f);
        if (file.existsAsFile() && processor_.loadSampleFromFile(file))
        {
            refreshAllViews();
            break;
        }
    }
    repaint();
}

void GlitchWizAudioProcessorEditor::resized()
{
    auto b = getLocalBounds().reduced(10);

    // Header
    auto header = b.removeFromTop(42);
    brandLabel_.setBounds(header.removeFromLeft(148));
    dnaPill_.setBounds(header.removeFromLeft(155).reduced(2, 6));
    loadSampleBtn_.setBounds(header.removeFromLeft(116).reduced(3, 6));
    header.removeFromLeft(6);
    presetBox_.setBounds(header.removeFromLeft(220).reduced(2, 6));
    savePresetBtn_.setBounds(header.removeFromLeft(62).reduced(2, 6));
    bpmLabel_.setBounds(header.removeFromRight(76));
    syncBtn_.setBounds(header.removeFromRight(66));
    seqPlayBtn_.setBounds(header.removeFromRight(92));

    b.removeFromTop(6);
    // Tabs
    auto tabs = b.removeFromTop(30);
    const int tw = tabs.getWidth() / 4;
    for (int i = 0; i < 4; ++i)
        tabButtons_[static_cast<size_t>(i)].setBounds(tabs.removeFromLeft(tw).reduced(2, 0));

    b.removeFromTop(6);

    // Bottom Dock: Status + MIDI Key Pads + Macros Bar
    statusBar_.setBounds(b.removeFromBottom(20));
    b.removeFromBottom(4);
    macrosBar_.setBounds(b.removeFromBottom(98));
    b.removeFromBottom(6);

    auto padRow = b.removeFromBottom(48);
    const int pw = padRow.getWidth() / 12;
    for (int i = 0; i < 12; ++i)
        midiPads_[static_cast<size_t>(i)].setBounds(padRow.removeFromLeft(pw).reduced(2));

    b.removeFromBottom(6);

    // Center Workspace
    waveformView_.setBounds(b);
    sequencerView_.setBounds(b);
    dnaView_.setBounds(b);
    fxRackView_.setBounds(b);
}

void GlitchWizAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(ui::colors::bgDark);

    // Subtle header panel backing
    auto header = getLocalBounds().reduced(10).removeFromTop(42).toFloat();
    g.setColour(ui::colors::bgPanel);
    g.fillRoundedRectangle(header, 8.0f);
    g.setColour(ui::colors::border);
    g.drawRoundedRectangle(header, 8.0f, 1.0f);

    // DNA Pill backing
    auto pill = dnaPill_.getBounds().toFloat();
    g.setColour(ui::colors::violet.withAlpha(0.18f));
    g.fillRoundedRectangle(pill, 12.0f);
    g.setColour(ui::colors::violet.withAlpha(0.7f));
    g.drawRoundedRectangle(pill, 12.0f, 1.0f);

    if (isDraggingFile_)
    {
        g.setColour(ui::colors::cyan.withAlpha(0.18f));
        g.fillAll();
        g.setColour(ui::colors::cyan);
        g.drawRect(getLocalBounds().reduced(8), 3);
        g.setFont(juce::FontOptions(24.0f, juce::Font::bold));
        g.drawText("DROP AUDIO SAMPLE (WAV / AIFF / FLAC / MP3)", getLocalBounds(), juce::Justification::centred);
    }
}

} // namespace glitchwiz
