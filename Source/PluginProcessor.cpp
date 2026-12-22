#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace glitchwiz
{

GlitchWizAudioProcessor::GlitchWizAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts_(*this, nullptr, "GlitchWizState", createParameterLayout())
{
    const auto slices = audioEngine_.getSlicesCopy();
    midiProcessor_.generateKeyMappings(slices, 0x517CC1B727220A95ULL, 0.8f, true, true);
    applyDnaToEngines(dnaEngine_.getCurrent());
}

float GlitchWizAudioProcessor::getParamFloat(const char* id) const noexcept
{
    if (auto* p = apvts_.getRawParameterValue(id))
        return p->load(std::memory_order_relaxed);
    return 0.0f;
}

int GlitchWizAudioProcessor::getParamChoice(const char* id) const noexcept
{
    if (auto* p = apvts_.getRawParameterValue(id))
        return static_cast<int>(p->load(std::memory_order_relaxed));
    return 0;
}

bool GlitchWizAudioProcessor::getParamBool(const char* id) const noexcept
{
    return getParamFloat(id) >= 0.5f;
}

uint64_t GlitchWizAudioProcessor::nextSeed() noexcept
{
    const uint64_t now = static_cast<uint64_t>(
        std::chrono::high_resolution_clock::now().time_since_epoch().count());
    const uint64_t c = seedCounter_.fetch_add(0x9E3779B97F4A7C15ULL, std::memory_order_relaxed);
    return (now ^ c) * 0xBF58476D1CE4E5B9ULL;
}

SliceDetectionConfig GlitchWizAudioProcessor::currentSliceConfig() const noexcept
{
    SliceDetectionConfig cfg;
    cfg.transientSensitivity = getParamFloat(params::kTransientSens);
    cfg.silenceThresholdDb = getParamFloat(params::kSilenceThreshDb);
    cfg.minSliceMs = getParamFloat(params::kMinSliceMs);
    return cfg;
}

void GlitchWizAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    sampleRate_ = std::max(8000.0, sampleRate);
    audioEngine_.prepare(sampleRate_, samplesPerBlock);
    dspEngine_.prepare(sampleRate_, samplesPerBlock);
    sequencer_.reset();
    stepSamplesRemaining_ = 0.0;
}

void GlitchWizAudioProcessor::releaseResources()
{
    audioEngine_.stopAllVoices(true);
    dspEngine_.reset();
}

