#include "Audio/SliceDetector.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace glitchwiz
{

float SliceDetector::computeStereoPeak(const float* left, const float* right, int64_t i) noexcept
{
    const float l = left ? std::abs(left[i]) : 0.0f;
    const float r = right ? std::abs(right[i]) : l;
    return std::max(l, r);
}

float SliceDetector::computeWindowRms(const float* left, const float* right, int64_t start, int64_t end) noexcept
{
    if (end <= start)
        return 0.0f;
    double sumSq = 0.0;
    const int64_t count = end - start;
    for (int64_t i = start; i < end; ++i)
    {
        const float l = left ? left[i] : 0.0f;
        const float r = right ? right[i] : l;
        const double m = 0.5 * (static_cast<double>(l) + static_cast<double>(r));
        sumSq += m * m;
    }
    return static_cast<float>(std::sqrt(sumSq / static_cast<double>(count)));
}

float SliceDetector::linearToDb(float amp) noexcept
{
    constexpr float kMinAmp = 1e-6f;
    return 20.0f * std::log10(std::max(amp, kMinAmp));
}

float SliceDetector::estimateBpmFromOnsets(const std::vector<int64_t>& onsets, double sampleRate) noexcept
{
    if (onsets.size() < 4 || sampleRate <= 0.0)
        return 120.0f;

    // Build inter-onset interval histogram in BPM range [70, 180]
    std::array<float, 111> hist {};
    for (size_t i = 0; i < onsets.size(); ++i)
    {
        for (size_t j = i + 1; j < std::min(onsets.size(), i + 5); ++j)
        {
            const double dt = static_cast<double>(onsets[j] - onsets[i]) / sampleRate;
            if (dt < 0.12 || dt > 2.5)
                continue;

            double bpm = 60.0 / dt;
            while (bpm < 70.0) bpm *= 2.0;
            while (bpm > 180.0) bpm *= 0.5;

            const int bin = std::clamp(static_cast<int>(std::lround(bpm)) - 70, 0, 110);
            hist[static_cast<size_t>(bin)] += 1.0f;
            if (bin > 0) hist[static_cast<size_t>(bin - 1)] += 0.4f;
            if (bin < 110) hist[static_cast<size_t>(bin + 1)] += 0.4f;
        }
    }

    auto bestIt = std::max_element(hist.begin(), hist.end());
    if (*bestIt <= 0.0f)
        return 120.0f;
    return static_cast<float>(70 + std::distance(hist.begin(), bestIt));
}

SampleAnalysis SliceDetector::analyze(const float* left,
                                      const float* right,
                                      int64_t numSamples,
                                      double sampleRate,
                                      const SliceDetectionConfig& config) const
{
    SampleAnalysis out;
    out.sampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    out.numSamples = std::max<int64_t>(0, numSamples);
    out.numChannels = right ? 2 : 1;

    if (out.numSamples <= 0 || !left)
        return out;

    const int64_t hop = std::max<int64_t>(128, static_cast<int64_t>(out.sampleRate * 0.01)); // 10ms hop
    const int64_t numFrames = std::max<int64_t>(1, out.numSamples / hop);

    std::vector<float> rms(static_cast<size_t>(numFrames), 0.0f);
    std::vector<float> flux(static_cast<size_t>(numFrames), 0.0f);
    std::vector<float> hiFlux(static_cast<size_t>(numFrames), 0.0f);

    float globalPeak = 0.0f;
    float maxRms = 0.0f;
    double rmsSum = 0.0;
    float prevRms = 0.0f;
    float prevSample = 0.0f;
    float prevDiffEnergy = 0.0f;
    int64_t silentFrames = 0;

    const float silenceAmp = std::pow(10.0f, config.silenceThresholdDb / 20.0f);

    for (int64_t f = 0; f < numFrames; ++f)
    {
        const int64_t start = f * hop;
        const int64_t end = std::min(out.numSamples, start + hop);

        double sq = 0.0;
        double diffSq = 0.0;
        for (int64_t i = start; i < end; ++i)
        {
            const float l = left[i];
            const float r = right ? right[i] : l;
            const float m = 0.5f * (l + r);
            globalPeak = std::max(globalPeak, std::max(std::abs(l), std::abs(r)));
            sq += static_cast<double>(m) * static_cast<double>(m);
            const float d = m - prevSample;
            prevSample = m;
            diffSq += static_cast<double>(d) * static_cast<double>(d);
        }

        const float len = static_cast<float>(std::max<int64_t>(1, end - start));
        const float curRms = std::sqrt(static_cast<float>(sq / len));
        const float curDiff = std::sqrt(static_cast<float>(diffSq / len));

        rms[static_cast<size_t>(f)] = curRms;
        maxRms = std::max(maxRms, curRms);
        rmsSum += curRms;

        if (curRms < silenceAmp)
            ++silentFrames;

        // Half-wave rectified energy flux + high-frequency differential flux (great for vocals & drums)
        flux[static_cast<size_t>(f)] = std::max(0.0f, curRms - prevRms);
        hiFlux[static_cast<size_t>(f)] = std::max(0.0f, curDiff - prevDiffEnergy);
        prevRms = curRms;
        prevDiffEnergy = curDiff;
    }

    out.peakDb = linearToDb(globalPeak);
    out.silenceRatio = static_cast<float>(silentFrames) / static_cast<float>(numFrames);
    out.averageEnergy = maxRms > 0.0f ? static_cast<float>((rmsSum / static_cast<double>(numFrames)) / maxRms) : 0.0f;

    // Downsampled envelope (256 points) for GUI & AI
    constexpr int kEnvPoints = 256;
    out.energyEnvelope.resize(kEnvPoints, 0.0f);
    for (int i = 0; i < kEnvPoints; ++i)
    {
        const size_t f0 = static_cast<size_t>((static_cast<int64_t>(i) * numFrames) / kEnvPoints);
        const size_t f1 = std::min<size_t>(static_cast<size_t>(numFrames),
                                           std::max(f0 + 1, static_cast<size_t>((static_cast<int64_t>(i + 1) * numFrames) / kEnvPoints)));
        float m = 0.0f;
        for (size_t f = f0; f < f1; ++f)
            m = std::max(m, rms[f]);
        out.energyEnvelope[static_cast<size_t>(i)] = maxRms > 1e-6f ? std::clamp(m / maxRms, 0.0f, 1.0f) : 0.0f;
    }

    // Dynamic range (ratio of peak to 25th percentile non-silent RMS)
    std::vector<float> activeRms;
    activeRms.reserve(rms.size());
    for (float v : rms)
        if (v >= silenceAmp)
            activeRms.push_back(v);
    if (!activeRms.empty())
    {
        std::sort(activeRms.begin(), activeRms.end());
        const float quiet = activeRms[activeRms.size() / 4];
        out.dynamicRangeDb = std::clamp(linearToDb(globalPeak) - linearToDb(quiet), 0.0f, 60.0f);
    }

    // Silence regions (contiguous frames >= 40ms)
    const int64_t minSilenceFrames = std::max<int64_t>(4, static_cast<int64_t>(0.04 / 0.01));
    int64_t silStart = -1;
    for (int64_t f = 0; f < numFrames; ++f)
    {
        const bool isSil = rms[static_cast<size_t>(f)] < silenceAmp;
        if (isSil && silStart < 0)
            silStart = f;
        else if (!isSil && silStart >= 0)
        {
            if (f - silStart >= minSilenceFrames)
                out.silentRegions.emplace_back(silStart * hop, f * hop);
            silStart = -1;
        }
    }
    if (silStart >= 0 && numFrames - silStart >= minSilenceFrames)
        out.silentRegions.emplace_back(silStart * hop, out.numSamples);

    // Vocal phrases: contiguous non-silent islands with minimum length 120ms, bridging tiny gaps < 80ms
    const int64_t bridgeFrames = 8;
    const int64_t minPhraseFrames = 12;
    int64_t phraseStart = -1;
    int64_t gapCount = 0;
    for (int64_t f = 0; f < numFrames; ++f)
    {
        const bool active = rms[static_cast<size_t>(f)] >= silenceAmp * 1.4f;
        if (active)
        {
            if (phraseStart < 0)
                phraseStart = f;
            gapCount = 0;
        }
        else if (phraseStart >= 0)
        {
            ++gapCount;
            if (gapCount >= bridgeFrames)
            {
                const int64_t pEnd = f - gapCount;
                if (pEnd - phraseStart >= minPhraseFrames)
                    out.vocalPhrases.emplace_back(phraseStart * hop, pEnd * hop);
                phraseStart = -1;
                gapCount = 0;
            }
        }
    }
    if (phraseStart >= 0 && (numFrames - gapCount) - phraseStart >= minPhraseFrames)
        out.vocalPhrases.emplace_back(phraseStart * hop, (numFrames - gapCount) * hop);

    // Combined onset novelty function with local adaptive threshold
    std::vector<float> novelty(static_cast<size_t>(numFrames), 0.0f);
    for (size_t f = 0; f < static_cast<size_t>(numFrames); ++f)
        novelty[f] = flux[f] * 0.65f + hiFlux[f] * 0.35f;

    const float sens = std::clamp(config.transientSensitivity, 0.0f, 1.0f);
    const float mult = 2.6f - sens * 1.8f; // higher sensitivity = lower threshold
    const int64_t minFramesApart = std::max<int64_t>(2, static_cast<int64_t>((config.minSliceMs / 1000.0f) * out.sampleRate / static_cast<double>(hop)));
    const int64_t localWin = 12;

    int64_t lastOnsetFrame = -minFramesApart;
    float maxNovelty = 0.0f;
    for (float n : novelty) maxNovelty = std::max(maxNovelty, n);
    const float absFloor = maxNovelty * (0.28f - sens * 0.20f);

    for (int64_t f = 1; f < numFrames - 1; ++f)
    {
        const size_t uf = static_cast<size_t>(f);
        const float cur = novelty[uf];
        if (cur < absFloor || cur < novelty[uf - 1] || cur < novelty[uf + 1])
            continue;
        if (rms[uf] < silenceAmp * 1.15f)
            continue;

        const int64_t w0 = std::max<int64_t>(0, f - localWin);
        const int64_t w1 = std::min<int64_t>(numFrames, f + localWin + 1);
        float sum = 0.0f;
        for (int64_t k = w0; k < w1; ++k)
            sum += novelty[static_cast<size_t>(k)];
        const float localMean = sum / static_cast<float>(w1 - w0);

        if (cur > localMean * mult && (f - lastOnsetFrame) >= minFramesApart)
        {
            out.transients.push_back(std::max<int64_t>(0, f * hop - hop / 2));
            lastOnsetFrame = f;
        }
    }

    out.estimatedBpm = estimateBpmFromOnsets(out.transients, out.sampleRate);

    // Groove factor based on timing variance of inter-onset intervals
    if (out.transients.size() >= 4)
    {
        std::vector<double> iois;
        for (size_t i = 1; i < out.transients.size(); ++i)
            iois.push_back(static_cast<double>(out.transients[i] - out.transients[i - 1]));
        const double mean = std::accumulate(iois.begin(), iois.end(), 0.0) / static_cast<double>(iois.size());
        double var = 0.0;
        for (double v : iois)
            var += (v - mean) * (v - mean);
        const double stddev = std::sqrt(var / static_cast<double>(iois.size()));
        out.grooveFactor = mean > 1.0 ? static_cast<float>(std::clamp(stddev / mean, 0.0, 1.0)) : 0.5f;
    }

    return out;
}

std::vector<SliceInfo> SliceDetector::createSlices(const float* left,
                                                   const float* right,
                                                   int64_t numSamples,
                                                   double sampleRate,
                                                   const SampleAnalysis& analysis,
                                                   const SliceDetectionConfig& config) const
{
    std::vector<SliceInfo> slices;
    if (numSamples <= 0 || !left)
        return slices;

    const double sr = sampleRate > 0.0 ? sampleRate : 44100.0;
    const int64_t minLen = std::max<int64_t>(256, static_cast<int64_t>((config.minSliceMs / 1000.0) * sr));
    const int64_t maxLen = std::max<int64_t>(minLen * 2, static_cast<int64_t>((config.maxSliceMs / 1000.0) * sr));

    std::vector<int64_t> markers;
    markers.push_back(0);

    for (int64_t t : analysis.transients)
    {
        if (t > minLen && t < numSamples - minLen)
            markers.push_back(t);
    }

    if (config.detectVocalPhrases)
    {
        for (const auto& phrase : analysis.vocalPhrases)
        {
            if (phrase.first > minLen && phrase.first < numSamples - minLen)
                markers.push_back(phrase.first);
            if (phrase.second > minLen && phrase.second < numSamples - minLen)
                markers.push_back(phrase.second);
        }
    }

    markers.push_back(numSamples);
    std::sort(markers.begin(), markers.end());

    // Deduplicate markers closer than minLen
    std::vector<int64_t> clean;
    clean.reserve(markers.size());
    for (int64_t m : markers)
    {
        if (clean.empty() || (m - clean.back()) >= minLen)
            clean.push_back(m);
    }
    if (clean.back() != numSamples)
        clean.back() = numSamples;

    // If very few markers were detected, divide evenly into musical slices (up to 16)
    if (clean.size() <= 3 && numSamples >= minLen * 4)
    {
        const int target = std::clamp(static_cast<int>(numSamples / (sr * 0.25)), 4, 16);
        clean.clear();
        for (int i = 0; i <= target; ++i)
            clean.push_back((static_cast<int64_t>(i) * numSamples) / target);
    }

    // Split overly long slices gently
    std::vector<int64_t> refined;
    refined.push_back(clean.front());
    for (size_t i = 1; i < clean.size(); ++i)
    {
        const int64_t segStart = refined.back();
        const int64_t segEnd = clean[i];
        const int64_t len = segEnd - segStart;
        if (len > maxLen)
        {
            const int parts = static_cast<int>((len + maxLen - 1) / maxLen);
            for (int p = 1; p < parts; ++p)
                refined.push_back(segStart + (len * p) / parts);
        }
        refined.push_back(segEnd);
    }

    // Clamp to maxSlices
    const int maxS = std::clamp(config.maxSlices, 1, kMaxSlices);
    if (static_cast<int>(refined.size()) - 1 > maxS)
    {
        std::vector<int64_t> decimated;
        decimated.reserve(static_cast<size_t>(maxS + 1));
        for (int i = 0; i <= maxS; ++i)
        {
            const size_t idx = (static_cast<size_t>(i) * (refined.size() - 1)) / static_cast<size_t>(maxS);
            decimated.push_back(refined[idx]);
        }
        refined.swap(decimated);
    }

    const float silenceAmp = std::pow(10.0f, config.silenceThresholdDb / 20.0f);

    slices.reserve(refined.size() - 1);
    for (size_t i = 0; i + 1 < refined.size(); ++i)
    {
        SliceInfo s;
        s.index = static_cast<int>(i);
        s.startSample = refined[i];
        s.endSample = refined[i + 1];

        const float rms = computeWindowRms(left, right, s.startSample, s.endSample);
        float peak = 0.0f;
        const int64_t stride = std::max<int64_t>(1, (s.endSample - s.startSample) / 512);
        for (int64_t k = s.startSample; k < s.endSample; k += stride)
            peak = std::max(peak, computeStereoPeak(left, right, k));

        s.peakLevel = std::clamp(peak, 0.0f, 1.0f);
        s.isSilent = (rms < silenceAmp * 1.1f);

        // Transient score favors high attack energy in the first 35ms of the slice
        const int64_t attackEnd = std::min(s.endSample, s.startSample + static_cast<int64_t>(sr * 0.035));
        const float attackRms = computeWindowRms(left, right, s.startSample, attackEnd);
        s.transientScore = std::clamp(attackRms * 2.5f + peak * 0.35f, 0.0f, 1.0f);
        if (s.isSilent)
            s.transientScore *= 0.05f;

        // Mark if overlapping any detected vocal phrase
        const int64_t mid = (s.startSample + s.endSample) / 2;
        for (const auto& phrase : analysis.vocalPhrases)
        {
            if (mid >= phrase.first && mid <= phrase.second)
            {
                s.isVocalPhrase = true;
                break;
            }
        }

        slices.push_back(std::move(s));
    }

    return slices;
}

int SliceDetector::addSliceAt(std::vector<SliceInfo>& slices,
                              int64_t samplePos,
                              int64_t totalSamples,
                              double /*sampleRate*/)
{
    if (slices.empty())
    {
        SliceInfo first;
        first.index = 0;
        first.startSample = 0;
        first.endSample = totalSamples;
        slices.push_back(first);
    }

    if (static_cast<int>(slices.size()) >= kMaxSlices)
        return -1;

    samplePos = std::clamp<int64_t>(samplePos, 256, std::max<int64_t>(256, totalSamples - 256));

    for (size_t i = 0; i < slices.size(); ++i)
    {
        if (samplePos > slices[i].startSample + 256 && samplePos < slices[i].endSample - 256)
        {
            SliceInfo second = slices[i];
            slices[i].endSample = samplePos;
            second.startSample = samplePos;
            second.locked = false;
            slices.insert(slices.begin() + static_cast<ptrdiff_t>(i + 1), second);
            reindexSlices(slices);
            return static_cast<int>(i + 1);
        }
    }
    return -1;
}

bool SliceDetector::removeSlice(std::vector<SliceInfo>& slices, int index)
{
    if (slices.size() <= 1 || index < 0 || index >= static_cast<int>(slices.size()))
        return false;

    const size_t idx = static_cast<size_t>(index);
    if (idx > 0)
        slices[idx - 1].endSample = slices[idx].endSample;
    else
        slices[1].startSample = slices[0].startSample;

    slices.erase(slices.begin() + static_cast<ptrdiff_t>(idx));
    reindexSlices(slices);
    return true;
}

void SliceDetector::moveSliceBoundary(std::vector<SliceInfo>& slices,
                                      int boundaryIndex,
                                      int64_t newSamplePos,
                                      int64_t /*totalSamples*/,
                                      int64_t minGapSamples)
{
    // boundaryIndex separates slices[boundaryIndex - 1] and slices[boundaryIndex]
    if (boundaryIndex <= 0 || boundaryIndex >= static_cast<int>(slices.size()))
        return;

    auto& leftSlice = slices[static_cast<size_t>(boundaryIndex - 1)];
    auto& rightSlice = slices[static_cast<size_t>(boundaryIndex)];

    const int64_t minPos = leftSlice.startSample + minGapSamples;
    const int64_t maxPos = rightSlice.endSample - minGapSamples;
    if (maxPos <= minPos)
        return;

    const int64_t clamped = std::clamp(newSamplePos, minPos, maxPos);
    leftSlice.endSample = clamped;
    rightSlice.startSample = clamped;
}

void SliceDetector::reindexSlices(std::vector<SliceInfo>& slices)
{
    for (size_t i = 0; i < slices.size(); ++i)
        slices[i].index = static_cast<int>(i);
}

} // namespace glitchwiz
