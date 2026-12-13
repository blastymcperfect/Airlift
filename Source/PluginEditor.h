#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

namespace airlift::ui
{
    namespace col
    {
        const juce::Colour bg      { 0xff17181b }, header { 0xff1c1d21 }, side { 0xff1a1b1f }, card { 0xff1f2125 },
                           cell    { 0xff17181b }, line   { 0xff2c2e33 }, line2 { 0xff3a3d43 }, track { 0xff34373d },
                           text    { 0xffece9e2 }, dim    { 0xffa8a59d }, soft  { 0xffc9c6be },
                           amber   { 0xfff2b84b }, blue   { 0xff8fc1ee }, segOff { 0xff2a2c31 }, ink { 0xff17181b };
    }

    struct AirLookAndFeel : juce::LookAndFeel_V4
    {
        AirLookAndFeel();
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
        void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float, float,
                               juce::Slider::SliderStyle, juce::Slider&) override;
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
        juce::Font getTextButtonFont (juce::TextButton&, int) override;
        void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
        juce::Font getComboBoxFont (juce::ComboBox&) override;
    };

    // one mode in the left-hand list
    struct ModeButton : juce::Button
    {
        ModeButton (const juce::String& n, const juce::String& s) : juce::Button (n), source (s) {}
        void paintButton (juce::Graphics&, bool over, bool down) override;
        juce::String source;
    };

    // one Advanced setting: label, value and its control
    struct AdvancedCell : juce::Component
    {
        AdvancedCell (juce::AudioProcessorValueTreeState&, const char* paramId, const juce::String& label, bool isChoice);
        void paint (juce::Graphics&) override;
        void resized() override;
        juce::RangedAudioParameter* param;
        juce::String label;
        juce::Slider slider;
        juce::ComboBox combo;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> cAtt;
        bool choice;
    };
}

class AirliftEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AirliftEditor (AirliftProcessor&);
    ~AirliftEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int kW = 980, kClosedH = 660, kOpenH = 912;

private:
    void timerCallback() override;
    void setAdvancedOpen (bool open);
    juce::Rectangle<int> mainArea() const;
    juce::Rectangle<int> cardArea() const;
    juce::Rectangle<int> knobCard (int i) const;
    juce::Rectangle<int> meterArea() const;

    AirliftProcessor& proc;
    airlift::ui::AirLookAndFeel laf;

    juce::OwnedArray<airlift::ui::ModeButton> modeButtons;

    struct Knob { juce::Slider slider; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; juce::String id, label, hint; juce::Colour colour; };
    Knob knobs[4];

    juce::TextButton advancedButton { "ADVANCED" }, revertButton { "Revert to mode" },
                     listenButton { "LISTEN: LIMITER ONLY" }, resetButton { "Reset to mode defaults" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> listenAtt;
    juce::OwnedArray<airlift::ui::AdvancedCell> cells;
    juce::TextButton triggerButtons[2] { juce::TextButton ("Brightness"), juce::TextButton ("Level") };
    float mTrig = -100, mThr = 0;

    float mAir = 0, mGr = 0, mOut = -100;   // smoothed meter readings
    int shownMode = -1;
    bool shownCustom = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AirliftEditor)
};
