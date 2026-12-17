#include "PluginEditor.h"
#include "BinaryData.h"
#include <cmath>

using namespace juce;
using namespace airlift::ui;

// ================================================================ themes
namespace
{
    Colour hex (uint32 rgb) { return Colour (0xff000000 | rgb); }

    Theme makeTeal()
    {
        Theme t; t.name = "Atomic teal";
        t.bg = hex (0x0f2a2b); t.top1 = hex (0x17393a); t.top2 = hex (0x112d2e); t.toptext = hex (0xf4ead6); t.topline = hex (0x3f6764);
        t.topwell = hex (0x0b2021); t.topacc = hex (0xf2b44e); t.chromeA = hex (0xe9eef0); t.chromeB = hex (0x5d686c);
        t.panel1 = hex (0x173a3a); t.panel2 = hex (0x123031); t.line = hex (0x2f5654); t.line2 = hex (0x41696a); t.hi = Colours::white.withAlpha (0.08f);
        t.well = hex (0x0a1f20); t.track = hex (0x2c4c4b); t.text = hex (0xf4ead6); t.soft = hex (0xcfd9cf); t.dim = hex (0x93b3ad);
        t.air = hex (0xff8f6b); t.smooth = hex (0x8fd3f7); t.ink = hex (0x0c1d1e); t.face = hex (0x1a2423); t.pointer = hex (0xf4ead6);
        t.glass = hex (0x081718); t.glass2 = hex (0x0d2324); t.grid = hex (0x173233); t.gdim = hex (0x6f918d); t.gspec = hex (0x4c6f6c); t.gline = hex (0xf4ead6);
        return t;
    }
    Theme makeOxblood()
    {
        Theme t; t.name = "Oxblood";
        t.bg = hex (0x26161a); t.top1 = hex (0x381d23); t.top2 = hex (0x2b161b); t.toptext = hex (0xf4e6d0); t.topline = hex (0x6a3f45);
        t.topwell = hex (0x1d0e11); t.topacc = hex (0xe5b862); t.chromeA = hex (0xf1e2c4); t.chromeB = hex (0x7c6138);
        t.panel1 = hex (0x34202a); t.panel2 = hex (0x2a1920); t.line = hex (0x4a2d35); t.line2 = hex (0x6a4a3f); t.hi = Colour (255, 220, 180).withAlpha (0.07f);
        t.well = hex (0x1b0f12); t.track = hex (0x4b3236); t.text = hex (0xf4e6d0); t.soft = hex (0xdcc8ad); t.dim = hex (0xb39b86);
        t.air = hex (0xffb07c); t.smooth = hex (0x9cc8e6); t.ink = hex (0x24140f); t.face = hex (0x2a1a16); t.pointer = hex (0xf4e6d0);
        t.glass = hex (0x140a0c); t.glass2 = hex (0x1e1013); t.grid = hex (0x2e1a1f); t.gdim = hex (0x93787a); t.gspec = hex (0x6a4a4c); t.gline = hex (0xf4e6d0);
        return t;
    }

    Typeface::Ptr face (const void* data, size_t size) { return Typeface::createSystemTypefaceFor (data, size); }
    Typeface::Ptr tLight()    { static auto t = face (BinaryData::MontserratLight_ttf, BinaryData::MontserratLight_ttfSize); return t; }
    Typeface::Ptr tRegular()  { static auto t = face (BinaryData::MontserratRegular_ttf, BinaryData::MontserratRegular_ttfSize); return t; }
    Typeface::Ptr tSemibold() { static auto t = face (BinaryData::MontserratSemiBold_ttf, BinaryData::MontserratSemiBold_ttfSize); return t; }
    Typeface::Ptr tBold()     { static auto t = face (BinaryData::MontserratBold_ttf, BinaryData::MontserratBold_ttfSize); return t; }
    Typeface::Ptr tMono()     { static auto t = face (BinaryData::JetBrainsMonoRegular_ttf, BinaryData::JetBrainsMonoRegular_ttfSize); return t; }
    Font fromFace (Typeface::Ptr p, float h) { return Font (FontOptions (p).withHeight (h)); }

    void spaced (Graphics& g, const String& s, Rectangle<float> r, Font f, float kern, Justification j)
    {
        f.setExtraKerningFactor (kern); g.setFont (f); g.drawText (s, r, j, false);
    }
    void dotted (Graphics& g, Point<float> a, Point<float> b, Colour c)
    {
        Path p; p.startNewSubPath (a); p.lineTo (b);
        const float dash[] = { 2.5f, 3.5f };
        Path d; PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded).createDashedStroke (d, p, dash, 2);
        g.setColour (c.withAlpha (0.85f)); g.fillPath (d);
    }
    void card (Graphics& g, Rectangle<float> r, const Theme& t, float radius = 16.0f)
    {
        g.setGradientFill (ColourGradient (t.panel1, r.getX(), r.getY(), t.panel2, r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, radius);
        g.setColour (t.line); g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
        g.setColour (t.hi); g.drawLine (r.getX() + radius, r.getY() + 1.0f, r.getRight() - radius, r.getY() + 1.0f, 1.0f);
    }
}

const Theme& airlift::ui::theme (int index)
{
    static const Theme themes[kNumThemes] = { makeTeal(), makeOxblood() };
    return themes[jlimit (0, kNumThemes - 1, index)];
}

Font Fonts::light (float h)    { return fromFace (tLight(), h); }
Font Fonts::regular (float h)  { return fromFace (tRegular(), h); }
Font Fonts::semibold (float h) { return fromFace (tSemibold(), h); }
Font Fonts::bold (float h)     { return fromFace (tBold(), h); }
Font Fonts::mono (float h)     { return fromFace (tMono(), h); }

// ================================================================ look and feel
void airlift::ui::LookAndFeel::applyTheme()
{
    setColour (PopupMenu::backgroundColourId, t->topwell);
    setColour (PopupMenu::textColourId, t->toptext);
    setColour (PopupMenu::highlightedBackgroundColourId, t->topacc);
    setColour (PopupMenu::highlightedTextColourId, t->ink);
    setColour (ComboBox::textColourId, t->text);
    setColour (ComboBox::arrowColourId, t->air);
    setColour (TooltipWindow::backgroundColourId, t->topwell);
    setColour (TooltipWindow::textColourId, t->toptext);
}

// Draft B's console knob: brass cap, dark centre, a straight line pointer. An ingredient knob shows Ghost Note's
// "plays at" language: the arc is solid to where it plays (after its macro) and dashed on to its own setting.
void airlift::ui::LookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float start, float end, Slider& s)
{
    const float size = (float) jmin (w, h), c0x = (float) x + (float) w * 0.5f, c0y = (float) y + (float) h * 0.5f;
    const float r = size * 0.42f, sw = jmax (3.0f, size * 0.06f);
    const Colour accent = s.findColour (Slider::rotarySliderFillColourId);
    auto arcPath = [&] (float a0, float a1) { Path p; p.addCentredArc (c0x, c0y, r, r, 0.0f, a0, a1, true); return p; };

    g.setColour (t->track);
    g.strokePath (arcPath (start, end), PathStrokeType (sw, PathStrokeType::curved, PathStrokeType::rounded));
    const float own = start + pos * (end - start);
    const bool hasPlays = s.getProperties().contains ("plays");
    const float plays = hasPlays ? jlimit (0.0f, 1.0f, (float) s.getProperties()["plays"]) : pos;
    const float pa = start + plays * (end - start);
    if (plays > 0.004f)
    {
        g.setColour (accent);
        g.strokePath (arcPath (start, pa), PathStrokeType (sw, PathStrokeType::curved, PathStrokeType::rounded));
    }
    if (hasPlays && pos - plays > 0.01f)
    {
        Path d; const float dash[] = { sw * 0.9f, sw * 0.8f };
        PathStrokeType (sw, PathStrokeType::curved, PathStrokeType::butt).createDashedStroke (d, arcPath (pa, own), dash, 2);
        g.setColour (accent.withAlpha (0.9f)); g.fillPath (d);
    }

    const float cap = size * 0.30f;
    g.setColour (Colours::black.withAlpha (0.5f));
    g.fillEllipse (c0x - cap, c0y - cap + 1.5f, cap * 2, cap * 2);
    g.setGradientFill (ColourGradient (hex (0xe8c983), c0x - cap, c0y - cap, hex (0x6e5229), c0x + cap, c0y + cap, false));
    g.fillEllipse (c0x - cap, c0y - cap, cap * 2, cap * 2);
    const float fr = cap * 0.72f;
    g.setColour (t->face); g.fillEllipse (c0x - fr, c0y - fr, fr * 2, fr * 2);
    g.setColour (hex (0x8c6b38)); g.drawEllipse (c0x - fr, c0y - fr, fr * 2, fr * 2, 1.0f);
    g.setColour (t->pointer);
    g.drawLine (c0x + cap * 0.25f * std::sin (own), c0y - cap * 0.25f * std::cos (own),
                c0x + cap * 0.78f * std::sin (own), c0y - cap * 0.78f * std::cos (own), jmax (2.0f, size * 0.035f));
}

