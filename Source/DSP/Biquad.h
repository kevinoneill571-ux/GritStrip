#pragma once

#include <cmath>
#include <algorithm>
#include <complex>

namespace grit
{
constexpr double kPi = 3.14159265358979323846;

inline float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g)  noexcept { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }

/** Transposed direct form II biquad, double precision state (stable for low
    corner frequencies at oversampled rates). Up to two channels. */
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1[2] {}, z2[2] {};

    void reset() noexcept { z1[0] = z1[1] = z2[0] = z2[1] = 0.0; }

    inline float process (float xf, int ch) noexcept
    {
        const double x = xf;
        const double y = b0 * x + z1[ch];
        z1[ch] = b1 * x - a1 * y + z2[ch];
        z2[ch] = b2 * x - a2 * y;
        return (float) y;
    }

    void setNormalised (double nb0, double nb1, double nb2, double a0, double na1, double na2) noexcept
    {
        const double inv = 1.0 / a0;
        b0 = nb0 * inv; b1 = nb1 * inv; b2 = nb2 * inv;
        a1 = na1 * inv; a2 = na2 * inv;
    }

    static double clampFreq (double f, double fs) noexcept { return std::clamp (f, 5.0, fs * 0.45); }

    void setIdentity() noexcept { b0 = 1; b1 = b2 = a1 = a2 = 0; }

    /** Magnitude (dB) of this exact digital filter at frequency f. */
    double magnitudeDb (double f, double fs) const noexcept
    {
        const double w = 2.0 * kPi * f / fs;
        const std::complex<double> z1 = std::polar (1.0, -w), z2 = z1 * z1;
        const auto h = (b0 + b1 * z1 + b2 * z2) / (1.0 + a1 * z1 + a2 * z2);
        return 20.0 * std::log10 (std::max (std::abs (h), 1.0e-12));
    }

    /** Anti-cramping design (magnitude-matched, after M. Vicanek, "Matched Second
        Order Digital Filters", 2016). The analog prototype
            H(s) = (n2 s^2 + n1 s + n0) / (d2 s^2 + d1 s + d0)
        uses frequencies in radians/sample. Poles are placed by impulse
        invariance; zeros are solved so the digital magnitude equals the analog
        one at DC, at Nyquist and at wMatch. Unlike the bilinear transform the
        response is not squashed toward Nyquist, so HF bells and shelves keep
        their analog shape without oversampling or added latency.
        Returns false (and leaves the filter untouched) when the poles are too
        close to Nyquist for impulse invariance; callers fall back to bilinear. */
    bool setMatched (double n2, double n1, double n0, double d2, double d1, double d0, double wMatch) noexcept
    {
        const double p = d1 / d2, q = d0 / d2;
        const double wp = std::sqrt (q), zeta = p / (2.0 * wp);
        if (wp * std::sqrt (std::max (0.0, 1.0 - zeta * zeta)) > 0.92 * kPi || wp > 1.6 * kPi)
            return false;

        const double e = std::exp (-zeta * wp);
        const double na1 = zeta <= 1.0 ? -2.0 * e * std::cos (wp * std::sqrt (1.0 - zeta * zeta))
                                       : -2.0 * e * std::cosh (wp * std::sqrt (zeta * zeta - 1.0));
        const double na2 = e * e;

        auto analogMag2 = [&] (double w)
        {
            const double nr = n0 - n2 * w * w, ni = n1 * w;
            const double dr = d0 - d2 * w * w, di = d1 * w;
            return (nr * nr + ni * ni) / (dr * dr + di * di);
        };

        const double A0 = (1 + na1 + na2) * (1 + na1 + na2);
        const double A1 = (1 - na1 + na2) * (1 - na1 + na2);
        const double A2 = -4.0 * na2;

        const double B0 = A0 * analogMag2 (0.0);
        const double B1 = A1 * analogMag2 (kPi);

        const double wm = std::clamp (wMatch, 1.0e-4, 0.95 * kPi);
        const double s = std::sin (wm * 0.5) * std::sin (wm * 0.5);
        const double phi0 = 1.0 - s, phi1 = s, phi2 = 4.0 * phi0 * phi1;
        const double T = analogMag2 (wm);
        const double B2 = (T * (A0 * phi0 + A1 * phi1 + A2 * phi2) - B0 * phi0 - B1 * phi1) / phi2;

        const double sB0 = std::sqrt (B0), sB1 = std::sqrt (B1);
        const double W = 0.5 * (sB0 + sB1);
        const double nb0 = 0.5 * (W + std::sqrt (std::max (0.0, W * W + B2)));
        if (nb0 <= 0.0) return false;

        b0 = nb0;
        b1 = 0.5 * (sB0 - sB1);
        b2 = -B2 / (4.0 * nb0);
        a1 = na1;
        a2 = na2;
        return true;
    }

    // --- Anti-cramped versions of the standard shapes (fall back to bilinear) ---

    void setPeakMatched (double f, double q, double gainDb, double fs) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2.0 * kPi * f / fs;
        if (! setMatched (1.0, A / q * w, w * w, 1.0, w / (A * q), w * w, w))
            setPeak (f, q, gainDb, fs);
    }

    void setLowShelfMatched (double f, double q, double gainDb, double fs) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0), sA = std::sqrt (A), w = 2.0 * kPi * f / fs;
        if (! setMatched (A, A * sA / q * w, A * A * w * w, A, sA / q * w, w * w, w))
            setLowShelf (f, q, gainDb, fs);
    }

    void setHighShelfMatched (double f, double q, double gainDb, double fs) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0), sA = std::sqrt (A), w = 2.0 * kPi * f / fs;
        if (! setMatched (A * A, A * sA / q * w, A * w * w, 1.0, sA / q * w, A * w * w, w))
            setHighShelf (f, q, gainDb, fs);
    }

    void setLowpassMatched (double f, double q, double fs) noexcept
    {
        const double w = 2.0 * kPi * f / fs;
        if (! setMatched (0.0, 0.0, w * w, 1.0, w / q, w * w, w))
            setLowpass (f, q, fs);
    }

    void setLowpass (double f, double q, double fs) noexcept
    {
        const double w = 2.0 * kPi * clampFreq (f, fs) / fs, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        setNormalised ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }

    void setHighpass (double f, double q, double fs) noexcept
    {
        const double w = 2.0 * kPi * clampFreq (f, fs) / fs, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        setNormalised ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }

    void setFirstOrderHighpass (double f, double fs) noexcept
    {
        const double k = std::tan (kPi * clampFreq (f, fs) / fs);
        setNormalised (1.0, -1.0, 0.0, 1.0 + k, k - 1.0, 0.0);
    }

    void setPeak (double f, double q, double gainDb, double fs) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = 2.0 * kPi * clampFreq (f, fs) / fs, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        setNormalised (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }

    void setLowShelf (double f, double q, double gainDb, double fs) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0), sA = std::sqrt (A);
        const double w = 2.0 * kPi * clampFreq (f, fs) / fs, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        setNormalised (A * ((A + 1) - (A - 1) * c + 2 * sA * al),
                       2 * A * ((A - 1) - (A + 1) * c),
                       A * ((A + 1) - (A - 1) * c - 2 * sA * al),
                       (A + 1) + (A - 1) * c + 2 * sA * al,
                       -2 * ((A - 1) + (A + 1) * c),
                       (A + 1) + (A - 1) * c - 2 * sA * al);
    }

    void setHighShelf (double f, double q, double gainDb, double fs) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0), sA = std::sqrt (A);
        const double w = 2.0 * kPi * clampFreq (f, fs) / fs, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        setNormalised (A * ((A + 1) + (A - 1) * c + 2 * sA * al),
                       -2 * A * ((A - 1) + (A + 1) * c),
                       A * ((A + 1) + (A - 1) * c - 2 * sA * al),
                       (A + 1) - (A - 1) * c + 2 * sA * al,
                       2 * ((A - 1) - (A + 1) * c),
                       (A + 1) - (A - 1) * c - 2 * sA * al);
    }
};

/** One-pole lowpass, per channel. */
struct OnePole
{
    float a = 0.0f, z[2] {};
    void setCutoff (double f, double fs) noexcept { a = (float) std::exp (-2.0 * kPi * f / fs); }
    void reset() noexcept { z[0] = z[1] = 0.0f; }
    inline float process (float x, int ch) noexcept { z[ch] = x + a * (z[ch] - x); return z[ch]; }
};

/** DC blocker (~5 Hz). */
struct DcBlocker
{
    float r = 0.9995f, x1[2] {}, y1[2] {};
    void prepare (double fs) noexcept { r = (float) std::exp (-2.0 * kPi * 5.0 / fs); reset(); }
    void reset() noexcept { x1[0] = x1[1] = y1[0] = y1[1] = 0.0f; }
    inline float process (float x, int ch) noexcept
    {
        const float y = x - x1[ch] + r * y1[ch];
        x1[ch] = x; y1[ch] = y;
        return y;
    }
};
} // namespace grit
