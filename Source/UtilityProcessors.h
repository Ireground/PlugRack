#pragma once
#include "NodeTypes.h"

//==============================================================================
// Base for PlugRack's own tiny processors (no editor, no state of their own).
class SimpleProcessor : public juce::AudioProcessor
{
public:
    explicit SimpleProcessor (const BusesProperties& b) : AudioProcessor (b) {}
    const juce::String getName() const override { return "PlugRack internal"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}
    void releaseResources() override {}

    static BusesProperties makeBuses (int inPorts, int outPorts)
    {
        BusesProperties b;
        if (inPorts > 0)  b = b.withInput  ("In",  juce::AudioChannelSet::discreteChannels (inPorts * 2), true);
        if (outPorts > 0) b = b.withOutput ("Out", juce::AudioChannelSet::discreteChannels (outPorts * 2), true);
        return b;
    }
};

//==============================================================================
// One per wire: carries a stereo pair with its own gain and balance, and a level reading for the glow.
// Balance, not pan: fully left lets only the left channel through, fully right only the right one.
class WireProcessor : public SimpleProcessor
{
public:
    WireProcessor() : SimpleProcessor (makeBuses (1, 1)) {}

    std::atomic<float> gainDb { 0.0f };
    std::atomic<float> balance { 0.0f };     // -1 = left only, +1 = right only
    std::atomic<float> peak { 0.0f }, peakL { 0.0f }, peakR { 0.0f };

    // which channel each end is plugged into: 0 = both, 1 = left, 2 = right
    std::atomic<int> srcSide { 0 }, dstSide { 0 };

    void prepareToPlay (double sr, int) override
    {
        const auto t = matrix();
        for (size_t k = 0; k < 4; ++k) { m[k].reset (sr, 0.03); m[k].setCurrentAndTargetValue (t[k]); }
    }

    void processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&) override
    {
        const auto t = matrix();
        bool crossing = false;
        for (size_t k = 0; k < 4; ++k) m[k].setTargetValue (t[k]);
        for (size_t k : { (size_t) 1, (size_t) 2 }) crossing = crossing || m[k].isSmoothing() || t[k] != 0.0f;
        const int n = buf.getNumSamples();
        auto* a = buf.getWritePointer (0);
        auto* b = buf.getWritePointer (1);
        if (crossing)
            for (int i = 0; i < n; ++i)
            {
                const float x = a[i], y = b[i];
                a[i] = x * m[0].getNextValue() + y * m[1].getNextValue();
                b[i] = x * m[2].getNextValue() + y * m[3].getNextValue();
            }
        else
        {
            m[0].applyGain (a, n);
            m[3].applyGain (b, n);
        }
        const float l = raise (peakL, buf.getMagnitude (0, 0, n)), r = raise (peakR, buf.getMagnitude (1, 0, n));
        raise (peak, juce::jmax (l, r));
    }

    // keeps the highest value until the GUI collects it
    static float raise (std::atomic<float>& store, float v)
    {
        if (! std::isfinite (v)) v = 0.0f;
        store.store (juce::jmax (store.load (std::memory_order_relaxed), v), std::memory_order_relaxed);
        return v;
    }

private:
    // { left from left, left from right, right from left, right from right }
    std::array<float, 4> matrix() const
    {
        const float db = gainDb.load(), b = balance.load();
        const float g = db <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (db);
        const float gl = g * juce::jmin (1.0f, 1.0f - b), gr = g * juce::jmin (1.0f, 1.0f + b);
        const int s = srcSide.load(), d = dstSide.load();
        std::array<float, 4> r { 1.0f, 0.0f, 0.0f, 1.0f };
        if (s != 0 || d != 0)
        {
            // one side is taken, or both are averaged, then sent to one side or to both
            const float fromL = s == 1 ? 1.0f : s == 2 ? 0.0f : 0.5f, fromR = 1.0f - fromL;
            const float toL = d == 2 ? 0.0f : 1.0f, toR = d == 1 ? 0.0f : 1.0f;
            r = { fromL * toL, fromR * toL, fromL * toR, fromR * toR };
        }
        return { r[0] * gl, r[1] * gl, r[2] * gr, r[3] * gr };
    }
    std::array<juce::LinearSmoothedValue<float>, 4> m;
};