// the OUTPUT trim beside the OUT meter: a thin track with ticks and a brass handle
void airlift::ui::LookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle, Slider&)
{
    const float tx = (float) x + 3.0f;
    g.setColour (t->line2); g.fillRect (tx, (float) y, 2.0f, (float) h);
    g.setColour (t->dim);
    for (int k = 0; k <= 4; ++k) g.fillRect (tx - 2.0f, (float) y + (float) h * (float) k / 4.0f, 6.0f, 1.0f);
    Rectangle<float> hd (tx - 8.0f, pos - 5.0f, 18.0f, 10.0f);
    g.setColour (Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (hd.translated (0, 1.0f), 3.0f);
    g.setGradientFill (ColourGradient (hex (0xe8c983), 0, hd.getY(), hex (0x8c6b38), 0, hd.getBottom(), false));
    g.fillRoundedRectangle (hd, 3.0f);
    ignoreUnused (w);
}

void airlift::ui::LookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool)
{
    const auto style = b.getProperties().getWithDefault ("style", "round").toString();
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    if (style == "seg")   // one half of a two-way switch
    {
        if (b.getToggleState()) { g.setColour (t->smooth); g.fillRoundedRectangle (r.reduced (2.0f), r.getHeight() * 0.5f - 2.0f); }
        return;
    }
    if (style == "listen")
    {
        g.setColour (b.getToggleState() ? t->smooth : t->well); g.fillEllipse (r);
        g.setColour (t->smooth); g.drawEllipse (r, 1.0f);
        return;
    }
    // header round buttons
    g.setColour (over ? t->topwell.brighter (0.1f) : t->topwell); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (t->topline); g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
}

void airlift::ui::LookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    const auto style = b.getProperties().getWithDefault ("style", "round").toString();
    auto r = b.getLocalBounds().toFloat();
    if (style == "seg")
    {
        g.setColour (b.getToggleState() ? t->ink : t->soft);
        g.setFont (Fonts::semibold (11.0f)); g.drawText (b.getButtonText(), r, Justification::centred);
        return;
    }
    const Colour c = style == "listen" ? (b.getToggleState() ? t->ink : t->smooth) : t->toptext;
    g.setColour (c);
    const auto icon = b.getProperties().getWithDefault ("icon", "").toString();
    const auto cx = r.getCentreX(), cy = r.getCentreY();
    if (icon == "prev" || icon == "next")
    {
        Path p; const float s = 5.0f;
        if (icon == "prev") p.addTriangle (cx + s * 0.7f, cy - s, cx + s * 0.7f, cy + s, cx - s, cy);
        else                p.addTriangle (cx - s * 0.7f, cy - s, cx - s * 0.7f, cy + s, cx + s, cy);
        g.fillPath (p);
    }
    else if (icon == "gear")
    {
        Path p; const float ro = 8.0f, ri = 6.0f;
        for (int k = 0; k < 16; ++k)
        {
            const float a = MathConstants<float>::twoPi * (float) k / 16.0f, rr = (k / 2) % 2 == 0 ? ro : ri;
            const Point<float> pt (cx + rr * std::sin (a), cy - rr * std::cos (a));
            if (k == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }
        p.closeSubPath();
        g.strokePath (p, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));
        g.drawEllipse (cx - 2.6f, cy - 2.6f, 5.2f, 5.2f, 1.6f);
    }
    else if (icon == "phones")
    {
        Path p; p.addCentredArc (cx, cy + 1.0f, 7.0f, 7.0f, 0.0f, -MathConstants<float>::halfPi - 0.3f, MathConstants<float>::halfPi + 0.3f, true);
        g.strokePath (p, PathStrokeType (1.8f, PathStrokeType::curved, PathStrokeType::rounded));
        g.drawRoundedRectangle (cx - 8.0f, cy + 1.5f, 3.6f, 6.5f, 1.4f, 1.8f);
        g.drawRoundedRectangle (cx + 4.4f, cy + 1.5f, 3.6f, 6.5f, 1.4f, 1.8f);
    }
}

void airlift::ui::LookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    const bool preset = box.getProperties().getWithDefault ("preset", false);
    auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (preset ? t->topwell : t->well); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (preset ? t->topline : t->line2); g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
    Path arrow; const float ax = (float) w - (preset ? 22.0f : 14.0f), ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4.0f, ay - 2.5f, ax + 4.0f, ay - 2.5f, ax, ay + 3.0f);
    g.setColour (preset ? t->topacc : t->air); g.fillPath (arrow);
    if (preset)
    {
        const int id = box.getSelectedId();
        if (id <= 0) return;
        const auto& m = airlift::kPresets[id - 1];
        g.setColour (t->toptext);
        const Font fn = Fonts::semibold (14.0f);
        g.setFont (fn);
        const float nw = (float) GlyphArrangement::getStringWidthInt (fn, m.name);
        g.drawText (m.name, Rectangle<float> (16.0f, 0, nw + 4.0f, (float) h), Justification::centredLeft);
        g.setColour (t->toptext.withAlpha (0.75f)); g.setFont (Fonts::regular (11.0f));
        const bool edited = box.getProperties().getWithDefault ("edited", false);
        g.drawText (m.source, Rectangle<float> (16.0f + nw + 10.0f, 0, ax - nw - 60.0f, (float) h), Justification::centredLeft, true);
        if (edited)
        {
            g.setColour (t->topacc); g.setFont (Fonts::regular (10.0f));
            g.drawText ("edited", Rectangle<float> (ax - 62.0f, 0, 48.0f, (float) h), Justification::centredRight);
        }
    }
}

