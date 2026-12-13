#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "AirliftDSP.h"
#include "Modes.h"

namespace ParamIDs
{
    // front panel
    inline constexpr const char* mode       = "mode";
    inline constexpr const char* air        = "air";
    inline constexpr const char* smooth     = "smooth";
    inline constexpr const char* mix        = "mix";
    inline constexpr const char* output     = "output";
    inline constexpr const char* listen     = "listen";
    // Advanced (each mode loads these)
    inline constexpr const char* liftHz     = "liftHz";
    inline constexpr const char* maxLift    = "maxLift";
    inline constexpr const char* attack     = "attack";
    inline constexpr const char* release    = "release";
    inline constexpr const char* lookahead  = "lookahead";
    inline constexpr const char* saturation = "saturation";
    inline constexpr const char* detection  = "detection";
    inline constexpr const char* shape      = "shape";
    inline constexpr const char* trigger    = "trigger";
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
    int  getModeIndex() const;
    void selectMode (int index);          // loads the mode's Advanced settings and front knobs
    void resetFrontToMode();              // "Reset to mode defaults": AIR, SMOOTH, MIX, OUTPUT
    void revertAdvancedToMode();          // "Revert to mode": the Advanced settings
    bool isAdvancedCustom() const;        // Advanced settings differ from the mode's recipe
    bool advancedOpen = false;            // saved with the session

    float getMeterAirDb() const noexcept { return engine.meterAirDb.load(); }
    float getMeterGrDb() const noexcept  { return engine.meterGrDb.load(); }
    float getMeterOutDb() const noexcept { return engine.meterOutDb.load(); }
    float getMeterTrigDb() const noexcept { return engine.meterTrigDb.load(); }
    float getMeterThrDb() const noexcept { return engine.meterThrDb.load(); }
    void  setTrigger (int t);
    int   getLatencyMs() const noexcept  { return (int) airlift::Engine::kMaxLookaheadMs; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void parameterChanged (const juce::String& id, float newValue) override;
    void handleAsyncUpdate() override;
    void setParam (const char* id, float value);
    void applyAdvanced (const airlift::Mode& m);
    void applyFront (const airlift::Mode& m);
    float raw (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    airlift::Engine engine;
    int appliedMode = 0;                  // the mode whose recipe was last loaded (message thread)

    juce::AudioBuffer<float> bypassLine;  // keeps bypassed audio time-aligned with the latency
    int bypassPos = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AirliftProcessor)
};
