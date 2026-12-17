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
    heldKeys.reserve (256);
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
    removeModsFor (0, false);
    for (auto& n : nodes) n->util = nullptr;
    rebuildPlan();                // the audio thread lets go of the modules before they're deleted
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
             "Multiband: separate FX for lows, mids and highs, into a Mixer",
             "Built-in sounds: four sounds into a Mixer, opened one by one by an LFO",
             "Built-in riser: Saw + Noise into a filter opened by an LFO",
             "Built-in groove: a Saw chopped by a Gate, its filter moved by a Sequencer",
             "Sidechain ducking: the track gets quieter when the sidechain is loud" };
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
    else if (index == 7)
    {
        inN->pos = { 1060, 720 };  outN->pos = { 1300, 420 };
        const NodeType kinds[] = { NodeType::noise, NodeType::oscSaw, NodeType::oscSquare, NodeType::oscTriangle };
        const int mixer = addUtility (NodeType::mixer, { 760, 360 });
        const int lfo = addUtility (NodeType::ramp, { 380, 840 });
        const Point<float> at[] = { { 0, 0 }, { 0, 240 }, { 0, 504 }, { 0, 768 } };
        for (int k = 0; k < 4; ++k) addWire (addUtility (kinds[k], at[k]), 0, mixer, k);
        for (auto& n : nodes)
        {
            if (n->type == NodeType::oscSquare)   n->util->norm[NodeSpecs::oSemi] = 0.5f + 7.0f / 96.0f;
            if (n->type == NodeType::oscTriangle) n->util->norm[NodeSpecs::oSemi] = 0.5f + 12.0f / 96.0f;
        }
        findNode (lfo)->util->norm[NodeSpecs::rLength] = 0.75f;          // 4 bars
        addModWire (lfo, 0, mixer, ModWire::pin, 0, 1.0f);
        addWire (mixer, 0, out, 0);
        addWire (in, 0, out, 0);
    }
    else if (index == 8)
    {
        inN->pos = { 840, 400 };  outN->pos = { 1040, 160 };
        const int saw = addUtility (NodeType::oscSaw, { 0, 0 }), noise = addUtility (NodeType::noise, { 0, 264 });
        const int lfo = addUtility (NodeType::ramp, { 360, 312 });
        const int filter = addUtility (NodeType::multiFilter, { 760, 120 });
        auto& f = findNode (filter)->util->norm;
        f[NodeSpecs::fCutoff] = 0.3f;
        auto& r = findNode (lfo)->util->norm;
        r[NodeSpecs::rShape] = 1.0f;                                     // drawn: a slow start
        r[NodeSpecs::rShapePts + 2] = 0.62f;         // one line, bent: a slow start
        addWire (saw, 0, filter, 0);
        addWire (noise, 0, filter, 0, -6.0f);
        addWire (filter, 0, out, 0);
        addWire (in, 0, out, 0);
        addModWire (lfo, 0, filter, ModWire::knob, NodeSpecs::fCutoff, 0.65f);
    }
    else if (index == 9)
    {
        inN->pos = { 1104, 456 };  outN->pos = { 1392, 120 };
        const int saw = addUtility (NodeType::oscSaw, { 0, 0 }), seq = addUtility (NodeType::sequencer, { 0, 336 }), env = addUtility (NodeType::adsr, { 528, 312 });
        const int filter = addUtility (NodeType::multiFilter, { 528, 48 }), gate = addUtility (NodeType::gate, { 864, 48 });
        auto& f = findNode (filter)->util->norm;
        f[NodeSpecs::fCutoff] = 0.3f; f[NodeSpecs::fReso] = 0.45f;
        auto& e = findNode (env)->util->norm;
        e[NodeSpecs::eAttack] = 0.0f; e[NodeSpecs::eDecay] = 0.4f; e[NodeSpecs::eSustain] = 0.0f;
        addWire (saw, 0, filter, 0);
        addWire (filter, 0, gate, 0, -6.0f);
        addWire (gate, 0, out, 0);
        addWire (in, 0, out, 0);
        addModWire (seq, 0, filter, ModWire::knob, NodeSpecs::fCutoff, 0.35f);
        addModWire (seq, 1, env, ModWire::pin, 0);                       // every step also plays the envelope
        addModWire (env, 0, filter, ModWire::knob, NodeSpecs::fCutoff, 0.2f);
    }
    else if (index == 10)
    {
        inN->pos = { 48, 120 };  outN->pos = { 624, 120 };
        const int side = addUtility (NodeType::sidechain, { 48, 288 }), duck = addUtility (NodeType::gain, { 360, 120 }, "Ducked");
        addWire (in, 0, duck, 0);
        addWire (duck, 0, out, 0);
        addModWire (side, 0, duck, ModWire::knob, 0, -0.5f);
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
        auto u = makeUtility (type);
        // every new one has its own random pattern
        if (type == NodeType::lfo) u->norm[NodeSpecs::lSeed] = Random::getSystemRandom().nextFloat();
        if (NodeSpecs::isSteps (type)) u->norm[NodeSpecs::sSeed] = Random::getSystemRandom().nextFloat();
        u->quality = &quality;
        if (auto* sc = dynamic_cast<SidechainProcessor*> (u.get())) sc->feed = &side;
        n->util = u.get();
        n->gid = graph.addNode (std::move (u))->nodeID;
    }
    const int uid = n->uid;
    nodes.push_back (std::move (n));
    if (findNode (uid)->util != nullptr && findNode (uid)->util->acceptsMidi()) sync();       // give it the track's notes
    rebuildPlan();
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

    // a compressor or ducker with a sidechain input gets its own pin for it
    if (inst->getBusCount (true) > 1)
        for (auto& set : { st, mo })
        {
            auto l = inst->getBusesLayout();
            l.inputBuses.getReference (1) = set;
            if (inst->setBusesLayout (l)) break;
        }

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
    n.util = nullptr;
    rebuildPlan();                // the audio thread lets go of it before it's deleted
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
    rebuildPlan();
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
    w.outOrder = w.inOrder = w.uid;         // new ones go last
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

