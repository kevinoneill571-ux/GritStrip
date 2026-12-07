#pragma once

#include "Biquad.h"

namespace grit
{
/** Console-style filters: 18 dB/oct high-pass (3rd-order Butterworth),
    12 dB/oct low-pass. Knob extremes switch each filter out. */
class HighLowFilters
{
public:
    void prepare (double sampleRate) { fs = sampleRate; reset(); hpOn = lpOn = false; }

    void reset() { hp1.reset(); hp2.reset(); lp.reset(); }

    void setParams (float hpfHz, bool hpfEnabled, float lpfHz, bool lpfEnabled)
    {
        if (hpfEnabled)
        {
            // 3rd-order Butterworth = 1st-order section + 2nd-order section with Q = 1
            hp1.setFirstOrderHighpass (hpfHz, fs);
            hp2.setHighpass (hpfHz, 1.0, fs);
        }
        if (hpfEnabled != hpOn) { hp1.reset(); hp2.reset(); }
        hpOn = hpfEnabled;

        if (lpfEnabled)
            lp.setLowpassMatched (lpfHz, 0.7071, fs);   // anti-cramped near Nyquist
        if (lpfEnabled != lpOn) lp.reset();
        lpOn = lpfEnabled;
    }

    inline float process (float x, int ch) noexcept
    {
        if (hpOn) x = hp2.process (hp1.process (x, ch), ch);
        if (lpOn) x = lp.process (x, ch);
        return x;
    }

    /** Exact response (dB) of the filters that are switched in. */
    double magnitudeDb (double f) const noexcept
    {
        double db = 0.0;
        if (hpOn) db += hp1.magnitudeDb (f, fs) + hp2.magnitudeDb (f, fs);
        if (lpOn) db += lp.magnitudeDb (f, fs);
        return db;
    }

private:
    double fs = 44100.0;
    Biquad hp1, hp2, lp;
    bool hpOn = false, lpOn = false;
};
} // namespace grit
