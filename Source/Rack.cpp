#include "Rack.h"
#include "PluginProcessor.h"
#include "Cascade.h"

using namespace juce;
using Graph = AudioProcessorGraph;
using IO = AudioProcessorGraph::AudioGraphIOProcessor;
using UK = AudioProcessorGraph::UpdateKind;

Rack::Rack (PlugRackProcessor& p, AudioProcessorGraph& g, AudioPluginFormatManager& f)
    : proc (p), graph (g), formats (f)
{
    inputId  = graph.addNode (std::make_unique<IO> (IO::audioInputNode))->nodeID;
    outputId = graph.addNode (std::make_unique<IO> (IO::audioOutputNode))->nodeID;
    midiInId = graph.addNode (std::make_unique<IO> (IO::midiInputNode))->nodeID;
    for (int i = 0; i < numMacros; ++i)
        macros[(size_t) i].name = "Macro " + String (i + 1);
    makeDefault();
    startTimerHz (8);
}

Rack::~Rack()
{
    stopTimer();
    cancelPendingUpdate();
    onPluginGoing = nullptr;
    for (auto& n : nodes)
        if (n->plugin != nullptr)
            n->plugin->removeListener (this);
}

//==============================================================================
RackNode* Rack::findNode (int uid) const
{
    for (auto& n : nodes)
        if (n->uid == uid)
            return n.get();
    return nullptr;
}

RackWire* Rack::findWire (int uid)
{
    for (auto& w : wires)
        if (w.uid == uid)
            return &w;
    return nullptr;
}

int Rack::anySolo() const
{
    for (auto& n : nodes)
        if (n->soloed)
            return n->uid;
    return 0;
}

//==============================================================================
void Rack::clear()
{
    {
        const SpinLock::ScopedLockType sl (macroLock);
        for (auto& m : macros)
            m.targets.clear();
    }
    for (auto& w : wires)
        graph.removeNode (w.gid, UK::none);
    wires.clear();

    for (auto& n : nodes)
    {
        if (n->plugin != nullptr)
        {
            if (onPluginGoing) onPluginGoing (n->uid);
            stashPlugin (*n);
            n->plugin->removeListener (this);
        }
        if (n->type != NodeType::audioIn && n->type != NodeType::audioOut)
            graph.removeNode (n->gid, UK::none);
    }
    nodes.clear();
    graph.rebuild();
    for (int i = 0; i < numMacros; ++i)
    {
        macros[(size_t) i].name = "Macro " + String (i + 1);
        macros[(size_t) i].resetCascade();
    }
    viewOffset = {};
    viewZoom = 1.0f;
    // nextUid keeps counting, so undo never confuses an old box with a new one
    notify();
}

void Rack::makeDefault()
{
    clear();
    const int in  = addUtility (NodeType::audioIn,  { 60.0f, 220.0f });
    const int out = addUtility (NodeType::audioOut, { 640.0f, 220.0f });
    addWire (in, 0, out, 0);
}

StringArray Rack::templateNames()
{
    return { "Empty (In to Out)",
             "Split echoes L/R (delay + separate left and right FX + dry)",
             "Echoes only + dry (one FX chain on the echoes)",
             "Two parallel chains + dry",
             "Mid/Side processing",
             "Transition: Noise + SuperOsc layers into MultiFilter, cascaded by the Master",
             "Multiband: separate FX for lows, mids and highs, into a Mixer" };
}

