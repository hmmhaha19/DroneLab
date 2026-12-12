#pragma once

#include "Algorithm.h"
#include "Dsp.h"

namespace vhx
{
    //==========================================================================
    // Slot 1: two analogue-style oscillators (carrier + modulator).
    //  WARP  CCW: exponential FM of the carrier       CW: ring modulation
    //  SPAN  modulator tuning relative to the carrier
    //  MORPH carrier waveform (pulse - saw - sine)    SCAN modulator waveform
    //  FUSE  CCW: stereo chorus                       CW: filter resonance
    class DualOsc : public Algorithm
    {
    public:
        const char* getName() const override { return "1  Dual Osc"; }

        void prepare(double s, int mb) override { chorus.prepare((float) s); Algorithm::prepare(s, mb); }
        void reset() override { phC = phM = 0.0f; chorus.reset(); }

        float procDiffusion() const override { return 0.15f; } // metallic delay structure
        float resoBoost(const AlgoParams& p) const override { const float f = 2.0f * p.fuse - 1.0f; return f > 0.0f ? f * 0.8f : 0.0f; }

        void process(float* outL, float* outR, int n, const AlgoParams& p) override
        {
            const float ratio = std::exp2((p.span - 0.5f) * 3.0f);
            const float w = 2.0f * p.warp - 1.0f;
            const float expAmt = w < 0.0f ? -w : 0.0f;
            const float ring = w > 0.0f ? w : 0.0f;
            const float fz = 2.0f * p.fuse - 1.0f;
            const float chMix = fz < 0.0f ? -fz : 0.0f;

            for (int k = 0; k < n; ++k)
            {
                const float dtM = std::min(p.freq * ratio / sr, 0.45f);
                const float m = util::scanWave(phM, dtM, p.scan);

                const float fc = p.freq * std::exp2(m * expAmt * 2.0f);
                const float dtC = std::min(fc / sr, 0.45f);
                const float c = util::scanWave(phC, dtC, p.morph);

                phM += dtM; if (phM >= 1.0f) phM -= 1.0f;
                phC += dtC; if (phC >= 1.0f) phC -= 1.0f;

                const float o = c * (1.0f - ring) + c * m * 1.4f * ring;
                float l = o * 0.5f, r = l;
                chorus.process(l, r, chMix);
                outL[k] = l; outR[k] = r;
            }
        }

    private:
        float phC = 0.0f, phM = 0.0f;
        Chorus chorus;
    };

    //==========================================================================
    // Slot 2: dynamic waveshaping oscillator pair (modulator -> shaped carrier).
    //  WARP  CCW: modulation index + modulator feedback   CW: modulation index + carrier feedback
    //  SPAN  carrier frequency (CW additionally spreads left/right)
    //  MORPH waveshape scan        SCAN randomises the waveshape set
    //  FUSE  CCW: audio-rate delay modulation              CW: saturation
    class WaveshaperPair : public Algorithm
    {
    public:
        const char* getName() const override { return "2  Waveshaper Pair"; }

        void reset() override { phM = 0.0f; phC[0] = phC[1] = 0.0f; prevM = 0.0f; prevC[0] = prevC[1] = 0.0f; }

        float procDiffusion() const override { return 0.85f; } // diffuse structure
        float procAudioMod(const AlgoParams& p) const override { const float f = 2.0f * p.fuse - 1.0f; return f < 0.0f ? -f : 0.0f; }

        void process(float* outL, float* outR, int n, const AlgoParams& p) override
        {
            const float w = 2.0f * p.warp - 1.0f;
            const float idx = std::abs(w) * 6.0f;
            const float fbM = w < 0.0f ? -w * 1.2f : 0.0f;
            const float fbC = w > 0.0f ? w * 1.2f : 0.0f;

            const float ratio = std::exp2((p.span - 0.5f) * 2.0f);
            const float spread = std::max(0.0f, 2.0f * p.span - 1.0f);
            const float f[2] = { p.freq * ratio * (1.0f - 0.006f * spread), p.freq * ratio * (1.0f + 0.006f * spread) };

            const float k1 = 0.5f + 2.5f * p.scan;
            const float k2 = 1.0f + 3.0f * (1.0f - p.scan);
            const float pos = p.morph * 3.0f;
            const int s0 = std::min((int) pos, 2);
            const float sf = pos - (float) s0;

            const float fz = 2.0f * p.fuse - 1.0f;
            const float sat = fz > 0.0f ? 1.0f + fz * 6.0f : 1.0f;
            const float satNorm = 1.0f / (1.0f + 0.3f * (sat - 1.0f));

            float* out[2] = { outL, outR };

            for (int k = 0; k < n; ++k)
            {
                phM += p.freq / sr; phM -= std::floor(phM);
                const float m = std::sin(util::twoPi * phM + fbM * prevM);
                prevM = m;

                for (int c = 0; c < 2; ++c)
                {
                    phC[c] += f[c] / sr; phC[c] -= std::floor(phC[c]);
                    const float th = util::twoPi * phC[c] + idx * m * 0.5f + fbC * prevC[c];
                    const float sn = std::sin(th);
                    const float shapes[4] = { sn, std::sin(th + k1 * sn), std::sin(k2 * sn), std::tanh(k1 * 2.0f * sn) };
                    const float v = shapes[s0] * (1.0f - sf) + shapes[s0 + 1] * sf;
                    prevC[c] = v;
                    out[c][k] = 0.5f * std::tanh(sat * v) * satNorm;
                }
            }
        }