bool GlitchWizAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void GlitchWizAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0)
        return;

    std::unique_lock<std::recursive_mutex> lock(engineLock_, std::try_to_lock);
    if (!lock.owns_lock())
        return;

    // Read automated parameters
    const float masterGainLin = juce::Decibels::decibelsToGain(getParamFloat(params::kMasterGain));
    const int playMode = getParamChoice(params::kPlayMode); // 0=MIDI, 1=Seq, 2=Hybrid
    const auto globalGlitch = static_cast<GlitchMode>(getParamChoice(params::kGlitchMode));
    const bool tempoSync = getParamBool(params::kTempoSync);
    const bool seqRunningParam = getParamBool(params::kSequencerActive);
    const int polyphony = std::clamp(static_cast<int>(getParamFloat(params::kPolyphony)), 1, kMaxVoices);
    const float grainMs = getParamFloat(params::kGrainSizeMs);
    const float timeStretch = getParamFloat(params::kTimeStretch);
    const float globalPitch = getParamFloat(params::kGlobalPitch);
    const float gateLen = getParamFloat(params::kGateLength);
    const auto globalRepMode = static_cast<RepeatMode>(getParamChoice(params::kRepeatMode));

    // 8 Macros
    const float mChaos   = getParamFloat(params::kMacro2Chaos);
    const float mDensity = getParamFloat(params::kMacro3Density);
    const float mSpeed   = getParamFloat(params::kMacro4Speed);
    const float mPitch   = getParamFloat(params::kMacro5Pitch);
    const float mReverse = getParamFloat(params::kMacro6Reverse);
    const float mRepeat  = getParamFloat(params::kMacro7Repeat);
    const float mFxMix   = getParamFloat(params::kMacro8FxMix);

    audioEngine_.setMaxPolyphony(polyphony);
    sequencer_.setPatternLength(static_cast<int>(getParamFloat(params::kSeqLength)));
    sequencer_.setSwing(getParamFloat(params::kSeqSwing));
    sequencer_.setShuffle(getParamFloat(params::kSeqShuffle));
    sequencer_.setTriplets(getParamBool(params::kSeqTriplets));
    sequencer_.setStepRateIndex(getParamChoice(params::kSeqRate));

    double bpm = static_cast<double>(getParamFloat(params::kInternalBpm));
    bool hostPlaying = false;
    double hostPpq = 0.0;
    if (tempoSync)
    {
        if (auto* ph = getPlayHead())
        {
            if (auto pos = ph->getPosition())
            {
                if (pos->getBpm().hasValue()) bpm = std::max(40.0, *pos->getBpm());
                if (pos->getIsPlaying()) hostPlaying = true;
                if (pos->getPpqPosition().hasValue()) hostPpq = *pos->getPpqPosition();
            }
        }
    }
    currentBpm_.store(bpm, std::memory_order_relaxed);

    const auto slices = audioEngine_.getSlicesCopy();
    const double macroSpeedPitch = (mPitch - 0.5f) * 24.0f;
    const auto macroSpeedOverride = [&](PlaybackSpeed base) -> PlaybackSpeed {
        if (mSpeed < 0.2f) return PlaybackSpeed::S_1_4;
        if (mSpeed < 0.36f) return PlaybackSpeed::S_1_2;
        if (mSpeed > 0.82f) return PlaybackSpeed::S_2x;
        return base;
    };

    // Process incoming MIDI (polyphony, velocity, sustain pedal, MIDI Learn, per-key slice sequences!)
    for (const auto metadata : midiMessages)
    {
        const auto msg = metadata.getMessage();
        if (msg.isController())
        {
            const int cc = msg.getControllerNumber();
            const int val = msg.getControllerValue();
            if (cc == 64) // Sustain pedal
            {
                const bool down = (val >= 64);
                midiProcessor_.setSustainPedal(down);
                if (!down)
                    audioEngine_.releaseSustainedNotes();
            }
            else
            {
                const std::string target = midiProcessor_.handleController(cc);
                if (!target.empty())
                {
                    if (auto* p = apvts_.getParameter(target))
                        p->setValueNotifyingHost(static_cast<float>(val) / 127.0f);
                }
            }
        }
        else if (msg.isAllNotesOff() || msg.isAllSoundOff())
        {
            audioEngine_.stopAllVoices(true);
        }
        else if (msg.isNoteOn() && playMode != 1 && !slices.empty())
        {
            const int note = msg.getNoteNumber();
            const float vel = msg.getFloatVelocity();
            lastMidiNote_.store(note, std::memory_order_relaxed);

            const auto& keySeq = midiProcessor_.getSequenceForNote(note);
            const int firstSliceIdx = std::clamp(keySeq.slices[0], 0, static_cast<int>(slices.size()) - 1);

            GlitchVoice::TriggerParams tp;
            tp.midiNote = note;
            tp.velocity = vel;
            tp.slice = slices[static_cast<size_t>(firstSliceIdx)];
            tp.keySequence = keySeq;
            tp.useKeySequence = true;
            tp.speedOverride = macroSpeedOverride(keySeq.speed);
            tp.glitchMode = (globalGlitch != GlitchMode::None) ? globalGlitch : keySeq.glitchMode;
            tp.repeatCount = std::max(keySeq.repeatCount, mRepeat > 0.72f ? 8 : (mRepeat > 0.48f ? 4 : 1));
            tp.repeatMode = globalRepMode;
            tp.pitchSemitones = globalPitch + macroSpeedPitch;
            tp.gateLength = gateLen;
            tp.grainSizeMs = grainMs;
            tp.timeStretch = timeStretch;
            tp.stutterAmount = mChaos * 0.7f;
            tp.stepDurationSamples = sequencer_.getStepDurationSamples(bpm, sampleRate_, 0);
            tp.seed = static_cast<uint64_t>(note * 7919) ^ dnaEngine_.getCurrent().randomSeed;

            if (mReverse > 0.05f && ((note + static_cast<int>(mChaos * 17.0f)) % 100) < static_cast<int>(mReverse * 100.0f))
                tp.slice.reverse = true;

            audioEngine_.triggerVoice(tp);
        }
        else if (msg.isNoteOff())
        {
            audioEngine_.releaseNote(msg.getNoteNumber(), midiProcessor_.isSustainPedalDown());
        }
    }

    // Internal 32-step Sequencer (runs when Seq Active or DAW host is playing in Seq/Hybrid mode)
    const bool shouldStepSeq = (playMode != 0) && (seqRunningParam || hostPlaying);
    float* outL = buffer.getWritePointer(0);
    float* outR = buffer.getWritePointer(1);

    if (shouldStepSeq && !slices.empty())
    {
        if (hostPlaying && tempoSync)
        {
            int synced = 0;
            sequencer_.syncToPpq(hostPpq, synced);
        }

        int offset = 0;
        while (offset < numSamples)
        {
            if (stepSamplesRemaining_ <= 0.0)
            {
                const int curIdx = sequencer_.getCurrentStep();
                const auto trig = sequencer_.advance(dnaEngine_.getCurrent().randomSeed, mDensity, mReverse, mRepeat);
                displayStep_.store(trig.stepIndex, std::memory_order_relaxed);

                const double stepDur = sequencer_.getStepDurationSamples(bpm, sampleRate_, curIdx);
                stepSamplesRemaining_ += stepDur;

                if (trig.triggered)
                {
                    const int sIdx = std::clamp(trig.step.sliceIndex, 0, static_cast<int>(slices.size()) - 1);
                    GlitchVoice::TriggerParams tp;
                    tp.midiNote = -1;
                    tp.velocity = trig.step.volume;
                    tp.slice = slices[static_cast<size_t>(sIdx)];
                    tp.slice.reverse = tp.slice.reverse || trig.step.reverse;
                    tp.useKeySequence = false;
                    tp.speedOverride = macroSpeedOverride(trig.step.speed);
                    tp.speedMode = trig.step.speedMode;
                    tp.glitchMode = (globalGlitch != GlitchMode::None) ? globalGlitch : trig.step.glitchMode;
                    tp.repeatCount = trig.step.repeatCount;
                    tp.repeatMode = trig.step.repeatMode;
                    tp.pitchSemitones = globalPitch + macroSpeedPitch + trig.step.pitchSemitones;
                    tp.pan = trig.step.pan;
                    tp.gateLength = std::clamp(trig.step.gate * gateLen, 0.08f, 1.0f);
                    tp.grainSizeMs = grainMs;
                    tp.timeStretch = timeStretch;
                    tp.stutterAmount = std::max(trig.step.stutterAmount, mChaos * 0.45f);
                    tp.stepDurationSamples = stepDur;
                    tp.seed = dnaEngine_.getCurrent().randomSeed ^ static_cast<uint64_t>(trig.stepIndex * 104729);
                    audioEngine_.triggerVoice(tp);
                }
            }

            const int chunk = std::min(numSamples - offset, std::max(1, static_cast<int>(std::ceil(stepSamplesRemaining_))));
            audioEngine_.renderBlock(outL + offset, outR + offset, chunk);
            stepSamplesRemaining_ -= static_cast<double>(chunk);
            offset += chunk;
        }
    }
    else
    {
        audioEngine_.renderBlock(outL, outR, numSamples);
    }

    // Reorderable 16-effect DSP chain
    dspEngine_.process(outL, outR, numSamples, mFxMix);

    // Master Gain + soft safety clamp
    for (int i = 0; i < numSamples; ++i)
    {
        outL[i] = std::tanh(outL[i] * masterGainLin * 0.92f) * 0.98f;
        outR[i] = std::tanh(outR[i] * masterGainLin * 0.92f) * 0.98f;
    }
}

