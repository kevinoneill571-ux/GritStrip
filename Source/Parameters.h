#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace ParamID
{
    // Input / console
    inline constexpr auto inTrim      = "inTrim";
    inline constexpr auto phase       = "phase";
    inline constexpr auto consoleMode = "consoleMode";   // 0 Off, 1 E grit, 2 B grit
    inline constexpr auto drive       = "drive";

    // Filters & EQ
    inline constexpr auto hpf         = "hpf";
    inline constexpr auto lpf         = "lpf";
    inline constexpr auto eqOn        = "eqOn";
    inline constexpr auto eqE         = "eqE";           // false = G-series (default), true = E-series
    inline constexpr auto lfGain      = "lfGain";
    inline constexpr auto lfFreq      = "lfFreq";
    inline constexpr auto lfBell      = "lfBell";
    inline constexpr auto lmfGain     = "lmfGain";
    inline constexpr auto lmfFreq     = "lmfFreq";
    inline constexpr auto lmfQ        = "lmfQ";
    inline constexpr auto hmfGain     = "hmfGain";
    inline constexpr auto hmfFreq     = "hmfFreq";
    inline constexpr auto hmfQ        = "hmfQ";
    inline constexpr auto hfGain      = "hfGain";
    inline constexpr auto hfFreq      = "hfFreq";
    inline constexpr auto hfBell      = "hfBell";

    // Routing
    inline constexpr auto order       = "order";         // see ProcessOrder
    inline constexpr auto filtersToSC = "filtersToSC";
    inline constexpr auto eqToSC      = "eqToSC";
    inline constexpr auto extSC       = "extSC";

    // Dynamics
    inline constexpr auto dynOn       = "dynOn";
    inline constexpr auto compRatio   = "compRatio";
    inline constexpr auto compThresh  = "compThresh";
    inline constexpr auto compRelease = "compRelease";
    inline constexpr auto compFast    = "compFast";
    inline constexpr auto compPeak    = "compPeak";
    inline constexpr auto compMix     = "compMix";
    inline constexpr auto gateRange   = "gateRange";
    inline constexpr auto gateThresh  = "gateThresh";
    inline constexpr auto gateHold    = "gateHold";
    inline constexpr auto gateRelease = "gateRelease";
    inline constexpr auto gateFast    = "gateFast";
    inline constexpr auto gateExpand  = "gateExpand";    // false = 40:1 gate, true = 2:1 expander

    // Drum gate (defaults = Ableton Live "Gated Drums" Gate preset)
    inline constexpr auto dgOn        = "dgOn";
    inline constexpr auto dgThresh    = "dgThresh";
    inline constexpr auto dgReturn    = "dgReturn";
    inline constexpr auto dgAttack    = "dgAttack";
    inline constexpr auto dgHold      = "dgHold";
    inline constexpr auto dgRelease   = "dgRelease";
    inline constexpr auto dgFloor     = "dgFloor";
    inline constexpr auto dgFlip      = "dgFlip";
    inline constexpr auto dgLookahead = "dgLookahead";   // 0 / 1 / 10 ms
    inline constexpr auto dgKeyFilter = "dgKeyFilter";   // Off / LP / BP / HP
    inline constexpr auto dgKeyFreq   = "dgKeyFreq";
    inline constexpr auto dgExtKey    = "dgExtKey";
    inline constexpr auto dgListen    = "dgListen";

    // Channel / output
    inline constexpr auto width       = "width";
    inline constexpr auto pan         = "pan";
    inline constexpr auto fader       = "fader";
    inline constexpr auto outTrim     = "outTrim";
    inline constexpr auto solo        = "solo";
    inline constexpr auto cut         = "cut";
    inline constexpr auto soloSafe    = "soloSafe";
    inline constexpr auto scListen    = "scListen";

    // Global
    inline constexpr auto hq          = "hq";
    inline constexpr auto bypass      = "bypass";
}

namespace ParamRange
{
    inline constexpr float hpfOffBelow = 16.5f;   // HPF knob fully CCW = off
    inline constexpr float lpfOffAbove = 21500.f; // LPF knob fully CW  = off
    inline constexpr float ratioInf    = 20.f;    // top of ratio knob = "limit"
    inline constexpr float floorInf    = -80.f;   // drum gate floor fully CCW = -inf
    inline constexpr float faderInf    = -90.f;   // fader fully down = -inf
}

/** Process order of the three movable blocks. EQ > DYN > FLT is not allowed
    (as on the console the filters can't follow the dynamics when the EQ is first). */
namespace ProcessOrder
{
    enum Block { filters = 0, eq = 1, dyn = 2 };
    inline constexpr int count = 5;
    inline constexpr int blocks[count][3] = {
        { filters, eq, dyn },   // default
        { filters, dyn, eq },
        { dyn, filters, eq },
        { eq, filters, dyn },
        { dyn, eq, filters },
    };
    inline const juce::StringArray names { "FLT > EQ > DYN", "FLT > DYN > EQ", "DYN > FLT > EQ",
                                           "EQ > FLT > DYN", "DYN > EQ > FLT" };

    /** Index of an order, or -1 if not allowed. */
    inline int find (const int (&o)[3])
    {
        for (int i = 0; i < count; ++i)
            if (blocks[i][0] == o[0] && blocks[i][1] == o[1] && blocks[i][2] == o[2]) return i;
        return -1;
    }
}

/** Parameters that belong to the mixer channel rather than the sound: presets
    and A/B leave them alone. */
inline bool isChannelStateParam (const juce::String& id)
{
    return id == ParamID::solo || id == ParamID::cut || id == ParamID::soloSafe
        || id == ParamID::bypass || id == ParamID::scListen || id == ParamID::dgListen;
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