void airlift::ui::LookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
{
    if ((bool) box.getProperties().getWithDefault ("preset", false)) { label.setBounds (0, 0, 0, 0); return; }
    label.setBounds (8, 1, box.getWidth() - 24, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (Justification::centredLeft);
}

Font airlift::ui::LookAndFeel::getComboBoxFont (ComboBox&) { return Fonts::regular (11.0f); }
Font airlift::ui::LookAndFeel::getPopupMenuFont() { return Fonts::regular (13.0f); }
void airlift::ui::LookAndFeel::drawPopupMenuBackground (Graphics& g, int w, int h)
{
    g.fillAll (t->topwell); g.setColour (t->topline); g.drawRect (0, 0, w, h, 1);
}

// ================================================================ spectrum
Spectrum::Spectrum (AirliftProcessor& p) : proc (p)
{
    setOpaque (false);
    holdIn.fill (-200.0f); holdMid.fill (-200.0f); holdOut.fill (-200.0f);
    curIn.fill (-120.0f); curMid.fill (-120.0f); curOut.fill (-120.0f);
    startTimerHz (60);
}
Spectrum::~Spectrum() { stopTimer(); }

float Spectrum::fHi() const { return (float) jmin (20000.0, 0.47 * jmax (8000.0, proc.getRate())); }

void Spectrum::configure (double rate)
{
    // about a 21 ms window at any rate: 1024 at 44.1/48 kHz, 2048 at 88.2/96, 4096 at 176.4/192.
    // Short enough to catch an "s" or a hat hit at its real height, fine enough (about 47 Hz) to resolve 1/12 octave from 1 kHz up.
    order = rate < 60000.0 ? 10 : (rate < 120000.0 ? 11 : 12);
    size = 1 << order; hop = size / 4;   // 75% overlap: every moment of audio lands near a window's centre
    fft = std::make_unique<dsp::FFT> (order);
    win.assign ((size_t) size, 0.0f);
    for (int i = 0; i < size; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (MathConstants<float>::twoPi * (float) i / (float) size);
    shownRate = rate;
    done = proc.getSpecWritten();
}

void Spectrum::analyse (const float* src, std::array<float, kPoints>& hold)
{
    std::fill (buf.begin(), buf.end(), 0.0f);
    for (int i = 0; i < size; ++i) buf[(size_t) i] = src[i] * win[(size_t) i];
    fft->performFrequencyOnlyForwardTransform (buf.data());
    const double sr = jmax (8000.0, proc.getRate());
    const float norm = Decibels::gainToDecibels (4.0f / (float) size);   // full-scale sine reads about 0 dB (Hann gain compensated)
    const double lo = fLo(), ratio = fHi() / lo;
    for (int k = 0; k < kPoints; ++k)
    {
        // 1/12-octave average around each display frequency
        const double f = lo * std::pow (ratio, (double) k / (kPoints - 1));
        const double f0 = f * std::pow (2.0, -1.0 / 24.0), f1 = f * std::pow (2.0, 1.0 / 24.0);
        int b0 = (int) std::floor (f0 / sr * size), b1 = (int) std::ceil (f1 / sr * size);
        b0 = jlimit (1, size / 2 - 1, b0); b1 = jlimit (b0 + 1, size / 2, b1);
        double e = 0; for (int bn = b0; bn < b1; ++bn) e += (double) buf[(size_t) bn] * buf[(size_t) bn];
        const float db = (float) (10.0 * std::log10 (e / (b1 - b0) + 1.0e-20)) + norm;
        hold[(size_t) k] = jmax (hold[(size_t) k], db);
    }
}

void Spectrum::timerCallback()
{
    const double rate = jmax (8000.0, proc.getRate());
    if (fft == nullptr || rate != shownRate) configure (rate);

    // analyse every hop written since the last frame, holding each band's peak
    const juce::int64 written = proc.getSpecWritten();
    if (written - done > AirliftProcessor::kSpecLen - size - 4096) done = written - (AirliftProcessor::kSpecLen - size - 4096);   // fell behind (window hidden): catch up
    int hops = 0;
    while (done + hop <= written && hops < 64)
    {
        done += hop; ++hops;
        if (done < size) continue;
        proc.copySpectrum (done, a.data(), b.data(), c.data(), size);
        analyse (a.data(), holdIn); analyse (b.data(), holdMid); analyse (c.data(), holdOut);
    }

    // ballistics: rise at once to the held peak, then fall at a fixed rate
    const double now = Time::getMillisecondCounterHiRes();
    const float dt = lastMs > 0 ? (float) jlimit (0.0, 0.25, (now - lastMs) * 0.001) : 1.0f / 60.0f;
    lastMs = now;
    const float fall = (speedMode == 0 ? 60.0f : (speedMode == 1 ? 30.0f : 12.0f)) * dt;
    const float rise = speedMode == 2 ? 0.5f : 1.0f;
    if (hops > 0)
    {
        for (auto [hold, cur] : { std::pair<std::array<float, kPoints>*, std::array<float, kPoints>*> { &holdIn, &curIn }, { &holdMid, &curMid }, { &holdOut, &curOut } })
            for (int k = 0; k < kPoints; ++k)
            {
                float& cv = (*cur)[(size_t) k]; const float h = (*hold)[(size_t) k];
                if (! hasData) cv = h;
                else cv = h > cv ? cv + (h - cv) * rise : jmax (h, cv - fall);
                (*hold)[(size_t) k] = -200.0f;
            }
        hasData = true;
    }

    if ((++histPos % 2) == 0)   // the history strip keeps its ~9 s span at 30 steps a second
    {
        const int hp = (histPos / 2) % (int) history.size();
        history[(size_t) hp] = proc.getMeterSmoothDb();
    }
    bright = bright < proc.getMeterTrigDb() ? proc.getMeterTrigDb() : bright + (proc.getMeterTrigDb() - bright) * 0.08f;
    thr = proc.getMeterThrDb();
    repaint();
}

Rectangle<float> Spectrum::plot() const
{
    const auto b = getLocalBounds().toFloat();
    const Rectangle<float> spec (b.getX(), b.getY(), b.getWidth(), 132.0f);
    return { spec.getX() + 12.0f, spec.getY() + 10.0f, spec.getWidth() - 24.0f, spec.getHeight() - 30.0f };
}

Rectangle<float> Spectrum::limitTrack() const
{
    const auto b = getLocalBounds().toFloat();
    const Rectangle<float> brightRow (b.getX(), 132.0f + 8.0f + 34.0f + 8.0f, b.getWidth(), 14.0f);
    return { brightRow.getX() + 88.0f, brightRow.getCentreY() - 3.0f, brightRow.getWidth() - 88.0f - 120.0f, 6.0f };
}

RangedAudioParameter* Spectrum::param (Handle h) const
{
    return proc.apvts.getParameter (h == lift ? ParamIDs::liftHz : (h == smoothStart ? ParamIDs::smoothHz : ParamIDs::smLimit));
}

Spectrum::Handle Spectrum::hit (Point<float> p) const
{
    const auto pl = plot();
    auto xOf = [&] (const char* id) { const float f = jlimit (fLo(), fHi(), proc.apvts.getRawParameterValue (id)->load());
                                      return pl.getX() + pl.getWidth() * (float) (std::log (f / fLo()) / std::log (fHi() / fLo())); };
    // coral (Air starts) is grabbed in the lower half of the plot, blue (Smooth starts) in the upper half, so they can share an x
    if (p.y > pl.getY() - 10.0f && p.y < pl.getBottom() + 18.0f)
    {
        const bool upper = p.y < pl.getCentreY();
        const float dl = std::abs (p.x - xOf (ParamIDs::liftHz)), ds = std::abs (p.x - xOf (ParamIDs::smoothHz));
        if (upper && ds < 8.0f) return smoothStart;
        if (! upper && dl < 8.0f) return lift;
        if (dl < 8.0f) return lift;
        if (ds < 8.0f) return smoothStart;
    }
    const bool br = proc.apvts.getRawParameterValue (ParamIDs::trigger)->load() < 0.5f;
    const float lo = br ? -30.0f : -48.0f, hi = br ? 12.0f : 0.0f;
    const auto tr = limitTrack();
    const float tx = tr.getX() + tr.getWidth() * jlimit (0.0f, 1.0f, (thr - lo) / (hi - lo));
    if (std::abs (p.x - tx) < 8.0f && std::abs (p.y - tr.getCentreY()) < 12.0f
        && proc.apvts.getRawParameterValue (ParamIDs::smooth)->load() > 0.5f) return limit;
    return none;
}

void Spectrum::dragTo (float x)
{
    if (dragging == lift || dragging == smoothStart)
    {
        const auto pl = plot();
        const float frac = jlimit (0.0f, 1.0f, (x - pl.getX()) / pl.getWidth());
        const float f = fLo() * std::pow (fHi() / fLo(), frac);
        auto* p = param (dragging);
        p->setValueNotifyingHost (p->convertTo0to1 (dragging == lift ? jlimit (1000.0f, 16000.0f, f) : jlimit (2000.0f, 16000.0f, f)));
    }
    else if (dragging == limit)
    {
        // the marker is the limit: threshold = base - 24 x (SMOOTH x Limit), so dragging it sets the Limit amount
        const bool br = proc.apvts.getRawParameterValue (ParamIDs::trigger)->load() < 0.5f;
        const float lo = br ? -30.0f : -48.0f, hi = br ? 12.0f : 0.0f, base = br ? 6.0f : -8.0f;
        const auto tr = limitTrack();
        const float target = lo + (hi - lo) * jlimit (0.0f, 1.0f, (x - tr.getX()) / tr.getWidth());
        const float sm = proc.apvts.getRawParameterValue (ParamIDs::smooth)->load() / 100.0f;
        if (sm < 0.005f) return;
        const float lim = jlimit (0.0f, 100.0f, 100.0f * (base - target) / (24.0f * sm));
        auto* p = param (limit); p->setValueNotifyingHost (p->convertTo0to1 (lim));
    }
}

void Spectrum::mouseMove (const MouseEvent& e)
{
    const auto h = hit (e.position);
    if (h != hover) { hover = h; setMouseCursor (h == none ? MouseCursor::NormalCursor : MouseCursor::LeftRightResizeCursor); repaint(); }
}
void Spectrum::mouseExit (const MouseEvent&) { if (dragging == none && hover != none) { hover = none; setMouseCursor (MouseCursor::NormalCursor); repaint(); } }
void Spectrum::mouseDown (const MouseEvent& e)
{
    dragging = hit (e.position);
    if (dragging != none) { param (dragging)->beginChangeGesture(); dragTo (e.position.x); }
}
void Spectrum::mouseDrag (const MouseEvent& e) { if (dragging != none) dragTo (e.position.x); }
void Spectrum::mouseUp (const MouseEvent&)
{
    if (dragging != none) param (dragging)->endChangeGesture();
    dragging = none; repaint();
}
void Spectrum::mouseDoubleClick (const MouseEvent& e)
{
    // double-click a handle: back to the current preset's value
    const auto h = hit (e.position);
    if (h == none) return;
    const auto& pr = airlift::kPresets[jlimit (0, airlift::kNumPresets - 1, proc.getPresetIndex())];
    auto* p = param (h);
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->convertTo0to1 (h == lift ? pr.liftHz : (h == smoothStart ? pr.smoothHz : pr.limit)));
    p->endChangeGesture();
}

void Spectrum::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const Rectangle<float> spec (b.getX(), b.getY(), b.getWidth(), 132.0f), hist (b.getX(), spec.getBottom() + 8.0f, b.getWidth(), 34.0f);
    const Rectangle<float> brightRow (b.getX(), hist.getBottom() + 8.0f, b.getWidth(), 14.0f);

    g.setGradientFill (ColourGradient (t->glass2, 0, spec.getY(), t->glass, 0, spec.getBottom(), false));
    g.fillRoundedRectangle (spec, 12.0f);
    const auto pl = plot();
    const float plotL = pl.getX(), plotR = pl.getRight(), plotB = pl.getBottom(), plotT = pl.getY();
    const double lo = fLo(), hi = fHi();
    auto fx = [&] (double f) { return plotL + (plotR - plotL) * (float) (std::log (f / lo) / std::log (hi / lo)); };
    auto fy = [&] (float db) { return jlimit (plotT, plotB, plotT + (plotB - plotT) * (-6.0f - db) / 84.0f); };   // -6 .. -90 dBFS
    auto px = [&] (int k) { return plotL + (plotR - plotL) * (float) k / (kPoints - 1); };

    struct Tick { double f; const char* l; };
    for (auto tk : { Tick { 1000, "1k" }, Tick { 2000, "2k" }, Tick { 3000, "3k" }, Tick { 5000, "5k" }, Tick { 7000, "7k" }, Tick { 10000, "10k" }, Tick { 15000, "15k" }, Tick { 20000, "20k" } })
    {
        if (tk.f < lo - 1.0 || tk.f > hi + 1.0) continue;
        const float x = fx (tk.f);
        const bool last = tk.f > hi * 0.9;
        g.setColour (t->grid); g.fillRect (x, plotT, 1.0f, plotB - plotT);
        g.setColour (t->gdim); g.setFont (Fonts::mono (9.0f));
        g.drawText (tk.l, Rectangle<float> (last ? x - 40.0f : x + 4.0f, plotB + 4.0f, 36.0f, 12.0f), last ? Justification::centredRight : Justification::centredLeft);
    }

    if (hasData)
    {
        Path pin;
        pin.startNewSubPath (plotL, plotB);
        for (int k = 0; k < kPoints; ++k) pin.lineTo (px (k), fy (curIn[(size_t) k]));
        pin.lineTo (plotR, plotB); pin.closeSubPath();
        g.setColour (t->gspec.withAlpha (0.55f)); g.fillPath (pin);

        // one filled shape per stretch where `high` is above `low` (no seams between slices)
        auto band = [&] (const std::array<float, kPoints>& low, const std::array<float, kPoints>& high, Colour col)
        {
            int k = 0;
            while (k < kPoints)
            {
                while (k < kPoints && high[(size_t) k] - low[(size_t) k] < 0.3f) ++k;
                const int a0 = k;
                while (k < kPoints && high[(size_t) k] - low[(size_t) k] >= 0.3f) ++k;
                const int a1 = k - 1;
                if (a1 <= a0) continue;
                Path q; q.startNewSubPath (px (a0), fy (low[(size_t) a0]));
                for (int j = a0 + 1; j <= a1; ++j) q.lineTo (px (j), fy (low[(size_t) j]));
                for (int j = a1; j >= a0; --j) q.lineTo (px (j), fy (high[(size_t) j]));
                q.closeSubPath();
                g.setColour (col); g.fillPath (q);
            }
        };
        // coral: what AIR added (input up to the sound after AIR)
        band (curIn, curMid, t->air.withAlpha (0.6f));
        // blue: what SMOOTH took away (the output up to the sound after AIR), drawn above the output line
        band (curOut, curMid, t->smooth.withAlpha (0.72f));
        // and a thin blue edge along what the top end would have been without SMOOTH
        {
            Path edge; bool on = false;
            for (int k = 0; k < kPoints; ++k)
            {
                const bool cut = curMid[(size_t) k] - curOut[(size_t) k] > 0.3f;
                if (cut) { if (! on) edge.startNewSubPath (px (k), fy (curMid[(size_t) k])); else edge.lineTo (px (k), fy (curMid[(size_t) k])); }
                on = cut;
            }
            g.setColour (t->smooth); g.strokePath (edge, PathStrokeType (1.2f));
        }

        Path pout;
        pout.startNewSubPath (plotL, fy (curOut[0]));
        for (int k = 1; k < kPoints; ++k) pout.lineTo (px (k), fy (curOut[(size_t) k]));
        g.setColour (t->gline); g.strokePath (pout, PathStrokeType (1.6f));
    }

    // the two start handles: Air starts (coral, on the axis, pointing up) and Smooth starts (blue, at the top, pointing down).
    // Faint guides run through the plot; drag either one left or right.
    auto handle = [&] (const char* id, Handle me, Colour col, bool top, const char* name)
    {
        const float hz = proc.apvts.getRawParameterValue (id)->load();
        const bool below = hz < lo - 1.0;
        const float x = fx (jlimit (lo, hi, (double) hz));
        const bool active = hover == me || dragging == me;
        g.setColour (col.withAlpha (active ? 0.6f : 0.24f));
        for (float y = plotT + (top ? 8.0f : 0.0f); y < plotB - (top ? 0.0f : 6.0f); y += 6.0f) g.fillRect (x - 0.5f, y, 1.0f, 3.0f);
        Path tri;
        const float yb = top ? plotT : plotB;
        if (below) tri.addTriangle (x - 1.0f, yb, x + 7.0f, yb - 5.0f, x + 7.0f, yb + 5.0f);   // pinned at the edge: it's below the view
        else if (top) tri.addTriangle (x, plotT + 6.0f, x - 5.5f, plotT - 3.0f, x + 5.5f, plotT - 3.0f);
        else tri.addTriangle (x, plotB - 6.0f, x - 5.5f, plotB + 3.0f, x + 5.5f, plotB + 3.0f);
        g.setColour (col); g.fillPath (tri);
        if (active)
        {
            const String txt = String (name) + " " + (hz >= 10000.0f ? String (hz / 1000.0f, 1) : String (hz / 1000.0f, 2)) + " kHz";
            g.setFont (Fonts::mono (10.0f));
            const float w = 136.0f, bx = jlimit (plotL, plotR - w, x + 8.0f), by = top ? plotT + 6.0f : plotB - 22.0f;
            g.setColour (t->glass.withAlpha (0.88f)); g.fillRoundedRectangle (bx, by, w, 16.0f, 4.0f);
            g.setColour (col); g.drawText (txt, Rectangle<float> (bx, by, w, 16.0f), Justification::centred);
        }
    };
    handle (ParamIDs::liftHz, lift, t->air, false, "Air starts");
    handle (ParamIDs::smoothHz, smoothStart, t->smooth, true, "Smooth starts");

    // SMOOTH history: the last ~9 seconds, newest on the right
    g.setColour (t->glass); g.fillRoundedRectangle (hist, 8.0f);
    const int m = (int) history.size(); const float bw = (hist.getWidth() - 16.0f) / (float) m;
    const int newest = (histPos / 2) % m;
    for (int k = 0; k < m; ++k)
    {
        const float v = history[(size_t) ((newest + 1 + k) % m)];
        const float bh = jmin (hist.getHeight() - 8.0f, v * 4.6f);
        if (bh > 0.5f) { g.setColour (t->smooth.withAlpha (0.35f + 0.65f * (float) k / (float) m)); g.fillRoundedRectangle (hist.getX() + 8.0f + (float) k * bw, hist.getY() + 4.0f, bw * 0.7f, bh, 1.0f); }
    }

    // BRIGHT: how close the top end is to SMOOTH's limit, with the limit marked; drag the marker to set Limit
    const bool br = proc.apvts.getRawParameterValue (ParamIDs::trigger)->load() < 0.5f;
    const float lo2 = br ? -30.0f : -48.0f, hi2 = br ? 12.0f : 0.0f;
    g.setColour (t->dim);
    spaced (g, br ? "BRIGHT" : "HF LEVEL", { brightRow.getX(), brightRow.getY(), 80.0f, brightRow.getHeight() }, Fonts::bold (9.0f), 0.12f, Justification::centredLeft);
    const auto track = limitTrack();
    g.setColour (t->track); g.fillRoundedRectangle (track, 3.0f);
    const float bp = jlimit (0.0f, 1.0f, (bright - lo2) / (hi2 - lo2)), tp = jlimit (0.0f, 1.0f, (thr - lo2) / (hi2 - lo2));
    g.setColour (bright > thr ? t->smooth : t->soft); g.fillRoundedRectangle (track.withWidth (track.getWidth() * bp), 3.0f);
    const float tx = track.getX() + track.getWidth() * tp;
    const bool lact = hover == limit || dragging == limit;
    g.setColour (t->smooth);
    g.fillRoundedRectangle (tx - (lact ? 3.0f : 2.0f), track.getY() - 5.0f, lact ? 6.0f : 4.0f, track.getHeight() + 10.0f, 2.0f);
    g.setFont (Fonts::mono (11.0f));
    g.drawText ("threshold " + String (thr, 1), Rectangle<float> (track.getRight() + 8.0f, brightRow.getY() - 2.0f, 112.0f, brightRow.getHeight() + 4.0f), Justification::centredRight);
}

