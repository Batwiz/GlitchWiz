#include "GUI/DnaView.h"
#include "GUI/LookAndFeel.h"

namespace glitchwiz::ui
{

void DnaView::BrowserModel::paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (row < 0 || row >= static_cast<int>(owner.filteredItems_.size()))
        return;
    const auto* dna = owner.filteredItems_[static_cast<size_t>(row)];
    if (!dna) return;

    if (selected)
    {
        g.setColour(colors::violet.withAlpha(0.28f));
        g.fillRoundedRectangle(1.0f, 1.0f, static_cast<float>(w - 2), static_cast<float>(h - 2), 4.0f);
    }

    const auto labelCol = juce::Colour::fromString(juce::String(dna->colorLabel).replace("#", "FF"));
    g.setColour(labelCol);
    g.fillEllipse(8.0f, static_cast<float>(h) * 0.5f - 4.0f, 8.0f, 8.0f);

    g.setColour(colors::textPrimary);
    g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    g.drawText((dna->favorite ? "★ " : "") + juce::String(dna->name), 22, 2, w - 190, h / 2, juce::Justification::centredLeft);

    g.setColour(colors::cyan);
    g.setFont(10.5f);
    g.drawText(juce::String(dna->signature), w - 165, 2, 158, h / 2, juce::Justification::centredRight);

    g.setColour(colors::textMuted);
    g.setFont(10.0f);
    juce::String meta = juce::String(dna->genre) + "  •  " + juce::String(static_cast<int>(dna->bpm)) + " BPM  •  "
                      + juce::String(dna->musicalKey) + " " + juce::String(dna->scale)
                      + "  •  Gen " + juce::String(dna->generation);
    g.drawText(meta, 22, h / 2 - 1, w - 30, h / 2, juce::Justification::centredLeft);
}

