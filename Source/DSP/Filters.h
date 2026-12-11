#pragma once

#include <kobdsp/CutFilter.h>
#include <cmath>

namespace grit
{
/** Console-style filters from KobDSP: 18 dB/oct high-pass (3rd-order Butterworth),
    12 dB/oct low-pass (2nd-order Butterworth, anti-cramped so it keeps its analog shape near
    Nyquist without HQ). The processor glides the knobs and decides
    when each filter is switched out; KobDSP crossfades the switching so it never clicks.
    Call tick() once per sample, then process() for each channel. */
class HighLowFilters
{
public:
    HighLowFilters()
    {
        hp.setGlideMs (0.0);            // the processor already glides the knobs
        lp.setGlideMs (0.0);
        hp.setLowCutFadeHz (1.0e-6);    // and switches the filters out at the knob extremes,
        lp.setHighCutTop (1.0e12);      // so turn off KobDSP's own edge fades
        lp.setAntiCramp (true);
    }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        hp.prepare (fs, 2);
        lp.prepare (fs, 2);
        hpOn = lpOn = false;
        fresh = true;
        reset();
    }

    void reset() { hp.reset (hpOn, hpHz); lp.reset (lpOn, lpHz); }

    void setParams (float hpfHz, bool hpfEnabled, float lpfHz, bool lpfEnabled)
    {
        hpHz = hpfHz; hpOn = hpfEnabled;
        lpHz = lpfHz; lpOn = lpfEnabled;
        if (fresh) { reset(); fresh = false; }   // first settings after prepare: start there, no fade
    }

    inline void tick() noexcept { hp.tick (hpOn, hpHz); lp.tick (lpOn, lpHz); }

    inline float process (float x, int ch) noexcept
    {
        return (float) lp.process (ch, hp.process (ch, (double) x));
    }

    /** Exact response (dB) of the filters that are switched in. */
    double magnitudeDb (double f) const noexcept
    {
        using F = kobdsp::CutFilter;
        double db = 0.0;
        if (hpOn) db += 20.0 * std::log10 (F::magnitude (F::Type::lowCut, 3, f, hpHz, fs));
        if (lpOn) db += 20.0 * std::log10 (F::magnitude (F::Type::highCut, 2, f, lpHz, fs, true));
        return db;
    }

private:
    double fs = 44100.0, hpHz = 20.0, lpHz = 20000.0;
    kobdsp::CutFilter hp { kobdsp::CutFilter::Type::lowCut, 3 }, lp { kobdsp::CutFilter::Type::highCut, 2 };
    bool hpOn = false, lpOn = false, fresh = true;
};
} // namespace grit
