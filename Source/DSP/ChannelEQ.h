#pragma once

#include "Biquad.h"

namespace grit
{
/** Four-band console EQ with two voicings:

    G-series (default): proportional-Q mid bells (bandwidth tightens as gain
                        rises) and shelves with overshoot/undershoot past the corner.
    E-series:           constant-Q mid bells (narrower at low gains, good on drums)
                        and gentler shelves with no overshoot.

    All bands use the magnitude-matched ("anti-cramping") design, so HF bells
    keep their analog shape near Nyquist without oversampling.

    These are behavioural approximations of the two classic console EQ
    families, not circuit models. */
class ChannelEQ
{
public:
    struct Settings
    {
        bool  gType = false;
        float lfGain = 0, lfFreq = 100;  bool lfBell = false;
        float lmfGain = 0, lmfFreq = 600, lmfQ = 0.7f;
        float hmfGain = 0, hmfFreq = 2000, hmfQ = 0.7f;
        float hfGain = 0, hfFreq = 8000; bool hfBell = false;
    };

    void prepare (double sampleRate) { fs = sampleRate; reset(); }
    void reset() { for (auto& b : bands) b.reset(); }

    void setParams (const Settings& s)
    {
        const double shelfQ = s.gType ? 1.1 : 0.6;   // G overshoots; E is gentler and clean

        auto bellQ = [&] (float q, float gainDb)
        {
            if (! s.gType) return (double) q;
            // proportional Q: broad at small gains, tighter at large gains
            const double amt = std::min (1.0, std::abs ((double) gainDb) / 15.0);
            return q * (0.55 + 1.45 * amt);
        };

        // LF
        if (s.lfBell) bands[0].setPeakMatched (s.lfFreq, bellQ (0.8f, s.lfGain), s.lfGain, fs);
        else          bands[0].setLowShelfMatched (s.lfFreq, shelfQ, s.lfGain, fs);

        bands[1].setPeakMatched (s.lmfFreq, bellQ (s.lmfQ, s.lmfGain), s.lmfGain, fs);
        bands[2].setPeakMatched (s.hmfFreq, bellQ (s.hmfQ, s.hmfGain), s.hmfGain, fs);

        // HF
        if (s.hfBell) bands[3].setPeakMatched (s.hfFreq, bellQ (0.8f, s.hfGain), s.hfGain, fs);
        else          bands[3].setHighShelfMatched (s.hfFreq, shelfQ, s.hfGain, fs);
    }

    inline float process (float x, int ch) noexcept
    {
        // Bands at 0 dB are unity; always run them so filter state stays
        // continuous when a gain moves away from zero.
        for (int i = 0; i < 4; ++i)
            x = bands[i].process (x, ch);
        return x;
    }

    /** Exact response (dB) of one band (0 = LF ... 3 = HF) as currently designed. */
    double bandMagnitudeDb (int band, double f) const noexcept { return bands[band].magnitudeDb (f, fs); }

private:
    double fs = 44100.0;
    Biquad bands[4];
};
} // namespace grit