void Rack::loadTemplate (int index)
{
    makeDefault();
    if (index <= 0) return;

    auto* inN  = nodes[0].get();
    auto* outN = nodes[1].get();
    const int in = inN->uid, out = outN->uid;
    // remove the straight In -> Out wire
    while (! wires.empty()) removeWire (wires.front().uid);

    if (index == 1)
    {
        inN->pos = { 40, 260 };  outN->pos = { 1020, 260 };
        const int delay = addEmptySlot ({ 220, 320 }, "Delay (100% wet)");
        const int left  = addEmptySlot ({ 620, 220 }, "Left FX");
        const int right = addEmptySlot ({ 620, 420 }, "Right FX");
        const int dry   = addUtility (NodeType::gain, { 640, 60 }, "Dry");
        addWire (in, 0, delay, 0);
        addWire (delay, 0, left, 0, 0.0f, -1.0f);      // only the left channel goes this way...
        addWire (delay, 0, right, 0, 0.0f, 1.0f);      // ...and only the right one this way
        addWire (left, 0, out, 0, 0.0f, -1.0f);
        addWire (right, 0, out, 0, 0.0f, 1.0f);
        addWire (in, 0, dry, 0);
        addWire (dry, 0, out, 0);
    }
    else if (index == 2)
    {
        inN->pos = { 40, 240 };  outN->pos = { 800, 240 };
        const int delay = addEmptySlot ({ 220, 300 }, "Delay (100% wet)");
        const int fx    = addEmptySlot ({ 500, 300 }, "Echo FX");
        const int dry   = addUtility (NodeType::gain, { 530, 100 }, "Dry");
        addWire (in, 0, delay, 0);
        addWire (delay, 0, fx, 0);
        addWire (fx, 0, out, 0);
        addWire (in, 0, dry, 0);
        addWire (dry, 0, out, 0);
    }
    else if (index == 3)
    {
        inN->pos = { 40, 240 };  outN->pos = { 800, 240 };
        const int a1 = addEmptySlot ({ 220, 160 }, "Chain A 1");
        const int a2 = addEmptySlot ({ 500, 160 }, "Chain A 2");
        const int b1 = addEmptySlot ({ 220, 340 }, "Chain B 1");
        const int b2 = addEmptySlot ({ 500, 340 }, "Chain B 2");
        const int dry = addUtility (NodeType::gain, { 530, 0 }, "Dry");
        addWire (in, 0, a1, 0); addWire (a1, 0, a2, 0); addWire (a2, 0, out, 0);
        addWire (in, 0, b1, 0); addWire (b1, 0, b2, 0); addWire (b2, 0, out, 0);
        addWire (in, 0, dry, 0); addWire (dry, 0, out, 0);
    }
    else if (index == 4)
    {
        inN->pos = { 40, 240 };  outN->pos = { 960, 240 };
        const int split = addUtility (NodeType::splitMS, { 220, 240 });
        const int mid   = addEmptySlot ({ 440, 150 }, "Mid FX");
        const int side  = addEmptySlot ({ 440, 330 }, "Side FX");
        const int join  = addUtility (NodeType::joinMS, { 720, 240 });
        addWire (in, 0, split, 0);
        addWire (split, 0, mid, 0);  addWire (split, 1, side, 0);
        addWire (mid, 0, join, 0);   addWire (side, 0, join, 1);
        addWire (join, 0, out, 0);
    }
    else if (index == 5)
    {
        inN->pos = { 40, 120 };  outN->pos = { 980, 200 };
        const char* names[] = { "Noise", "SuperOsc", "Noise 2", "SuperOsc 2" };
        const int filter = addEmptySlot ({ 620, 260 }, "MultiFilter");
        for (int k = 0; k < 4; ++k)
        {
            const int slot = addEmptySlot ({ 280, 200.0f + 90.0f * (float) k }, names[k]);
            addWire (slot, 0, filter, 0);
        }
        addWire (filter, 0, out, 0);
        addWire (in, 0, out, 0);   // the track itself (dry)
        for (int k = 0; k < 4; ++k)
        {
            auto& m = macros[(size_t) k];
            m.name = String (names[k]) + " level";
            m.follow = true;
            m.riseMode = 0; m.riseVal = (float) k;      // Off, 1/4, 1/2, 1/2D: one quarter note apart
            m.fallMode = 0; m.fallVal = 0.0f;           // all drop together
        }
    }
    else if (index == 6)
    {
        inN->pos = { 40, 240 };  outN->pos = { 1300, 240 };
        const int bands = addUtility (NodeType::multiband, { 240, 200 });
        const int mixer = addUtility (NodeType::mixer, { 900, 180 });
        const char* names[] = { "Low FX", "Mid FX", "High FX" };
        const int ports[] = { 0, 1, 3 };
        addWire (in, 0, bands, 0);
        for (int k = 0; k < 3; ++k)
        {
            const int slot = addEmptySlot ({ 624, 100.0f + 140.0f * (float) k }, names[k]);
            addWire (bands, ports[k], slot, 0);
            addWire (slot, 0, mixer, k);
        }
        addWire (mixer, 0, out, 0);
    }
    notify();
}

//==============================================================================
int Rack::addUtility (NodeType type, Point<float> pos, const String& label)
{
    auto n = std::make_unique<RackNode>();
    n->uid = nextUid++;
    n->type = type;
    n->pos = pos;
    n->label = label;

    if (type == NodeType::audioIn || type == NodeType::audioOut)
    {
        for (auto& e : nodes)
            if (e->type == type)
                return e->uid;   // only one of each
        n->gid = type == NodeType::audioIn ? inputId : outputId;
    }
    else
    {
        auto u = std::make_unique<UtilityProcessor> (type);
        n->util = u.get();
        n->gid = graph.addNode (std::move (u))->nodeID;
    }
    const int uid = n->uid;
    nodes.push_back (std::move (n));
    notify();
    return uid;
}

int Rack::addEmptySlot (Point<float> pos, const String& label)
{
    auto n = std::make_unique<RackNode>();
    n->uid = nextUid++;
    n->type = NodeType::plugin;
    n->pos = pos;
    n->label = label;
    realiseAsThru (*n);
    const int uid = n->uid;
    nodes.push_back (std::move (n));
    notify();
    return uid;
}

void Rack::realiseAsThru (RackNode& n)
{
    auto u = std::make_unique<UtilityProcessor> (NodeType::plugin);
    n.util = u.get();
    n.plugin = nullptr;
    auto node = graph.addNode (std::move (u));
    n.gid = node->nodeID;
    node->setBypassed (false);
}

int Rack::addPlugin (const PluginDescription& d, Point<float> pos, String& error)
{
    const int uid = addEmptySlot (pos);
    if (! loadPluginIntoNode (uid, d, error))
    {
        removeNode (uid);
        return 0;
    }
    return uid;
}

std::unique_ptr<AudioPluginInstance> Rack::createInstance (const PluginDescription& d, String& error)
{
    auto inst = formats.createPluginInstance (d, proc.rate(), proc.block(), error);
    if (inst == nullptr)
    {
        if (error.isEmpty()) error = "Could not open " + d.name;
        return nullptr;
    }

    // Ask for stereo in / stereo out on the main buses and switch off any extra buses.
    auto tryLayout = [&] (const AudioChannelSet& in, const AudioChannelSet& out, bool disableOthers)
    {
        auto l = inst->getBusesLayout();
        for (int i = 0; i < l.inputBuses.size(); ++i)
            if (i == 0) l.inputBuses.getReference (i) = in;
            else if (disableOthers) l.inputBuses.getReference (i) = AudioChannelSet::disabled();
        for (int i = 0; i < l.outputBuses.size(); ++i)
            if (i == 0) l.outputBuses.getReference (i) = out;
            else if (disableOthers) l.outputBuses.getReference (i) = AudioChannelSet::disabled();
        return inst->setBusesLayout (l);
    };

    const auto st = AudioChannelSet::stereo(), mo = AudioChannelSet::mono();
    if (! tryLayout (st, st, true) && ! tryLayout (st, st, false)
        && ! tryLayout (mo, st, true) && ! tryLayout (mo, st, false))
        tryLayout (mo, mo, false);

    return inst;
}