// Which wire sits on which pin of an input or output, from top to bottom
std::vector<int> Rack::wiresOn (int node, bool input, int port) const
{
    std::vector<const RackWire*> v;
    for (auto& w : wires) if (input ? (w.dstNode == node && w.dstPort == port) : (w.srcNode == node && w.srcPort == port)) v.push_back (&w);
    std::sort (v.begin(), v.end(), [input] (auto* a, auto* b) { const int x = input ? a->inOrder : a->outOrder, y = input ? b->inOrder : b->outOrder; return x != y ? x < y : a->uid < b->uid; });
    std::vector<int> ids;
    for (auto* w : v) ids.push_back (w->uid);
    return ids;
}

std::vector<int> Rack::modsOn (int node, int port) const
{
    std::vector<const ModWire*> v;
    for (auto& w : mods) if (w.srcNode == node && w.srcPort == port) v.push_back (&w);
    std::sort (v.begin(), v.end(), [] (auto* a, auto* b) { return a->order != b->order ? a->order < b->order : a->uid < b->uid; });
    std::vector<int> ids;
    for (auto* w : v) ids.push_back (w->uid);
    return ids;
}

void Rack::orderWires (const std::vector<int>& ids, bool input)
{
    for (size_t k = 0; k < ids.size(); ++k) if (auto* w = findWire (ids[k])) (input ? w->inOrder : w->outOrder) = (int) k;
    notify();
}

void Rack::orderMods (const std::vector<int>& ids)
{
    for (size_t k = 0; k < ids.size(); ++k) for (auto& w : mods) if (w.uid == ids[k]) w.order = (int) k;
    notify();
}

