#pragma once

#include <cstdint>
#include <cmath>

namespace vhx
{
    // Panel parameters seen by the generator algorithms (all 0..1, bipolar ones have 0.5 as neutral).
    struct AlgoParams
    {
        float seed = 0.5f;   // manual randomisation scan
        float scan = 0.5f;   // algorithm-specific timbre / randomisation scan
        float morph = 0.5f;  // generator timbral scan
        float fuse = 0.5f;   // algorithm-dependent, bipolar (CCW / CW behaviours)
        float warp = 0.5f;   // cross-modulation type/amount, bipolar
        float span = 0.5f;   // oscillator spread / tuning, bipolar
        float freq = 55.0f;  // BASIS: root frequency in Hz
    };

    namespace util
    {
        constexpr float twoPi = 6.283185307179586f;

        inline uint32_t hash(uint32_t x)
        {
            x ^= x >> 16; x *= 0x7feb352dU;
            x ^= x >> 15; x *= 0x846ca68bU;
            x ^= x >> 16;
            return x;
        }

        inline float hash01(uint32_t x) { return (float) (hash(x) >> 8) * (1.0f / 16777216.0f); }

        // xorshift32 -> 0..1
        inline float rand01(uint32_t& s)
        {
            s ^= s << 13; s ^= s >> 17; s ^= s << 5;
            return (float) (s >> 8) * (1.0f / 16777216.0f);
        }

        inline float polyBlep(float t, float dt)
        {
            if (t < dt)         { t /= dt;               return t + t - t * t - 1.0f; }
            if (t > 1.0f - dt)  { t = (t - 1.0f) / dt;   return t * t + t + t + 1.0f; }
            return 0.0f;
        }

        inline float wrap01(float x) { return x - std::floor(x); }

        // pulse(0) -> saw(0.5) -> sine(1) waveform scan
        inline float scanWave(float ph, float dt, float pos)
        {
            const float sine = std::sin(twoPi * ph);
            const float saw = (2.0f * ph - 1.0f) - polyBlep(ph, dt);
            if (pos >= 0.5f)
            {
                const float t = (pos - 0.5f) * 2.0f;
                return saw * (1.0f - t) + sine * t;
            }
            const float pulse = (ph < 0.5f ? 1.0f : -1.0f) + polyBlep(ph, dt) - polyBlep(wrap01(ph + 0.5f), dt);
            const float t = pos * 2.0f;
            return pulse * (1.0f - t) + saw * t;
        }
    }

    // A generator algorithm. Produces the stereo oscillator signal only;
    // filter, VCA and the delay/reverb processor are shared and live in the plugin.
    class Algorithm
    {
    public:
        virtual ~Algorithm() = default;

        virtual void prepare(double sampleRate, int /*maxBlock*/) { sr = (float) sampleRate; reset(); }
        virtual void reset() {}
        virtual const char* getName() const = 0;

        virtual void process(float* outL, float* outR, int numSamples, const AlgoParams& p) = 0;

        // hints for the shared stages
        virtual float procDiffusion() const { return 0.25f; }                        // 0 = metallic "dungeon", 1 = diffuse "reflekta"
        virtual float procAudioMod(const AlgoParams&) const { return 0.0f; }         // audio-rate delay modulation
        virtual float resoBoost(const AlgoParams&) const { return 0.0f; }            // extra filter resonance

    protected:
        float sr = 44100.0f;
    };
}
