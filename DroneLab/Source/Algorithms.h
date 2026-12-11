#pragma once

#include "Algorithm.h"
#include <vector>
#include <algorithm>

namespace vhx
{
    //==========================================================================
    // 1) Detune Bank: 6 detuned voices, scan = sine -> tri -> saw -> pulse,
    //    seed = detune/pan pattern, fuse = collapses the spread, morph = stereo width,
    //    crossMod = FM from neighbouring voice, random = slow pitch drift.
    class DetuneBank : public Algorithm
    {
    public:
        const char* getName() const override { return "Detune Bank"; }

        void reset() override
        {
            for (int i = 0; i < N; ++i) { phase[i] = (float) i / (float) N; drift[i] = 0.0f; driftTarget[i] = 0.0f; prevOut[i] = 0.0f; }
            lastSeed = -1.0f;
            driftCounter = 0;
        }

        void process(const float*, const float*, float* outL, float* outR, int n, const AlgoParams& p) override
        {
            if (p.seed != lastSeed)
            {
                lastSeed = p.seed;
                const uint32_t s = util::seedToInt(p.seed);
                for (int i = 0; i < N; ++i)
                {
                    offs[i] = util::hash01(s * 31u + (uint32_t) i * 7u + 1u) * 2.0f - 1.0f;
                    pan[i]  = util::hash01(s * 57u + (uint32_t) i * 13u + 5u) * 2.0f - 1.0f;
                }
            }

            const float spreadCents = p.detune * 60.0f * (1.0f - p.fuse);
            const float scanPos = p.scan * 3.0f;
            const int s0 = std::min((int) scanPos, 2);
            const float sf = scanPos - (float) s0;
            const float fmAmt = p.crossMod * 0.5f;

            for (int k = 0; k < n; ++k)
            {
                if (--driftCounter <= 0)
                {
                    driftCounter = std::max(1, (int) (sr * 0.05f));
                    for (int i = 0; i < N; ++i)
                        driftTarget[i] = (util::rand01(rng) * 2.0f - 1.0f) * p.random;
                }

                float l = 0.0f, r = 0.0f;

                for (int i = 0; i < N; ++i)
                {
                    drift[i] += (driftTarget[i] - drift[i]) * 0.0005f;

                    const float cents = offs[i] * spreadCents + drift[i] * 20.0f;
                    const float f = p.freq * std::exp2(cents / 1200.0f);
                    const float dt = std::min(f / sr, 0.45f);

                    float ph = phase[i] + fmAmt * prevOut[(i + N - 1) % N] * 0.25f;
                    ph -= std::floor(ph);

                    const float shapes[4] =
                    {
                        std::sin(util::twoPi * ph),
                        4.0f * std::abs(ph - 0.5f) - 1.0f,
                        (2.0f * ph - 1.0f) - util::polyBlep(ph, dt),
                        (ph < 0.5f ? 1.0f : -1.0f) + util::polyBlep(ph, dt)
                            - util::polyBlep(std::fmod(ph + 0.5f, 1.0f), dt)
                    };

                    const float w = shapes[s0] * (1.0f - sf) + shapes[s0 + 1] * sf;
                    prevOut[i] = w;

                    phase[i] += dt;
                    if (phase[i] >= 1.0f) phase[i] -= 1.0f;

                    const float angle = (pan[i] * p.morph * 0.5f + 0.5f) * 1.5707963f;
                    l += w * std::cos(angle);
                    r += w * std::sin(angle);
                }

                outL[k] = l * 0.3f;
                outR[k] = r * 0.3f;
            }
        }

    private:
        static constexpr int N = 6;
        float phase[N] {}, offs[N] {}, pan[N] {}, drift[N] {}, driftTarget[N] {}, prevOut[N] {};
        float lastSeed = -1.0f;
        int driftCounter = 0;
        uint32_t rng = 12345u;
    };

    //==========================================================================
    // 2) FM Drone: one modulator/carrier pair per channel.
    //    scan = modulator ratio, morph = modulator feedback, crossMod = FM index,
    //    fuse = L/R modulator cross coupling, detune = L/R pitch offset,
    //    seed = L/R ratio offset, random = noise on index.
    class FmDrone : public Algorithm
    {
    public:
        const char* getName() const override { return "FM Drone"; }

        void reset() override
        {
            for (int c = 0; c < 2; ++c) { cPhase[c] = 0.0; mPhase[c] = 0.0; mOut[c] = 0.0f; }
        }