// ================================================================ meters
Meters::Meters (AirliftProcessor& p) : proc (p)
{
    trim.setSliderStyle (Slider::LinearVertical);
    trim.setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
    trim.setTitle ("Output");
    trim.setDoubleClickReturnValue (true, 0.0);
    addAndMakeVisible (trim);
    att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, ParamIDs::output, trim);
    trim.onValueChange = [this] { repaint(); };
    startTimerHz (30);
}

void Meters::resized()
{
    const auto r = getLocalBounds().reduced (12, 16).withTrimmedBottom (70);
    const int colW = r.getWidth() * 2 / 7;
    bars[0] = { r.getX() + colW / 2 - 8, r.getY(), 16, r.getHeight() };
    bars[1] = { r.getX() + colW + colW / 2 - 8, r.getY(), 16, r.getHeight() };
    bars[2] = { r.getX() + 2 * colW + colW / 2 - 4, r.getY(), 16, r.getHeight() };
    trim.setBounds (bars[2].getRight() + 4, r.getY() - 5, 20, r.getHeight() + 10);
}

void Meters::timerCallback()
{
    auto follow = [] (float& v, float target, float down) { v = target > v ? target : v + (target - v) * down; };
    follow (mAir, proc.getMeterAirDb(), 0.15f);
    follow (mSm, proc.getMeterSmoothDb(), 0.15f);
    follow (mOut, jmax (-100.0f, proc.getMeterOutDb()), 0.12f);
    repaint();
}