DnaView::DnaView(GlitchWizAudioProcessor& proc)
    : processor_(proc)
{
    sigBadge_.setFont(juce::FontOptions(18.0f, juce::Font::bold));
    sigBadge_.setColour(juce::Label::textColourId, colors::cyan);
    addAndMakeVisible(sigBadge_);

    dnaMetaLabel_.setFont(11.5f);
    dnaMetaLabel_.setColour(juce::Label::textColourId, colors::textMuted);
    addAndMakeVisible(dnaMetaLabel_);

    auto setupBtn = [&](juce::TextButton& b, juce::Colour col) {
        b.setColour(juce::TextButton::buttonColourId, col.withAlpha(0.24f));
        b.setColour(juce::TextButton::textColourOffId, col.brighter(0.35f));
        addAndMakeVisible(b);
    };
    setupBtn(newDnaBtn_, colors::magenta);
    setupBtn(mutateBtn_, colors::violet);
    setupBtn(undoBtn_, colors::cyan);
    setupBtn(redoBtn_, colors::cyan);
    setupBtn(snapBtn_, colors::amber);
    setupBtn(saveBtn_, colors::emerald);
    setupBtn(exportBtn_, colors::textMuted);
    setupBtn(importBtn_, colors::textMuted);
    setupBtn(fuseBtn_, colors::magenta);

    newDnaBtn_.onClick = [this] { processor_.triggerRandomize(); refreshFromProcessor(); };
    mutateBtn_.onClick = [this] {
        processor_.mutateDna(static_cast<float>(evoSlider_.getValue()) * 0.01f);
        refreshFromProcessor();
    };
    undoBtn_.onClick = [this] { processor_.undoDna(); refreshFromProcessor(); };
    redoBtn_.onClick = [this] { processor_.redoDna(); refreshFromProcessor(); };
    snapBtn_.onClick = [this] {
        processor_.getDnaEngine().snapshotCurrent();
        refreshFromProcessor();
    };
    saveBtn_.onClick = [this] {
        GlitchDna cur = processor_.getDnaEngine().getCurrent();
        processor_.captureCurrentStateIntoDna(cur);
        cur.folder = "User";
        processor_.getDnaEngine().saveToLibrary(cur);
        refreshFromProcessor();
    };
    exportBtn_.onClick = [this] {
        fileChooser_ = std::make_unique<juce::FileChooser>("Export Glitch DNA (.gwdna)", juce::File(), "*.gwdna;*.json");
        fileChooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
            [this](const juce::FileChooser& fc) {
                auto file = fc.getResult();
                if (file != juce::File())
                    file.replaceWithText(processor_.getDnaEngine().getCurrent().toJson());
            });
    };
    importBtn_.onClick = [this] {
        fileChooser_ = std::make_unique<juce::FileChooser>("Import Glitch DNA (.gwdna)", juce::File(), "*.gwdna;*.json");
        fileChooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this](const juce::FileChooser& fc) {
                auto file = fc.getResult();
                if (file.existsAsFile())
                {
                    GlitchDna imported;
                    if (GlitchDna::fromJson(file.loadFileAsString().toStdString(), imported))
                    {
                        processor_.getDnaEngine().saveToLibrary(imported);
                        processor_.getDnaEngine().setCurrent(imported, true);
                        processor_.applyDnaToEngines(imported);
                        refreshFromProcessor();
                    }
                }
            });
    };

    // Evolution slider (0%..100%)
    evoLabel_.setText("DNA EVOLUTION (0% = Identical  |  100% = Completely New)", juce::dontSendNotification);
    evoLabel_.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    evoLabel_.setColour(juce::Label::textColourId, colors::violet.brighter(0.3f));
    addAndMakeVisible(evoLabel_);

    evoSlider_.setSliderStyle(juce::Slider::LinearHorizontal);
    evoSlider_.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 22);
    evoSlider_.setRange(0.0, 100.0, 10.0);
    evoSlider_.setValue(40.0);
    evoSlider_.setTextValueSuffix("%");
    evoSlider_.setColour(juce::Slider::trackColourId, colors::violet);
    addAndMakeVisible(evoSlider_);

    // 10 Trait Locks
    static constexpr const char* kLockNames[10] = {
        "Slice Selection", "Slice Order", "Timing", "Groove", "FX",
        "Pitch", "Reverse", "Repeats", "Speed", "Humanization"
    };
    for (int i = 0; i < 10; ++i)
    {
        auto& tb = traitLocks_[static_cast<size_t>(i)];
        tb.setButtonText(kLockNames[i]);
        tb.onClick = [this] { if (!updatingLocks_) updateTraitLockFlags(); };
        addAndMakeVisible(tb);
    }

    // Fusion Lab
    addAndMakeVisible(parentABox_);
    addAndMakeVisible(parentBBox_);
    for (int i = 0; i < static_cast<int>(FusionMode::Count); ++i)
        fusionModeBox_.addItem(fusionModeName(static_cast<FusionMode>(i)), i + 1);
    fusionModeBox_.setSelectedId(1);
    addAndMakeVisible(fusionModeBox_);

    parentABox_.onChange = [this] { updateSimilarityReadout(); };
    parentBBox_.onChange = [this] { updateSimilarityReadout(); };
    fuseBtn_.onClick = [this] {
        const auto& lib = processor_.getDnaEngine().getLibrary();
        const int ia = parentABox_.getSelectedId() - 1;
        const int ib = parentBBox_.getSelectedId() - 1;
        if (ia >= 0 && ia < static_cast<int>(lib.size()) && ib >= 0 && ib < static_cast<int>(lib.size()))
        {
            const auto mode = static_cast<FusionMode>(std::max(0, fusionModeBox_.getSelectedId() - 1));
            processor_.fuseDna(lib[static_cast<size_t>(ia)], lib[static_cast<size_t>(ib)], mode);
            refreshFromProcessor();
        }
    };

    compareLabel_.setFont(11.0f);
    compareLabel_.setColour(juce::Label::textColourId, colors::textMuted);
    addAndMakeVisible(compareLabel_);

    // DNA Browser
    searchEdit_.setTextToShowWhenEmpty("Search name, signature, key, tag...", colors::textMuted);
    searchEdit_.onTextChange = [this] { rebuildBrowserList(); };
    addAndMakeVisible(searchEdit_);

    tagFilterBox_.addItem("All Tags", 1);
    const auto& stdTags = DnaBrowser::allStandardTags();
    for (size_t i = 0; i < stdTags.size(); ++i)
        tagFilterBox_.addItem(stdTags[i], static_cast<int>(i + 2));
    tagFilterBox_.setSelectedId(1);
    tagFilterBox_.onChange = [this] { rebuildBrowserList(); };
    addAndMakeVisible(tagFilterBox_);

    sortBox_.addItemList({ "Name", "Recent", "Most Used", "Rating", "BPM", "Energy", "Complexity" }, 1);
    sortBox_.setSelectedId(1);
    sortBox_.onChange = [this] { rebuildBrowserList(); };
    addAndMakeVisible(sortBox_);

    favOnlyBtn_.onClick = [this] { rebuildBrowserList(); };
    addAndMakeVisible(favOnlyBtn_);

    browserList_.setModel(&browserModel_);
    browserList_.setRowHeight(40);
    browserList_.setColour(juce::ListBox::backgroundColourId, colors::bgDark);
    addAndMakeVisible(browserList_);

    setupBtn(recallBtn_, colors::emerald);
    setupBtn(favBtn_, colors::amber);
    setupBtn(dupBtn_, colors::cyan);
    setupBtn(delBtn_, colors::magenta);
    setupBtn(setParentABtn_, colors::violet);
    setupBtn(setParentBBtn_, colors::violet);

    recallBtn_.onClick = [this] {
        const int r = browserList_.getSelectedRow();
        if (r >= 0 && r < static_cast<int>(filteredItems_.size()))
        {
            const std::string id = filteredItems_[static_cast<size_t>(r)]->id;
            if (processor_.getDnaEngine().recallFromLibrary(id))
                processor_.applyDnaToEngines(processor_.getDnaEngine().getCurrent());
            refreshFromProcessor();
        }
    };
    favBtn_.onClick = [this] {
        const int r = browserList_.getSelectedRow();
        if (r >= 0 && r < static_cast<int>(filteredItems_.size()))
        {
            processor_.getDnaEngine().toggleFavoriteInLibrary(filteredItems_[static_cast<size_t>(r)]->id);
            rebuildBrowserList();
        }
    };
    dupBtn_.onClick = [this] {
        const int r = browserList_.getSelectedRow();
        if (r >= 0 && r < static_cast<int>(filteredItems_.size()))
        {
            processor_.getDnaEngine().duplicateInLibrary(filteredItems_[static_cast<size_t>(r)]->id);
            refreshFromProcessor();
        }
    };
    delBtn_.onClick = [this] {
        const int r = browserList_.getSelectedRow();
        if (r >= 0 && r < static_cast<int>(filteredItems_.size()))
        {
            processor_.getDnaEngine().deleteFromLibrary(filteredItems_[static_cast<size_t>(r)]->id);
            refreshFromProcessor();
        }
    };
    setParentABtn_.onClick = [this] {
        const int r = browserList_.getSelectedRow();
        if (r >= 0 && r < static_cast<int>(filteredItems_.size()))
        {
            const auto& lib = processor_.getDnaEngine().getLibrary();
            for (size_t i = 0; i < lib.size(); ++i)
                if (lib[i].id == filteredItems_[static_cast<size_t>(r)]->id)
                    parentABox_.setSelectedId(static_cast<int>(i + 1));
        }
    };
    setParentBBtn_.onClick = [this] {
        const int r = browserList_.getSelectedRow();
        if (r >= 0 && r < static_cast<int>(filteredItems_.size()))
        {
            const auto& lib = processor_.getDnaEngine().getLibrary();
            for (size_t i = 0; i < lib.size(); ++i)
                if (lib[i].id == filteredItems_[static_cast<size_t>(r)]->id)
                    parentBBox_.setSelectedId(static_cast<int>(i + 1));
        }
    };

    refreshFromProcessor();
}