        void process(const float*, const float*, float* outL, float* outR, int n, const AlgoParams& p) override
        {
            const float ratio = 0.5f + p.scan * 3.5f;
            const float ratioSkew = 1.0f + (util::hash01(util::seedToInt(p.seed)) - 0.5f) * 0.02f;
            const float detCents = p.detune * 30.0f;
            const float fc[2] = { p.freq * std::exp2(-detCents / 1200.0f),
                                  p.freq * std::exp2( detCents / 1200.0f) };
            const float rt[2] = { ratio, ratio * ratioSkew };
            float* out[2] = { outL, outR };

            for (int k = 0; k < n; ++k)
            {
                const float noise = util::rand01(rng) * 2.0f - 1.0f;
                float newM[2];

                for (int c = 0; c < 2; ++c)
                {
                    mPhase[c] += (double) (fc[c] * rt[c] / sr);
                    mPhase[c] -= std::floor(mPhase[c]);

                    const float cross = mOut[1 - c] * p.fuse * 2.0f;
                    const float fbk = mOut[c] * p.morph * 2.5f;
                    newM[c] = std::sin(util::twoPi * (float) mPhase[c] + fbk + cross);
                }

                for (int c = 0; c < 2; ++c)
                {
                    mOut[c] = 0.5f * (mOut[c] + newM[c]); // averaged feedback = more stable

                    cPhase[c] += (double) (fc[c] / sr);
                    cPhase[c] -= std::floor(cPhase[c]);

                    const float idx = p.crossMod * 8.0f * (1.0f + noise * p.random * 0.5f);
                    out[c][k] = 0.5f * std::sin(util::twoPi * (float) cPhase[c] + idx * newM[c]);
                }
            }
        }

    private:
        double cPhase[2] {}, mPhase[2] {};
        float mOut[2] {};
        uint32_t rng = 2463534242u;
    };

    //==========================================================================
    // 3) Comb Feedback: pitched feedback comb per channel, excited by input audio
    //    and a short noise burst on every gate-on.
    //    morph = feedback, scan = damping brightness, fuse = L/R cross feedback,
    //    crossMod = LFO delay modulation, detune = L/R pitch offset,
    //    seed = L/R delay skew, random = noise modulation of delay.
    class CombFeedback : public Algorithm
    {
    public:
        const char* getName() const override { return "Comb Feedback"; }

        void prepare(double sampleRate, int maxBlock) override
        {
            for (auto& b : buf) b.assign((size_t) kSize, 0.0f);
            Algorithm::prepare(sampleRate, maxBlock);
        }

        void reset() override
        {
            for (auto& b : buf) std::fill(b.begin(), b.end(), 0.0f);
            w = 0; lp[0] = lp[1] = 0.0f; prevGate = false; burst = 0; lfoPh = 0.0f;
        }

        void process(const float* inL, const float* inR, float* outL, float* outR, int n, const AlgoParams& p) override
        {
            if (p.gate && ! prevGate) burst = (int) (sr * 0.003f);
            prevGate = p.gate;

            const float skew = 1.0f + (util::hash01(util::seedToInt(p.seed)) - 0.5f) * 0.1f;
            const float detCents = p.detune * 20.0f;
            const float baseD[2] =
            {
                sr / (p.freq * std::exp2(-detCents / 1200.0f)),
                sr / (p.freq * skew * std::exp2(detCents / 1200.0f))
            };

            const float fb = p.morph * 0.97f;
            const float a = 0.02f + 0.98f * p.scan;
            const float* in[2] = { inL, inR };
            float* out[2] = { outL, outR };

            for (int k = 0; k < n; ++k)
            {
                lfoPh += 0.3f / sr;
                lfoPh -= std::floor(lfoPh);
                const float lfo = std::sin(util::twoPi * lfoPh);
                const float noise = util::rand01(rng) * 2.0f - 1.0f;

                float y[2];
                for (int c = 0; c < 2; ++c)
                {
                    float d = baseD[c] * (1.0f + lfo * p.crossMod * 0.01f + noise * p.random * 0.0005f);
                    d = std::min(std::max(d, 2.0f), (float) (kSize - 4));

                    const float rp = (float) w - d;
                    const float fl = std::floor(rp);
                    const float fr = rp - fl;
                    const int i0 = ((int) fl) & kMask;
                    const int i1 = (i0 + 1) & kMask;
                    y[c] = buf[c][(size_t) i0] * (1.0f - fr) + buf[c][(size_t) i1] * fr;
                }

                float exc = 0.0f;
                if (burst > 0) { exc = (util::rand01(rng) * 2.0f - 1.0f) * 0.5f; --burst; }

                for (int c = 0; c < 2; ++c)
                {
                    const float fbIn = y[c] * (1.0f - p.fuse) + y[1 - c] * p.fuse;
                    const float x = in[c][k] + exc + fbIn * fb;
                    lp[c] += a * (x - lp[c]);
                    buf[c][(size_t) w] = std::tanh(lp[c]);
                    out[c][k] = y[c] * 0.8f;
                }

                w = (w + 1) & kMask;
            }
        }

    private:
        static constexpr int kSize = 1 << 16;
        static constexpr int kMask = kSize - 1;
        std::vector<float> buf[2];
        int w = 0;
        float lp[2] {};
        bool prevGate = false;
        int burst = 0;
        float lfoPh = 0.0f;
        uint32_t rng = 88172645u;
    };
}
