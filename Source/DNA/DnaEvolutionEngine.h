#pragma once

#include "DNA/GlitchDna.h"
#include <vector>

namespace glitchwiz
{

/**
 * Computes trait-locked mutations, 0-100% Evolution, and Parent A + Parent B -> Child DNA Fusion.
 */
class DnaEvolutionEngine
{
public:
    // Mutate only unlocked traits using evolutionAmount (0.0 = identical, 1.0 = completely new).
    GlitchDna mutate(const GlitchDna& source,
                     float evolutionAmount,
                     const std::vector<SliceInfo>& slices,
                     uint64_t newSeed) const;

    // Fuse Parent A and Parent B into a new Child DNA according to FusionMode.
    GlitchDna fuse(const GlitchDna& parentA,
                   const GlitchDna& parentB,
                   FusionMode mode,
                   uint64_t newSeed) const;

    // Compute normalized similarity score (0.0 = completely different, 1.0 = identical)
    // for Parent A / Parent B / Child comparison displays.
    static float computeSimilarity(const GlitchDna& a, const GlitchDna& b) noexcept;
};

} // namespace glitchwiz
