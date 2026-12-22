#pragma once

#include <cstdint>
#include <cmath>
#include <algorithm>

namespace glitchwiz
{

/**
 * Deterministic xoshiro256** PRNG so every Glitch DNA™ seed
 * reproduces identical slices, patterns, and mutations across platforms.
 */
class SeededRng
{
public:
    explicit SeededRng(uint64_t seed = 0x9E3779B97F4A7C15ULL) noexcept
    {
        reseed(seed);
    }

    void reseed(uint64_t seed) noexcept
    {
        if (seed == 0)
            seed = 0x9E3779B97F4A7C15ULL;
        uint64_t z = seed;
        for (int i = 0; i < 4; ++i)
        {
            z += 0x9E3779B97F4A7C15ULL;
            uint64_t r = z;
            r = (r ^ (r >> 30)) * 0xBF58476D1CE4E5B9ULL;
            r = (r ^ (r >> 27)) * 0x94D049BB133111EBULL;
            s_[i] = r ^ (r >> 31);
        }
    }

    uint64_t nextU64() noexcept
    {
        const uint64_t result = rotl(s_[1] * 5, 7) * 9;
        const uint64_t t = s_[1] << 17;
        s_[2] ^= s_[0];
        s_[3] ^= s_[1];
        s_[1] ^= s_[2];
        s_[0] ^= s_[3];
        s_[2] ^= t;
        s_[3] = rotl(s_[3], 45);
        return result;
    }

    float nextFloat() noexcept
    {
        return static_cast<float>((nextU64() >> 40) * (1.0 / 16777216.0));
    }

    float nextBipolar() noexcept
    {
        return nextFloat() * 2.0f - 1.0f;
    }

    float range(float lo, float hi) noexcept
    {
        return lo + nextFloat() * (hi - lo);
    }

    int rangeInt(int lo, int hiInclusive) noexcept
    {
        if (hiInclusive <= lo)
            return lo;
        const uint64_t span = static_cast<uint64_t>(hiInclusive - lo + 1);
        return lo + static_cast<int>(nextU64() % span);
    }

    bool chance(float probability) noexcept
    {
        return nextFloat() < std::clamp(probability, 0.0f, 1.0f);
    }

private:
    static uint64_t rotl(uint64_t x, int k) noexcept
    {
        return (x << k) | (x >> (64 - k));
    }

    uint64_t s_[4] {};
};

} // namespace glitchwiz