bool GlitchWizAudioProcessor::loadSampleFromFile(const juce::File& file)
{
    std::lock_guard<std::recursive_mutex> lock(engineLock_);
    if (!audioEngine_.loadSampleFile(file, currentSliceConfig()))
        return false;

    const auto slices = audioEngine_.getSlicesCopy();
    midiProcessor_.generateKeyMappings(slices, nextSeed(), 0.85f, true, true);
    const auto report = aiEngine_.inspectSample(audioEngine_.getAnalysis(), slices);
    {
        std::lock_guard<std::mutex> rlock(reportMutex_);
        lastAiReport_ = "Loaded " + file.getFileName() + "  |  " + juce::String(report.styleDetected)
                      + "  |  " + juce::String(slices.size()) + " slices  |  ~"
                      + juce::String(static_cast<int>(audioEngine_.getAnalysis().estimatedBpm)) + " BPM";
    }
    bumpStateRevision();
    return true;
}

void GlitchWizAudioProcessor::reanalyzeSample()
{
    std::lock_guard<std::recursive_mutex> lock(engineLock_);
    audioEngine_.reanalyzeSlices(currentSliceConfig());
    const auto slices = audioEngine_.getSlicesCopy();
    midiProcessor_.generateKeyMappings(slices, nextSeed(), 0.75f, true, true);
    bumpStateRevision();
}

