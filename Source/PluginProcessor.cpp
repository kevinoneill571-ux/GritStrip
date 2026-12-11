#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

//==============================================================================
// Parameter layout
//==============================================================================
namespace
{
String dbText (float v, int)   { return (v > 0.05f ? "+" : "") + String (v, 1) + " dB"; }
String hzText (float v, int)   { return v >= 1000.0f ? String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz" : String (roundToInt (v)) + " Hz"; }
String secText (float v, int)  { return v < 1.0f ? String (roundToInt (v * 1000.0f)) + " ms" : String (v, 2) + " s"; }
String msText (float v, int)   { return v < 1.0f ? String (v, 2) + " ms" : String (v, 1) + " ms"; }
String pctText (float v, int)  { return String (roundToInt (v)) + "%"; }

NormalisableRange<float> skewed (float lo, float hi, float centre)
{
    NormalisableRange<float> r (lo, hi);
    r.setSkewForCentre (centre);
    return r;
}

/** Console fader scale: position (0..1) <-> dB, piecewise linear through the
    printed scale marks. Bottom = -inf. */
constexpr float faderPos[] = { 0.00f, 0.04f, 0.12f, 0.22f, 0.34f, 0.50f, 0.62f, 0.75f, 0.87f, 0.95f, 1.00f };
constexpr float faderDb[]  = { -90.f, -60.f, -40.f, -30.f, -20.f, -10.f, -5.f,  0.f,   5.f,   10.f,  12.f };

float faderFrom0to1 (float, float, float p)
{
    p = jlimit (0.0f, 1.0f, p);
    for (int i = 1; i < 11; ++i)
        if (p <= faderPos[i])
            return jmap (p, faderPos[i - 1], faderPos[i], faderDb[i - 1], faderDb[i]);
    return 12.0f;
}

float faderTo0to1 (float, float, float db)
{
    db = jlimit (-90.0f, 12.0f, db);
    for (int i = 1; i < 11; ++i)
        if (db <= faderDb[i])
            return jmap (db, faderDb[i - 1], faderDb[i], faderPos[i - 1], faderPos[i]);
    return 1.0f;
}

std::unique_ptr<AudioParameterFloat> fparam (const char* id, const String& name, NormalisableRange<float> range,
                                             float def, std::function<String (float, int)> toText)
{
    return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, range, def,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (std::move (toText)));
}

std::unique_ptr<AudioParameterBool> bparam (const char* id, const String& name, bool def)
{
    return std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def);
}

std::unique_ptr<AudioParameterChoice> cparam (const char* id, const String& name, const StringArray& items, int def)
{
    return std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def);
}

struct SoloBus
{
    std::atomic<int> soloCount { 0 };
    std::atomic<int> clearGeneration { 0 };
};

SoloBus& soloBus()
{
    static SoloBus bus;
    return bus;
}
} // namespace

AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace ParamID;
    AudioProcessorValueTreeState::ParameterLayout l;

    // Input / console
    l.add (fparam (inTrim, "Input Trim", { -20.f, 20.f, 0.1f }, 0.f, dbText));
    l.add (bparam (phase, "Polarity Invert", false));
    l.add (cparam (consoleMode, "Console", { "Off", "E Grit", "B Grit" }, 1));
    l.add (fparam (drive, "Drive", { 0.f, 24.f, 0.1f }, 0.f, dbText));

    // Filters & EQ
    l.add (fparam (hpf, "HPF", skewed (16.f, 350.f, 70.f), 16.f,
                   [] (float v, int) { return v <= ParamRange::hpfOffBelow ? String ("Off") : hzText (v, 0); }));
    l.add (fparam (lpf, "LPF", skewed (3000.f, 22000.f, 9000.f), 22000.f,
                   [] (float v, int) { return v >= ParamRange::lpfOffAbove ? String ("Off") : hzText (v, 0); }));
    l.add (bparam (eqOn, "EQ In", true));
    l.add (bparam (eqE, "EQ E-Series", false));
    l.add (fparam (lfGain,  "LF Gain",  { -20.f, 20.f, 0.1f }, 0.f, dbText));
    l.add (fparam (lfFreq,  "LF Freq",  skewed (40.f, 600.f, 150.f), 100.f, hzText));
    l.add (bparam (lfBell,  "LF Bell", false));
    l.add (fparam (lmfGain, "LMF Gain", { -20.f, 20.f, 0.1f }, 0.f, dbText));
    l.add (fparam (lmfFreq, "LMF Freq", skewed (200.f, 2000.f, 630.f), 600.f, hzText));
    l.add (fparam (lmfQ,    "LMF Q",    skewed (0.5f, 2.5f, 1.1f), 1.0f, [] (float v, int) { return String (v, 2); }));
    l.add (fparam (hmfGain, "HMF Gain", { -20.f, 20.f, 0.1f }, 0.f, dbText));
    l.add (fparam (hmfFreq, "HMF Freq", skewed (600.f, 7000.f, 2000.f), 2000.f, hzText));
    l.add (fparam (hmfQ,    "HMF Q",    skewed (0.5f, 2.5f, 1.1f), 1.0f, [] (float v, int) { return String (v, 2); }));
    l.add (fparam (hfGain,  "HF Gain",  { -20.f, 20.f, 0.1f }, 0.f, dbText));
    l.add (fparam (hfFreq,  "HF Freq",  skewed (1500.f, 22000.f, 7000.f), 8000.f, hzText));
    l.add (bparam (hfBell,  "HF Bell", false));

    // Routing
    l.add (cparam (order, "Process Order", ProcessOrder::names, 0));
    l.add (bparam (filtersToSC, "Filters to Sidechain", false));
    l.add (bparam (eqToSC, "EQ to Sidechain", false));
    l.add (bparam (extSC, "External Sidechain", false));

    // Dynamics
    l.add (bparam (dynOn, "Dynamics In", true));
    l.add (fparam (compRatio, "Comp Ratio", skewed (1.f, ParamRange::ratioInf, 4.f), 4.f,
                   [] (float v, int) { return v >= ParamRange::ratioInf ? String ("Lim") : String (v, 1) + ":1"; }));
    l.add (fparam (compThresh, "Comp Threshold", { -30.f, 10.f, 0.1f }, 10.f, dbText));
    l.add (fparam (compRelease, "Comp Release", skewed (0.1f, 4.f, 0.6f), 0.3f, secText));
    l.add (bparam (compFast, "Comp Fast Attack", false));
    l.add (bparam (compPeak, "Comp Peak", false));
    l.add (fparam (compMix, "Comp Mix", { 0.f, 100.f, 1.f }, 100.f, pctText));
    l.add (fparam (gateRange, "Gate Range", { 0.f, 40.f, 0.1f }, 0.f,
                   [] (float v, int) { return v <= 0.01f ? String ("Off") : String (v, 1) + " dB"; }));
    l.add (fparam (gateThresh, "Gate Threshold", { -60.f, 10.f, 0.1f }, -40.f, dbText));
    l.add (fparam (gateHold, "Gate Hold", skewed (0.f, 4.f, 0.25f), 0.f, secText));
    l.add (fparam (gateRelease, "Gate Release", skewed (0.005f, 4.f, 0.3f), 0.1f, secText));
    l.add (bparam (gateFast, "Gate Fast Attack", false));
    l.add (bparam (gateExpand, "Gate Expand", false));

    // Drum gate: defaults are Ableton Live's "Gated Drums" Gate preset (switched out by default)
    l.add (bparam (dgOn, "Drum Gate In", false));
    l.add (fparam (dgThresh, "Drum Gate Threshold", { -60.f, 6.f, 0.1f }, -10.2f, dbText));
    l.add (fparam (dgReturn, "Drum Gate Return", { 0.f, 24.f, 0.1f }, 0.f, dbText));
    l.add (fparam (dgAttack, "Drum Gate Attack", skewed (0.02f, 150.f, 5.f), 0.02f, msText));
    l.add (fparam (dgHold, "Drum Gate Hold", skewed (0.f, 1000.f, 150.f), 262.95f, msText));
    l.add (fparam (dgRelease, "Drum Gate Release", skewed (1.f, 2000.f, 150.f), 30.98f, msText));
    l.add (fparam (dgFloor, "Drum Gate Floor", { ParamRange::floorInf, 0.f, 0.1f }, -75.f,
                   [] (float v, int) { return v <= ParamRange::floorInf ? String ("-inf") : String (v, 1) + " dB"; }));
    l.add (bparam (dgFlip, "Drum Gate Flip", false));
    l.add (cparam (dgLookahead, "Drum Gate Lookahead", { "0 ms", "1 ms", "10 ms" }, 0));
    l.add (cparam (dgKeyFilter, "Drum Gate Key Filter", { "Off", "LP", "BP", "HP" }, 0));
    l.add (fparam (dgKeyFreq, "Drum Gate Key Freq", skewed (30.f, 15000.f, 800.f), 800.f, hzText));
    l.add (bparam (dgExtKey, "Drum Gate External Key", false));
    l.add (bparam (dgListen, "Drum Gate Key Listen", false));

    // Channel / output
    l.add (fparam (width, "Width", { 0.f, 2.f, 0.01f }, 1.f, [] (float v, int) { return String (v, 2); }));
    l.add (fparam (pan, "Pan", { -100.f, 100.f, 1.f }, 0.f, [] (float v, int)
                   { const int p = roundToInt (v); return p == 0 ? String ("C") : (p < 0 ? "L" + String (-p) : "R" + String (p)); }));
    l.add (fparam (fader, "Fader Level", NormalisableRange<float> (ParamRange::faderInf, 12.f, faderFrom0to1, faderTo0to1), 0.f,
                   [] (float v, int) { return v <= ParamRange::faderInf + 0.1f ? String ("-inf") : dbText (v, 0); }));
    l.add (fparam (outTrim, "Output Trim", { -20.f, 20.f, 0.1f }, 0.f, dbText));
    l.add (bparam (solo, "Solo", false));
    l.add (bparam (cut, "Cut", false));
    l.add (bparam (soloSafe, "Solo Safe", false));
    l.add (bparam (scListen, "Sidechain Listen", false));

    l.add (bparam (hq, "HQ", true));
    l.add (bparam (bypass, "Bypass", false));
    return l;
}

