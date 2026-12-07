// Headless checks for the GritStrip signal path.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <cstdio>

using namespace juce;

namespace
{
constexpr double fs = 48000.0;
constexpr int blockSize = 256;
int failures = 0;

void check (bool ok, const String& what)
{
    std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what.toRawUTF8());
    if (! ok) ++failures;
}

void set (GritStripProcessor& p, const char* id, float value)
{
    auto* rp = p.apvts.getParameter (id);
    rp->setValueNotifyingHost (rp->convertTo0to1 (value));
}

std::unique_ptr<GritStripProcessor> makeProc()
{
    auto p = std::make_unique<GritStripProcessor>();
    p->setPlayConfigDetails (2, 2, fs, blockSize);
    p->prepareToPlay (fs, blockSize);
    set (*p, ParamID::consoleMode, 0);   // clean unless a test asks for grit
    set (*p, ParamID::dgOn, 0);          // drum gate off unless a test asks for it
    return p;
}

/** Runs a sine (or noise if freq <= 0) and returns the last `analyseS` seconds of the left channel. */
std::vector<float> run (GritStripProcessor& p, double freq, float ampDb, double seconds = 1.0, double analyseS = 0.5)
{
    const int total = (int) (seconds * fs);
    const float amp = Decibels::decibelsToGain (ampDb);
    AudioBuffer<float> buf (2, blockSize);
    MidiBuffer midi;
    Random rng (1);
    std::vector<float> out;
    out.reserve ((size_t) total);
    double phase = 0.0;

    for (int pos = 0; pos < total; pos += blockSize)
    {
        for (int i = 0; i < blockSize; ++i)
        {
            float s = freq > 0 ? amp * (float) std::sin (phase) : amp * (rng.nextFloat() * 2.0f - 1.0f);
            phase += 2.0 * MathConstants<double>::pi * freq / fs;
            buf.setSample (0, i, s);
            buf.setSample (1, i, s);
        }
        p.processBlock (buf, midi);
        for (int i = 0; i < blockSize; ++i) out.push_back (buf.getSample (0, i));
    }
    const size_t keep = (size_t) (analyseS * fs);
    return { out.end() - (long) keep, out.end() };
}

/** Plays a 1 kHz tone whose level steps through `segments` (seconds, dB); returns the whole output. */
std::vector<float> runSegments (GritStripProcessor& p, std::vector<std::pair<double, float>> segments)
{
    std::vector<float> in;
    double phase = 0.0;
    for (auto [secs, db] : segments)
    {
        const float a = Decibels::decibelsToGain (db, -200.0f);
        for (int i = 0; i < (int) (secs * fs); ++i)
        {
            in.push_back (a * (float) std::sin (phase));
            phase += 2.0 * MathConstants<double>::pi * 1000.0 / fs;
        }
    }
    while (in.size() % blockSize) in.push_back (0.0f);

    AudioBuffer<float> buf (2, blockSize);
    MidiBuffer midi;
    std::vector<float> out;
    for (size_t pos = 0; pos < in.size(); pos += blockSize)
    {
        for (int i = 0; i < blockSize; ++i)
            for (int ch = 0; ch < 2; ++ch) buf.setSample (ch, i, in[pos + (size_t) i]);
        p.processBlock (buf, midi);
        for (int i = 0; i < blockSize; ++i) out.push_back (buf.getSample (0, i));
    }
    return out;
}

/** Window of `x` from t0 to t1 seconds, shifted by the plug-in latency. */
std::vector<float> window (const std::vector<float>& x, double t0, double t1, int latency)
{
    const auto a = (size_t) (t0 * fs) + (size_t) latency, b = (size_t) (t1 * fs) + (size_t) latency;
    return { x.begin() + (long) a, x.begin() + (long) jmin (b, x.size()) };
}

float rmsDb (const std::vector<float>& x)
{
    double acc = 0;
    for (auto v : x) acc += (double) v * v;
    return (float) (10.0 * std::log10 (acc / (double) x.size() + 1e-30)) + 3.0103f; // sine RMS -> peak dB
}