static std::vector<int> movedTo (std::vector<int> ids, int uid, int position)
{
    ids.erase (std::remove (ids.begin(), ids.end(), uid), ids.end());
    ids.insert (ids.begin() + jlimit (0, (int) ids.size(), position), uid);
    return ids;
}

void Rack::placeWire (int uid, bool input, int position)
{
    if (auto* w = findWire (uid)) orderWires (movedTo (wiresOn (input ? w->dstNode : w->srcNode, input, input ? w->dstPort : w->srcPort), uid, position), input);
}

void Rack::placeMod (int uid, int position)
{
    if (auto* w = findModWire (uid)) orderMods (movedTo (modsOn (w->srcNode, w->srcPort), uid, position));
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
        rebuildPlan();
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
        if (port == 1)
        {
            if (! n.hasSidechain()) return false;
            a = n.plugin->getChannelIndexInProcessBlockBuffer (true, 1, 0);
            b = n.plugin->getChannelCountOfBus (true, 1) > 1 ? a + 1 : a;
            return true;
        }
        const int ch = n.plugin->getMainBusNumInputChannels();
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

    for (auto& n : nodes)
        if (n->util != nullptr && n->util->acceptsMidi())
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
// Control wires
bool Rack::canMod (int src, int sp, int dst, int kind, int index, int ignoreWire) const
{
    auto* s = findNode (src);
    auto* d = findNode (dst);
    if (s == nullptr || d == nullptr || src == dst || ! isPositiveAndBelow (sp, (int) s->spec().ctrlOuts.size())) return false;
    for (auto& w : mods) if (w.uid != ignoreWire && w.srcNode == src && w.srcPort == sp && w.dstNode == dst && w.kind == kind && w.index == index) return false;
    const auto signal = s->spec().ctrlOuts[(size_t) sp].signal;
    if (kind == ModWire::plugin)
    {
        if (d->plugin == nullptr || ! isPositiveAndBelow (index, d->plugin->getParameters().size())) return false;
    }
    else if (d->util == nullptr || d->type == NodeType::plugin) return false;
    else if (kind == ModWire::knob)
    {
        if (! isPositiveAndBelow (index, (int) d->spec().params.size()) || ! NodeSpecs::canBeModulated (d->type, index)) return false;
    }
    else if (! isPositiveAndBelow (index, (int) d->spec().ctrlIns.size()) || ! NodeSpecs::signalFits (signal, d->spec().ctrlIns[(size_t) index].signal)) return false;

    // no loops among the control modules
    std::vector<int> stack { dst }, seen;
    while (! stack.empty())
    {
        const int cur = stack.back(); stack.pop_back();
        if (cur == src) return false;
        if (std::find (seen.begin(), seen.end(), cur) != seen.end()) continue;
        seen.push_back (cur);
        for (auto& w : mods) if (w.uid != ignoreWire && w.srcNode == cur) stack.push_back (w.dstNode);
    }
    return true;
}

NodeSpecs::SignalInfo Rack::signalOf (const ModWire& w) const
{
    auto* s = findNode (w.srcNode);
    if (s == nullptr || ! isPositiveAndBelow (w.srcPort, (int) s->spec().ctrlOuts.size())) return {};
    const auto sig = s->spec().ctrlOuts[(size_t) w.srcPort].signal;
    const bool both = s->type == NodeType::lfo && w.srcPort == 0 && s->util != nullptr && s->util->norm[NodeSpecs::lDir].load() > 0.5f;
    return { sig, w.kind != ModWire::pin || sig == Signal::modulation, both };       // gates and pitch go through as they are
}

int Rack::addModWire (int src, int sp, int dst, int kind, int index, float depth)
{
    if (! canMod (src, sp, dst, kind, index)) return 0;
    ModWire w;
    w.uid = nextUid++;
    w.srcNode = src; w.srcPort = sp; w.dstNode = dst; w.kind = kind; w.index = index;
    w.order = w.uid;
    w.depth = std::make_shared<std::atomic<float>> (jlimit (-1.0f, 1.0f, depth));
    mods.push_back (w);
    if (kind == ModWire::plugin && pluginMod (dst, index) == nullptr)
    {
        auto p = std::make_shared<PluginMod>();
        auto* n = findNode (dst);
        p->node = dst; p->param = index; p->owner = n->plugin;
        p->target = n->plugin->getParameters()[index];
        p->base = p->target->getValue(); p->now = p->base.load();
        pluginMods.push_back (p);
        refreshTargetCache();
    }
    rebuildPlan();
    notify();
    return w.uid;
}

void Rack::removeModWire (int uid)
{
    mods.erase (std::remove_if (mods.begin(), mods.end(), [uid] (auto& w) { return w.uid == uid; }), mods.end());
    cleanPluginMods();
    notify();
}

// Parameters without wires go back to the value the user chose
void Rack::cleanPluginMods()
{
    std::vector<std::shared_ptr<PluginMod>> gone;
    for (auto it = pluginMods.begin(); it != pluginMods.end();)
    {
        bool used = false;
        for (auto& w : mods) if (w.kind == ModWire::plugin && w.dstNode == (*it)->node && w.index == (*it)->param) used = true;
        if (used) ++it; else { gone.push_back (*it); it = pluginMods.erase (it); }
    }
    rebuildPlan();
    if (gone.empty()) return;
    for (auto& p : gone) p->target->setValue (p->base.load());
    refreshTargetCache();
}

void Rack::removeModsFor (int nodeUid, bool pluginOnly)      // node 0 = all of them
{
    const auto before = mods.size();
    mods.erase (std::remove_if (mods.begin(), mods.end(), [&] (const ModWire& w)
    {
        return nodeUid == 0 || (w.dstNode == nodeUid && (w.kind == ModWire::plugin || ! pluginOnly)) || (w.srcNode == nodeUid && ! pluginOnly);
    }), mods.end());
    if (nodeUid == 0)
    {
        const SpinLock::ScopedLockType sl (planLock);
        plan.reset();
        movesPlugins = false;
    }
    if (mods.size() != before) cleanPluginMods();
}

void Rack::setModDepth (int uid, float d)
{
    for (auto& w : mods) if (w.uid == uid) w.depth->store (jlimit (-1.0f, 1.0f, d));
}

std::vector<int> Rack::moddedPluginParams (int node) const
{
    std::vector<int> r;
    for (auto& p : pluginMods) if (p->node == node) r.push_back (p->param);
    return r;
}

void Rack::setPluginBase (int node, int param, float v)
{
    if (auto* p = pluginMod (node, param)) p->base.store (jlimit (0.0f, 1.0f, v));
}

void Rack::setOscType (int uid, NodeType t)
{
    auto osc = [] (NodeType x) { return x == NodeType::oscSaw || x == NodeType::oscTriangle || x == NodeType::oscSquare; };
    auto* n = findNode (uid);
    if (n == nullptr || n->util == nullptr || n->type == t || ! osc (n->type) || ! osc (t)) return;
    n->type = t;
    n->util->type = t;
    notify();
}

void Rack::tuneSteps (int seqUid)
{
    using namespace NodeSpecs;
    auto* s = findNode (seqUid);
    if (s == nullptr || s->type != NodeType::sequencer || s->util == nullptr || scaleOf (s->util->norm[sScale].load()) == 0) return;
    const float depth = (float) octavesOf (s->util->norm[sRange].load()) * 12.0f / 96.0f;      // Semitones goes over 96
    for (auto& w : mods)
        if (w.srcNode == seqUid && w.srcPort == 0 && w.kind == ModWire::knob && w.index == oSemi)
            if (auto* d = findNode (w.dstNode); d != nullptr && d->spec().category == Category::sound && d->type != NodeType::noise)
                w.depth->store (w.amount() < 0.0f ? -depth : depth);
}

void Rack::rebuildPlan()
{
    auto next = std::make_unique<Plan>();
    auto feedsOf = [&] (int node, int kind, int index)
    {
        std::vector<Plan::Feed> f;
        for (auto& w : mods)
            if (w.dstNode == node && w.kind == kind && w.index == index)
                if (auto* s = findNode (w.srcNode); s != nullptr && s->util != nullptr)
                    f.push_back ({ s->util, w.srcPort, signalOf (w).signal, w.depth });
        return f;
    };

    // control modules in an order where every one comes after those that feed it
    std::vector<RackNode*> order, rest;
    for (auto& n : nodes) (! n->spec().ctrlOuts.empty() ? order : rest).push_back (n.get());
    std::vector<RackNode*> sorted;
    while (! order.empty())
    {
        size_t pick = 0;
        for (size_t i = 0; i < order.size(); ++i)
        {
            bool ready = true;
            for (auto& w : mods) if (w.dstNode == order[i]->uid) for (auto* o : order) if (o->uid == w.srcNode && o != order[i]) ready = false;
            if (ready) { pick = i; break; }
        }
        sorted.push_back (order[pick]);
        order.erase (order.begin() + (std::ptrdiff_t) pick);
    }
    sorted.insert (sorted.end(), rest.begin(), rest.end());

    std::vector<std::pair<UtilityProcessor*, std::pair<uint64, std::array<bool, 2>>>> masks;
    for (auto* n : sorted)
    {
        if (n->util == nullptr || n->type == NodeType::plugin) continue;
        Plan::Step st { n->util, ! n->spec().ctrlOuts.empty(), n->bypassed, {}, {} };
        uint64 mask = 0;
        std::array<bool, 2> pins {};
        for (int i = 0; i < (int) n->spec().params.size(); ++i)
            if (auto f = feedsOf (n->uid, ModWire::knob, i); ! f.empty()) { mask |= (uint64) 1 << i; st.knobs.push_back ({ i, std::move (f) }); }
        for (int i = 0; i < (int) n->spec().ctrlIns.size(); ++i)
            if (auto f = feedsOf (n->uid, ModWire::pin, i); ! f.empty()) { pins[(size_t) i] = true; st.pins.push_back ({ i, std::move (f) }); }
        if (auto* s = dynamic_cast<SoundProcessor*> (n->util)) next->sounds.push_back (s);
        if (mask != 0 || pins[0] || pins[1]) n->util->ensureControlStorage();
        masks.push_back ({ n->util, { mask, pins } });
        if (st.source || ! st.knobs.empty() || ! st.pins.empty()) next->steps.push_back (std::move (st));
    }
    for (auto& p : pluginMods)
        if (auto f = feedsOf (p->node, ModWire::plugin, p->param); ! f.empty()) next->plugs.push_back ({ p, std::move (f) });
    const bool plugs = ! next->plugs.empty();

    {
        const SpinLock::ScopedLockType sl (planLock);
        std::swap (plan, next);
        for (auto& m : masks)
        {
            m.first->modMask = m.second.first;
            for (size_t k = 0; k < 2; ++k) m.first->ctrlWired[k] = m.second.second[k];
        }
        movesPlugins = plugs;
    }
}

// Audio thread, right before the graph: reads the track's notes and works out every control wire for this block
int Rack::processControls (const MidiBuffer& midi, const AudioBuffer<float>& audio, int samples, double rate, double bpm, const Transport& tr)
{
    constexpr int len = UtilityProcessor::tickLen, most = UtilityProcessor::maxTicks;
    const int ticks = jlimit (1, most, (samples + len - 1) / len);
    auto it = midi.begin();
    for (int k = 0; k < ticks; ++k)
    {
        const size_t i = (size_t) k;
        noteTicks.on[i] = noteTicks.first[i] = false;
        for (; it != midi.end() && (*it).samplePosition < (k + 1) * len; ++it)
        {
            const auto m = (*it).getMessage();
            if (m.isNoteOn())
            {
                if (heldKeys.empty()) noteTicks.first[i] = true;
                noteTicks.on[i] = true;
                const int key = m.getNoteNumber();
                heldKeys.erase (std::remove (heldKeys.begin(), heldKeys.end(), key), heldKeys.end());
                heldKeys.push_back (key);
                keyVel[(size_t) key] = m.getFloatVelocity();
            }
            else if (m.isNoteOff()) heldKeys.erase (std::remove (heldKeys.begin(), heldKeys.end(), m.getNoteNumber()), heldKeys.end());
            else if (m.isAllNotesOff() || m.isAllSoundOff()) heldKeys.clear();
            if (! heldKeys.empty()) { lastPitch = (float) heldKeys.back(); lastVel = keyVel[(size_t) heldKeys.back()]; }
        }
        noteTicks.held[i] = (int) heldKeys.size();
        noteTicks.pitch[i] = lastPitch;
        noteTicks.velocity[i] = lastVel;
        const int from = k * len, count = jmin (len, samples - from);
        noteTicks.level[i] = count > 0 ? jmax (audio.getMagnitude (0, from, count), audio.getMagnitude (1, from, count)) : 0.0f;
    }
    noteTicks.playing = tr.playing;
    noteTicks.beat = tr.beat;
    noteTicks.barStart = tr.barStart;
    noteTicks.barBeats = tr.barBeats;

    const SpinLock::ScopedLockType sl (planLock);
    if (plan == nullptr) return ticks;
    auto fill = [=] (std::vector<float>& dest, int row, const std::vector<Plan::Feed>& feeds, bool knob)
    {
        float* d = dest.data() + row * most;
        FloatVectorOperations::clear (d, ticks);
        for (auto& f : feeds)
        {
            const float* s = f.src->outBuf.data() + f.port * most;
            if (f.signal == Signal::pitch)
            {
                // on a knob, pitch works as keyboard tracking: at 100 % an octave moves a filter by an octave. Middle C = no change.
                if (knob) { const float a = f.depth->load(); for (int k = 0; k < ticks; ++k) d[k] += a * (s[k] - 60.0f) / 119.589f; }
                else FloatVectorOperations::copy (d, s, ticks);
            }
            else if (knob || f.signal == Signal::modulation) FloatVectorOperations::addWithMultiply (d, s, f.depth->load(), ticks);
            else FloatVectorOperations::max (d, d, s, ticks);
        }
    };
    for (auto& s : plan->sounds) s->bpm = bpm;
    for (auto& s : plan->steps)
    {
        for (auto& k : s.knobs)
        {
            fill (s.util->modBuf, k.index, k.feeds, true);
            s.util->modNow[(size_t) k.index].store (jlimit (0.0f, 1.0f, s.util->norm[(size_t) k.index].load() + s.util->modBuf[(size_t) (k.index * most + ticks - 1)]), std::memory_order_relaxed);
        }
        for (auto& p : s.pins) fill (s.util->ctrlBuf, p.index, p.feeds, false);
        if (s.source) s.util->computeSignals (noteTicks, ticks, samples, rate, bpm, s.bypassed);
    }
    for (auto& p : plan->plugs)
    {
        float v = p.mod->base.load();
        for (auto& f : p.feeds)
        {
            const float s = f.src->outBuf[(size_t) (f.port * most + ticks - 1)];
            v += f.depth->load() * (f.signal == Signal::pitch ? (s - 60.0f) / 119.589f : s);
        }
        v = jlimit (0.0f, 1.0f, v);
        p.mod->now.store (v, std::memory_order_relaxed);
        if (std::abs (v - p.mod->sent) > 1.0e-5f) { p.mod->sent = v; p.mod->target->setValue (v); }
    }
    return ticks;
}

//==============================================================================
void Rack::removeTargetsFor (int nodeUid, bool pluginOnly)
{
    removeModsFor (nodeUid, pluginOnly);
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
            t.mod = nullptr;
            if (auto* n = findNode (t.nodeUid))
            {
                if (t.pluginParam && n->plugin != nullptr)
                {
                    auto& ps = n->plugin->getParameters();
                    if (isPositiveAndBelow (t.param, ps.size())) t.hostedParam = ps[t.param];
                    for (auto& pm : pluginMods) if (pm->node == t.nodeUid && pm->param == t.param) t.mod = pm;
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
    if (t.hostedParam != nullptr) { if (auto* p = pluginMod (t.nodeUid, t.param)) return p->base.load(); return t.hostedParam->getValue(); }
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
                if (t.mod != nullptr) t.mod->base.store (x);        // its wires move it around this value
                else if (std::abs (t.hostedParam->getValue() - x) > 1.0e-6f)
                    t.hostedParam->setValue (x);
            }
            else if (t.util != nullptr)
                t.util->norm[(size_t) t.param].store (x);
        }
    }
}

