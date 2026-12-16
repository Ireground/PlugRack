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
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    formatManager.addFormat (new VST3PluginFormat());
    graph.setPlayConfigDetails (2, 2, 48000.0, 512);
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
    rack->forceMacroRefresh();
    setLatencySamples (graph.getLatencySamples());
}

void PlugRackProcessor::releaseResources()
{
    graph.releaseResources();
}

bool PlugRackProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == AudioChannelSet::stereo()
        && l.getMainInputChannelSet() == AudioChannelSet::stereo();
}

void PlugRackProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());

    float vals[Rack::numMacros];
    for (int i = 0; i < Rack::numMacros; ++i)
        vals[i] = macroRaw[(size_t) i]->load();

    double bpm = lastBpm.load();
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm())
                bpm = *b;
    lastBpm.store (bpm);
    cascade.process (buffer.getNumSamples(), bpm, masterRaw->load(), rack->macrosForAudio(), vals);
    rack->applyMacros (vals);

    for (int c = 0; c < 2; ++c) WireProcessor::raise (ioPeak[(size_t) c], buffer.getMagnitude (c, 0, buffer.getNumSamples()));
    graph.processBlock (buffer, midi);   // the track's MIDI reaches hosted plugins through the graph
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
