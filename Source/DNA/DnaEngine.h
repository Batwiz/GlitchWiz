#pragma once

#include "DNA/GlitchDna.h"
#include "DNA/DnaEvolutionEngine.h"
#include <string>
#include <vector>

namespace glitchwiz
{

/**
 * Manages the active Glitch DNA™, unlimited saved library,
 * unlimited undo/redo mutation history, snapshots, clone/duplicate/rename/favorite/delete.
 */
class DnaEngine
{
public:
    DnaEngine();

    const GlitchDna& getCurrent() const noexcept { return current_; }
    GlitchDna& getCurrentMutable() noexcept { return current_; }
    void setCurrent(const GlitchDna& dna, bool pushHistory = true);

    // Core Glitch DNA™ actions
    GlitchDna mutateCurrent(float evolutionAmount, const std::vector<SliceInfo>& slices, uint64_t newSeed);
    GlitchDna fuseIntoCurrent(const GlitchDna& parentA, const GlitchDna& parentB, FusionMode mode, uint64_t newSeed);
    void snapshotCurrent(const std::string& label = "");

    // Unlimited Undo / Redo history
    bool canUndo() const noexcept { return historyIndex_ > 0; }
    bool canRedo() const noexcept { return historyIndex_ + 1 < history_.size(); }
    bool undo();
    bool redo();
    const std::vector<GlitchDna>& getHistory() const noexcept { return history_; }
    size_t getHistoryIndex() const noexcept { return historyIndex_; }

    // Unlimited independent DNA repository
    const std::vector<GlitchDna>& getLibrary() const noexcept { return library_; }
    std::vector<GlitchDna>& getLibraryMutable() noexcept { return library_; }

    int saveToLibrary(const GlitchDna& dna);
    bool recallFromLibrary(const std::string& idOrSignature);
    bool renameInLibrary(const std::string& id, const std::string& newName);
    bool duplicateInLibrary(const std::string& id);
    bool toggleFavoriteInLibrary(const std::string& id);
    bool setStarRating(const std::string& id, int stars);
    bool deleteFromLibrary(const std::string& id);
    const GlitchDna* findByIdOrSignature(const std::string& idOrSignature) const;

    DnaEvolutionEngine& getEvolutionEngine() noexcept { return evolution_; }
    const DnaEvolutionEngine& getEvolutionEngine() const noexcept { return evolution_; }

private:
    void seedFactoryLibrary();
    void pushToHistory(const GlitchDna& dna);

    GlitchDna current_;
    std::vector<GlitchDna> history_;
    size_t historyIndex_ = 0;
    std::vector<GlitchDna> library_;
    DnaEvolutionEngine evolution_;
};

} // namespace glitchwiz
