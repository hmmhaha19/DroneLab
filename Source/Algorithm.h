#pragma once

#include <cstdint>
#include <cmath>

namespace vhx
{
    // Parameters shared by all algorithms. Each algorithm interprets them in its own way.
    struct AlgoParams
    {
        float seed = 0.5f;      // 0..1  random state / pattern
        float scan = 0.5f;      // 0..1  timbre position
        float morph = 0.5f;     // 0..1  structure blend
        float fuse = 0.0f;      // 0..1  coupling between voices / channels
        float crossMod = 0.0f;  // 0..1  cross modulation depth
        float detune = 0.3f;    // 0..1  detune / spread
        float random = 0.0f;    // 0..1  random modulation
        float freq = 55.0f;     // Hz    from MIDI note
        bool gate = false;      // note / drone gate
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

        inline uint32_t seedToInt(float seed) { return (uint32_t) (seed * 65535.0f) + 1u; }
    }

    class Algorithm
    {
    public:
        virtual ~Algorithm() = default;

        virtual void prepare(double sampleRate, int /*maxBlock*/) { sr = (float) sampleRate; reset(); }
        virtual void reset() {}
        virtual const char* getName() const = 0;

        // inL/inR: external audio input (silence if no input bus is active).
        virtual void process(const float* inL, const float* inR,
                             float* outL, float* outR,
                             int numSamples, const AlgoParams& p) = 0;

    protected:
        float sr = 44100.0f;
    };
}
