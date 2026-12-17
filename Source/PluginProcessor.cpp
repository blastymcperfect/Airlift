#include "PluginProcessor.h"
#include "AudioSafety.h"
#include "PluginEditor.h"

using namespace juce;

AirliftProcessor::AirliftProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  AudioChannelSet::stereo(), true)
                        .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Airlift", createLayout())
{
    apvts.addParameterListener (ParamIDs::mode, this);
}

AirliftProcessor::~AirliftProcessor()
{
    apvts.removeParameterListener (ParamIDs::mode, this);
    cancelPendingUpdate();
}

AudioProcessorValueTreeState::ParameterLayout AirliftProcessor::createLayout()
{
    using P = AudioParameterFloat;
    using A = AudioParameterFloatAttributes;
    const auto& d = airlift::kPresets[airlift::kDefaultPreset];
    auto pct = [] (float v, int) { return String (roundToInt (v)) + "%"; };
    auto ms  = [] (float v, int) { return v < 1.0f ? String (v, 2) + " ms" : (v < 10.0f ? String (v, 1) + " ms" : String (roundToInt (v)) + " ms"); };
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto percent = [&] (const char* id, const char* name, float def)
    { p.push_back (std::make_unique<P> (ParameterID { id, 1 }, name, NormalisableRange<float> (0, 100, 0.1f), def, A().withStringFromValueFunction (pct))); };

    StringArray names;
    for (auto& m : airlift::kPresets) names.add (m.name);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::mode, 1 }, "Preset", names, airlift::kDefaultPreset));

    // AIR
    percent (ParamIDs::air, "Air", d.air);
    percent (ParamIDs::airLift, "Air: Lift", d.lift);
    percent (ParamIDs::airTape, "Air: Tape", d.tape);
    percent (ParamIDs::airTube, "Air: Tube", d.tube);
    percent (ParamIDs::airExciter, "Air: Exciter", d.exciter);
    NormalisableRange<float> hz (1000.0f, 16000.0f, 10.0f); hz.setSkewForCentre (5000.0f);
    p.push_back (std::make_unique<P> (ParameterID { ParamIDs::liftHz, 1 }, "Air Starts", hz, d.liftHz,
        A().withStringFromValueFunction ([] (float v, int) { return String (v / 1000.0f, 1) + " kHz"; })));
    p.push_back (std::make_unique<P> (ParameterID { ParamIDs::maxLift, 1 }, "Max Lift", NormalisableRange<float> (0, 18, 0.1f), d.maxLiftDb,
        A().withStringFromValueFunction ([] (float v, int) { return "+" + String (roundToInt (v)) + " dB"; })));
    p.push_back (std::make_unique<P> (ParameterID { ParamIDs::width, 1 }, "Air Width", NormalisableRange<float> (0, 200, 1.0f), d.widthPct, A().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::shape, 1 }, "Shelf Shape", StringArray { airlift::kShapeNames[0], airlift::kShapeNames[1], airlift::kShapeNames[2] }, d.shape));
    // SMOOTH
    percent (ParamIDs::smooth, "Smooth", d.smooth);
    percent (ParamIDs::smLimit, "Smooth: Limit", d.limit);
    percent (ParamIDs::smTape, "Smooth: Tape", d.smTape);
    percent (ParamIDs::smCalm, "Smooth: Calm", d.calm);
    NormalisableRange<float> shz (2000.0f, 16000.0f, 10.0f); shz.setSkewForCentre (6000.0f);
    p.push_back (std::make_unique<P> (ParameterID { ParamIDs::smoothHz, 1 }, "Smooth Starts", shz, d.smoothHz,
        A().withStringFromValueFunction ([] (float v, int) { return String (v / 1000.0f, 1) + " kHz"; })));
    NormalisableRange<float> att (0.05f, 20.0f, 0.01f); att.setSkewForCentre (1.0f);
    p.push_back (std::make_unique<P> (ParameterID { ParamIDs::attack, 1 }, "Attack", att, d.attackMs, A().withStringFromValueFunction (ms)));
    NormalisableRange<float> rel (5.0f, 1000.0f, 0.1f); rel.setSkewForCentre (80.0f);
    p.push_back (std::make_unique<P> (ParameterID { ParamIDs::release, 1 }, "Release", rel, d.releaseMs, A().withStringFromValueFunction (ms)));
    p.push_back (std::make_unique<P> (ParameterID { ParamIDs::lookahead, 1 }, "Lookahead", NormalisableRange<float> (0, 5, 0.1f), d.lookaheadMs, A().withStringFromValueFunction (ms)));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::trigger, 1 }, "Trigger", StringArray { airlift::kTriggerNames[0], airlift::kTriggerNames[1] }, d.trigger));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::detection, 1 }, "Detect", StringArray { airlift::kLinkNames[0], airlift::kLinkNames[1] }, d.linked));
    // global
    percent (ParamIDs::mix, "Mix", d.mix);
    p.push_back (std::make_unique<P> (ParameterID { ParamIDs::output, 1 }, "Output", NormalisableRange<float> (-12, 12, 0.1f), d.outDb,
        A().withStringFromValueFunction ([] (float v, int) { return (v > 0.05f ? "+" : "") + String (v, 1) + " dB"; })));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::listen, 1 }, "Listen (what Smooth removes)", false));
    return { p.begin(), p.end() };
}

