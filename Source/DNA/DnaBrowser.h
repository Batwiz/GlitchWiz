#pragma once

#include "DNA/GlitchDna.h"
#include <string>
#include <vector>

namespace glitchwiz
{

enum class DnaSortMode : int
{
    NameAsc = 0,
    RecentlyUsed,
    MostUsed,
    StarRatingDesc,
    BpmAsc,
    EnergyDesc,
    ComplexityDesc
};

struct DnaFilter
{
    std::string searchQuery;
    std::string tag;
    std::string genre;
    std::string mood;
    std::string musicalKey;
    std::string scale;
    std::string folder;
    std::string collection;
    float minBpm = 0.0f;
    float maxBpm = 300.0f;
    float minEnergy = 0.0f;
    float maxEnergy = 1.0f;
    float minComplexity = 0.0f;
    float maxComplexity = 1.0f;
    bool favoritesOnly = false;
    DnaSortMode sortMode = DnaSortMode::NameAsc;
};

/**
 * Searchable, filterable, sortable Glitch DNA™ browser query engine.
 */
class DnaBrowser
{
public:
    static std::vector<const GlitchDna*> query(const std::vector<GlitchDna>& library,
                                               const DnaFilter& filter);

    static const std::vector<std::string>& allStandardTags();
};

} // namespace glitchwiz
