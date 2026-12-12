#pragma once

#include "Algorithm.h"
#include <vector>
#include <algorithm>

namespace vhx
{
    //==========================================================================
    // Frequency shifter (single sideband) built from the classic IIR Hilbert allpass pair.
    // Verified in quadrature (-90 deg +-1) from 60 Hz to 15 kHz at 48 kHz.
    class FreqShifter
    {
    public:
        FreqShifter()
        {
            const float ci[4] = { 0.6923878f, 0.9360654322959f, 0.9882295226860f, 0.9987488452737f };
            const float cq[4] = { 0.4021921162426f, 0.8561710882420f, 0.9722909545651f, 0.9952884791278f };
            for (int i = 0; i < 4; ++i) { pi[i].a2 = ci[i] * ci[i]; pq[i].a2 = cq[i] * cq[i]; }
        }

        void reset()
        {
            for (int i = 0; i < 4; ++i) { pi[i].clear(); pq[i].clear(); }
            dI = 0.0f;
        }

        // c = cos(phase), s = sin(phase) of the shift oscillator; returns the upward shifted signal
        float process(float x, float c, float s)
        {
            float a = x, b = x;
            for (int i = 0; i < 4; ++i) { a = pi[i].process(a); b = pq[i].process(b); }
            const float re = dI; // in-phase path carries the 1-sample delay
            dI = a;
            return re * c - b * s;
        }

    private:
        struct AP2
        {
            float a2 = 0.0f, x1 = 0.0f, x2 = 0.0f, y1 = 0.0f, y2 = 0.0f;
            void clear() { x1 = x2 = y1 = y2 = 0.0f; }
            float process(float x)
            {
                const float y = a2 * (x + y2) - x2;
                x2 = x1; x1 = x; y2 = y1; y1 = y;
                return y;
            }
        };

        AP2 pi[4], pq[4];
        float dI = 0.0f;
    };

    //==========================================================================
    class Allpass
    {
    public:
        void init(int len) { buf.assign((size_t) std::max(2, len), 0.0f); idx = 0; }
        void clear() { std::fill(buf.begin(), buf.end(), 0.0f); idx = 0; }

        float process(float x, float g)
        {
            const float z = buf[(size_t) idx];
            const float w = x + g * z;
            buf[(size_t) idx] = w;
            if (++idx >= (int) buf.size()) idx = 0;
            return -g * w + z;
        }

    private:
        std::vector<float> buf;
        int idx = 0;
    };

    //==========================================================================
    // Stereo chorus (two LFO-modulated taps)
    class Chorus
    {
    public:
        void prepare(float sampleRate)
        {
            sr = sampleRate;
            int sz = 1;
            while (sz < (int) (0.06f * sr)) sz <<= 1;
            mask = sz - 1;
            bufL.assign((size_t) sz, 0.0f);
            bufR.assign((size_t) sz, 0.0f);
            reset();
        }

        void reset()
        {
            std::fill(bufL.begin(), bufL.end(), 0.0f);
            std::fill(bufR.begin(), bufR.end(), 0.0f);
            w = 0; phL = 0.0f; phR = 0.37f;
        }

        void process(float& l, float& r, float mix)
        {
            bufL[(size_t) w] = l;
            bufR[(size_t) w] = r;

            phL += 0.23f / sr; phL -= std::floor(phL);
            phR += 0.31f / sr; phR -= std::floor(phR);

            const float dL = (0.013f + 0.003f * std::sin(util::twoPi * phL)) * sr;
            const float dR = (0.017f + 0.003f * std::sin(util::twoPi * phR)) * sr;

            const float wl = read(bufL, dL);
            const float wr = read(bufR, dR);

            l = l * (1.0f - 0.5f * mix) + wl * 0.8f * mix;
            r = r * (1.0f - 0.5f * mix) + wr * 0.8f * mix;

            w = (w + 1) & mask;
        }

    private:
        float read(const std::vector<float>& b, float d) const
        {
            const float rp = (float) w - d;
            const float fl = std::floor(rp);
            const float fr = rp - fl;
            const int i0 = ((int) fl) & mask;
            const int i1 = (i0 + 1) & mask;
            return b[(size_t) i0] * (1.0f - fr) + b[(size_t) i1] * fr;
        }

        std::vector<float> bufL, bufR;
        int w = 0, mask = 0;
        float sr = 44100.0f, phL = 0.0f, phR = 0.37f;
    };

    //==========================================================================
    // Shared processor: 4-line feedback delay network. "time" scales all delay lengths,
    // "seed" spreads the tap spacing, "diffusion" morphs from a metallic delay (0) towards
    // a dense reverb (1), the feedback path runs through frequency shifters.
    class DelayProcessor
    {
    public:
        struct Params
        {
            float time = 0.45f;     // 0..1
            float seed = 0.5f;      // 0..1
            float feed = 0.3f;      // 0..1 bipolar: distance from 0.5 = amount, side = mode
            float cell = 0.5f;      // 0..1 bipolar: frequency shift amount
            float diffusion = 0.25f;
            float audioMod = 0.0f;  // 0..1 audio-rate delay modulation from the input signal
            float mix = 0.5f;       // 0..1 dry/wet
        };

        void prepare(double sampleRate)
        {
            sr = (float) sampleRate;
            int sz = 1;
            while (sz < (int) (0.5f * sr)) sz <<= 1;
            mask = sz - 1;
            for (auto& l : line) l.assign((size_t) sz, 0.0f);

            const float apMs[4] = { 4.7f, 3.5f, 5.3f, 3.9f };
            for (int i = 0; i < 4; ++i) ap[i].init((int) (apMs[i] * 0.001f * sr));

            reset();
        }