//==============================================================================
// Factory presets
//==============================================================================
namespace
{
struct FactoryPreset { const char* name; std::vector<std::pair<const char*, float>> values; };

const std::vector<FactoryPreset>& factoryPresets()
{
    using namespace ParamID;
    static const std::vector<FactoryPreset> p {
        { "Init", {} },
        { "Kick - Punch & Knock", {
            { consoleMode, 1 }, { drive, 6 }, { hpf, 28 }, { eqE, 1 },
            { compRatio, 4 }, { compThresh, -12 }, { compRelease, 0.18f },
            { gateRange, 20 }, { gateThresh, -32 }, { gateHold, 0.06f }, { gateRelease, 0.15f }, { gateFast, 1 },
            { lfGain, 4 }, { lfFreq, 60 }, { lfBell, 1 },
            { lmfGain, -5 }, { lmfFreq, 380 }, { lmfQ, 1.3f },
            { hmfGain, 3.5f }, { hmfFreq, 4000 }, { hmfQ, 1.4f },
            { hfGain, 1.5f }, { hfFreq, 10000 } } },
        { "Snare - Crack", {
            { consoleMode, 1 }, { drive, 9 }, { hpf, 80 }, { eqE, 1 },
            { compRatio, 4 }, { compThresh, -10 }, { compRelease, 0.15f },
            { gateExpand, 1 }, { gateRange, 15 }, { gateThresh, -30 }, { gateRelease, 0.12f },
            { lmfGain, 2 }, { lmfFreq, 220 }, { lmfQ, 1.0f },
            { hmfGain, -2.5f }, { hmfFreq, 900 }, { hmfQ, 1.6f },
            { hfGain, 3 }, { hfFreq, 7000 } } },
        { "Toms - Tidy", {
            { consoleMode, 2 }, { drive, 6 }, { hpf, 55 }, { eqE, 1 },
            { gateRange, 30 }, { gateThresh, -30 }, { gateHold, 0.1f }, { gateRelease, 0.4f },
            { compRatio, 3 }, { compThresh, -8 }, { compRelease, 0.3f },
            { lmfGain, -4 }, { lmfFreq, 420 }, { lmfQ, 1.2f },
            { hmfGain, 3 }, { hmfFreq, 3500 }, { hmfQ, 1.2f } } },
        { "Overheads - Glue", {
            { consoleMode, 1 }, { drive, 3 }, { hpf, 120 },
            { compRatio, 2 }, { compThresh, -8 }, { compRelease, 0.4f },
            { lmfGain, -2 }, { lmfFreq, 500 }, { lmfQ, 0.8f },
            { hfGain, 2 }, { hfFreq, 12000 } } },
        { "Room - Smash", {
            { dgOn, 1 }, { dgThresh, -18 },
            { consoleMode, 2 }, { drive, 12 }, { hpf, 60 }, { lpf, 12000 }, { eqE, 1 },
            { compRatio, ParamRange::ratioInf }, { compThresh, -22 }, { compRelease, 0.1f },
            { compFast, 1 }, { compPeak, 1 }, { compMix, 60 },
            { hmfGain, 4 }, { hmfFreq, 2500 }, { hmfQ, 0.8f } } },
        { "Drum Bus - Grit", {
            { consoleMode, 1 }, { drive, 10 },
            { compRatio, 4 }, { compThresh, -10 }, { compRelease, 0.1f }, { compMix, 70 },
            { lfGain, 2 }, { lfFreq, 60 }, { hfGain, 2 }, { hfFreq, 8000 } } },
        { "Kick Ducks Bass (Ext S/C)", {
            { consoleMode, 0 }, { extSC, 1 }, { filtersToSC, 1 }, { lpf, 3000 },
            { compRatio, 6 }, { compThresh, -20 }, { compRelease, 0.15f }, { compFast, 1 } } },
        { "Gated Drums (Gate only)", { { dgOn, 1 }, { consoleMode, 0 } } },
    };
    return p;
}
} // namespace

//==============================================================================
GritStripProcessor::GritStripProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", AudioChannelSet::stereo(), false)),
      apvts (*this, &undoManager, "GritStrip", createParameterLayout())
{
    bypassParam = apvts.getParameter (ParamID::bypass);
    for (auto* p : getParameters())
        p->addListener (this);

    undoManager.setMaxNumberOfStoredUnits (0, 200);
    startTimerHz (10);
}

GritStripProcessor::~GritStripProcessor()
{
    stopTimer();
    for (auto* p : getParameters())
        p->removeListener (this);
    if (registeredSolo)
        --soloBus().soloCount;
}

bool GritStripProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    if (in != AudioChannelSet::mono() && in != AudioChannelSet::stereo()) return false;
    if (in.size() > out.size()) return false;   // mono, stereo and mono-to-stereo

    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != AudioChannelSet::mono() && sc != AudioChannelSet::stereo())
            return false;
    }
    return true;
}

void GritStripProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    using OS = kobdsp::Oversampler<float>;
    oversampler   = std::make_unique<OS> (1);
    scOversampler = std::make_unique<OS> (1);
    oversampler->prepare (2, samplesPerBlock);
    scOversampler->prepare (2, samplesPerBlock);

    baseRate = sampleRate;
    maxBlock = samplesPerBlock;
    scBuffer.setSize (2, samplesPerBlock);
    lookahead.prepare ((int) std::ceil (0.010 * sampleRate * 2.0) + 2);
    lookaheadBaseSamples = 0;

    hqActive = param (ParamID::hq) > 0.5f;
    configureRate (hqActive);
}

void GritStripProcessor::configureRate (bool hqOn)
{
    osFactor = hqOn ? 2 : 1;
    procRate = baseRate * osFactor;

    filters.prepare (procRate);
    scFiltersComp.prepare (procRate);
    scFiltersGate.prepare (procRate);
    eq.prepare (procRate);
    scEqComp.prepare (procRate);
    scEqGate.prepare (procRate);
    comp.prepare (procRate);
    gate.prepare (procRate);
    console.prepare (procRate);
    outDc.prepare (procRate);
    drumGate.prepare (procRate);
    lookahead.reset();
    if (oversampler != nullptr) { oversampler->reset(); scOversampler->reset(); }

    for (auto* s : { &inGain, &faderGain, &trimGain, &compMixAmt, &widthAmt, &bypassFade,
                     &dynFade, &eqFade, &dgFade, &muteFade, &panAmt, &driveGain })
        s->reset (procRate, 0.03);

    osLatency = (hqOn && oversampler != nullptr) ? roundToInt (oversampler->latencyInSamples()) : 0;
    setLatencySamples (osLatency + lookaheadBaseSamples);
    firstBlock = true;
}

