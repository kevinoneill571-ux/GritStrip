#pragma once

#include "Biquad.h"

namespace grit
{
inline float timeToCoef (double seconds, double fs) noexcept
{
    return (float) std::exp (-1.0 / (std::max (seconds, 1.0e-6) * fs));
}

/** Channel compressor: feed-forward VCA design, stereo-linked.
    - RMS detection (default) with an "over-easy" soft knee; PEAK switches to
      peak detection with a hard knee for more dramatic compression.
    - Auto attack is program-dependent (30 ms on gentle overshoot down to 3 ms on
      big transients); FAST ATTACK fixes it very short.
    - The threshold also sets automatic make-up gain. */
class ChannelCompressor
{
public:
    struct Settings
    {
        float ratio = 4.0f, thresholdDb = 0.0f, releaseS = 0.3f;
        bool fast = false, peak = false;
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        rmsCoef     = timeToCoef (0.005, fs);
        fastAttack  = timeToCoef (0.0002, fs);
        slowAttack  = timeToCoef (0.030, fs);
        quickAttack = timeToCoef (0.003, fs);
        reset();
    }

    void reset() { ms = 0.0f; grDb = 0.0f; }

    void setParams (const Settings& s)
    {
        ratio = s.ratio >= ParamRatioInf ? 100.0f : std::max (1.0f, s.ratio);
        thresh = s.thresholdDb;
        releaseCoef = timeToCoef (s.releaseS / 2.2, fs);   // ~release time to recover 90%
        fast = s.fast;
        peak = s.peak;
        knee = peak ? 0.0f : 10.0f;
        makeupDb = -0.5f * computeGr (0.0f);
    }

    /** Feed one sample of (linked) detector level. Returns the gain to apply (linear). */
    inline float processDetector (float scAbsMax) noexcept
    {
        float levelDb;
        if (peak)
            levelDb = gainToDb (scAbsMax);
        else
        {
            ms = scAbsMax * scAbsMax + rmsCoef * (ms - scAbsMax * scAbsMax);
            levelDb = 10.0f * std::log10 (std::max (ms, 1.0e-18f)) + 3.0f;   // sine RMS reads as peak
        }

        const float target = computeGr (levelDb);
        if (target < grDb)
        {
            float a;
            if (fast) a = fastAttack;
            else
            {
                const float depth = std::min (1.0f, (grDb - target) / 20.0f);
                a = slowAttack + (quickAttack - slowAttack) * depth;
            }
            grDb = target + a * (grDb - target);
        }
        else
            grDb = target + releaseCoef * (grDb - target);

        return dbToGain (grDb + makeupDb);
    }

    float getGainReductionDb() const noexcept { return grDb; }

    static constexpr float ParamRatioInf = 20.0f;

private:
    float computeGr (float x) const noexcept
    {
        const float over = x - thresh;
        float y;
        if (knee <= 0.0f)                     y = over > 0.0f ? thresh + over / ratio : x;
        else if (2.0f * over < -knee)         y = x;
        else if (2.0f * std::abs (over) <= knee)
        {
            const float t = over + knee * 0.5f;
            y = x + (1.0f / ratio - 1.0f) * t * t / (2.0f * knee);
        }
        else                                  y = thresh + over / ratio;
        return y - x;
    }

    double fs = 44100.0;
    float ratio = 4.0f, thresh = 0.0f, makeupDb = 0.0f, knee = 10.0f;
    float rmsCoef = 0, fastAttack = 0, slowAttack = 0, quickAttack = 0, releaseCoef = 0;
    bool fast = false, peak = false;
    float ms = 0.0f, grDb = 0.0f;
};

/** Gate / expander.
    - Gate (default): 40:1 downward expansion below threshold, floored at -RANGE,
      with hysteresis (opens at the threshold, closes 4 dB lower).
    - EXPAND: gentler 2:1 downward expansion.
    - Attack is a slew of 40 dB per 1.5 ms, or 40 dB per 100 us with FAST.
    - Release is a slew of 40 dB per RELEASE time, so it interacts with RANGE:
      a small range closes proportionally sooner.
    - HOLD delays the start of the release. */
class ChannelGate
{
public:
    struct Settings
    {
        float rangeDb = 0.0f, thresholdDb = -40.0f, holdS = 0.0f, releaseS = 0.1f;
        bool fast = false, expand = false;
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        envRelease = timeToCoef (0.005, fs);
        attackFast = (float) (40.0 / (0.0001 * fs));
        attackNorm = (float) (40.0 / (0.0015 * fs));
        reset();
    }

    void reset() { env = 0.0f; gDb = 0.0f; holdCounter = 0; open = true; }

    void setParams (const Settings& s)
    {
        range = std::max (0.0f, s.rangeDb);
        thresh = s.thresholdDb;
        holdSamples = (int) (s.holdS * fs);
        releaseStep = (float) (40.0 / (std::max (0.005f, s.releaseS) * fs));
        fast = s.fast;
        expand = s.expand;
    }

    inline float processDetector (float scAbsMax) noexcept
    {
        if (range <= 0.01f) { gDb = 0.0f; return 1.0f; }

        env = std::max (scAbsMax, env * envRelease);
        const float levelDb = gainToDb (env);

        float target;
        if (expand)
        {
            if (levelDb > thresh) holdCounter = holdSamples;
            else if (holdCounter > 0) --holdCounter;
            target = holdCounter > 0 ? 0.0f : std::max (-range, std::min (0.0f, levelDb - thresh));
        }
        else
        {
            if (levelDb > thresh)             { open = true; holdCounter = holdSamples; }
            else if (levelDb < thresh - 4.0f) open = false;
            if (! open && holdCounter > 0) --holdCounter;

            target = (open || holdCounter > 0) ? 0.0f
                                               : std::max (-range, std::min (0.0f, (levelDb - thresh) * 39.0f));
        }

        if (target > gDb)      gDb = std::min (target, gDb + (fast ? attackFast : attackNorm));
        else if (target < gDb) gDb = std::max (target, gDb - releaseStep);
        return dbToGain (gDb);
    }

    float getGainReductionDb() const noexcept { return gDb; }

private:
    double fs = 44100.0;
    float range = 0, thresh = -40, releaseStep = 0, envRelease = 0, attackFast = 0, attackNorm = 0;
    int holdSamples = 0, holdCounter = 0;
    bool fast = false, expand = false, open = true;
    float env = 0.0f, gDb = 0.0f;
};
} // namespace grit
