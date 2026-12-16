#pragma once

#include "Algorithm.h"
#include "Dsp.h"
#include "WaveBank.h"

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
        const char* getName() const override { return "Dual Osc"; }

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
        const char* getName() const override { return "Waveshaper Pair"; }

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
        const char* getName() const override { return "Sine Cluster"; }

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

    //==========================================================================
    // Slots 4 bis 9: vier Oszillatoren, die durch Wavetables laufen (WaveBank).
    //  Wavetable-Slots 4-6: MORPH scannt die Welle, SCAN den Wavetable-Satz, SEED streut Tonhoehe und Welle je Oszillator.
    //  Cluster-Slots 7-9:   MORPH scannt durch sechs Frequenz/Wellen-Paare je Oszillator, SPAN spreizt die Cluster-Frequenzen
    //                       bipolar (CW zusaetzlich Stereo), Slot 7 rastet auf diatonische Toene ein.
    //  WARP  CCW: Bitreduktion (Slot 4) oder Phasenmodulation zwischen den Oszillatoren   CW: exponentielle Frequenz-Kreuzmodulation
    //  FUSE  Slot 4: CCW Bandpass-Mischung mit paralleler Sinus, CW Chorus + Resonanz   Slot 5: CCW Chorus, CW Chorus + Resonanz
    //        Slot 6: CCW Audio-Rate-Modulation der Delay-Linie, CW Wavefolder          Slots 7-9: CCW Stereo-Chorus, CW Saettigung
    class WaveCluster : public Algorithm
    {
    public:
        enum class Mode { WtCrush, WtPhase, WtFold, ClDiatonic, ClDungeon, ClReflekta };

        // dark = Bank II: dunklere Cluster (Moll/Phrygisch), umgekehrte Wavetable-Richtung, doppelte Verstimmung
        explicit WaveCluster(Mode m, bool d = false) : mode(m), dark(d) {}

        const char* getName() const override
        {
            static const char* names[2][6] =
            {
                { "Wavetable Crush", "Wavetable Chorus", "Wavetable Fold", "Cluster Diatonic", "Cluster Dungeon", "Cluster Reflekta" },
                { "Dark Crush", "Dark Chorus", "Dark Fold", "Dark Phrygian", "Dark Dungeon", "Dark Reflekta" }
            };
            return names[dark ? 1 : 0][(int) mode];
        }

        void prepare(double s, int mb) override
        {
            WaveBank::get();                       // Tabellen vorab berechnen, nicht im Audio-Thread
            chorus.prepare((float) s);
            Algorithm::prepare(s, mb);
        }

        void reset() override
        {
            for (int i = 0; i < N; ++i) { ph[i] = (float) i * 0.173f; prev[i] = 0.0f; }
            phSine = 0.0f;
            for (auto& v : svf) v = {};
            chorus.reset();
        }

        float procDiffusion() const override
        {
            return (mode == Mode::WtFold || mode == Mode::ClDiatonic || mode == Mode::ClReflekta) ? 0.85f : 0.15f;
        }

        float procAudioMod(const AlgoParams& p) const override
        {
            const float f = 2.0f * p.fuse - 1.0f;
            return (mode == Mode::WtFold && f < 0.0f) ? -f : 0.0f;
        }

        float resoBoost(const AlgoParams& p) const override
        {
            const float f = 2.0f * p.fuse - 1.0f;
            return ((mode == Mode::WtCrush || mode == Mode::WtPhase) && f > 0.0f) ? f * 0.8f : 0.0f;
        }

        void process(float* outL, float* outR, int n, const AlgoParams& p) override
        {
            const auto& bank = WaveBank::get();
            const bool cluster = mode == Mode::ClDiatonic || mode == Mode::ClDungeon || mode == Mode::ClReflekta;

            const float w = 2.0f * p.warp - 1.0f;
            const float wNeg = w < 0.0f ? -w : 0.0f, wPos = w > 0.0f ? w : 0.0f;
            const float s = 2.0f * p.span - 1.0f;
            const float fz = 2.0f * p.fuse - 1.0f;
            const float fNeg = fz < 0.0f ? -fz : 0.0f, fPos = fz > 0.0f ? fz : 0.0f;

            float setPos = p.scan * (float) (WaveBank::S - 1);
            if (dark) setPos = (float) (WaveBank::S - 1) - setPos;

            // Werte je Oszillator, pro Block berechnet
            float ratio[N], wavePos[N], gl[N], gr[N];
            for (int i = 0; i < N; ++i)
            {
                const float fi = (float) i;
                const float c = (fi - 1.5f) / 1.5f;                                                   // -1 .. +1
                const float sd1 = std::sin(util::twoPi * p.seed * (0.7f + 0.31f * fi) + fi * 2.1f);   // Seed-Streuung Tonhoehe
                const float sd2 = std::sin(util::twoPi * p.seed * (0.43f + 0.27f * fi) + fi * 1.3f);  // Seed-Streuung Welle
                float pan = 0.0f;

                if (! cluster)
                {
                    const float cents = (std::abs(s) * 40.0f * c + 35.0f * sd1) * (dark ? 2.0f : 1.0f);
                    ratio[i] = std::exp2(cents / 1200.0f);
                    const float spreadW = s < 0.0f ? -s * 0.35f * c : 0.0f;                          // CCW: Wellenform-Spreizung
                    const float wp = juce_clamp01(p.morph + spreadW + 0.25f * sd2);
                    wavePos[i] = (dark ? 1.0f - wp : wp) * (float) (WaveBank::W - 1);
                    pan = s > 0.0f ? s * c : 0.0f;                                                   // CW: Stereo-Spreizung
                }
                else
                {
                    static const float semisLight[N][K] =
                    {
                        {  0,  0, -12,  0,  0, -5 },
                        {  0,  7,   7, 12,  3, 12 },
                        {  0, 12,   4, 19, 10, 17 },
                        {  0, 19,  12, 24, 14, 24 }
                    };
                    static const float semisDark[N][K] =
                    {
                        {  0, -12, -12,  -7,   0, -24 },
                        {  0,   3,   7,   3,  10,   5 },
                        {  0,   8,  15,  10,  19,  12 },
                        {  0,  15,  19,  22,  14,  27 }
                    };
                    const float (&semis)[N][K] = dark ? semisDark : semisLight;

                    static const float waves[N][K] =
                    {
                        { 0.00f, 0.20f, 0.50f, 0.80f, 0.35f, 1.00f },
                        { 0.10f, 0.40f, 0.90f, 0.30f, 0.70f, 0.50f },
                        { 0.60f, 0.10f, 0.30f, 0.95f, 0.20f, 0.80f },
                        { 0.90f, 0.50f, 0.15f, 0.60f, 1.00f, 0.05f }
                    };

                    const float pos = p.morph * (float) (K - 1);
                    const int j = std::min((int) pos, K - 2);
                    const float fr = pos - (float) j;

                    float semi = semis[i][j] * (1.0f - fr) + semis[i][j + 1] * fr;
                    semi *= s * 1.5f + 0.1f;                                                         // bipolare Spreizung, leicht offen in der Mitte

                    if (mode == Mode::ClDiatonic)
                        semi = snapDiatonic(semi + (float) std::round(2.0f * sd1) * 2.0f, dark);           // Seed verschiebt um Stufen, dann einrasten
                    else
                        semi += 0.6f * sd1;                                                               // Seed: bis ca. 0.6 Halbton

                    ratio[i] = std::exp2(semi / 12.0f);
                    const float wp = juce_clamp01((waves[i][j] * (1.0f - fr) + waves[i][j + 1] * fr) + 0.15f * sd2);
                    wavePos[i] = (dark ? 1.0f - wp : wp) * (float) (WaveBank::W - 1);
                    pan = s > 0.0f ? s * std::sin(fi * 2.4f) : 0.0f;
                }

                const float ang = (pan * 0.5f + 0.5f) * 1.5707963f;
                gl[i] = std::cos(ang);
                gr[i] = std::sin(ang);
            }

            const bool crush = mode == Mode::WtCrush && wNeg > 0.0f;
            const float steps = crush ? std::exp2(15.0f - wNeg * 13.0f) : 1.0f;                       // 16 Bit ... 3 Bit, stufenlos
            const bool phaseMod = mode != Mode::WtCrush && wNeg > 0.0f;
            const bool fold = mode == Mode::WtFold && fPos > 0.0f;
            const float foldK = 1.0f + 5.0f * fPos;

            const float bpF = 2.0f * std::sin(3.14159265f * std::min(p.freq * 3.0f, sr * 0.16f) / sr);
            const float bpMix = mode == Mode::WtCrush ? fNeg : 0.0f;

            float chMix = 0.0f;
            if (mode == Mode::WtCrush || mode == Mode::WtPhase) chMix = fPos;
            if (mode == Mode::WtPhase) chMix = std::max(fNeg, fPos);
            if (cluster) chMix = fNeg;

            const float satMix = cluster ? fPos : 0.0f;
            const float satGain = 1.0f + 5.0f * satMix;
            const float satNorm = 1.0f / std::tanh(satGain * 0.6f);

            for (int k = 0; k < n; ++k)
            {
                float l = 0.0f, r = 0.0f;

                for (int i = 0; i < N; ++i)
                {
                    const float pv = prev[(i + N - 1) % N];
                    float f = p.freq * ratio[i];
                    if (wPos > 0.0f) f *= std::exp2(pv * wPos * 1.5f);
                    f = std::min(f, sr * 0.45f);

                    ph[i] += f / sr; ph[i] -= std::floor(ph[i]);
                    float phi = ph[i];
                    if (phaseMod) phi += pv * wNeg * 0.5f;

                    float v = bank.read(setPos, wavePos[i], phi, f / sr);
                    prev[i] = v;

                    if (crush) v = std::floor(v * steps + 0.5f) / steps;
                    if (fold)  v = (1.0f - fPos) * v + fPos * std::sin(v * foldK * 1.5707963f) ;

                    l += v * gl[i];
                    r += v * gr[i];
                }

                l *= 0.38f; r *= 0.38f;

                if (bpMix > 0.0f)   // Bandpass-Mischung mit paralleler Sinus (Slot 4, CCW)
                {
                    phSine += p.freq / sr; phSine -= std::floor(phSine);
                    const float sine = std::sin(util::twoPi * phSine);
                    float* in[2] = { &l, &r };
                    for (int c = 0; c < 2; ++c)
                    {
                        auto& v = svf[c];
                        const float hp = *in[c] - v.lp - 0.7f * v.bp;
                        v.bp += bpF * hp;
                        v.lp += bpF * v.bp;
                        *in[c] = *in[c] * (1.0f - bpMix) + (v.bp * 1.0f + sine * 0.3f) * bpMix;
                    }
                }

                if (satMix > 0.0f)
                {
                    l = l * (1.0f - satMix) + std::tanh(l * satGain) * satNorm * satMix * 0.6f;
                    r = r * (1.0f - satMix) + std::tanh(r * satGain) * satNorm * satMix * 0.6f;
                }

                if (chMix > 0.0f) chorus.process(l, r, chMix);

                outL[k] = l; outR[k] = r;
            }
        }

    private:
        static constexpr int N = 4, K = 6;

        static float juce_clamp01(float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }

        // naechster Ton der Dur-Tonleiter (relativ zur Basis)
        static float snapDiatonic(float semi, bool phrygian)
        {
            static const float major[8] = { 0, 2, 4, 5, 7, 9, 11, 12 };
            static const float phryg[8] = { 0, 1, 3, 5, 7, 8, 10, 12 };
            const float* deg = phrygian ? phryg : major;
            const float oct = std::floor(semi / 12.0f);
            const float r = semi - 12.0f * oct;
            float best = deg[0], d = std::abs(r - deg[0]);
            for (int i = 1; i < 8; ++i)
                if (std::abs(r - deg[i]) < d) { d = std::abs(r - deg[i]); best = deg[i]; }
            return 12.0f * oct + best;
        }

        struct Svf { float lp = 0.0f, bp = 0.0f; };

        Mode mode;
        bool dark = false;
        float ph[N] {}, prev[N] {}, phSine = 0.0f;
        Svf svf[2];
        Chorus chorus;
    };
}
