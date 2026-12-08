// Emersonar NaN/Inf torture test (Emersonar build standard).
// Loads the BUILT plug-in (VST3) exactly like a DAW, then tries to break it:
//   sample rates 44.1k / 48k / 96k / 192k  x  block sizes 1 / 32 / 512 / 4096
//   input: silence, impulses, full-scale white noise, DC, hot (+10 dB) noise, NaN/Inf bursts
//   parameters: all at min, all at max, random every block, slow sweeps, random jumps
//   instruments (and anything that takes MIDI): random notes, velocities, pitch bend and CCs
//   a running host transport with tempo jumps
// Fails (exit 1) if any output sample is NaN/Inf or louder than +/-4.0 (+12 dBFS).
//
// usage: EmersonarTorture <path to .vst3> [--quick] [--state <saved plug-in state file>]

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_events/juce_events.h>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iostream>

namespace
{
    bool finiteBits (float x)
    {
        std::uint32_t u; std::memcpy (&u, &x, sizeof u);
        return (u & 0x7f800000u) != 0x7f800000u;
    }

    bool inCI() { return juce::SystemStats::getEnvironmentVariable ("GITHUB_ACTIONS", {}).isNotEmpty(); }

    void report (const juce::String& level, const juce::String& msg)
    {
        if (inCI()) std::cout << "::" << level << "::" << msg << std::endl;
        else        std::cout << level.toUpperCase() << ": " << msg << std::endl;
    }

    struct TestPlayHead : juce::AudioPlayHead
    {
        double bpm = 120.0, ppq = 0.0, sr = 48000.0;
        juce::int64 samples = 0;

        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo p;
            p.setIsPlaying (true);
            p.setBpm (bpm);
            p.setTimeSignature (TimeSignature { 4, 4 });
            p.setPpqPosition (ppq);
            p.setPpqPositionOfLastBarStart (std::floor (ppq / 4.0) * 4.0);
            p.setTimeInSamples (samples);
            p.setTimeInSeconds ((double) samples / sr);
            return p;
        }

        void advance (int n)
        {
            samples += n;
            ppq += (double) n / sr * bpm / 60.0;
        }
    };

    enum Signal { silence, impulse, noise, dc, hot, nanBurst, numSignals };
    enum ParamMode { pmMin, pmMax, pmRandom, pmSweep, pmJump, numParamModes };

    const char* signalName (int s)
    {
        static const char* n[] = { "silence", "impulses", "white noise", "DC", "hot noise", "NaN/Inf input" };
        return n[s];
    }

    const char* modeName (int m)
    {
        static const char* n[] = { "all params min", "all params max", "random params", "param sweep", "param jumps" };
        return n[m];
    }
}

