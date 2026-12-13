#include "PluginEditor.h"
#include <cmath>

using namespace juce;
using namespace airlift::ui;

namespace
{
    Font uiFont (float size, bool bold = false) { return Font (FontOptions (size, bold ? Font::bold : Font::plain)); }
    Font monoFont (float size) { return Font (FontOptions (Font::getDefaultMonospacedFontName(), size, Font::plain)); }

    void drawSpaced (Graphics& g, const String& s, Rectangle<int> r, Font f, float kerning, Justification j)
    {
        f.setExtraKerningFactor (kerning);
        g.setFont (f);
        g.drawText (s, r, j, false);
    }
}

// ================================================================ LookAndFeel
AirLookAndFeel::AirLookAndFeel()
{
    setColour (ComboBox::backgroundColourId, col::card);
    setColour (ComboBox::textColourId, col::text);
    setColour (ComboBox::outlineColourId, col::line2);
    setColour (ComboBox::arrowColourId, col::amber);
    setColour (PopupMenu::backgroundColourId, col::header);
    setColour (PopupMenu::textColourId, col::text);
    setColour (PopupMenu::highlightedBackgroundColourId, col::amber);
    setColour (PopupMenu::highlightedTextColourId, col::ink);
    setColour (TextButton::textColourOffId, col::text);
    setColour (TextButton::textColourOnId, col::ink);
}

void AirLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float start, float end, Slider& s)
{
    const auto b = Rectangle<int> (x, y, w, h).toFloat();
    const float size = jmin (b.getWidth(), b.getHeight());
    const auto c = b.getCentre();
    const float r = size * 0.40f, stroke = size * 0.075f;

    Path bgArc; bgArc.addCentredArc (c.x, c.y, r, r, 0, start, end, true);
    g.setColour (col::track);
    g.strokePath (bgArc, PathStrokeType (stroke, PathStrokeType::curved, PathStrokeType::rounded));

    const float ang = start + pos * (end - start);
    if (pos > 0.001f)
    {
        Path val; val.addCentredArc (c.x, c.y, r, r, 0, start, ang, true);
        g.setColour (s.findColour (Slider::rotarySliderFillColourId));
        g.strokePath (val, PathStrokeType (stroke, PathStrokeType::curved, PathStrokeType::rounded));
    }

    const float ir = size * 0.275f;
    g.setColour (Colour (0xff26282d));
    g.fillEllipse (c.x - ir, c.y - ir, ir * 2, ir * 2);
    g.setColour (col::line2);
    g.drawEllipse (c.x - ir, c.y - ir, ir * 2, ir * 2, 1.0f);

    const Point<float> tip (c.x + std::sin (ang) * ir * 0.8f, c.y - std::cos (ang) * ir * 0.8f);
    g.setColour (col::text);
    g.drawLine ({ c, tip }, size * 0.0375f);
}

void AirLookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle, Slider&)
{
    const float cy = (float) y + (float) h * 0.5f;
    const auto track = Rectangle<float> ((float) x, cy - 2.0f, (float) w, 4.0f);
    g.setColour (col::track);
    g.fillRoundedRectangle (track, 2.0f);
    g.setColour (col::amber);
    g.fillRoundedRectangle (track.withRight (jmax ((float) x + 2.0f, pos)), 2.0f);
    g.fillEllipse (pos - 5.0f, cy - 5.0f, 10.0f, 10.0f);
}

void AirLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const auto accent = b.getProperties().getWithDefault ("accent", "none").toString();
    const Colour a = accent == "blue" ? col::blue : (accent == "amber" ? col::amber : col::line2);
    if (accent == "link") return;   // text-only
    if (b.getToggleState() && accent != "none")
    {
        g.setColour (a); g.fillRoundedRectangle (r, 8.0f);
    }
    else
    {
        if (over) { g.setColour (Colours::white.withAlpha (0.04f)); g.fillRoundedRectangle (r, 8.0f); }
        g.setColour (a); g.drawRoundedRectangle (r, 8.0f, 1.0f);
    }
}

void AirLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    const auto accent = b.getProperties().getWithDefault ("accent", "none").toString();
    Colour c = col::text;
    if (accent == "blue")  c = b.getToggleState() ? col::ink : col::blue;
    if (accent == "amber") c = b.getToggleState() ? col::ink : col::soft;
    if (accent == "link")  c = col::amber;
    g.setColour (c);
    Font f = getTextButtonFont (b, b.getHeight());
    if (accent == "link") f.setUnderline (true);
    if (accent == "blue" || accent == "amber") f.setExtraKerningFactor (0.08f);
    g.setFont (f);
    g.drawText (b.getButtonText(), b.getLocalBounds(), Justification::centred, false);
}

Font AirLookAndFeel::getTextButtonFont (TextButton& b, int)
{
    const auto accent = b.getProperties().getWithDefault ("accent", "none").toString();
    return uiFont (accent == "link" ? 12.0f : 13.0f, accent == "blue" || accent == "amber");
}

void AirLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox&)
{
    const auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (col::card); g.fillRoundedRectangle (r, 5.0f);
    g.setColour (col::line2); g.drawRoundedRectangle (r, 5.0f, 1.0f);
    Path arrow;
    const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (col::amber); g.fillPath (arrow);
}

Font AirLookAndFeel::getComboBoxFont (ComboBox&) { return uiFont (12.0f); }

// ================================================================ ModeButton
void ModeButton::paintButton (Graphics& g, bool over, bool)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool on = getToggleState();
    if (on) { g.setColour (col::amber); g.fillRoundedRectangle (r, 8.0f); }
    else
    {
        if (over) { g.setColour (Colours::white.withAlpha (0.04f)); g.fillRoundedRectangle (r, 8.0f); }
        g.setColour (col::line); g.drawRoundedRectangle (r, 8.0f, 1.0f);
    }
    const Colour tc = on ? col::ink : col::text;
    g.setColour (tc);
    g.setFont (uiFont (15.0f, true));
    g.drawText (getName(), 12, 9, getWidth() - 24, 20, Justification::centredLeft, true);
    g.setColour (tc.withAlpha (0.8f));
    g.setFont (uiFont (12.0f));
    g.drawText (source, 12, 30, getWidth() - 24, 16, Justification::centredLeft, true);
}

// ================================================================ AdvancedCell
AdvancedCell::AdvancedCell (AudioProcessorValueTreeState& s, const char* id, const String& l, bool isChoice)
    : param (s.getParameter (id)), label (l), choice (isChoice)
{
    if (choice)
    {
        if (auto* c = dynamic_cast<AudioParameterChoice*> (param)) combo.addItemList (c->choices, 1);
        addAndMakeVisible (combo);
        cAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (s, id, combo);
    }
    else
    {
        slider.setSliderStyle (Slider::LinearHorizontal);
        slider.setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
        slider.setDoubleClickReturnValue (false, 0);
        addAndMakeVisible (slider);
        sAtt = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (s, id, slider);
        slider.onValueChange = [this] { repaint(); };
    }
    setTitle (l);
}

void AdvancedCell::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (col::cell); g.fillRoundedRectangle (r, 6.0f);
    g.setColour (col::line2); g.drawRoundedRectangle (r, 6.0f, 1.0f);
    g.setColour (col::dim);
    drawSpaced (g, label.toUpperCase(), { 10, 8, getWidth() - 16, 13 }, uiFont (10.0f), 0.12f, Justification::centredLeft);
    if (! choice)
    {
        g.setColour (col::text);
        g.setFont (monoFont (13.0f));
        g.drawText (param->getCurrentValueAsText(), 10, 24, getWidth() - 16, 18, Justification::centredLeft, true);
    }
}

void AdvancedCell::resized()
{
    if (choice) combo.setBounds (8, 32, getWidth() - 16, 28);
    else        slider.setBounds (6, 46, getWidth() - 12, 22);
}