void Meters::paint (Graphics& g)
{
    card (g, getLocalBounds().toFloat(), *t);
    const String minus (CharPointer_UTF8 ("\xe2\x88\x92"));
    struct M { const char* l; Colour c; float lvl; String v; };
    const M ms[3] = { { "AIR", t->air, jmax (0.0f, mAir) / 16.0f, (mAir >= 0.05f ? "+" : "") + String (jmax (0.0f, mAir), 1) },
                      { "SMOOTH", t->smooth, mSm / 12.0f, (mSm >= 0.05f ? minus : String()) + String (mSm, 1) },
                      { "OUT", t->soft, (mOut + 48.0f) / 48.0f, mOut <= -99.0f ? minus + String (CharPointer_UTF8 ("\xe2\x88\x9e")) : (mOut < -0.05f ? minus : String()) + String (std::abs (mOut), 1) } };
    const int segs = 30, gap = 3;
    for (int i = 0; i < 3; ++i)
    {
        const auto& br = bars[i];
        const float sh = ((float) br.getHeight() - gap * (segs - 1)) / segs;
        const int lit = roundToInt (jlimit (0.0f, 1.0f, ms[i].lvl) * segs);
        for (int k = 0; k < segs; ++k)
        {
            const float y = (float) br.getBottom() - (float) (k + 1) * sh - (float) (k * gap);
            g.setColour (k < lit ? ms[i].c : t->well);
            g.fillRoundedRectangle ((float) br.getX(), y, (float) br.getWidth(), sh, 2.0f);
        }
        const Rectangle<float> col ((float) br.getCentreX() - 30.0f, (float) br.getBottom() + 8.0f, 60.0f, 16.0f);
        g.setColour (ms[i].c); g.setFont (Fonts::mono (11.0f)); g.drawText (ms[i].v, col, Justification::centred);
        g.setColour (t->dim); spaced (g, ms[i].l, col.translated (0, 17.0f), Fonts::bold (8.0f), 0.1f, Justification::centred);
    }
    const float y = (float) getHeight() - 30.0f;
    g.setColour (t->line); g.fillRect (12.0f, y - 8.0f, (float) getWidth() - 24.0f, 1.0f);
    g.setColour (t->dim); spaced (g, "OUTPUT", { 12.0f, y, 70.0f, 16.0f }, Fonts::bold (8.0f), 0.12f, Justification::centredLeft);
    g.setColour (t->text); g.setFont (Fonts::mono (11.0f));
    g.drawText (proc.apvts.getParameter (ParamIDs::output)->getCurrentValueAsText(), Rectangle<float> (60.0f, y, (float) getWidth() - 72.0f, 16.0f), Justification::centredRight);
}

