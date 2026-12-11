# GritStrip

A console-style channel strip (AU / VST3 / Standalone) voiced for recorded drums. Its
feature set follows the published SSL Channel Strip 2 user guide, with two additions:
a 4000-series "console grit" stage and a drum gate. It is an original implementation
and is not affiliated with Solid State Logic.

## Signal flow

Input trim / polarity → **Console grit** → **Drum gate** → [Filters, EQ, Dynamics in the
chosen process order] → width → pan → fader → output trim

HQ mode runs the whole chain at 2× oversampling (63 samples latency at 48 kHz). The oversampler and the HPF/LPF come from the shared [KobDSP](https://github.com/kevinoneill571-ux/KobDSP) library. With HQ off
there is no latency; the EQ uses magnitude-matched ("anti-cramping") filters, so high-frequency
bells and shelves keep their analog shape without oversampling.

## Sections

- **Header**: preset prev/next and menu (factory + user presets in folders, Save, Save As,
  Revert Changes, Delete, Show Preset Folder), A/B with copy, Undo/Redo, Routing, HQ,
  `?` contextual help (hover text in the footer), Bypass. Track name shown where the host provides it.
- **Input**: trim ±20 dB, polarity, console grit (Off / E / B) and Drive (0–24 dB, level-compensated).
- **EQ** (G-series by default; **E** button for E-series):
  HPF 16–350 Hz at 18 dB/oct, LPF 3–22 kHz at 12 dB/oct, HF 1.5–22 kHz shelf/bell,
  HMF 600 Hz–7 kHz, LMF 200 Hz–2 kHz (Q 0.5–2.5), LF 40–600 Hz shelf/bell, all ±20 dB.
  G: proportional-Q mids, shelves with overshoot. E: constant-Q mids, gentler shelves.
  **EQ curve display** above the EQ: computed from the same filter designs and internal rate as
  the audio (tests check it against measured output), with per-band curves, draggable band
  handles (frequency/gain), scroll for Q on LMF/HMF, double-click to reset, zoomable dB scale
  (±3 to ±30 dB via the scale button or scrolling on the graph; "Fit to curve"; saved with the session). Shows when the EQ is
  out or moved to the sidechain, and draws sidechain-only filters dashed.
- **Dynamics**: compressor with ratio, threshold (with auto make-up), release, mix (parallel),
  fast attack (auto attack otherwise), peak (hard knee; default RMS with a soft knee), 5-LED meter.
  Gate/expander with range, threshold (hysteresis), hold, release, fast attack
  (100 µs vs 1.5 ms per 40 dB), expand (2:1 instead of 40:1), 5-LED meter.
  The compressor and gate have independent sidechains.
- **Routing** panel: reorder Filters / EQ / Dynamics (EQ > DYN > FLT is not allowed),
  Filters → S/C, EQ → S/C, EXT S/C (external key for the compressor), S/C listen indicator.
- **Drum gate**: defaults are Ableton Live's *Gated Drums* Gate preset (threshold −10.2 dB,
  return 0 dB, attack 0.02 ms, hold 263 ms, release 31 ms, floor −75 dB). Flip, lookahead
  (0/1/10 ms), key filter, external key, listen. Off by default.
- **Output**: input/output meters (L/R peak + summed RMS), fader (−∞ to +12 dB, console scale),
  width (0–2, stereo only), pan (stereo or mono-to-stereo), output trim ±20 dB,
  Solo / Cut / Solo Safe / Solo Clear (shared between GritStrip instances in the same host process),
  S/C listen.

Not included: SSL 360°, UC1/UF8 control-surface integration and the Pro Tools EQ display.

User presets are saved in `~/Library/Audio/Presets/GritAudio/GritStrip/` as `.gritpreset` files.

## Build

Needs CMake ≥ 3.22 and Ninja (or Xcode). The CMake file uses the JUCE checkout in
`../Slice Lab/external/JUCE` if it exists; otherwise it fetches JUCE 8.0.10.

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/GritStripTests_artefacts/Release/GritStripTests
```

The build copies the plug-ins to `~/Library/Audio/Plug-Ins/{Components,VST3}`. To skip that, pass
`-DGRITSTRIP_COPY_AFTER_BUILD=OFF`.