// Linkwitz-Riley (24 dB) crossovers for the Multiband box. The bands are phase-matched,
// so adding them back together gives a flat response.
class BandSplitter
{
public:
    void prepare (double sr) { fs = sr; for (auto& c : ch) c = {}; snap = true; }

    // out[0..3] = low, low mid, high mid, high. With three bands, low mid is the whole middle; with two, both mids are silent.
    void process (const float* const* in, float* const* out, int n, int bands, const float* targetHz)
    {
        const bool four = bands == 4;
        constexpr int step = 16;
        for (int pos = 0; pos < n; pos += step)
        {
            const int len = juce::jmin (step, n - pos);
            updateFrequencies (targetHz, four, len);
            for (int c = 0; c < 2; ++c)
            {
                auto& s = ch[(size_t) c];
                for (int i = pos; i < pos + len; ++i)
                {
                    const double x = in[c][i];
                    double lo, hi;
                    if (four)
                    {
                        double a, b;
                        s.x2.split (x, co[1], a, b);
                        a = s.apLow.allpass (a, co[2]);
                        b = s.apHigh.allpass (b, co[0]);
                        double lm, hm;
                        s.x1.split (a, co[0], lo, lm);
                        s.x3.split (b, co[2], hm, hi);
                        out[2 + c][i] = (float) lm;
                        out[4 + c][i] = (float) hm;
                    }
                    else if (bands == 2)
                    {
                        s.x1.split (x, co[0], lo, hi);
                        out[2 + c][i] = out[4 + c][i] = 0.0f;
                    }
                    else
                    {
                        double rest, mid;
                        s.x1.split (x, co[0], lo, rest);
                        lo = s.apLow.allpass (lo, co[2]);
                        s.x3.split (rest, co[2], mid, hi);
                        out[2 + c][i] = (float) mid;
                        out[4 + c][i] = 0.0f;
                    }
                    out[0 + c][i] = (float) lo;
                    out[6 + c][i] = (float) hi;
                }
                if (! std::isfinite (s.sum())) s = {};
            }
        }
    }

private:
    struct Coeffs { double g = 0, a1 = 0, a2 = 0, a3 = 0; };
    static constexpr double k = 1.4142135623730951;
    struct Svf     // stays stable while its frequency moves
    {
        double s1 = 0, s2 = 0;
        void tick (double x, const Coeffs& c, double& lp, double& bp, double& hp)
        {
            const double v3 = x - s2;
            bp = c.a1 * s1 + c.a2 * v3;
            lp = s2 + c.a2 * s1 + c.a3 * v3;
            s1 = 2.0 * bp - s1;
            s2 = 2.0 * lp - s2;
            hp = x - k * bp - lp;
        }
        double allpass (double x, const Coeffs& c) { double l, b, h; tick (x, c, l, b, h); return x - 2.0 * k * b; }
    };
    struct Cross
    {
        Svf a, b, c;
        void split (double x, const Coeffs& co, double& low, double& high)
        {
            double l, m, h, t1, t2;
            a.tick (x, co, l, m, h);
            b.tick (l, co, low, t1, t2);
            c.tick (h, co, t1, t2, high);
        }
        double sum() const { return a.s1 + a.s2 + b.s1 + b.s2 + c.s1 + c.s2; }
    };
    struct Channel { Cross x1, x2, x3; Svf apLow, apHigh; double sum() const { return x1.sum() + x2.sum() + x3.sum() + apLow.s1 + apLow.s2 + apHigh.s1 + apHigh.s2; } };

