// Airlift offline tests (run in CI and locally):
//   - every preset: dull material gets lift, harsh bursts get smoothed, output finite and within +/-4
//   - quiet but bright material: the Brightness trigger catches it, the Level trigger leaves it alone
//   - presets: loading, "edited" detection, session recall, host automation of the preset
//   - ALIASING: sines up to 15 kHz at 44.1 kHz through every saturating stage at full drive; anything that isn't a
//     true harmonic counts as aliasing. The build fails above the limit, and a report image is written.
//   - window snapshots (both appearances)
// usage: AirliftTest <out-folder>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include "../Source/AudioSafety.h"
#include <iostream>
#include <random>

namespace
{
    int failures = 0;
    void check (bool ok, const juce::String& what) { std::cout << (ok ? "  ok   " : "  FAIL ") << what << "\n"; if (! ok) ++failures; }

    double hfEnergy (const juce::AudioBuffer<float>& b, double sr, int from, double above)
    {
        airlift::Biquad hp, hp2; hp.setHighPass (sr, above, 0.541); hp2.setHighPass (sr, above, 1.307);
        double e = 0;
        for (int i = 0; i < b.getNumSamples(); ++i) { const float y = hp2.process (hp.process (b.getSample (0, i))); if (i >= from) e += (double) y * y; }
        return e;
    }

    // body 150 Hz - 2 kHz plus HF noise, optional loud HF bursts ("sibilance")
    juce::AudioBuffer<float> makeSignal (double sr, float seconds, float hfDb, bool bursts, unsigned seed, float bodyGain = 0.35f)
    {
        std::mt19937 rng (seed); std::normal_distribution<float> nd (0, 1);
        const int n = (int) (seconds * sr);
        juce::AudioBuffer<float> b (2, n);
        airlift::Biquad hp, bHp, bLp, bLp2; hp.setHighPass (sr, 5000.0, 0.707); bHp.setHighPass (sr, 150.0, 0.707); bLp.setLowPass (sr, 2000.0, 0.541); bLp2.setLowPass (sr, 2000.0, 1.307);
        const float hfG = juce::Decibels::decibelsToGain (hfDb);
        for (int i = 0; i < n; ++i)
        {
            float hf = hp.process (nd (rng)) * hfG;
            if (bursts && (i % (int) (0.5 * sr)) < (int) (0.08 * sr)) hf *= juce::Decibels::decibelsToGain (30.0f);
            const float s = bodyGain * bLp2.process (bLp.process (bHp.process (nd (rng)))) + hf;
            b.setSample (0, i, s); b.setSample (1, i, s);
        }
        return b;
    }

    void prep (AirliftProcessor& p, double sr, int bs) { p.setPlayConfigDetails (2, 2, sr, bs); p.prepareToPlay (sr, bs); }

    void run (AirliftProcessor& p, juce::AudioBuffer<float>& b, int bs, float* maxSmooth = nullptr)
    {
        juce::MidiBuffer mb;
        for (int pos = 0; pos < b.getNumSamples(); pos += bs)
        {
            const int len = juce::jmin (bs, b.getNumSamples() - pos);
            juce::AudioBuffer<float> blk (b.getArrayOfWritePointers(), 2, pos, len);
            p.processBlock (blk, mb);
            if (maxSmooth) *maxSmooth = juce::jmax (*maxSmooth, p.getMeterSmoothDb());
        }
    }