bool Rack::loadPluginIntoNode (int uid, const PluginDescription& d, String& error, const MemoryBlock* state)
{
    auto* n = findNode (uid);
    if (n == nullptr || n->type != NodeType::plugin) return false;

    auto inst = createInstance (d, error);
    if (inst == nullptr) return false;
    if (state != nullptr && state->getSize() > 0)
        inst->setStateInformation (state->getData(), (int) state->getSize());

    detachPlugin (*n);
    n->desc = std::make_unique<PluginDescription> (d);
    n->missing = false;
    n->missingState.reset();
    n->plugin = inst.get();
    n->plugin->addListener (this);
    auto node = graph.addNode (std::move (inst));
    n->gid = node->nodeID;
    node->setBypassed (n->bypassed);
    sync();
    notify();
    return true;
}

void Rack::detachPlugin (RackNode& n)
{
    if (n.plugin != nullptr)
    {
        if (onPluginGoing) onPluginGoing (n.uid);
        stashPlugin (n);
        n.plugin->removeListener (this);
        removeTargetsFor (n.uid, true);
    }
    if (n.gid != NodeID{})
    {
        auto keep = graph.removeNode (n.gid, UK::sync);   // released here, on the message thread
        keep = nullptr;
    }
    n.plugin = nullptr;
    n.util = nullptr;
    n.gid = {};
}

void Rack::clearSlot (int uid)
{
    auto* n = findNode (uid);
    if (n == nullptr || n->type != NodeType::plugin) return;
    detachPlugin (*n);
    n->desc.reset();
    n->missing = false;
    n->missingState.reset();
    realiseAsThru (*n);
    sync();
    notify();
}

int Rack::duplicateNode (int uid)
{
    auto* n = findNode (uid);
    if (n == nullptr || n->type == NodeType::audioIn || n->type == NodeType::audioOut) return 0;
    const auto pos = n->pos + Point<float> (30.0f, 40.0f);

    if (n->type != NodeType::plugin)
    {
        const int nu = addUtility (n->type, pos, n->label);
        if (auto* c = findNode (nu))
            for (int i = 0; i < UtilityProcessor::maxParams; ++i)
                c->util->norm[(size_t) i].store (n->util->norm[(size_t) i].load());
        return nu;
    }

    const int nu = addEmptySlot (pos, n->label);
    if (n->plugin != nullptr && n->desc != nullptr)
    {
        MemoryBlock mb;
        n->plugin->getStateInformation (mb);
        String err;
        loadPluginIntoNode (nu, *n->desc, err, &mb);
    }
    return nu;
}

void Rack::removeNode (int uid)
{
    auto* n = findNode (uid);
    if (n == nullptr || n->type == NodeType::audioIn || n->type == NodeType::audioOut) return;

    for (int i = (int) wires.size(); --i >= 0;)
        if (wires[(size_t) i].srcNode == uid || wires[(size_t) i].dstNode == uid)
            removeWire (wires[(size_t) i].uid);

    removeTargetsFor (uid, false);
    detachPlugin (*n);
    nodes.erase (std::remove_if (nodes.begin(), nodes.end(), [uid] (auto& x) { return x->uid == uid; }), nodes.end());
    sync();
    notify();
}

//==============================================================================
bool Rack::reaches (int fromNode, int toNode) const
{
    if (fromNode == toNode) return true;
    std::vector<int> stack { fromNode }, seen;
    while (! stack.empty())
    {
        const int cur = stack.back(); stack.pop_back();
        if (cur == toNode) return true;
        if (std::find (seen.begin(), seen.end(), cur) != seen.end()) continue;
        seen.push_back (cur);
        for (auto& w : wires)
            if (w.srcNode == cur)
                stack.push_back (w.dstNode);
    }
    return false;
}

bool Rack::canConnect (int srcNode, int srcPort, int dstNode, int dstPort, bool allowParallel) const
{
    auto* s = findNode (srcNode);
    auto* d = findNode (dstNode);
    if (s == nullptr || d == nullptr || srcNode == dstNode) return false;
    if (srcPort < 0 || srcPort >= s->numOutputs() || dstPort < 0 || dstPort >= d->numInputs()) return false;
    if (! allowParallel)
      for (auto& w : wires)
        if (w.srcNode == srcNode && w.srcPort == srcPort && w.dstNode == dstNode && w.dstPort == dstPort)
            return false;
    return ! reaches (dstNode, srcNode);   // no feedback loops
}

int Rack::addWire (int srcNode, int srcPort, int dstNode, int dstPort, float gainDb, float balance, bool allowParallel)
{
    if (! canConnect (srcNode, srcPort, dstNode, dstPort, allowParallel)) return 0;
    RackWire w;
    w.uid = nextUid++;
    w.srcNode = srcNode; w.srcPort = srcPort; w.dstNode = dstNode; w.dstPort = dstPort;
    auto p = std::make_unique<WireProcessor>();
    p->gainDb.store (gainDb);
    p->balance.store (jlimit (-1.0f, 1.0f, balance));
    w.proc = p.get();
    w.gid = graph.addNode (std::move (p), std::nullopt, UK::none)->nodeID;
    wires.push_back (w);
    sync();
    notify();
    return w.uid;
}

void Rack::removeWire (int uid)
{
    for (auto it = wires.begin(); it != wires.end(); ++it)
        if (it->uid == uid)
        {
            auto keep = graph.removeNode (it->gid, UK::sync);
            keep = nullptr;
            wires.erase (it);
            sync();
            notify();
            return;
        }
}

void Rack::setWireGain (int uid, float db)
{
    if (auto* w = findWire (uid))
        if (w->proc != nullptr)
            w->proc->gainDb.store (jlimit (-60.0f, 12.0f, db));
}

void Rack::setWireBalance (int uid, float b)
{
    if (auto* w = findWire (uid))
        if (w->proc != nullptr)
            w->proc->balance.store (jlimit (-1.0f, 1.0f, b));
}