    void updateFrequencies (const float* target, bool four, int len)
    {
        // keep the crossovers in order, even when macros push them past each other
        double f[3] = { target[0], target[1], target[2] };
        if (four) f[1] = juce::jmax (f[1], f[0] * 1.12);
        f[2] = juce::jmax (f[2], (four ? f[1] : f[0]) * 1.12);
        const double smooth = snap ? 0.0 : std::exp (-(double) len / (fs * 0.02));
        for (int i = 0; i < 3; ++i)
        {
            const double t = std::log (juce::jlimit (20.0, fs * 0.45, f[i]));
            if (! snap && std::abs (t - logF[i]) < 1.0e-6) continue;
            logF[i] = t + (logF[i] - t) * smooth;
            auto& c = co[(size_t) i];
            c.g = std::tan (juce::MathConstants<double>::pi * std::exp (logF[i]) / fs);
            c.a1 = 1.0 / (1.0 + c.g * (c.g + k));
            c.a2 = c.g * c.a1;
            c.a3 = c.g * c.a2;
        }
        snap = false;
    }

    double fs = 48000.0, logF[3] {};
    bool snap = true;
    std::array<Coeffs, 3> co;
    std::array<Channel, 2> ch;
};

//==============================================================================
// Split / Join / Gain / Pan / Width / Mono / Swap / Invert / Mix / Filter, plus the
// pass-through used for an empty plugin slot.
class UtilityProcessor : public SimpleProcessor
{
public:
    static constexpr int maxParams = 128;        // wires only reach the first 64
    static constexpr int tickLen = 16;          // modulation moves in steps of 16 samples
    static constexpr int maxTicks = 512;        // PlugRack never works on more than 8192 samples at once

    explicit UtilityProcessor (NodeType t)
        : SimpleProcessor (makeBuses (NodeSpecs::get (t).inputs.size(), NodeSpecs::get (t).outputs.size())),
          type (t), spec (NodeSpecs::get (t))
    {
        for (int i = 0; i < maxParams; ++i)
            norm[(size_t) i].store (i < (int) spec.params.size() ? spec.params[(size_t) i].defaultNorm : 0.0f);
    }

    std::atomic<NodeType> type;                 // only the oscillators ever change theirs
    const NodeSpec& spec;
    std::array<std::atomic<float>, maxParams> norm;

    std::array<std::atomic<float>, NodeSpecs::mixerMaxChannels> channelPeak {};   // Mixer meters

    // ---- control wires. The engine (Rack::processControls) fills these right before the graph runs, on the same thread.
    std::atomic<juce::uint64> modMask { 0 };                                // which parameters have a wire on them
    std::array<std::atomic<bool>, 2> ctrlWired {};                          // which control pins have one
    std::vector<float> modBuf, ctrlBuf, outBuf;                             // [parameter][tick], [pin][tick], [output][tick]
    std::array<std::atomic<float>, maxParams> modNow {};                    // for the screen
    void ensureControlStorage()
    {
        if (modBuf.empty()) { modBuf.assign ((size_t) (maxParams * maxTicks), 0.0f); ctrlBuf.assign ((size_t) (2 * maxTicks), 0.0f); outBuf.assign ((size_t) (3 * maxTicks), 0.0f); }
    }
    struct NoteTicks        // the track's notes, per tick
    {
        std::array<bool, maxTicks> on {}, first {};         // a note starts here / it's the first one after silence
        std::array<int, maxTicks> held {};                  // how many are held afterwards
        std::array<float, maxTicks> pitch {}, velocity {};
        std::array<float, maxTicks> level {};               // how loud the track's audio is (peak)
        bool playing = false;                               // the host's transport, and where it is at the first tick
        double beat = 0.0, barStart = 0.0, barBeats = 4.0;
    };
    virtual void computeSignals (const NoteTicks&, int /*ticks*/, int /*samples*/, double /*rate*/, double /*bpm*/, bool /*bypassed*/) {}
    struct Quality { std::atomic<int> live { 2 }, render { 3 }; std::atomic<bool> rendering { false }; int now() const { return juce::jlimit (0, 3, (rendering ? render : live).load()); } };
    const Quality* quality = nullptr;           // oversampling of the sound modules: 0 off, 1 = 2x, 2 = 4x, 3 = 8x

