#pragma once

#include "Core/Types.h"
#include "DSP/DspEffects.h"
#include <array>
#include <memory>

namespace glitchwiz
{

/**
 * Reorderable 16-slot stereo DSP rack.
 * Order of processing is controlled by slotOrder_ so producers can drag/reorder
 * effects arbitrarily with zero allocations on the audio thread.
 */
class DspEngine
{
public:
    DspEngine();

    void prepare(double sampleRate, int maxBlockSize);
    void reset() noexcept;

    void process(float* left, float* right, int numSamples, float globalFxMix = 1.0f) noexcept;

    // Access by rack slot position (0..15)
    const std::array<EffectSlotParams, kNumEffects>& getSlotParams() const noexcept { return slotParams_; }
    void setSlotParams(const std::array<EffectSlotParams, kNumEffects>& params) noexcept { slotParams_ = params; }

    EffectSlotParams& getEffectParams(EffectType type) noexcept;
    const EffectSlotParams& getEffectParams(EffectType type) const noexcept;

    const std::array<int, kNumEffects>& getOrder() const noexcept { return order_; }
    void setOrder(const std::array<int, kNumEffects>& order) noexcept;
    void moveSlot(int fromPos, int toPos) noexcept;

    const EffectBase* getEffect(EffectType type) const noexcept;

private:
    std::array<std::unique_ptr<EffectBase>, kNumEffects> effects_;
    std::array<EffectSlotParams, kNumEffects> slotParams_ {};
    std::array<int, kNumEffects> order_ {};
};

} // namespace glitchwiz
