// Offline test: runs every mode on test signals, checks the lift and limiter behave, checks mode
// switching, Advanced "custom" detection and state recall, and renders the window (closed and open) to PNG.
// usage: AirliftTest <out-folder>
#include <juce_audio_utils/juce_audio_utils.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include "../Source/AudioSafety.h"
#include <iostream>
#include <random>

namespace
{
    // band energy above ~6 kHz via a simple 2nd-order high-pass
    double hfEnergy (const juce::AudioBuffer<float>& b, double sr, int from)
    {
        airlift::Biquad hp; hp.setHighPass (sr, 6000.0, 0.707);
        double e = 0;
        for (int i = 0; i < b.getNumSamples(); ++i) { const float y = hp.process (b.getSample (0, i)); if (i >= from) e += (double) y * y; }
        return e;
    }

    // test signal: pink-ish low end + HF noise at a given level, optional loud HF bursts ("sibilance")
    juce::AudioBuffer<float> makeSignal (double sr, float seconds, float hfDb, bool bursts, unsigned seed, float bodyGain = 0.35f)
    {
        std::mt19937 rng (seed); std::normal_distribution<float> nd (0, 1);
        const int n = (int) (seconds * sr);
        juce::AudioBuffer<float> b (2, n);
        airlift::Biquad hp; hp.setHighPass (sr, 5000.0, 0.707);
        airlift::Biquad bHp, bLp; bHp.setHighPass (sr, 150.0, 0.707); bLp.setLowPass (sr, 2000.0, 0.707);   // body: 150 Hz - 2 kHz
        const float hfG = juce::Decibels::decibelsToGain (hfDb);
        float lp = 0;
        for (int i = 0; i < n; ++i)
        {
            const float w = nd (rng);
            lp = bLp.process (bHp.process (nd (rng)));
            float hf = hp.process (nd (rng)) * hfG;
            if (bursts && (i % (int) (0.5 * sr)) < (int) (0.08 * sr)) hf *= juce::Decibels::decibelsToGain (30.0f);
            const float s = bodyGain * lp + hf + 0.0f * w;   // body ~ -20 dBFS at the default gain
            b.setSample (0, i, s); b.setSample (1, i, s);
        }
        return b;
    }

    void run (AirliftProcessor& p, juce::AudioBuffer<float>& b, int bs)
    {
        juce::MidiBuffer mb;
        for (int pos = 0; pos < b.getNumSamples(); pos += bs)
        {
            const int len = juce::jmin (bs, b.getNumSamples() - pos);
            juce::AudioBuffer<float> blk (b.getArrayOfWritePointers(), 2, pos, len);
            p.processBlock (blk, mb);
        }
    }

