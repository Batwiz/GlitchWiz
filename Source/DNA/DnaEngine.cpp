#include "DNA/DnaEngine.h"
#include "Core/SeededRng.h"

#include <algorithm>

namespace glitchwiz
{

DnaEngine::DnaEngine()
{
    seedFactoryLibrary();
    if (!library_.empty())
        current_ = library_.front();
    else
        current_.recomputeSignature();
    history_.push_back(current_);
    historyIndex_ = 0;
}

void DnaEngine::seedFactoryLibrary()
{
    struct FactorySpec
    {
        const char* name;
        const char* genre;
        const char* mood;
        const char* key;
        const char* scale;
        const char* collection;
        const char* color;
        float bpm;
        float energy;
        float complexity;
        float revProb;
        float repInt;
        float swing;
        GlitchMode mode;
        std::vector<std::string> tags;
        uint64_t seed;
    };

    static const std::vector<FactorySpec> kSpecs = {
        { "Neon Vocal Chopper", "Future Bass", "Uplifting", "F", "Minor", "Core Glitch", "#00E5FF", 145.0f, 0.82f, 0.68f, 0.25f, 0.45f, 0.12f, GlitchMode::Stutter, { "Vocal", "Future Bass", "Glitch", "EDM" }, 0xA11CE001ULL },
        { "Hyperpop Shatter",   "Hyperpop",    "Chaotic",   "A", "Minor", "Core Glitch", "#FF3D81", 162.0f, 0.96f, 0.92f, 0.42f, 0.85f, 0.0f,  GlitchMode::Retrigger, { "Hyperpop", "Aggressive", "Glitch", "Experimental" }, 0xB22DF002ULL },
        { "Velvet Tape Chop",   "LoFi",        "Dreamy",    "Eb","Major", "Ambient Cuts","#A78BFA", 88.0f,  0.34f, 0.35f, 0.38f, 0.15f, 0.38f, GlitchMode::TapeStop, { "Soft", "Ambient", "Vocal" }, 0xC33AE003ULL },
        { "808 Trap Stutter",   "Trap",        "Dark",      "C", "Minor", "Club Weapons","#F59E0B", 140.0f, 0.88f, 0.72f, 0.18f, 0.78f, 0.08f, GlitchMode::BufferRepeat, { "Trap", "Aggressive", "Glitch" }, 0xD44BF004ULL },
        { "DnB Slice Roll",     "Drum & Bass", "Energetic", "G", "Minor", "Club Weapons","#10B981", 174.0f, 0.94f, 0.88f, 0.22f, 0.82f, 0.04f, GlitchMode::MicroLoop, { "Drum & Bass", "Glitch", "Aggressive" }, 0xE55CA005ULL },
        { "Cinematic Freeze",   "Cinematic",   "Ethereal",  "D", "Minor", "Ambient Cuts","#38BDF8", 110.0f, 0.52f, 0.58f, 0.48f, 0.28f, 0.0f,  GlitchMode::Freeze, { "Cinematic", "Ambient", "Experimental", "Vocal" }, 0xF66DB006ULL },
        { "Warehouse Acid Cut", "Techno",      "Hypnotic",  "E", "Minor", "Club Weapons","#EC4899", 132.0f, 0.86f, 0.64f, 0.15f, 0.58f, 0.06f, GlitchMode::BeatSkip, { "Techno", "House", "Glitch" }, 0x177EC007ULL },
        { "Pop Hook Scrambler", "Pop",         "Bright",    "C", "Major", "Vocal Hooks", "#22D3EE", 118.0f, 0.74f, 0.48f, 0.12f, 0.30f, 0.16f, GlitchMode::Shuffle, { "Pop", "Vocal", "Future Bass" }, 0x288FD008ULL },
    };

    for (const auto& sp : kSpecs)
    {
        GlitchDna dna;
        dna.name = sp.name;
        dna.genre = sp.genre;
        dna.mood = sp.mood;
        dna.musicalKey = sp.key;
        dna.scale = sp.scale;
        dna.folder = "Factory";
        dna.collection = sp.collection;
        dna.colorLabel = sp.color;
        dna.tags = sp.tags;
        dna.bpm = sp.bpm;
        dna.energy = sp.energy;
        dna.complexity = sp.complexity;
        dna.reverseProbability = sp.revProb;
        dna.repeatIntensity = sp.repInt;
        dna.swing = sp.swing;
        dna.glitchMode = sp.mode;
        dna.randomSeed = sp.seed;
        dna.starRating = 5;
        dna.favorite = (sp.seed == 0xA11CE001ULL || sp.seed == 0xD44BF004ULL);

        SeededRng rng(sp.seed);
        for (int i = 0; i < 8; ++i)
        {
            dna.sliceSelection.push_back(i);
            dna.sliceOrder.push_back(i);
        }
        for (int i = 0; i < kNumEffects; ++i)
        {
            dna.fxOrder[static_cast<size_t>(i)] = i;
            dna.fxSlots[static_cast<size_t>(i)].type = static_cast<EffectType>(i);
            dna.fxSlots[static_cast<size_t>(i)].enabled = (i == 0 || i == 1 || i == 2 || i == 14 || i == 15);
            dna.fxSlots[static_cast<size_t>(i)].mix = (i == 15) ? 0.9f : rng.range(0.18f, 0.48f);
        }
        for (int i = 0; i < kNumSequencerSteps; ++i)
        {
            auto& st = dna.sequencerSteps[static_cast<size_t>(i)];
            st.active = rng.chance((i % 4 == 0) ? 0.88f : 0.45f + sp.complexity * 0.35f);
            st.sliceIndex = rng.rangeInt(0, 7);
            st.reverse = rng.chance(sp.revProb);
            st.repeatCount = rng.chance(sp.repInt * 0.6f) ? (rng.chance(0.35f) ? 8 : 4) : (rng.chance(0.35f) ? 2 : 1);
            st.pitchSemitones = rng.chance(0.35f) ? static_cast<float>(rng.rangeInt(-1, 2) * 5) : 0.0f;
            st.glitchMode = rng.chance(0.35f) ? sp.mode : GlitchMode::None;
        }
        dna.createdEpoch = GlitchDna::currentEpochSeconds();
        dna.recomputeSignature();
        library_.push_back(std::move(dna));
    }
}

void DnaEngine::pushToHistory(const GlitchDna& dna)
{
    if (historyIndex_ + 1 < history_.size())
        history_.erase(history_.begin() + static_cast<ptrdiff_t>(historyIndex_ + 1), history_.end());
    history_.push_back(dna);
    historyIndex_ = history_.size() - 1;
}

void DnaEngine::setCurrent(const GlitchDna& dna, bool pushHistory)
{
    current_ = dna;
    if (current_.signature.empty())
        current_.recomputeSignature();
    if (pushHistory)
        pushToHistory(current_);
}

GlitchDna DnaEngine::mutateCurrent(float evolutionAmount, const std::vector<SliceInfo>& slices, uint64_t newSeed)
{
    GlitchDna mutated = evolution_.mutate(current_, evolutionAmount, slices, newSeed);
    current_ = mutated;
    pushToHistory(current_);
    return current_;
}

GlitchDna DnaEngine::fuseIntoCurrent(const GlitchDna& parentA, const GlitchDna& parentB, FusionMode mode, uint64_t newSeed)
{
    GlitchDna child = evolution_.fuse(parentA, parentB, mode, newSeed);
    current_ = child;
    pushToHistory(current_);
    return current_;
}

void DnaEngine::snapshotCurrent(const std::string& label)
{
    GlitchDna snap = current_;
    snap.id.clear();
    snap.folder = "Snapshots";
    if (!label.empty())
        snap.name = label;
    else
        snap.name = current_.name + " [Snap]";
    snap.recomputeSignature();
    library_.push_back(snap);
}

bool DnaEngine::undo()
{
    if (!canUndo())
        return false;
    --historyIndex_;
    current_ = history_[historyIndex_];
    return true;
}

bool DnaEngine::redo()
{
    if (!canRedo())
        return false;
    ++historyIndex_;
    current_ = history_[historyIndex_];
    return true;
}

int DnaEngine::saveToLibrary(const GlitchDna& dna)
{
    GlitchDna copy = dna;
    if (copy.id.empty() || findByIdOrSignature(copy.id) != nullptr)
        copy.id = GlitchDna::generateUuid(copy.randomSeed ^ static_cast<uint64_t>(library_.size() + 99));
    copy.recomputeSignature();
    copy.lastUsedEpoch = GlitchDna::currentEpochSeconds();
    library_.push_back(copy);
    return static_cast<int>(library_.size()) - 1;
}

bool DnaEngine::recallFromLibrary(const std::string& idOrSignature)
{
    for (auto& d : library_)
    {
        if (d.id == idOrSignature || d.signature == idOrSignature)
        {
            d.useCount++;
            d.lastUsedEpoch = GlitchDna::currentEpochSeconds();
            setCurrent(d, true);
            return true;
        }
    }
    return false;
}

bool DnaEngine::renameInLibrary(const std::string& id, const std::string& newName)
{
    for (auto& d : library_)
    {
        if (d.id == id || d.signature == id)
        {
            d.name = newName;
            return true;
        }
    }
    return false;
}

bool DnaEngine::duplicateInLibrary(const std::string& id)
{
    for (const auto& d : library_)
    {
        if (d.id == id || d.signature == id)
        {
            GlitchDna copy = d;
            copy.id = GlitchDna::generateUuid(d.randomSeed ^ static_cast<uint64_t>(library_.size() + 31337));
            copy.name = d.name + " Copy";
            copy.folder = "User";
            copy.createdEpoch = GlitchDna::currentEpochSeconds();
            library_.push_back(copy);
            return true;
        }
    }
    return false;
}

bool DnaEngine::toggleFavoriteInLibrary(const std::string& id)
{
    for (auto& d : library_)
    {
        if (d.id == id || d.signature == id)
        {
            d.favorite = !d.favorite;
            return d.favorite;
        }
    }
    return false;
}

bool DnaEngine::setStarRating(const std::string& id, int stars)
{
    for (auto& d : library_)
    {
        if (d.id == id || d.signature == id)
        {
            d.starRating = std::clamp(stars, 0, 5);
            return true;
        }
    }
    return false;
}

bool DnaEngine::deleteFromLibrary(const std::string& id)
{
    auto it = std::find_if(library_.begin(), library_.end(), [&](const GlitchDna& d) {
        return d.id == id || d.signature == id;
    });
    if (it == library_.end())
        return false;
    library_.erase(it);
    return true;
}

const GlitchDna* DnaEngine::findByIdOrSignature(const std::string& idOrSignature) const
{
    for (const auto& d : library_)
        if (d.id == idOrSignature || d.signature == idOrSignature)
            return &d;
    return nullptr;
}

} // namespace glitchwiz