int Rack::splitWire (int uid)
{
    auto* w = findWire (uid);
    if (w == nullptr) return 0;
    const RackWire c = *w;
    if (c.srcSide() != 0 || c.dstSide() != 0) return 0;      // already one-sided
    const float db = c.gainDb();
    setWireBalance (uid, -1.0f);
    return addWire (c.srcNode, c.srcPort, c.dstNode, c.dstPort, db, 1.0f, true);
}

int Rack::connect (int src, int sp, int dst, int dp, float db, float bal, int ss, int ds)
{
    lastConnectMadePair = false;
    RackWire* same = nullptr;
    int count = 0;
    for (auto& w : wires)
        if (w.srcNode == src && w.srcPort == sp && w.dstNode == dst && w.dstPort == dp && w.srcSide() == ss && w.dstSide() == ds) { ++count; same = &w; }
    if (count == 0)
    {
        const int made = addWire (src, sp, dst, dp, db, bal, true);
        if (made != 0) setWireSides (made, ss, ds);
        return made;
    }
    if (count > 1 || ss != 0 || ds != 0 || ! canConnect (src, sp, dst, dp, true)) return 0;

    // the same two pins again: one wire takes the left channel, the other one the right
    const float b = same->balance();
    if (std::abs (b) < 0.005f) setWireBalance (same->uid, -1.0f);
    const int made = addWire (src, sp, dst, dp, db, b > 0.005f ? -1.0f : 1.0f, true);
    lastConnectMadePair = made != 0;
    return made;
}

void Rack::setWireSides (int uid, int ss, int ds)
{
    if (auto* w = findWire (uid))
        if (w->proc != nullptr)
        {
            w->proc->srcSide = jlimit (0, 2, ss);
            w->proc->dstSide = jlimit (0, 2, ds);
        }
}

bool Rack::hasWires (int nodeUid) const
{
    for (auto& w : wires) if (w.srcNode == nodeUid || w.dstNode == nodeUid) return true;
    return false;
}

bool Rack::portHasWires (int nodeUid, bool input, int port) const
{
    for (auto& w : wires)
        if (input ? (w.dstNode == nodeUid && w.dstPort == port) : (w.srcNode == nodeUid && w.srcPort == port)) return true;
    return false;
}

bool Rack::insertOnWire (int nodeUid, int wireUid)
{
    auto* n = findNode (nodeUid);
    auto* w = findWire (wireUid);
    if (n == nullptr || w == nullptr || n->numInputs() == 0 || n->numOutputs() == 0 || hasWires (nodeUid)) return false;
    const RackWire c = *w;
    const float db = c.gainDb(), bal = c.balance();
    const int ss = c.srcSide(), ds = c.dstSide();
    removeWire (wireUid);
    setWireSides (addWire (c.srcNode, c.srcPort, nodeUid, 0, db, bal, true), ss, 0);
    // a one-sided wire stays one-sided after the box too, so left and right never mix
    setWireSides (addWire (nodeUid, findNode (nodeUid)->mainOutput(), c.dstNode, c.dstPort, 0.0f, std::abs (bal) > 0.995f ? bal : 0.0f, true), 0, ds);
    return true;
}

void Rack::setBypassed (int uid, bool b)
{
    if (auto* n = findNode (uid))
    {
        n->bypassed = b;
        if (auto g = graph.getNodeForId (n->gid))
            if (n->type != NodeType::audioIn && n->type != NodeType::audioOut)
                g->setBypassed (b);
        notify();
    }
}

void Rack::setSoloed (int uid, bool s)
{
    for (auto& n : nodes)
        n->soloed = (n->uid == uid) && s;
    sync();
    notify();
}

void Rack::setLabel (int uid, const String& l)
{
    if (auto* n = findNode (uid)) { n->label = l.trim(); notify(); }
}

void Rack::moveNode (int uid, Point<float> pos)
{
    if (auto* n = findNode (uid)) n->pos = pos;
}

//==============================================================================
bool Rack::outPins (const RackNode& n, int port, NodeID& id, int& a, int& b) const
{
    id = n.gid;
    if (n.type == NodeType::audioIn) { a = 0; b = 1; return port == 0; }
    if (n.plugin != nullptr)
    {
        const int ch = n.plugin->getTotalNumOutputChannels();
        if (ch <= 0) return false;
        a = 0; b = ch > 1 ? 1 : 0;
        return true;
    }
    if (n.util == nullptr) return false;
    a = port * 2; b = port * 2 + 1;
    return true;
}

bool Rack::inPins (const RackNode& n, int port, NodeID& id, int& a, int& b) const
{
    id = n.gid;
    if (n.type == NodeType::audioOut) { a = 0; b = 1; return port == 0; }
    if (n.plugin != nullptr)
    {
        const int ch = n.plugin->getTotalNumInputChannels();
        if (ch <= 0) return false;
        a = 0; b = ch > 1 ? 1 : 0;
        return true;
    }
    if (n.util == nullptr) return false;
    a = port * 2; b = port * 2 + 1;
    return true;
}

