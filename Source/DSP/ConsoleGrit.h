#pragma once

#include "Biquad.h"

namespace grit
{
/** "4000-series" console colour. Three places a large-format console adds grit:

    1. Input stage (mic/line amp + transformer) — driven by the Drive knob.
    2. The VCA in the dynamics section — adds a little 2nd harmonic that grows
       with gain reduction (see vcaColour()).
    3. Output op-amps — a hard-ish clip only reached when you run very hot
       (+9 dBFS, the equivalent of +27 dBu with 0 dBFS = +18 dBu).

    Two voicings:
      E — pre-emphasised, mostly odd-order bite with a touch of even order:
          the aggressive, forward upper-mid crunch drum engineers reach for.
      B — earlier, warmer console: the input transformer saturates the low end
          first, more 2nd harmonic, slightly softened top.

    Drive is level-compensated: turning it up adds harmonics and density, not
    loudness. Run this stage oversampled. */
class ConsoleGrit
{
public:
    enum class Mode { off = 0, e = 1, b = 2 };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        emphasisLp.setCutoff (2500.0, fs);
        deemphasisLp.setCutoff (2500.0, fs);
        transformerLp.setCutoff (180.0, fs);
        topRollOff.setCutoff (std::min (26000.0, fs * 0.4), fs);
        dc.prepare (fs);
        reset();
    }

    void reset()
    {
        emphasisLp.reset(); deemphasisLp.reset(); transformerLp.reset(); topRollOff.reset(); dc.reset();
    }

    void setMode (Mode m) noexcept { if (m != mode) reset(); mode = m; }
    Mode getMode() const noexcept { return mode; }

    /** driveGain: linear gain into the input stage (already smoothed). */
    inline float processInput (float x, float driveGain, int ch) noexcept
    {
        if (mode == Mode::off) return x;

        const float u = x * driveGain * kInvClip;
        float y;

        if (mode == Mode::e)
        {
            // pre-emphasis (~+3 dB above 2.5 kHz) so the top end hits the curve first
            const float ue = u + 0.4f * (u - emphasisLp.process (u, ch));
            float s = asymTanh (ue, 0.06f);
            // de-emphasis restores overall tone, leaves the harmonic edge
            s = s - (0.4f / 1.4f) * (s - deemphasisLp.process (s, ch));
            y = s;
        }
        else
        {
            // transformer: low band saturates harder than the rest
            const float lo = transformerLp.process (u, ch);
            const float hi = u - lo;
            const float loSat = asymTanh (lo * 1.8f, 0.15f) / 1.8f;
            y = asymTanh (loSat + hi, 0.12f);
            y = topRollOff.process (y, ch);
        }

        y = dc.process (y, ch);
        return y * kClip / driveGain;
    }

    /** VCA colour: even-order distortion proportional to gain-reduction depth. */
    inline float vcaColour (float y, float grDb) const noexcept
    {
        if (mode == Mode::off || grDb > -0.1f) return y;
        const float depth = std::min (1.0f, -grDb / 20.0f);
        const float k = (mode == Mode::b ? 0.06f : 0.035f) * depth;
        return y + k * y * y;   // DC from this is removed by the output DC blocker
    }

    /** Op-amp rail clip at roughly +9 dBFS. */
    inline float processOutput (float x) const noexcept
    {
        if (mode == Mode::off) return x;
        const float u = x * kInvClip;
        const float u2 = u * u;
        return kClip * u / std::sqrt (std::sqrt (1.0f + u2 * u2));
    }

private:
    static inline float asymTanh (float u, float bias) noexcept
    {
        // slope 1 at the origin; bias introduces even harmonics
        const float tb = std::tanh (bias);
        return (std::tanh (u + bias) - tb) / (1.0f - tb * tb);
    }

    static constexpr float kClip = 2.8f;           // +9 dBFS
    static constexpr float kInvClip = 1.0f / kClip;

    double fs = 44100.0;
    Mode mode = Mode::off;
    OnePole emphasisLp, deemphasisLp, transformerLp, topRollOff;
    DcBlocker dc;
};
} // namespace grit
