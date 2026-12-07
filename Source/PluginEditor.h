#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

namespace ui
{
namespace col
{
    const juce::Colour bg        { 0xff141619 };
    const juce::Colour surface   { 0xff1a1d21 };
    const juce::Colour divider   { 0xff272b31 };
    const juce::Colour track     { 0xff2a2e35 };
    const juce::Colour knobFace  { 0xff23272d };
    const juce::Colour text      { 0xffdadde1 };
    const juce::Colour muted     { 0xff7c828a };
    const juce::Colour faint     { 0xff4a5058 };
    const juce::Colour accent    { 0xffe8a33d };
    const juce::Colour red       { 0xffe0574a };
    const juce::Colour green     { 0xff52b56e };
    const juce::Colour blue      { 0xff4f8fd6 };
    const juce::Colour brown     { 0xffb08356 };
    const juce::Colour yellow    { 0xffe5c049 };
    const juce::Colour white     { 0xffcfd3d8 };
}

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
    juce::Font getLabelFont (juce::Label&) override;
    void drawPopupMenuBackground (juce::Graphics&, int, int) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
};

/** Mutually exclusive choice (e.g. OFF | E | B) bound to a choice parameter. */
class Segmented : public juce::Component
{
public:
    Segmented (juce::RangedAudioParameter&, juce::StringArray labels, juce::Colour accent);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    juce::StringArray labels;
    juce::Colour accent;
    int selected = 0;
    juce::ParameterAttachment attachment;
};

/** Five-LED gain reduction ladder. */
class LedMeter : public juce::Component
{
public:
    LedMeter (std::array<float, 5> stepsDb, std::array<juce::Colour, 5> colours) : steps (stepsDb), cols (colours) {}
    void setReductionDb (float db) { if (! juce::approximatelyEqual (db, value)) { value = db; repaint(); } }
    void paint (juce::Graphics&) override;
private:
    std::array<float, 5> steps;
    std::array<juce::Colour, 5> cols;
    float value = 0.0f;
};

/** Stereo peak bars with summed RMS bar alongside. */
class IoMeter : public juce::Component
{
public:
    void update (MeterData&);
    void paint (juce::Graphics&) override;
    static float dbToY (float db, float top, float height);
private:
    float pl = -100, pr = -100, rms = -100, holdL = -100, holdR = -100;
    int holdTimer = 0;
};

/** Thin horizontal attenuation bar for the drum gate. */
class AttenuationBar : public juce::Component
{
public:
    void setDb (float db) { if (! juce::approximatelyEqual (db, value)) { value = db; repaint(); } }
    void paint (juce::Graphics&) override;
private:
    float value = 0.0f;
};

/** Frequency-response display for the filters + EQ. Curves come from the
    processor's own filter designs, so they match what the audio hears.
    Band handles can be dragged (frequency/gain), scrolled (Q on LMF/HMF) and
    double-clicked (reset). */
class EqDisplay : public juce::Component, private juce::Timer
{
public:
    explicit EqDisplay (GritStripProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    static constexpr double fMin = 20.0, fMax = 20000.0;
    static constexpr float minRange = 3.0f, maxRange = 30.0f;
    void setRange (float newRangeDb);

private:
    struct Handle { const char* freqId; const char* gainId; const char* qId; juce::Colour colour; const char* name; };

    void timerCallback() override;
    void recompute();
    juce::Rectangle<float> plotArea() const;
    float xFor (double f) const;
    double freqFor (float x) const;
    float yFor (float db) const;
    float dbFor (float y) const;
    juce::Point<float> handlePos (int i) const;
    bool handleActive (int i) const;
    int hitHandle (juce::Point<float>) const;
    float value (const char* id) const;
    void setValue (const char* id, float v);
    juce::String readout (int i) const;

    GritStripProcessor& proc;
    std::vector<double> freqs;
    GritStripProcessor::EqCurves curves;
    std::vector<float> lastSignature;
    std::vector<Handle> handles;
    int hover = -1, dragging = -1;
    float dbRange = 24.0f;            // vertical scale: +/- this many dB
    juce::TextButton zoomBtn;
};

class RoutingPanel;
} // namespace ui

class GritStripEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit GritStripEditor (GritStripProcessor&);
    ~GritStripEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    using APVTS = juce::AudioProcessorValueTreeState;
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<APVTS::SliderAttachment> attachment;
    };
    struct Toggle
    {
        juce::TextButton button;
        std::unique_ptr<APVTS::ButtonAttachment> attachment;
    };

    Knob& knob (const char* id, const juce::String& label, juce::Colour, bool bipolar, const juce::String& help);
    juce::TextButton& toggle (const char* id, const juce::String& text, juce::Colour, const juce::String& help);
    juce::TextButton& action (const juce::String& text, const juce::String& help, std::function<void()> onClick);
    ui::Segmented& segmented (const char* id, juce::StringArray labels, juce::Colour, const juce::String& help);
    void place (Knob&, juce::Rectangle<int> cell);
    void showPresetMenu();
    void saveAsDialog();
    void timerCallback() override;

    GritStripProcessor& proc;
    ui::LookAndFeel lnf;

    std::map<juce::String, std::unique_ptr<Knob>> knobs;
    std::map<juce::String, std::unique_ptr<Toggle>> toggles;
    std::map<juce::String, std::unique_ptr<ui::Segmented>> segments;
    std::vector<std::unique_ptr<juce::TextButton>> actions;
    std::map<juce::Component*, juce::String> helpText;

    // Header
    juce::TextButton* prevPreset = nullptr; juce::TextButton* nextPreset = nullptr; juce::TextButton* presetName = nullptr;
    juce::TextButton* slotA = nullptr; juce::TextButton* slotB = nullptr; juce::TextButton* copyAB = nullptr;
    juce::TextButton* undoBtn = nullptr; juce::TextButton* redoBtn = nullptr;
    juce::TextButton* routingBtn = nullptr; juce::TextButton* helpBtn = nullptr;

    // Output / meters
    juce::Slider faderSlider;
    std::unique_ptr<APVTS::SliderAttachment> faderAttachment;
    ui::IoMeter inMeter, outMeter;
    ui::LedMeter compLeds { { -3, -6, -10, -14, -20 }, { ui::col::yellow, ui::col::yellow, ui::col::yellow, ui::col::red, ui::col::red } };
    ui::LedMeter gateLeds { { -4, -10, -20, -30, -40 }, { ui::col::green, ui::col::green, ui::col::green, ui::col::green, ui::col::green } };
    ui::AttenuationBar drumGateBar;
    ui::EqDisplay eqDisplay { proc };

    std::unique_ptr<ui::RoutingPanel> routing;
    juce::String helpLine;
    bool helpOn = false;
    int slowTick = 0;

    // Layout rectangles for painting
    juce::Rectangle<int> header, footer, colInput, colEq, colDyn, colGate, colOut, faderArea, routeSummary;
    struct Caption { juce::Rectangle<int> r; juce::String text; juce::Colour dot; };
    std::vector<Caption> captions;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GritStripEditor)
};
