#include "Midi/MidiProcessor.h"

#include <algorithm>
#include <numeric>

namespace glitchwiz
{

MidiProcessor::MidiProcessor()
{
    for (int k = 0; k < kNumMidiKeys; ++k)
    {
        KeySequence seq;
        seq.length = 4;
        for (int i = 0; i < kMaxKeySequenceLen; ++i)
            seq.slices[static_cast<size_t>(i)] = (k + i * 3) % 16;
        seq.speed = PlaybackSpeed::S_1x;
        seq.reverseChance = 0.15f;
        seq.pitchOffset = 0.0f;
        seq.repeatCount = 1;
        seq.glitchMode = GlitchMode::None;
        keyMap_[static_cast<size_t>(k)] = seq;
    }
}

void MidiProcessor::generateKeyMappings(const std::vector<SliceInfo>& slices,
                                        uint64_t seed,
                                        float strength,
                                        bool avoidSilence,
                                        bool favorTransients)
{
    const int numSlices = static_cast<int>(slices.size());
    if (numSlices <= 0)
        return;

    // Build weighted pool of musical slice candidates
    std::vector<int> candidates;
    std::vector<float> weights;
    candidates.reserve(static_cast<size_t>(numSlices));
    weights.reserve(static_cast<size_t>(numSlices));

    for (const auto& s : slices)
    {
        if (avoidSilence && s.isSilent && numSlices > 2)
            continue;
        float w = 1.0f;
        if (favorTransients)
            w += s.transientScore * 3.0f;
        if (s.isVocalPhrase)
            w += 1.25f;
        if (s.favorite)
            w += 2.5f;
        candidates.push_back(s.index);
        weights.push_back(w);
    }

    if (candidates.empty())
    {
        for (int i = 0; i < numSlices; ++i)
        {
            candidates.push_back(i);
            weights.push_back(1.0f);
        }
    }

    float totalWeight = std::accumulate(weights.begin(), weights.end(), 0.0f);
    if (totalWeight <= 0.0f) totalWeight = 1.0f;

    auto pickSlice = [&](SeededRng& rng, int avoidPrev) -> int {
        for (int tries = 0; tries < 5; ++tries)
        {
            float r = rng.nextFloat() * totalWeight;
            float acc = 0.0f;
            int chosen = candidates.front();
            for (size_t i = 0; i < candidates.size(); ++i)
            {
                acc += weights[i];
                if (r <= acc)
                {
                    chosen = candidates[i];
                    break;
                }
            }
            if (chosen != avoidPrev || candidates.size() == 1)
                return chosen;
        }
        return candidates[static_cast<size_t>(rng.rangeInt(0, static_cast<int>(candidates.size()) - 1))];
    };

    static constexpr PlaybackSpeed kMusicalSpeeds[] = {
        PlaybackSpeed::S_1_2, PlaybackSpeed::S_1x, PlaybackSpeed::S_1x,
        PlaybackSpeed::S_1x, PlaybackSpeed::S_2x, PlaybackSpeed::S_1_4
    };
    static constexpr GlitchMode kMusicalGlitches[] = {
        GlitchMode::None, GlitchMode::None, GlitchMode::Stutter,
        GlitchMode::Reverse, GlitchMode::Retrigger, GlitchMode::BufferRepeat,
        GlitchMode::MicroLoop, GlitchMode::Granular, GlitchMode::TapeStop
    };
    static constexpr int kRepeats[] = { 1, 1, 2, 4, 8 };

    for (int key = 0; key < kNumMidiKeys; ++key)
    {
        // Each key gets its own deterministic sub-seed derived from the master DNA seed
        SeededRng keyRng(seed ^ (static_cast<uint64_t>(key + 1) * 0x9E3779B97F4A7C15ULL));
        KeySequence seq = keyMap_[static_cast<size_t>(key)];

        const int len = keyRng.rangeInt(2, std::min(6, kMaxKeySequenceLen));
        seq.length = std::clamp(
            static_cast<int>(std::lround(seq.length * (1.0f - strength) + len * strength)),
            1, kMaxKeySequenceLen);

        int prev = -1;
        for (int i = 0; i < kMaxKeySequenceLen; ++i)
        {
            if (keyRng.chance(strength) || strength >= 0.99f)
            {
                const int picked = pickSlice(keyRng, prev);
                seq.slices[static_cast<size_t>(i)] = picked;
                prev = picked;
            }
            else
            {
                seq.slices[static_cast<size_t>(i)] = std::clamp(seq.slices[static_cast<size_t>(i)], 0, numSlices - 1);
            }
        }

        if (keyRng.chance(strength * 0.6f))
            seq.speed = kMusicalSpeeds[keyRng.rangeInt(0, 5)];
        if (keyRng.chance(strength * 0.7f))
            seq.reverseChance = keyRng.range(0.0f, 0.55f * strength);
        if (keyRng.chance(strength * 0.45f))
        {
            static constexpr float kMusicalOffsets[] = { -12.0f, -7.0f, -5.0f, 0.0f, 0.0f, 0.0f, 5.0f, 7.0f, 12.0f };
            seq.pitchOffset = kMusicalOffsets[keyRng.rangeInt(0, 8)];
        }
        if (keyRng.chance(strength * 0.5f))
            seq.repeatCount = kRepeats[keyRng.rangeInt(0, 4)];
        if (keyRng.chance(strength * 0.45f))
            seq.glitchMode = kMusicalGlitches[keyRng.rangeInt(0, 8)];

        keyMap_[static_cast<size_t>(key)] = seq;
    }
}

const KeySequence& MidiProcessor::getSequenceForNote(int midiNote) const noexcept
{
    const int clamped = std::clamp(midiNote, 0, kNumMidiKeys - 1);
    return keyMap_[static_cast<size_t>(clamped)];
}

void MidiProcessor::setSequenceForNote(int midiNote, const KeySequence& seq) noexcept
{
    if (midiNote >= 0 && midiNote < kNumMidiKeys)
        keyMap_[static_cast<size_t>(midiNote)] = seq;
}

void MidiProcessor::startMidiLearn(const std::string& paramId)
{
    learningParamId_ = paramId;
}

void MidiProcessor::cancelMidiLearn()
{
    learningParamId_.clear();
}

std::string MidiProcessor::handleController(int ccNumber)
{
    if (ccNumber < 0 || ccNumber > 127)
        return {};

    if (!learningParamId_.empty())
    {
        // Remove previous binding for this param
        clearMidiLearnMapping(learningParamId_);
        ccToParam_[ccNumber] = learningParamId_;
        const std::string learned = learningParamId_;
        learningParamId_.clear();
        return learned;
    }

    auto it = ccToParam_.find(ccNumber);
    if (it != ccToParam_.end())
        return it->second;
    return {};
}

void MidiProcessor::clearMidiLearnMapping(const std::string& paramId)
{
    for (auto it = ccToParam_.begin(); it != ccToParam_.end();)
    {
        if (it->second == paramId)
            it = ccToParam_.erase(it);
        else
            ++it;
    }
}

void MidiProcessor::setCcMapping(int ccNumber, const std::string& paramId)
{
    if (ccNumber >= 0 && ccNumber <= 127 && !paramId.empty())
    {
        clearMidiLearnMapping(paramId);
        ccToParam_[ccNumber] = paramId;
    }
}

std::string MidiProcessor::noteNumberToName(int midiNote)
{
    static constexpr const char* kNotes[] = {
        "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
    };
    const int n = std::clamp(midiNote, 0, 127);
    const int octave = (n / 12) - 1;
    return std::string(kNotes[n % 12]) + std::to_string(octave);
}

} // namespace glitchwiz