void GritStripProcessor::updateDspParameters()
{
    using namespace ParamID;

    inGain.setTargetValue (grit::dbToGain (param (inTrim)));
    driveGain.setTargetValue (grit::dbToGain (param (drive)));
    const float fdb = param (fader);
    faderGain.setTargetValue (fdb <= ParamRange::faderInf + 0.1f ? 0.0f : grit::dbToGain (fdb));
    trimGain.setTargetValue (grit::dbToGain (param (outTrim)));
    compMixAmt.setTargetValue (param (compMix) * 0.01f);
    widthAmt.setTargetValue (param (width));
    panAmt.setTargetValue (param (pan) * 0.01f);
    bypassFade.setTargetValue (param (bypass) > 0.5f ? 1.0f : 0.0f);
    dynFade.setTargetValue (param (dynOn) > 0.5f ? 1.0f : 0.0f);
    eqFade.setTargetValue (param (eqOn) > 0.5f ? 1.0f : 0.0f);
    dgFade.setTargetValue (param (dgOn) > 0.5f ? 1.0f : 0.0f);

    const bool soloed = param (solo) > 0.5f;
    const bool muted = param (cut) > 0.5f
                    || (soloBus().soloCount.load() > 0 && ! soloed && param (soloSafe) < 0.5f);
    muteFade.setTargetValue (muted ? 0.0f : 1.0f);
    outputMuted.store (muted);

    phaseSign = param (phase) > 0.5f ? -1.0f : 1.0f;
    fToSC = param (filtersToSC) > 0.5f;
    eqToSC = param (ParamID::eqToSC) > 0.5f;
    scListen = param (ParamID::scListen) > 0.5f;
    dgListen = param (ParamID::dgListen) > 0.5f;
    dgExtKey = param (ParamID::dgExtKey) > 0.5f;
    orderIndex = jlimit (0, ProcessOrder::count - 1, roundToInt (param (order)));

    console.setMode ((grit::ConsoleGrit::Mode) roundToInt (param (consoleMode)));

    comp.setParams ({ param (compRatio), param (compThresh), param (compRelease),
                      param (compFast) > 0.5f, param (compPeak) > 0.5f });
    gate.setParams ({ param (gateRange), param (gateThresh), param (gateHold), param (gateRelease),
                      param (gateFast) > 0.5f, param (gateExpand) > 0.5f });

    {
        grit::DrumGate::Settings g;
        g.thresholdDb = param (dgThresh);  g.returnDb = param (dgReturn);
        g.attackMs = param (dgAttack);     g.holdMs = param (dgHold);   g.releaseMs = param (dgRelease);
        g.floorDb = param (dgFloor);       g.flip = param (dgFlip) > 0.5f;
        g.keyFilter = (grit::DrumGate::KeyFilter) roundToInt (param (dgKeyFilter));
        g.keyFreq = param (dgKeyFreq);
        drumGate.setParams (g);

        static constexpr double lookaheadMs[] = { 0.0, 1.0, 10.0 };
        const int la = roundToInt (lookaheadMs[jlimit (0, 2, roundToInt (param (dgLookahead)))] * 0.001 * baseRate);
        if (la != lookaheadBaseSamples)
        {
            lookaheadBaseSamples = la;
            lookahead.reset();
            setLatencySamples (osLatency + la);
        }
    }

    hpfTarget = param (hpf);
    lpfTarget = param (lpf);

    eqTarget = readEqSettings();
}

grit::ChannelEQ::Settings GritStripProcessor::readEqSettings() const
{
    using namespace ParamID;
    grit::ChannelEQ::Settings e;
    e.gType   = param (eqE) < 0.5f;
    e.lfGain  = param (lfGain);  e.lfFreq  = param (lfFreq);  e.lfBell = param (lfBell) > 0.5f;
    e.lmfGain = param (lmfGain); e.lmfFreq = param (lmfFreq); e.lmfQ   = param (lmfQ);
    e.hmfGain = param (hmfGain); e.hmfFreq = param (hmfFreq); e.hmfQ   = param (hmfQ);
    e.hfGain  = param (hfGain);  e.hfFreq  = param (hfFreq);  e.hfBell = param (hfBell) > 0.5f;
    return e;
}

GritStripProcessor::EqCurves GritStripProcessor::computeEqCurves (const std::vector<double>& freqs) const
{
    EqCurves c;
    const double rate = (baseRate > 0 ? baseRate : 48000.0) * (param (ParamID::hq) > 0.5f ? 2.0 : 1.0);

    grit::ChannelEQ e;
    e.prepare (rate);
    e.setParams (readEqSettings());

    grit::HighLowFilters f;
    f.prepare (rate);
    const float hp = param (ParamID::hpf), lp = param (ParamID::lpf);
    c.hpOn = hp > ParamRange::hpfOffBelow;
    c.lpOn = lp < ParamRange::lpfOffAbove;
    f.setParams (hp, c.hpOn, lp, c.lpOn);

    c.eqOn = param (ParamID::eqOn) > 0.5f;
    c.eqInPath = param (ParamID::eqToSC) < 0.5f;
    c.filtersInPath = param (ParamID::filtersToSC) < 0.5f;

    const size_t n = freqs.size();
    c.total.assign (n, 0.0f);
    c.filters.resize (n);
    for (auto& b : c.bands) b.resize (n);

    for (size_t i = 0; i < n; ++i)
    {
        c.filters[i] = (float) f.magnitudeDb (freqs[i]);
        double eqDb = 0.0;
        for (int b = 0; b < 4; ++b)
        {
            c.bands[(size_t) b][i] = (float) e.bandMagnitudeDb (b, freqs[i]);
            eqDb += c.bands[(size_t) b][i];
        }
        c.total[i] = (c.filtersInPath ? c.filters[i] : 0.0f)
                   + (c.eqOn && c.eqInPath ? (float) eqDb : 0.0f);
    }
    return c;
}