/** Amplitude (dB re. sine peak) of a frequency via Goertzel with a Hann window. */
float toneDb (const std::vector<float>& x, double freq)
{
    const size_t n = x.size();
    const double w = 2.0 * MathConstants<double>::pi * freq / fs;
    double re = 0, im = 0, wsum = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const double win = 0.5 - 0.5 * std::cos (2.0 * MathConstants<double>::pi * (double) i / (double) (n - 1));
        re += x[i] * win * std::cos (w * (double) i);
        im -= x[i] * win * std::sin (w * (double) i);
        wsum += win;
    }
    return (float) (20.0 * std::log10 (2.0 * std::sqrt (re * re + im * im) / wsum + 1e-30));
}

bool allFinite (const std::vector<float>& x)
{
    for (auto v : x) if (! std::isfinite (v)) return false;
    return true;
}
} // namespace

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI juceInit;

    // Optional: GritStripTests --snapshot out.png  renders the editor to an image
    if (argc == 3 && String (argv[1]) == "--snapshot")
    {
        auto p = makeProc();
        p->setCurrentProgram (1);
        run (*p, 0, -6, 0.2, 0.1);
        if (String (argv[2]).contains ("zoom")) p->eqDisplayRange = 9.0f;
        std::unique_ptr<AudioProcessorEditor> ed (p->createEditor());
        if (String (argv[2]).contains ("routing"))
            for (auto* c : ed->getChildren())
                if (auto* b = dynamic_cast<TextButton*> (c); b != nullptr && b->getButtonText() == "ROUTING")
                    b->onClick();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        File out (File::getCurrentWorkingDirectory().getChildFile (argv[2]));
        out.deleteFile();
        FileOutputStream os (out);
        PNGImageFormat().writeImageToStream (img, os);
        return 0;
    }

    {
        auto p = makeProc();
        auto y = run (*p, 1000, -12);
        const float g = rmsDb (y);
        check (std::abs (g + 12.0f) < 0.15f, "Init, console off: unity gain (" + String (g, 2) + " dB)");
        check (toneDb (y, 3000) < -90.0f, "Init, console off: clean (H3 " + String (toneDb (y, 3000), 1) + " dB)");
        check (p->getLatencySamples() > 0, "Oversampling latency reported (" + String (p->getLatencySamples()) + " samples)");
    }

    float h2[3], h3[3];
    for (int mode = 0; mode < 3; ++mode)
    {
        auto p = makeProc();
        set (*p, ParamID::consoleMode, (float) mode);
        set (*p, ParamID::drive, 14);
        auto y = run (*p, 1000, -6);
        const float f = toneDb (y, 1000);
        h2[mode] = toneDb (y, 2000) - f;
        h3[mode] = toneDb (y, 3000) - f;
        std::printf ("      mode %d drive 14: fundamental %.2f dB, H2 %.1f dBc, H3 %.1f dBc, finite=%d\n",
                     mode, f, h2[mode], h3[mode], (int) allFinite (y));
        check (allFinite (y), "Console mode " + String (mode) + " output finite");
    }
    check (h3[1] > h3[0] + 40.0f && h3[2] > h3[0] + 40.0f, "E and B grit add harmonics");
    check (h2[2] > h2[1], "B grit has more 2nd harmonic than E");

    {
        auto p = makeProc();
        set (*p, ParamID::consoleMode, 1);
        set (*p, ParamID::drive, 0);
        auto y = run (*p, 1000, -18);
        const float g = rmsDb (y);
        const float h = toneDb (y, 3000) - toneDb (y, 1000);
        check (std::abs (g + 18.0f) < 0.3f && h < -45.0f && h > -110.0f,
               "E grit at drive 0: near-unity, subtle colour (" + String (g, 2) + " dB, H3 " + String (h, 1) + " dBc)");
    }

    {
        auto p = makeProc();
        set (*p, ParamID::compThresh, -20);
        set (*p, ParamID::compRatio, 4);
        auto y = run (*p, 1000, -6);
        const float gr = p->compGrDb.load();
        // static curve: 14 dB over -> ~10.5 dB GR, plus auto make-up of 0.5*15 = 7.5 dB
        check (gr < -8.0f && gr > -13.0f, "Compressor GR at 4:1, -20 dB thresh (" + String (gr, 1) + " dB)");
        const float out = rmsDb (y);
        check (out < -8.0f && out > -12.0f, "Compressor output level with auto make-up (" + String (out, 1) + " dB)");
    }

    {
        // Gate (default 40:1) floors at -range below threshold
        auto p = makeProc();
        set (*p, ParamID::gateRange, 30);
        set (*p, ParamID::gateThresh, -30);
        auto y = run (*p, 1000, -50);
        const float g = rmsDb (y);
        check (g < -78.0f && g > -82.0f, "Gate 40:1 closes by range below threshold (" + String (g, 1) + " dB)");
        auto p2 = makeProc();
        set (*p2, ParamID::gateRange, 30);
        set (*p2, ParamID::gateThresh, -30);
        auto y2 = run (*p2, 1000, -20);
        check (std::abs (rmsDb (y2) + 20.0f) < 0.3f, "Gate open above threshold");
        auto p3 = makeProc();
        set (*p3, ParamID::gateRange, 40);
        set (*p3, ParamID::gateThresh, -30);
        auto y3 = run (*p3, 1000, -32);   // 2 dB under: 40:1 -> ~-78 dB extra (clamped at range 40)
        check (rmsDb (y3) < -70.0f, "Gate 40:1: 2 dB under threshold is almost fully closed (" + String (rmsDb (y3), 1) + " dB)");
    }

    {
        auto p = makeProc();
        set (*p, ParamID::gateExpand, 1);
        set (*p, ParamID::gateRange, 40);
        set (*p, ParamID::gateThresh, -30);
        auto y = run (*p, 1000, -40);   // expander 2:1 -> 10 dB below threshold => -10 dB extra
        const float g = rmsDb (y);
        check (g < -48.0f && g > -52.0f, "EXPAND: 2:1 slope (" + String (g, 1) + " dB, expect -50)");
    }

    {
        auto p = makeProc();
        set (*p, ParamID::hpf, 200);
        auto y = run (*p, 50, -12);
        check (rmsDb (y) < -45.0f, "HPF 200 Hz, 18 dB/oct: 50 Hz attenuated (" + String (rmsDb (y), 1) + " dB)");
        auto p2 = makeProc();
        set (*p2, ParamID::lpf, 4000);
        auto y2 = run (*p2, 16000, -12);
        check (rmsDb (y2) < -33.0f, "LPF 4 kHz, 12 dB/oct: 16 kHz attenuated (" + String (rmsDb (y2), 1) + " dB)");
    }

    {
        auto p = makeProc();
        set (*p, ParamID::hmfGain, 10);
        set (*p, ParamID::hmfFreq, 2000);
        auto y = run (*p, 2000, -24);
        check (std::abs (rmsDb (y) + 14.0f) < 0.5f, "HMF +10 dB bell at 2 kHz (" + String (rmsDb (y) + 24.0f, 2) + " dB)");

        // G (default) is broader at small gains than E
        set (*p, ParamID::hmfGain, 3);
        auto yG = run (*p, 3000, -24);
        auto p2 = makeProc();
        set (*p2, ParamID::eqE, 1);
        set (*p2, ParamID::hmfGain, 3);
        set (*p2, ParamID::hmfFreq, 2000);
        auto yE = run (*p2, 3000, -24);
        check (rmsDb (yG) > rmsDb (yE), "G (default) small boosts broader than E (" + String (rmsDb (yG) + 24, 2)
                                          + " vs " + String (rmsDb (yE) + 24, 2) + " dB at 3 kHz)");
    }

    {
        // Anti-cramping: HF bell +10 dB at 16 kHz, HQ off (no oversampling) at 48 kHz
        auto p = makeProc();
        set (*p, ParamID::hq, 0);
        set (*p, ParamID::hfBell, 1);
        set (*p, ParamID::hfGain, 10);
        set (*p, ParamID::hfFreq, 16000);
        auto c = run (*p, 16000, -24);
        auto lo = run (*p, 16000 / 1.25, -24);
        auto hi = run (*p, 16000 * 1.25, -24);
        const float gc = rmsDb (c) + 24, gl = rmsDb (lo) + 24, gh = rmsDb (hi) + 24;
        check (std::abs (gc - 10.0f) < 0.6f && std::abs (gl - gh) < 1.5f,
               "Anti-cramping: 16 kHz bell keeps its gain and shape without oversampling ("
                 + String (gc, 1) + " dB; " + String (gl, 1) + " / " + String (gh, 1) + " dB at 12.8k / 20k)");
        check (p->getLatencySamples() == 0, "HQ off: zero latency");
    }

    {
        // Compressor mix 0%: compressor has no effect
        auto p = makeProc();
        set (*p, ParamID::compThresh, -30);
        set (*p, ParamID::compRatio, 20);
        set (*p, ParamID::compMix, 0);
        auto y = run (*p, 1000, -12);
        check (std::abs (rmsDb (y) + 12.0f) < 0.1f, "Comp MIX 0%: dry (" + String (rmsDb (y), 2) + " dB)");
        set (*p, ParamID::compMix, 50);
        auto y50 = run (*p, 1000, -12);
        check (rmsDb (y50) < -12.5f && rmsDb (y50) > -18.0f, "Comp MIX 50%: parallel blend (" + String (rmsDb (y50), 1) + " dB)");

        auto pb = makeProc();
        set (*pb, ParamID::consoleMode, 2);
        set (*pb, ParamID::drive, 24);
        set (*pb, ParamID::bypass, 1);
        auto yb = run (*pb, 1000, -12);
        check (std::abs (rmsDb (yb) + 12.0f) < 0.1f && toneDb (yb, 3000) < -90.0f, "Bypass: fully dry, latency-aligned");
    }

    {
        // Peak = hard knee: just over threshold compresses more than RMS soft knee? (soft knee starts earlier)
        auto soft = makeProc();
        set (*soft, ParamID::compThresh, -10);
        set (*soft, ParamID::compRatio, 10);
        run (*soft, 1000, -13);   // 3 dB below threshold: inside the soft knee
        const float grSoft = soft->compGrDb.exchange (0.0f);
        auto hard = makeProc();
        set (*hard, ParamID::compThresh, -10);
        set (*hard, ParamID::compRatio, 10);
        set (*hard, ParamID::compPeak, 1);
        run (*hard, 1000, -13);
        const float grHard = hard->compGrDb.exchange (0.0f);
        check (grSoft < -0.1f && grHard > -0.05f, "RMS soft knee acts below threshold, PEAK hard knee doesn't ("
                                                    + String (grSoft, 2) + " vs " + String (grHard, 2) + " dB)");
    }

    {
        // Routing: EQ to sidechain removes EQ from the audio; filters to sidechain likewise
        auto p = makeProc();
        set (*p, ParamID::hmfGain, 15);
        set (*p, ParamID::hmfFreq, 1000);
        set (*p, ParamID::eqToSC, 1);
        auto y = run (*p, 1000, -24);
        check (std::abs (rmsDb (y) + 24.0f) < 0.2f, "EQ > S/C: EQ no longer in the audio path");
        auto p2 = makeProc();
        set (*p2, ParamID::hpf, 300);
        set (*p2, ParamID::filtersToSC, 1);
        auto y2 = run (*p2, 80, -12);
        check (std::abs (rmsDb (y2) + 12.0f) < 0.2f, "FILTERS > S/C: filters no longer in the audio path");

        int bad[3] = { ProcessOrder::eq, ProcessOrder::dyn, ProcessOrder::filters };
        int ok[3]  = { ProcessOrder::dyn, ProcessOrder::eq, ProcessOrder::filters };
        check (ProcessOrder::find (bad) < 0 && ProcessOrder::find (ok) >= 0, "Process order: EQ > DYN > FLT disallowed");

        // Order matters: EQ boost before vs after a limiter
        auto pre = makeProc();
        set (*pre, ParamID::compThresh, -20); set (*pre, ParamID::compRatio, 20); set (*pre, ParamID::compPeak, 1);
        set (*pre, ParamID::lmfGain, 12); set (*pre, ParamID::lmfFreq, 1000);
        auto yPre = run (*pre, 1000, -12);                       // FLT > EQ > DYN: limiter catches the boost
        auto post = makeProc();
        set (*post, ParamID::compThresh, -20); set (*post, ParamID::compRatio, 20); set (*post, ParamID::compPeak, 1);
        set (*post, ParamID::lmfGain, 12); set (*post, ParamID::lmfFreq, 1000);
        set (*post, ParamID::order, 1);                          // FLT > DYN > EQ: boost after the limiter
        auto yPost = run (*post, 1000, -12);
        check (rmsDb (yPost) > rmsDb (yPre) + 8.0f, "Process order changes the result (" + String (rmsDb (yPre), 1)
                                                      + " vs " + String (rmsDb (yPost), 1) + " dB)");
    }

    {
        // Fader, pan, cut
        auto p = makeProc();
        set (*p, ParamID::fader, -10);
        check (std::abs (rmsDb (run (*p, 1000, -12)) + 22.0f) < 0.2f, "Fader -10 dB");
        set (*p, ParamID::fader, ParamRange::faderInf);
        check (rmsDb (run (*p, 1000, -12)) < -120.0f, "Fader at -inf is silent");
        set (*p, ParamID::fader, 0);
        set (*p, ParamID::cut, 1);
        check (rmsDb (run (*p, 1000, -12)) < -120.0f, "CUT mutes");

        auto pp = makeProc();
        set (*pp, ParamID::pan, 100);
        auto yl = run (*pp, 1000, -12);   // run() returns the left channel
        check (rmsDb (yl) < -120.0f, "PAN hard right removes the left channel");
    }

    {
        // Solo across instances, solo safe, solo clear
        auto a = makeProc(), b = makeProc(), c = makeProc();
        set (*c, ParamID::soloSafe, 1);
        set (*a, ParamID::solo, 1);
        for (auto* q : { a.get(), b.get(), c.get() }) q->updateSoloState();
        const float la = rmsDb (run (*a, 1000, -12)), lb = rmsDb (run (*b, 1000, -12)), lc = rmsDb (run (*c, 1000, -12));
        check (la > -12.5f && lb < -120.0f && lc > -12.5f, "SOLO cuts other channels; SOLO SAFE is spared");
        a->soloClearAll();
        for (auto* q : { a.get(), b.get(), c.get() }) q->updateSoloState();
        check (rmsDb (run (*b, 1000, -12)) > -12.5f && a->apvts.getRawParameterValue (ParamID::solo)->load() < 0.5f,
               "SOLO CLEAR releases all solos");
    }

    {
        // Sidechain listen plays the (filtered) key
        auto p = makeProc();
        set (*p, ParamID::filtersToSC, 1);
        set (*p, ParamID::hpf, 300);
        set (*p, ParamID::scListen, 1);
        check (rmsDb (run (*p, 60, -12)) < -35.0f, "S/C LISTEN plays the high-passed key");
    }

    {
        // A/B
        auto p = makeProc();
        set (*p, ParamID::lmfGain, 5);
        p->selectSlot (1);
        set (*p, ParamID::lmfGain, -5);
        p->selectSlot (0);
        const float a = p->apvts.getRawParameterValue (ParamID::lmfGain)->load();
        p->selectSlot (1);
        const float b = p->apvts.getRawParameterValue (ParamID::lmfGain)->load();
        p->copySlot (1, 0);
        p->selectSlot (0);
        const float a2 = p->apvts.getRawParameterValue (ParamID::lmfGain)->load();
        check (std::abs (a - 5) < 0.01f && std::abs (b + 5) < 0.01f && std::abs (a2 + 5) < 0.01f, "A/B switching and copy");
    }

    {
        // User presets: save, list, load, dirty flag, revert
        auto p = makeProc();
        const String name = "__GritStripTest/Snare Test";
        set (*p, ParamID::hmfGain, 7);
        const bool saved = p->saveUserPreset (name);
        set (*p, ParamID::hmfGain, 0);
        const bool dirty = p->isPresetModified();
        p->revertPreset();
        const float v = p->apvts.getRawParameterValue (ParamID::hmfGain)->load();
        int found = -1;
        auto list = p->getPresetList();
        for (int i = 0; i < (int) list.size(); ++i) if (list[(size_t) i].name == name) found = i;
        check (saved && dirty && std::abs (v - 7) < 0.01f && found >= 0 && ! p->isPresetModified(),
               "User preset save / modified flag / revert");
        p->loadPreset (2);
        check (p->getCurrentPresetName() == "Snare - Crack", "Load factory preset by list index");
        GritStripProcessor::getUserPresetFolder().getChildFile ("__GritStripTest").deleteRecursively();
    }

    {
        auto p = makeProc();
        bool ok = true;
        for (int prog = 0; prog < p->getNumPrograms(); ++prog)
        {
            p->setCurrentProgram (prog);
            auto y = run (*p, 0, -6, 0.5, 0.4);
            ok = ok && allFinite (y);
            std::printf ("      preset %-24s out %.1f dB, comp GR %.1f, gate %.1f\n",
                         p->getProgramName (prog).toRawUTF8(), rmsDb (y), p->compGrDb.exchange (0.0f), p->gateGrDb.exchange (0.0f));
        }
        check (ok, "All presets produce finite output on noise");
    }

    {
        // state round-trip
        auto p = makeProc();
        set (*p, ParamID::lmfGain, -7.5f);
        MemoryBlock mb;
        p->getStateInformation (mb);
        auto p2 = makeProc();
        p2->setStateInformation (mb.getData(), (int) mb.getSize());
        check (std::abs (p2->apvts.getRawParameterValue (ParamID::lmfGain)->load() + 7.5f) < 0.01f, "State save/restore");
    }

    // ---------------- EQ display matches the audio ----------------
    for (int variant = 0; variant < 4; ++variant)
    {
        const bool hqOn = (variant & 1) != 0, eMode = (variant & 2) != 0;
        auto p = makeProc();
        set (*p, ParamID::hq, hqOn ? 1.0f : 0.0f);
        set (*p, ParamID::eqE, eMode ? 1.0f : 0.0f);
        set (*p, ParamID::hpf, 60);    set (*p, ParamID::lpf, 15000);
        set (*p, ParamID::lfGain, 6);  set (*p, ParamID::lfFreq, 100);
        set (*p, ParamID::lmfGain, -8); set (*p, ParamID::lmfFreq, 400); set (*p, ParamID::lmfQ, 1.5f);
        set (*p, ParamID::hmfGain, 5); set (*p, ParamID::hmfFreq, 3000);
        set (*p, ParamID::hfGain, 7);  set (*p, ParamID::hfFreq, 12000); set (*p, ParamID::hfBell, 1);

        const std::vector<double> fr { 40, 100, 250, 400, 1000, 3000, 8000, 12000, 16000 };
        auto curves = p->computeEqCurves (fr);
        float worst = 0.0f; String detail;
        for (size_t i = 0; i < fr.size(); ++i)
        {
            const float measured = rmsDb (run (*p, fr[i], -30, 0.6, 0.3)) + 30.0f;
            const float err = std::abs (measured - curves.total[i]);
            if (err > worst) { worst = err; detail = String (fr[i]) + " Hz: drawn " + String (curves.total[i], 2) + ", heard " + String (measured, 2); }
        }
        check (worst < 0.3f, String ("EQ display matches measured audio (") + (eMode ? "E" : "G") + (hqOn ? ", HQ" : ", no HQ")
                               + "): worst error " + String (worst, 2) + " dB at " + detail);
    }
    {
        auto p = makeProc();
        set (*p, ParamID::hmfGain, 10);
        set (*p, ParamID::eqToSC, 1);
        auto c = p->computeEqCurves ({ 2000.0 });
        check (std::abs (c.total[0]) < 0.01f && ! c.eqInPath, "EQ display: EQ > S/C shows a flat audio curve");
        set (*p, ParamID::eqToSC, 0);
        set (*p, ParamID::eqOn, 0);
        c = p->computeEqCurves ({ 2000.0 });
        check (std::abs (c.total[0]) < 0.01f, "EQ display: EQ out shows a flat audio curve");
    }

    // ---------------- Drum gate ("Gated Drums" defaults) ----------------
    {
        auto p = std::make_unique<GritStripProcessor>();
        auto val = [&] (const char* id) { auto* rp = p->apvts.getParameter (id); return rp->convertFrom0to1 (rp->getDefaultValue()); };
        check (std::abs (val (ParamID::dgThresh) + 10.2f) < 0.05f && std::abs (val (ParamID::dgAttack) - 0.02f) < 0.001f
                 && std::abs (val (ParamID::dgHold) - 262.95f) < 0.1f && std::abs (val (ParamID::dgRelease) - 30.98f) < 0.1f
                 && std::abs (val (ParamID::dgFloor) + 75.0f) < 0.05f && val (ParamID::dgReturn) < 0.01f
                 && val (ParamID::dgOn) < 0.5f && val (ParamID::dgFlip) < 0.5f && val (ParamID::dgLookahead) < 0.5f,
               "Drum gate defaults match Ableton 'Gated Drums' (-10.2 dB, 0.02/263/31 ms, floor -75, return 0), switched off by default");
    }
    {
        auto p = makeProc();
        set (*p, ParamID::dgOn, 1);
        const int lat = p->getLatencySamples();
        auto y = runSegments (*p, { { 0.3, -6.0f }, { 0.8, -30.0f } });
        const float openDb  = rmsDb (window (y, 0.10, 0.25, lat));
        const float holdDb  = rmsDb (window (y, 0.35, 0.50, lat));   // within 263 ms hold
        const float shutDb  = rmsDb (window (y, 0.70, 1.00, lat));   // after hold + 31 ms release
        check (std::abs (openDb + 6.0f) < 0.2f, "Drum gate open above threshold (" + String (openDb, 1) + " dB)");
        check (std::abs (holdDb + 30.0f) < 0.5f, "Drum gate holds open ~263 ms after the hit (" + String (holdDb, 1) + " dB)");
        check (shutDb < -100.0f && shutDb > -110.0f, "Drum gate closes to the -75 dB floor (" + String (shutDb, 1) + " dB, expect -105)");
    }
    {
        auto p = makeProc();
        set (*p, ParamID::dgOn, 1);
        set (*p, ParamID::dgHold, 0);
        set (*p, ParamID::dgReturn, 12);
        const int lat = p->getLatencySamples();
        auto y = runSegments (*p, { { 0.2, -6.0f }, { 0.5, -16.0f } });
        check (std::abs (rmsDb (window (y, 0.4, 0.65, lat)) + 16.0f) < 0.5f, "Return 12 dB keeps gate open at -16 dB (hysteresis)");
        set (*p, ParamID::dgReturn, 0);
        auto y2 = runSegments (*p, { { 0.2, -6.0f }, { 0.5, -16.0f } });
        check (rmsDb (window (y2, 0.4, 0.65, lat)) < -85.0f, "Return 0 dB: gate closes at -16 dB");
    }
    {
        auto p = makeProc();
        set (*p, ParamID::dgOn, 1);
        set (*p, ParamID::dgFlip, 1);
        auto quiet = run (*p, 1000, -20);
        auto loud  = run (*p, 1000, -6);
        check (std::abs (rmsDb (quiet) + 20.0f) < 0.3f && rmsDb (loud) < -75.0f, "Flip inverts the gate");
    }
    {
        auto p = makeProc();
        const int base = p->getLatencySamples();
        set (*p, ParamID::dgLookahead, 2);
        run (*p, 1000, -6, 0.05, 0.01);
        check (p->getLatencySamples() == base + 480, "10 ms lookahead adds 480 samples latency (" + String (p->getLatencySamples()) + ")");
        set (*p, ParamID::dgOn, 1);
        set (*p, ParamID::dgAttack, 5.0f);
        // with 10 ms lookahead and 5 ms attack, the gate is fully open by the time the hit arrives
        auto y = runSegments (*p, { { 0.3, -200.0f }, { 0.1, -6.0f } });
        const int lat = p->getLatencySamples();
        const float onset = rmsDb (window (y, 0.3, 0.302, lat));
        check (std::abs (onset + 6.0f) < 0.5f, "Lookahead lets the transient through un-ramped (" + String (onset, 2) + " dB)");
    }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASSED" : "FAILURES", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