int main (int argc, char* argv[])
{
    if (argc < 2) { std::cout << "usage: EmersonarTorture <plugin.vst3> [--quick] [--state <file>]" << std::endl; return 2; }

    const juce::String path (argv[1]);
    bool quick = false;
    juce::File stateFile;
    for (int a = 2; a < argc; ++a)
    {
        const juce::String arg (argv[a]);
        if (arg == "--quick") quick = true;
        else if (arg == "--state" && a + 1 < argc) stateFile = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String (argv[++a]));
    }

    juce::ScopedJuceInitialiser_GUI juceInit;
    juce::AudioPluginFormatManager fm;
    fm.addFormat (new juce::VST3PluginFormat());

    juce::OwnedArray<juce::PluginDescription> types;
    fm.getFormat (0)->findAllTypesForFile (types, path);
    if (types.isEmpty()) { report ("error", "Torture test: could not load " + path); return 1; }

    juce::String err;
    auto plugin = fm.createPluginInstance (*types[0], 48000.0, 512, err);
    if (plugin == nullptr) { report ("error", "Torture test: could not create " + path + ": " + err); return 1; }

    plugin->enableAllBuses();
    if (stateFile != juce::File())
    {
        juce::MemoryBlock mb;
        if (! stateFile.loadFileAsData (mb)) { report ("error", "Torture test: can't read state " + stateFile.getFullPathName()); return 1; }
        // the file holds the plug-in's own state; a VST3 host hands it over wrapped as the IComponent state
        juce::XmlElement vst3 ("VST3PluginState");
        vst3.createNewChildElement ("IComponent")->addTextElement (mb.toBase64Encoding());
        juce::MemoryBlock wrapped;
        juce::AudioProcessor::copyXmlToBinary (vst3, wrapped);
        plugin->setStateInformation (wrapped.getData(), (int) wrapped.getSize());
        juce::MessageManager::getInstance()->runDispatchLoopUntil (500);   // let async loads (samples, NAM) finish
        std::cout << "Loaded state " << stateFile.getFileName() << " (" << (int) mb.getSize() << " bytes)" << std::endl;
    }
    const bool midi = plugin->acceptsMidi();
    const auto name = plugin->getName();
    juce::Array<juce::AudioProcessorParameter*> params;
    for (auto* p : plugin->getParameters())
        if (! p->getName (64).startsWith ("MIDI CC "))   // JUCE's emulated MIDI-CC parameters: covered by the MIDI test
            params.add (p);
    std::cout << "Torture test: " << name << " (" << params.size() << " parameters, "
              << (midi ? "takes MIDI" : "no MIDI") << ")" << std::endl;

    TestPlayHead playHead;
    plugin->setPlayHead (&playHead);

    juce::Random rng (0x454d5352);   // fixed seed: every run tests the same thing
    const double rates[] = { 44100.0, 48000.0, 96000.0, 192000.0 };
    const int blocks[] = { 1, 32, 512, 4096 };

    juce::int64 nonFinite = 0, tooLoud = 0, totalSamples = 0;
    int failedCombos = 0, segIndex = 0;
    float worstPeak = 0.0f;
    const auto t0 = juce::Time::getMillisecondCounterHiRes();

    for (double sr : rates)
    {
        for (int bs : blocks)
        {
            plugin->releaseResources();
            plugin->setRateAndBufferSizeDetails (sr, bs);
            plugin->prepareToPlay (sr, bs);
            playHead.sr = sr;

            const int inCh = plugin->getTotalNumInputChannels();
            const int outCh = plugin->getTotalNumOutputChannels();
            const int nCh = juce::jmax (1, inCh, outCh);
            juce::AudioBuffer<float> buf (nCh, bs);
            juce::MidiBuffer mb;

            const double seconds = quick ? 0.3 : (bs == 1 ? 0.6 : 2.4);
            const int segLen = (int) (sr * (seconds / 6.0));
            const juce::int64 total = (juce::int64) (sr * seconds);
            juce::int64 done = 0, comboBad = 0, comboLoud = 0;
            juce::String firstProblem;
            int signal = 0, mode = 0, segPos = 0;
            float sweep = 0.0f, comboPeak = 0.0f;
            int sinceParams = 1 << 30;
            bool newSeg = true;

            while (done < total)
            {
                if (newSeg)
                {
                    // let the plug-in's message-thread work run (mode switches, rebuilds), like a DAW would
                    juce::MessageManager::getInstance()->runDispatchLoopUntil (2);
                    signal = segIndex % numSignals;
                    mode = (segIndex / numSignals + segIndex) % numParamModes;
                    ++segIndex; segPos = 0; newSeg = false;
                    playHead.bpm = 30.0 + rng.nextDouble() * 270.0;   // tempo jumps
                    if (mode == pmMin || mode == pmMax)
                        for (auto* p : params) p->setValue (mode == pmMin ? 0.0f : 1.0f);
                    if (midi)
                    {
                        mb.clear();
                        for (int ch = 1; ch <= 16; ++ch) mb.addEvent (juce::MidiMessage::allNotesOff (ch), 0);
                    }
                }

                // parameters (at most every 256 samples, like heavy automation)
                sinceParams += bs;
                const bool moveParams = sinceParams >= 256;
                if (moveParams) sinceParams = 0;
                if (! moveParams) {}
                else if (mode == pmRandom)
                    for (auto* p : params) p->setValue (rng.nextFloat());
                else if (mode == pmSweep)
                {
                    sweep = std::fmod (sweep + (float) juce::jmax (256, bs) / (float) juce::jmax (1, segLen), 1.0f);
                    for (auto* p : params) p->setValue (sweep);
                }
                else if (mode == pmJump && ! params.isEmpty() && rng.nextInt (8) == 0)
                    params[rng.nextInt (params.size())]->setValue (rng.nextBool() ? 0.0f : 1.0f);

                // input
                buf.clear();
                for (int c = 0; c < inCh; ++c)
                {
                    auto* d = buf.getWritePointer (c);
                    for (int i = 0; i < bs; ++i)
                    {
                        const int pos = segPos + i;
                        float v = 0.0f;
                        switch (signal)
                        {
                            case impulse:  v = (pos % (int) (sr * 0.25) == 0) ? 1.0f : 0.0f; break;
                            case noise:    v = rng.nextFloat() * 2.0f - 1.0f; break;
                            case dc:       v = 1.0f; break;
                            case hot:      v = (rng.nextFloat() * 2.0f - 1.0f) * 3.16f; break;
                            case nanBurst: v = (pos < 64) ? (pos % 2 ? std::numeric_limits<float>::infinity()
                                                                     : std::numeric_limits<float>::quiet_NaN())
                                                          : rng.nextFloat() * 2.0f - 1.0f; break;
                            default: break;
                        }
                        d[i] = v;
                    }
                }

                // MIDI
                if (midi)
                {
                    if (rng.nextInt (juce::jmax (1, 1024 / bs)) == 0)
                    {
                        const int ch = rng.nextInt (4) == 0 ? 1 + rng.nextInt (16) : 1;
                        const int note = rng.nextInt (8) == 0 ? rng.nextInt (128) : 24 + rng.nextInt (72), at = rng.nextInt (bs);
                        if (rng.nextInt (3) == 0) mb.addEvent (juce::MidiMessage::noteOff (ch, note), at);
                        else mb.addEvent (juce::MidiMessage::noteOn (ch, note, (juce::uint8) (1 + rng.nextInt (127))), at);
                    }
                    if (rng.nextInt (juce::jmax (1, 8192 / bs)) == 0)
                        mb.addEvent (juce::MidiMessage::pitchWheel (1, rng.nextInt (16384)), rng.nextInt (bs));
                    if (rng.nextInt (juce::jmax (1, 8192 / bs)) == 0)
                        mb.addEvent (juce::MidiMessage::controllerEvent (1, rng.nextInt (120), rng.nextInt (128)), rng.nextInt (bs));
                }

                plugin->processBlock (buf, mb);
                mb.clear();

                for (int c = 0; c < outCh; ++c)
                {
                    const auto* d = buf.getReadPointer (c);
                    for (int i = 0; i < bs; ++i)
                    {
                        const float v = d[i];
                        if (! finiteBits (v))
                        {
                            if (comboBad++ == 0 && firstProblem.isEmpty())
                                firstProblem = juce::String (v) + " during " + signalName (signal) + ", " + modeName (mode);
                        }
                        else
                        {
                            const float a = std::abs (v);
                            comboPeak = juce::jmax (comboPeak, a);
                            if (a > 4.0001f && comboLoud++ == 0 && firstProblem.isEmpty())
                                firstProblem = "peak " + juce::String (a, 2) + " during " + signalName (signal) + ", " + modeName (mode);
                        }
                    }
                }

                playHead.advance (bs);
                done += bs; segPos += bs;
                if (segPos >= segLen) newSeg = true;
            }

            totalSamples += done;
            nonFinite += comboBad; tooLoud += comboLoud;
            worstPeak = juce::jmax (worstPeak, comboPeak);
            const auto label = juce::String (sr / 1000.0, 1) + " kHz, block " + juce::String (bs);
            if (comboBad + comboLoud > 0)
            {
                ++failedCombos;
                report ("error", "Torture test " + name + " @ " + label + ": " + juce::String (comboBad) + " NaN/Inf, "
                                 + juce::String (comboLoud) + " over +12 dBFS (first: " + firstProblem + ")");
            }
            else
                std::cout << "  ok  " << label << "  peak " << juce::String (comboPeak, 3) << std::endl;
        }
    }

    plugin->releaseResources();
    plugin->setPlayHead (nullptr);
    plugin.reset();

    const auto secs = (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0;
    if (failedCombos > 0)
    {
        report ("error", "Torture test FAILED for " + name + ": " + juce::String (nonFinite) + " NaN/Inf samples, "
                         + juce::String (tooLoud) + " samples over +12 dBFS, in " + juce::String (failedCombos) + " of 16 runs");
        return 1;
    }

    report ("notice", "Torture test passed for " + name + ": 16 rate/block combinations, "
                      + juce::String ((double) totalSamples / 1.0e6, 1) + "M samples, no NaN/Inf, peak "
                      + juce::String (worstPeak, 2) + " (" + juce::String (secs, 1) + " s)");
    return 0;
}