// ================================================================ Editor
AirliftEditor::AirliftEditor (AirliftProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&laf);

    for (int i = 0; i < airlift::kNumModes; ++i)
    {
        auto* b = modeButtons.add (new ModeButton (airlift::kModes[i].name, airlift::kModes[i].source));
        b->setTooltip (airlift::kModes[i].blurb);
        b->onClick = [this, i] { proc.selectMode (i); };
        addAndMakeVisible (b);
    }

    const char* ids[]   = { ParamIDs::air, ParamIDs::smooth, ParamIDs::mix, ParamIDs::output };
    const char* names[] = { "AIR", "SMOOTH", "MIX", "OUTPUT" };
    const char* hints[] = { "How much quiet top end gets lifted", "How hard harsh peaks get caught",
                            "Dry / processed blend", "Level trim after processing" };
    const Colour cols[] = { col::amber, col::blue, col::text, col::text };
    for (int i = 0; i < 4; ++i)
    {
        auto& k = knobs[i];
        k.id = ids[i]; k.label = names[i]; k.hint = hints[i]; k.colour = cols[i];
        k.slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
        k.slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
        k.slider.setColour (Slider::rotarySliderFillColourId, cols[i]);
        k.slider.setTitle (names[i]);
        addAndMakeVisible (k.slider);
        k.att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, ids[i], k.slider);
    }

    advancedButton.getProperties().set ("accent", "amber");
    advancedButton.setClickingTogglesState (false);
    advancedButton.onClick = [this] { setAdvancedOpen (! proc.advancedOpen); };
    addAndMakeVisible (advancedButton);

    revertButton.getProperties().set ("accent", "link");
    revertButton.onClick = [this] { proc.revertAdvancedToMode(); };
    addChildComponent (revertButton);

    listenButton.getProperties().set ("accent", "blue");
    listenButton.setClickingTogglesState (true);
    listenAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ParamIDs::listen, listenButton);
    addAndMakeVisible (listenButton);

    resetButton.onClick = [this] { proc.resetFrontToMode(); };
    addAndMakeVisible (resetButton);

    struct C { const char* id; const char* label; bool choice; };
    const C defs[] = { { ParamIDs::liftHz, "Lift starts", false }, { ParamIDs::maxLift, "Max lift", false },
                       { ParamIDs::attack, "Limit attack", false }, { ParamIDs::release, "Limit release", false },
                       { ParamIDs::lookahead, "Lookahead", false }, { ParamIDs::saturation, "Saturation", false },
                       { ParamIDs::detection, "Detection", true }, { ParamIDs::shape, "Shelf shape", true } };
    for (auto& d : defs) addChildComponent (cells.add (new AdvancedCell (proc.apvts, d.id, d.label, d.choice)));

    for (int t = 0; t < 2; ++t)
    {
        triggerButtons[t].getProperties().set ("accent", "amber");
        triggerButtons[t].setTooltip (t == 0 ? "Limit treble that's too loud compared with the rest of the sound, at any volume"
                                             : "Limit treble that's too loud in absolute level (needs a hotter input)");
        triggerButtons[t].onClick = [this, t] { proc.setTrigger (t); };
        addChildComponent (triggerButtons[t]);
    }

    setSize (kW, proc.advancedOpen ? kOpenH : kClosedH);
    setAdvancedOpen (proc.advancedOpen);
    startTimerHz (30);
}

AirliftEditor::~AirliftEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void AirliftEditor::setAdvancedOpen (bool open)
{
    proc.advancedOpen = open;
    advancedButton.setButtonText (open ? String (CharPointer_UTF8 ("ADVANCED \xe2\x96\xb4")) : String (CharPointer_UTF8 ("ADVANCED \xe2\x96\xbe")));
    advancedButton.setToggleState (false, dontSendNotification);
    advancedButton.getProperties().set ("open", open);
    for (auto* c : cells) c->setVisible (open);
    for (auto& b : triggerButtons) b.setVisible (open);
    setSize (kW, open ? kOpenH : kClosedH);
    resized();
    repaint();
}

Rectangle<int> AirliftEditor::mainArea() const { return { 284, 64 + 22, 472, getHeight() - 64 - 44 }; }
Rectangle<int> AirliftEditor::cardArea() const { return mainArea().withHeight (proc.advancedOpen ? 348 : 96); }
Rectangle<int> AirliftEditor::knobCard (int i) const { return { 284 + i * (109 + 12), cardArea().getBottom() + 20, 109, 236 }; }
Rectangle<int> AirliftEditor::meterArea() const { return { 780, 64, 200, getHeight() - 64 }; }