    int failures = 0;
    void check (bool ok, const juce::String& what) { std::cout << (ok ? "  ok   " : "  FAIL ") << what << "\n"; if (! ok) ++failures; }
}

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir (argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]) : juce::File::getCurrentWorkingDirectory());
    outDir.createDirectory();
    const double sr = 48000; const int bs = 256;
    auto pump = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };

    for (int m = 0; m < airlift::kNumModes; ++m)
    {
        AirliftProcessor p;
        p.setPlayConfigDetails (2, 2, sr, bs);
        p.prepareToPlay (sr, bs);
        p.selectMode (m);
        std::cout << airlift::kModes[m].name << "\n";

        // quiet HF: should be lifted
        auto quiet = makeSignal (sr, 2.0f, -50.0f, false, 1), quietIn = quiet;
        run (p, quiet, bs);
        const int lat = p.getLatencySamples();
        juce::AudioBuffer<float> qAligned (2, quietIn.getNumSamples()); qAligned.clear();
        for (int c = 0; c < 2; ++c) qAligned.copyFrom (c, lat, quietIn, c, 0, quietIn.getNumSamples() - lat);
        const double liftDb = 10.0 * std::log10 (hfEnergy (quiet, sr, (int) sr) / hfEnergy (qAligned, sr, (int) sr));
        std::cout << "    quiet HF lift: " << liftDb << " dB (meter air " << p.getMeterAirDb() << ", GR " << p.getMeterGrDb() << ", trig " << p.getMeterTrigDb() << " thr " << p.getMeterThrDb() << ")\n";
        check (liftDb > -0.5 && p.getMeterAirDb() > 0.3f, "dull material gets lift (and is never net-darkened)");

        // loud HF bursts: limiter should reduce them
        p.reset(); p.prepareToPlay (sr, bs);
        auto loud = makeSignal (sr, 2.0f, -30.0f, true, 2);
        float maxGr = 0;
        juce::MidiBuffer mb;
        for (int pos = 0; pos < loud.getNumSamples(); pos += bs)
        {
            juce::AudioBuffer<float> blk (loud.getArrayOfWritePointers(), 2, pos, bs);
            p.processBlock (blk, mb);
            maxGr = juce::jmax (maxGr, p.getMeterGrDb());
        }
        std::cout << "    loud burst limiter GR: " << maxGr << " dB\n";
        check (maxGr > 3.0f, "loud HF bursts are limited");
        bool finite = true;
        for (int i = 0; i < loud.getNumSamples(); ++i) finite &= emsr::isFinite (loud.getSample (0, i)) && std::abs (loud.getSample (0, i)) <= 4.0f;
        check (finite, "output finite and within +/-4");
    }

    // ---- bright but quiet material: Brightness trigger catches it, Level trigger doesn't ----
    for (int trig = 0; trig < 2; ++trig)
    {
        AirliftProcessor p;
        p.setPlayConfigDetails (2, 2, sr, bs);
        p.prepareToPlay (sr, bs);
        p.selectMode (0);
        p.setTrigger (trig);
        auto sig = makeSignal (sr, 2.0f, -70.0f, true, 7, 0.01f);   // body around -51 dBFS, HF bursts peaking in the -20s dBFS
        float maxGr = 0, maxTrig = -100; juce::MidiBuffer mb;
        float inPeak = sig.getMagnitude (0, sig.getNumSamples());
        for (int pos = 0; pos < sig.getNumSamples(); pos += bs)
        {
            juce::AudioBuffer<float> blk (sig.getArrayOfWritePointers(), 2, pos, bs);
            p.processBlock (blk, mb);
            maxGr = juce::jmax (maxGr, p.getMeterGrDb());
            maxTrig = juce::jmax (maxTrig, p.getMeterTrigDb());
        }
        std::cout << (trig == 0 ? "Brightness" : "Level") << " trigger on quiet bright material (input peak "
                  << juce::Decibels::gainToDecibels (inPeak) << " dBFS): GR " << maxGr << " dB, meter " << maxTrig << ", threshold " << p.getMeterThrDb() << "\n";
        if (trig == 0) check (maxGr > 3.0f, "Brightness trigger limits bright material at a low level");
        else           check (maxGr < 1.0f, "Level trigger leaves the same quiet material alone");
    }

    // ---- mode switching, Advanced custom detection, state recall ----
    {
        AirliftProcessor p;
        p.setPlayConfigDetails (2, 2, sr, bs);
        p.prepareToPlay (sr, bs);
        p.selectMode (4);
        check (std::abs (p.apvts.getRawParameterValue (ParamIDs::liftHz)->load() - airlift::kModes[4].liftHz) < 20.0f, "selecting a mode loads its Advanced settings");
        check (std::abs (p.apvts.getRawParameterValue (ParamIDs::mix)->load() - airlift::kModes[4].mix) < 0.2f, "selecting a mode loads its front knobs");
        check (! p.isAdvancedCustom(), "fresh mode is not custom");
        auto* rel = p.apvts.getParameter (ParamIDs::release);
        rel->setValueNotifyingHost (rel->convertTo0to1 (300.0f));
        check (p.isAdvancedCustom(), "edited Advanced setting shows as custom");

        juce::MemoryBlock state; p.getStateInformation (state);
        AirliftProcessor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        pump (50);
        check (q.getModeIndex() == 4 && q.isAdvancedCustom()
               && std::abs (q.apvts.getRawParameterValue (ParamIDs::release)->load() - 300.0f) < 1.0f, "session recall keeps mode and edited settings");

        p.revertAdvancedToMode();
        check (! p.isAdvancedCustom(), "Revert to mode restores the recipe");

        // host automation of the mode loads the new recipe (async, message thread)
        auto* mode = p.apvts.getParameter (ParamIDs::mode);
        mode->setValueNotifyingHost (mode->convertTo0to1 (1.0f));
        pump (50);
        check (std::abs (p.apvts.getRawParameterValue (ParamIDs::liftHz)->load() - airlift::kModes[1].liftHz) < 20.0f, "host mode change loads the recipe");
    }

    // ---- window snapshots ----
    {
        AirliftProcessor p;
        p.setPlayConfigDetails (2, 2, sr, bs);
        p.prepareToPlay (sr, bs);
        p.selectMode (0);
        auto sig = makeSignal (sr, 1.0f, -36.0f, true, 3);
        run (p, sig, bs);
        for (int open = 0; open < 2; ++open)
        {
            p.advancedOpen = open == 1;
            std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
            for (int t = 0; t < 10; ++t) { run (p, sig, bs); pump (40); }
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
            juce::File f = outDir.getChildFile (open ? "window-advanced.png" : "window.png");
            f.deleteFile();
            juce::FileOutputStream os (f);
            juce::PNGImageFormat().writeImageToStream (img, os);
            std::cout << "wrote " << f.getFullPathName() << " (" << ed->getWidth() << "x" << ed->getHeight() << ")\n";
        }
    }

    std::cout << (failures == 0 ? "ALL PASSED\n" : juce::String (failures) + " FAILED\n");
    return failures == 0 ? 0 : 1;
}