void DnaView::syncTraitLocksFromCurrent()
{
    updatingLocks_ = true;
    const auto& cur = processor_.getDnaEngine().getCurrent();
    for (int i = 0; i < 10; ++i)
        traitLocks_[static_cast<size_t>(i)].setToggleState(
            cur.isTraitLocked(static_cast<DnaTraitBit>(1u << i)), juce::dontSendNotification);
    updatingLocks_ = false;
}

void DnaView::updateTraitLockFlags()
{
    auto& cur = processor_.getDnaEngine().getCurrentMutable();
    for (int i = 0; i < 10; ++i)
        cur.setTraitLocked(static_cast<DnaTraitBit>(1u << i),
                           traitLocks_[static_cast<size_t>(i)].getToggleState());
}

void DnaView::updateParentCombos()
{
    const int prevA = parentABox_.getSelectedId();
    const int prevB = parentBBox_.getSelectedId();
    parentABox_.clear(juce::dontSendNotification);
    parentBBox_.clear(juce::dontSendNotification);
    const auto& lib = processor_.getDnaEngine().getLibrary();
    for (size_t i = 0; i < lib.size(); ++i)
    {
        const juce::String label = juce::String(lib[i].name) + " (" + juce::String(lib[i].signature) + ")";
        parentABox_.addItem(label, static_cast<int>(i + 1));
        parentBBox_.addItem(label, static_cast<int>(i + 1));
    }
    if (!lib.empty())
    {
        parentABox_.setSelectedId(std::clamp(prevA, 1, static_cast<int>(lib.size())), juce::dontSendNotification);
        parentBBox_.setSelectedId(std::clamp(prevB > 0 ? prevB : std::min<int>(2, static_cast<int>(lib.size())), 1, static_cast<int>(lib.size())), juce::dontSendNotification);
    }
}

