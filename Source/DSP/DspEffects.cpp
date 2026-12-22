#include "DSP/DspEffects.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace glitchwiz
{

namespace
{
constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 2.0f * kPi;

inline float clampf(float x, float lo, float hi) noexcept
{
    return std::max(lo, std::min(hi, x));
}

inline float lerpf(float a, float b, float t) noexcept
{
    return a + (b - a) * t;
}

// 1. State Variable Filter (LP / BP / HP)
class FilterEffect final : public EffectBase
{
public:
    EffectType getType() const noexcept override { return EffectType::Filter; }
    const char* getParam1Label() const noexcept override { return "Cutoff"; }
    const char* getParam2Label() const noexcept override { return "Reso"; }
    const char* getParam3Label() const noexcept override { return "Mode"; }

    void prepare(double sampleRate, int) override { sr_ = static_cast<float>(std::max(8000.0, sampleRate)); reset(); }
    void reset() noexcept override { ic1_[0] = ic1_[1] = ic2_[0] = ic2_[1] = 0.0f; }

    void process(float* L, float* R, int n, const EffectSlotParams& p, float gMix) noexcept override
    {
        const float wet = clampf(p.mix * gMix, 0.0f, 1.0f);
        if (wet <= 0.0001f) return;

        const float cutoff = 60.0f * std::pow(280.0f, clampf(p.param1, 0.0f, 1.0f));
        const float g = std::tan(kPi * std::min(cutoff, sr_ * 0.44f) / sr_);
        const float k = 2.0f - 1.85f * clampf(p.param2, 0.0f, 1.0f);
        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float a2 = g * a1;
        const float a3 = g * a2;
        const int mode = p.param3 < 0.33f ? 0 : (p.param3 < 0.66f ? 1 : 2); // LP, BP, HP

        for (int i = 0; i < n; ++i)
        {
            float* ch[2] = { &L[i], &R[i] };
            for (int c = 0; c < 2; ++c)
            {
                const float dry = *ch[c];
                const float v3 = dry - ic2_[c];
                const float v1 = a1 * ic1_[c] + a2 * v3;
                const float v2 = ic2_[c] + a2 * ic1_[c] + a3 * v3;
                ic1_[c] = 2.0f * v1 - ic1_[c];
                ic2_[c] = 2.0f * v2 - ic2_[c];
                float out = (mode == 0) ? v2 : ((mode == 1) ? v1 : (dry - k * v1 - v2));
                *ch[c] = lerpf(dry, clampf(out, -4.0f, 4.0f), wet);
            }
        }
    }

private:
    float sr_ = 44100.0f;
    float ic1_[2] {}, ic2_[2] {};
};

// 2. Stereo Ping-Pong Delay
class DelayEffect final : public EffectBase
{
public:
    EffectType getType() const noexcept override { return EffectType::Delay; }
    const char* getParam1Label() const noexcept override { return "Time"; }
    const char* getParam2Label() const noexcept override { return "Feedback"; }
    const char* getParam3Label() const noexcept override { return "Tone"; }

    void prepare(double sampleRate, int) override
    {
        sr_ = static_cast<float>(std::max(8000.0, sampleRate));
        const size_t maxBuf = static_cast<size_t>(sr_ * 2.0f) + 4;
        bufL_.assign(maxBuf, 0.0f);
        bufR_.assign(maxBuf, 0.0f);
        reset();
    }

    void reset() noexcept override
    {
        std::fill(bufL_.begin(), bufL_.end(), 0.0f);
        std::fill(bufR_.begin(), bufR_.end(), 0.0f);
        w_ = 0;
        lpL_ = lpR_ = 0.0f;
    }

    void process(float* L, float* R, int n, const EffectSlotParams& p, float gMix) noexcept override
    {
        const float wet = clampf(p.mix * gMix, 0.0f, 1.0f);
        if (wet <= 0.0001f || bufL_.empty()) return;

        const size_t sz = bufL_.size();
        const float delayMs = lerpf(30.0f, 850.0f, clampf(p.param1, 0.0f, 1.0f));
        const size_t dSampL = std::clamp<size_t>(static_cast<size_t>(delayMs * 0.001f * sr_), 1, sz - 2);
        const size_t dSampR = std::clamp<size_t>(static_cast<size_t>(delayMs * 0.001f * sr_ * 0.75f), 1, sz - 2);
        const float fb = clampf(p.param2, 0.0f, 0.90f);
        const float tone = lerpf(0.12f, 0.95f, clampf(p.param3, 0.0f, 1.0f));

        for (int i = 0; i < n; ++i)
        {
            const size_t rL = (w_ + sz - dSampL) % sz;
            const size_t rR = (w_ + sz - dSampR) % sz;
            const float dL = bufL_[rL];
            const float dR = bufR_[rR];
            lpL_ += tone * (dL - lpL_);
            lpR_ += tone * (dR - lpR_);
            bufL_[w_] = L[i] + lpR_ * fb;
            bufR_[w_] = R[i] + lpL_ * fb;
            w_ = (w_ + 1) % sz;
            L[i] = lerpf(L[i], lpL_, wet);
            R[i] = lerpf(R[i], lpR_, wet);
        }
    }

private:
    float sr_ = 44100.0f;
    std::vector<float> bufL_, bufR_;
    size_t w_ = 0;
    float lpL_ = 0.0f, lpR_ = 0.0f;
};

// 3. Stereo Hall Reverb (compact Freeverb-style Schroeder network)
class ReverbEffect final : public EffectBase
{
public:
    EffectType getType() const noexcept override { return EffectType::Reverb; }
    const char* getParam1Label() const noexcept override { return "Size"; }
    const char* getParam2Label() const noexcept override { return "Damp"; }
    const char* getParam3Label() const noexcept override { return "Width"; }

    void prepare(double sampleRate, int) override
    {
        const double scale = std::max(8000.0, sampleRate) / 44100.0;
        static constexpr int kCombLengths[4] = { 1116, 1356, 1491, 1617 };
        static constexpr int kApLengths[2] = { 225, 556 };

        for (int c = 0; c < 4; ++c)
        {
            const size_t lLen = static_cast<size_t>(kCombLengths[c] * scale) + 1;
            const size_t rLen = static_cast<size_t>((kCombLengths[c] + 23) * scale) + 1;
            combL_[c].assign(lLen, 0.0f);
            combR_[c].assign(rLen, 0.0f);
            combIdxL_[c] = combIdxR_[c] = 0;
            combStateL_[c] = combStateR_[c] = 0.0f;
        }
        for (int a = 0; a < 2; ++a)
        {
            const size_t lLen = static_cast<size_t>(kApLengths[a] * scale) + 1;
            const size_t rLen = static_cast<size_t>((kApLengths[a] + 19) * scale) + 1;
            apL_[a].assign(lLen, 0.0f);
            apR_[a].assign(rLen, 0.0f);
            apIdxL_[a] = apIdxR_[a] = 0;
        }
    }

    void reset() noexcept override
    {
        for (int c = 0; c < 4; ++c)
        {
            std::fill(combL_[c].begin(), combL_[c].end(), 0.0f);
            std::fill(combR_[c].begin(), combR_[c].end(), 0.0f);
            combStateL_[c] = combStateR_[c] = 0.0f;
        }
        for (int a = 0; a < 2; ++a)
        {
            std::fill(apL_[a].begin(), apL_[a].end(), 0.0f);
            std::fill(apR_[a].begin(), apR_[a].end(), 0.0f);
        }
    }

    void process(float* L, float* R, int n, const EffectSlotParams& p, float gMix) noexcept override
    {
        const float wet = clampf(p.mix * gMix, 0.0f, 1.0f);
        if (wet <= 0.0001f || combL_[0].empty()) return;

        const float feedback = lerpf(0.45f, 0.90f, clampf(p.param1, 0.0f, 1.0f));
        const float damp = lerpf(0.1f, 0.7f, clampf(p.param2, 0.0f, 1.0f));
        const float width = clampf(p.param3, 0.0f, 1.0f);

        for (int i = 0; i < n; ++i)
        {
            const float in = (L[i] + R[i]) * 0.25f;
            float outL = 0.0f, outR = 0.0f;
            for (int c = 0; c < 4; ++c)
            {
                float yL = combL_[c][combIdxL_[c]];
                combStateL_[c] = yL * (1.0f - damp) + combStateL_[c] * damp;
                combL_[c][combIdxL_[c]] = in + combStateL_[c] * feedback;
                combIdxL_[c] = (combIdxL_[c] + 1) % combL_[c].size();
                outL += yL;

                float yR = combR_[c][combIdxR_[c]];
                combStateR_[c] = yR * (1.0f - damp) + combStateR_[c] * damp;
                combR_[c][combIdxR_[c]] = in + combStateR_[c] * feedback;
                combIdxR_[c] = (combIdxR_[c] + 1) % combR_[c].size();
                outR += yR;
            }
            for (int a = 0; a < 2; ++a)
            {
                const float bufL = apL_[a][apIdxL_[a]];
                apL_[a][apIdxL_[a]] = outL + bufL * 0.5f;
                outL = bufL - outL;
                apIdxL_[a] = (apIdxL_[a] + 1) % apL_[a].size();

                const float bufR = apR_[a][apIdxR_[a]];
                apR_[a][apIdxR_[a]] = outR + bufR * 0.5f;
                outR = bufR - outR;
                apIdxR_[a] = (apIdxR_[a] + 1) % apR_[a].size();
            }

            const float w1 = 0.5f * (1.0f + width);
            const float w2 = 0.5f * (1.0f - width);
            const float mixL = outL * w1 + outR * w2;
            const float mixR = outR * w1 + outL * w2;
            L[i] = lerpf(L[i], mixL * 0.7f, wet);
            R[i] = lerpf(R[i], mixR * 0.7f, wet);
        }
    }

private:
    std::array<std::vector<float>, 4> combL_, combR_;
    std::array<size_t, 4> combIdxL_ {}, combIdxR_ {};
    std::array<float, 4> combStateL_ {}, combStateR_ {};
    std::array<std::vector<float>, 2> apL_, apR_;
    std::array<size_t, 2> apIdxL_ {}, apIdxR_ {};
};

// 4. Dynamics Compressor
class CompressorEffect final : public EffectBase
{
public:
    EffectType getType() const noexcept override { return EffectType::Compressor; }
    const char* getParam1Label() const noexcept override { return "Thresh"; }
    const char* getParam2Label() const noexcept override { return "Ratio"; }
    const char* getParam3Label() const noexcept override { return "Makeup"; }

    void prepare(double sampleRate, int) override { sr_ = static_cast<float>(std::max(8000.0, sampleRate)); reset(); }
    void reset() noexcept override { env_ = 0.0f; }

    void process(float* L, float* R, int n, const EffectSlotParams& p, float gMix) noexcept override
    {
        const float wet = clampf(p.mix * gMix, 0.0f, 1.0f);
        if (wet <= 0.0001f) return;

        const float threshDb = lerpf(-36.0f, 0.0f, clampf(p.param1, 0.0f, 1.0f));
        const float ratio = lerpf(1.5f, 12.0f, clampf(p.param2, 0.0f, 1.0f));
        const float makeup = std::pow(10.0f, lerpf(0.0f, 12.0f, clampf(p.param3, 0.0f, 1.0f)) / 20.0f);
        const float att = std::exp(-1.0f / (0.008f * sr_));
        const float rel = std::exp(-1.0f / (0.120f * sr_));

        for (int i = 0; i < n; ++i)
        {
            const float level = std::max(std::abs(L[i]), std::abs(R[i]));
            env_ = level > env_ ? (att * env_ + (1.0f - att) * level) : (rel * env_ + (1.0f - rel) * level);
            const float db = 20.0f * std::log10(std::max(env_, 1e-6f));
            float gainDb = 0.0f;
            if (db > threshDb)
                gainDb = (threshDb + (db - threshDb) / ratio) - db;
            const float g = std::pow(10.0f, gainDb / 20.0f) * makeup;
            L[i] = lerpf(L[i], L[i] * g, wet);
            R[i] = lerpf(R[i], R[i] * g, wet);
        }
    }

private:
    float sr_ = 44100.0f;
    float env_ = 0.0f;
};

// 5. Wave-Shaping Distortion
class DistortionEffect final : public EffectBase
{
public:
    EffectType getType() const noexcept override { return EffectType::Distortion; }
    const char* getParam1Label() const noexcept override { return "Drive"; }
    const char* getParam2Label() const noexcept override { return "Tone"; }
    const char* getParam3Label() const noexcept override { return "Bias"; }

    void prepare(double sampleRate, int) override { sr_ = static_cast<float>(std::max(8000.0, sampleRate)); reset(); }
    void reset() noexcept override { lpL_ = lpR_ = 0.0f; }

    void process(float* L, float* R, int n, const EffectSlotParams& p, float gMix) noexcept override
    {
        const float wet = clampf(p.mix * gMix, 0.0f, 1.0f);
        if (wet <= 0.0001f) return;

        const float drive = 1.0f + clampf(p.param1, 0.0f, 1.0f) * 18.0f;
        const float tone = lerpf(0.08f, 0.98f, clampf(p.param2, 0.0f, 1.0f));
        const float bias = (clampf(p.param3, 0.0f, 1.0f) - 0.5f) * 0.6f;

        for (int i = 0; i < n; ++i)
        {
            const float dL = std::tanh((L[i] + bias) * drive) - std::tanh(bias * drive);
            const float dR = std::tanh((R[i] + bias) * drive) - std::tanh(bias * drive);
            lpL_ += tone * (dL - lpL_);
            lpR_ += tone * (dR - lpR_);
            L[i] = lerpf(L[i], lpL_, wet);
            R[i] = lerpf(R[i], lpR_, wet);
        }
    }

private:
    float sr_ = 44100.0f;
    float lpL_ = 0.0f, lpR_ = 0.0f;
};

// 6. Bitcrusher (Bit depth + sample rate reduction)
class BitcrusherEffect final : public EffectBase
{
public:
    EffectType getType() const noexcept override { return EffectType::Bitcrusher; }
    const char* getParam1Label() const noexcept override { return "Bits"; }
    const char* getParam2Label() const noexcept override { return "Downsamp"; }
    const char* getParam3Label() const noexcept override { return "Drive"; }

    void prepare(double, int) override { reset(); }
    void reset() noexcept override { holdL_ = holdR_ = 0.0f; counter_ = 0; }

    void process(float* L, float* R, int n, const EffectSlotParams& p, float gMix) noexcept override
    {
        const float wet = clampf(p.mix * gMix, 0.0f, 1.0f);
        if (wet <= 0.0001f) return;

        const float bits = lerpf(16.0f, 2.0f, clampf(p.param1, 0.0f, 1.0f));
        const float levels = std::pow(2.0f, bits - 1.0f);
        const int ds = 1 + static_cast<int>(clampf(p.param2, 0.0f, 1.0f) * 28.0f);
        const float pre = 1.0f + clampf(p.param3, 0.0f, 1.0f) * 2.5f;

        for (int i = 0; i < n; ++i)
        {
            if (counter_ == 0)
            {
                holdL_ = std::round(clampf(L[i] * pre, -1.0f, 1.0f) * levels) / levels;
                holdR_ = std::round(clampf(R[i] * pre, -1.0f, 1.0f) * levels) / levels;
            }
            counter_ = (counter_ + 1) % ds;
            L[i] = lerpf(L[i], holdL_, wet);
            R[i] = lerpf(R[i], holdR_, wet);
        }
    }

private:
    float holdL_ = 0.0f, holdR_ = 0.0f;
    int counter_ = 0;
};

// 7. Stereo Chorus
class ChorusEffect final : public EffectBase
{
public:
    EffectType getType() const noexcept override { return EffectType::Chorus; }
    const char* getParam1Label() const noexcept override { return "Rate"; }
    const char* getParam2Label() const noexcept override { return "Depth"; }
    const char* getParam3Label() const noexcept override { return "Spread"; }

    void prepare(double sampleRate, int) override
    {
        sr_ = static_cast<float>(std::max(8000.0, sampleRate));
        const size_t sz = static_cast<size_t>(sr_ * 0.08f) + 8;
        bufL_.assign(sz, 0.0f);
        bufR_.assign(sz, 0.0f);
        reset();
    }

    void reset() noexcept override
    {
        std::fill(bufL_.begin(), bufL_.end(), 0.0f);
        std::fill(bufR_.begin(), bufR_.end(), 0.0f);
        w_ = 0;
        phase_ = 0.0f;
    }

    void process(float* L, float* R, int n, const EffectSlotParams& p, float gMix) noexcept override
    {
        const float wet = clampf(p.mix * gMix, 0.0f, 1.0f);
        if (wet <= 0.0001f || bufL_.empty()) return;

        const size_t sz = bufL_.size();
        const float rate = lerpf(0.15f, 4.5f, clampf(p.param1, 0.0f, 1.0f));
        const float depthMs = lerpf(1.0f, 14.0f, clampf(p.param2, 0.0f, 1.0f));
        const float spread = clampf(p.param3, 0.0f, 1.0f) * kPi;
        const float inc = kTwoPi * rate / sr_;

        for (int i = 0; i < n; ++i)
        {
            bufL_[w_] = L[i];
            bufR_[w_] = R[i];
            const float dL = (18.0f + std::sin(phase_) * depthMs) * 0.001f * sr_;
            const float dR = (18.0f + std::sin(phase_ + spread) * depthMs) * 0.001f * sr_;
            const auto readInterp = [&](const std::vector<float>& b, float d) {
                float pos = static_cast<float>(w_) - clampf(d, 1.0f, static_cast<float>(sz - 2));
                while (pos < 0.0f) pos += static_cast<float>(sz);
                const size_t i0 = static_cast<size_t>(pos) % sz;
                const size_t i1 = (i0 + 1) % sz;
                return lerpf(b[i0], b[i1], pos - std::floor(pos));
            };
            L[i] = lerpf(L[i], readInterp(bufL_, dL), wet);
            R[i] = lerpf(R[i], readInterp(bufR_, dR), wet);
            w_ = (w_ + 1) % sz;
            phase_ += inc;
            if (phase_ >= kTwoPi) phase_ -= kTwoPi;
        }
    }

private:
    float sr_ = 44100.0f;
    std::vector<float> bufL_, bufR_;
    size_t w_ = 0;
    float phase_ = 0.0f;
};

// 8. 4-Stage Stereo Phaser
class PhaserEffect final : public EffectBase
{
public:
    EffectType getType() const noexcept override { return EffectType::Phaser; }
    const char* getParam1Label() const noexcept override { return "Rate"; }
    const char* getParam2Label() const noexcept override { return "Depth"; }
    const char* getParam3Label() const noexcept override { return "Feedback"; }

    void prepare(double sampleRate, int) override { sr_ = static_cast<float>(std::max(8000.0, sampleRate)); reset(); }
    void reset() noexcept override { zL_.fill(0.0f); zR_.fill(0.0f); fbL_ = fbR_ = phase_ = 0.0f; }

    void process(float* L, float* R, int n, const EffectSlotParams& p, float gMix) noexcept override
    {
        const float wet = clampf(p.mix * gMix, 0.0f, 1.0f);
        if (wet <= 0.0001f) return;

        const float rate = lerpf(0.08f, 3.8f, clampf(p.param1, 0.0f, 1.0f));
        const float depth = clampf(p.param2, 0.0f, 1.0f);
        const float fb = clampf(p.param3, 0.0f, 0.85f);
        const float inc = kTwoPi * rate / sr_;

        for (int i = 0; i < n; ++i)
        {
            const float lfoL = 0.5f + 0.5f * std::sin(phase_);
            const float lfoR = 0.5f + 0.5f * std::sin(phase_ + 1.1f);
            const float fL = lerpf(220.0f, 2800.0f, lfoL * depth);
            const float fR = lerpf(220.0f, 2800.0f, lfoR * depth);
            const float aL = (1.0f - std::tan(kPi * std::min(fL, sr_ * 0.4f) / sr_)) / (1.0f + std::tan(kPi * std::min(fL, sr_ * 0.4f) / sr_));
            const float aR = (1.0f - std::tan(kPi * std::min(fR, sr_ * 0.4f) / sr_)) / (1.0f + std::tan(kPi * std::min(fR, sr_ * 0.4f) / sr_));

            float xL = L[i] + fbL_ * fb;
            float xR = R[i] + fbR_ * fb;
            for (int s = 0; s < 4; ++s)
            {
                const float yL = aL * xL + zL_[s];
                zL_[s] = xL - aL * yL;
                xL = yL;
                const float yR = aR * xR + zR_[s];
                zR_[s] = xR - aR * yR;
                xR = yR;
            }
            fbL_ = clampf(xL, -2.0f, 2.0f);
            fbR_ = clampf(xR, -2.0f, 2.0f);
            L[i] = lerpf(L[i], 0.5f * (L[i] + fbL_), wet);
            R[i] = lerpf(R[i], 0.5f * (R[i] + fbR_), wet);

            phase_ += inc;
            if (phase_ >= kTwoPi) phase_ -= kTwoPi;
        }
    }

private:
    float sr_ = 44100.0f;
    std::array<float, 4> zL_ {}, zR_ {};
    float fbL_ = 0.0f, fbR_ = 0.0f, phase_ = 0.0f;
};

// 9. Stereo Flanger
class FlangerEffect final : public EffectBase
{
public:
    EffectType getType() const noexcept override { return EffectType::Flanger; }
    const char* getParam1Label() const noexcept override { return "Rate"; }
    const char* getParam2Label() const noexcept override { return "Depth"; }
    const char* getParam3Label() const noexcept override { return "Feedback"; }

    void prepare(double sampleRate, int) override
    {
        sr_ = static_cast<float>(std::max(8000.0, sampleRate));
        const size_t sz = static_cast<size_t>(sr_ * 0.025f) + 8;
        bufL_.assign(sz, 0.0f);
        bufR_.assign(sz, 0.0f);
        reset();
    }

    void reset() noexcept override
    {
        std::fill(bufL_.begin(), bufL_.end(), 0.0f);
        std::fill(bufR_.begin(), bufR_.end(), 0.0f);
        w_ = 0; phase_ = 0.0f;
    }

    void process(float* L, float* R, int n, const EffectSlotParams& p, float gMix) noexcept override
    {
        const float wet = clampf(p.mix * gMix, 0.0f, 1.0f);
        if (wet <= 0.0001f || bufL_.empty()) return;

        const size_t sz = bufL_.size();
        const float rate = lerpf(0.08f, 3.0f, clampf(p.param1, 0.0f, 1.0f));
        const float depth = lerpf(0.5f, 6.0f, clampf(p.param2, 0.0f, 1.0f));
        const float fb = clampf(p.param3, 0.0f, 0.85f);
        const float inc = kTwoPi * rate / sr_;

        for (int i = 0; i < n; ++i)
        {
            const float dL = (1.5f + (0.5f + 0.5f * std::sin(phase_)) * depth) * 0.001f * sr_;
            const float dR = (1.5f + (0.5f + 0.5f * std::sin(phase_ + 0.9f)) * depth) * 0.001f * sr_;
            const auto rd = [&](const std::vector<float>& b, float d) {
                float pos = static_cast<float>(w_) - clampf(d, 1.0f, static_cast<float>(sz - 2));
                while (pos < 0.0f) pos += static_cast<float>(sz);
                const size_t i0 = static_cast<size_t>(pos) % sz;
                return lerpf(b[i0], b[(i0 + 1) % sz], pos - std::floor(pos));
            };
            const float yL = rd(bufL_, dL);
            const float yR = rd(bufR_, dR);
            bufL_[w_] = clampf(L[i] + yL * fb, -2.0f, 2.0f);
            bufR_[w_] = clampf(R[i] + yR * fb, -2.0f, 2.0f);
            L[i] = lerpf(L[i], 0.6f * (L[i] + yL), wet);
            R[i] = lerpf(R[i], 0.6f * (R[i] + yR), wet);
            w_ = (w_ + 1) % sz;
            phase_ += inc;
            if (phase_ >= kTwoPi) phase_ -= kTwoPi;
        }
    }

private:
    float sr_ = 44100.0f;
    std::vector<float> bufL_, bufR_;
    size_t w_ = 0;
    float phase_ = 0.0f;
};

// 10. Frequency Shifter (Hilbert-style quadrature modulation)
class FrequencyShifterEffect final : public EffectBase
{
public:
    EffectType getType() const noexcept override { return EffectType::FrequencyShifter; }
    const char* getParam1Label() const noexcept override { return "Shift Hz"; }
    const char* getParam2Label() const noexcept override { return "Stereo"; }
    const char* getParam3Label() const noexcept override { return "Mix Side"; }

    void prepare(double sampleRate, int) override { sr_ = static_cast<float>(std::max(8000.0, sampleRate)); reset(); }
    void reset() noexcept override { s1L_ = s2L_ = s1R_ = s2R_ = phase_ = 0.0f; }

    void process(float* L, float* R, int n, const EffectSlotParams& p, float gMix) noexcept override
    {
        const float wet = clampf(p.mix * gMix, 0.0f, 1.0f);
        if (wet <= 0.0001f) return;

        const float shiftHz = lerpf(-600.0f, 600.0f, clampf(p.param1, 0.0f, 1.0f));
        const float stereo = clampf(p.param2, 0.0f, 1.0f) * 1.2f;
        const float inc = kTwoPi * shiftHz / sr_;
        const float side = (p.param3 > 0.5f) ? -1.0f : 1.0f;

        // Unconditionally stable 1st-order allpass quadrature approximation (|a| < 1)
        constexpr float a2 = 0.856171f;

        for (int i = 0; i < n; ++i)
        {
            const float cL = std::cos(phase_), sL = std::sin(phase_);
            const float cR = std::cos(phase_ + stereo), sR = std::sin(phase_ + stereo);

            // Exact 1st-order allpass y[n] = a * (x[n] - y[n-1]) + x[n-1], pole at z = -a
            const float hL = a2 * (L[i] - s2L_) + s1L_;
            s1L_ = L[i];
            s2L_ = hL;

            const float hR = a2 * (R[i] - s2R_) + s1R_;
            s1R_ = R[i];
            s2R_ = hR;

            const float shL = clampf(L[i] * cL + side * hL * sL, -2.0f, 2.0f);
            const float shR = clampf(R[i] * cR + side * hR * sR, -2.0f, 2.0f);
            L[i] = lerpf(L[i], shL, wet);
            R[i] = lerpf(R[i], shR, wet);
            phase_ += inc;
            if (phase_ > kTwoPi) phase_ -= kTwoPi;
            if (phase_ < -kTwoPi) phase_ += kTwoPi;
        }
    }

private:
    float sr_ = 44100.0f;
    float s1L_ = 0.0f, s2L_ = 0.0f, s1R_ = 0.0f, s2R_ = 0.0f, phase_ = 0.0f;
};

// 11. Ring Modulator
class RingModulatorEffect final : public EffectBase
{
public:
    EffectType getType() const noexcept override { return EffectType::RingModulator; }
    const char* getParam1Label() const noexcept override { return "Freq"; }
    const char* getParam2Label() const noexcept override { return "Stereo"; }
    const char* getParam3Label() const noexcept override { return "Shape"; }

    void prepare(double sampleRate, int) override { sr_ = static_cast<float>(std::max(8000.0, sampleRate)); reset(); }
    void reset() noexcept override { phase_ = 0.0f; }

    void process(float* L, float* R, int n, const EffectSlotParams& p, float gMix) noexcept override
    {
        const float wet = clampf(p.mix * gMix, 0.0f, 1.0f);
        if (wet <= 0.0001f) return;

        const float freq = 35.0f * std::pow(45.0f, clampf(p.param1, 0.0f, 1.0f));
        const float inc = kTwoPi * freq / sr_;
        const float spread = clampf(p.param2, 0.0f, 1.0f) * (kPi * 0.5f);
        const float shape = clampf(p.param3, 0.0f, 1.0f);

        for (int i = 0; i < n; ++i)
        {
            float mL = std::sin(phase_);
            float mR = std::sin(phase_ + spread);
            mL = lerpf(mL, std::tanh(mL * 3.5f), shape);
            mR = lerpf(mR, std::tanh(mR * 3.5f), shape);
            L[i] = lerpf(L[i], L[i] * mL, wet);
            R[i] = lerpf(R[i], R[i] * mR, wet);
            phase_ += inc;
            if (phase_ >= kTwoPi) phase_ -= kTwoPi;
        }
    }

private:
    float sr_ = 44100.0f;
    float phase_ = 0.0f;
};

// 12. LoFi (Warm tone shaping + wobble + soft grit)
class LoFiEffect final : public EffectBase
{
public:
    EffectType getType() const noexcept override { return EffectType::LoFi; }
    const char* getParam1Label() const noexcept override { return "Age"; }
    const char* getParam2Label() const noexcept override { return "Wobble"; }
    const char* getParam3Label() const noexcept override { return "Grit"; }

    void prepare(double sampleRate, int) override
    {
        sr_ = static_cast<float>(std::max(8000.0, sampleRate));
        bufL_.assign(static_cast<size_t>(sr_ * 0.05f) + 8, 0.0f);
        bufR_.assign(static_cast<size_t>(sr_ * 0.05f) + 8, 0.0f);
        reset();
    }

    void reset() noexcept override
    {
        std::fill(bufL_.begin(), bufL_.end(), 0.0f);
        std::fill(bufR_.begin(), bufR_.end(), 0.0f);
        w_ = 0; phase_ = 0.0f; lpL_ = lpR_ = hpL_ = hpR_ = 0.0f;
    }

    void process(float* L, float* R, int n, const EffectSlotParams& p, float gMix) noexcept override
    {
        const float wet = clampf(p.mix * gMix, 0.0f, 1.0f);
        if (wet <= 0.0001f || bufL_.empty()) return;

        const size_t sz = bufL_.size();
        const float age = clampf(p.param1, 0.0f, 1.0f);
        const float lpAlpha = lerpf(0.85f, 0.14f, age);
        const float wobble = clampf(p.param2, 0.0f, 1.0f) * 3.5f;
        const float grit = 1.0f + clampf(p.param3, 0.0f, 1.0f) * 3.5f;
        const float inc = kTwoPi * lerpf(0.6f, 2.2f, age) / sr_;

        for (int i = 0; i < n; ++i)
        {
            bufL_[w_] = L[i];
            bufR_[w_] = R[i];
            const float d = (8.0f + std::sin(phase_) * wobble) * 0.001f * sr_;
            float pos = static_cast<float>(w_) - clampf(d, 1.0f, static_cast<float>(sz - 2));
            while (pos < 0.0f) pos += static_cast<float>(sz);
            const size_t i0 = static_cast<size_t>(pos) % sz;
            const float frac = pos - std::floor(pos);
            float xL = lerpf(bufL_[i0], bufL_[(i0 + 1) % sz], frac);
            float xR = lerpf(bufR_[i0], bufR_[(i0 + 1) % sz], frac);

            xL = std::tanh(xL * grit);
            xR = std::tanh(xR * grit);
            lpL_ += lpAlpha * (xL - lpL_);
            lpR_ += lpAlpha * (xR - lpR_);
            hpL_ += 0.025f * (lpL_ - hpL_);
            hpR_ += 0.025f * (lpR_ - hpR_);
            L[i] = lerpf(L[i], lpL_ - hpL_ * 0.6f, wet);
            R[i] = lerpf(R[i], lpR_ - hpR_ * 0.6f, wet);
            w_ = (w_ + 1) % sz;
            phase_ += inc;
            if (phase_ >= kTwoPi) phase_ -= kTwoPi;
        }
    }

private:
    float sr_ = 44100.0f;
    std::vector<float> bufL_, bufR_;
    size_t w_ = 0;
    float phase_ = 0.0f, lpL_ = 0.0f, lpR_ = 0.0f, hpL_ = 0.0f, hpR_ = 0.0f;
};

// 13. Tape Saturation
class TapeSaturationEffect final : public EffectBase
{
public:
    EffectType getType() const noexcept override { return EffectType::TapeSaturation; }
    const char* getParam1Label() const noexcept override { return "Drive"; }
    const char* getParam2Label() const noexcept override { return "Warmth"; }
    const char* getParam3Label() const noexcept override { return "Output"; }

    void prepare(double, int) override { reset(); }
    void reset() noexcept override { lpL_ = lpR_ = 0.0f; }

    void process(float* L, float* R, int n, const EffectSlotParams& p, float gMix) noexcept override
    {
        const float wet = clampf(p.mix * gMix, 0.0f, 1.0f);
        if (wet <= 0.0001f) return;

        const float drive = lerpf(1.0f, 6.0f, clampf(p.param1, 0.0f, 1.0f));
        const float warmth = lerpf(0.85f, 0.25f, clampf(p.param2, 0.0f, 1.0f));
        const float outGain = lerpf(0.5f, 1.4f, clampf(p.param3, 0.0f, 1.0f));

        for (int i = 0; i < n; ++i)
        {
            const float sL = std::tanh(L[i] * drive + 0.06f * L[i] * L[i]) * outGain;
            const float sR = std::tanh(R[i] * drive + 0.06f * R[i] * R[i]) * outGain;
            lpL_ += warmth * (sL - lpL_);
            lpR_ += warmth * (sR - lpR_);
            L[i] = lerpf(L[i], lpL_, wet);
            R[i] = lerpf(R[i], lpR_, wet);
        }
    }

private:
    float lpL_ = 0.0f, lpR_ = 0.0f;
};

// 14. Vinyl Noise (Warm surface hiss + subtle crackle/pops)
class VinylNoiseEffect final : public EffectBase
{
public:
    EffectType getType() const noexcept override { return EffectType::VinylNoise; }
    const char* getParam1Label() const noexcept override { return "Hiss"; }
    const char* getParam2Label() const noexcept override { return "Crackle"; }
    const char* getParam3Label() const noexcept override { return "Dust"; }

    void prepare(double, int) override { reset(); }
    void reset() noexcept override { lp_ = 0.0f; rng_ = 0x12345678u; }

    void process(float* L, float* R, int n, const EffectSlotParams& p, float gMix) noexcept override
    {
        const float wet = clampf(p.mix * gMix, 0.0f, 1.0f);
        if (wet <= 0.0001f) return;

        const float hiss = clampf(p.param1, 0.0f, 1.0f) * 0.018f;
        const float crackle = clampf(p.param2, 0.0f, 1.0f);
        const float dust = clampf(p.param3, 0.0f, 1.0f);

        for (int i = 0; i < n; ++i)
        {
            rng_ = rng_ * 1664525u + 1013904223u;
            const float white = (static_cast<float>(rng_ & 0xFFFFu) / 32768.0f) - 1.0f;
            lp_ += 0.15f * (white - lp_);
            float pop = 0.0f;
            if ((rng_ & 0x1FFF) < static_cast<uint32_t>(1 + crackle * 14.0f))
                pop = white * (0.04f + dust * 0.12f);
            const float nSig = (lp_ * hiss + pop) * wet;
            L[i] += nSig;
            R[i] += nSig * 0.92f;
        }
    }

private:
    float lp_ = 0.0f;
    uint32_t rng_ = 0x12345678u;
};

// 15. Stereo Width (Mid-Side processor)
class StereoWidthEffect final : public EffectBase
{
public:
    EffectType getType() const noexcept override { return EffectType::StereoWidth; }
    const char* getParam1Label() const noexcept override { return "Width"; }
    const char* getParam2Label() const noexcept override { return "Balance"; }
    const char* getParam3Label() const noexcept override { return "Mono Bass"; }

    void prepare(double sampleRate, int) override { sr_ = static_cast<float>(std::max(8000.0, sampleRate)); reset(); }
    void reset() noexcept override { lpSide_ = 0.0f; }

    void process(float* L, float* R, int n, const EffectSlotParams& p, float gMix) noexcept override
    {
        const float wet = clampf(p.mix * gMix, 0.0f, 1.0f);
        if (wet <= 0.0001f) return;

        const float width = clampf(p.param1, 0.0f, 1.0f) * 2.0f;
        const float pan = (clampf(p.param2, 0.0f, 1.0f) - 0.5f) * 2.0f;
        const float monoAlpha = lerpf(0.0f, 0.05f, clampf(p.param3, 0.0f, 1.0f));
        const float gL = std::min(1.0f, 1.0f - pan);
        const float gR = std::min(1.0f, 1.0f + pan);

        for (int i = 0; i < n; ++i)
        {
            const float mid = 0.5f * (L[i] + R[i]);
            float side = 0.5f * (L[i] - R[i]) * width;
            if (monoAlpha > 0.0001f)
            {
                lpSide_ += monoAlpha * (side - lpSide_);
                side -= lpSide_;
            }
            const float outL = (mid + side) * gL;
            const float outR = (mid - side) * gR;
            L[i] = lerpf(L[i], outL, wet);
            R[i] = lerpf(R[i], outR, wet);
        }
    }

private:
    float sr_ = 44100.0f;
    float lpSide_ = 0.0f;
};

// 16. Brickwall Limiter
class LimiterEffect final : public EffectBase
{
public:
    EffectType getType() const noexcept override { return EffectType::Limiter; }
    const char* getParam1Label() const noexcept override { return "Ceiling"; }
    const char* getParam2Label() const noexcept override { return "Gain"; }
    const char* getParam3Label() const noexcept override { return "Release"; }

    void prepare(double sampleRate, int) override { sr_ = static_cast<float>(std::max(8000.0, sampleRate)); reset(); }
    void reset() noexcept override { gain_ = 1.0f; }

    void process(float* L, float* R, int n, const EffectSlotParams& p, float gMix) noexcept override
    {
        const float wet = clampf(p.mix * gMix, 0.0f, 1.0f);
        if (wet <= 0.0001f) return;

        const float ceilLin = std::pow(10.0f, lerpf(-12.0f, -0.1f, clampf(p.param1, 0.0f, 1.0f)) / 20.0f);
        const float drive = std::pow(10.0f, lerpf(0.0f, 12.0f, clampf(p.param2, 0.0f, 1.0f)) / 20.0f);
        const float rel = std::exp(-1.0f / (lerpf(0.02f, 0.35f, clampf(p.param3, 0.0f, 1.0f)) * sr_));

        for (int i = 0; i < n; ++i)
        {
            const float xL = L[i] * drive;
            const float xR = R[i] * drive;
            const float pk = std::max(std::abs(xL), std::abs(xR));
            const float target = pk > ceilLin ? (ceilLin / std::max(pk, 1e-6f)) : 1.0f;
            gain_ = target < gain_ ? target : (rel * gain_ + (1.0f - rel) * target);
            L[i] = lerpf(L[i], xL * gain_, wet);
            R[i] = lerpf(R[i], xR * gain_, wet);
        }
    }

private:
    float sr_ = 44100.0f;
    float gain_ = 1.0f;
};

} // namespace

std::unique_ptr<EffectBase> createEffect(EffectType type)
{
    switch (type)
    {
        case EffectType::Filter:           return std::make_unique<FilterEffect>();
        case EffectType::Delay:            return std::make_unique<DelayEffect>();
        case EffectType::Reverb:           return std::make_unique<ReverbEffect>();
        case EffectType::Compressor:       return std::make_unique<CompressorEffect>();
        case EffectType::Distortion:       return std::make_unique<DistortionEffect>();
        case EffectType::Bitcrusher:       return std::make_unique<BitcrusherEffect>();
        case EffectType::Chorus:           return std::make_unique<ChorusEffect>();
        case EffectType::Phaser:           return std::make_unique<PhaserEffect>();
        case EffectType::Flanger:          return std::make_unique<FlangerEffect>();
        case EffectType::FrequencyShifter: return std::make_unique<FrequencyShifterEffect>();
        case EffectType::RingModulator:    return std::make_unique<RingModulatorEffect>();
        case EffectType::LoFi:             return std::make_unique<LoFiEffect>();
        case EffectType::TapeSaturation:   return std::make_unique<TapeSaturationEffect>();
        case EffectType::VinylNoise:       return std::make_unique<VinylNoiseEffect>();
        case EffectType::StereoWidth:      return std::make_unique<StereoWidthEffect>();
        case EffectType::Limiter:          return std::make_unique<LimiterEffect>();
        default:                           return std::make_unique<FilterEffect>();
    }
}

} // namespace glitchwiz
