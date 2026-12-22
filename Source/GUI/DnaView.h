#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include <array>

namespace glitchwiz::ui
{

/**
 * Centerpiece Glitch DNA™ Studio View:
 *  - Active DNA Signature Card + History Undo/Redo + Snapshot/Save/Export/Import
 *  - Evolution Slider (0-100%) + Mutate DNA + 10 Trait Lock Checkboxes
 *  - DNA Fusion Lab (Parent A / Parent B / 7 Modes -> Child DNA + Similarity)
 *  - Searchable, Taggable, Sortable DNA Browser
 */
class DnaView final : public juce::Component
{
public:
    explicit DnaView(GlitchWizAudioProcessor& processor);

    void paint(juce::Graphics& g) override;
    void resized() override;
    void refreshFromProcessor();

private:
    void rebuildBrowserList();
    void updateTraitLockFlags();
    void syncTraitLocksFromCurrent();
    void updateSimilarityReadout();
    void updateParentCombos();

    GlitchWizAudioProcessor& processor_;

    // Left Column: Active DNA + Evolution + Trait Locks
    juce::Label sigBadge_;
    juce::Label dnaMetaLabel_;
    juce::TextButton newDnaBtn_ { "NEW DNA" };
    juce::TextButton mutateBtn_ { "MUTATE DNA" };
    juce::TextButton undoBtn_ { "UNDO" };
    juce::TextButton redoBtn_ { "REDO" };
    juce::TextButton snapBtn_ { "SNAPSHOT" };
    juce::TextButton saveBtn_ { "SAVE DNA" };
    juce::TextButton exportBtn_ { "EXPORT JSON" };
    juce::TextButton importBtn_ { "IMPORT JSON" };

    juce::Slider evoSlider_;
    juce::Label evoLabel_;
    std::array<juce::ToggleButton, 10> traitLocks_;

    // Fusion Lab (Parent A + Parent B -> Child)
    juce::ComboBox parentABox_, parentBBox_, fusionModeBox_;
    juce::TextButton fuseBtn_ { "FUSE -> CHILD DNA" };
    juce::Label compareLabel_;

    // Right Column: DNA Browser
    juce::TextEditor searchEdit_;
    juce::ComboBox tagFilterBox_, sortBox_;
    juce::ToggleButton favOnlyBtn_ { "FAV ONLY" };
    juce::ListBox browserList_;
    juce::TextButton recallBtn_ { "RECALL" };
    juce::TextButton favBtn_ { "FAV" };
    juce::TextButton dupBtn_ { "DUPLICATE" };
    juce::TextButton delBtn_ { "DELETE" };
    juce::TextButton setParentABtn_ { "SET A" };
    juce::TextButton setParentBBtn_ { "SET B" };

    std::vector<const GlitchDna*> filteredItems_;
    std::unique_ptr<juce::FileChooser> fileChooser_;
    bool updatingLocks_ = false;

    struct BrowserModel final : public juce::ListBoxModel
    {
        DnaView& owner;
        explicit BrowserModel(DnaView& o) : owner(o) {}
        int getNumRows() override { return static_cast<int>(owner.filteredItems_.size()); }
        void paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) override;
    };
    BrowserModel browserModel_ { *this };
};

} // namespace glitchwiz::ui
