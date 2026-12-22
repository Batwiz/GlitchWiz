#include "DNA/GlitchDna.h"
#include "Core/SeededRng.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <sstream>

namespace glitchwiz
{

namespace
{
// Minimal FNV-1a 64-bit hash helpers for deterministic DNA signatures
void fnvMix(uint64_t& h, uint64_t v) noexcept
{
    for (int i = 0; i < 8; ++i)
    {
        h ^= (v >> (i * 8)) & 0xFFu;
        h *= 1099511628211ULL;
    }
}

void fnvMixFloat(uint64_t& h, float f) noexcept
{
    const int32_t q = static_cast<int32_t>(std::lround(f * 1000.0f));
    fnvMix(h, static_cast<uint64_t>(static_cast<uint32_t>(q)));
}

std::string jsonEscape(const std::string& s)
{
    std::string out;
    out.reserve(s.size() + 4);
    for (char c : s)
    {
        if (c == '"') out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else if (c == '\t') out += "\\t";
        else out += c;
    }
    return out;
}

std::string extractJsonString(const std::string& json, const std::string& key, const std::string& fallback = "")
{
    const std::string token = "\"" + key + "\"";
    auto pos = json.find(token);
    if (pos == std::string::npos) return fallback;
    pos = json.find(':', pos + token.size());
    if (pos == std::string::npos) return fallback;
    pos = json.find('"', pos + 1);
    if (pos == std::string::npos) return fallback;
    ++pos;
    std::string out;
    while (pos < json.size() && json[pos] != '"')
    {
        if (json[pos] == '\\' && pos + 1 < json.size())
        {
            ++pos;
            if (json[pos] == 'n') out += '\n';
            else if (json[pos] == 'r') out += '\r';
            else if (json[pos] == 't') out += '\t';
            else out += json[pos];
        }
        else
        {
            out += json[pos];
        }
        ++pos;
    }
    return out;
}

double extractJsonNumber(const std::string& json, const std::string& key, double fallback)
{
    const std::string token = "\"" + key + "\"";
    auto pos = json.find(token);
    if (pos == std::string::npos) return fallback;
    pos = json.find(':', pos + token.size());
    if (pos == std::string::npos) return fallback;
    ++pos;
    while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t' || json[pos] == '\n' || json[pos] == '\r'))
        ++pos;
    if (pos >= json.size()) return fallback;
    char* endPtr = nullptr;
    const double val = std::strtod(json.c_str() + pos, &endPtr);
    return (endPtr != json.c_str() + pos) ? val : fallback;
}

bool extractJsonBool(const std::string& json, const std::string& key, bool fallback)
{
    const std::string token = "\"" + key + "\"";
    auto pos = json.find(token);
    if (pos == std::string::npos) return fallback;
    pos = json.find(':', pos + token.size());
    if (pos == std::string::npos) return fallback;
    ++pos;
    while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t')) ++pos;
    if (json.compare(pos, 4, "true") == 0) return true;
    if (json.compare(pos, 5, "false") == 0) return false;
    return fallback;
}

std::vector<int> extractJsonIntArray(const std::string& json, const std::string& key)
{
    std::vector<int> result;
    const std::string token = "\"" + key + "\"";
    auto pos = json.find(token);
    if (pos == std::string::npos) return result;
    pos = json.find('[', pos + token.size());
    if (pos == std::string::npos) return result;
    auto end = json.find(']', pos + 1);
    if (end == std::string::npos) return result;

    std::stringstream ss(json.substr(pos + 1, end - pos - 1));
    std::string item;
    while (std::getline(ss, item, ','))
    {
        if (!item.empty())
            result.push_back(std::atoi(item.c_str()));
    }
    return result;
}

std::vector<std::string> extractJsonStringArray(const std::string& json, const std::string& key)
{
    std::vector<std::string> result;
    const std::string token = "\"" + key + "\"";
    auto pos = json.find(token);
    if (pos == std::string::npos) return result;
    pos = json.find('[', pos + token.size());
    if (pos == std::string::npos) return result;
    auto end = json.find(']', pos + 1);
    if (end == std::string::npos) return result;

    size_t cur = pos + 1;
    while (cur < end)
    {
        auto q1 = json.find('"', cur);
        if (q1 == std::string::npos || q1 >= end) break;
        auto q2 = json.find('"', q1 + 1);
        if (q2 == std::string::npos || q2 > end) break;
        result.push_back(json.substr(q1 + 1, q2 - q1 - 1));
        cur = q2 + 1;
    }
    return result;
}

} // namespace

int64_t GlitchDna::currentEpochSeconds()
{
    return std::chrono::duration_cast<std::chrono::seconds>(
               std::chrono::system_clock::now().time_since_epoch()).count();
}

std::string GlitchDna::generateUuid(uint64_t seed)
{
    SeededRng rng(seed ^ static_cast<uint64_t>(currentEpochSeconds()));
    const uint64_t a = rng.nextU64();
    const uint64_t b = rng.nextU64();
    std::ostringstream oss;
    oss << std::hex << std::setfill('0')
        << std::setw(8) << (a >> 32) << "-"
        << std::setw(4) << ((a >> 16) & 0xFFFFu) << "-"
        << std::setw(4) << (a & 0xFFFFu) << "-"
        << std::setw(4) << ((b >> 48) & 0xFFFFu) << "-"
        << std::setw(12) << (b & 0xFFFFFFFFFFFFULL);
    return oss.str();
}

void GlitchDna::recomputeSignature()
{
    uint64_t h = 14695981039346656037ULL;
    fnvMix(h, randomSeed);
    fnvMix(h, static_cast<uint64_t>(baseSpeed));
    fnvMix(h, static_cast<uint64_t>(glitchMode));
    fnvMixFloat(h, swing);
    fnvMixFloat(h, shuffle);
    fnvMixFloat(h, grooveAmount);
    fnvMixFloat(h, humanization);
    fnvMixFloat(h, reverseProbability);
    fnvMixFloat(h, pitchVariation);
    fnvMixFloat(h, repeatIntensity);
    fnvMixFloat(h, timeStretch);
    for (int s : sliceSelection) fnvMix(h, static_cast<uint64_t>(s + 1));
    for (int s : sliceOrder) fnvMix(h, static_cast<uint64_t>(s + 7));
    for (int i = 0; i < seqLength && i < kNumSequencerSteps; ++i)
    {
        const auto& st = sequencerSteps[static_cast<size_t>(i)];
        fnvMix(h, static_cast<uint64_t>((st.active ? 1 : 0) | (st.sliceIndex << 1) | (st.repeatCount << 8)));
        fnvMixFloat(h, st.pitchSemitones);
    }
    for (float m : macros.values) fnvMixFloat(h, m);
    for (int fx : fxOrder) fnvMix(h, static_cast<uint64_t>(fx));

    std::ostringstream oss;
    oss << "GW-" << std::uppercase << std::hex << std::setfill('0')
        << std::setw(4) << ((h >> 48) & 0xFFFFu) << "-"
        << std::setw(4) << ((h >> 32) & 0xFFFFu) << "-"
        << std::setw(2) << ((h >> 24) & 0xFFu);
    signature = oss.str();

    if (id.empty())
        id = generateUuid(h);
    if (createdEpoch == 0)
        createdEpoch = currentEpochSeconds();
}

std::string GlitchDna::toJson() const
{
    std::ostringstream oss;
    oss << "{\n";
    oss << "  \"format\": \"GlitchWizDNA\",\n";
    oss << "  \"version\": 1,\n";
    oss << "  \"id\": \"" << jsonEscape(id) << "\",\n";
    oss << "  \"signature\": \"" << jsonEscape(signature) << "\",\n";
    oss << "  \"name\": \"" << jsonEscape(name) << "\",\n";
    oss << "  \"genre\": \"" << jsonEscape(genre) << "\",\n";
    oss << "  \"mood\": \"" << jsonEscape(mood) << "\",\n";
    oss << "  \"musicalKey\": \"" << jsonEscape(musicalKey) << "\",\n";
    oss << "  \"scale\": \"" << jsonEscape(scale) << "\",\n";
    oss << "  \"folder\": \"" << jsonEscape(folder) << "\",\n";
    oss << "  \"collection\": \"" << jsonEscape(collection) << "\",\n";
    oss << "  \"colorLabel\": \"" << jsonEscape(colorLabel) << "\",\n";
    oss << "  \"parentASignature\": \"" << jsonEscape(parentASignature) << "\",\n";
    oss << "  \"parentBSignature\": \"" << jsonEscape(parentBSignature) << "\",\n";
    oss << "  \"generation\": " << generation << ",\n";
    oss << "  \"bpm\": " << bpm << ",\n";
    oss << "  \"energy\": " << energy << ",\n";
    oss << "  \"complexity\": " << complexity << ",\n";
    oss << "  \"starRating\": " << starRating << ",\n";
    oss << "  \"favorite\": " << (favorite ? "true" : "false") << ",\n";
    oss << "  \"useCount\": " << useCount << ",\n";
    oss << "  \"lastUsedEpoch\": " << lastUsedEpoch << ",\n";
    oss << "  \"createdEpoch\": " << createdEpoch << ",\n";
    oss << "  \"lockedTraits\": " << lockedTraits << ",\n";
    oss << "  \"randomSeed\": " << randomSeed << ",\n";
    oss << "  \"baseSpeed\": " << static_cast<int>(baseSpeed) << ",\n";
    oss << "  \"speedMode\": " << static_cast<int>(speedMode) << ",\n";
    oss << "  \"glitchMode\": " << static_cast<int>(glitchMode) << ",\n";
    oss << "  \"swing\": " << swing << ",\n";
    oss << "  \"shuffle\": " << shuffle << ",\n";
    oss << "  \"triplets\": " << (triplets ? "true" : "false") << ",\n";
    oss << "  \"grooveAmount\": " << grooveAmount << ",\n";
    oss << "  \"humanization\": " << humanization << ",\n";
    oss << "  \"gateLength\": " << gateLength << ",\n";
    oss << "  \"timeStretch\": " << timeStretch << ",\n";
    oss << "  \"grainSizeMs\": " << grainSizeMs << ",\n";
    oss << "  \"reverseProbability\": " << reverseProbability << ",\n";
    oss << "  \"pitchVariation\": " << pitchVariation << ",\n";
    oss << "  \"globalPitchSemitones\": " << globalPitchSemitones << ",\n";
    oss << "  \"velocityCurve\": " << velocityCurve << ",\n";
    oss << "  \"velocityMin\": " << velocityMin << ",\n";
    oss << "  \"velocityMax\": " << velocityMax << ",\n";
    oss << "  \"globalProbability\": " << globalProbability << ",\n";
    oss << "  \"repeatIntensity\": " << repeatIntensity << ",\n";
    oss << "  \"repeatMode\": " << static_cast<int>(repeatMode) << ",\n";
    oss << "  \"seqLength\": " << seqLength << ",\n";
    oss << "  \"aiEstimatedBpm\": " << aiEstimatedBpm << ",\n";
    oss << "  \"aiSilenceRatio\": " << aiSilenceRatio << ",\n";
    oss << "  \"aiAverageEnergy\": " << aiAverageEnergy << ",\n";
    oss << "  \"aiDynamicRangeDb\": " << aiDynamicRangeDb << ",\n";
    oss << "  \"aiGrooveFactor\": " << aiGrooveFactor << ",\n";

    oss << "  \"tags\": [";
    for (size_t i = 0; i < tags.size(); ++i)
        oss << (i ? ", " : "") << "\"" << jsonEscape(tags[i]) << "\"";
    oss << "],\n";

    oss << "  \"sliceSelection\": [";
    for (size_t i = 0; i < sliceSelection.size(); ++i)
        oss << (i ? ", " : "") << sliceSelection[i];
    oss << "],\n";

    oss << "  \"sliceOrder\": [";
    for (size_t i = 0; i < sliceOrder.size(); ++i)
        oss << (i ? ", " : "") << sliceOrder[i];
    oss << "],\n";

    oss << "  \"fxOrder\": [";
    for (int i = 0; i < kNumEffects; ++i)
        oss << (i ? ", " : "") << fxOrder[static_cast<size_t>(i)];
    oss << "],\n";

    oss << "  \"stepActive\": [";
    for (int i = 0; i < kNumSequencerSteps; ++i)
        oss << (i ? ", " : "") << (sequencerSteps[static_cast<size_t>(i)].active ? 1 : 0);
    oss << "],\n";

    oss << "  \"stepSlices\": [";
    for (int i = 0; i < kNumSequencerSteps; ++i)
        oss << (i ? ", " : "") << sequencerSteps[static_cast<size_t>(i)].sliceIndex;
    oss << "],\n";

    oss << "  \"stepRepeats\": [";
    for (int i = 0; i < kNumSequencerSteps; ++i)
        oss << (i ? ", " : "") << sequencerSteps[static_cast<size_t>(i)].repeatCount;
    oss << "],\n";

    oss << "  \"stepReverse\": [";
    for (int i = 0; i < kNumSequencerSteps; ++i)
        oss << (i ? ", " : "") << (sequencerSteps[static_cast<size_t>(i)].reverse ? 1 : 0);
    oss << "],\n";

    oss << "  \"stepPitch\": [";
    for (int i = 0; i < kNumSequencerSteps; ++i)
        oss << (i ? ", " : "") << static_cast<int>(std::lround(sequencerSteps[static_cast<size_t>(i)].pitchSemitones * 100.0f));
    oss << "],\n";

    oss << "  \"macroValues1000\": [";
    for (int i = 0; i < kNumMacros; ++i)
        oss << (i ? ", " : "") << static_cast<int>(std::lround(macros.values[static_cast<size_t>(i)] * 1000.0f));
    oss << "]\n";

    oss << "}\n";
    return oss.str();
}

bool GlitchDna::fromJson(const std::string& json, GlitchDna& out)
{
    if (json.find("GlitchWizDNA") == std::string::npos)
        return false;

    out = GlitchDna {};
    out.id = extractJsonString(json, "id");
    out.signature = extractJsonString(json, "signature");
    out.name = extractJsonString(json, "name", "Imported DNA");
    out.genre = extractJsonString(json, "genre", "Glitch");
    out.mood = extractJsonString(json, "mood", "Experimental");
    out.musicalKey = extractJsonString(json, "musicalKey", "C");
    out.scale = extractJsonString(json, "scale", "Minor");
    out.folder = extractJsonString(json, "folder", "User");
    out.collection = extractJsonString(json, "collection", "Imported");
    out.colorLabel = extractJsonString(json, "colorLabel", "#00E5FF");
    out.parentASignature = extractJsonString(json, "parentASignature");
    out.parentBSignature = extractJsonString(json, "parentBSignature");
    out.generation = static_cast<int>(extractJsonNumber(json, "generation", 0));
    out.bpm = static_cast<float>(extractJsonNumber(json, "bpm", 128.0));
    out.energy = static_cast<float>(extractJsonNumber(json, "energy", 0.65));
    out.complexity = static_cast<float>(extractJsonNumber(json, "complexity", 0.55));
    out.starRating = std::clamp(static_cast<int>(extractJsonNumber(json, "starRating", 3)), 0, 5);
    out.favorite = extractJsonBool(json, "favorite", false);
    out.useCount = static_cast<int>(extractJsonNumber(json, "useCount", 0));
    out.lastUsedEpoch = static_cast<int64_t>(extractJsonNumber(json, "lastUsedEpoch", 0));
    out.createdEpoch = static_cast<int64_t>(extractJsonNumber(json, "createdEpoch", 0));
    out.lockedTraits = static_cast<uint32_t>(extractJsonNumber(json, "lockedTraits", 0));
    out.randomSeed = static_cast<uint64_t>(extractJsonNumber(json, "randomSeed", 123456789));
    out.baseSpeed = static_cast<PlaybackSpeed>(std::clamp(static_cast<int>(extractJsonNumber(json, "baseSpeed", 6)), 0, static_cast<int>(PlaybackSpeed::Count) - 1));
    out.speedMode = static_cast<SpeedMode>(std::clamp(static_cast<int>(extractJsonNumber(json, "speedMode", 0)), 0, static_cast<int>(SpeedMode::Count) - 1));
    out.glitchMode = static_cast<GlitchMode>(std::clamp(static_cast<int>(extractJsonNumber(json, "glitchMode", 0)), 0, static_cast<int>(GlitchMode::Count) - 1));
    out.swing = static_cast<float>(extractJsonNumber(json, "swing", 0.0));
    out.shuffle = static_cast<float>(extractJsonNumber(json, "shuffle", 0.0));
    out.triplets = extractJsonBool(json, "triplets", false);
    out.grooveAmount = static_cast<float>(extractJsonNumber(json, "grooveAmount", 0.25));
    out.humanization = static_cast<float>(extractJsonNumber(json, "humanization", 0.15));
    out.gateLength = static_cast<float>(extractJsonNumber(json, "gateLength", 0.8));
    out.timeStretch = static_cast<float>(extractJsonNumber(json, "timeStretch", 1.0));
    out.grainSizeMs = static_cast<float>(extractJsonNumber(json, "grainSizeMs", 45.0));
    out.reverseProbability = static_cast<float>(extractJsonNumber(json, "reverseProbability", 0.2));
    out.pitchVariation = static_cast<float>(extractJsonNumber(json, "pitchVariation", 0.35));
    out.globalPitchSemitones = static_cast<float>(extractJsonNumber(json, "globalPitchSemitones", 0.0));
    out.velocityCurve = static_cast<float>(extractJsonNumber(json, "velocityCurve", 0.7));
    out.velocityMin = static_cast<float>(extractJsonNumber(json, "velocityMin", 0.35));
    out.velocityMax = static_cast<float>(extractJsonNumber(json, "velocityMax", 1.0));
    out.globalProbability = static_cast<float>(extractJsonNumber(json, "globalProbability", 0.9));
    out.repeatIntensity = static_cast<float>(extractJsonNumber(json, "repeatIntensity", 0.25));
    out.repeatMode = static_cast<RepeatMode>(std::clamp(static_cast<int>(extractJsonNumber(json, "repeatMode", 0)), 0, static_cast<int>(RepeatMode::Count) - 1));
    out.seqLength = std::clamp(static_cast<int>(extractJsonNumber(json, "seqLength", 16)), 1, kNumSequencerSteps);
    out.aiEstimatedBpm = static_cast<float>(extractJsonNumber(json, "aiEstimatedBpm", 120.0));
    out.aiSilenceRatio = static_cast<float>(extractJsonNumber(json, "aiSilenceRatio", 0.0));
    out.aiAverageEnergy = static_cast<float>(extractJsonNumber(json, "aiAverageEnergy", 0.5));
    out.aiDynamicRangeDb = static_cast<float>(extractJsonNumber(json, "aiDynamicRangeDb", 12.0));
    out.aiGrooveFactor = static_cast<float>(extractJsonNumber(json, "aiGrooveFactor", 0.5));

    out.tags = extractJsonStringArray(json, "tags");
    out.sliceSelection = extractJsonIntArray(json, "sliceSelection");
    out.sliceOrder = extractJsonIntArray(json, "sliceOrder");

    auto fxO = extractJsonIntArray(json, "fxOrder");
    for (int i = 0; i < kNumEffects; ++i)
        out.fxOrder[static_cast<size_t>(i)] = (i < static_cast<int>(fxO.size())) ? fxO[static_cast<size_t>(i)] : i;

    auto sAct = extractJsonIntArray(json, "stepActive");
    auto sSlc = extractJsonIntArray(json, "stepSlices");
    auto sRep = extractJsonIntArray(json, "stepRepeats");
    auto sRev = extractJsonIntArray(json, "stepReverse");
    auto sPit = extractJsonIntArray(json, "stepPitch");
    for (int i = 0; i < kNumSequencerSteps; ++i)
    {
        auto& st = out.sequencerSteps[static_cast<size_t>(i)];
        if (i < static_cast<int>(sAct.size())) st.active = sAct[static_cast<size_t>(i)] != 0;
        if (i < static_cast<int>(sSlc.size())) st.sliceIndex = sSlc[static_cast<size_t>(i)];
        if (i < static_cast<int>(sRep.size())) st.repeatCount = std::max(1, sRep[static_cast<size_t>(i)]);
        if (i < static_cast<int>(sRev.size())) st.reverse = sRev[static_cast<size_t>(i)] != 0;
        if (i < static_cast<int>(sPit.size())) st.pitchSemitones = static_cast<float>(sPit[static_cast<size_t>(i)]) / 100.0f;
    }

    auto mac = extractJsonIntArray(json, "macroValues1000");
    for (int i = 0; i < kNumMacros && i < static_cast<int>(mac.size()); ++i)
        out.macros.values[static_cast<size_t>(i)] = std::clamp(static_cast<float>(mac[static_cast<size_t>(i)]) / 1000.0f, 0.0f, 1.0f);

    if (out.signature.empty())
        out.recomputeSignature();
    return true;
}

} // namespace glitchwiz