bool AirliftProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return in == out;
}

void AirliftProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int nch = jmax (1, getTotalNumOutputChannels());
    rate = sampleRate;
    // oversample the whole engine so its internal rate is always about 176-192 kHz:
    // 4x at 44.1/48 kHz, 2x at 88.2/96 kHz, none at 176.4/192 kHz. Linear-phase FIR half-band filters.
    osLog2 = sampleRate < 60000.0 ? 2 : (sampleRate < 120000.0 ? 1 : 0);
    os.reset();
    int osLatency = 0;
    if (osLog2 > 0)
    {
        os = std::make_unique<dsp::Oversampling<float>> ((size_t) nch, (size_t) osLog2, dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
        os->initProcessing ((size_t) jmax (1, samplesPerBlock));
        osLatency = (int) std::lround (os->getLatencyInSamples());
    }
    const int factor = 1 << osLog2;
    osFactor = factor;
    engine.prepare (sampleRate * factor, samplesPerBlock * factor, nch);
    const int total = (int) std::lround ((double) engine.getLatencySamples() / factor) + osLatency;
    setLatencySamples (total);
    latencyMs = 1000.0 * total / sampleRate;
    bypassLine.setSize (nch, total + 1);
    bypassLine.clear();
    bypassPos = 0;
}

void AirliftProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals nd;
    // audio safety: NaN/Inf in is zeroed; NaN/Inf out is zeroed, clipped at +12 dBFS, and resets the engine
    emsr::BlockGuard guard (buffer, [this] { engine.reset(); if (os) os->reset(); });

    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());


    airlift::Settings s;
    s.air = raw (ParamIDs::air) / 100.0f;           s.lift = raw (ParamIDs::airLift) / 100.0f;
    s.tape = raw (ParamIDs::airTape) / 100.0f;      s.tube = raw (ParamIDs::airTube) / 100.0f;
    s.exciter = raw (ParamIDs::airExciter) / 100.0f;
    s.smoothHz = raw (ParamIDs::smoothHz);
    s.liftHz = raw (ParamIDs::liftHz);              s.maxLiftDb = raw (ParamIDs::maxLift);
    s.width = raw (ParamIDs::width) / 100.0f;       s.shape = jlimit (0, 2, roundToInt (raw (ParamIDs::shape)));
    s.smooth = raw (ParamIDs::smooth) / 100.0f;     s.limit = raw (ParamIDs::smLimit) / 100.0f;
    s.smTape = raw (ParamIDs::smTape) / 100.0f;     s.calm = raw (ParamIDs::smCalm) / 100.0f;
    s.attackMs = raw (ParamIDs::attack);            s.releaseMs = raw (ParamIDs::release);
    s.lookaheadMs = raw (ParamIDs::lookahead);
    s.trigger = raw (ParamIDs::trigger) > 0.5f ? 1 : 0;
    s.linked = raw (ParamIDs::detection) > 0.5f;
    s.mix = raw (ParamIDs::mix) / 100.0f;           s.outDb = raw (ParamIDs::output);
    s.listen = raw (ParamIDs::listen) > 0.5f;
    s.baseRate = getSampleRate() > 0 ? getSampleRate() : 48000.0;

    if (os)
    {
        dsp::AudioBlock<float> block (buffer);
        auto up = os->processSamplesUp (block);
        float* ptrs[2] = { up.getChannelPointer (0), up.getNumChannels() > 1 ? up.getChannelPointer (1) : nullptr };
        AudioBuffer<float> hi (ptrs, (int) jmin ((size_t) 2, up.getNumChannels()), (int) up.getNumSamples());
        engine.process (hi, s);
        os->processSamplesDown (block);
    }
    else engine.process (buffer, s);

    // spectrum feed: the engine's aligned taps (input, after AIR, output), one per host sample
    {
        const juce::int64 w = specWritten.load (std::memory_order_relaxed);
        const int cnt = engine.getTapCount();
        const float* td = engine.getTapDry(); const float* tm = engine.getTapMid(); const float* to = engine.getTapOut();
        for (int i = 0; i < cnt; ++i)
        {
            const size_t k = (size_t) ((w + i) & (kSpecLen - 1));
            specIn[k] = td[i]; specMid[k] = tm[i]; specOut[k] = to[i];
        }
        specWritten.store (w + cnt, std::memory_order_release);
    }
}

void AirliftProcessor::copySpectrum (juce::int64 end, float* in, float* mid, float* out, int count) const
{
    count = jmin (count, kSpecLen);
    for (int i = 0; i < count; ++i)
    {
        const size_t k = (size_t) ((end - count + i) & (kSpecLen - 1));
        in[i] = specIn[k]; mid[i] = specMid[k]; out[i] = specOut[k];
    }
}