void AirliftEditor::resized()
{
    for (int i = 0; i < modeButtons.size(); ++i)
        modeButtons[i]->setBounds (14, 64 + 18 + 22 + i * 62, 232, 56);

    const auto card = cardArea();
    advancedButton.setBounds (card.getRight() - 18 - 132, card.getY() + 14, 132, 34);

    const int cw = (card.getWidth() - 36 - 24) / 4;
    for (int i = 0; i < cells.size(); ++i)
        cells[i]->setBounds (card.getX() + 18 + (i % 4) * (cw + 8), card.getY() + 96 + (i / 4) * 84, cw, 76);
    for (int t = 0; t < 2; ++t) triggerButtons[t].setBounds (card.getX() + 18 + 118 + t * 104, card.getY() + 266, 98, 32);
    revertButton.setBounds (card.getRight() - 18 - 120, card.getY() + 316, 120, 22);

    for (int i = 0; i < 4; ++i)
    {
        const auto k = knobCard (i);
        knobs[i].slider.setBounds (k.getX() + 6, k.getY() + 10, k.getWidth() - 12, 96);
    }

    const int by = knobCard (0).getBottom() + 20;
    listenButton.setBounds (284, by, 230, 44);
    resetButton.setBounds (284 + 472 - 200, by, 200, 44);
}

