#include "DSP/DspEngine.h"

#include <algorithm>

namespace glitchwiz
{

DspEngine::DspEngine()
{
    for (int i = 0; i < kNumEffects; ++i)
    {
        const auto type = static_cast<EffectType>(i);
        effects_[static_cast<size_t>(i)] = createEffect(type);
        order_[static_cast<size_t>(i)] = i;

        EffectSlotParams p;
        p.type = type;
        p.enabled = (type == EffectType::Filter || type == EffectType::Delay ||
                     type == EffectType::Reverb || type == EffectType::StereoWidth ||
                     type == EffectType::Limiter);
        p.mix = (type == EffectType::Limiter) ? 0.9f :
                (type == EffectType::Reverb) ? 0.25f :
                (type == EffectType::Delay) ? 0.22f :
                (type == EffectType::StereoWidth) ? 0.5f : 0.35f;
        p.param1 = (type == EffectType::Filter) ? 0.85f :
                   (type == EffectType::Limiter) ? 0.95f :
                   (type == EffectType::StereoWidth) ? 0.62f : 0.45f;
        p.param2 = (type == EffectType::Filter) ? 0.25f :
                   (type == EffectType::Limiter) ? 0.1f : 0.35f;
        p.param3 = (type == EffectType::Filter) ? 0.0f : 0.5f;
        slotParams_[static_cast<size_t>(i)] = p;
    }
}

void DspEngine::prepare(double sampleRate, int maxBlockSize)
{
    for (auto& fx : effects_)
        if (fx)
            fx->prepare(sampleRate, maxBlockSize);
}

void DspEngine::reset() noexcept
{
    for (auto& fx : effects_)
        if (fx)
            fx->reset();
}

void DspEngine::process(float* left, float* right, int numSamples, float globalFxMix) noexcept
{
    if (!left || !right || numSamples <= 0)
        return;

    const float gMix = std::clamp(globalFxMix, 0.0f, 1.0f);
    for (int idx : order_)
    {
        if (idx < 0 || idx >= kNumEffects)
            continue;
        const auto& p = slotParams_[static_cast<size_t>(idx)];
        if (!p.enabled)
            continue;
        if (auto& fx = effects_[static_cast<size_t>(idx)])
            fx->process(left, right, numSamples, p, gMix);
    }
}

EffectSlotParams& DspEngine::getEffectParams(EffectType type) noexcept
{
    return slotParams_[static_cast<size_t>(std::clamp(static_cast<int>(type), 0, kNumEffects - 1))];
}

const EffectSlotParams& DspEngine::getEffectParams(EffectType type) const noexcept
{
    return slotParams_[static_cast<size_t>(std::clamp(static_cast<int>(type), 0, kNumEffects - 1))];
}

void DspEngine::setOrder(const std::array<int, kNumEffects>& order) noexcept
{
    std::array<bool, kNumEffects> seen {};
    int writePos = 0;
    for (int idx : order)
    {
        if (idx >= 0 && idx < kNumEffects && !seen[static_cast<size_t>(idx)])
        {
            seen[static_cast<size_t>(idx)] = true;
            order_[static_cast<size_t>(writePos++)] = idx;
        }
    }
    for (int i = 0; i < kNumEffects && writePos < kNumEffects; ++i)
    {
        if (!seen[static_cast<size_t>(i)])
            order_[static_cast<size_t>(writePos++)] = i;
    }
}

void DspEngine::moveSlot(int fromPos, int toPos) noexcept
{
    fromPos = std::clamp(fromPos, 0, kNumEffects - 1);
    toPos = std::clamp(toPos, 0, kNumEffects - 1);
    if (fromPos == toPos)
        return;

    const int item = order_[static_cast<size_t>(fromPos)];
    if (fromPos < toPos)
    {
        for (int i = fromPos; i < toPos; ++i)
            order_[static_cast<size_t>(i)] = order_[static_cast<size_t>(i + 1)];
    }
    else
    {
        for (int i = fromPos; i > toPos; --i)
            order_[static_cast<size_t>(i)] = order_[static_cast<size_t>(i - 1)];
    }
    order_[static_cast<size_t>(toPos)] = item;
}

const EffectBase* DspEngine::getEffect(EffectType type) const noexcept
{
    const int idx = static_cast<int>(type);
    if (idx < 0 || idx >= kNumEffects)
        return nullptr;
    return effects_[static_cast<size_t>(idx)].get();
}

} // namespace glitchwiz
