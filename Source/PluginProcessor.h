#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include "Parameters.h"
#include "DSP/Filters.h"
#include <kobdsp/Oversampler.h>
#include "DSP/ChannelEQ.h"
#include "DSP/Dynamics.h"
#include "DSP/ConsoleGrit.h"
#include "DSP/DrumGate.h"

/** One meter's worth of data, written by the audio thread and read by the UI. */
struct MeterData
{
    std::atomic<float> peakL { 0.0f }, peakR { 0.0f }, rms { 0.0f };
    void push (float pl, float pr, float r)
    {
        peakL.store (std::max (pl, peakL.load()));
        peakR.store (std::max (pr, peakR.load()));
        rms.store (std::max (r, rms.load()));
    }
};

class GritStripProcessor : public juce::AudioProcessor,
                           private juce::AudioProcessorParameter::Listener,
                           private juce::Timer
{
public:
    GritStripProcessor();
    ~GritStripProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    // Host program list = factory presets
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }
    void updateTrackProperties (const TrackProperties&) override;

    //==============================================================================
    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState apvts;

    // ---- Presets (factory + user files) ----
    struct PresetEntry { juce::String name; bool factory; int factoryIndex; juce::File file; };
    std::vector<PresetEntry> getPresetList() const;
    int getCurrentPresetIndex() const;                     // index into getPresetList(), -1 if none
    juce::String getCurrentPresetName() const { return currentPresetName; }
    bool isPresetModified() const { return presetDirty.load(); }
    void loadPreset (int listIndex);
    void stepPreset (int delta);
    bool saveUserPreset (const juce::String& relativeName);  // "Folder/Name" allowed
    bool canSaveOverCurrent() const { return currentPresetFile.existsAsFile(); }
    void revertPreset();
    bool deleteCurrentPreset();
    static juce::File getUserPresetFolder();

    // ---- A/B ----
    int getActiveSlot() const { return activeSlot; }
    void selectSlot (int slot);
    void copySlot (int from, int to);

    // ---- Solo system (shared between instances in this process) ----
    void soloClearAll();
    bool isSoloActiveAnywhere() const;
    void updateSoloState();   // called on the message thread (timer); public for tests

    /** Frequency response of the filter + EQ section exactly as the audio sees it:
        the same filter designs, at the same internal rate (HQ included). */
    struct EqCurves
    {
        std::vector<float> total, filters;
        std::array<std::vector<float>, 4> bands;    // LF, LMF, HMF, HF
        bool eqOn = true, eqInPath = true, filtersInPath = true, hpOn = false, lpOn = false;
    };
    EqCurves computeEqCurves (const std::vector<double>& freqsHz) const;

    float eqDisplayRange = 24.0f;   // EQ display vertical zoom (UI state, saved with the session)

    juce::String getTrackName() const;
    bool isMonoOutput() const { return getMainBusNumOutputChannels() < 2; }

    // Meters (read by the editor)
    MeterData inMeter, outMeter;
    std::atomic<float> compGrDb { 0.0f }, gateGrDb { 0.0f }, drumGateDb { 0.0f };
    std::atomic<bool> outputMuted { false };

private:
    void parameterValueChanged (int, float) override;
    void parameterGestureChanged (int, bool gestureIsStarting) override;
    void timerCallback() override;

    void configureRate (bool hqOn);
    void updateDspParameters();
    void updateCoefficients (bool snap);
    grit::ChannelEQ::Settings readEqSettings() const;
    float param (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    juce::ValueTree snapshot() const;
    void applySnapshot (const juce::ValueTree&, bool resetOthersToDefault);
    void applyFactoryPreset (int index);
    template <typename Fn> void withoutDirtying (Fn&& fn);

    std::unique_ptr<kobdsp::Oversampler<float>> oversampler, scOversampler;   // 2x, from KobDSP
    juce::AudioBuffer<float> scBuffer;

    grit::HighLowFilters filters, scFiltersComp, scFiltersGate;
    grit::ChannelEQ eq, scEqComp, scEqGate;
    grit::ChannelCompressor comp;
    grit::ChannelGate gate;
    grit::ConsoleGrit console;
    grit::DcBlocker outDc;
    grit::DrumGate drumGate;
    grit::LookaheadDelay lookahead;

    juce::SmoothedValue<float> inGain, faderGain, trimGain, compMixAmt, widthAmt, bypassFade,
                               dynFade, eqFade, dgFade, muteFade, panAmt, driveGain;

    float phaseSign = 1.0f;
    bool fToSC = false, eqToSC = false, dgListen = false, dgExtKey = false, scListen = false;
    int orderIndex = 0;

    // gliding "knob" values for coefficient-based processing (updated per sub-block)
    float hpfCur = 16, lpfCur = 22000, hpfTarget = 16, lpfTarget = 22000;
    grit::ChannelEQ::Settings eqCur, eqTarget;
    bool hpfWasOn = false, lpfWasOn = false;

    double baseRate = 44100.0, procRate = 88200.0;
    int maxBlock = 512, osFactor = 2, osLatency = 0, lookaheadBaseSamples = 0;
    bool hqActive = true, firstBlock = true, registeredSolo = false;
    int lastClearGeneration = 0;
    float m2sL = 1.0f, m2sR = 1.0f;   // mono-to-stereo pan gains (base rate)

    // presets / A-B
    int currentFactory = 0;
    juce::String currentPresetName { "Init" };
    juce::File currentPresetFile;
    std::atomic<bool> presetDirty { false };
    bool suppressDirty = false;
    juce::ValueTree slots[2];
    int activeSlot = 0;

    juce::String trackName;
    mutable juce::SpinLock trackLock;

    juce::AudioProcessorParameter* bypassParam = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GritStripProcessor)
};