    // the knob plus whatever is wired to it, at the current tick
    float eff (int i) const
    {
        const float n = norm[(size_t) i].load (std::memory_order_relaxed);
        if (i > 63 || (modMask.load (std::memory_order_relaxed) >> i & 1) == 0 || modBuf.empty()) return n;
        return juce::jlimit (0.0f, 1.0f, n + modBuf[(size_t) (i * maxTicks + tick)]);
    }
    float modOnly (int i) const      // just what the wires add
    {
        return (modMask.load (std::memory_order_relaxed) >> i & 1) == 0 || modBuf.empty() ? 0.0f : modBuf[(size_t) (i * maxTicks + tick)];
    }
    float value (int i) const { return spec.params[(size_t) i].toValue (eff (i)); }
    float ctrl (int pin) const { return ctrlBuf.empty() ? 0.0f : ctrlBuf[(size_t) (pin * maxTicks + tick)]; }

    void prepareToPlay (double sr, int block) override
    {
        sampleRate = sr;
        temp.setSize (tempChannels(), juce::jmax (1, block));
        for (auto& x : splitters) x.prepare (sr);
        hold.fill (0);
        bandBuf.setSize (8, juce::jmax (1, block));
        for (auto& g : mixGain) for (auto& x : g) x.reset (sr, 0.03);
        for (auto* s : { &sA, &sB })
            s->reset (sr, 0.03);
        lastLow = lastHigh = -1.0f;
        for (auto& f : filters) f.reset();
        tick = 0;
        for (auto& g : gate) g = {};
        syncTargets (true);
    }

    void processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&) override
    {
        const int n = buf.getNumSamples();
        if (modMask.load() == 0 && ! ctrlWired[0].load()) { tick = 0; processPart (buf); return; }
        for (int pos = 0, k = 0; pos < n; pos += tickLen, ++k)
        {
            tick = juce::jmin (k, maxTicks - 1);
            juce::AudioBuffer<float> part (buf.getArrayOfWritePointers(), buf.getNumChannels(), pos, juce::jmin (tickLen, n - pos));
            processPart (part);
        }
    }

protected:
    int tick = 0;
    double sampleRate = 48000.0;

