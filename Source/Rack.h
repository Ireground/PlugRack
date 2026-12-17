#pragma once
#include "ControlModules.h"

using NodeID = juce::AudioProcessorGraph::NodeID;

//==============================================================================
struct RackNode
{
    int uid = 0;
    NodeType type = NodeType::gain;
    juce::Point<float> pos;
    juce::String label;                  // user name (slots, renamed nodes)
    bool bypassed = false;
    bool soloed = false;

    NodeID gid;                          // realised graph node
    UtilityProcessor* util = nullptr;    // utilities and empty / missing plugin slots
    juce::AudioPluginInstance* plugin = nullptr;

    std::unique_ptr<juce::PluginDescription> desc;  // plugin that is (or should be) loaded
    juce::MemoryBlock missingState;                 // kept so a missing plugin's settings survive a save
    bool missing = false;

    const NodeSpec& spec() const { return NodeSpecs::get (type); }
    int numInputs() const  { return spec().inputs.size(); }
    int numOutputs() const { return spec().outputs.size(); }
    // Some boxes show only part of their pins: the Mixer's unused channels, the Multiband's 4th band
    bool portInUse (bool input, int port) const
    {
        if (type == NodeType::plugin && input && port == 1) return hasSidechain();
        if (util == nullptr) return true;
        if (type == NodeType::mixer && input)       return port < NodeSpecs::mixerChannels (util->norm[0].load());
        if (type == NodeType::multiband)
        {
            const int bands = NodeSpecs::bandCount (util->norm[0].load()), p = input ? port - 1 : port;      // 0 low, 1 low mid, 2 high mid, 3 high
            return p == 1 ? bands >= 3 : p == 2 ? bands == 4 : true;
        }
        return true;
    }
    juce::String portName (bool input, int port) const
    {
        if (type == NodeType::multiband && port == (input ? 2 : 1) && ! portInUse (input, port + 1)) return "Mid";
        return input ? spec().inputs[port] : spec().outputs[port];
    }
    int mainOutput() const { return type == NodeType::multiband ? 4 : 0; }      // used when a box is inserted or added already wired
    bool hasSidechain() const { return plugin != nullptr && plugin->getBusCount (true) > 1 && plugin->getChannelCountOfBus (true, 1) > 0; }
    bool isMono() const { return plugin != nullptr && (plugin->getMainBusNumInputChannels() == 1 || plugin->getTotalNumOutputChannels() == 1); }
    bool isPluginSlot() const { return type == NodeType::plugin; }
    bool isEmptySlot() const  { return type == NodeType::plugin && plugin == nullptr && ! missing; }

    juce::String title() const
    {
        if (type != NodeType::plugin) return label.isNotEmpty() ? label : spec().name;
        if (label.isNotEmpty()) return label;
        if (desc != nullptr) return desc->name;
        return "Empty Slot";
    }
    juce::String subtitle() const
    {
        if (type != NodeType::plugin) return {};
        if (missing && desc != nullptr) return "MISSING: " + desc->name;
        if (plugin != nullptr && label.isNotEmpty()) return desc != nullptr ? desc->name : juce::String();
        if (plugin != nullptr && desc != nullptr) return desc->manufacturerName;
        return "Click to load a plugin";
    }
};

struct RackWire
{
    int uid = 0, srcNode = 0, srcPort = 0, dstNode = 0, dstPort = 0;
    int outOrder = 0, inOrder = 0;       // which pin it sits on, at each end
    NodeID gid;
    WireProcessor* proc = nullptr;
    float gainDb() const  { return proc != nullptr ? proc->gainDb.load() : 0.0f; }
    int srcSide() const { return proc != nullptr ? proc->srcSide.load() : 0; }      // 0 both, 1 left, 2 right
    int dstSide() const { return proc != nullptr ? proc->dstSide.load() : 0; }
    float balance() const { return proc != nullptr ? proc->balance.load() : 0.0f; }
};