void AirliftProcessor::processBlockBypassed (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals nd;
    emsr::BlockGuard guard (buffer, [this] { bypassLine.clear(); });
    const int len = bypassLine.getNumSamples();
    if (len <= 1) return;
    const int nc = jmin (buffer.getNumChannels(), bypassLine.getNumChannels());
    int pos = bypassPos;
    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        int rd = pos - (len - 1); if (rd < 0) rd += len;
        for (int c = 0; c < nc; ++c)
        {
            bypassLine.setSample (c, pos, buffer.getSample (c, i));
            buffer.setSample (c, i, bypassLine.getSample (c, rd));
        }
        if (++pos >= len) pos = 0;
    }
    bypassPos = pos;
}

// ---------------------------------------------------------------- presets
int AirliftProcessor::getPresetIndex() const { return jlimit (0, airlift::kNumPresets - 1, roundToInt (raw (ParamIDs::mode))); }

void AirliftProcessor::setParam (const char* id, float value)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    }
}

void AirliftProcessor::setChoice (const char* id, int v) { setParam (id, (float) v); }

namespace
{
    struct Field { const char* id; float airlift::Preset::* f; int airlift::Preset::* i; float tol; };
    const Field kFields[] = {
        { ParamIDs::air, &airlift::Preset::air, nullptr, 0.06f },        { ParamIDs::airLift, &airlift::Preset::lift, nullptr, 0.06f },
        { ParamIDs::airTape, &airlift::Preset::tape, nullptr, 0.06f },   { ParamIDs::airTube, &airlift::Preset::tube, nullptr, 0.06f },
        { ParamIDs::airExciter, &airlift::Preset::exciter, nullptr, 0.06f },
        { ParamIDs::liftHz, &airlift::Preset::liftHz, nullptr, 15.0f },  { ParamIDs::maxLift, &airlift::Preset::maxLiftDb, nullptr, 0.06f },
        { ParamIDs::width, &airlift::Preset::widthPct, nullptr, 0.6f },  { ParamIDs::shape, nullptr, &airlift::Preset::shape, 0 },
        { ParamIDs::smooth, &airlift::Preset::smooth, nullptr, 0.06f },  { ParamIDs::smLimit, &airlift::Preset::limit, nullptr, 0.06f },
        { ParamIDs::smTape, &airlift::Preset::smTape, nullptr, 0.06f },  { ParamIDs::smCalm, &airlift::Preset::calm, nullptr, 0.06f },
        { ParamIDs::attack, &airlift::Preset::attackMs, nullptr, 0.006f }, { ParamIDs::release, &airlift::Preset::releaseMs, nullptr, 0.06f },
        { ParamIDs::lookahead, &airlift::Preset::lookaheadMs, nullptr, 0.06f },
        { ParamIDs::trigger, nullptr, &airlift::Preset::trigger, 0 },    { ParamIDs::detection, nullptr, &airlift::Preset::linked, 0 },
        { ParamIDs::smoothHz, &airlift::Preset::smoothHz, nullptr, 15.0f },
        { ParamIDs::mix, &airlift::Preset::mix, nullptr, 0.06f },        { ParamIDs::output, &airlift::Preset::outDb, nullptr, 0.06f },
    };
}

void AirliftProcessor::selectPreset (int index)
{
    index = jlimit (0, airlift::kNumPresets - 1, index);
    appliedPreset = index;   // set first, so the listener doesn't load it a second time
    setParam (ParamIDs::mode, (float) index);
    const auto& m = airlift::kPresets[index];
    for (auto& f : kFields) setParam (f.id, f.f ? m.*(f.f) : (float) (m.*(f.i)));
}

bool AirliftProcessor::isEdited() const
{
    const auto& m = airlift::kPresets[getPresetIndex()];
    for (auto& f : kFields)
    {
        const float v = raw (f.id);
        if (f.f ? std::abs (v - m.*(f.f)) > f.tol : roundToInt (v) != m.*(f.i)) return true;
    }
    return false;
}

// the preset was changed by the host (automation, a generic editor): load it on the message thread
void AirliftProcessor::parameterChanged (const String&, float) { triggerAsyncUpdate(); }

void AirliftProcessor::handleAsyncUpdate()
{
    const int m = getPresetIndex();
    if (m != appliedPreset) selectPreset (m);
}

// ---------------------------------------------------------------- state
void AirliftProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void AirliftProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (ValueTree::fromXml (*xml));
            appliedPreset = getPresetIndex();   // keep the session's own (possibly edited) settings
            // sessions from before 0.4 had no Smooth starts: it followed Lift starts (0.8 x, never below 4.5 kHz)
            if (xml->getChildByAttribute ("id", ParamIDs::smoothHz) == nullptr)
                setParam (ParamIDs::smoothHz, jlimit (2000.0f, 16000.0f, jmax (raw (ParamIDs::liftHz) * 0.8f, 4500.0f)));
        }
}

juce::AudioProcessorEditor* AirliftProcessor::createEditor() { return new AirliftEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AirliftProcessor(); }
