#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

AudioProcessorValueTreeState::ParameterLayout PlugRackProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;
    for (int i = 1; i <= Rack::numMacros; ++i)
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "macro" + String (i), 1 }, "Macro " + String (i),
                                                           NormalisableRange<float> (0.0f, 1.0f), 0.0f,
                                                           AudioParameterFloatAttributes().withStringFromValueFunction (
                                                               [] (float v, int) { return String ((int) std::round (v * 100.0f)) + " %"; })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "master", 1 }, "Master",
                                                       NormalisableRange<float> (0.0f, 1.0f), 0.0f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction (
                                                           [] (float v, int) { return String ((int) std::round (v * 100.0f)) + " %"; })));
    return layout;
}

PlugRackProcessor::PlugRackProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withInput ("Sidechain", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    formatManager.addFormat (new VST3PluginFormat());
    graph.setPlayConfigDetails (2, 2, 48000.0, 512);
    graph.setPlayHead (&innerHead);
    for (int i = 0; i < Rack::numMacros; ++i)
        macroRaw[(size_t) i] = apvts.getRawParameterValue ("macro" + String (i + 1));
    masterRaw = apvts.getRawParameterValue ("master");
    rack = std::make_unique<Rack> (*this, graph, formatManager);
}

PlugRackProcessor::~PlugRackProcessor()
{
    rack.reset();
    graph.clear();
}

void PlugRackProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    graph.setPlayConfigDetails (2, 2, sampleRate, samplesPerBlock);
    graph.prepareToPlay (sampleRate, samplesPerBlock);
    cascade.prepare (sampleRate);
    partMidi.ensureSize (8192);
    rack->forceMacroRefresh();
    setLatencySamples (graph.getLatencySamples());
}

void PlugRackProcessor::releaseResources()
{
    graph.releaseResources();
}

bool PlugRackProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    // the sidechain can be stereo, mono or not there at all
    if (l.inputBuses.size() > 1 && ! l.inputBuses[1].isDisabled() && l.inputBuses[1] != AudioChannelSet::stereo() && l.inputBuses[1] != AudioChannelSet::mono()) return false;
    return l.getMainOutputChannelSet() == AudioChannelSet::stereo()
        && l.getMainInputChannelSet() == AudioChannelSet::stereo();
}

void PlugRackProcessor::InnerPlayHead::start (AudioPlayHead* host, double sampleRate)
{
    block = host != nullptr ? host->getPosition() : Optional<PositionInfo>();
    rate = sampleRate;
    offset = 0;
}

Optional<AudioPlayHead::PositionInfo> PlugRackProcessor::InnerPlayHead::getPosition() const
{
    if (! block.hasValue() || offset == 0 || ! block->getIsPlaying()) return block;
    auto p = *block;
    const double perSample = p.getBpm().orFallback (120.0) / 60.0 / rate;
    int64 samples = offset;
    if (auto q = p.getPpqPosition())
    {
        // past the end of the loop: already back at its start
        if (auto l = p.getLoopPoints(); p.getIsLooping() && l && l->ppqEnd > l->ppqStart && *q < l->ppqEnd
                                        && *q + (double) offset * perSample >= l->ppqEnd - 0.5 * perSample)
            samples -= (int64) std::llround ((l->ppqEnd - l->ppqStart) / perSample);
        const double now = *q + (double) samples * perSample;
        p.setPpqPosition (now);
        if (auto bar = p.getPpqPositionOfLastBarStart())
        {
            double beats = 4.0;
            if (auto t = p.getTimeSignature(); t && t->numerator > 0 && t->denominator > 0) beats = 4.0 * t->numerator / t->denominator;
            p.setPpqPositionOfLastBarStart (*bar + std::floor ((now - *bar) / beats + 1.0e-9) * beats);
        }
    }
    if (auto t = p.getTimeInSamples()) p.setTimeInSamples (*t + samples);
    if (auto t = p.getTimeInSeconds()) p.setTimeInSeconds (*t + (double) samples / rate);
    return p;
}

