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
// One per wire: carries a stereo pair with its own gain and a level reading for the glow.
class WireProcessor : public SimpleProcessor
{
public:
    WireProcessor() : SimpleProcessor (makeBuses (1, 1)) {}

    std::atomic<float> gainDb { 0.0f };
    std::atomic<float> peak { 0.0f };

    void prepareToPlay (double sr, int) override
    {
        smoothed.reset (sr, 0.03);
        smoothed.setCurrentAndTargetValue (toLinear (gainDb.load()));
    }

    void processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&) override
    {
        smoothed.setTargetValue (toLinear (gainDb.load()));
        const int n = buf.getNumSamples();
        auto* l = buf.getWritePointer (0);
        auto* r = buf.getWritePointer (1);
        float pk = 0.0f;
        if (smoothed.isSmoothing())
        {
            for (int i = 0; i < n; ++i)
            {
                const float g = smoothed.getNextValue();
                l[i] *= g; r[i] *= g;
                pk = juce::jmax (pk, std::abs (l[i]), std::abs (r[i]));
            }
        }
        else
        {
            const float g = smoothed.getTargetValue();
            if (g != 1.0f) buf.applyGain (g);
            pk = juce::jmax (buf.getMagnitude (0, 0, n), buf.getMagnitude (1, 0, n));
        }
        if (! std::isfinite (pk)) pk = 0.0f;
        peak.store (juce::jmax (peak.load (std::memory_order_relaxed), pk), std::memory_order_relaxed);
    }

private:
    static float toLinear (float db) { return db <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (db); }
    juce::LinearSmoothedValue<float> smoothed;
};

//==============================================================================
// Split / Join / Gain / Pan / Width / Mono / Swap / Invert / Mix / Filter, plus the
// pass-through used for an empty plugin slot.
class UtilityProcessor : public SimpleProcessor
{
public:
    static constexpr int maxParams = 3;

    explicit UtilityProcessor (NodeType t)
        : SimpleProcessor (makeBuses (NodeSpecs::get (t).inputs.size(), NodeSpecs::get (t).outputs.size())),
          type (t), spec (NodeSpecs::get (t))
    {
        for (int i = 0; i < maxParams; ++i)
            norm[(size_t) i].store (i < (int) spec.params.size() ? spec.params[(size_t) i].defaultNorm : 0.0f);
    }

    const NodeType type;
    const NodeSpec& spec;
    std::array<std::atomic<float>, maxParams> norm;

    float value (int i) const { return spec.params[(size_t) i].toValue (norm[(size_t) i].load()); }

    void prepareToPlay (double sr, int block) override
    {
        sampleRate = sr;
        temp.setSize (4, juce::jmax (1, block));
        for (auto* s : { &sA, &sB })
            s->reset (sr, 0.03);
        lastLow = lastHigh = -1.0f;
        for (auto& f : filters) f.reset();
        syncTargets (true);
    }

    void processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&) override
    {
        const int n = buf.getNumSamples();
        if (temp.getNumSamples() < n) temp.setSize (4, n, false, false, true);

        const int inCh = getTotalNumInputChannels();
        for (int c = 0; c < inCh && c < 4; ++c)
            temp.copyFrom (c, 0, buf, c, 0, n);

        syncTargets (false);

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
                const bool keep = norm[0].load() > 0.5f;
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
                const int which = (int) std::round (norm[0].load() * 2.0f);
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
                const float lo = norm[0].load(), hi = norm[1].load();
                lowOn = lo >= 0.005f; highOn = hi <= 0.995f;
                if (lo != lastLow)  { lastLow = lo;  const float f = value (0); filters[0].set (true,  sampleRate, f); filters[1].set (true,  sampleRate, f); }
                if (hi != lastHigh) { lastHigh = hi; const float f = value (1); filters[2].set (false, sampleRate, f); filters[3].set (false, sampleRate, f); }
                return;
            }
            default: return;
        }
        if (snap) sA.setCurrentAndTargetValue (target);
        else      sA.setTargetValue (target);
    }

    double sampleRate = 48000.0;
    juce::AudioBuffer<float> temp;
    juce::LinearSmoothedValue<float> sA, sB;
    std::array<Biquad, 4> filters;
    bool lowOn = false, highOn = false;
    float lastLow = -1.0f, lastHigh = -1.0f;
};