void Rack::sync()
{
    std::set<Graph::Connection> want;
    auto add = [&] (NodeID s, int sc, NodeID d, int dc) { want.insert ({ { s, sc }, { d, dc } }); };

    const int soloUid = anySolo();

    for (auto& w : wires)
    {
        auto* s = findNode (w.srcNode);
        auto* d = findNode (w.dstNode);
        if (s == nullptr || d == nullptr) continue;
        if (soloUid != 0 && d->type == NodeType::audioOut) continue;

        NodeID sid, did; int sa, sb, da, db;
        if (! outPins (*s, w.srcPort, sid, sa, sb) || ! inPins (*d, w.dstPort, did, da, db)) continue;
        add (sid, sa, w.gid, 0);
        add (sid, sb, w.gid, 1);
        add (w.gid, 0, did, da);
        add (w.gid, 1, did, db);
    }

    if (soloUid != 0)
        if (auto* s = findNode (soloUid))
            for (int p = 0; p < s->numOutputs(); ++p)
            {
                if (s->type == NodeType::multiband && p != s->mainOutput()) continue;     // Mix already holds every band
                NodeID sid; int sa, sb;
                if (outPins (*s, p, sid, sa, sb))
                {
                    add (sid, sa, outputId, 0);
                    add (sid, sb, outputId, 1);
                }
            }

    // the track's MIDI goes to every hosted plugin that takes MIDI (e.g. SuperOsc)
    for (auto& n : nodes)
        if (n->plugin != nullptr && n->plugin->acceptsMidi())
            add (midiInId, Graph::midiChannelIndex, n->gid, Graph::midiChannelIndex);

    for (auto& c : graph.getConnections())
        if (want.find (c) == want.end())
            graph.removeConnection (c, UK::none);

    for (auto& c : want)
        if (! graph.isConnected (c))
            graph.addConnection (c, UK::none);

    graph.rebuild();
}

//==============================================================================
void Rack::removeTargetsFor (int nodeUid, bool pluginOnly)
{
    const SpinLock::ScopedLockType sl (macroLock);
    for (auto& m : macros)
        m.targets.erase (std::remove_if (m.targets.begin(), m.targets.end(),
                                         [&] (const MacroTarget& t) { return t.nodeUid == nodeUid && (t.pluginParam || ! pluginOnly); }),
                         m.targets.end());
}

void Rack::refreshTargetCache()
{
    const SpinLock::ScopedLockType sl (macroLock);
    for (auto& m : macros)
    {
        for (auto& t : m.targets)
        {
            t.hostedParam = nullptr;
            t.util = nullptr;
            if (auto* n = findNode (t.nodeUid))
            {
                if (t.pluginParam && n->plugin != nullptr)
                {
                    auto& ps = n->plugin->getParameters();
                    if (isPositiveAndBelow (t.param, ps.size())) t.hostedParam = ps[t.param];
                }
                else if (! t.pluginParam && n->util != nullptr && n->type != NodeType::plugin)
                    t.util = n->util;
            }
        }
        m.targets.erase (std::remove_if (m.targets.begin(), m.targets.end(),
                                         [] (const MacroTarget& t) { return t.hostedParam == nullptr && t.util == nullptr; }),
                         m.targets.end());
    }
    forceRefresh = true;
}

void Rack::addMacroTarget (int mi, int nodeUid, int param, bool pluginParam)
{
    if (! isPositiveAndBelow (mi, numMacros)) return;
    {
        const SpinLock::ScopedLockType sl (macroLock);
        auto& m = macros[(size_t) mi];
        for (auto& t : m.targets)
            if (t.nodeUid == nodeUid && t.param == param && t.pluginParam == pluginParam)
                return;
        MacroTarget t;
        t.nodeUid = nodeUid; t.param = param; t.pluginParam = pluginParam;
        m.targets.push_back (t);
    }
    refreshTargetCache();

    // First target: move the macro to where the parameter already is, so nothing jumps.
    auto& m = macros[(size_t) mi];
    if (m.targets.size() == 1)
        proc.setMacroValue (mi, currentTargetValue (m.targets.front()));
    notify();
}

void Rack::removeMacroTarget (int mi, int ti)
{
    {
        const SpinLock::ScopedLockType sl (macroLock);
        auto& t = macros[(size_t) mi].targets;
        if (isPositiveAndBelow (ti, (int) t.size()))
            t.erase (t.begin() + ti);
    }
    notify();
}

void Rack::setMacroTargetRange (int mi, int ti, float lo, float hi)
{
    {
        const SpinLock::ScopedLockType sl (macroLock);
        auto& t = macros[(size_t) mi].targets;
        if (isPositiveAndBelow (ti, (int) t.size()))
        {
            t[(size_t) ti].lo = jlimit (0.0f, 1.0f, lo);
            t[(size_t) ti].hi = jlimit (0.0f, 1.0f, hi);
        }
    }
    forceRefresh = true;
    notify();
}

void Rack::reverseFall (double bpm)
{
    // whatever came in last leaves first: fall = (longest rise) - (own rise)
    bool allSynced = true;
    double maxMs = 0.0, maxBeats = 0.0;
    for (auto& m : macros)
        if (m.follow.load())
        {
            if (m.riseMode.load() == 1 && m.riseVal.load() > 0.0f) allSynced = false;
            maxMs = jmax (maxMs, Cascade::delayMs (m.riseMode.load(), m.riseVal.load(), bpm));
            if (m.riseMode.load() == 0) maxBeats = jmax (maxBeats, (double) m.riseVal.load());
        }
    for (auto& m : macros)
        if (m.follow.load())
        {
            if (allSynced) { m.fallMode = 0; m.fallVal = (float) (maxBeats - m.riseVal.load()); }
            else { m.fallMode = 1; m.fallVal = (float) (maxMs - Cascade::delayMs (m.riseMode.load(), m.riseVal.load(), bpm)); }
        }
    notify();
}

void Rack::fallTogether()
{
    for (auto& m : macros) { m.fallMode = 0; m.fallVal = 0.0f; }
    notify();
}

void Rack::clearMacro (int mi)
{
    {
        const SpinLock::ScopedLockType sl (macroLock);
        macros[(size_t) mi].targets.clear();
    }
    notify();
}

float Rack::currentTargetValue (const MacroTarget& t) const
{
    if (t.hostedParam != nullptr) return t.hostedParam->getValue();
    if (t.util != nullptr) return t.util->norm[(size_t) t.param].load();
    return 0.0f;
}

String Rack::describeTarget (const MacroTarget& t) const
{
    auto* n = findNode (t.nodeUid);
    if (n == nullptr) return "?";
    String pname;
    if (t.pluginParam && t.hostedParam != nullptr) pname = t.hostedParam->getName (40);
    else if (! t.pluginParam && isPositiveAndBelow (t.param, (int) n->spec().params.size())) pname = n->spec().params[(size_t) t.param].name;
    return n->title() + " > " + pname;
}

