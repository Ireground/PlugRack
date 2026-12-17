#pragma once
#include "Rack.h"
#include "Cascade.h"

class PlugRackProcessor : public juce::AudioProcessor
{
public:
    PlugRackProcessor();
    ~PlugRackProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "PlugRack"; }
    bool acceptsMidi() const override { return true; }   // passed on to hosted plugins (SuperOsc)
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    double rate() const  { return getSampleRate() > 0 ? getSampleRate() : 48000.0; }
    int block() const    { return getBlockSize() > 0 ? getBlockSize() : 512; }

    juce::RangedAudioParameter* macroParam (int i) { return apvts.getParameter ("macro" + juce::String (i + 1)); }
    void setMacroValue (int i, float v);
    juce::RangedAudioParameter* masterParam() { return apvts.getParameter ("master"); }
    std::atomic<double> lastBpm { 120.0 };
    std::array<std::atomic<float>, 4> ioPeak {};      // Audio In left/right, Audio Out left/right, for the meters

    bool savePatch (const juce::File&);
    bool loadPatch (const juce::File&);

    juce::AudioProcessorValueTreeState apvts;
    juce::AudioPluginFormatManager formatManager;
    juce::AudioProcessorGraph graph;
    std::unique_ptr<Rack> rack;

    int editorWidth = 1180, editorHeight = 760;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void restoreFromXml (const juce::XmlElement&);
    std::array<std::atomic<float>*, Rack::numMacros> macroRaw {};
    std::atomic<float>* masterRaw = nullptr;
    Cascade cascade;
    juce::MidiBuffer partMidi;

    // Tells the plugins in the rack where the song is (play, loop, tempo, position), also when a
    // block is handed to them in small parts.
    struct InnerPlayHead : public juce::AudioPlayHead
    {
        void start (juce::AudioPlayHead* host, double sampleRate);
        void moveTo (int samplesIntoBlock) { offset = samplesIntoBlock; }
        juce::Optional<PositionInfo> getPosition() const override;
        juce::Optional<PositionInfo> block;
        double rate = 48000.0;
        int offset = 0;
    };
    InnerPlayHead innerHead;
    JUCE_DECLARE_WEAK_REFERENCEABLE (PlugRackProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlugRackProcessor)
};