// A purple, yellow or orange wire: from a control module to a knob, to a parameter of a VST3, or to a control pin
struct ModWire
{
    enum Kind { knob = 0, plugin, pin };
    int uid = 0, srcNode = 0, srcPort = 0, dstNode = 0, kind = knob, index = 0, order = 0;
    std::shared_ptr<std::atomic<float>> depth;      // -1..1
    float amount() const { return depth != nullptr ? depth->load() : 0.0f; }
};

// A VST3 parameter with wires on it: the wires move it around the value the user chose
struct PluginMod
{
    int node = 0, param = 0;
    juce::AudioProcessorParameter* target = nullptr;
    juce::AudioProcessor* owner = nullptr;
    std::atomic<float> base { 0.0f }, now { 0.0f };
    float sent = -1.0f;
};

struct MacroTarget
{
    int nodeUid = 0;
    int param = 0;
    bool pluginParam = false;
    float lo = 0.0f, hi = 1.0f;
    // cached for the audio thread
    juce::AudioProcessorParameter* hostedParam = nullptr;
    UtilityProcessor* util = nullptr;
    std::shared_ptr<PluginMod> mod;
};

struct Macro
{
    juce::String name;
    std::vector<MacroTarget> targets;

    // cascade: follow the Master knob, later by a delay (tempo divisions or ms)
    std::atomic<bool> follow { false };
    std::atomic<int> riseMode { 0 }, fallMode { 0 };          // 0 = beats (synced), 1 = milliseconds
    std::atomic<float> riseVal { 0.0f }, fallVal { 0.0f };    // beats or ms, 0 = no delay
    std::atomic<float> startAt { 0.0f };                      // 0..0.95: wait until the delayed Master passes this
    std::atomic<float> effective { 0.0f };                    // value actually used (for the display)

    void resetCascade()
    {
        follow = false; riseMode = 0; fallMode = 0; riseVal = 0.0f; fallVal = 0.0f; startAt = 0.0f;
    }
};

class PlugRackProcessor;

