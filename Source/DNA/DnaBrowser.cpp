#include "DNA/DnaBrowser.h"

#include <algorithm>
#include <cctype>

namespace glitchwiz
{

namespace
{
std::string toLower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

bool containsIgnoreCase(const std::string& haystack, const std::string& needle)
{
    if (needle.empty()) return true;
    return toLower(haystack).find(toLower(needle)) != std::string::npos;
}
} // namespace

const std::vector<std::string>& DnaBrowser::allStandardTags()
{
    static const std::vector<std::string> kTags = {
        "EDM", "Trap", "Hyperpop", "House", "Techno", "Dubstep",
        "Drum & Bass", "Cinematic", "Vocal", "Aggressive", "Soft",
        "Experimental", "Glitch", "Future Bass", "Pop", "Ambient"
    };
    return kTags;
}

std::vector<const GlitchDna*> DnaBrowser::query(const std::vector<GlitchDna>& library,
                                                const DnaFilter& filter)
{
    std::vector<const GlitchDna*> out;
    out.reserve(library.size());

    for (const auto& d : library)
    {
        if (filter.favoritesOnly && !d.favorite) continue;
        if (d.bpm < filter.minBpm || d.bpm > filter.maxBpm) continue;
        if (d.energy < filter.minEnergy || d.energy > filter.maxEnergy) continue;
        if (d.complexity < filter.minComplexity || d.complexity > filter.maxComplexity) continue;
        if (!filter.genre.empty() && !containsIgnoreCase(d.genre, filter.genre)) continue;
        if (!filter.mood.empty() && !containsIgnoreCase(d.mood, filter.mood)) continue;
        if (!filter.musicalKey.empty() && toLower(d.musicalKey) != toLower(filter.musicalKey)) continue;
        if (!filter.scale.empty() && toLower(d.scale) != toLower(filter.scale)) continue;
        if (!filter.folder.empty() && toLower(d.folder) != toLower(filter.folder)) continue;
        if (!filter.collection.empty() && toLower(d.collection) != toLower(filter.collection)) continue;

        if (!filter.tag.empty())
        {
            bool foundTag = false;
            for (const auto& t : d.tags)
                if (toLower(t) == toLower(filter.tag)) { foundTag = true; break; }
            if (!foundTag) continue;
        }

        if (!filter.searchQuery.empty())
        {
            bool match = containsIgnoreCase(d.name, filter.searchQuery)
                      || containsIgnoreCase(d.signature, filter.searchQuery)
                      || containsIgnoreCase(d.genre, filter.searchQuery)
                      || containsIgnoreCase(d.mood, filter.searchQuery)
                      || containsIgnoreCase(d.musicalKey, filter.searchQuery)
                      || containsIgnoreCase(d.scale, filter.searchQuery)
                      || containsIgnoreCase(d.collection, filter.searchQuery);
            if (!match)
            {
                for (const auto& t : d.tags)
                    if (containsIgnoreCase(t, filter.searchQuery)) { match = true; break; }
            }
            if (!match) continue;
        }

        out.push_back(&d);
    }

    std::sort(out.begin(), out.end(), [&](const GlitchDna* a, const GlitchDna* b) {
        switch (filter.sortMode)
        {
            case DnaSortMode::RecentlyUsed:   return a->lastUsedEpoch > b->lastUsedEpoch;
            case DnaSortMode::MostUsed:       return a->useCount > b->useCount;
            case DnaSortMode::StarRatingDesc: return a->starRating > b->starRating;
            case DnaSortMode::BpmAsc:         return a->bpm < b->bpm;
            case DnaSortMode::EnergyDesc:     return a->energy > b->energy;
            case DnaSortMode::ComplexityDesc: return a->complexity > b->complexity;
            case DnaSortMode::NameAsc:
            default:                          return toLower(a->name) < toLower(b->name);
        }
    });

    return out;
}

} // namespace glitchwiz