void Rack::applyMacros (const float* values)
{
    const SpinLock::ScopedTryLockType sl (macroLock);
    if (! sl.isLocked()) return;
    const bool force = forceRefresh.exchange (false);
    for (int i = 0; i < numMacros; ++i)
    {
        const float v = values[i];
        if (! force && v == lastApplied[(size_t) i]) continue;
        lastApplied[(size_t) i] = v;
        for (auto& t : macros[(size_t) i].targets)
        {
            const float x = t.lo + (t.hi - t.lo) * v;
            if (t.hostedParam != nullptr)
            {
                if (std::abs (t.hostedParam->getValue() - x) > 1.0e-6f)
                    t.hostedParam->setValue (x);
            }
            else if (t.util != nullptr)
                t.util->norm[(size_t) t.param].store (x);
        }
    }
}

//==============================================================================
void Rack::audioProcessorParameterChanged (AudioProcessor* p, int index, float)
{
    if (learningMacro.load() >= 0)
    {
        touchedIndex.store (index);
        touchedProc.store (p);
    }
}

void Rack::audioProcessorChanged (AudioProcessor*, const ChangeDetails& d)
{
    if (d.latencyChanged || d.parameterInfoChanged)
    {
        latencyDirty = true;
        triggerAsyncUpdate();
    }
}

void Rack::handleAsyncUpdate()
{
    if (latencyDirty.exchange (false))
    {
        graph.rebuild();
        refreshTargetCache();
    }
}

void Rack::timerCallback()
{
    // keep the host's delay compensation in step with the graph (parallel paths are aligned inside the graph)
    graph.rebuild();
    if (graph.getLatencySamples() != proc.getLatencySamples())
        proc.setLatencySamples (graph.getLatencySamples());

    const int learn = learningMacro.load();
    if (learn >= 0)
    {
        if (auto* p = touchedProc.exchange (nullptr))
        {
            const int idx = touchedIndex.load();
            for (auto& n : nodes)
                if (n->plugin == p)
                {
                    learningMacro = -1;
                    addMacroTarget (learn, n->uid, idx, true);
                    if (onLearned) onLearned (learn);
                    break;
                }
        }
    }
    else
        touchedProc = nullptr;
}

//==============================================================================
void Rack::stashPlugin (const RackNode& n)
{
    if (! stashing || n.plugin == nullptr || n.desc == nullptr) return;
    auto& mb = stash[{ n.uid, n.desc->createIdentifierString() }];
    mb.reset();
    n.plugin->getStateInformation (mb);
}

Rack::Snapshot Rack::takeSnapshot() const
{
    Snapshot s;
    auto f = [] (float v) { return String (v, 5) + ","; };
    for (auto& n : nodes)
    {
        Snapshot::Node e;
        e.uid = n->uid; e.type = n->type; e.pos = n->pos; e.label = n->label;
        e.bypassed = n->bypassed; e.soloed = n->soloed; e.missing = n->missing;
        s.key << "N" << e.uid << "," << (int) e.type << "," << f (e.pos.x) << f (e.pos.y) << e.label << "," << (int) e.bypassed << (int) e.soloed << ",";
        if (n->desc != nullptr)
        {
            e.desc = std::make_shared<PluginDescription> (*n->desc);
            e.pluginId = n->desc->createIdentifierString();
            s.key << e.pluginId;
        }
        if (n->util != nullptr && n->type != NodeType::plugin)
            for (int i = 0; i < (int) n->spec().params.size(); ++i)
            {
                e.params.push_back (n->util->norm[(size_t) i].load());
                bool driven = false;      // a knob moved by a macro isn't something the user did
                for (auto& m : macros)
                    for (auto& t : m.targets)
                        if (t.nodeUid == n->uid && t.param == i && ! t.pluginParam) driven = true;
                if (! driven) s.key << f (e.params.back());
            }
        s.key << ";";
        s.nodes.push_back (std::move (e));
    }
    for (auto& w : wires)
    {
        s.wires.push_back ({ w.uid, w.srcNode, w.srcPort, w.dstNode, w.dstPort, w.gainDb(), w.balance(), w.srcSide(), w.dstSide() });
        s.key << "W" << w.uid << "," << w.srcNode << "," << w.srcPort << "," << w.dstNode << "," << w.dstPort << "," << f (w.gainDb()) << f (w.balance()) << w.srcSide() << w.dstSide() << ";";
    }
    for (auto& m : macros)
    {
        Snapshot::MacroState e { m.name, m.targets, m.follow.load(), m.riseMode.load(), m.fallMode.load(), m.riseVal.load(), m.fallVal.load(), m.startAt.load() };
        s.key << "M" << e.name << "," << (int) e.follow << e.riseMode << e.fallMode << "," << f (e.riseVal) << f (e.fallVal) << f (e.startAt);
        for (auto& t : e.targets) s.key << t.nodeUid << "," << t.param << "," << (int) t.pluginParam << "," << f (t.lo) << f (t.hi);
        s.key << ";";
        s.macros.push_back (std::move (e));
    }
    return s;
}

void Rack::captureHistory()
{
    auto s = takeSnapshot();
    if (historyPos >= 0 && history[(size_t) historyPos].key == s.key) return;
    history.resize ((size_t) (historyPos + 1));
    history.push_back (std::move (s));
    if (history.size() > 100) history.erase (history.begin());
    historyPos = (int) history.size() - 1;
}

void Rack::resetHistory()
{
    history.clear();
    stash.clear();
    historyPos = -1;
}

bool Rack::undo()
{
    captureHistory();
    if (! canUndo()) return false;
    applySnapshot (history[(size_t) --historyPos]);
    return true;
}

