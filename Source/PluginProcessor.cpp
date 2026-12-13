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
    const auto& d = airlift::kModes[0];
    auto pct = [] (float v, int) { return String (roundToInt (v)) + "%"; };
    auto ms  = [] (float v, int) { return v < 1.0f ? String (v, 2) + " ms" : (v < 10.0f ? String (v, 1) + " ms" : String (roundToInt (v)) + " ms"); };
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    StringArray modeNames;
    for (auto& m : airlift::kModes) modeNames.add (m.name);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::mode, 1 }, "Mode", modeNames, 0));

    p.push_back (std::make_unique<P> (ParameterID { ParamIDs::air, 1 }, "Air", NormalisableRange<float> (0, 100, 0.1f), d.air, A().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<P> (ParameterID { ParamIDs::smooth, 1 }, "Smooth", NormalisableRange<float> (0, 100, 0.1f), d.smooth, A().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<P> (ParameterID { ParamIDs::mix, 1 }, "Mix", NormalisableRange<float> (0, 100, 0.1f), d.mix, A().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<P> (ParameterID { ParamIDs::output, 1 }, "Output", NormalisableRange<float> (-12, 12, 0.1f), d.outDb,
        A().withStringFromValueFunction ([] (float v, int) { return (v > 0.05f ? "+" : "") + String (v, 1) + " dB"; })));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::listen, 1 }, "Listen (limiter only)", false));

    NormalisableRange<float> hz (1000.0f, 16000.0f, 10.0f); hz.setSkewForCentre (5000.0f);
    p.push_back (std::make_unique<P> (ParameterID { ParamIDs::liftHz, 1 }, "Lift Starts", hz, d.liftHz,
        A().withStringFromValueFunction ([] (float v, int) { return String (v / 1000.0f, 1) + " kHz"; })));
    p.push_back (std::make_unique<P> (ParameterID { ParamIDs::maxLift, 1 }, "Max Lift", NormalisableRange<float> (0, 18, 0.1f), d.maxLiftDb,
        A().withStringFromValueFunction ([] (float v, int) { return "+" + String (v, 1) + " dB"; })));
    NormalisableRange<float> att (0.05f, 20.0f, 0.01f); att.setSkewForCentre (1.0f);
    p.push_back (std::make_unique<P> (ParameterID { ParamIDs::attack, 1 }, "Limit Attack", att, d.attackMs, A().withStringFromValueFunction (ms)));
    NormalisableRange<float> rel (5.0f, 1000.0f, 0.1f); rel.setSkewForCentre (80.0f);
    p.push_back (std::make_unique<P> (ParameterID { ParamIDs::release, 1 }, "Limit Release", rel, d.releaseMs, A().withStringFromValueFunction (ms)));
    p.push_back (std::make_unique<P> (ParameterID { ParamIDs::lookahead, 1 }, "Lookahead", NormalisableRange<float> (0, 5, 0.1f), d.lookaheadMs, A().withStringFromValueFunction (ms)));
    p.push_back (std::make_unique<P> (ParameterID { ParamIDs::saturation, 1 }, "Saturation", NormalisableRange<float> (0, 100, 0.1f), d.saturation,
        A().withStringFromValueFunction ([] (float v, int) { return v < 0.5f ? String ("Off") : String (roundToInt (v)) + "%"; })));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::detection, 1 }, "Detection", StringArray { airlift::kLinkNames[0], airlift::kLinkNames[1] }, d.linked));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::shape, 1 }, "Shelf Shape", StringArray { airlift::kShapeNames[0], airlift::kShapeNames[1], airlift::kShapeNames[2] }, d.shape));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::trigger, 1 }, "Limiter Trigger", StringArray { airlift::kTriggerNames[0], airlift::kTriggerNames[1] }, d.trigger));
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
    engine.prepare (sampleRate, samplesPerBlock, nch);
    setLatencySamples (engine.getLatencySamples());
    bypassLine.setSize (nch, engine.getLatencySamples() + 1);
    bypassLine.clear();
    bypassPos = 0;
}

void AirliftProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals nd;
    // audio safety: NaN/Inf in is zeroed; NaN/Inf out is zeroed, clipped at +12 dBFS, and resets the engine
    emsr::BlockGuard guard (buffer, [this] { engine.reset(); });

    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());

    airlift::Settings s;
    s.liftHz      = raw (ParamIDs::liftHz);
    s.maxLiftDb   = raw (ParamIDs::maxLift);
    s.attackMs    = raw (ParamIDs::attack);
    s.releaseMs   = raw (ParamIDs::release);
    s.lookaheadMs = raw (ParamIDs::lookahead);
    s.saturation  = raw (ParamIDs::saturation) / 100.0f;
    s.linked      = raw (ParamIDs::detection) > 0.5f;
    s.shape       = jlimit (0, 2, roundToInt (raw (ParamIDs::shape)));
    s.air         = raw (ParamIDs::air) / 100.0f;
    s.smooth      = raw (ParamIDs::smooth) / 100.0f;
    s.mix         = raw (ParamIDs::mix) / 100.0f;
    s.outDb       = raw (ParamIDs::output);
    s.listen      = raw (ParamIDs::listen) > 0.5f;
    s.trigger     = raw (ParamIDs::trigger) > 0.5f ? 1 : 0;
    engine.process (buffer, s);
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

// ---------------------------------------------------------------- modes
int AirliftProcessor::getModeIndex() const { return jlimit (0, airlift::kNumModes - 1, roundToInt (raw (ParamIDs::mode))); }

void AirliftProcessor::setParam (const char* id, float value)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    }
}

void AirliftProcessor::applyAdvanced (const airlift::Mode& m)
{
    setParam (ParamIDs::liftHz, m.liftHz);
    setParam (ParamIDs::maxLift, m.maxLiftDb);
    setParam (ParamIDs::attack, m.attackMs);
    setParam (ParamIDs::release, m.releaseMs);
    setParam (ParamIDs::lookahead, m.lookaheadMs);
    setParam (ParamIDs::saturation, m.saturation);
    setParam (ParamIDs::detection, (float) m.linked);
    setParam (ParamIDs::shape, (float) m.shape);
    setParam (ParamIDs::trigger, (float) m.trigger);
}

void AirliftProcessor::setTrigger (int t) { setParam (ParamIDs::trigger, (float) jlimit (0, 1, t)); }

void AirliftProcessor::applyFront (const airlift::Mode& m)
{
    setParam (ParamIDs::air, m.air);
    setParam (ParamIDs::smooth, m.smooth);
    setParam (ParamIDs::mix, m.mix);
    setParam (ParamIDs::output, m.outDb);
}

void AirliftProcessor::selectMode (int index)
{
    index = jlimit (0, airlift::kNumModes - 1, index);
    appliedMode = index;   // set first, so the mode listener doesn't apply it a second time
    setParam (ParamIDs::mode, (float) index);
    applyAdvanced (airlift::kModes[index]);
    applyFront (airlift::kModes[index]);
}

void AirliftProcessor::resetFrontToMode()      { applyFront (airlift::kModes[getModeIndex()]); }
void AirliftProcessor::revertAdvancedToMode()  { applyAdvanced (airlift::kModes[getModeIndex()]); }

bool AirliftProcessor::isAdvancedCustom() const
{
    const auto& m = airlift::kModes[getModeIndex()];
    auto differs = [] (float a, float b, float tol) { return std::abs (a - b) > tol; };
    return differs (raw (ParamIDs::liftHz), m.liftHz, 15.0f)
        || differs (raw (ParamIDs::maxLift), m.maxLiftDb, 0.05f)
        || differs (raw (ParamIDs::attack), m.attackMs, 0.006f)
        || differs (raw (ParamIDs::release), m.releaseMs, 0.06f)
        || differs (raw (ParamIDs::lookahead), m.lookaheadMs, 0.06f)
        || differs (raw (ParamIDs::saturation), m.saturation, 0.06f)
        || roundToInt (raw (ParamIDs::detection)) != m.linked
        || roundToInt (raw (ParamIDs::shape)) != m.shape
        || roundToInt (raw (ParamIDs::trigger)) != m.trigger;
}

// the mode was changed by the host (automation, a generic editor): load its recipe on the message thread
void AirliftProcessor::parameterChanged (const String&, float) { triggerAsyncUpdate(); }

void AirliftProcessor::handleAsyncUpdate()
{
    const int m = getModeIndex();
    if (m != appliedMode) selectMode (m);
}

// ---------------------------------------------------------------- state
void AirliftProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("advancedOpen", advancedOpen, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void AirliftProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = ValueTree::fromXml (*xml);
            advancedOpen = (bool) tree.getProperty ("advancedOpen", false);
            apvts.replaceState (tree);
            appliedMode = getModeIndex();   // keep the session's own (possibly edited) settings
        }
    }
}

juce::AudioProcessorEditor* AirliftProcessor::createEditor() { return new AirliftEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AirliftProcessor(); }
