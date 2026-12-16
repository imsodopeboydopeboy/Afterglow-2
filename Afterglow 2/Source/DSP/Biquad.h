#pragma once

#include <algorithm>
#include <cmath>

// Small, allocation-free biquad filters (RBJ cookbook) used all over the plugin.
// Coefficients are computed in double and the filter state is kept in double,
// which keeps low-frequency filters (80 Hz high-pass etc.) clean.

namespace afterglow
{
struct BiquadCoeffs
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
};

namespace biquad
{
    constexpr double pi = 3.14159265358979323846;

    inline double clampFreq (double sr, double f) { return std::clamp (f, 8.0, sr * 0.45); }

    inline BiquadCoeffs normalise (double b0, double b1, double b2, double a0, double a1, double a2)
    {
        return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
    }

    inline BiquadCoeffs lowPass (double sr, double f, double q)
    {
        const double w = 2.0 * pi * clampFreq (sr, f) / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        return normalise ((1 - c) * 0.5, 1 - c, (1 - c) * 0.5, 1 + al, -2 * c, 1 - al);
    }

    inline BiquadCoeffs highPass (double sr, double f, double q)
    {
        const double w = 2.0 * pi * clampFreq (sr, f) / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        return normalise ((1 + c) * 0.5, -(1 + c), (1 + c) * 0.5, 1 + al, -2 * c, 1 - al);
    }

    inline BiquadCoeffs peak (double sr, double f, double q, double gainDb)
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = 2.0 * pi * clampFreq (sr, f) / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        return normalise (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }

    inline BiquadCoeffs lowShelf (double sr, double f, double gainDb, double q = 0.7071)
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = 2.0 * pi * clampFreq (sr, f) / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        const double sq = 2.0 * std::sqrt (A) * al;
        return normalise (A * ((A + 1) - (A - 1) * c + sq),
                          2 * A * ((A - 1) - (A + 1) * c),
                          A * ((A + 1) - (A - 1) * c - sq),
                          (A + 1) + (A - 1) * c + sq,
                          -2 * ((A - 1) + (A + 1) * c),
                          (A + 1) + (A - 1) * c - sq);
    }

    inline BiquadCoeffs highShelf (double sr, double f, double gainDb, double q = 0.7071)
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = 2.0 * pi * clampFreq (sr, f) / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        const double sq = 2.0 * std::sqrt (A) * al;
        return normalise (A * ((A + 1) + (A - 1) * c + sq),
                          -2 * A * ((A - 1) + (A + 1) * c),
                          A * ((A + 1) + (A - 1) * c - sq),
                          (A + 1) - (A - 1) * c + sq,
                          2 * ((A - 1) - (A + 1) * c),
                          (A + 1) - (A - 1) * c - sq);
    }
} // namespace biquad

class Biquad
{
public:
    void setCoeffs (const BiquadCoeffs& c) noexcept { k = c; }
    void reset() noexcept { z1 = z2 = 0.0; }

    float process (float x) noexcept
    {
        const double in = (double) x;
        const double y = k.b0 * in + z1;
        z1 = k.b1 * in - k.a1 * y + z2;
        z2 = k.b2 * in - k.a2 * y;
        return (float) y;
    }

private:
    BiquadCoeffs k;
    double z1 = 0.0, z2 = 0.0;
};

// Two biquads, one per channel, sharing the same coefficients.
struct StereoBiquad
{
    Biquad f[2];

    void setCoeffs (const BiquadCoeffs& c) noexcept { f[0].setCoeffs (c); f[1].setCoeffs (c); }
    void reset() noexcept { f[0].reset(); f[1].reset(); }
    float process (int ch, float x) noexcept { return f[ch].process (x); }
};
} // namespace afterglow