private:
    void processPart (juce::AudioBuffer<float>& buf)
    {
        const int n = buf.getNumSamples();
        if (temp.getNumSamples() < n) temp.setSize (tempChannels(), n, false, false, true);

        const int inCh = getTotalNumInputChannels();
        for (int c = 0; c < inCh; ++c)
            temp.copyFrom (c, 0, buf, c, 0, n);

        syncTargets (false);

        if (type == NodeType::multiband)
        {
            splitBands (buf, n);
            return;
        }
        if (type == NodeType::mixer) { mixChannels (buf, n); return; }

        const float* aL = temp.getReadPointer (0);
        const float* aR = temp.getReadPointer (juce::jmin (1, inCh - 1));
        const float* bL = inCh >= 4 ? temp.getReadPointer (2) : aL;
        const float* bR = inCh >= 4 ? temp.getReadPointer (3) : aR;

        auto* o0 = buf.getWritePointer (0);
        auto* o1 = buf.getWritePointer (1);
        auto* o2 = buf.getNumChannels() > 2 ? buf.getWritePointer (2) : nullptr;
        auto* o3 = buf.getNumChannels() > 3 ? buf.getWritePointer (3) : nullptr;

        switch (type)
        {
            case NodeType::splitLR:
            {
                const bool keep = eff (0) > 0.5f;
                for (int i = 0; i < n; ++i)
                {
                    const float l = aL[i], r = aR[i];
                    o0[i] = l;                 o1[i] = keep ? 0.0f : l;
                    o2[i] = keep ? 0.0f : r;   o3[i] = r;
                }
                break;
            }
            case NodeType::joinLR:
                for (int i = 0; i < n; ++i) { o0[i] = aL[i]; o1[i] = bR[i]; }
                break;
            case NodeType::splitMS:
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (aL[i] + aR[i]), s = 0.5f * (aL[i] - aR[i]);
                    o0[i] = o1[i] = m;
                    o2[i] = o3[i] = s;
                }
                break;
            case NodeType::joinMS:
                for (int i = 0; i < n; ++i)
                {
                    const float m = 0.5f * (aL[i] + aR[i]), s = 0.5f * (bL[i] + bR[i]);
                    o0[i] = m + s; o1[i] = m - s;
                }
                break;
            case NodeType::gain:
                for (int i = 0; i < n; ++i) { const float g = sA.getNextValue(); o0[i] = aL[i] * g; o1[i] = aR[i] * g; }
                break;
            case NodeType::pan:
                for (int i = 0; i < n; ++i)
                {
                    const float p = sA.getNextValue();
                    const float a = std::abs (p) * juce::MathConstants<float>::halfPi;
                    const float keep = std::cos (a), move = std::sin (a);
                    if (p >= 0.0f) { o0[i] = aL[i] * keep; o1[i] = aR[i] + aL[i] * move; }
                    else           { o1[i] = aR[i] * keep; o0[i] = aL[i] + aR[i] * move; }
                }
                break;
            case NodeType::width:
                for (int i = 0; i < n; ++i)
                {
                    const float w = sA.getNextValue();
                    const float m = 0.5f * (aL[i] + aR[i]), s = 0.5f * (aL[i] - aR[i]) * w;
                    o0[i] = m + s; o1[i] = m - s;
                }
                break;
            case NodeType::mono:
                for (int i = 0; i < n; ++i) o0[i] = o1[i] = 0.5f * (aL[i] + aR[i]);
                break;
            case NodeType::swapLR:
                for (int i = 0; i < n; ++i) { o0[i] = aR[i]; o1[i] = aL[i]; }
                break;
            case NodeType::invert:
            {
                const int which = (int) std::round (eff (0) * 2.0f);
                const float gl = which != 1 ? -1.0f : 1.0f, gr = which != 0 ? -1.0f : 1.0f;
                for (int i = 0; i < n; ++i) { o0[i] = aL[i] * gl; o1[i] = aR[i] * gr; }
                break;
            }
            case NodeType::mix:
                for (int i = 0; i < n; ++i)
                {
                    const float m = sA.getNextValue();
                    o0[i] = aL[i] * (1.0f - m) + bL[i] * m;
                    o1[i] = aR[i] * (1.0f - m) + bR[i] * m;
                }
                break;
            case NodeType::filter:
            {
                for (int i = 0; i < n; ++i) { o0[i] = aL[i]; o1[i] = aR[i]; }
                if (lowOn)  { filters[0].process (o0, n); filters[1].process (o1, n); }
                if (highOn) { filters[2].process (o0, n); filters[3].process (o1, n); }
                break;
            }
            case NodeType::plugin:      // empty slot: straight through
            case NodeType::audioIn:
            case NodeType::audioOut:
            default:
                for (int i = 0; i < n; ++i) { o0[i] = aL[i]; o1[i] = aR[i]; }
                break;
        }
    }

public:
    void processBlockBypassed (juce::AudioBuffer<float>& buf, juce::MidiBuffer& m) override
    {
        const int n = buf.getNumSamples();
        if (type == NodeType::multiband)
        {
            // bypassed: everything comes out unsplit, on Mix and on the first band (for patches that only use the bands)
            for (int c = 2; c < 10; ++c) buf.addFrom (c & 1, 0, buf, c, 0, n);
            for (int side = 0; side < 2; ++side) buf.copyFrom (8 + side, 0, buf, side, 0, n);
            for (int c = 2; c < 8; ++c) buf.clear (c, 0, n);
            return;
        }
        if (type != NodeType::mixer) { SimpleProcessor::processBlockBypassed (buf, m); return; }
        // a bypassed Mixer still adds its inputs together, at 0 dB
        for (int c = 2; c < getTotalNumInputChannels(); ++c)
            buf.addFrom (c & 1, 0, buf, c, 0, n);
    }

