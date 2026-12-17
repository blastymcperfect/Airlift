#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "AirliftDSP.h"
#include "Modes.h"

namespace ParamIDs
{
    inline constexpr const char* mode       = "mode";        // the preset
    // AIR
    inline constexpr const char* air        = "air";
    inline constexpr const char* airLift    = "airLift";
    inline constexpr const char* airTape    = "airTape";
    inline constexpr const char* airTube    = "airTube";
    inline constexpr const char* airExciter = "airExciter";
    inline constexpr const char* liftHz     = "liftHz";
    inline constexpr const char* smoothHz   = "smoothHz";
    inline constexpr const char* maxLift    = "maxLift";
    inline constexpr const char* width      = "width";
    inline constexpr const char* shape      = "shape";
    // SMOOTH
    inline constexpr const char* smooth     = "smooth";
    inline constexpr const char* smLimit    = "smLimit";
    inline constexpr const char* smTape     = "smTape";
    inline constexpr const char* smCalm     = "smCalm";
    inline constexpr const char* attack     = "attack";
    inline constexpr const char* release    = "release";
    inline constexpr const char* lookahead  = "lookahead";
    inline constexpr const char* trigger    = "trigger";
    inline constexpr const char* detection  = "detection";
    // global
    inline constexpr const char* mix        = "mix";
    inline constexpr const char* output     = "output";
    inline constexpr const char* listen     = "listen";
}

class AirliftProcessor : public juce::AudioProcessor,
                         private juce::AudioProcessorValueTreeState::Listener,
                         private juce::AsyncUpdater
{
public:
    AirliftProcessor();
    ~AirliftProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;   // delayed by the latency, and sanitized
    using AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Airlift"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.25; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // ---- UI-facing (message thread) ----
    int  getPresetIndex() const;
    void selectPreset (int index);         // loads every control from the preset
    bool isEdited() const;                 // any control differs from the preset
    void setChoice (const char* id, int v);

    float getMeterAirDb() const noexcept    { return engine.meterAirDb.load(); }
    float getMeterSmoothDb() const noexcept { return engine.meterSmoothDb.load(); }
    float getMeterOutDb() const noexcept    { return engine.meterOutDb.load(); }
    float getMeterTrigDb() const noexcept   { return engine.meterTrigDb.load(); }
    float getMeterThrDb() const noexcept    { return engine.meterThrDb.load(); }
    double getLatencyMs() const noexcept    { return latencyMs.load(); }
    int   getOversampling() const noexcept  { return osFactor.load(); }
    double getRate() const noexcept         { return rate.load(); }

    // the live spectrum: input, after AIR (before SMOOTH) and output, mono and time-aligned, for the editor's FFT.
    // getSpecWritten() counts every sample ever written; copySpectrum copies the window that ends at `end`.
    static constexpr int kSpecLen = 16384;
    juce::int64 getSpecWritten() const noexcept { return specWritten.load (std::memory_order_acquire); }
    void copySpectrum (juce::int64 end, float* in, float* mid, float* out, int count) const;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void parameterChanged (const juce::String& id, float newValue) override;
    void handleAsyncUpdate() override;
    void setParam (const char* id, float value);
    float raw (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    airlift::Engine engine;
    std::unique_ptr<juce::dsp::Oversampling<float>> os;
    int osLog2 = 0;
    int appliedPreset = airlift::kDefaultPreset;   // the preset whose settings were last loaded (message thread)
    std::atomic<double> latencyMs { 5.0 }, rate { 48000.0 };
    std::atomic<int> osFactor { 1 };

    juce::AudioBuffer<float> bypassLine;           // keeps bypassed audio time-aligned with the latency
    int bypassPos = 0;

    std::array<float, kSpecLen> specIn {}, specMid {}, specOut {};
    std::atomic<juce::int64> specWritten { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AirliftProcessor)
};