void GritStripProcessor::updateCoefficients (bool snap)
{
    // Glide knob values toward their targets once per sub-block so sweeps are zipper-free.
    constexpr float k = 0.15f;
    bool changed = snap;

    auto glideLin = [&] (float& cur, float target)
    {
        if (snap || std::abs (target - cur) < 1.0e-3f) { changed |= ! exactlyEqual (cur, target); cur = target; return; }
        cur += (target - cur) * k; changed = true;
    };
    auto glideLog = [&] (float& cur, float target)
    {
        if (snap || std::abs (target / cur - 1.0f) < 1.0e-4f) { changed |= ! exactlyEqual (cur, target); cur = target; return; }
        cur *= std::pow (target / cur, k); changed = true;
    };

    const bool hpOn = hpfTarget > ParamRange::hpfOffBelow;
    const bool lpOn = lpfTarget < ParamRange::lpfOffAbove;
    if (hpOn && ! hpfWasOn) hpfCur = std::max (hpfTarget, 16.0f);
    if (lpOn && ! lpfWasOn) lpfCur = lpfTarget;
    glideLog (hpfCur, hpfTarget);
    glideLog (lpfCur, lpfTarget);
    if (changed || hpOn != hpfWasOn || lpOn != lpfWasOn)
        for (auto* f : { &filters, &scFiltersComp, &scFiltersGate })
            f->setParams (hpfCur, hpOn, lpfCur, lpOn);
    hpfWasOn = hpOn; lpfWasOn = lpOn;

    changed = snap;
    if (eqCur.gType != eqTarget.gType || eqCur.lfBell != eqTarget.lfBell || eqCur.hfBell != eqTarget.hfBell)
        changed = true;
    eqCur.gType = eqTarget.gType; eqCur.lfBell = eqTarget.lfBell; eqCur.hfBell = eqTarget.hfBell;

    glideLin (eqCur.lfGain,  eqTarget.lfGain);  glideLog (eqCur.lfFreq,  eqTarget.lfFreq);
    glideLin (eqCur.lmfGain, eqTarget.lmfGain); glideLog (eqCur.lmfFreq, eqTarget.lmfFreq); glideLog (eqCur.lmfQ, eqTarget.lmfQ);
    glideLin (eqCur.hmfGain, eqTarget.hmfGain); glideLog (eqCur.hmfFreq, eqTarget.hmfFreq); glideLog (eqCur.hmfQ, eqTarget.hmfQ);
    glideLin (eqCur.hfGain,  eqTarget.hfGain);  glideLog (eqCur.hfFreq,  eqTarget.hfFreq);

    if (changed)
        for (auto* e : { &eq, &scEqComp, &scEqGate })
            e->setParams (eqCur);
}

void GritStripProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;

    const bool hqWanted = param (ParamID::hq) > 0.5f;
    if (hqWanted != hqActive)
    {
        hqActive = hqWanted;
        configureRate (hqActive);
    }

    auto mainIn  = getBusBuffer (buffer, true, 0);
    auto mainOut = getBusBuffer (buffer, false, 0);
    const int numCh = jmin (2, mainIn.getNumChannels());
    const int outCh = jmin (2, mainOut.getNumChannels());
    const int n = buffer.getNumSamples();
    if (numCh == 0 || n == 0 || n > maxBlock) return;

    updateDspParameters();

    // Sidechain input
    bool haveExt = false;
    if ((param (ParamID::extSC) > 0.5f || dgExtKey) && getBusCount (true) > 1 && getBus (true, 1)->isEnabled())
    {
        auto sc = getBusBuffer (buffer, true, 1);
        if (sc.getNumChannels() > 0)
        {
            haveExt = true;
            for (int ch = 0; ch < 2; ++ch)
                scBuffer.copyFrom (ch, 0, sc, jmin (ch, sc.getNumChannels() - 1), 0, n);
        }
    }
    const bool useExt = haveExt && param (ParamID::extSC) > 0.5f;
    const bool gateUseExt = haveExt && dgExtKey;

    // Meter helper: peak per side + summed RMS
    auto meter = [n] (AudioBuffer<float>& b, int chans, MeterData& m)
    {
        const float* l = b.getReadPointer (0);
        const float* r = b.getReadPointer (chans > 1 ? 1 : 0);
        float pl = 0, pr = 0; double sum = 0;
        for (int i = 0; i < n; ++i)
        {
            pl = jmax (pl, std::abs (l[i])); pr = jmax (pr, std::abs (r[i]));
            const float s = 0.5f * (l[i] + r[i]);
            sum += (double) s * s;
        }
        m.push (pl, pr, (float) std::sqrt (sum / n));
    };
    meter (mainIn, numCh, inMeter);

    dsp::AudioBlock<float> block (mainIn.getArrayOfWritePointers(), (size_t) numCh, (size_t) n);
    dsp::AudioBlock<float> scBlock (scBuffer.getArrayOfWritePointers(), 2, (size_t) n);
    auto up = hqActive ? dsp::AudioBlock<float> (oversampler->processUp (mainIn.getArrayOfReadPointers(), numCh, n), (size_t) numCh, (size_t) (n * 2))
                       : block;
    dsp::AudioBlock<float> scUp;
    if (haveExt) scUp = hqActive ? dsp::AudioBlock<float> (scOversampler->processUp (scBuffer.getArrayOfReadPointers(), 2, n), 2, (size_t) (n * 2))
                                 : scBlock;

    const int osN = (int) up.getNumSamples();
    float* data[2] = { up.getChannelPointer (0), up.getChannelPointer ((size_t) (numCh - 1)) };
    const float* scData[2] = { nullptr, nullptr };
    if (haveExt) { scData[0] = scUp.getChannelPointer (0); scData[1] = scUp.getChannelPointer (1); }

    const bool consoleOn = console.getMode() != grit::ConsoleGrit::Mode::off;
    const auto& blocks = ProcessOrder::blocks[orderIndex];
    const int laDelay = lookaheadBaseSamples * osFactor;
    float maxCompGr = 0.0f, maxGateGr = 0.0f, minDrumGate = 1.0f;

    constexpr int subBlock = 32;
    for (int start = 0; start < osN; start += subBlock)
    {
        updateCoefficients (firstBlock);
        firstBlock = false;
        const int end = jmin (osN, start + subBlock);

        for (int i = start; i < end; ++i)
        {
            float dry[2] {}, x[2] {}, dgKey[2] {}, scKey[2] {};
            const float ig = inGain.getNextValue() * phaseSign;
            const float dg = driveGain.getNextValue();

            for (int ch = 0; ch < numCh; ++ch)
            {
                dry[ch] = data[ch][i];
                x[ch] = console.processInput (dry[ch] * ig, dg, ch);
            }

            // Drum gate: detect on the undelayed signal, apply to the lookahead-delayed one
            float keyAbs = 0.0f;
            for (int ch = 0; ch < (gateUseExt ? 2 : numCh); ++ch)
            {
                dgKey[ch] = drumGate.filterKey (gateUseExt ? scData[ch][i] : x[ch], ch);
                keyAbs = jmax (keyAbs, std::abs (dgKey[ch]));
            }
            const float dgGain = drumGate.processDetector (keyAbs);
            const float gateGain = 1.0f + dgFade.getNextValue() * (dgGain - 1.0f);
            minDrumGate = jmin (minDrumGate, gateGain);
            for (int ch = 0; ch < numCh; ++ch)
            {
                lookahead.process (ch, laDelay, x[ch], dry[ch]);
                x[ch] *= gateGain;
            }
            lookahead.advance();

            const float ef = eqFade.getNextValue();
            const float df = dynFade.getNextValue();
            const float cm = compMixAmt.getNextValue();

            for (int b = 0; b < 3; ++b)
            {
                switch (blocks[b])
                {
                    case ProcessOrder::filters:
                        if (! fToSC)
                        {
                            filters.tick();
                            for (int ch = 0; ch < numCh; ++ch) x[ch] = filters.process (x[ch], ch);
                        }
                        break;

                    case ProcessOrder::eq:
                        if (! eqToSC)
                            for (int ch = 0; ch < numCh; ++ch) x[ch] += ef * (eq.process (x[ch], ch) - x[ch]);
                        break;

                    case ProcessOrder::dyn:
                    default:
                    {
                        // Compressor key: external or internal, through filters/EQ when moved to the sidechain
                        float detC = 0.0f, detG = 0.0f;
                        if (fToSC) scFiltersComp.tick();
                        for (int ch = 0; ch < (useExt ? 2 : numCh); ++ch)
                        {
                            float k = useExt ? scData[ch][i] : x[ch];
                            if (fToSC)  k = scFiltersComp.process (k, ch);
                            if (eqToSC) k += ef * (scEqComp.process (k, ch) - k);
                            scKey[ch] = k;
                            detC = jmax (detC, std::abs (k));
                        }
                        // Gate/expander has its own (always internal) sidechain
                        if (useExt)
                        {
                            if (fToSC) scFiltersGate.tick();
                            for (int ch = 0; ch < numCh; ++ch)
                            {
                                float k = x[ch];
                                if (fToSC)  k = scFiltersGate.process (k, ch);
                                if (eqToSC) k += ef * (scEqGate.process (k, ch) - k);
                                detG = jmax (detG, std::abs (k));
                            }
                        }
                        else detG = detC;

                        const float gc = comp.processDetector (detC);
                        const float gg = gate.processDetector (detG);
                        const float gr = comp.getGainReductionDb();
                        maxCompGr = jmin (maxCompGr, gr);
                        maxGateGr = jmin (maxGateGr, gate.getGainReductionDb());

                        for (int ch = 0; ch < numCh; ++ch)
                        {
                            float y = console.vcaColour (x[ch] * gc, gr);
                            y = (x[ch] + cm * (y - x[ch])) * gg;     // compressor mix, then gate
                            x[ch] += df * (y - x[ch]);
                        }
                        break;
                    }
                }
            }

            // Width (M/S) and pan (balance) for stereo channels
            const float w = widthAmt.getNextValue();
            const float p = panAmt.getNextValue();
            float gL = 1.0f, gR = 1.0f;
            if (numCh == 2)
            {
                const float m = 0.5f * (x[0] + x[1]);
                const float s = 0.5f * (x[0] - x[1]) * w;
                x[0] = m + s; x[1] = m - s;
                gL = p > 0.0f ? 1.0f - p : 1.0f;
                gR = p < 0.0f ? 1.0f + p : 1.0f;
            }

            const float fg = faderGain.getNextValue() * trimGain.getNextValue() * muteFade.getNextValue();
            const float bp = bypassFade.getNextValue();

            for (int ch = 0; ch < numCh; ++ch)
            {
                float wet = x[ch];
                if (consoleOn) wet = console.processOutput (outDc.process (wet, ch));
                if (scListen)      wet = scKey[ch];
                else if (dgListen) wet = dgKey[ch];

                const float strip = wet * fg * (ch == 0 ? gL : gR);
                data[ch][i] = strip + bp * (dry[ch] - strip);
            }
        }
    }

    if (hqActive) oversampler->processDown (mainIn.getArrayOfWritePointers(), numCh, n);

    // Mono in -> stereo out: constant-power pan, unity at centre
    if (numCh == 1 && outCh == 2)
    {
        const float pn = jlimit (-1.0f, 1.0f, param (ParamID::pan) * 0.01f);
        const float theta = (pn + 1.0f) * MathConstants<float>::pi * 0.25f;
        const float bp = bypassFade.getTargetValue();
        const float tL = jmap (bp, std::cos (theta) * MathConstants<float>::sqrt2, 1.0f);
        const float tR = jmap (bp, std::sin (theta) * MathConstants<float>::sqrt2, 1.0f);
        mainOut.copyFrom (1, 0, mainOut, 0, 0, n);
        mainOut.applyGainRamp (0, 0, n, m2sL, tL);
        mainOut.applyGainRamp (1, 0, n, m2sR, tR);
        m2sL = tL; m2sR = tR;
    }

    meter (mainOut, outCh, outMeter);
    compGrDb.store (jmin (maxCompGr, compGrDb.load()));
    gateGrDb.store (jmin (maxGateGr, gateGrDb.load()));
    drumGateDb.store (jmin (grit::gainToDb (minDrumGate), drumGateDb.load()));

    for (int ch = getTotalNumOutputChannels(); ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, n);
}