private:
    int tempChannels() const { return juce::jmax (4, getTotalNumInputChannels()); }

    // Input 0 (All) feeds every band; inputs 1..4 feed only their own band. Outputs: the bands, then their sum.
    void splitBands (juce::AudioBuffer<float>& buf, int n)
    {
        const float hz[3] = { value (1), value (2), value (3) };
        const int bands = NodeSpecs::bandCount (eff (0));
        if (bandBuf.getNumSamples() < n) bandBuf.setSize (8, n, false, false, true);
        for (int c = 0; c < getTotalNumOutputChannels(); ++c) buf.clear (c, 0, n);
        for (int k = 0; k < 5; ++k)
        {
            // an input nobody uses costs nothing (it keeps ringing out for two seconds)
            if (juce::jmax (temp.getMagnitude (k * 2, 0, n), temp.getMagnitude (k * 2 + 1, 0, n)) > 0.0f) hold[(size_t) k] = (int) (sampleRate * 2.0);
            if (hold[(size_t) k] <= 0) continue;
            hold[(size_t) k] -= n;
            const float* in[2] = { temp.getReadPointer (k * 2), temp.getReadPointer (k * 2 + 1) };
            splitters[(size_t) k].process (in, bandBuf.getArrayOfWritePointers(), n, bands, hz);
            for (int b = 0; b < 4; ++b)
                if (k == 0 || k == b + 1)
                    for (int side = 0; side < 2; ++side)
                    {
                        buf.addFrom (b * 2 + side, 0, bandBuf, b * 2 + side, 0, n);
                        buf.addFrom (8 + side, 0, bandBuf, b * 2 + side, 0, n);
                    }
        }
    }

    void mixChannels (juce::AudioBuffer<float>& buf, int n)
    {
        buf.clear (0, 0, n);
        buf.clear (1, 0, n);
        for (int c = 0; c < NodeSpecs::mixerMaxChannels; ++c)
        {
            auto& g = mixGain[(size_t) c];
            auto& gt = gate[(size_t) c];
            float pk = 0.0f;
            const float g0 = std::sin (gt.pos * juce::MathConstants<float>::halfPi);
            gt.pos = juce::jlimit (0.0f, 1.0f, gt.pos + gt.step * (float) n);
            const float g1 = std::sin (gt.pos * juce::MathConstants<float>::halfPi);
            channelOpen[(size_t) c].store (gt.pos, std::memory_order_relaxed);
            for (int side = 0; side < 2; ++side)
            {
                auto* d = temp.getWritePointer (c * 2 + side);
                g[(size_t) side].applyGain (d, n);
                if (g0 != 1.0f || g1 != 1.0f) applyRamp (d, n, g0, g1);
                buf.addFrom (side, 0, d, n);
                pk = juce::jmax (pk, temp.getMagnitude (c * 2 + side, 0, n));
            }
            if (! std::isfinite (pk)) pk = 0.0f;
            auto& store = channelPeak[(size_t) c];
            store.store (juce::jmax (store.load (std::memory_order_relaxed), pk), std::memory_order_relaxed);
        }
    }

    static void applyRamp (float* d, int n, float a, float b) { for (int i = 0; i < n; ++i) d[i] *= a + (b - a) * (float) (i + 1) / (float) n; }

    // The LFO wired to a Mixer opens its channels one after the other. On the way down they leave in reverse,
    // or all stop together once it has passed its peak.
    struct Steps
    {
        bool wired = false, falling = false, rose = false;
        float v = 0.0f, low = 0.0f, peak = 0.0f;
        void follow (bool w, float x)
        {
            wired = w;
            if (! w) { *this = {}; return; }
            if (x <= 1.0e-4f || x < v - 0.5f) { falling = rose = false; low = peak = x; }      // over, or started again
            low = juce::jmin (low, x);
            if (x > low + 0.02f) rose = true;
            peak = juce::jmax (peak, x);
            if (rose && x < peak - 0.002f) falling = true;
            v = x;
        }
    } steps;
    struct Gate { float pos = 1.0f, step = 0.0f; };
    std::array<Gate, NodeSpecs::mixerMaxChannels> gate {};
    void updateGate (int c, int channels)
    {
        auto& g = gate[(size_t) c];
        const bool together = norm[(size_t) NodeSpecs::mixerFall].load() > 0.5f;
        const float at = NodeSpecs::enterAt (norm[(size_t) NodeSpecs::mixerParam (c, 3)].load(), c, channels);
        const bool open = ! steps.wired || (steps.v > 1.0e-4f && steps.v >= at - 1.0e-3f && ! (together && steps.falling));
        // Fade shapes the entrance and the exit; stopping together is always instant (5 ms, so it doesn't click)
        const float fade = together && ! open ? 0.0f : NodeSpecs::fadeSeconds (norm[(size_t) NodeSpecs::mixerParam (c, 4)].load());
        g.step = (open ? 1.0f : -1.0f) / (float) (juce::jmax (0.005f, steps.wired ? fade : 0.0f) * sampleRate);
    }