bool Rack::redo()
{
    captureHistory();
    if (! canRedo()) return false;
    applySnapshot (history[(size_t) ++historyPos]);
    return true;
}

void Rack::applySnapshot (const Snapshot& s)
{
    auto wanted = [&] (int uid) -> const Snapshot::Node* { for (auto& e : s.nodes) if (e.uid == uid) return &e; return nullptr; };

    // Audio In and Audio Out are always there; only their number can differ
    for (auto& e : s.nodes)
        if (e.type == NodeType::audioIn || e.type == NodeType::audioOut)
            for (auto& n : nodes)
                if (n->type == e.type && n->uid != e.uid)
                {
                    for (auto& w : wires) { if (w.srcNode == n->uid) w.srcNode = e.uid; if (w.dstNode == n->uid) w.dstNode = e.uid; }
                    n->uid = e.uid;
                }

    {
        std::vector<int> gone;
        for (auto& w : wires)
        {
            bool keep = false;
            for (auto& e : s.wires) if (e.uid == w.uid && e.src == w.srcNode && e.sp == w.srcPort && e.dst == w.dstNode && e.dp == w.dstPort) keep = true;
            if (! keep) gone.push_back (w.uid);
        }
        for (int uid : gone) removeWire (uid);
        gone.clear();
        for (auto& n : nodes) if (wanted (n->uid) == nullptr) gone.push_back (n->uid);
        for (int uid : gone) removeNode (uid);
    }

    for (auto& e : s.nodes)
    {
        auto* n = findNode (e.uid);
        if (n == nullptr)
        {
            const int made = e.type == NodeType::plugin ? addEmptySlot (e.pos, e.label) : addUtility (e.type, e.pos, e.label);
            n = findNode (made);
            if (n == nullptr) continue;
            n->uid = e.uid;
        }
        n->pos = e.pos;
        n->label = e.label;
        if (e.type == NodeType::plugin)
        {
            const String have = n->desc != nullptr ? n->desc->createIdentifierString() : String();
            if (have != e.pluginId)
            {
                if (e.desc == nullptr) clearSlot (e.uid);
                else
                {
                    String err;
                    const auto st = stash.find ({ e.uid, e.pluginId });
                    const MemoryBlock* state = st != stash.end() ? &st->second : nullptr;
                    if (e.missing || ! loadPluginIntoNode (e.uid, *e.desc, err, state))
                    {
                        n = findNode (e.uid);
                        n->desc = std::make_unique<PluginDescription> (*e.desc);
                        n->missing = true;
                        if (state != nullptr) n->missingState = *state;
                    }
                }
                n = findNode (e.uid);
            }
        }
        else if (n->util != nullptr)
            for (size_t i = 0; i < e.params.size(); ++i) n->util->norm[i].store (e.params[i]);
        if (n->bypassed != e.bypassed) setBypassed (e.uid, e.bypassed);
        n->soloed = e.soloed;
    }
    std::stable_sort (nodes.begin(), nodes.end(), [&] (auto& a, auto& b)
    {
        auto at = [&] (int uid) { for (size_t i = 0; i < s.nodes.size(); ++i) if (s.nodes[i].uid == uid) return i; return s.nodes.size(); };
        return at (a->uid) < at (b->uid);
    });

    for (auto& e : s.wires)
    {
        if (auto* w = findWire (e.uid)) { w->proc->gainDb = e.gain; w->proc->balance = e.balance; setWireSides (e.uid, e.ss, e.ds); }
        else if (const int made = addWire (e.src, e.sp, e.dst, e.dp, e.gain, e.balance, true)) { setWireSides (made, e.ss, e.ds); findWire (made)->uid = e.uid; }
    }

    {
        const SpinLock::ScopedLockType sl (macroLock);
        for (size_t i = 0; i < s.macros.size() && i < macros.size(); ++i)
        {
            auto& m = macros[i]; const auto& e = s.macros[i];
            m.name = e.name; m.targets = e.targets;
            for (auto& t : m.targets) { t.hostedParam = nullptr; t.util = nullptr; }
            m.follow = e.follow; m.riseMode = e.riseMode; m.fallMode = e.fallMode; m.riseVal = e.riseVal; m.fallVal = e.fallVal; m.startAt = e.startAt;
        }
    }
    refreshTargetCache();
    sync();
    notify();
}

//==============================================================================
std::unique_ptr<XmlElement> Rack::toXml() const
{
    auto x = std::make_unique<XmlElement> ("PLUGRACK");
    x->setAttribute ("version", 2);
    x->setAttribute ("viewX", viewOffset.x);
    x->setAttribute ("viewY", viewOffset.y);
    x->setAttribute ("zoom", viewZoom);

    for (auto& n : nodes)
    {
        auto* e = x->createNewChildElement ("NODE");
        e->setAttribute ("uid", n->uid);
        e->setAttribute ("type", (int) n->type);
        e->setAttribute ("x", n->pos.x);
        e->setAttribute ("y", n->pos.y);
        e->setAttribute ("label", n->label);
        e->setAttribute ("bypass", n->bypassed);
        e->setAttribute ("solo", n->soloed);
        if (n->util != nullptr && n->type != NodeType::plugin)
            for (int i = 0; i < (int) n->spec().params.size(); ++i)
                e->setAttribute ("p" + String (i), n->util->norm[(size_t) i].load());

        if (n->desc != nullptr)
        {
            e->addChildElement (n->desc->createXml().release());
            MemoryBlock mb;
            if (n->plugin != nullptr) n->plugin->getStateInformation (mb);
            else mb = n->missingState;
            e->setAttribute ("state", mb.toBase64Encoding());
        }
    }

    for (auto& w : wires)
    {
        auto* e = x->createNewChildElement ("WIRE");
        e->setAttribute ("src", w.srcNode);
        e->setAttribute ("sp", w.srcPort);
        e->setAttribute ("dst", w.dstNode);
        e->setAttribute ("dp", w.dstPort);
        e->setAttribute ("gain", w.gainDb());
        e->setAttribute ("balance", w.balance());
        e->setAttribute ("from", w.srcSide());
        e->setAttribute ("to", w.dstSide());
    }

    for (int i = 0; i < numMacros; ++i)
    {
        auto& m = macros[(size_t) i];
        auto* e = x->createNewChildElement ("MACRO");
        e->setAttribute ("index", i);
        e->setAttribute ("name", m.name);
        e->setAttribute ("follow", m.follow.load());
        e->setAttribute ("riseMode", m.riseMode.load());
        e->setAttribute ("riseVal", m.riseVal.load());
        e->setAttribute ("fallMode", m.fallMode.load());
        e->setAttribute ("fallVal", m.fallVal.load());
        e->setAttribute ("startAt", m.startAt.load());
        for (auto& t : m.targets)
        {
            auto* te = e->createNewChildElement ("TARGET");
            te->setAttribute ("node", t.nodeUid);
            te->setAttribute ("param", t.param);
            te->setAttribute ("plugin", t.pluginParam);
            te->setAttribute ("lo", t.lo);
            te->setAttribute ("hi", t.hi);
        }
    }
    return x;
}

