#pragma once

#include "DSP/EffectBase.h"
#include <memory>

namespace glitchwiz
{

std::unique_ptr<EffectBase> createEffect(EffectType type);

} // namespace glitchwiz