public:
    std::array<std::atomic<float>, NodeSpecs::mixerMaxChannels> channelOpen {};      // 0..1, for the screen
private:
    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void reset() { z1 = z2 = 0.0f; }
        void set (bool highPass, double fs, double f)
        {
            const double w = juce::MathConstants<double>::twoPi * juce::jlimit (10.0, fs * 0.49, f) / fs;
            const double cw = std::cos (w), al = std::sin (w) / (2.0 * 0.7071);
            const double a0 = 1.0 + al;
            if (highPass) { b0 = (float) ((1 + cw) / 2 / a0); b1 = (float) (-(1 + cw) / a0); b2 = b0; }
            else          { b0 = (float) ((1 - cw) / 2 / a0); b1 = (float) ((1 - cw) / a0);    b2 = b0; }
            a1 = (float) (-2 * cw / a0); a2 = (float) ((1 - al) / a0);
        }
        void process (float* d, int n)
        {
            for (int i = 0; i < n; ++i)
            {
                const float x = d[i], y = b0 * x + z1;
                z1 = b1 * x - a1 * y + z2;
                z2 = b2 * x - a2 * y;
                d[i] = y;
            }
            if (! std::isfinite (z1) || ! std::isfinite (z2)) reset();
        }
    };

    void syncTargets (bool snap)
    {
        float target = 1.0f;
        switch (type)
        {
            case NodeType::gain:  { const float db = value (0); target = db <= -99.0f ? 0.0f : juce::Decibels::decibelsToGain (db); break; }
            case NodeType::pan:   target = value (0); break;
            case NodeType::width: target = value (0); break;
            case NodeType::mix:   target = value (0); break;
            case NodeType::filter:
            {
                const float lo = eff (0), hi = eff (1);
                lowOn = lo >= 0.005f; highOn = hi <= 0.995f;
                if (lo != lastLow)  { lastLow = lo;  const float f = value (0); filters[0].set (true,  sampleRate, f); filters[1].set (true,  sampleRate, f); }
                if (hi != lastHigh) { lastHigh = hi; const float f = value (1); filters[2].set (false, sampleRate, f); filters[3].set (false, sampleRate, f); }
                return;
            }
            case NodeType::mixer:
            {
                const int channels = NodeSpecs::mixerChannels (norm[0].load());
                steps.follow (ctrlWired[0].load(), ctrl (0));
                for (int c = 0; c < NodeSpecs::mixerMaxChannels; ++c)
                {
                    const float db = value (NodeSpecs::mixerParam (c, 0)), b = value (NodeSpecs::mixerParam (c, 1));
                    const bool on = c < channels && eff (NodeSpecs::mixerParam (c, 2)) > 0.5f;
                    updateGate (c, channels);
                    const float g = ! on || db <= -99.0f ? 0.0f : juce::Decibels::decibelsToGain (db);
                    const float t[2] = { g * juce::jmin (1.0f, 1.0f - b), g * juce::jmin (1.0f, 1.0f + b) };
                    for (int side = 0; side < 2; ++side)
                    {
                        auto& m = mixGain[(size_t) c][(size_t) side];
                        if (snap) m.setCurrentAndTargetValue (t[side]); else m.setTargetValue (t[side]);
                    }
                }
                return;
            }
            default: return;
        }
        if (snap) sA.setCurrentAndTargetValue (target);
        else      sA.setTargetValue (target);
    }

    juce::AudioBuffer<float> temp;
    juce::LinearSmoothedValue<float> sA, sB;
    std::array<Biquad, 4> filters;
    std::array<BandSplitter, 5> splitters;
    std::array<int, 5> hold {};
    juce::AudioBuffer<float> bandBuf;
    std::array<std::array<juce::LinearSmoothedValue<float>, 2>, NodeSpecs::mixerMaxChannels> mixGain;
    bool lowOn = false, highOn = false;
    float lastLow = -1.0f, lastHigh = -1.0f;
};