// ================================================================ settings (the gear)
namespace
{
    struct SettingsPanel : Component
    {
        SettingsPanel (AirliftEditor& e, AirliftProcessor& p) : ed (e), proc (p)
        {
            for (int i = 0; i < kNumThemes; ++i)
            {
                auto* b = buttons.add (new TextButton (theme (i).name));
                b->setClickingTogglesState (false);
                b->onClick = [this, i] { ed.setThemeIndex (i); repaint(); };
                addAndMakeVisible (b);
                b->setAlpha (0.01f);   // the swatches are drawn by the panel; the buttons only take the clicks
            }
            const char* rn[] = { "Focused  2-20k", "Wide  1-20k" };
            for (int i = 0; i < 2; ++i) addSeg (range, rn[i], i, ed.getSpectrumRange(), "specRange");
            const char* sn[] = { "Fast", "Normal", "Slow" };
            for (int i = 0; i < 3; ++i) addSeg (speed, sn[i], i, ed.getSpectrumSpeed(), "specSpeed");
            setSize (300, 296);
        }
        void addSeg (OwnedArray<TextButton>& arr, const char* name, int i, int current, const char* key)
        {
            auto* b = arr.add (new TextButton (name));
            b->setClickingTogglesState (false);
            b->setToggleState (i == current, dontSendNotification);
            b->getProperties().set ("style", "seg");
            b->onClick = [this, &arr, i, key] { ed.setSpectrumOption (key, i); for (int k = 0; k < arr.size(); ++k) arr[k]->setToggleState (k == i, dontSendNotification); };
            addAndMakeVisible (b);
        }
        void resized() override
        {
            for (int i = 0; i < buttons.size(); ++i) buttons[i]->setBounds (14 + i * 140, 40, 130, 70);
            for (int i = 0; i < range.size(); ++i) range[i]->setBounds (78 + i * 104, 144, 100, 24);
            for (int i = 0; i < speed.size(); ++i) speed[i]->setBounds (78 + i * 69, 176, 66, 24);
        }
        void paint (Graphics& g) override
        {
            const auto& t = theme (ed.getThemeIndex());
            g.setColour (t.toptext.withAlpha (0.75f)); spaced (g, "APPEARANCE", { 14.0f, 12.0f, 200.0f, 16.0f }, Fonts::bold (10.0f), 0.16f, Justification::centredLeft);
            for (int i = 0; i < kNumThemes; ++i)
            {
                const auto& s = theme (i); const auto r = buttons[i]->getBounds().toFloat();
                g.setColour (t.topwell); g.fillRoundedRectangle (r, 10.0f);
                g.setColour (i == ed.getThemeIndex() ? t.topacc : t.topline); g.drawRoundedRectangle (r.reduced (1.0f), 10.0f, i == ed.getThemeIndex() ? 2.0f : 1.0f);
                const auto chip = Rectangle<float> (r.getX() + 10.0f, r.getY() + 10.0f, r.getWidth() - 20.0f, 28.0f);
                g.setColour (s.panel2); g.fillRoundedRectangle (chip, 7.0f);
                g.setColour (hex (0xd2a95a)); g.fillRoundedRectangle (chip.withTrimmedLeft (chip.getWidth() * 0.6f), 7.0f);
                g.setColour (s.air); g.fillEllipse (chip.getX() + 10.0f, chip.getCentreY() - 5.0f, 10.0f, 10.0f);
                g.setColour (s.smooth); g.fillEllipse (chip.getX() + 26.0f, chip.getCentreY() - 5.0f, 10.0f, 10.0f);
                g.setColour (t.toptext); g.setFont (Fonts::semibold (12.0f));
                g.drawText (s.name, Rectangle<float> (r.getX(), chip.getBottom() + 4.0f, r.getWidth(), 22.0f), Justification::centred);
            }
            g.setColour (t.toptext.withAlpha (0.75f)); spaced (g, "SPECTRUM", { 14.0f, 122.0f, 200.0f, 16.0f }, Fonts::bold (10.0f), 0.16f, Justification::centredLeft);
            g.setColour (t.toptext.withAlpha (0.9f)); g.setFont (Fonts::regular (11.0f));
            g.setColour (t.topwell);
            g.fillRoundedRectangle (76.0f, 142.0f, 2 * 104.0f, 28.0f, 14.0f);
            g.fillRoundedRectangle (76.0f, 174.0f, 3 * 69.0f + 1.0f, 28.0f, 14.0f);
            g.setColour (t.toptext.withAlpha (0.9f));
            g.drawText ("Range", Rectangle<float> (14.0f, 144.0f, 60.0f, 24.0f), Justification::centredLeft);
            g.drawText ("Speed", Rectangle<float> (14.0f, 176.0f, 60.0f, 24.0f), Justification::centredLeft);
            g.setColour (t.toptext.withAlpha (0.75f)); spaced (g, "ABOUT", { 14.0f, 220.0f, 200.0f, 16.0f }, Fonts::bold (10.0f), 0.16f, Justification::centredLeft);
            g.setColour (t.toptext.withAlpha (0.9f)); g.setFont (Fonts::regular (11.0f));
            const String info = "Airlift " + String (JucePlugin_VersionString) + "  by Emersonar\n"
                              + "Latency " + String (proc.getLatencyMs(), 1) + " ms (fixed, reported to your DAW)\n"
                              + "Oversampling " + String (proc.getOversampling()) + String (CharPointer_UTF8 ("\xc3\x97")) + " at " + String (proc.getRate() / 1000.0, 1) + " kHz";
            g.drawFittedText (info, 14, 240, getWidth() - 28, 50, Justification::topLeft, 3, 1.0f);
        }
        AirliftEditor& ed; AirliftProcessor& proc;
        OwnedArray<TextButton> buttons, range, speed;
    };

    // the "by Emersonar" lettering from Billy's logo file (the GHOSTNOTE row's last three shapes), drawn as it is
    struct ByEmersonar
    {
        std::unique_ptr<Drawable> d; Rectangle<float> box; Colour ink;
        void draw (Graphics& g, Rectangle<float> area, Colour colour)
        {
            if (d == nullptr || colour != ink)
            {
                if (auto xml = XmlDocument::parse (String::fromUTF8 (BinaryData::GN_AM_logos_Emersonar_svg, BinaryData::GN_AM_logos_Emersonar_svgSize)))
                    d = Drawable::createFromSVG (*xml);
                if (d == nullptr) return;
                d->replaceColour (Colour (0xff1e2329), colour);
                ink = colour;
                box = {};
                std::function<void (Component&, int&)> walk = [&] (Component& c, int& index)
                {
                    for (auto* child : c.getChildren())
                    {
                        if (auto* comp = dynamic_cast<DrawableComposite*> (child)) { walk (*comp, index); continue; }
                        if (auto* dr = dynamic_cast<Drawable*> (child))
                        {
                            const bool keep = index >= 21 && index <= 23;
                            dr->setVisible (keep);
                            if (keep) box = box.isEmpty() ? dr->getDrawableBounds() : box.getUnion (dr->getDrawableBounds());
                            ++index;
                        }
                    }
                };
                int index = 0; walk (*d, index);
            }
            if (box.isEmpty()) return;
            d->draw (g, 1.0f, RectanglePlacement (RectanglePlacement::xLeft | RectanglePlacement::yMid).getTransformToFit (box, area));
        }
    };
    ByEmersonar& byEmersonar() { static ByEmersonar b; return b; }
}

// ================================================================ editor
namespace
{
    // the shared column grid: every small control in AIR and SMOOTH sits on these columns
    constexpr int kColW = 88, kBigW = 136, kPad = 8;
    const Rectangle<int> kSpecCard  { 22, 84, 1038, 224 };
    const Rectangle<int> kMeterCard { 1078, 84, 150, 614 };
    const Rectangle<int> kAirCard   { 22, 326, 862, 177 };
    const Rectangle<int> kMixCard   { 902, 326, 158, 177 };
    const Rectangle<int> kSmCard    { 22, 521, 1038, 177 };
    int colX (const Rectangle<int>& c, int k) { return c.getX() + kPad + kBigW + k * kColW; }
    Rectangle<int> bigKnob (const Rectangle<int>& c) { return { c.getX() + kPad + 2, c.getY() + 12, 116, 116 }; }
    Rectangle<int> boxRect (const Rectangle<int>& c, int cols) { return { colX (c, 0), c.getY() + 36, cols * kColW, 106 }; }
}

AirliftEditor::Knob* AirliftEditor::addKnob (const char* id, const String& label, bool big, int role, const char* macro)
{
    auto* k = knobs.add (new Knob());
    k->id = id; k->label = label; k->big = big; k->role = role; k->macro = macro;
    k->s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    k->s.setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
    k->s.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    k->s.setTitle (label);
    k->s.setPopupDisplayEnabled (false, false, nullptr);
    content.addAndMakeVisible (k->s);
    k->att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k->s);
    k->s.onValueChange = [this] { content.repaint(); };
    return k;
}