//==============================================================================
class Rack : public juce::ChangeBroadcaster,
             private juce::AudioProcessorListener,
             private juce::Timer,
             private juce::AsyncUpdater
{
public:
    static constexpr int numMacros = 8;

    Rack (PlugRackProcessor&, juce::AudioProcessorGraph&, juce::AudioPluginFormatManager&);
    ~Rack() override;

    // ---- building (message thread) ----
    void clear();
    void makeDefault();
    void loadTemplate (int index);
    static juce::StringArray templateNames();

    int addUtility (NodeType, juce::Point<float> pos, const juce::String& label = {});
    int addEmptySlot (juce::Point<float> pos, const juce::String& label = {});
    int addPlugin (const juce::PluginDescription&, juce::Point<float> pos, juce::String& error);
    bool loadPluginIntoNode (int uid, const juce::PluginDescription&, juce::String& error, const juce::MemoryBlock* state = nullptr);
    void clearSlot (int uid);
    int duplicateNode (int uid);
    void removeNode (int uid);

    bool canConnect (int srcNode, int srcPort, int dstNode, int dstPort, bool allowParallel = false) const;
    int addWire (int srcNode, int srcPort, int dstNode, int dstPort, float gainDb = 0.0f, float balance = 0.0f, bool allowParallel = false);
    int connect (int srcNode, int srcPort, int dstNode, int dstPort, float gainDb = 0.0f, float balance = 0.0f, int srcSide = 0, int dstSide = 0);   // a second wire between the same pins makes a left / right pair
    bool lastConnectMadePair = false;
    void removeWire (int uid);
    void setWireGain (int uid, float db);
    void setWireBalance (int uid, float balance);
    void setWireSides (int uid, int srcSide, int dstSide);
    int splitWire (int uid);                            // one wire becomes a left-only and a right-only wire
    bool insertOnWire (int nodeUid, int wireUid);       // source -> box -> destination
    // ---- control wires ----
    bool canMod (int srcNode, int srcPort, int dstNode, int kind, int index, int ignoreWire = 0) const;      // ignoreWire: one that's being moved
    int addModWire (int srcNode, int srcPort, int dstNode, int kind, int index, float depth = 1.0f);
    void removeModWire (int uid);
    void removeModsFor (int nodeUid, bool pluginOnly);
    void setModDepth (int uid, float);
    const std::vector<ModWire>& getModWires() const { return mods; }
    const ModWire* findModWire (int uid) const { for (auto& w : mods) if (w.uid == uid) return &w; return nullptr; }
    NodeSpecs::SignalInfo signalOf (const ModWire&) const;
    PluginMod* pluginMod (int node, int param) const { for (auto& p : pluginMods) if (p->node == node && p->param == param) return p.get(); return nullptr; }
    std::vector<int> moddedPluginParams (int node) const;
    void setPluginBase (int node, int param, float v);
    void setOscType (int uid, NodeType);                // Saw, Triangle or Square: everything else stays as it is
    void tuneSteps (int seqUid);                        // a Sequencer in a scale: its purple wires on Semitones get the depth that lands on the notes
    SideFeed side;                                      // the sidechain input, for the Sidechain boxes
    struct Transport { bool playing = false; double beat = 0.0, barStart = 0.0, barBeats = 4.0; };
    int processControls (const juce::MidiBuffer&, const juce::AudioBuffer<float>& trackAudio, int samples, double rate, double bpm, const Transport&);      // audio thread
    std::atomic<bool> movesPlugins { false };         // then the audio is worked out in smaller steps
    UtilityProcessor::Quality quality;
    struct ModLearn { int node = 0, port = 0; } learningMod;       // waiting for a knob to be touched in a plugin
    std::atomic<bool> learning { false };
    void learnMod (ModLearn m) { learningMod = m; learning = m.node != 0; touchedProc = nullptr; }
    std::function<void (int wire)> onModLearned;

    std::vector<int> wiresOn (int node, bool input, int port) const;        // from top to bottom
    std::vector<int> modsOn (int node, int port) const;
    void orderWires (const std::vector<int>& ids, bool input);
    void orderMods (const std::vector<int>& ids);
    void placeWire (int uid, bool input, int position);
    void placeMod (int uid, int position);
    bool hasWires (int nodeUid) const;
    bool portHasWires (int nodeUid, bool input, int port) const;

    void setBypassed (int uid, bool);
    void setSoloed (int uid, bool);
    void setLabel (int uid, const juce::String&);
    void moveNode (int uid, juce::Point<float> pos);

    RackNode* findNode (int uid) const;
    RackWire* findWire (int uid);
    const std::vector<std::unique_ptr<RackNode>>& getNodes() const { return nodes; }
    const std::vector<RackWire>& getWires() const { return wires; }
    int anySolo() const;

    // ---- macros ----
    Macro& macro (int i) { return macros[(size_t) i]; }
    std::array<Macro, numMacros>& macrosForAudio() { return macros; }
    void reverseFall (double bpm);
    void fallTogether();
    void addMacroTarget (int macroIndex, int nodeUid, int param, bool pluginParam);
    void removeMacroTarget (int macroIndex, int targetIndex);
    void setMacroTargetRange (int macroIndex, int targetIndex, float lo, float hi);
    void clearMacro (int macroIndex);
    juce::String describeTarget (const MacroTarget&) const;
    float currentTargetValue (const MacroTarget&) const;
    std::atomic<int> learningMacro { -1 };
    void applyMacros (const float* values);     // audio thread
    void forceMacroRefresh() { forceRefresh = true; }

    // ---- undo: the board (boxes, wires, knobs on boxes, macro assignments). Knobs inside plugin windows aren't recorded,
    // but a plugin that was removed comes back with its settings. ----
    void captureHistory();
    void resetHistory();
    bool canUndo() const { return historyPos > 0; }
    bool canRedo() const { return historyPos + 1 < (int) history.size(); }
    bool undo();
    bool redo();

    // ---- state ----
    std::unique_ptr<juce::XmlElement> toXml() const;
    void fromXml (const juce::XmlElement&);

    std::function<void (int nodeUid)> onPluginGoing;   // editor closes the plugin's window
    std::function<void (int macro)> onLearned;

    juce::Point<float> viewOffset { 0.0f, 0.0f };
    float viewZoom = 1.0f;

private:
    void sync();
    void notify() { sendChangeMessage(); }
    bool outPins (const RackNode&, int port, NodeID&, int& a, int& b) const;
    bool inPins (const RackNode&, int port, NodeID&, int& a, int& b) const;
    void detachPlugin (RackNode&);
    void realiseAsThru (RackNode&);
    std::unique_ptr<juce::AudioPluginInstance> createInstance (const juce::PluginDescription&, juce::String& error);
    void removeTargetsFor (int nodeUid, bool pluginOnly);
    void refreshTargetCache();
    bool reaches (int fromNode, int toNode) const;

    void audioProcessorParameterChanged (juce::AudioProcessor*, int index, float) override;
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override;
    void timerCallback() override;
    void handleAsyncUpdate() override;

    struct Snapshot
    {
        struct Node
        {
            int uid = 0; NodeType type = NodeType::gain; juce::Point<float> pos; juce::String label;
            bool bypassed = false, soloed = false, missing = false;
            std::vector<float> params;
            std::shared_ptr<juce::PluginDescription> desc;
            juce::String pluginId;
        };
        struct Mod { int uid = 0, src = 0, sp = 0, dst = 0, kind = 0, index = 0; float depth = 0, base = -1; int order = 0; };
        struct Wire { int uid = 0, src = 0, sp = 0, dst = 0, dp = 0; float gain = 0, balance = 0; int ss = 0, ds = 0, oo = 0, io = 0; };
        struct MacroState { juce::String name; std::vector<MacroTarget> targets; bool follow = false; int riseMode = 0, fallMode = 0; float riseVal = 0, fallVal = 0, startAt = 0; };
        std::vector<Node> nodes;
        std::vector<Wire> wires;
        std::vector<Mod> mods;
        std::vector<MacroState> macros;
        juce::String key;            // everything above as text: equal keys = nothing changed
    };
    Snapshot takeSnapshot() const;
    void applySnapshot (const Snapshot&);
    void stashPlugin (const RackNode&);
    std::vector<Snapshot> history;
    int historyPos = -1;
    std::map<std::pair<int, juce::String>, juce::MemoryBlock> stash;      // settings of plugins that were removed
    bool stashing = true;

    PlugRackProcessor& proc;
    juce::AudioProcessorGraph& graph;
    juce::AudioPluginFormatManager& formats;
    NodeID inputId, outputId, midiInId;

    std::vector<std::unique_ptr<RackNode>> nodes;
    std::vector<RackWire> wires;
    std::vector<ModWire> mods;
    std::vector<std::shared_ptr<PluginMod>> pluginMods;
    int nextUid = 1;

    // What the audio thread works from. Rebuilt on the message thread whenever a module or a control wire changes.
    struct Plan
    {
        struct Feed { UtilityProcessor* src; int port; Signal signal; std::shared_ptr<std::atomic<float>> depth; };
        struct Input { int index; std::vector<Feed> feeds; };
        struct Step { UtilityProcessor* util; bool source, bypassed; std::vector<Input> knobs, pins; };
        struct Plug { std::shared_ptr<PluginMod> mod; std::vector<Feed> feeds; };
        std::vector<Step> steps;             // control modules first, in the order they depend on each other
        std::vector<Plug> plugs;
        std::vector<SoundProcessor*> sounds;
    };
    std::unique_ptr<Plan> plan;
    juce::SpinLock planLock;
    void rebuildPlan();
    void cleanPluginMods();
    UtilityProcessor::NoteTicks noteTicks;
    std::vector<int> heldKeys;
    std::array<float, 128> keyVel {};
    float lastPitch = 60.0f, lastVel = 0.0f;

    std::array<Macro, numMacros> macros;
    juce::SpinLock macroLock;
    std::array<float, numMacros> lastApplied {};
    std::atomic<bool> forceRefresh { true };

    std::atomic<juce::AudioProcessor*> touchedProc { nullptr };
    std::atomic<int> touchedIndex { -1 };
    std::atomic<bool> latencyDirty { false };
};