void DnaView::updateSimilarityReadout()
{
    const auto& lib = processor_.getDnaEngine().getLibrary();
    const int ia = parentABox_.getSelectedId() - 1;
    const int ib = parentBBox_.getSelectedId() - 1;
    if (ia >= 0 && ia < static_cast<int>(lib.size()) && ib >= 0 && ib < static_cast<int>(lib.size()))
    {
        const float simAB = DnaEvolutionEngine::computeSimilarity(lib[static_cast<size_t>(ia)], lib[static_cast<size_t>(ib)]);
        const float simAC = DnaEvolutionEngine::computeSimilarity(lib[static_cast<size_t>(ia)], processor_.getDnaEngine().getCurrent());
        const float simBC = DnaEvolutionEngine::computeSimilarity(lib[static_cast<size_t>(ib)], processor_.getDnaEngine().getCurrent());
        compareLabel_.setText(
            "Compare  •  A↔B: " + juce::String(static_cast<int>(simAB * 100)) + "%   |   Child↔A: "
                + juce::String(static_cast<int>(simAC * 100)) + "%   |   Child↔B: "
                + juce::String(static_cast<int>(simBC * 100)) + "%",
            juce::dontSendNotification);
    }
}

void DnaView::rebuildBrowserList()
{
    DnaFilter f;
    f.searchQuery = searchEdit_.getText().toStdString();
    if (tagFilterBox_.getSelectedId() > 1)
        f.tag = tagFilterBox_.getText().toStdString();
    f.favoritesOnly = favOnlyBtn_.getToggleState();
    f.sortMode = static_cast<DnaSortMode>(std::max(0, sortBox_.getSelectedId() - 1));
    filteredItems_ = DnaBrowser::query(processor_.getDnaEngine().getLibrary(), f);
    browserList_.updateContent();
    browserList_.repaint();
}

void DnaView::refreshFromProcessor()
{
    const auto& cur = processor_.getDnaEngine().getCurrent();
    sigBadge_.setText("🧬 " + juce::String(cur.signature), juce::dontSendNotification);
    dnaMetaLabel_.setText(
        juce::String(cur.name) + "  •  Gen " + juce::String(cur.generation)
            + "  •  History " + juce::String(processor_.getDnaEngine().getHistoryIndex() + 1)
            + "/" + juce::String(processor_.getDnaEngine().getHistory().size())
            + (cur.parentASignature.empty() ? "" : ("  •  Parent: " + juce::String(cur.parentASignature))),
        juce::dontSendNotification);

    undoBtn_.setEnabled(processor_.getDnaEngine().canUndo());
    redoBtn_.setEnabled(processor_.getDnaEngine().canRedo());
    syncTraitLocksFromCurrent();
    updateParentCombos();
    updateSimilarityReadout();
    rebuildBrowserList();
    repaint();
}