//==============================================================================
void Rack::audioProcessorParameterChanged (AudioProcessor* p, int index, float v)
{
    {
        // the user turned a knob that has a wire on it: that's its new centre
        const SpinLock::ScopedTryLockType sl (planLock);
        if (sl.isLocked() && plan != nullptr)
            for (auto& pl : plan->plugs)
                if (pl.mod->owner == p && pl.mod->param == index && std::abs (v - pl.mod->sent) > 0.002f) pl.mod->base.store (v);
    }
    if (learningMacro.load() >= 0 || learning.load())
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
    if (learning.load())
    {
        if (auto* p = touchedProc.exchange (nullptr))
            for (auto& n : nodes)
                if (n->plugin == p)
                {
                    const auto from = learningMod;
                    learnMod ({});
                    const int made = addModWire (from.node, from.port, n->uid, ModWire::plugin, touchedIndex.load(), 0.5f);
                    if (made != 0 && onModLearned) onModLearned (made);
                    break;
                }
    }
    else if (learn >= 0)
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
        s.wires.push_back ({ w.uid, w.srcNode, w.srcPort, w.dstNode, w.dstPort, w.gainDb(), w.balance(), w.srcSide(), w.dstSide(), w.outOrder, w.inOrder });
        s.key << "W" << w.uid << "," << w.srcNode << "," << w.srcPort << "," << w.dstNode << "," << w.dstPort << "," << f (w.gainDb()) << f (w.balance()) << w.srcSide() << w.dstSide() << "," << w.outOrder << "," << w.inOrder << ";";
    }
    for (auto& w : mods)
    {
        auto* pm = w.kind == ModWire::plugin ? pluginMod (w.dstNode, w.index) : nullptr;
        s.mods.push_back ({ w.uid, w.srcNode, w.srcPort, w.dstNode, w.kind, w.index, w.amount(), pm != nullptr ? pm->base.load() : -1.0f, w.order });
        s.key << "C" << w.uid << "," << w.srcNode << "," << w.srcPort << "," << w.dstNode << "," << w.kind << "," << w.index << "," << f (w.amount()) << w.order << ";";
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
        for (auto& w : mods)
        {
            bool keep = false;
            for (auto& e : s.mods) if (e.uid == w.uid && e.src == w.srcNode && e.sp == w.srcPort && e.dst == w.dstNode && e.kind == w.kind && e.index == w.index) keep = true;
            if (! keep) gone.push_back (w.uid);
        }
        for (int uid : gone) removeModWire (uid);
        gone.clear();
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
        if (n->type != e.type) setOscType (e.uid, e.type);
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
        if (auto* w = findWire (e.uid)) { w->outOrder = e.oo; w->inOrder = e.io; }
    }

    rebuildPlan();
    for (auto& e : s.mods)
    {
        if (findModWire (e.uid) != nullptr) { setModDepth (e.uid, e.depth); for (auto& w : mods) if (w.uid == e.uid) w.order = e.order; continue; }
        if (e.kind == ModWire::plugin && e.base >= 0.0f && pluginMod (e.dst, e.index) == nullptr)
            if (auto* n = findNode (e.dst); n != nullptr && n->plugin != nullptr && isPositiveAndBelow (e.index, n->plugin->getParameters().size()))
                n->plugin->getParameters()[e.index]->setValue (e.base);
        if (const int made = addModWire (e.src, e.sp, e.dst, e.kind, e.index, e.depth))
            for (auto& w : mods) if (w.uid == made) { w.uid = e.uid; w.order = e.order; }
    }

    {
        const SpinLock::ScopedLockType sl (macroLock);
        for (size_t i = 0; i < s.macros.size() && i < macros.size(); ++i)
        {
            auto& m = macros[i]; const auto& e = s.macros[i];
            m.name = e.name; m.targets = e.targets;
            for (auto& t : m.targets) { t.hostedParam = nullptr; t.util = nullptr; t.mod = nullptr; }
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
    auto position = [] (const std::vector<int>& ids, int uid) { return (int) (std::find (ids.begin(), ids.end(), uid) - ids.begin()); };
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
        e->setAttribute ("outAt", position (wiresOn (w.srcNode, false, w.srcPort), w.uid));
        e->setAttribute ("inAt", position (wiresOn (w.dstNode, true, w.dstPort), w.uid));
    }

    for (auto& w : mods)
    {
        auto* e = x->createNewChildElement ("CONTROL");
        e->setAttribute ("src", w.srcNode);
        e->setAttribute ("sp", w.srcPort);
        e->setAttribute ("dst", w.dstNode);
        e->setAttribute ("kind", w.kind);
        e->setAttribute ("index", w.index);
        e->setAttribute ("depth", w.amount());
        e->setAttribute ("outAt", position (modsOn (w.srcNode, w.srcPort), w.uid));
        if (w.kind == ModWire::plugin)
            if (auto* pm = pluginMod (w.dstNode, w.index)) e->setAttribute ("base", pm->base.load());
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
        if (! isPositiveAndNotGreaterThan ((int) type, (int) NodeType::last)) continue;   // made by a newer PlugRack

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
                if (type == NodeType::ramp && n->util != nullptr && ! e->hasAttribute ("p" + String ((int) NodeSpecs::rCount))) n->util->norm[NodeSpecs::rCount] = 0.0f;      // drawn freehand, before 2.2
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
    {
        const int made = addWire (mapUid (e->getIntAttribute ("src")), e->getIntAttribute ("sp"),
                                  mapUid (e->getIntAttribute ("dst")), e->getIntAttribute ("dp"),
                                  (float) e->getDoubleAttribute ("gain"), (float) e->getDoubleAttribute ("balance"), true);
        setWireSides (made, e->getIntAttribute ("from"), e->getIntAttribute ("to"));
        if (auto* w = findWire (made)) { w->outOrder = e->getIntAttribute ("outAt", w->uid); w->inOrder = e->getIntAttribute ("inAt", w->uid); }
    }

    for (auto* e : x.getChildWithTagNameIterator ("CONTROL"))
    {
        const int dst = mapUid (e->getIntAttribute ("dst")), kind = e->getIntAttribute ("kind"), index = e->getIntAttribute ("index");
        if (kind == ModWire::plugin && e->hasAttribute ("base") && pluginMod (dst, index) == nullptr)
            if (auto* n = findNode (dst); n != nullptr && n->plugin != nullptr && isPositiveAndBelow (index, n->plugin->getParameters().size()))
                n->plugin->getParameters()[index]->setValue ((float) e->getDoubleAttribute ("base"));
        const int made = addModWire (mapUid (e->getIntAttribute ("src")), e->getIntAttribute ("sp"), dst, kind, index, (float) e->getDoubleAttribute ("depth", 1.0));
        for (auto& w : mods) if (w.uid == made) w.order = e->getIntAttribute ("outAt", w.uid);
    }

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