void GlitchWizAudioProcessor::triggerRandomize()
{
    std::lock_guard<std::recursive_mutex> lock(engineLock_);
    static constexpr float kStrengths[] = { 0.0f, 0.25f, 0.50f, 0.75f, 1.0f };
    const int sIdx = std::clamp(getParamChoice(params::kRandomStrength), 0, 4);

    RandomSettings rs;
    rs.strength = kStrengths[sIdx];
    rs.reverseChance = getParamFloat(params::kMacro6Reverse);
    rs.grainSizeMs = getParamFloat(params::kGrainSizeMs);
    rs.gateLength = getParamFloat(params::kGateLength);
    rs.timeStretch = getParamFloat(params::kTimeStretch);
    rs.humanization = getParamFloat(params::kHumanize);
    rs.seed = nextSeed();

    auto slices = audioEngine_.getSlicesCopy();
    GlitchDna newDna = randomEngine_.randomizeAll(
        slices, sequencer_, midiProcessor_,
        dspEngine_.getSlotParams(), dspEngine_.getOrder(),
        rs, audioEngine_.getAnalysis());

    audioEngine_.setSlices(slices);
    dnaEngine_.setCurrent(newDna, true);
    presetManager_.setAutosaveDna(newDna);
    {
        std::lock_guard<std::mutex> rlock(reportMutex_);
        lastAiReport_ = "Generated New Glitch DNA™  " + juce::String(newDna.signature)
                      + "  (" + juce::String(static_cast<int>(rs.strength * 100)) + "% Strength)";
    }
    bumpStateRevision();
}

void GlitchWizAudioProcessor::triggerAiGenerate()
{
    std::lock_guard<std::recursive_mutex> lock(engineLock_);
    const auto slices = audioEngine_.getSlicesCopy();
    const auto& analysis = audioEngine_.getAnalysis();
    const auto report = aiEngine_.inspectSample(analysis, slices);

    GlitchDna aiDna = aiEngine_.generateMusicalGlitch(
        analysis, slices, sequencer_, midiProcessor_,
        dspEngine_.getSlotParams(), dspEngine_.getOrder(), nextSeed());

    dspEngine_.setSlotParams(aiDna.fxSlots);
    dnaEngine_.setCurrent(aiDna, true);
    dnaEngine_.saveToLibrary(aiDna);
    presetManager_.setAutosaveDna(aiDna);

    {
        std::lock_guard<std::mutex> rlock(reportMutex_);
        lastAiReport_ = "AI Generated [" + juce::String(report.styleDetected) + "]  →  "
                      + juce::String(aiDna.signature) + "  ("
                      + juce::String(report.vocalSliceCount) + " vocal / "
                      + juce::String(report.transientSliceCount) + " transient slices)";
    }
    bumpStateRevision();
}

