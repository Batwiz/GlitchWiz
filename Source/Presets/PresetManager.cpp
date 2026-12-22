#include "Presets/PresetManager.h"
#include "DNA/DnaEngine.h"

#include <algorithm>
#include <sstream>

namespace glitchwiz
{

std::string GlitchPreset::toJson() const
{
    std::ostringstream oss;
    oss << "{\n";
    oss << "  \"format\": \"GlitchWizPreset\",\n";
    oss << "  \"version\": 1,\n";
    oss << "  \"id\": \"" << id << "\",\n";
    oss << "  \"name\": \"" << name << "\",\n";
    oss << "  \"category\": \"" << category << "\",\n";
    oss << "  \"author\": \"" << author << "\",\n";
    oss << "  \"isFactory\": " << (isFactory ? "true" : "false") << ",\n";
    oss << "  \"favorite\": " << (favorite ? "true" : "false") << ",\n";
    oss << "  \"revision\": " << revision << ",\n";
    oss << "  \"updatedAtEpoch\": " << updatedAtEpoch << ",\n";
    oss << "  \"activeDnaIndex\": " << activeDnaIndex << ",\n";
    oss << "  \"dnaCount\": " << dnaBank.size() << "\n";
    if (!dnaBank.empty())
    {
        oss << "}\n---DNA---\n";
        oss << dnaBank[static_cast<size_t>(std::clamp(activeDnaIndex, 0, static_cast<int>(dnaBank.size()) - 1))].toJson();
    }
    else
    {
        oss << "}\n";
    }
    return oss.str();
}

bool GlitchPreset::fromJson(const std::string& json, GlitchPreset& out)
{
    if (json.find("GlitchWizPreset") == std::string::npos)
        return false;

    out = GlitchPreset {};
    const auto extractStr = [&](const std::string& key, const std::string& fb) {
        const std::string tok = "\"" + key + "\": \"";
        auto p = json.find(tok);
        if (p == std::string::npos) return fb;
        p += tok.size();
        auto e = json.find('"', p);
        return (e != std::string::npos) ? json.substr(p, e - p) : fb;
    };

    out.id = extractStr("id", GlitchDna::generateUuid(0xABCD));
    out.name = extractStr("name", "Imported Preset");
    out.category = extractStr("category", "User");
    out.author = extractStr("author", "User");
    out.favorite = json.find("\"favorite\": true") != std::string::npos;
    out.updatedAtEpoch = GlitchDna::currentEpochSeconds();

    const std::string sep = "---DNA---";
    auto sp = json.find(sep);
    if (sp != std::string::npos)
    {
        GlitchDna d;
        if (GlitchDna::fromJson(json.substr(sp + sep.size()), d))
            out.dnaBank.push_back(std::move(d));
    }
    return true;
}

PresetManager::PresetManager()
{
    seedFactoryPresets();
}

void PresetManager::seedFactoryPresets()
{
    DnaEngine tempDna;
    const auto& lib = tempDna.getLibrary();

    struct Spec { const char* name; const char* cat; size_t idxA; size_t idxB; };
    static const Spec kFactory[] = {
        { "Init Vocal Glitch",   "Vocal Chops", 0, 1 },
        { "Hyperpop Overload",   "Glitch",      1, 4 },
        { "Midnight Tape Cuts",  "Ambient",     2, 5 },
        { "Trap Stutter Weapon", "Trap",        3, 0 },
        { "Liquid DnB Chopper",  "Drum & Bass", 4, 7 },
        { "Warehouse Acid Vox",  "Club",        6, 3 },
        { "Pop Hook Scrambler",  "Pop",         7, 0 },
    };

    for (size_t i = 0; i < sizeof(kFactory) / sizeof(kFactory[0]); ++i)
    {
        GlitchPreset p;
        p.id = "factory-" + std::to_string(i + 1);
        p.name = kFactory[i].name;
        p.category = kFactory[i].cat;
        p.author = "GlitchWiz Factory";
        p.isFactory = true;
        p.favorite = (i == 0 || i == 3);
        p.updatedAtEpoch = GlitchDna::currentEpochSeconds();
        if (kFactory[i].idxA < lib.size()) p.dnaBank.push_back(lib[kFactory[i].idxA]);
        if (kFactory[i].idxB < lib.size()) p.dnaBank.push_back(lib[kFactory[i].idxB]);
        presets_.push_back(std::move(p));
    }
    currentIndex_ = 0;
}

const GlitchPreset* PresetManager::getCurrentPreset() const noexcept
{
    if (presets_.empty() || currentIndex_ < 0 || currentIndex_ >= static_cast<int>(presets_.size()))
        return nullptr;
    return &presets_[static_cast<size_t>(currentIndex_)];
}

void PresetManager::setCurrentIndex(int idx) noexcept
{
    if (!presets_.empty())
        currentIndex_ = std::clamp(idx, 0, static_cast<int>(presets_.size()) - 1);
}

int PresetManager::saveUserPreset(const std::string& name, const std::string& category, const GlitchDna& activeDna)
{
    GlitchPreset p;
    p.id = GlitchDna::generateUuid(activeDna.randomSeed ^ static_cast<uint64_t>(presets_.size()));
    p.name = name.empty() ? "User Preset" : name;
    p.category = category.empty() ? "User" : category;
    p.author = "User";
    p.isFactory = false;
    p.revision = 1;
    p.updatedAtEpoch = GlitchDna::currentEpochSeconds();
    p.dnaBank.push_back(activeDna);
    p.activeDnaIndex = 0;
    presets_.push_back(std::move(p));
    currentIndex_ = static_cast<int>(presets_.size()) - 1;
    return currentIndex_;
}

bool PresetManager::toggleFavorite(int index)
{
    if (index < 0 || index >= static_cast<int>(presets_.size()))
        return false;
    presets_[static_cast<size_t>(index)].favorite = !presets_[static_cast<size_t>(index)].favorite;
    return presets_[static_cast<size_t>(index)].favorite;
}

bool PresetManager::deleteUserPreset(int index)
{
    if (index < 0 || index >= static_cast<int>(presets_.size()))
        return false;
    if (presets_[static_cast<size_t>(index)].isFactory)
        return false;
    presets_.erase(presets_.begin() + index);
    currentIndex_ = std::clamp(currentIndex_, 0, std::max(0, static_cast<int>(presets_.size()) - 1));
    return true;
}

std::string PresetManager::exportPresetJson(int index) const
{
    if (index < 0 || index >= static_cast<int>(presets_.size()))
        return {};
    return presets_[static_cast<size_t>(index)].toJson();
}

int PresetManager::importPresetJson(const std::string& json)
{
    GlitchPreset p;
    if (!GlitchPreset::fromJson(json, p))
        return -1;
    presets_.push_back(std::move(p));
    currentIndex_ = static_cast<int>(presets_.size()) - 1;
    return currentIndex_;
}

void PresetManager::setAutosaveDna(const GlitchDna& dna)
{
    autosaveDna_ = dna;
}

} // namespace glitchwiz
