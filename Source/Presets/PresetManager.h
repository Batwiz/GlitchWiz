#pragma once

#include "DNA/GlitchDna.h"
#include <string>
#include <vector>

namespace glitchwiz
{

/**
 * Factory & User Preset with multi-DNA support and cloud-sync-ready metadata envelope.
 */
struct GlitchPreset
{
    std::string id;
    std::string name = "Init Glitch";
    std::string category = "Vocal Chops";
    std::string author = "GlitchWiz";
    bool isFactory = false;
    bool favorite = false;
    int revision = 1;
    int64_t updatedAtEpoch = 0;
    std::string syncChecksum;
    std::vector<GlitchDna> dnaBank; // A preset may contain multiple DNA patterns!
    int activeDnaIndex = 0;

    std::string toJson() const;
    static bool fromJson(const std::string& json, GlitchPreset& out);
};

class PresetManager
{
public:
    PresetManager();

    const std::vector<GlitchPreset>& getPresets() const noexcept { return presets_; }
    std::vector<GlitchPreset>& getPresetsMutable() noexcept { return presets_; }

    int getCurrentIndex() const noexcept { return currentIndex_; }
    const GlitchPreset* getCurrentPreset() const noexcept;
    void setCurrentIndex(int idx) noexcept;

    int saveUserPreset(const std::string& name, const std::string& category, const GlitchDna& activeDna);
    bool toggleFavorite(int index);
    bool deleteUserPreset(int index);

    // Autosave / Export / Import
    std::string exportPresetJson(int index) const;
    int importPresetJson(const std::string& json);
    void setAutosaveDna(const GlitchDna& dna);
    const GlitchDna& getAutosaveDna() const noexcept { return autosaveDna_; }

private:
    void seedFactoryPresets();

    std::vector<GlitchPreset> presets_;
    int currentIndex_ = 0;
    GlitchDna autosaveDna_;
};

} // namespace glitchwiz