void DnaView::resized()
{
    auto b = getLocalBounds().reduced(10);
    auto left = b.removeFromLeft(b.getWidth() * 52 / 100).reduced(4);
    b.removeFromLeft(8);
    auto right = b.reduced(4);

    // Left: Active DNA Header
    auto head = left.removeFromTop(64).reduced(6);
    sigBadge_.setBounds(head.removeFromTop(28));
    dnaMetaLabel_.setBounds(head.removeFromTop(20));

    auto actions1 = left.removeFromTop(30);
    newDnaBtn_.setBounds(actions1.removeFromLeft(86).reduced(2));
    mutateBtn_.setBounds(actions1.removeFromLeft(102).reduced(2));
    undoBtn_.setBounds(actions1.removeFromLeft(62).reduced(2));
    redoBtn_.setBounds(actions1.removeFromLeft(62).reduced(2));
    snapBtn_.setBounds(actions1.removeFromLeft(82).reduced(2));
    saveBtn_.setBounds(actions1.reduced(2));

    auto actions2 = left.removeFromTop(26);
    exportBtn_.setBounds(actions2.removeFromLeft(110).reduced(2));
    importBtn_.setBounds(actions2.removeFromLeft(110).reduced(2));

    left.removeFromTop(10);
    evoLabel_.setBounds(left.removeFromTop(18));
    evoSlider_.setBounds(left.removeFromTop(26));

    left.removeFromTop(8);
    // 2 columns x 5 rows of trait lock checkboxes
    auto locksArea = left.removeFromTop(112);
    const int lw = locksArea.getWidth() / 2;
    for (int i = 0; i < 10; ++i)
    {
        const int col = i / 5;
        const int row = i % 5;
        traitLocks_[static_cast<size_t>(i)].setBounds(locksArea.getX() + col * lw, locksArea.getY() + row * 22, lw, 20);
    }

    left.removeFromTop(12);
    // Fusion Lab
    auto fus = left.reduced(4);
    fus.removeFromTop(22);
    auto fRow1 = fus.removeFromTop(28);
    parentABox_.setBounds(fRow1.removeFromLeft(fRow1.getWidth() / 2 - 4).reduced(2));
    fRow1.removeFromLeft(8);
    parentBBox_.setBounds(fRow1.reduced(2));
    fus.removeFromTop(4);
    auto fRow2 = fus.removeFromTop(30);
    fusionModeBox_.setBounds(fRow2.removeFromLeft(155).reduced(2));
    fuseBtn_.setBounds(fRow2.reduced(2));
    fus.removeFromTop(4);
    compareLabel_.setBounds(fus.removeFromTop(22));

    // Right: DNA Browser
    right.removeFromTop(24);
    auto searchRow = right.removeFromTop(28);
    searchEdit_.setBounds(searchRow.removeFromLeft(searchRow.getWidth() - 180).reduced(2));
    tagFilterBox_.setBounds(searchRow.removeFromLeft(98).reduced(2));
    favOnlyBtn_.setBounds(searchRow.reduced(2));

    auto sortRow = right.removeFromTop(24);
    sortBox_.setBounds(sortRow.removeFromLeft(140).reduced(2));

    auto browBtns = right.removeFromBottom(32);
    const int bw = browBtns.getWidth() / 6;
    recallBtn_.setBounds(browBtns.removeFromLeft(bw).reduced(2));
    setParentABtn_.setBounds(browBtns.removeFromLeft(bw).reduced(2));
    setParentBBtn_.setBounds(browBtns.removeFromLeft(bw).reduced(2));
    favBtn_.setBounds(browBtns.removeFromLeft(bw).reduced(2));
    dupBtn_.setBounds(browBtns.removeFromLeft(bw).reduced(2));
    delBtn_.setBounds(browBtns.reduced(2));

    browserList_.setBounds(right.reduced(2));
}

void DnaView::paint(juce::Graphics& g)
{
    g.setColour(colors::bgCard);
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 8.0f);
    g.setColour(colors::border);
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), 8.0f, 1.0f);

    auto b = getLocalBounds().reduced(10);
    auto left = b.removeFromLeft(b.getWidth() * 52 / 100).reduced(4);
    b.removeFromLeft(8);
    auto right = b.reduced(4);

    // Active card outline
    auto card = left.removeFromTop(64).toFloat();
    g.setColour(colors::bgPanel);
    g.fillRoundedRectangle(card, 6.0f);
    g.setColour(colors::violet.withAlpha(0.75f));
    g.drawRoundedRectangle(card, 6.0f, 1.4f);

    // Fusion lab box
    left.removeFromTop(234);
    g.setColour(colors::bgPanel);
    g.fillRoundedRectangle(left.toFloat(), 6.0f);
    g.setColour(colors::border);
    g.drawRoundedRectangle(left.toFloat(), 6.0f, 1.0f);
    g.setColour(colors::magenta.brighter(0.25f));
    g.setFont(juce::FontOptions(11.5f, juce::Font::bold));
    g.drawText("DNA FUSION LAB (PARENT A  +  PARENT B  →  CHILD)", left.getX() + 8, left.getY() + 4, left.getWidth() - 16, 18, juce::Justification::centredLeft);

    // Browser header
    g.setColour(colors::cyan);
    g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    g.drawText("GLITCH DNA™ BROWSER (" + juce::String(processor_.getDnaEngine().getLibrary().size()) + " PATTERNS)",
               right.getX() + 4, right.getY() + 2, right.getWidth(), 18, juce::Justification::centredLeft);
}

} // namespace glitchwiz::ui