    private:
        float phM = 0.0f, phC[2] {}, prevM = 0.0f, prevC[2] {};
    };

    //==========================================================================
    // Slot 3: cluster of six sine oscillators.
    //  WARP  CCW: phase feedback                           CW: exponential cross-modulation between neighbours
    //  SPAN  frequency spread (CW also stereo spread)
    //  MORPH scan through four tuning sets                  SEED randomises the cluster tuning
    //  SCAN  ring modulation between neighbouring sines
    //  FUSE  CCW: stereo chorus                             CW: noise modulation of the sines
    class SineCluster : public Algorithm
    {
    public:
        const char* getName() const override { return "3  Sine Cluster"; }

        void prepare(double s, int mb) override { chorus.prepare((float) s); Algorithm::prepare(s, mb); }

        void reset() override
        {
            for (int i = 0; i < N; ++i) { ph[i] = (float) i * 0.137f; prev[i] = 0.0f; nS[i] = 0.0f; nT[i] = 0.0f; }
            nCtr = 0;
            chorus.reset();
        }

        float procDiffusion() const override { return 0.2f; }

        void process(float* outL, float* outR, int n, const AlgoParams& p) override
        {
            static const float T[4][N] =
            {
                {   0,  0, 12, 12, 19, 24 },
                {   0,  7, 12, 19, 24, 28 },
                {   0,  3,  7, 10, 12, 15 },
                { -12,  0,  7, 14, 19, 26 }
            };

            const float s = 2.0f * p.span - 1.0f;
            const float spreadCents = std::abs(s) * 35.0f;
            const float stereo = std::max(0.0f, s);

            const float w = 2.0f * p.warp - 1.0f;
            const float fbAmt = w < 0.0f ? -w * 2.5f : 0.0f;
            const float expAmt = w > 0.0f ? w * 1.5f : 0.0f;

            const float ringMix = p.scan;
            const float fz = 2.0f * p.fuse - 1.0f;
            const float chMix = fz < 0.0f ? -fz : 0.0f;
            const float noiseAmt = fz > 0.0f ? fz : 0.0f;

            const float pos = p.morph * 3.0f;
            const int j = std::min((int) pos, 2);
            const float fr = pos - (float) j;

            float ratio[N], gl[N], gr[N];
            for (int i = 0; i < N; ++i)
            {
                const float semi = T[j][i] * (1.0f - fr) + T[j + 1][i] * fr;
                const float det = util::hash01((uint32_t) (i * 77 + 5)) * 2.0f - 1.0f;
                const float seedOff = 40.0f * std::sin(util::twoPi * p.seed * (0.7f + 0.31f * (float) i) + (float) i * 2.1f + pos * 1.3f);
                const float cents = semi * 100.0f + det * spreadCents + seedOff;
                ratio[i] = std::exp2(cents / 1200.0f);

                const float pan = std::sin((float) i * 2.4f) * stereo;
                const float ang = (pan * 0.5f + 0.5f) * 1.5707963f;
                gl[i] = std::cos(ang); gr[i] = std::sin(ang);
            }

            for (int k = 0; k < n; ++k)
            {
                if (--nCtr <= 0)
                {
                    nCtr = std::max(1, (int) (sr * 0.02f));
                    for (int i = 0; i < N; ++i) nT[i] = util::rand01(rng) * 2.0f - 1.0f;
                }

                float l = 0.0f, r = 0.0f;
                float last = prev[N - 1];

                for (int i = 0; i < N; ++i)
                {
                    nS[i] += (nT[i] - nS[i]) * 0.002f;

                    float f = p.freq * ratio[i] * (1.0f + nS[i] * noiseAmt * 0.04f);
                    if (expAmt > 0.0f) f *= std::exp2(prev[(i + N - 1) % N] * expAmt);

                    ph[i] += f / sr; ph[i] -= std::floor(ph[i]);
                    const float sg = std::sin(util::twoPi * ph[i] + fbAmt * prev[i]);
                    prev[i] = sg;

                    const float o = sg * (1.0f - ringMix) + sg * last * 1.5f * ringMix;
                    last = sg;

                    l += o * gl[i];
                    r += o * gr[i];
                }

                l *= 0.28f; r *= 0.28f;
                chorus.process(l, r, chMix);
                outL[k] = l; outR[k] = r;
            }
        }

    private:
        static constexpr int N = 6;
        float ph[N] {}, prev[N] {}, nS[N] {}, nT[N] {};
        int nCtr = 0;
        uint32_t rng = 777u;
        Chorus chorus;
    };
}
