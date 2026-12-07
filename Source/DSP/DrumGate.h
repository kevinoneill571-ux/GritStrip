#pragma once

#include "Biquad.h"
#include <vector>

namespace grit
{
/** Drum gate in the style of a DAW gate device: threshold with Return
    (hysteresis), attack / hold / release as ramp times, Floor (attenuation when
    closed), Flip (inverted gating), lookahead and a filtered key.

    Defaults follow Ableton Live's "Gated Drums" Gate preset:
      threshold -10.2 dB, return 0 dB, attack 0.02 ms, hold 263 ms,
      release 31 ms, floor -75 dB, flip off, lookahead 0 ms, key EQ off. */
class DrumGate
{
public:
    enum class KeyFilter { off = 0, lowpass, bandpass, highpass };

    struct Settings
    {
        float thresholdDb = -10.2f, returnDb = 0.0f;
        float attackMs = 0.02f, holdMs = 262.95f, releaseMs = 30.98f;
        float floorDb = -75.0f;     // <= -80 means -inf
        bool flip = false;
        KeyFilter keyFilter = KeyFilter::off;
        float keyFreq = 800.0f;
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        envRelease = (float) std::exp (-1.0 / (0.010 * fs));
        reset();
    }

    void reset() { env = 0.0f; ramp = 0.0f; holdCounter = 0; open = false; keyEq.reset(); }

    void setParams (const Settings& s)
    {
        openLevel  = dbToGain (s.thresholdDb);
        closeLevel = dbToGain (s.thresholdDb - std::max (0.0f, s.returnDb));
        attackStep  = 1.0f / (float) std::max (1.0, s.attackMs * 0.001 * fs);
        releaseStep = 1.0f / (float) std::max (1.0, s.releaseMs * 0.001 * fs);
        holdSamples = (int) (s.holdMs * 0.001 * fs);
        floorGain = s.floorDb <= -80.0f ? 0.0f : dbToGain (s.floorDb);
        flip = s.flip;

        if (s.keyFilter != keyMode) keyEq.reset();
        keyMode = s.keyFilter;
        switch (keyMode)
        {
            case KeyFilter::lowpass:  keyEq.setLowpass  (s.keyFreq, 0.7071, fs); break;
            case KeyFilter::bandpass: setBandpass (s.keyFreq, 0.7071); break;
            case KeyFilter::highpass: keyEq.setHighpass (s.keyFreq, 0.7071, fs); break;
            case KeyFilter::off:      keyEq.setIdentity(); break;
        }
    }

    /** Filter one key sample (per channel) before detection; also what Listen plays. */
    inline float filterKey (float x, int ch) noexcept
    {
        return keyMode == KeyFilter::off ? x : keyEq.process (x, ch);
    }

    /** Feed the linked (max of channels) absolute key level; returns linear gain. */
    inline float processDetector (float keyAbs) noexcept
    {
        env = std::max (keyAbs, env * envRelease);

        if (env >= openLevel)        { open = true; holdCounter = holdSamples; }
        else if (env < closeLevel)
        {
            if (holdCounter > 0) --holdCounter;
            else open = false;
        }
        else if (open)               holdCounter = holdSamples;  // inside the Return window: stay open

        ramp = open ? std::min (1.0f, ramp + attackStep) : std::max (0.0f, ramp - releaseStep);

        const float openAmt = flip ? 1.0f - ramp : ramp;
        return floorGain + (1.0f - floorGain) * openAmt;
    }

    bool isOpen() const noexcept { return open; }

private:
    void setBandpass (double f, double q)
    {
        const double w = 2.0 * kPi * Biquad::clampFreq (f, fs) / fs, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        keyEq.setNormalised (al, 0.0, -al, 1 + al, -2 * c, 1 - al);
    }

    double fs = 44100.0;
    Biquad keyEq;
    KeyFilter keyMode = KeyFilter::off;
    float openLevel = 0.3f, closeLevel = 0.3f, attackStep = 1, releaseStep = 1, floorGain = 0, envRelease = 0;
    int holdSamples = 0, holdCounter = 0;
    bool flip = false, open = false;
    float env = 0.0f, ramp = 0.0f;
};

/** Simple multi-channel delay used for gate lookahead (audio + dry path). */
class LookaheadDelay
{
public:
    void prepare (int maxDelaySamples)
    {
        size = maxDelaySamples + 1;
        for (auto& b : buf) b.assign ((size_t) size * 2, 0.0f);   // [audio, dry] interleaved
        write = 0;
    }
    void reset() { for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f); write = 0; }

    /** Pushes (x, dry) for a channel and returns the values from `delay` samples ago. */
    inline void process (int ch, int delay, float& x, float& dry) noexcept
    {
        auto& b = buf[ch];
        b[(size_t) write * 2] = x;
        b[(size_t) write * 2 + 1] = dry;
        if (delay <= 0) return;
        int r = write - delay;
        if (r < 0) r += size;
        x = b[(size_t) r * 2];
        dry = b[(size_t) r * 2 + 1];
    }
    void advance() noexcept { if (++write >= size) write = 0; }

private:
    std::vector<float> buf[2];
    int size = 1, write = 0;
};
} // namespace grit