void AirliftEditor::paint (Graphics& g)
{
    g.fillAll (col::bg);

    // ---- header ----
    g.setColour (col::header); g.fillRect (0, 0, getWidth(), 64);
    g.setColour (col::line); g.fillRect (0, 63, getWidth(), 1);
    g.setColour (col::text);
    drawSpaced (g, "AIRLIFT", { 24, 0, 160, 64 }, uiFont (24.0f, true), 0.14f, Justification::centredLeft);
    g.setColour (col::dim);
    g.setFont (uiFont (13.0f));
    g.drawText (CharPointer_UTF8 ("Upward HF lift \xe2\x86\x92 high-frequency limiter"), 168, 0, 360, 66, Justification::centredLeft);
    g.setFont (monoFont (12.0f));
    g.drawText ("Latency " + String (proc.getLatencyMs()) + " ms  |  by Emersonar", getWidth() - 344, 0, 320, 64, Justification::centredRight);

    // ---- mode list ----
    g.setColour (col::side); g.fillRect (0, 64, 260, getHeight() - 64);
    g.setColour (col::line); g.fillRect (260, 64, 1, getHeight() - 64);
    g.setColour (col::dim);
    drawSpaced (g, CharPointer_UTF8 ("MODE \xe2\x80\x94 PICK BY SOURCE"), { 24, 82, 230, 14 }, uiFont (11.0f, true), 0.16f, Justification::centredLeft);

    // ---- mode card ----
    const auto& m = airlift::kModes[proc.getModeIndex()];
    const auto card = cardArea().toFloat();
    g.setColour (col::card); g.fillRoundedRectangle (card, 10.0f);
    g.setColour (col::line); g.drawRoundedRectangle (card.reduced (0.5f), 10.0f, 1.0f);
    const auto ci = cardArea();
    g.setColour (col::text);
    g.setFont (uiFont (20.0f, true));
    g.drawText (m.name, ci.getX() + 18, ci.getY() + 14, 260, 30, Justification::centredLeft);
    g.setColour (col::soft);
    g.setFont (uiFont (13.0f));
    g.drawFittedText (m.blurb, ci.getX() + 18, ci.getY() + 48, ci.getWidth() - 36, 36, Justification::topLeft, 2);
    if (proc.advancedOpen)
    {
        g.setColour (col::dim);
        drawSpaced (g, "LIMITER TRIGGER", { ci.getX() + 18, ci.getY() + 266, 116, 32 }, uiFont (10.0f), 0.12f, Justification::centredLeft);
        const bool bright = proc.apvts.getRawParameterValue (ParamIDs::trigger)->load() < 0.5f;
        const int tx = ci.getX() + 18 + 118 + 208 + 4;
        g.setColour (col::soft);
        g.setFont (uiFont (11.0f));
        g.drawFittedText (bright ? "Treble vs. the body of the sound. Works at any input level."
                                 : "How loud the treble is. Needs a hotter input to trigger.",
                          tx, ci.getY() + 262, ci.getRight() - 18 - tx, 40, Justification::centredLeft, 3);
        g.setColour (col::dim);
        g.setFont (uiFont (11.0f));
        g.drawText (proc.isAdvancedCustom() ? "Custom: these settings differ from the mode's recipe."
                                            : "The mode's own settings. Edits are saved with your session.",
                    ci.getX() + 18, ci.getY() + 316, ci.getWidth() - 160, 22, Justification::centredLeft);
    }

    // ---- knob cards ----
    for (int i = 0; i < 4; ++i)
    {
        const auto k = knobCard (i);
        g.setColour (col::card); g.fillRoundedRectangle (k.toFloat(), 10.0f);
        g.setColour (col::line); g.drawRoundedRectangle (k.toFloat().reduced (0.5f), 10.0f, 1.0f);
        g.setColour (col::text);
        drawSpaced (g, knobs[i].label, { k.getX(), k.getY() + 114, k.getWidth(), 18 }, uiFont (14.0f, true), 0.06f, Justification::centred);

        String v;
        if (i == 0)
        {
            const float maxLift = proc.apvts.getRawParameterValue (ParamIDs::maxLift)->load();
            const float air = proc.apvts.getRawParameterValue (ParamIDs::air)->load();
            v = "+" + String (air / 100.0f * maxLift, 1) + " dB max";
        }
        else v = proc.apvts.getParameter (knobs[i].id)->getCurrentValueAsText() + (i == 2 ? " wet" : "");
        g.setColour (knobs[i].colour);
        g.setFont (monoFont (14.0f));
        g.drawFittedText (v, k.getX() + 4, k.getY() + 136, k.getWidth() - 8, 36, Justification::centred, 2);
        g.setColour (col::dim);
        g.setFont (uiFont (11.0f));
        g.drawFittedText (knobs[i].hint, k.getX() + 8, k.getY() + 180, k.getWidth() - 16, 44, Justification::centredTop, 3);
    }

    // ---- meters ----
    const auto ma = meterArea();
    g.setColour (col::side); g.fillRect (ma);
    g.setColour (col::line); g.fillRect (ma.getX(), ma.getY(), 1, ma.getHeight());
    g.setColour (col::dim);
    drawSpaced (g, "METERS", { ma.getX() + 16, ma.getY() + 18, 160, 14 }, uiFont (11.0f, true), 0.16f, Justification::centredLeft);

    const bool bright = proc.apvts.getRawParameterValue (ParamIDs::trigger)->load() < 0.5f;
    // trigger meter scale: brightness -30..+12 dB (treble over body), level -48..0 dBFS
    const float tLo = bright ? -30.0f : -48.0f, tHi = bright ? 12.0f : 0.0f;
    auto tPos = [&] (float v) { return (v - tLo) / (tHi - tLo); };
    auto signedDb = [] (float v) { return (v >= 0.05f ? "+" : (v <= -0.05f ? String (CharPointer_UTF8 ("\xe2\x88\x92")) : String())) + String (std::abs (v), 1); };
    const String minus (CharPointer_UTF8 ("\xe2\x88\x92"));

    struct M { String label; Colour c; String read; float lvl; float thr; };
    const M meters[] = {
        { "AIR ADDED", col::amber, "+" + String (mAir, 1), mAir / 16.0f, -1.0f },
        { bright ? "BRIGHT" : "HF LEVEL", col::soft, mTrig <= -99.0f ? minus + String (CharPointer_UTF8 ("\xe2\x88\x9e")) : signedDb (mTrig),
          tPos (mTrig), tPos (mThr) },
        { "LIMIT GR",  col::blue,  minus + String (mGr, 1), mGr / 12.0f, -1.0f },
        { "OUT",       Colour (0xffd9d6cf), mOut <= -99.0f ? minus + String (CharPointer_UTF8 ("\xe2\x88\x9e")) : signedDb (mOut), (mOut + 48.0f) / 48.0f, -1.0f } };
    const int top = ma.getY() + 48, bottom = ma.getBottom() - 84, colW = (ma.getWidth() - 24) / 4;
    const int segs = 16, gap = 3;
    const float segH = (float) (bottom - top - gap * (segs - 1)) / (float) segs;
    for (int i = 0; i < 4; ++i)
    {
        const auto& mt = meters[i];
        const int cx = ma.getX() + 12 + i * colW + colW / 2;
        const int lit = roundToInt (jlimit (0.0f, 1.0f, mt.lvl) * segs);
        const int thrSeg = mt.thr >= 0.0f ? roundToInt (jlimit (0.0f, 1.0f, mt.thr) * segs) : segs + 1;
        for (int s = 0; s < segs; ++s)
        {
            const float y = (float) bottom - (float) (s + 1) * segH - (float) (s * gap);
            // on the trigger meter, segments past the limiter threshold light blue: that's where it limits
            const Colour on = (mt.thr >= 0.0f && s >= thrSeg) ? col::blue : mt.c;
            g.setColour (s < lit ? on : col::segOff);
            g.fillRoundedRectangle ((float) cx - 9.0f, y, 18.0f, segH, 2.0f);
        }
        if (mt.thr >= 0.0f)
        {
            // threshold marker: a line across the bar with a pointer, set by SMOOTH
            const float ty = (float) bottom - jlimit (0.0f, 1.0f, mt.thr) * (float) (bottom - top);
            g.setColour (col::blue);
            g.fillRect ((float) cx - 13.0f, ty - 1.0f, 26.0f, 2.0f);
            Path tri; tri.addTriangle ((float) cx - 19.0f, ty - 5.0f, (float) cx - 19.0f, ty + 5.0f, (float) cx - 13.0f, ty);
            g.fillPath (tri);
        }
        g.setColour (mt.thr >= 0.0f && mt.lvl >= mt.thr ? col::blue : mt.c);
        g.setFont (monoFont (11.0f));
        g.drawText (mt.read, cx - colW / 2, bottom + 8, colW, 16, Justification::centred);
        g.setColour (col::dim);
        g.setFont (uiFont (9.5f));
        g.drawFittedText (mt.label, cx - colW / 2, bottom + 26, colW, 26, Justification::centredTop, 2);
        if (mt.thr >= 0.0f)
        {
            g.setColour (col::blue);
            g.setFont (monoFont (10.0f));
            g.drawFittedText ("limit\n" + signedDb (mThr), cx - colW / 2, bottom + 50, colW, 28, Justification::centredTop, 2);
        }
    }
}