    void set (AirliftProcessor& p, const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }
}

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir (argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]) : juce::File::getCurrentWorkingDirectory());
    outDir.createDirectory();
    const double sr = 48000; const int bs = 256;
    auto pump = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };

    // ---------------------------------------------------------------- presets on test material
    for (int m = 0; m < airlift::kNumPresets; ++m)
    {
        AirliftProcessor p; prep (p, sr, bs); p.selectPreset (m);
        const auto& pr = airlift::kPresets[m];
        std::cout << pr.name << "  (latency " << p.getLatencySamples() << " samples, " << p.getLatencyMs() << " ms, " << p.getOversampling() << "x)\n";

        if (std::getenv ("AL_NOSMOOTH")) set (p, ParamIDs::smooth, 0.0f);
        if (std::getenv ("AL_NOCALM")) set (p, ParamIDs::smCalm, 0.0f);
        if (std::getenv ("AL_NOSMTAPE")) set (p, ParamIDs::smTape, 0.0f);
        if (std::getenv ("AL_NOLIMIT")) set (p, ParamIDs::smLimit, 0.0f);
        auto dull = makeSignal (sr, 2.0f, -50.0f, false, 1), dullIn = dull;
        run (p, dull, bs);
        const int lat = p.getLatencySamples();
        juce::AudioBuffer<float> aligned (2, dullIn.getNumSamples()); aligned.clear();
        for (int c = 0; c < 2; ++c) aligned.copyFrom (c, lat, dullIn, c, 0, dullIn.getNumSamples() - lat);
        const double above = pr.liftHz * 1.25;   // where the air goes
        const double lift = 10.0 * std::log10 (hfEnergy (dull, sr, (int) sr, above) / hfEnergy (aligned, sr, (int) sr, above));
        std::cout << "    top end above " << above << " Hz on dull material: " << lift << " dB (AIR meter " << p.getMeterAirDb() << ")\n";
        const double expect = 0.3 * pr.air / 100.0 * pr.maxLiftDb;   // at least 30% of the preset's own maximum
        if (pr.air > 0) check (lift > expect, "dull material gets more air (at least " + juce::String (expect, 1) + " dB)");
        else            check (std::abs (lift) < 1.0, "AIR at 0: close to transparent");

        AirliftProcessor q; prep (q, sr, bs); q.selectPreset (m);
        auto loud = makeSignal (sr, 2.0f, -30.0f, true, 2);
        float maxSm = 0; run (q, loud, bs, &maxSm);
        std::cout << "    harsh bursts: SMOOTH took away " << maxSm << " dB\n";
        check (maxSm > 1.0f, "harsh HF bursts get smoothed");
        bool finite = true;
        for (int i = 0; i < loud.getNumSamples(); ++i) finite = finite && emsr::isFinite (loud.getSample (0, i)) && std::abs (loud.getSample (0, i)) <= 4.0f;
        check (finite, "output finite and within +/-4");
    }

    // ---------------------------------------------------------------- quiet but bright material
    for (int trig = 0; trig < 2; ++trig)
    {
        AirliftProcessor p; prep (p, sr, bs); p.selectPreset (0);
        p.setChoice (ParamIDs::trigger, trig);
        auto sig = makeSignal (sr, 2.0f, -70.0f, true, 7, 0.01f);
        float maxSm = 0; run (p, sig, bs, &maxSm);
        std::cout << (trig == 0 ? "Brightness" : "Level") << " trigger on quiet bright material: SMOOTH " << maxSm << " dB\n";
        if (trig == 0) check (maxSm > 2.0f, "Brightness trigger smooths bright material at a low level");
        else           check (maxSm < 1.5f, "Level trigger mostly leaves the same quiet material alone");
    }

    // ---------------------------------------------------------------- presets, edited, recall, automation
    {
        AirliftProcessor p; prep (p, sr, bs);
        check (p.getPresetIndex() == airlift::kDefaultPreset && ! p.isEdited(), "starts on Neutral, unedited");
        p.selectPreset (4);
        check (std::abs (p.apvts.getRawParameterValue (ParamIDs::liftHz)->load() - airlift::kPresets[4].liftHz) < 20.0f, "a preset loads its settings");
        set (p, ParamIDs::release, 300.0f);
        check (p.isEdited(), "an edited control shows as edited");
        juce::MemoryBlock st; p.getStateInformation (st);
        AirliftProcessor q; q.setStateInformation (st.getData(), (int) st.getSize()); pump (50);
        check (q.getPresetIndex() == 4 && std::abs (q.apvts.getRawParameterValue (ParamIDs::release)->load() - 300.0f) < 1.0f, "session recall keeps the preset and its edits");
        auto* mode = p.apvts.getParameter (ParamIDs::mode);
        mode->setValueNotifyingHost (mode->convertTo0to1 (1.0f)); pump (50);
        check (std::abs (p.apvts.getRawParameterValue (ParamIDs::liftHz)->load() - airlift::kPresets[1].liftHz) < 20.0f, "host preset change loads it");
    }

    // ---------------------------------------------------------------- aliasing
    {
        const double asr = 44100.0; const int N = 1 << 15;
        juce::dsp::FFT fft (15);
        juce::dsp::WindowingFunction<float> win ((size_t) N, juce::dsp::WindowingFunction<float>::blackmanHarris);
        struct Stage { const char* name; const char* id; bool air; };
        const Stage stages[] = { { "AIR Tape", ParamIDs::airTape, true }, { "AIR Tube", ParamIDs::airTube, true },
                                 { "AIR Exciter", ParamIDs::airExciter, true }, { "SMOOTH Tape", ParamIDs::smTape, false } };
        const double tones[] = { 3000, 5000, 7000, 9000, 11000, 13000, 15000 };
        constexpr float kLimitDb = -90.0f;   // worst non-harmonic component allowed, dBFS
        juce::Image report (juce::Image::RGB, 900, 520, true);
        juce::Graphics g (report);
        g.fillAll (juce::Colour (0xff0f2a2b));
        g.setColour (juce::Colours::white); g.setFont (16.0f);
        g.drawText ("Airlift aliasing test: worst non-harmonic component per tone (44.1 kHz, full drive)", 20, 10, 860, 24, juce::Justification::left);
        auto ty = [] (float db) { return 60.0f + (-db - 40.0f) / 100.0f * 400.0f; };   // -40 .. -140 dBFS
        g.setColour (juce::Colours::red.withAlpha (0.8f)); g.drawHorizontalLine ((int) ty (kLimitDb), 60.0f, 880.0f);
        g.setFont (11.0f);
        for (int db = -40; db >= -140; db -= 20) { g.setColour (juce::Colours::grey); g.drawText (juce::String (db), 10, (int) ty ((float) db) - 6, 40, 12, juce::Justification::right); }
        const juce::Colour cols[] = { juce::Colour (0xffff8f6b), juce::Colour (0xfff2b44e), juce::Colour (0xffd2e26b), juce::Colour (0xff8fd3f7) };
        float worstAll = -200;
        for (int s = 0; s < 4; ++s)
        {
            juce::Path line; float worstStage = -200;
            for (int ti = 0; ti < 7; ++ti)
            {
                AirliftProcessor p; prep (p, asr, 512); p.selectPreset (airlift::kDefaultPreset);
                for (auto* id : { ParamIDs::airLift, ParamIDs::airTape, ParamIDs::airTube, ParamIDs::airExciter, ParamIDs::smLimit, ParamIDs::smTape, ParamIDs::smCalm }) set (p, id, 0.0f);
                set (p, ParamIDs::air, stages[s].air ? 100.0f : 0.0f);
                set (p, ParamIDs::smooth, stages[s].air ? 0.0f : 100.0f);
                set (p, ParamIDs::liftHz, 2500.0f);   // let the air band reach down to the test tones
                set (p, stages[s].id, 100.0f);
                const int total = N + 16384;
                juce::AudioBuffer<float> b (2, total);
                for (int i = 0; i < total; ++i) { const float v = 0.5f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * tones[ti] * i / asr); b.setSample (0, i, v); b.setSample (1, i, v); }
                run (p, b, 512);
                std::vector<float> buf ((size_t) N * 2, 0.0f);
                for (int i = 0; i < N; ++i) buf[(size_t) i] = b.getSample (0, total - N + i);
                win.multiplyWithWindowingTable (buf.data(), (size_t) N);
                fft.performFrequencyOnlyForwardTransform (buf.data());
                const float norm = 2.0f / ((float) N * 0.35875f);
                float worst = -200; double worstHz = 0;
                for (int k = 4; k < N / 2 - 4; ++k)
                {
                    const double f = (double) k * asr / N;
                    if (f < 20.0) continue;
                    // a true harmonic (or the analysis window's own skirt around one): within 40 Hz of a multiple of the tone below Nyquist
                    const double h = std::round (f / tones[ti]);
                    if (h >= 1 && std::abs (f - h * tones[ti]) < 40.0 && h * tones[ti] < asr * 0.5) continue;
                    const float lv = juce::Decibels::gainToDecibels (buf[(size_t) k] * norm, -200.0f);
                    if (lv > worst) { worst = lv; worstHz = f; }
                }
                worstStage = std::max (worstStage, worst);
                if (std::getenv ("AL_ALIAS_DEBUG")) std::cout << "      " << stages[s].name << " " << tones[ti] << " Hz: worst " << worst << " dBFS at " << worstHz << " Hz\n";
                const float x = 60.0f + (float) ti / 6.0f * 820.0f;
                if (ti == 0) line.startNewSubPath (x, ty (worst)); else line.lineTo (x, ty (worst));
                g.setColour (cols[s]); g.fillEllipse (x - 3, ty (worst) - 3, 6, 6);
            }
            g.setColour (cols[s]); g.strokePath (line, juce::PathStrokeType (2.0f));
            g.drawText (juce::String (stages[s].name) + ": worst " + juce::String (worstStage, 1) + " dBFS", 620, 380 + s * 18, 270, 16, juce::Justification::left);
            std::cout << "aliasing  " << stages[s].name << ": worst non-harmonic " << worstStage << " dBFS\n";
            worstAll = std::max (worstAll, worstStage);
        }
        g.setColour (juce::Colours::grey);
        for (int ti = 0; ti < 7; ++ti) g.drawText (juce::String ((int) (tones[ti] / 1000)) + " kHz", (int) (60.0f + ti / 6.0f * 820.0f) - 30, 470, 60, 14, juce::Justification::centred);
        g.setColour (juce::Colours::red); g.drawText ("limit " + juce::String (kLimitDb, 0) + " dBFS", 760, (int) ty (kLimitDb) - 16, 120, 14, juce::Justification::right);
        juce::File rf = outDir.getChildFile ("aliasing-report.png"); rf.deleteFile();
        { juce::FileOutputStream os (rf); juce::PNGImageFormat().writeImageToStream (report, os); }
        check (worstAll < kLimitDb, "aliasing below " + juce::String (kLimitDb, 0) + " dBFS on every saturating stage (worst " + juce::String (worstAll, 1) + ")");
    }

    // ---------------------------------------------------------------- window snapshots
    {
        AirliftProcessor p; prep (p, sr, bs); p.selectPreset (0);
        // AL_SNAP="liftHz=2500,smoothHz=8000": extra settings for the window pictures (for mock-ups)
        if (const char* snap = std::getenv ("AL_SNAP"))
            for (auto kv : juce::StringArray::fromTokens (snap, ",", ""))
                set (p, kv.upToFirstOccurrenceOf ("=", false, false).toRawUTF8(), kv.fromFirstOccurrenceOf ("=", false, false).getFloatValue());
        auto sig = makeSignal (sr, 1.0f, -52.0f, true, 3);   // fairly dull, with an occasional harsh burst
        for (int th = 0; th < airlift::ui::kNumThemes; ++th)
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
            dynamic_cast<AirliftEditor*> (ed.get())->setThemeIndex (th);
            // play it in real time, as a DAW would (1/60 s at a time), and stop just after a harsh burst
            const int chunk = (int) (sr / 60.0);
            for (int pass = 0; pass < 3; ++pass)
            {
                auto fresh = sig;
                const int stop = pass < 2 ? fresh.getNumSamples() : (int) (0.57 * sr);
                for (int pos = 0; pos + chunk <= stop; pos += chunk)
                {
                    juce::AudioBuffer<float> part (fresh.getArrayOfWritePointers(), 2, pos, chunk);
                    run (p, part, bs); pump (16);
                }
            }
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
            juce::File f = outDir.getChildFile (th == 0 ? "window-teal.png" : "window-oxblood.png"); f.deleteFile();
            juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
            std::cout << "wrote " << f.getFullPathName() << " (" << ed->getWidth() << "x" << ed->getHeight() << ")\n";
        }
        dynamic_cast<AirliftEditor*> (std::unique_ptr<juce::AudioProcessorEditor> (p.createEditor()).get())->setThemeIndex (0);   // leave the default appearance
    }

    std::cout << (failures == 0 ? "ALL PASSED\n" : juce::String (failures) + " FAILED\n");
    return failures == 0 ? 0 : 1;
}