AirliftEditor::AirliftEditor (AirliftProcessor& p) : AudioProcessorEditor (p), proc (p), spectrum (p), meters (p)
{
    PropertiesFile::Options o; o.applicationName = "Airlift"; o.folderName = "Emersonar"; o.filenameSuffix = ".settings";
    o.osxLibrarySubFolder = "Application Support";
    settingsFile = std::make_unique<PropertiesFile> (o);
    themeIndex = jlimit (0, kNumThemes - 1, settingsFile->getIntValue ("theme", 0));
    spectrum.rangeMode = jlimit (0, 1, settingsFile->getIntValue ("specRange", 0));
    spectrum.speedMode = jlimit (0, 2, settingsFile->getIntValue ("specSpeed", 1));
    laf.t = &theme (themeIndex); laf.applyTheme();
    setLookAndFeel (&laf);
    addAndMakeVisible (content);

    // header
    prevButton.getProperties().set ("icon", "prev"); nextButton.getProperties().set ("icon", "next"); gearButton.getProperties().set ("icon", "gear");
    prevButton.setTooltip ("Previous preset"); nextButton.setTooltip ("Next preset"); gearButton.setTooltip ("Settings");
    prevButton.onClick = [this] { stepPreset (-1); };
    nextButton.onClick = [this] { stepPreset (+1); };
    gearButton.onClick = [this] { openSettings(); };
    presetBox.getProperties().set ("preset", true);
    for (int d = 0; d < airlift::kNumPresets; ++d)
    {
        const int m = airlift::kDisplayOrder[d];
        presetBox.addItem (String (airlift::kPresets[m].name) + "  -  " + airlift::kPresets[m].source, m + 1);
    }
    presetBox.onChange = [this] { const int id = presetBox.getSelectedId(); if (id > 0) proc.selectPreset (id - 1); };
    for (auto* c : { (Component*) &prevButton, (Component*) &nextButton, (Component*) &gearButton, (Component*) &presetBox, (Component*) &spectrum, (Component*) &meters })
        content.addAndMakeVisible (c);

    // AIR
    kAir = addKnob (ParamIDs::air, "AIR", true, 1);
    addKnob (ParamIDs::airLift, "LIFT", false, 1, ParamIDs::air);
    addKnob (ParamIDs::airTape, "TAPE", false, 1, ParamIDs::air);
    addKnob (ParamIDs::airTube, "TUBE", false, 1, ParamIDs::air);
    addKnob (ParamIDs::airExciter, "EXCITER", false, 1, ParamIDs::air);
    addKnob (ParamIDs::liftHz, "AIR STARTS", false, 0);
    addKnob (ParamIDs::maxLift, "MAX LIFT", false, 0);
    addKnob (ParamIDs::width, "AIR WIDTH", false, 0);
    // SMOOTH
    kSmooth = addKnob (ParamIDs::smooth, "SMOOTH", true, 2);
    addKnob (ParamIDs::smLimit, "LIMIT", false, 2, ParamIDs::smooth);
    addKnob (ParamIDs::smTape, "TAPE", false, 2, ParamIDs::smooth);
    addKnob (ParamIDs::smCalm, "CALM", false, 2, ParamIDs::smooth);
    addKnob (ParamIDs::smoothHz, "SMOOTH STARTS", false, 0);
    addKnob (ParamIDs::attack, "ATTACK", false, 0);
    addKnob (ParamIDs::release, "RELEASE", false, 0);
    addKnob (ParamIDs::lookahead, "LOOKAHEAD", false, 0);
    // MIX
    kMix = addKnob (ParamIDs::mix, "MIX", true, 0);

    shelfBox.addItemList ({ airlift::kShapeNames[0], airlift::kShapeNames[1], airlift::kShapeNames[2] }, 1);
    shelfAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, ParamIDs::shape, shelfBox);
    shelfBox.setTooltip ("How the lift (and SMOOTH's cut) rises from where it starts");
    content.addAndMakeVisible (shelfBox);

    for (int t = 0; t < 2; ++t)
    {
        trigButtons[t].getProperties().set ("style", "seg");
        trigButtons[t].setTooltip (t == 0 ? "SMOOTH reacts to treble that's too loud compared with the body of the sound, at any volume"
                                          : "SMOOTH reacts to treble that's too loud in absolute level (needs a hotter input)");
        trigButtons[t].onClick = [this, t] { proc.setChoice (ParamIDs::trigger, t); };
        content.addAndMakeVisible (trigButtons[t]);
        detectButtons[t].getProperties().set ("style", "seg");
        detectButtons[t].setTooltip (t == 0 ? "Left and right are smoothed separately" : "Left and right are smoothed together (keeps the stereo image steady)");
        detectButtons[t].onClick = [this, t] { proc.setChoice (ParamIDs::detection, t); };
        content.addAndMakeVisible (detectButtons[t]);
    }
    listenButton.getProperties().set ("style", "listen"); listenButton.getProperties().set ("icon", "phones");
    listenButton.setClickingTogglesState (true);
    listenButton.setTooltip ("Listen: hear only what SMOOTH removes");
    listenAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ParamIDs::listen, listenButton);
    content.addAndMakeVisible (listenButton);

    setThemeIndex (themeIndex);
    setResizable (true, true);
    setResizeLimits (kW * 6 / 10, kH * 6 / 10, kW * 3 / 2, kH * 3 / 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) kW / kH);
    setSize (kW, kH);
    startTimerHz (15);
}

AirliftEditor::~AirliftEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void AirliftEditor::setThemeIndex (int i)
{
    themeIndex = jlimit (0, kNumThemes - 1, i);
    laf.t = &theme (themeIndex); laf.applyTheme();
    spectrum.t = laf.t; meters.t = laf.t;
    for (auto* k : knobs)
        k->s.setColour (Slider::rotarySliderFillColourId, k->role == 1 ? laf.t->air : (k->role == 2 ? laf.t->smooth : laf.t->soft));
    kMix->s.setColour (Slider::rotarySliderFillColourId, laf.t->text);
    if (settingsFile != nullptr) { settingsFile->setValue ("theme", themeIndex); settingsFile->saveIfNeeded(); }
    sendLookAndFeelChange();
    repaint(); content.repaint();
}

void AirliftEditor::setSpectrumOption (const char* key, int value)
{
    if (String (key) == "specRange") spectrum.rangeMode = jlimit (0, 1, value);
    else spectrum.speedMode = jlimit (0, 2, value);
    if (settingsFile != nullptr) { settingsFile->setValue (key, value); settingsFile->saveIfNeeded(); }
    spectrum.repaint();
}

void AirliftEditor::openSettings()
{
    auto panel = std::make_unique<SettingsPanel> (*this, proc);
    CallOutBox::launchAsynchronously (std::move (panel), gearButton.getScreenBounds(), nullptr);
}

void AirliftEditor::stepPreset (int dir)
{
    int d = 0;
    for (int k = 0; k < airlift::kNumPresets; ++k) if (airlift::kDisplayOrder[k] == proc.getPresetIndex()) d = k;
    d = (d + dir + airlift::kNumPresets) % airlift::kNumPresets;
    proc.selectPreset (airlift::kDisplayOrder[d]);
}

void AirliftEditor::resized()
{
    const float s = (float) getWidth() / (float) kW;
    content.setTransform (AffineTransform::scale (s));
    content.setBounds (0, 0, kW, kH);
}

void AirliftEditor::paint (Graphics& g) { g.fillAll (laf.t->bg); }

void AirliftEditor::timerCallback()
{
    const int p = proc.getPresetIndex();
    const bool edited = proc.isEdited();
    if (p != shownPreset || edited != shownEdited)
    {
        shownPreset = p; shownEdited = edited;
        presetBox.setSelectedId (p + 1, dontSendNotification);
        presetBox.getProperties().set ("edited", edited);
        presetBox.repaint();
    }
    const int trig = proc.apvts.getRawParameterValue (ParamIDs::trigger)->load() < 0.5f ? 0 : 1;
    for (int t = 0; t < 2; ++t) trigButtons[t].setToggleState (t == trig, dontSendNotification);
    const int det = proc.apvts.getRawParameterValue (ParamIDs::detection)->load() < 0.5f ? 0 : 1;
    for (int t = 0; t < 2; ++t) detectButtons[t].setToggleState (t == det, dontSendNotification);
    // ingredient knobs: where they actually play, after their macro
    for (auto* k : knobs)
        if (k->macro != nullptr)
        {
            const float plays = proc.apvts.getRawParameterValue (k->id)->load() / 100.0f * proc.apvts.getRawParameterValue (k->macro)->load() / 100.0f;
            if (std::abs ((float) k->s.getProperties().getWithDefault ("plays", -1.0f) - plays) > 0.001f) { k->s.getProperties().set ("plays", plays); k->s.repaint(); }
        }
}