void PlugRackProcessor::processBlock (AudioBuffer<float>& whole, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    for (int c = getTotalNumInputChannels(); c < whole.getNumChannels(); ++c)
        whole.clear (c, 0, whole.getNumSamples());

    // channels 1/2 are the track, 3/4 the sidechain
    const int sideCh = getBusCount (true) > 1 ? getChannelCountOfBus (true, 1) : 0;
    const float* sideL = sideCh > 0 && whole.getNumChannels() > 2 ? whole.getReadPointer (2) : nullptr;
    const float* sideR = sideL != nullptr && sideCh > 1 && whole.getNumChannels() > 3 ? whole.getReadPointer (3) : sideL;
    AudioBuffer<float> buffer (whole.getArrayOfWritePointers(), jmin (2, whole.getNumChannels()), whole.getNumSamples());
    auto feedSide = [&] (int from, int n)
    {
        auto& s = rack->side;
        s.l = sideL != nullptr ? sideL + from : nullptr;
        s.r = sideR != nullptr ? sideR + from : nullptr;
        s.n = n;
        ++s.serial;
    };

    float vals[Rack::numMacros];
    for (int i = 0; i < Rack::numMacros; ++i)
        vals[i] = macroRaw[(size_t) i]->load();

    innerHead.start (getPlayHead(), getSampleRate());
    double bpm = lastBpm.load();
    Rack::Transport tr;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm())
                bpm = *b;
            tr.playing = pos->getIsPlaying();
            if (auto q = pos->getPpqPosition()) tr.beat = *q;
            if (auto s = pos->getTimeSignature(); s && s->numerator > 0 && s->denominator > 0) tr.barBeats = 4.0 * s->numerator / s->denominator;
            if (auto q = pos->getPpqPositionOfLastBarStart()) tr.barStart = *q;
            else tr.barStart = std::floor (tr.beat / tr.barBeats) * tr.barBeats;
        }
    lastBpm.store (bpm);
    cascade.process (buffer.getNumSamples(), bpm, masterRaw->load(), rack->macrosForAudio(), vals);
    rack->applyMacros (vals);

    for (int c = 0; c < 2; ++c) WireProcessor::raise (ioPeak[(size_t) c], buffer.getMagnitude (c, 0, buffer.getNumSamples()));
    rack->quality.rendering = isNonRealtime();
    // in steps of 128 samples when a wire moves a VST3's knobs, so they move smoothly; otherwise all at once
    const int total = buffer.getNumSamples(), most = rack->movesPlugins ? 128 : UtilityProcessor::tickLen * UtilityProcessor::maxTicks;
    if (total <= most)
    {
        feedSide (0, total);
        rack->processControls (midi, buffer, total, getSampleRate(), bpm, tr);
        graph.processBlock (buffer, midi);   // the track's MIDI reaches hosted plugins through the graph
    }
    else
        for (int pos = 0; pos < total; pos += most)
        {
            const int n = jmin (most, total - pos);
            AudioBuffer<float> part (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), pos, n);
            feedSide (pos, n);
            innerHead.moveTo (pos);
            partMidi.clear();
            partMidi.addEvents (midi, pos, n, -pos);
            auto here = tr;
            here.beat += (double) pos / getSampleRate() * bpm / 60.0;
            rack->processControls (partMidi, part, n, getSampleRate(), bpm, here);
            graph.processBlock (part, partMidi);
        }
    for (int c = 0; c < 2; ++c) WireProcessor::raise (ioPeak[(size_t) (2 + c)], buffer.getMagnitude (c, 0, buffer.getNumSamples()));
    midi.clear();
}

void PlugRackProcessor::setMacroValue (int i, float v)
{
    if (auto* p = macroParam (i))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (jlimit (0.0f, 1.0f, v));
        p->endChangeGesture();
    }
}

//==============================================================================
void PlugRackProcessor::getStateInformation (MemoryBlock& dest)
{
    XmlElement root ("PLUGRACKSTATE");
    root.setAttribute ("editorW", editorWidth);
    root.setAttribute ("editorH", editorHeight);
    root.setAttribute ("qualityLive", rack->quality.live.load());
    root.setAttribute ("qualityRender", rack->quality.render.load());
    if (auto params = apvts.copyState().createXml())
        root.addChildElement (params.release());
    root.addChildElement (rack->toXml().release());
    copyXmlToBinary (root, dest);
}

void PlugRackProcessor::setStateInformation (const void* data, int size)
{
    std::shared_ptr<XmlElement> xml (getXmlFromBinary (data, size).release());
    if (xml == nullptr || ! xml->hasTagName ("PLUGRACKSTATE")) return;

    if (MessageManager::getInstance()->isThisTheMessageThread())
        restoreFromXml (*xml);
    else
    {
        WeakReference<PlugRackProcessor> weak (this);
        MessageManager::callAsync ([weak, xml] { if (weak != nullptr) weak->restoreFromXml (*xml); });
    }
}

void PlugRackProcessor::restoreFromXml (const XmlElement& xml)
{
    editorWidth  = xml.getIntAttribute ("editorW", editorWidth);
    editorHeight = xml.getIntAttribute ("editorH", editorHeight);
    rack->quality.live = jlimit (0, 3, xml.getIntAttribute ("qualityLive", 2));
    rack->quality.render = jlimit (0, 3, xml.getIntAttribute ("qualityRender", 3));
    if (auto* p = xml.getChildByName (apvts.state.getType()))
        apvts.replaceState (ValueTree::fromXml (*p));
    if (auto* r = xml.getChildByName ("PLUGRACK"))
        rack->fromXml (*r);
    rack->resetHistory();
    rack->forceMacroRefresh();
}

//==============================================================================
bool PlugRackProcessor::savePatch (const File& f)
{
    XmlElement root ("PLUGRACKPATCH");
    if (auto params = apvts.copyState().createXml())
        root.addChildElement (params.release());
    root.addChildElement (rack->toXml().release());
    return root.writeTo (f);
}

bool PlugRackProcessor::loadPatch (const File& f)
{
    auto xml = XmlDocument::parse (f);
    if (xml == nullptr || ! xml->hasTagName ("PLUGRACKPATCH")) return false;
    if (auto* r = xml->getChildByName ("PLUGRACK"))
        rack->fromXml (*r);
    if (auto* p = xml->getChildByName (apvts.state.getType()))
        for (int i = 0; i < Rack::numMacros; ++i)
        {
            const auto id = "macro" + String (i + 1);
            for (auto* c : p->getChildWithTagNameIterator ("PARAM"))
                if (c->getStringAttribute ("id") == id)
                    setMacroValue (i, (float) c->getDoubleAttribute ("value"));
        }
    if (auto* p = xml->getChildByName (apvts.state.getType()))
        for (auto* c : p->getChildWithTagNameIterator ("PARAM"))
            if (c->getStringAttribute ("id") == "master")
                if (auto* mp = masterParam()) { mp->beginChangeGesture(); mp->setValueNotifyingHost ((float) c->getDoubleAttribute ("value")); mp->endChangeGesture(); }
    rack->forceMacroRefresh();
    return true;
}

//==============================================================================
AudioProcessorEditor* PlugRackProcessor::createEditor() { return new PlugRackEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PlugRackProcessor(); }