void GlitchWizAudioProcessor::mutateDna(float evolutionAmount)
{
    std::lock_guard<std::recursive_mutex> lock(engineLock_);
    const auto slices = audioEngine_.getSlicesCopy();
    const auto mutated = dnaEngine_.mutateCurrent(evolutionAmount, slices, nextSeed());
    applyDnaToEngines(mutated);
    presetManager_.setAutosaveDna(mutated);
    bumpStateRevision();
}

void GlitchWizAudioProcessor::fuseDna(const GlitchDna& parentA, const GlitchDna& parentB, FusionMode mode)
{
    std::lock_guard<std::recursive_mutex> lock(engineLock_);
    const auto child = dnaEngine_.fuseIntoCurrent(parentA, parentB, mode, nextSeed());
    applyDnaToEngines(child);
    presetManager_.setAutosaveDna(child);
    bumpStateRevision();
}

void GlitchWizAudioProcessor::applyDnaToEngines(const GlitchDna& dna)
{
    std::lock_guard<std::recursive_mutex> lock(engineLock_);
    sequencer_.setSteps(dna.sequencerSteps);
    sequencer_.setPatternLength(dna.seqLength);
    sequencer_.setSwing(dna.swing);
    sequencer_.setShuffle(dna.shuffle);
    sequencer_.setTriplets(dna.triplets);
    midiProcessor_.setAllKeyMappings(dna.keyMappings);
    dspEngine_.setOrder(dna.fxOrder);
    dspEngine_.setSlotParams(dna.fxSlots);
    bumpStateRevision();
}

void GlitchWizAudioProcessor::captureCurrentStateIntoDna(GlitchDna& dna) const
{
    dna.sequencerSteps = sequencer_.getSteps();
    dna.seqLength = sequencer_.getPatternLength();
    dna.swing = sequencer_.getSwing();
    dna.shuffle = sequencer_.getShuffle();
    dna.triplets = sequencer_.isTriplets();
    dna.keyMappings = midiProcessor_.getAllKeyMappings();
    dna.fxOrder = dspEngine_.getOrder();
    dna.fxSlots = dspEngine_.getSlotParams();
    dna.recomputeSignature();
}

void GlitchWizAudioProcessor::undoDna()
{
    std::lock_guard<std::recursive_mutex> lock(engineLock_);
    if (dnaEngine_.undo())
        applyDnaToEngines(dnaEngine_.getCurrent());
}

void GlitchWizAudioProcessor::redoDna()
{
    std::lock_guard<std::recursive_mutex> lock(engineLock_);
    if (dnaEngine_.redo())
        applyDnaToEngines(dnaEngine_.getCurrent());
}

void GlitchWizAudioProcessor::loadPreset(int index)
{
    std::lock_guard<std::recursive_mutex> lock(engineLock_);
    presetManager_.setCurrentIndex(index);
    if (const auto* preset = presetManager_.getCurrentPreset())
    {
        if (!preset->dnaBank.empty())
        {
            const auto& d = preset->dnaBank[static_cast<size_t>(std::clamp(preset->activeDnaIndex, 0, static_cast<int>(preset->dnaBank.size()) - 1))];
            dnaEngine_.setCurrent(d, true);
            applyDnaToEngines(d);
        }
    }
}

void GlitchWizAudioProcessor::saveUserPreset(const juce::String& name, const juce::String& category)
{
    std::lock_guard<std::recursive_mutex> lock(engineLock_);
    GlitchDna snap = dnaEngine_.getCurrent();
    captureCurrentStateIntoDna(snap);
    presetManager_.saveUserPreset(name.toStdString(), category.toStdString(), snap);
    bumpStateRevision();
}