//==============================================================================
// Solo system
//==============================================================================
void GritStripProcessor::updateSoloState()
{
    auto& bus = soloBus();
    const int gen = bus.clearGeneration.load();
    if (gen != lastClearGeneration)
    {
        lastClearGeneration = gen;
        if (auto* p = apvts.getParameter (ParamID::solo); p != nullptr && p->getValue() > 0.5f)
            p->setValueNotifyingHost (0.0f);
    }

    const bool soloed = param (ParamID::solo) > 0.5f;
    if (soloed != registeredSolo)
    {
        bus.soloCount += soloed ? 1 : -1;
        registeredSolo = soloed;
    }
}

void GritStripProcessor::soloClearAll() { ++soloBus().clearGeneration; updateSoloState(); }
bool GritStripProcessor::isSoloActiveAnywhere() const { return soloBus().soloCount.load() > 0; }
void GritStripProcessor::timerCallback() { updateSoloState(); }

//==============================================================================
// Undo + preset dirty tracking
//==============================================================================
void GritStripProcessor::parameterValueChanged (int index, float)
{
    if (suppressDirty) return;
    if (auto* p = dynamic_cast<AudioProcessorParameterWithID*> (getParameters()[index]))
        if (! isChannelStateParam (p->paramID) && p->paramID != ParamID::hq)
            presetDirty = true;
}

void GritStripProcessor::parameterGestureChanged (int, bool gestureIsStarting)
{
    if (gestureIsStarting && MessageManager::existsAndIsCurrentThread())
        undoManager.beginNewTransaction();
}

template <typename Fn>
void GritStripProcessor::withoutDirtying (Fn&& fn)
{
    suppressDirty = true;
    fn();
    suppressDirty = false;
}

//==============================================================================
// Snapshots, presets, A/B
//==============================================================================
ValueTree GritStripProcessor::snapshot() const
{
    ValueTree t ("Snapshot");
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (p))
            if (! isChannelStateParam (rp->paramID) && rp->paramID != ParamID::hq)
                t.setProperty (rp->paramID, rp->convertFrom0to1 (rp->getValue()), nullptr);
    return t;
}

void GritStripProcessor::applySnapshot (const ValueTree& t, bool resetOthersToDefault)
{
    undoManager.beginNewTransaction();
    withoutDirtying ([&]
    {
        for (auto* p : getParameters())
            if (auto* rp = dynamic_cast<RangedAudioParameter*> (p))
            {
                if (isChannelStateParam (rp->paramID) || rp->paramID == ParamID::hq) continue;
                if (t.hasProperty (rp->paramID))
                    rp->setValueNotifyingHost (rp->convertTo0to1 ((float) t.getProperty (rp->paramID)));
                else if (resetOthersToDefault)
                    rp->setValueNotifyingHost (rp->getDefaultValue());
            }
    });
}

void GritStripProcessor::applyFactoryPreset (int index)
{
    ValueTree t ("Snapshot");
    for (auto& [id, value] : factoryPresets()[(size_t) index].values)
        t.setProperty (id, value, nullptr);
    applySnapshot (t, true);
}

File GritStripProcessor::getUserPresetFolder()
{
   #if JUCE_MAC
    return File::getSpecialLocation (File::userHomeDirectory).getChildFile ("Library/Audio/Presets/GritAudio/GritStrip");
   #else
    return File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("GritAudio/GritStrip Presets");
   #endif
}

std::vector<GritStripProcessor::PresetEntry> GritStripProcessor::getPresetList() const
{
    std::vector<PresetEntry> list;
    for (int i = 0; i < (int) factoryPresets().size(); ++i)
        list.push_back ({ String ("Factory/") + factoryPresets()[(size_t) i].name, true, i, {} });

    auto folder = getUserPresetFolder();
    auto files = folder.findChildFiles (File::findFiles, true, "*.gritpreset");
    files.sort();
    for (auto& f : files)
        list.push_back ({ f.getRelativePathFrom (folder).upToLastOccurrenceOf (".", false, false)
                              .replaceCharacter ('\\', '/'), false, -1, f });
    return list;
}

int GritStripProcessor::getCurrentPresetIndex() const
{
    auto list = getPresetList();
    for (int i = 0; i < (int) list.size(); ++i)
    {
        if (currentPresetFile != File() ? list[(size_t) i].file == currentPresetFile
                                        : (list[(size_t) i].factory && list[(size_t) i].factoryIndex == currentFactory))
            return i;
    }
    return -1;
}

