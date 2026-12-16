#pragma once

#include "Algorithm.h"
#include <vector>

namespace vhx
{
    // Wavetable-Vorrat fuer die Algorithmen 4 bis 9: 8 Saetze mit je 8 Wellen, vier bandbegrenzte Stufen (Mips).
    // Wird einmal beim ersten Gebrauch berechnet (nicht im Audio-Thread: Algorithm::prepare ruft get() auf).
    //   Welle 0 ist dunkel (wenige Obertoene), Welle 7 hell; jeder Satz streut Amplituden und Phasen anders.
    class WaveBank
    {
    public:
        static constexpr int S = 8, W = 8, M = 4, L = 1024;

        static const WaveBank& get()
        {
            static const WaveBank bank;
            return bank;
        }

        // setPos 0..S-1, wavePos 0..W-1, ph 0..1, nf = Frequenz / Samplerate
        float read(float setPos, float wavePos, float ph, float nf) const
        {
            const int m = nf < 0.007f ? 0 : nf < 0.028f ? 1 : nf < 0.1125f ? 2 : 3;

            setPos = std::min(std::max(setPos, 0.0f), (float) (S - 1) - 0.0001f);
            wavePos = std::min(std::max(wavePos, 0.0f), (float) (W - 1) - 0.0001f);
            const int s0 = (int) setPos, w0 = (int) wavePos;
            const float sf = setPos - (float) s0, wf = wavePos - (float) w0;

            ph -= std::floor(ph);
            const float idx = ph * (float) L;
            const int i0 = std::min((int) idx, L - 1);
            const float fr = idx - (float) i0;

            auto tab = [&] (int s, int w) -> float
            {
                const float* p = &t[(((size_t) s * W + (size_t) w) * M + (size_t) m) * (L + 1) + (size_t) i0];
                return p[0] + fr * (p[1] - p[0]);
            };

            const float a = tab(s0, w0) + wf * (tab(s0, w0 + 1) - tab(s0, w0));
            if (sf < 0.0005f)
                return a;
            const float b = tab(s0 + 1, w0) + wf * (tab(s0 + 1, w0 + 1) - tab(s0 + 1, w0));
            return a + sf * (b - a);
        }

    private:
        WaveBank() : t((size_t) S * W * M * (L + 1), 0.0f)
        {
            static const int maxH[M] = { 64, 16, 4, 1 };
            constexpr int H = 64;

            for (int s = 0; s < S; ++s)
                for (int w = 0; w < W; ++w)
                {
                    float amp[H + 1], phs[H + 1];
                    const float alpha = 2.2f - 1.6f * (float) w / (float) (W - 1) + 0.5f * (util::hash01((uint32_t) (s * 31 + 7)) * 2.0f - 1.0f);
                    const float scatter = 0.15f + 0.85f * util::hash01((uint32_t) (s * 5 + 3));

                    for (int h = 1; h <= H; ++h)
                    {
                        float a = std::pow((float) h, -alpha) * (0.35f + 0.65f * util::hash01((uint32_t) (s * 977 + w * 131 + h * 17)));
                        if ((s % 3) == 1 && (h % 2) == 0) a *= 0.2f;    // Saetze mit betonten ungeraden Obertoenen
                        if ((s % 4) == 2 && (h % 3) == 0) a *= 0.3f;
                        amp[h] = a;
                        phs[h] = h == 1 ? 0.0f : util::twoPi * util::hash01((uint32_t) (s * 61 + w * 29 + h * 13)) * scatter;
                    }

                    float peak = 0.0f;
                    for (int m = 0; m < M; ++m)
                    {
                        float* tab = &t[(((size_t) s * W + (size_t) w) * M + (size_t) m) * (L + 1)];
                        for (int i = 0; i < L; ++i)
                        {
                            double acc = 0.0;
                            for (int h = 1; h <= maxH[m]; ++h)
                                acc += (double) amp[h] * std::sin(6.283185307179586 * (double) h * (double) i / (double) L + (double) phs[h]);
                            tab[i] = (float) acc;
                            if (m == 0) peak = std::max(peak, std::abs(tab[i]));
                        }
                        tab[L] = tab[0];
                    }

                    const float g = 1.0f / std::max(peak, 1.0e-6f);   // alle Stufen einer Welle mit demselben Faktor
                    float* base = &t[(((size_t) s * W + (size_t) w) * M) * (L + 1)];
                    for (int i = 0; i < M * (L + 1); ++i)
                        base[i] *= g;
                }
        }

        std::vector<float> t;
    };
}
