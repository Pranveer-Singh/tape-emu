#pragma once
// Plain C++ DSP (no JUCE dependency) so it can be unit-tested anywhere.
#include <cmath>
#include <cstdint>
#include <vector>
#include <algorithm>

namespace tape
{
constexpr double kPi = 3.14159265358979323846;

struct Params
{
    float driveDb   = 6.0f;     // 0..24
    float wow       = 0.25f;    // 0..1
    float flutter   = 0.25f;    // 0..1
    float toneHz    = 12000.0f; // 2000..20000
    float noise     = 0.1f;     // 0..1
    float mix       = 1.0f;     // 0..1
    float outputDb  = 0.0f;     // -12..12
};

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void setLowpass (double sr, double f, double q)
    {
        f = std::min (f, sr * 0.45);
        const double w = 2.0 * kPi * f / sr, c = std::cos (w), s = std::sin (w), al = s / (2.0 * q);
        const double a0 = 1.0 + al;
        b0 = (float) (((1.0 - c) / 2.0) / a0);
        b1 = (float) ((1.0 - c) / a0);
        b2 = b0;
        a1 = (float) ((-2.0 * c) / a0);
        a2 = (float) ((1.0 - al) / a0);
    }
    void setPeaking (double sr, double f, double q, double gainDb)
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = 2.0 * kPi * f / sr, c = std::cos (w), s = std::sin (w), al = s / (2.0 * q);
        const double a0 = 1.0 + al / A;
        b0 = (float) ((1.0 + al * A) / a0);
        b1 = (float) ((-2.0 * c) / a0);
        b2 = (float) ((1.0 - al * A) / a0);
        a1 = b1;
        a2 = (float) ((1.0 - al / A) / a0);
    }
    float process (float x)
    {   // transposed direct form II
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() { z1 = z2 = 0; }
};

class TapeChannel
{
public:
    void prepare (double sampleRate, uint32_t seed)
    {
        sr = sampleRate;
        centreDelay = (int) std::ceil (0.004 * sr);            // 4 ms centre delay
        int size = 1;
        while (size < centreDelay * 2 + 8) size <<= 1;
        buffer.assign ((size_t) size, 0.0f);
        mask = size - 1;
        writePos = 0;
        rng = seed ? seed : 1u;
        wowPhase     = (double) (rng % 1000) / 1000.0;
        flutterPhase = (double) ((rng / 7) % 1000) / 1000.0;
        dcX = dcY = 0; hissLp = 0; driftState = 0;
        bump.setPeaking (sr, 70.0, 0.8, 2.5);
        bump.reset(); lp.reset();
        dcCoeff = (float) std::exp (-2.0 * kPi * 10.0 / sr);
        setTone (12000.0f);
    }

    int latencySamples() const { return centreDelay; }

    void setTone (float hz)
    {
        if (hz != lastTone) { lp.setLowpass (sr, hz, 0.707); lastTone = hz; }
    }

    float process (float in, const Params& p)
    {
        setTone (p.toneHz);

        // --- write to delay line
        buffer[(size_t) writePos] = in;

        // --- wow (slow ~0.6 Hz) + flutter (~8 Hz) + slow random drift
        const double wowRate = 0.6, flutRate = 8.0;
        wowPhase += wowRate / sr;      if (wowPhase >= 1.0)     wowPhase -= 1.0;
        flutterPhase += flutRate / sr; if (flutterPhase >= 1.0) flutterPhase -= 1.0;
        driftState += 0.0005f * (nextNoise() - driftState);  // low-passed noise
        const double wowMs     = 1.2 * p.wow;
        const double flutterMs = 0.25 * p.flutter;
        const double modSamp = (wowMs * std::sin (2.0 * kPi * wowPhase)
                              + flutterMs * std::sin (2.0 * kPi * flutterPhase)
                              + 0.3 * wowMs * driftState * 8.0) * 0.001 * sr;

        const double readPos = (double) writePos - ((double) centreDelay + modSamp);
        const double fl = std::floor (readPos);
        const float frac = (float) (readPos - fl);
        const int i0 = (int) fl;
        const float a = buffer[(size_t) (i0 & mask)];
        const float b = buffer[(size_t) ((i0 + 1) & mask)];
        float wet = a + frac * (b - a);                          // linear interp
        const float dry = buffer[(size_t) ((writePos - centreDelay) & mask)]; // latency-matched dry
        writePos = (writePos + 1) & mask;

        // --- saturation (asymmetric tanh => even + odd harmonics)
        const float g = std::pow (10.0f, p.driveDb / 20.0f);
        const float bias = 0.12f;
        wet = std::tanh (wet * g + bias) - std::tanh (bias);
        wet /= std::sqrt (g);                                     // partial level compensation

        // --- DC blocker (bias creates DC)
        const float y = wet - dcX + dcCoeff * dcY;
        dcX = wet; dcY = y; wet = y;

        // --- head bump + HF rolloff
        wet = bump.process (wet);
        wet = lp.process (wet);

        // --- hiss: high-passed white noise, up to about -48 dB
        const float n = nextNoise();
        hissLp += 0.3f * (n - hissLp);
        const float hiss = (n - hissLp) * p.noise * 0.004f;
        wet += hiss;

        const float out = dry * (1.0f - p.mix) + wet * p.mix;
        return out * std::pow (10.0f, p.outputDb / 20.0f);
    }

private:
    float nextNoise()
    {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;   // xorshift32
        return (float) ((double) rng / 2147483648.0 - 1.0);
    }

    double sr = 44100.0;
    int centreDelay = 176, mask = 255, writePos = 0;
    std::vector<float> buffer;
    uint32_t rng = 1;
    double wowPhase = 0, flutterPhase = 0;
    float driftState = 0, dcX = 0, dcY = 0, dcCoeff = 0.999f, hissLp = 0, lastTone = -1;
    Biquad bump, lp;
};
} // namespace tape