        void reset()
        {
            for (auto& l : line) std::fill(l.begin(), l.end(), 0.0f);
            for (auto& a : ap) a.clear();
            for (auto& f : fs) f.reset();
            for (int i = 0; i < 4; ++i) { lp[i] = 0.0f; dCur[i] = -1.0f; lfoPh[i] = 0.25f * (float) i; }
            w = 0; shiftPh = 0.0f;
            fbS = 0.0f; shiftS = 0.0f; mixS = -1.0f; diffS = -1.0f; modS = 0.0f;
        }

        void process(float* l, float* r, int n, const Params& p)
        {
            static const float baseMs[4] = { 23.1f, 31.7f, 41.9f, 53.3f };
            static const float lfoHz[4] = { 0.13f, 0.17f, 0.23f, 0.29f };

            const float scale = 0.1f * std::pow(40.0f, p.time);
            float target[4];
            for (int i = 0; i < 4; ++i)
            {
                const float ratio = 1.0f + 0.25f * std::sin(util::twoPi * (p.seed * (1.3f + 0.7f * (float) i)) + 1.7f * (float) i);
                target[i] = std::min(baseMs[i] * ratio * scale * 0.001f * sr, 0.45f * sr);
                if (dCur[i] < 0.0f) dCur[i] = target[i];
            }

            const float amt = std::abs(2.0f * p.feed - 1.0f);
            const float fbTarget = 0.08f + 0.89f * amt;
            const bool cw = p.feed >= 0.5f;

            const float c = 2.0f * p.cell - 1.0f;
            const float shiftTarget = c * std::abs(c) * 400.0f;

            const float mixAng = p.mix * 1.5707963f;
            if (mixS < 0.0f) mixS = mixAng;
            if (diffS < 0.0f) diffS = p.diffusion;

            for (int k = 0; k < n; ++k)
            {
                // smoothing
                fbS    += (fbTarget - fbS) * 0.002f;
                shiftS += (shiftTarget - shiftS) * 0.002f;
                mixS   += (mixAng - mixS) * 0.002f;
                diffS  += (p.diffusion - diffS) * 0.002f;
                modS   += (p.audioMod - modS) * 0.002f;
                for (int i = 0; i < 4; ++i) dCur[i] += (target[i] - dCur[i]) * 0.0008f;

                const float dryL = l[k], dryR = r[k];

                // input diffusion
                const float g = 0.7f * diffS;
                const float inL = ap[1].process(ap[0].process(dryL, g), g);
                const float inR = ap[3].process(ap[2].process(dryR, g), g);
                const float modSig = 0.5f * (dryL + dryR);

                // shift oscillator
                shiftPh += shiftS / sr;
                shiftPh -= std::floor(shiftPh);
                const float sc = std::cos(util::twoPi * shiftPh);
                const float ss = std::sin(util::twoPi * shiftPh);

                // read lines
                float y[4];
                const float modDepth = (0.0002f + 0.0010f * diffS) * sr;
                for (int i = 0; i < 4; ++i)
                {
                    lfoPh[i] += lfoHz[i] / sr;
                    lfoPh[i] -= std::floor(lfoPh[i]);
                    float d = dCur[i] + std::sin(util::twoPi * lfoPh[i]) * std::min(modDepth, 0.25f * dCur[i])
                                      + modSig * modS * std::min(0.002f * sr, 0.4f * dCur[i]);
                    d = std::min(std::max(d, 1.0f), (float) mask - 3.0f);

                    const float rp = (float) w - d;
                    const float fl = std::floor(rp);
                    const float fr = rp - fl;
                    const int i0 = ((int) fl) & mask;
                    const int i1 = (i0 + 1) & mask;
                    y[i] = line[i][(size_t) i0] * (1.0f - fr) + line[i][(size_t) i1] * fr;
                }

                // damping + feedback matrix (partial Householder)
                const float damp = 0.8f - 0.45f * diffS;
                const float mixAmt = 0.25f + 0.75f * diffS;
                float v[4];
                for (int i = 0; i < 4; ++i) lp[i] += damp * (y[i] - lp[i]);
                const float s = 0.5f * (lp[0] + lp[1] + lp[2] + lp[3]);
                for (int i = 0; i < 4; ++i) v[i] = lp[i] - mixAmt * s;

                // frequency shifters in the feedback path
                for (int i = 0; i < 4; ++i)
                {
                    const float sh = fs[i].process(v[i], sc, ss);
                    const float fbSig = cw ? 0.5f * (sh + v[i]) : sh;
                    const float inj = (i % 2 == 0 ? inL : inR) * 0.5f;
                    line[i][(size_t) w] = std::tanh(inj + fbSig * fbS);
                }

                w = (w + 1) & mask;

                const float wetL = 0.5f * (y[0] + y[2]);
                const float wetR = 0.5f * (y[1] + y[3]);

                l[k] = dryL * std::cos(mixS) + wetL * std::sin(mixS) * 1.4f;
                r[k] = dryR * std::cos(mixS) + wetR * std::sin(mixS) * 1.4f;
            }
        }

    private:
        std::vector<float> line[4];
        Allpass ap[4];
        FreqShifter fs[4];
        float lp[4] {}, dCur[4] { -1.0f, -1.0f, -1.0f, -1.0f }, lfoPh[4] {};
        int w = 0, mask = 0;
        float sr = 44100.0f, shiftPh = 0.0f;
        float fbS = 0.0f, shiftS = 0.0f, mixS = -1.0f, diffS = -1.0f, modS = 0.0f;
    };
}
