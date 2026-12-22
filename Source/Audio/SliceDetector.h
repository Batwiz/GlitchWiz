#pragma once

#include "Core/Types.h"
#include <vector>

namespace glitchwiz
{

struct SliceDetectionConfig
{
    float transientSensitivity = 0.55f;  // 0..1 (higher = more slices)
    float silenceThresholdDb = -42.0f;   // dBFS below which audio is considered silence
    float minSliceMs = 60.0f;            // Minimum slice duration in ms
    float maxSliceMs = 4000.0f;          // Split overly long slices gently
    int maxSlices = kMaxSlices;
    bool detectVocalPhrases = true;
};

/**
 * Pure C++20 audio analyzer & slice detector.
 * Detects transients (energy-flux onset detection), silence regions,
 * peaks, vocal phrase boundaries, groove factor, and creates musical slice markers.
 */
class SliceDetector
{
public:
    SampleAnalysis analyze(const float* left,
                           const float* right,
                           int64_t numSamples,
                           double sampleRate,
                           const SliceDetectionConfig& config = {}) const;

    std::vector<SliceInfo> createSlices(const float* left,
                                        const float* right,
                                        int64_t numSamples,
                                        double sampleRate,
                                        const SampleAnalysis& analysis,
                                        const SliceDetectionConfig& config = {}) const;

    // Manual slice editing helpers
    static int addSliceAt(std::vector<SliceInfo>& slices,
                          int64_t samplePos,
                          int64_t totalSamples,
                          double sampleRate);

    static bool removeSlice(std::vector<SliceInfo>& slices, int index);

    static void moveSliceBoundary(std::vector<SliceInfo>& slices,
                                  int boundaryIndex,
                                  int64_t newSamplePos,
                                  int64_t totalSamples,
                                  int64_t minGapSamples = 256);

    static void reindexSlices(std::vector<SliceInfo>& slices);

private:
    static float computeStereoPeak(const float* left, const float* right, int64_t i) noexcept;
    static float computeWindowRms(const float* left, const float* right, int64_t start, int64_t end) noexcept;
    static float linearToDb(float amp) noexcept;
    static float estimateBpmFromOnsets(const std::vector<int64_t>& onsets, double sampleRate) noexcept;
};

} // namespace glitchwiz