void AirliftEditor::timerCallback()
{
    auto follow = [] (float& v, float target, float down) { v = target > v ? target : v + (target - v) * down; };
    follow (mAir, proc.getMeterAirDb(), 0.15f);
    follow (mGr, proc.getMeterGrDb(), 0.15f);
    follow (mOut, jmax (-100.0f, proc.getMeterOutDb()), 0.12f);
    follow (mTrig, jmax (-100.0f, proc.getMeterTrigDb()), 0.12f);
    mThr = proc.getMeterThrDb();
    {
        // keep the threshold marker live when no audio is running: compute it from SMOOTH and the trigger
        const float sm = proc.apvts.getRawParameterValue (ParamIDs::smooth)->load() / 100.0f;
        const bool br = proc.apvts.getRawParameterValue (ParamIDs::trigger)->load() < 0.5f;
        mThr = br ? 6.0f - 24.0f * sm : -8.0f - 24.0f * sm;
    }
    const int trig = proc.apvts.getRawParameterValue (ParamIDs::trigger)->load() < 0.5f ? 0 : 1;
    for (int t = 0; t < 2; ++t) triggerButtons[t].setToggleState (t == trig, dontSendNotification);

    const int mode = proc.getModeIndex();
    if (mode != shownMode)
    {
        shownMode = mode;
        for (int i = 0; i < modeButtons.size(); ++i) modeButtons[i]->setToggleState (i == mode, dontSendNotification);
    }
    const bool custom = proc.advancedOpen && proc.isAdvancedCustom();
    if (custom != shownCustom) { shownCustom = custom; }
    revertButton.setVisible (custom);
    repaint();
}
