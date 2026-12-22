#pragma once

#include "Core/Types.h"

namespace glitchwiz
{

/**
 * Base interface for every GlitchWiz DSP effect.
 * Real-time safe: prepare() allocates once; process() never allocates.
 */
class EffectBase
{
public:
    virtual ~EffectBase() = default;

    virtual EffectType getType() const noexcept = 0;
    virtual void prepare(double sampleRate, int maxBlockSize) = 0;
    virtual void reset() noexcept = 0;
    virtual void process(float* left,
                         float* right,
                         int numSamples,
                         const EffectSlotParams& params,
                         float globalMixScale) noexcept = 0;

    virtual const char* getParam1Label() const noexcept { return "Param 1"; }
    virtual const char* getParam2Label() const noexcept { return "Param 2"; }
    virtual const char* getParam3Label() const noexcept { return "Param 3"; }
};

} // namespace glitchwiz
