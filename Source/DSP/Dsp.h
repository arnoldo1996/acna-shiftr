#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include "Core/Params.h"

namespace shiftr
{

//==============================================================================
struct SVF
{
    float g = 0.0f, k = 1.0f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;
    float ic1 = 0.0f, ic2 = 0.0f;

    void set (float cutoffHz, float q, double sr) noexcept
    {
        const float fc = juce::jlimit (10.0f, (float) (sr * 0.45), cutoffHz);
        g  = std::tan (juce::MathConstants<float>::pi * fc / (float) sr);
        k  = 1.0f / juce::jmax (0.05f, q);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    void reset() noexcept { ic1 = ic2 = 0.0f; }

    struct Out { float lp, hp, bp, notch, peak; };

    Out process (float x) noexcept
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        return { v2, x - k * v1 - v2, v1, x - k * v1, v2 - (x - k * v1 - v2) };
    }
};

//==============================================================================
struct OnePole
{
    float z = 0.0f, a = 0.5f;

    void setCutoff (float hz, double sr) noexcept
    {
        a = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * juce::jmax (1.0f, hz) / (float) sr);
        a = juce::jlimit (0.0001f, 1.0f, a);
    }
    void setTime (float ms, double sr) noexcept
    {
        a = 1.0f - std::exp (-1.0f / juce::jmax (0.05f, ms * 0.001f * (float) sr));
    }
    float lp (float x) noexcept { z += a * (x - z); return z; }
    float hp (float x) noexcept { return x - lp (x); }
    void  reset() noexcept { z = 0.0f; }
};

//==============================================================================
class DelayLine
{
public:
    void prepare (int maxSamples)
    {
        size = juce::jmax (4, maxSamples);
        buf.assign ((size_t) size, 0.0f);
        writePos = 0;
    }

    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); writePos = 0; }

    inline void write (float x) noexcept
    {
        buf[(size_t) writePos] = x;
        if (++writePos >= size) writePos = 0;
    }

    inline float at (int delaySamples) const noexcept
    {
        int p = writePos - 1 - delaySamples;
        while (p < 0) p += size;
        while (p >= size) p -= size;
        return buf[(size_t) p];
    }

    /** Catmull-Rom read; delaySamples >= 1. */
    inline float read (float delaySamples) const noexcept
    {
        const float d = juce::jmax (1.0f, delaySamples);
        const int   i = (int) d;
        const float f = d - (float) i;

        const float xm1 = at (i - 1);
        const float x0  = at (i);
        const float x1  = at (i + 1);
        const float x2  = at (i + 2);

        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);

        return ((c3 * f + c2) * f + c1) * f + x0;
    }

    int getSize() const noexcept { return size; }

private:
    std::vector<float> buf;
    int size = 0, writePos = 0;
};

//==============================================================================
struct Allpass
{
    float a = 0.5f;
    float x1 = 0.0f, y1 = 0.0f;

    void set (float coefficient) noexcept { a = juce::jlimit (-0.99f, 0.99f, coefficient); }
    void reset() noexcept { x1 = y1 = 0.0f; }
    inline float process (float x) noexcept
    {
        const float y = a * x + x1 - a * y1;
        x1 = x; y1 = y;
        return y;
    }
};

//==============================================================================
struct LFO
{
    double phase = 0.0;
    double inc = 0.0;

    void setRate (float hz, double sr) noexcept
    {
        inc = (double) hz / sr;
    }
    void reset (double p = 0.0) noexcept { phase = p; }

    inline float sine() noexcept
    {
        const float v = std::sin (juce::MathConstants<float>::twoPi * (float) phase);
        phase += inc; if (phase >= 1.0) phase -= std::floor (phase);
        return v;
    }
    inline float triangle() noexcept
    {
        const float p = (float) phase;
        const float v = 4.0f * std::abs (p - 0.5f) - 1.0f;
        phase += inc; if (phase >= 1.0) phase -= std::floor (phase);
        return -v;
    }
    inline float advance (float v) noexcept
    {
        phase += inc; if (phase >= 1.0) phase -= std::floor (phase);
        return v;
    }
};

//==============================================================================
struct Rng
{
    juce::uint32 s = 0x9E3779B9u;
    void seed (juce::uint32 v) noexcept { s = v ? v : 1u; }
    inline juce::uint32 next() noexcept { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    inline float uni() noexcept { return (float) (next() & 0xffffff) / 16777215.0f; }
    inline float bipolar() noexcept { return uni() * 2.0f - 1.0f; }
};

//==============================================================================
inline float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }
inline float softClip (float x) noexcept
{
    // rational tanh approximation, bounded and cheap
    const float ax = std::abs (x);
    const float y = x / (1.0f + ax);
    return juce::jlimit (-1.0f, 1.0f, y * 1.5f);
}
inline float fastTanh (float x) noexcept
{
    const float x2 = x * x;
    return juce::jlimit (-1.0f, 1.0f, x * (27.0f + x2) / (27.0f + 9.0f * x2));
}

} // namespace shiftr
