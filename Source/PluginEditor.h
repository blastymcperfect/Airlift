#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "PluginProcessor.h"

namespace airlift::ui
{
    // the two appearances (Settings > Appearance). Coral = what AIR adds, blue = what SMOOTH takes away,
    // cream = settings that don't scale, brass = knob caps only.
    struct Theme
    {
        juce::String name;
        juce::Colour bg, top1, top2, toptext, topline, topwell, topacc, chromeA, chromeB,
                     panel1, panel2, line, line2, hi, well, track, text, soft, dim, air, smooth, ink, face, pointer,
                     glass, glass2, grid, gdim, gspec, gline;
    };
    const Theme& theme (int index);
    inline constexpr int kNumThemes = 2;

    struct Fonts
    {
        static juce::Font light (float h), regular (float h), semibold (float h), bold (float h), mono (float h);
    };

    struct LookAndFeel : juce::LookAndFeel_V4
    {
        const Theme* t = &theme (0);
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
        void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
        void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
        void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
        juce::Font getComboBoxFont (juce::ComboBox&) override;
        juce::Font getPopupMenuFont() override;
        void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
        void applyTheme();
    };

    // the live spectrum, the SMOOTH history strip and the BRIGHT bar (the top card)
    class Spectrum : public juce::Component, private juce::Timer
    {
    public:
        explicit Spectrum (AirliftProcessor&);
        void paint (juce::Graphics&) override;
        const Theme* t = &theme (0);
    private:
        void timerCallback() override;
        AirliftProcessor& proc;
        static constexpr int kOrder = 12, kSize = 1 << kOrder, kPoints = 300;
        juce::dsp::FFT fft { kOrder };
        juce::dsp::WindowingFunction<float> window { (size_t) kSize, juce::dsp::WindowingFunction<float>::hann };
        std::array<float, kSize * 2> bufIn {}, bufOut {};
        std::array<float, kPoints> curIn {}, curOut {};
        std::array<float, 260> history {};
        int histPos = 0;
        float bright = -100, thr = 0;
        bool hasData = false;
        void analyse (std::array<float, kSize * 2>& buf, std::array<float, kPoints>& cur);
    };

    // the meter column: AIR added, SMOOTH taken away, OUT, with the OUTPUT trim as a handle beside OUT
    class Meters : public juce::Component, private juce::Timer
    {
    public:
        explicit Meters (AirliftProcessor&);
        void paint (juce::Graphics&) override;
        void resized() override;
        const Theme* t = &theme (0);
        juce::Slider trim;
    private:
        void timerCallback() override;
        AirliftProcessor& proc;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
        float mAir = 0, mSm = 0, mOut = -100;
        juce::Rectangle<int> bars[3];
    };
}

class AirliftEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AirliftEditor (AirliftProcessor&);
    ~AirliftEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int kW = 1250, kH = 720;

    void setThemeIndex (int i);
    int  getThemeIndex() const { return themeIndex; }

private:
    void timerCallback() override;
    void openSettings();
    void stepPreset (int dir);

    AirliftProcessor& proc;
    airlift::ui::LookAndFeel laf;
    int themeIndex = 0;

    struct Content : juce::Component
    {
        explicit Content (AirliftEditor& e) : ed (e) {}
        void paint (juce::Graphics&) override;
        void paintOverChildren (juce::Graphics&) override;
        void resized() override;
        AirliftEditor& ed;
    } content { *this };

    // header
    juce::TextButton prevButton, nextButton, gearButton;
    juce::ComboBox presetBox;

    airlift::ui::Spectrum spectrum;
    airlift::ui::Meters meters;

    struct Knob
    {
        juce::Slider s;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
        const char* id = nullptr; juce::String label; const char* macro = nullptr; bool big = false; int role = 0;   // role 0 cream, 1 air, 2 smooth
    };
    juce::OwnedArray<Knob> knobs;
    Knob* addKnob (const char* id, const juce::String& label, bool big, int role, const char* macro = nullptr);
    Knob *kAir = nullptr, *kSmooth = nullptr, *kMix = nullptr;

    juce::ComboBox shelfBox, detectBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> shelfAtt, detectAtt;
    juce::TextButton trigButtons[2] { juce::TextButton ("Brightness"), juce::TextButton ("Level") };
    juce::TextButton listenButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> listenAtt;

    std::unique_ptr<juce::PropertiesFile> settingsFile;
    int shownPreset = -1; bool shownEdited = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AirliftEditor)
};