void GritStripProcessor::loadPreset (int listIndex)
{
    auto list = getPresetList();
    if (! isPositiveAndBelow (listIndex, (int) list.size())) return;
    const auto& e = list[(size_t) listIndex];

    if (e.factory)
    {
        applyFactoryPreset (e.factoryIndex);
        currentFactory = e.factoryIndex;
        currentPresetFile = File();
        currentPresetName = factoryPresets()[(size_t) e.factoryIndex].name;
    }
    else
    {
        auto xml = parseXML (e.file);
        if (xml == nullptr) return;
        applySnapshot (ValueTree::fromXml (*xml), true);
        currentFactory = -1;
        currentPresetFile = e.file;
        currentPresetName = e.name;
    }
    presetDirty = false;
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

void GritStripProcessor::stepPreset (int delta)
{
    const int count = (int) getPresetList().size();
    if (count == 0) return;
    const int cur = getCurrentPresetIndex();
    loadPreset (((cur < 0 ? 0 : cur) + delta + count) % count);
}

bool GritStripProcessor::saveUserPreset (const String& relativeName)
{
    auto name = relativeName.trim().replaceCharacters ("\\:*?\"<>|", "_________");
    if (name.isEmpty()) return false;
    auto file = getUserPresetFolder().getChildFile (name + ".gritpreset");
    if (! file.getParentDirectory().createDirectory()) return false;
    auto xml = snapshot().createXml();
    if (xml == nullptr || ! xml->writeTo (file)) return false;

    currentPresetFile = file;
    currentFactory = -1;
    currentPresetName = name;
    presetDirty = false;
    return true;
}

void GritStripProcessor::revertPreset()
{
    const int idx = getCurrentPresetIndex();
    if (idx >= 0) loadPreset (idx);
}

bool GritStripProcessor::deleteCurrentPreset()
{
    if (! currentPresetFile.existsAsFile()) return false;   // factory presets can't be deleted
    if (! currentPresetFile.moveToTrash() && ! currentPresetFile.deleteFile()) return false;
    currentPresetFile = File();
    currentFactory = 0;
    currentPresetName = factoryPresets()[0].name;
    presetDirty = true;   // the sound on the channel no longer matches a preset
    return true;
}

void GritStripProcessor::selectSlot (int slot)
{
    slot = jlimit (0, 1, slot);
    if (slot == activeSlot) return;
    slots[activeSlot] = snapshot();
    activeSlot = slot;
    if (slots[slot].isValid()) applySnapshot (slots[slot], true);
    else                       slots[slot] = snapshot();
}

void GritStripProcessor::copySlot (int from, int to)
{
    from = jlimit (0, 1, from); to = jlimit (0, 1, to);
    if (from == to) return;
    auto src = (from == activeSlot || ! slots[from].isValid()) ? snapshot() : slots[from].createCopy();
    slots[to] = src;
    if (to == activeSlot) applySnapshot (src, true);
}

// Host program list (factory presets)
int GritStripProcessor::getNumPrograms() { return (int) factoryPresets().size(); }
int GritStripProcessor::getCurrentProgram() { return jmax (0, currentFactory); }
const String GritStripProcessor::getProgramName (int index)
{
    return isPositiveAndBelow (index, getNumPrograms()) ? String (factoryPresets()[(size_t) index].name) : String();
}
void GritStripProcessor::setCurrentProgram (int index)
{
    if (isPositiveAndBelow (index, getNumPrograms()))
        loadPreset (index);   // factory presets come first in the list
}

//==============================================================================
void GritStripProcessor::updateTrackProperties (const TrackProperties& props)
{
    const SpinLock::ScopedLockType lock (trackLock);
    trackName = props.name.value_or (String());
}

String GritStripProcessor::getTrackName() const
{
    const SpinLock::ScopedLockType lock (trackLock);
    return trackName;
}

AudioProcessorEditor* GritStripProcessor::createEditor() { return new GritStripEditor (*this); }

void GritStripProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("presetName", currentPresetName, nullptr);
    state.setProperty ("presetFile", currentPresetFile.getFullPathName(), nullptr);
    state.setProperty ("presetFactory", currentFactory, nullptr);
    state.setProperty ("presetDirty", presetDirty.load(), nullptr);
    state.setProperty ("abSlot", activeSlot, nullptr);
    state.setProperty ("eqZoom", eqDisplayRange, nullptr);
    state.removeChild (state.getChildWithName ("ABSlots"), nullptr);
    ValueTree ab ("ABSlots");
    for (int i = 0; i < 2; ++i)
    {
        ValueTree s ("Slot");
        if (slots[i].isValid()) s.appendChild (slots[i].createCopy(), nullptr);
        ab.appendChild (s, nullptr);
    }
    state.appendChild (ab, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void GritStripProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;

    auto state = ValueTree::fromXml (*xml);
    auto ab = state.getChildWithName ("ABSlots");
    for (int i = 0; i < 2 && i < ab.getNumChildren(); ++i)
    {
        auto snap = ab.getChild (i).getChild (0);
        slots[i] = snap.isValid() ? snap.createCopy() : ValueTree();
    }
    activeSlot = jlimit (0, 1, (int) state.getProperty ("abSlot", 0));
    eqDisplayRange = jlimit (3.0f, 30.0f, (float) state.getProperty ("eqZoom", 24.0f));
    currentPresetName = state.getProperty ("presetName", "Init").toString();
    currentPresetFile = File (state.getProperty ("presetFile", "").toString());
    if (! currentPresetFile.existsAsFile()) currentPresetFile = File();
    currentFactory = state.getProperty ("presetFactory", 0);
    state.removeChild (ab, nullptr);

    withoutDirtying ([&] { apvts.replaceState (state); });
    presetDirty = (bool) state.getProperty ("presetDirty", false);
    undoManager.clearUndoHistory();
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GritStripProcessor(); }