void GlitchWizAudioProcessor::auditionSlice(int sliceIndex)
{
    std::lock_guard<std::recursive_mutex> lock(engineLock_);
    const auto slices = audioEngine_.getSlicesCopy();
    if (sliceIndex < 0 || sliceIndex >= static_cast<int>(slices.size()))
        return;

    GlitchVoice::TriggerParams tp;
    tp.midiNote = 127;
    tp.velocity = 0.95f;
    tp.slice = slices[static_cast<size_t>(sliceIndex)];
    tp.useKeySequence = false;
    tp.glitchMode = static_cast<GlitchMode>(getParamChoice(params::kGlitchMode));
    tp.pitchSemitones = getParamFloat(params::kGlobalPitch);
    tp.gateLength = getParamFloat(params::kGateLength);
    tp.stepDurationSamples = sampleRate_ * 0.5;
    tp.seed = nextSeed();
    audioEngine_.triggerVoice(tp);
}

void GlitchWizAudioProcessor::auditionMidiNote(int midiNote)
{
    std::lock_guard<std::recursive_mutex> lock(engineLock_);
    const auto slices = audioEngine_.getSlicesCopy();
    if (slices.empty())
        return;

    lastMidiNote_.store(midiNote, std::memory_order_relaxed);
    const auto& seq = midiProcessor_.getSequenceForNote(midiNote);
    const int sIdx = std::clamp(seq.slices[0], 0, static_cast<int>(slices.size()) - 1);

    GlitchVoice::TriggerParams tp;
    tp.midiNote = midiNote;
    tp.velocity = 0.95f;
    tp.slice = slices[static_cast<size_t>(sIdx)];
    tp.keySequence = seq;
    tp.useKeySequence = true;
    tp.speedOverride = seq.speed;
    tp.glitchMode = seq.glitchMode;
    tp.repeatCount = std::max(1, seq.repeatCount);
    tp.gateLength = 1.0f;
    tp.stepDurationSamples = sequencer_.getStepDurationSamples(currentBpm_.load(), sampleRate_, 0);
    tp.seed = nextSeed();
    audioEngine_.triggerVoice(tp);
}

juce::String GlitchWizAudioProcessor::getLastAiReport() const
{
    std::lock_guard<std::mutex> lock(reportMutex_);
    return lastAiReport_;
}

int GlitchWizAudioProcessor::getNumPrograms()
{
    return std::max(1, static_cast<int>(presetManager_.getPresets().size()));
}

int GlitchWizAudioProcessor::getCurrentProgram()
{
    return presetManager_.getCurrentIndex();
}

void GlitchWizAudioProcessor::setCurrentProgram(int index)
{
    loadPreset(index);
}

const juce::String GlitchWizAudioProcessor::getProgramName(int index)
{
    const auto& list = presetManager_.getPresets();
    if (index >= 0 && index < static_cast<int>(list.size()))
        return list[static_cast<size_t>(index)].name;
    return {};
}

void GlitchWizAudioProcessor::changeProgramName(int index, const juce::String& newName)
{
    auto& list = presetManager_.getPresetsMutable();
    if (index >= 0 && index < static_cast<int>(list.size()))
        list[static_cast<size_t>(index)].name = newName.toStdString();
}

void GlitchWizAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts_.copyState();
    std::lock_guard<std::recursive_mutex> lock(engineLock_);
    GlitchDna current = dnaEngine_.getCurrent();
    captureCurrentStateIntoDna(current);
    state.setProperty("activeDnaJson", juce::String(current.toJson()), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void GlitchWizAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
    {
        if (xml->hasTagName(apvts_.state.getType()))
        {
            auto vt = juce::ValueTree::fromXml(*xml);
            apvts_.replaceState(vt);
            const auto dnaJson = vt.getProperty("activeDnaJson").toString().toStdString();
            GlitchDna loaded;
            if (!dnaJson.empty() && GlitchDna::fromJson(dnaJson, loaded))
            {
                std::lock_guard<std::recursive_mutex> lock(engineLock_);
                dnaEngine_.setCurrent(loaded, true);
                applyDnaToEngines(loaded);
            }
        }
    }
}

juce::AudioProcessorEditor* GlitchWizAudioProcessor::createEditor()
{
    return new GlitchWizAudioProcessorEditor(*this);
}

} // namespace glitchwiz

// Plugin factory entry point
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new glitchwiz::GlitchWizAudioProcessor();
}