void Rack::fromXml (const XmlElement& x)
{
    if (! x.hasTagName ("PLUGRACK")) return;
    clear();
    std::map<int, int> uidMap;

    for (auto* e : x.getChildWithTagNameIterator ("NODE"))
    {
        const auto type = (NodeType) e->getIntAttribute ("type");
        const Point<float> pos ((float) e->getDoubleAttribute ("x"), (float) e->getDoubleAttribute ("y"));
        const String label = e->getStringAttribute ("label");
        int uid = 0;
        if (! isPositiveAndNotGreaterThan ((int) type, (int) NodeType::mixer)) continue;   // made by a newer PlugRack

        if (type == NodeType::plugin)
        {
            uid = addEmptySlot (pos, label);
            if (auto* dx = e->getChildByName ("PLUGIN"))
            {
                PluginDescription d;
                if (d.loadFromXml (*dx))
                {
                    MemoryBlock mb;
                    mb.fromBase64Encoding (e->getStringAttribute ("state"));
                    String err;
                    if (! loadPluginIntoNode (uid, d, err, &mb))
                        if (auto* n = findNode (uid))
                        {
                            n->desc = std::make_unique<PluginDescription> (d);
                            n->missing = true;
                            n->missingState = mb;
                        }
                }
            }
        }
        else
        {
            uid = addUtility (type, pos, label);
            if (auto* n = findNode (uid))
            {
                n->pos = pos;
                if (n->util != nullptr)
                    for (int i = 0; i < UtilityProcessor::maxParams; ++i)
                        if (e->hasAttribute ("p" + String (i)))
                            n->util->norm[(size_t) i].store ((float) e->getDoubleAttribute ("p" + String (i)));
                // before version 2 the Multiband's switch only had 3 and 4 bands
                if (type == NodeType::multiband && x.getIntAttribute ("version", 1) < 2 && n->util != nullptr)
                    n->util->norm[0].store (n->util->norm[0].load() > 0.5f ? 1.0f : 0.5f);
            }
        }

        uidMap[e->getIntAttribute ("uid")] = uid;
        if (auto* n = findNode (uid))
        {
            if (e->getBoolAttribute ("bypass")) setBypassed (uid, true);
            n->soloed = e->getBoolAttribute ("solo");
        }
    }

    // make sure In and Out always exist
    addUtility (NodeType::audioIn, { 60.0f, 220.0f });
    addUtility (NodeType::audioOut, { 640.0f, 220.0f });

    auto mapUid = [&] (int old) { auto it = uidMap.find (old); return it != uidMap.end() ? it->second : 0; };

    for (auto* e : x.getChildWithTagNameIterator ("WIRE"))
        setWireSides (addWire (mapUid (e->getIntAttribute ("src")), e->getIntAttribute ("sp"),
                 mapUid (e->getIntAttribute ("dst")), e->getIntAttribute ("dp"),
                 (float) e->getDoubleAttribute ("gain"), (float) e->getDoubleAttribute ("balance"), true),
                      e->getIntAttribute ("from"), e->getIntAttribute ("to"));

    {
        const SpinLock::ScopedLockType sl (macroLock);
        for (auto* e : x.getChildWithTagNameIterator ("MACRO"))
        {
            const int i = e->getIntAttribute ("index", -1);
            if (! isPositiveAndBelow (i, numMacros)) continue;
            auto& m = macros[(size_t) i];
            m.name = e->getStringAttribute ("name", m.name);
            m.follow = e->getBoolAttribute ("follow");
            m.riseMode = e->getIntAttribute ("riseMode");
            m.riseVal = (float) e->getDoubleAttribute ("riseVal");
            m.fallMode = e->getIntAttribute ("fallMode");
            m.fallVal = (float) e->getDoubleAttribute ("fallVal");
            m.startAt = (float) e->getDoubleAttribute ("startAt");
            for (auto* te : e->getChildWithTagNameIterator ("TARGET"))
            {
                MacroTarget t;
                t.nodeUid = mapUid (te->getIntAttribute ("node"));
                t.param = te->getIntAttribute ("param");
                t.pluginParam = te->getBoolAttribute ("plugin");
                t.lo = (float) te->getDoubleAttribute ("lo", 0.0);
                t.hi = (float) te->getDoubleAttribute ("hi", 1.0);
                m.targets.push_back (t);
            }
        }
    }
    refreshTargetCache();

    viewOffset = { (float) x.getDoubleAttribute ("viewX"), (float) x.getDoubleAttribute ("viewY") };
    viewZoom = (float) x.getDoubleAttribute ("zoom", 1.0);
    sync();
    notify();
}