void AirliftEditor::Content::resized()
{
    auto& e = ed;
    const int W = AirliftEditor::kW;
    e.gearButton.setBounds (W - 22 - 34, 14, 34, 34);
    e.nextButton.setBounds (W - 22 - 34 - 10 - 34, 14, 34, 34);
    e.presetBox.setBounds (e.nextButton.getX() - 6 - 318, 14, 318, 34);
    e.prevButton.setBounds (e.presetBox.getX() - 6 - 34, 14, 34, 34);
    e.spectrum.setBounds (kSpecCard.reduced (14));
    e.meters.setBounds (kMeterCard);

    int idx = 0;
    auto place = [&] (Knob* k, Rectangle<int> r) { k->s.setBounds (r); ignoreUnused (idx); };
    auto smallAt = [&] (const Rectangle<int>& c, int col, int y) { return Rectangle<int> (colX (c, col) + (kColW - 52) / 2, y, 52, 52); };
    for (auto* k : e.knobs)
    {
        const String id (k->id);
        if (id == ParamIDs::air)        place (k, bigKnob (kAirCard));
        else if (id == ParamIDs::smooth) place (k, bigKnob (kSmCard));
        else if (id == ParamIDs::mix)    place (k, { kMixCard.getCentreX() - 58, kMixCard.getY() + 12, 116, 116 });
        else if (id == ParamIDs::airLift)    place (k, smallAt (kAirCard, 0, kAirCard.getY() + 44));
        else if (id == ParamIDs::airTape)    place (k, smallAt (kAirCard, 1, kAirCard.getY() + 44));
        else if (id == ParamIDs::airTube)    place (k, smallAt (kAirCard, 2, kAirCard.getY() + 44));
        else if (id == ParamIDs::airExciter) place (k, smallAt (kAirCard, 3, kAirCard.getY() + 44));
        else if (id == ParamIDs::liftHz)     place (k, smallAt (kAirCard, 4, kAirCard.getY() + 50));
        else if (id == ParamIDs::maxLift)    place (k, smallAt (kAirCard, 5, kAirCard.getY() + 50));
        else if (id == ParamIDs::width)      place (k, smallAt (kAirCard, 6, kAirCard.getY() + 50));
        else if (id == ParamIDs::smLimit)    place (k, smallAt (kSmCard, 0, kSmCard.getY() + 44));
        else if (id == ParamIDs::smTape)     place (k, smallAt (kSmCard, 1, kSmCard.getY() + 44));
        else if (id == ParamIDs::smCalm)     place (k, smallAt (kSmCard, 2, kSmCard.getY() + 44));
        else if (id == ParamIDs::lookahead)  place (k, smallAt (kSmCard, 3, kSmCard.getY() + 50));
        else if (id == ParamIDs::smoothHz)   place (k, smallAt (kSmCard, 4, kSmCard.getY() + 50));   // straight under Air starts
        else if (id == ParamIDs::attack)     place (k, smallAt (kSmCard, 5, kSmCard.getY() + 50));
        else if (id == ParamIDs::release)    place (k, smallAt (kSmCard, 6, kSmCard.getY() + 50));
    }
    e.shelfBox.setBounds (colX (kAirCard, 7) + 6, kAirCard.getY() + 63, kColW - 12, 26);
    {
        // Trigger and Detect: two matching switches stacked in the last three columns
        const int x0 = colX (kSmCard, 7) + 8, w = 3 * kColW - 16, half = w / 2;
        e.trigButtons[0].setBounds (x0, kSmCard.getY() + 40, half, 28);
        e.trigButtons[1].setBounds (x0 + half, kSmCard.getY() + 40, w - half, 28);
        e.detectButtons[0].setBounds (x0, kSmCard.getY() + 94, half, 28);
        e.detectButtons[1].setBounds (x0 + half, kSmCard.getY() + 94, w - half, 28);
    }
    const auto sk = bigKnob (kSmCard);
    e.listenButton.setBounds (sk.getX() - 6, sk.getY() - 6, 28, 28);
}

void AirliftEditor::Content::paint (Graphics& g)
{
    const auto& t = *ed.laf.t;
    auto& proc = ed.proc;
    g.fillAll (t.bg);

    // ---- header ----
    g.setGradientFill (ColourGradient (t.top1, 0, 0, t.top2, 0, 62, false)); g.fillRect (0, 0, kW, 62);
    g.setGradientFill (ColourGradient (t.chromeA, 0, 57, t.chromeB, 0, 62, false)); g.fillRect (0, 57, kW, 5);
    {
        // placeholder icon (until the real one is drawn)
        Path c; c.addEllipse (23.0f, 16.0f, 30.0f, 30.0f);
        const float dash[] = { 4.0f, 4.0f }; Path d;
        PathStrokeType (2.0f).createDashedStroke (d, c, dash, 2);
        g.setColour (t.toptext.withAlpha (0.5f)); g.fillPath (d);
    }
    g.setColour (t.toptext);
    Font fl = Fonts::light (23.0f), fb = Fonts::bold (23.0f);
    fl.setExtraKerningFactor (0.06f); fb.setExtraKerningFactor (0.06f);
    const float wAir = (float) GlyphArrangement::getStringWidthInt (fl, "AIR"), wLift = (float) GlyphArrangement::getStringWidthInt (fb, "LIFT");
    g.setFont (fl); g.drawText ("AIR", Rectangle<float> (64.0f, 14.0f, wAir + 4.0f, 34.0f), Justification::centredLeft);
    g.setFont (fb); g.drawText ("LIFT", Rectangle<float> (64.0f + wAir + 1.0f, 14.0f, wLift + 4.0f, 34.0f), Justification::centredLeft);
    byEmersonar().draw (g, { 64.0f + wAir + wLift + 14.0f, 20.0f, 240.0f, 22.0f }, t.toptext);

    // ---- cards ----
    for (auto r : { kSpecCard, kAirCard, kMixCard, kSmCard }) card (g, r.toFloat(), t);

    // ---- AIR and SMOOTH blend boxes, and the links from their macros ----
    auto box = [&] (const Rectangle<int>& c, int cols, Colour a)
    {
        const auto b = boxRect (c, cols).toFloat();
        g.setColour (a.withAlpha (0.07f)); g.fillRoundedRectangle (b, 12.0f);
        g.setColour (a.withAlpha (0.45f)); g.drawRoundedRectangle (b.reduced (0.5f), 12.0f, 1.0f);
        const auto k = bigKnob (c).toFloat();
        dotted (g, { k.getRight() + 3.0f, b.getCentreY() }, { b.getX() - 4.0f, b.getCentreY() }, a);
    };
    box (kAirCard, 4, t.air);
    box (kSmCard, 3, t.smooth);

    // ---- labels and readouts ----
    auto txt = [&] (const String& s, Rectangle<float> r, Font f, Colour c, float kern = 0.0f)
    { g.setColour (c); spaced (g, s, r, f, kern, Justification::centred); };
    for (auto* k : ed.knobs)
    {
        const auto r = k->s.getBounds().toFloat();
        const auto* par = proc.apvts.getParameter (k->id);
        const Colour acc = k->role == 1 ? t.air : (k->role == 2 ? t.smooth : t.soft);
        if (k->big)
        {
            txt (k->label, { r.getX() - 20.0f, r.getBottom() + 2.0f, r.getWidth() + 40.0f, 18.0f }, Fonts::bold (13.0f), t.text, 0.16f);
            txt (par->getCurrentValueAsText(), { r.getX() - 20.0f, r.getBottom() + 21.0f, r.getWidth() + 40.0f, 18.0f }, Fonts::mono (13.0f), k->role == 0 ? t.soft : acc);
        }
        else if (k->macro != nullptr)
        {
            const float own = proc.apvts.getRawParameterValue (k->id)->load();
            const float plays = own * proc.apvts.getRawParameterValue (k->macro)->load() / 100.0f;
            const Rectangle<float> col (r.getCentreX() - kColW * 0.5f, r.getBottom() + 4.0f, (float) kColW, 13.0f);
            txt (k->label, col, Fonts::bold (8.5f), t.dim, 0.12f);
            txt (String (roundToInt (plays)) + "%", col.translated (0, 13.0f), Fonts::mono (10.0f), acc);
            if (own > 0.05f) txt ("of " + String (roundToInt (own)) + "%", col.translated (0, 26.0f), Fonts::mono (9.0f), t.dim);
        }
        else
        {
            const Rectangle<float> col (r.getCentreX() - kColW * 0.5f, r.getBottom() + 4.0f, (float) kColW, 13.0f);
            txt (k->label, col, Fonts::bold (8.5f), t.dim, 0.12f);
            txt (par->getCurrentValueAsText(), col.translated (0, 13.0f), Fonts::mono (10.0f), t.text);
        }
    }
    auto under = [&] (const String& s, Rectangle<int> ctl, int y)
    { txt (s, { (float) ctl.getX() - 20.0f, (float) y, (float) ctl.getWidth() + 40.0f, 13.0f }, Fonts::bold (8.5f), t.dim, 0.12f); };
    under ("SHELF", ed.shelfBox.getBounds(), kAirCard.getY() + 106);
    // the Trigger and Detect switches: one pill around both halves of each
    for (auto* pair : { ed.trigButtons, ed.detectButtons })
    {
        const auto r = pair[0].getBounds().getUnion (pair[1].getBounds()).toFloat();
        g.setColour (t.well); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (t.line2); g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.0f);
        under (pair == ed.trigButtons ? "TRIGGER" : "DETECT", r.toNearestInt(), (int) r.getBottom() + 4);
    }
}

void AirliftEditor::Content::paintOverChildren (Graphics& g)
{
    // Listen's link into SMOOTH's upper-left arc
    const auto k = bigKnob (kSmCard).toFloat();
    const float a = -0.25f * MathConstants<float>::pi, rr = k.getWidth() * 0.47f;
    const auto l = ed.listenButton.getBounds().toFloat();
    dotted (g, { l.getRight() - 3.0f, l.getBottom() - 3.0f }, { k.getCentreX() + rr * std::sin (a) - 2.0f, k.getCentreY() - rr * std::cos (a) - 2.0f }, ed.laf.t->smooth);
}
