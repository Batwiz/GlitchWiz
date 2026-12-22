#pragma once

#include "Core/Types.h"
#include "Core/SeededRng.h"
#include <array>
#include <string>
#include <unordered_map>
#include <vector>

namespace glitchwiz
{

/**
 * Manages MIDI-to-slice-sequence mapping (every MIDI key triggers its own
 * randomized multi-slice glitch instrument!), sustain pedal (CC64), and MIDI Learn.
 */
class MidiProcessor
{
public:
    MidiProcessor();

    // Generate unique slice sequences for all 128 MIDI keys based on loaded slices & seed
    void generateKeyMappings(const std::vector<SliceInfo>& slices,
                             uint64_t seed,
                             float strength = 0.75f,
                             bool avoidSilence = true,
                             bool favorTransients = true);

    const KeySequence& getSequenceForNote(int midiNote) const noexcept;
    void setSequenceForNote(int midiNote, const KeySequence& seq) noexcept;

    const std::array<KeySequence, kNumMidiKeys>& getAllKeyMappings() const noexcept { return keyMap_; }
    void setAllKeyMappings(const std::array<KeySequence, kNumMidiKeys>& map) noexcept { keyMap_ = map; }

    // Sustain pedal state (CC64)
    void setSustainPedal(bool down) noexcept { sustainDown_ = down; }
    bool isSustainPedalDown() const noexcept { return sustainDown_; }

    // MIDI Learn
    void startMidiLearn(const std::string& paramId);
    void cancelMidiLearn();
    bool isLearning() const noexcept { return !learningParamId_.empty(); }
    const std::string& getLearningParamId() const noexcept { return learningParamId_; }

    // Returns mapped param ID if this CC controls a learned parameter (or just got learned).
    // Empty string if unmapped.
    std::string handleController(int ccNumber);

    void clearMidiLearnMapping(const std::string& paramId);
    void setCcMapping(int ccNumber, const std::string& paramId);
    const std::unordered_map<int, std::string>& getCcMappings() const noexcept { return ccToParam_; }

    static std::string noteNumberToName(int midiNote);

private:
    std::array<KeySequence, kNumMidiKeys> keyMap_ {};
    bool sustainDown_ = false;
    std::string learningParamId_;
    std::unordered_map<int, std::string> ccToParam_;
};

} // namespace glitchwiz
