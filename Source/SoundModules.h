#pragma once
#include "UtilityProcessors.h"
#include "Filters.h"
#include <juce_dsp/juce_dsp.h>

//==============================================================================
// Saw, Triangle, Square and Noise: played by the track's notes, by a Gate wire, or always on.
// The oscillators are band-limited (PolyBLEP / PolyBLAMP) and generated at up to 8x the sample rate.
class SoundProcessor : public UtilityProcessor
{
public:
    static constexpr int maxNotes = 8, maxVoices = 16;
    explicit SoundProcessor (NodeType t) : UtilityProcessor (t) {}
    bool acceptsMidi() const override { return true; }

    std::atomic<int> playing { 0 };       // for the screen: 0 silent, 1 waiting for its start, 2 sounding

    void prepareToPlay (double sr, int block) override
    {
        UtilityProcessor::prepareToPlay (sr, block);
        for (int k = 1; k <= 3; ++k)
        {
            os[(size_t) k] = std::make_unique<juce::dsp::Oversampling<float>> (2, k, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
            os[(size_t) k]->initProcessing ((size_t) juce::jmax (block, tickLen * maxTicks));
        }
        for (auto& n : notes) n = {};
        for (auto& p : pink) p.fill (0.0f);
        brown.fill (0.0f);
        gateWas = always = false;
        first = true;
    }

    void processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi) override
    {
        juce::ScopedNoDenormals nd;
        const int n = buf.getNumSamples();
        buf.clear();
        const bool isNoise = type == NodeType::noise;
        const int q = isNoise || quality == nullptr ? 0 : quality->now();
        if (q != lastQuality) { if (q > 0 && os[(size_t) q] != nullptr) os[(size_t) q]->reset(); lastQuality = q; }
        const int factor = 1 << q;
        rate = sampleRate * factor;

        juce::dsp::AudioBlock<float> base (buf);
        float* L = buf.getWritePointer (0);
        float* R = buf.getWritePointer (1);
        if (q > 0)
        {
            auto up = os[(size_t) q]->processSamplesUp (base);      // silent: the sound is written straight into it
            L = up.getChannelPointer (0); R = up.getChannelPointer (1);
            juce::FloatVectorOperations::clear (L, (int) up.getNumSamples());
            juce::FloatVectorOperations::clear (R, (int) up.getNumSamples());
        }

        auto it = midi.begin();
        for (int pos = 0, k = 0; pos < n; pos += tickLen, ++k)
        {
            tick = juce::jmin (k, maxTicks - 1);
            const int len = juce::jmin (tickLen, n - pos);
            const bool gated = ctrlWired[0].load();
            while (it != midi.end() && (*it).samplePosition < pos + len) { handle ((*it).getMessage(), gated); ++it; }
            handleGate (gated);
            handleAlways (gated);
            if (isNoise) renderNoise (L + pos, R + pos, len);
            else         renderOsc (L + pos * factor, R + pos * factor, len * factor, len);
        }
        if (q > 0) os[(size_t) q]->processSamplesDown (base);

        int state = 0;
        for (auto& nt : notes) if (nt.active) state = juce::jmax (state, nt.wait > 0.0 ? 1 : 2);
        playing.store (state, std::memory_order_relaxed);
    }

    // switched off: silent, and quiet again when it comes back
    void processBlockBypassed (juce::AudioBuffer<float>& buf, juce::MidiBuffer&) override
    {
        buf.clear();
        for (auto& n : notes) n.active = false;
        gateWas = always = false;
        playing = 0;
    }

    std::atomic<double> bpm { 120.0 };

private:
    struct Note
    {
        bool active = false, releasing = false;
        int key = 0;
        float vel = 1.0f, env = 0.0f;
        double wait = 0.0;                  // samples until it starts
        juce::uint32 age = 0;
        std::array<double, maxVoices> phase {};
    };

    int P (int osc, int nz) const { return type == NodeType::noise ? nz : osc; }

    void handle (const juce::MidiMessage& m, bool gated)
    {
        if (m.isPitchWheel()) bend = (float) (m.getPitchWheelValue() - 8192) / 8192.0f * 2.0f;
        else if (m.isNoteOn())
        {
            lastKey = m.getNoteNumber();
            if (! gated && ! always) noteOn (lastKey, m.getFloatVelocity(), true);
        }
        else if (gated || always) return;
        else if (m.isNoteOff()) noteOff (m.getNoteNumber());
        else if (m.isAllNotesOff() || m.isAllSoundOff()) noteOff (-1);
    }

    void handleGate (bool gated)
    {
        const bool g = gated && ctrl (0) > 0.5f;
        if (g && ! gateWas) { noteOff (-1); noteOn (lastKey, 1.0f, true); }
        if (! g && gateWas) noteOff (-1);
        gateWas = g;
    }

    void handleAlways (bool gated)
    {
        const bool a = ! gated && norm[(size_t) P (NodeSpecs::oPlay, NodeSpecs::nPlay)].load() > 0.5f;
        if (a && ! always) { noteOff (-1); always = true; noteOn (48, 1.0f, false); }
        if (! a && always) { always = false; noteOff (-1); }
    }

    void noteOn (int key, float vel, bool delayed)
    {
        const bool mono = type != NodeType::noise && ctrlWired[1].load();      // a Pitch wire plays one note at a time
        Note* s = nullptr;
        for (auto& n : notes) if (n.active && (mono || n.key == key)) { s = &n; break; }
        if (s == nullptr) for (auto& n : notes) if (! n.active) { s = &n; break; }
        if (s == nullptr) { s = &notes[0]; for (auto& n : notes) if (n.age < s->age) s = &n; }
        const bool fresh = ! s->active;
        const int step = juce::jlimit (0, 5, juce::roundToInt (norm[(size_t) P (NodeSpecs::oStart, NodeSpecs::nStart)].load() * 5.0f));
        s->active = true; s->releasing = false;
        s->key = key; s->vel = vel; s->age = ++ages;
        s->wait = delayed ? NodeSpecs::startBeats[step] * 60.0 / juce::jmax (20.0, bpm.load()) * sampleRate : 0.0;
        if (fresh || s->wait > 0.0)
        {
            s->env = 0.0f;
            for (auto& p : s->phase) p = random.nextDouble();
            if (type != NodeType::noise && voiceCount() == 1) s->phase[0] = 0.5;      // one voice always starts the same way
        }
    }

    void noteOff (int key)
    {
        for (auto& n : notes)
            if (n.active && (key < 0 || n.key == key))
            {
                if (n.wait > 0.0) n.active = false;       // let go before its start: it never comes in
                n.releasing = true;
            }
    }

    int voiceCount() const { return juce::roundToInt (value (NodeSpecs::oVoices)); }

    static float blep (double t, double dt)      // step of +2
    {
        if (t < dt)       { const double x = t / dt;         return (float) (x + x - x * x - 1.0); }
        if (t > 1.0 - dt) { const double x = (t - 1.0) / dt; return (float) (x * x + x + x + 1.0); }
        return 0.0f;
    }
    static float blamp (double t, double dt)     // corner: slope grows by 1 per sample
    {
        double x = 1.0;
        if (t < dt)            x = t / dt;
        else if (t > 1.0 - dt) x = (1.0 - t) / dt;
        const double y = 1.0 - x;
        return (float) (y * y * y / 6.0);
    }
    static double wrap (double x) { return x >= 1.0 ? x - 1.0 : x < 0.0 ? x + 1.0 : x; }

    // Fold: pushes the wave through a sine, so its tips fold back
    struct Folder
    {
        float mix = 0.0f, g = 1.0f;
        void set (float amount) { mix = juce::jmin (1.0f, amount * 10.0f); g = juce::MathConstants<float>::halfPi * (1.0f + amount * 7.0f); }
        float run (float x) const { return mix <= 0.0f ? x : x + (sine (g * x) - x) * mix; }
        float slope (float x) const { return mix <= 0.0f ? 1.0f : 1.0f - mix + mix * g * std::cos (g * x); }
        static float sine (float x)
        {
            x *= 0.31830988618f;                       // in half turns
            const float r = std::nearbyint (x);
            const float y = (x - r) * juce::MathConstants<float>::pi, y2 = y * y;       // -pi/2 .. pi/2
            const float s = y * (1.0f + y2 * (-1.6666657e-1f + y2 * (8.3330255e-3f + y2 * (-1.9807414e-4f + y2 * 2.6019031e-6f))));
            return ((int) r & 1) != 0 ? -s : s;
        }
    };

    struct Env { float attackStep, releaseMul; };
    Env envelope (int a, int r) const
    {
        return { 1.0f / (float) (juce::jmax (0.001f, value (a)) * rate), (float) std::exp (std::log (0.0001) / (juce::jmax (0.005f, value (r)) * rate)) };
    }
    static bool advance (Note& n, const Env& e)
    {
        if (n.releasing) { n.env *= e.releaseMul; if (n.env < 0.0001f) { n.active = false; return false; } }
        else n.env = juce::jmin (1.0f, n.env + e.attackStep);
        return true;
    }

    void renderOsc (float* L, float* R, int count, int baseCount)
    {
        using namespace NodeSpecs;
        const int voices = juce::jlimit (1, maxVoices, voiceCount());
        const float detune = eff (oDetune), stereo = eff (oStereo);
        const float cents = 60.0f * std::pow (detune, 1.6f), scale = 0.5f / std::sqrt ((float) voices);
        std::array<double, maxVoices> ratio {};
        std::array<float, maxVoices> gl {}, gr {};
        for (int k = 0; k < voices; ++k)
        {
            const float o = voices == 1 ? 0.0f : 2.0f * (float) k / (float) (voices - 1) - 1.0f;
            ratio[(size_t) k] = std::pow (2.0, o * cents / 1200.0);
            const float a = (o * stereo + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
            gl[(size_t) k] = juce::jmin (1.0f, std::cos (a) * juce::MathConstants<float>::sqrt2) * scale;
            gr[(size_t) k] = juce::jmin (1.0f, std::sin (a) * juce::MathConstants<float>::sqrt2) * scale;
        }

        // these glide over 3 ms or so, also when an LFO moves them
        const float target[3] = { eff (oShape), eff (oFold), value (oLevel) };
        const float follow = first ? 1.0f : 1.0f - (float) std::exp (-(double) baseCount / (sampleRate * 0.003));
        const float l0 = first ? target[2] : smooth[2];
        for (int k = 0; k < 3; ++k) smooth[k] += (target[k] - smooth[k]) * follow;
        first = false;
        const float l1 = smooth[2];
        Folder fold; fold.set (smooth[1]);

        const auto env = envelope (oAttack, oRelease);
        const auto rt = ratioOf (eff (oRatio));
        const bool wiredPitch = ctrlWired[1].load();
        const double semis = value (oSemi) + bend, hzOffset = value (oHz), mult = (double) rt.a / rt.b;
        const float jump = fold.run (1.0f), edge = fold.slope (1.0f), middle = fold.slope (0.0f);

        for (auto& n : notes)
        {
            if (! n.active) continue;
            int from = 0;
            if (n.wait > 0.0)
            {
                n.wait -= baseCount;
                if (n.wait > 0.0) continue;
                from = juce::jlimit (0, count - 1, (int) ((baseCount + n.wait) * count / baseCount));
                n.wait = 0.0;
            }
            const double note = wiredPitch ? (double) ctrl (1) : (double) n.key;
            const double hz = juce::jmax (0.0, 440.0 * std::pow (2.0, (note + semis - 69.0) / 12.0) * mult + hzOffset);
            const double inc = hz / rate;
            const float vel = 0.25f + 0.75f * n.vel;
            const float sh = juce::jlimit (0.0f, 1.0f, smooth[0]);

            for (int i = from; i < count; ++i)
            {
                if (! advance (n, env)) break;
                float l = 0.0f, r = 0.0f;
                for (int k = 0; k < voices; ++k)
                {
                    const double dt = juce::jmin (0.45, inc * ratio[(size_t) k]);
                    double& ph = n.phase[(size_t) k];
                    ph += dt; if (ph >= 1.0) ph -= 1.0;
                    float v;
                    if (type == NodeType::oscSquare)
                    {
                        const double pw = juce::jlimit (juce::jmin (0.5, dt * 2.0), juce::jmax (0.5, 1.0 - dt * 2.0), 0.03 + 0.94 * (double) sh);
                        v = (ph < pw ? 1.0f : -1.0f) + blep (ph, dt) - blep (wrap (ph - pw), dt) - (float) (2.0 * pw - 1.0);
                    }
                    else
                    {
                        const double a = juce::jlimit (juce::jmin (0.5, dt * 2.0), juce::jmax (0.5, 1.0 - dt * 2.0), 0.02 + 0.96 * (double) sh);
                        if (type == NodeType::oscSaw)
                        {
                            const float w = (float) (ph < a ? ph / a - 1.0 : (ph - a) / (1.0 - a));      // -1 .. 0 .. 1
                            const float m1 = (float) (dt / a), m2 = (float) (dt / (1.0 - a));            // slopes before and after the bend
                            v = fold.run (w) - jump * blep (ph, dt)
                              + (m2 - m1) * middle * blamp (wrap (ph - a), dt) + (m1 - m2) * edge * blamp (ph, dt);
                        }
                        else
                        {
                            const float w = (float) (ph < a ? 2.0 * ph / a - 1.0 : 1.0 - 2.0 * (ph - a) / (1.0 - a));
                            const float bend2 = (float) (2.0 * dt / a + 2.0 * dt / (1.0 - a)) * edge;
                            v = fold.run (w) + bend2 * (blamp (ph, dt) - blamp (wrap (ph - a), dt));
                        }
                    }
                    l += v * gl[(size_t) k];
                    r += v * gr[(size_t) k];
                }
                const float g = (l0 + (l1 - l0) * (float) i / (float) count) * n.env * vel;
                L[i] += l * g;
                R[i] += r * g;
            }
        }
    }

    float noiseSample (int c, int colour)
    {
        const float w = random.nextFloat() * 2.0f - 1.0f;
        if (colour == 0) return w * 0.5f;
        if (colour == 1)
        {
            auto& b = pink[(size_t) c];      // Paul Kellet's pink filter
            b[0] = 0.99886f * b[0] + w * 0.0555179f; b[1] = 0.99332f * b[1] + w * 0.0750759f; b[2] = 0.96900f * b[2] + w * 0.1538520f;
            b[3] = 0.86650f * b[3] + w * 0.3104856f; b[4] = 0.55000f * b[4] + w * 0.5329522f; b[5] = -0.7616f * b[5] - w * 0.0168980f;
            const float y = b[0] + b[1] + b[2] + b[3] + b[4] + b[5] + b[6] + w * 0.5362f;
            b[6] = w * 0.115926f;
            return y * 0.14f;
        }
        brown[(size_t) c] = brown[(size_t) c] * 0.996f + w * 0.06f;
        return brown[(size_t) c] * 0.7f;
    }

    void renderNoise (float* L, float* R, int count)
    {
        using namespace NodeSpecs;
        const auto env = envelope (nAttack, nRelease);
        const int colour = juce::roundToInt (eff (nColour) * 2.0f);
        const float stereo = eff (nStereo), l0 = first ? value (nLevel) : smooth[2];
        smooth[2] += (value (nLevel) - smooth[2]) * (first ? 1.0f : 1.0f - (float) std::exp (-(double) count / (sampleRate * 0.003)));
        first = false;
        bool any = false;
        for (auto& n : notes)
            if (n.active) { if (n.wait > 0.0) n.wait = juce::jmax (0.0, n.wait - count); any = any || n.wait <= 0.0; }
        if (! any) return;
        const float side = std::sin (stereo * juce::MathConstants<float>::halfPi), mid = std::cos (stereo * juce::MathConstants<float>::halfPi);
        for (int i = 0; i < count; ++i)
        {
            float g = 0.0f;
            for (auto& n : notes)        // several held notes don't make the noise louder
                if (n.active && n.wait <= 0.0 && advance (n, env)) g = juce::jmax (g, n.env * (0.25f + 0.75f * n.vel));
            g *= l0 + (smooth[2] - l0) * (float) i / (float) count;
            const float m = noiseSample (0, colour), a = noiseSample (1, colour), b = noiseSample (2, colour);
            L[i] = (m * mid + a * side) * g;
            R[i] = (m * mid + b * side) * g;
        }
    }

    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 4> os;
    std::array<Note, maxNotes> notes;
    std::array<std::array<float, 7>, 3> pink {};
    std::array<float, 3> brown {};
    juce::Random random;
    double rate = 48000.0;
    juce::uint32 ages = 0;
    int lastKey = 48, lastQuality = -1;
    float bend = 0.0f, smooth[3] {};
    bool gateWas = false, always = false, first = true;
};

//==============================================================================
// The five MultiFilter types. Its delay is always the same, whatever the oversampling, so nothing shifts when REAPER renders.
class MultiFilterProcessor : public UtilityProcessor
{
public:
    MultiFilterProcessor() : UtilityProcessor (NodeType::multiFilter) {}

    void prepareToPlay (double sr, int block) override
    {
        UtilityProcessor::prepareToPlay (sr, block);
        const size_t most = (size_t) juce::jmax (block, tickLen * maxTicks);
        total = 0;
        for (int k = 1; k <= 3; ++k)
        {
            os[(size_t) k] = std::make_unique<juce::dsp::Oversampling<float>> (2, k, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
            os[(size_t) k]->initProcessing (most);
            delay[(size_t) k] = juce::roundToInt (os[(size_t) k]->getLatencyInSamples());
            total = juce::jmax (total, delay[(size_t) k]);
        }
        dry.setSize (2, (int) most);
        for (auto& l : line) l.setSize (2, total + 1), l.clear();
        linePos[0] = linePos[1] = 0;
        for (auto& c : ch) c.reset();
        first = true; lastQuality = -1;
        setLatencySamples (total);
    }

    void processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&) override { run (buf, false); }
    void processBlockBypassed (juce::AudioBuffer<float>& buf, juce::MidiBuffer&) override { run (buf, true); }

private:
    void run (juce::AudioBuffer<float>& buf, bool bypassed)
    {
        using namespace NodeSpecs;
        juce::ScopedNoDenormals nd;
        const int n = buf.getNumSamples();
        for (int c = 0; c < 2; ++c) dry.copyFrom (c, 0, buf, c, 0, n);
        through (0, dry, n, total);
        if (bypassed) { for (int c = 0; c < 2; ++c) buf.copyFrom (c, 0, dry, c, 0, n); first = true; return; }

        const int q = quality == nullptr ? 2 : quality->now();
        if (q != lastQuality) { if (q > 0) os[(size_t) q]->reset(); line[1].clear(); lastQuality = q; }
        const int factor = 1 << q;
        const double rate = sampleRate * factor;
        through (1, buf, n, total - (q > 0 ? delay[(size_t) q] : 0));
        juce::dsp::AudioBlock<float> base (buf.getArrayOfWritePointers(), 2, (size_t) n);
        float* d[2] = { buf.getWritePointer (0), buf.getWritePointer (1) };
        if (q > 0) { auto up = os[(size_t) q]->processSamplesUp (base); d[0] = up.getChannelPointer (0); d[1] = up.getChannelPointer (1); }
        const float hp = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * Filters::acidFeedbackHpHz / rate));
        const float slow = (float) (1.0 - std::exp (-1.0 / (0.004 * rate))), glide = (float) (1.0 - std::exp (-(double) tickLen / (0.015 * sampleRate)));

        for (int i = 0; i < n; ++i)
        {
            if (i % tickLen == 0)
            {
                tick = juce::jmin (i / tickLen, maxTicks - 1);
                kind = juce::roundToInt (eff (fType) * 4.0f); mode = juce::roundToInt (eff (fMode) * 2.0f); slope = juce::roundToInt (eff (fSlope) * 2.0f);
                // Moved by hand, a macro or automation, a knob arrives in steps (once per mouse move or block): those are smoothed
                // over about 15 ms, or a sweep sounds grainy. What the wires add is already fine enough and stays quick.
                static constexpr int which[4] = { fCutoff, fReso, fDrive, fMix };
                std::array<float, 4> v;
                for (size_t k = 0; k < 4; ++k)
                {
                    const float n = norm[(size_t) which[k]].load (std::memory_order_relaxed);
                    hand[k] = first ? n : hand[k] + (n - hand[k]) * glide;
                    v[k] = juce::jlimit (0.0f, 1.0f, hand[k] + modOnly (which[k]));
                }
                goal = { std::log2 (spec.params[(size_t) fCutoff].toValue (v[0])), v[1], spec.params[(size_t) fDrive].toValue (v[2]), v[3] };
                if (first) { now = goal; first = false; }
            }
            for (size_t k = 0; k < 4; ++k) now[k] += (goal[k] - now[k]) * (k == 3 ? 0.004f : 0.06f);
            mixes[(size_t) i] = now[3];
            const double fc = juce::jmin (std::pow (2.0, (double) now[0]), rate * 0.45);
            const float g = (float) std::tan (juce::MathConstants<double>::pi * fc / rate);
            if (kind == Filters::acid) { const float a = Filters::acidA ((float) fc, rate); diode.set (a, Filters::acidK ((float) fc, now[1], a)); }
            const float dg = juce::Decibels::decibelsToGain (now[2]), comp = 1.2f / std::sqrt (dg);
            for (size_t c = 0; c < 2; ++c)
                for (int k = i * factor; k < (i + 1) * factor; ++k)
                {
                    float x = d[c][k];
                    if (now[2] > 0.05f) x = ch[c].drive.run (x * dg) * comp;
                    else ch[c].drive.follow (x);
                    d[c][k] = ch[c].process (x, kind, mode, slope, g, now[1], diode, hp, slow);
                }
        }
        if (q > 0) os[(size_t) q]->processSamplesDown (base);
        for (int c = 0; c < 2; ++c)
        {
            auto* w = buf.getWritePointer (c);
            auto* x = dry.getReadPointer (c);
            for (int i = 0; i < n; ++i) w[i] = x[i] + (w[i] - x[i]) * mixes[(size_t) i];
        }
    }

    void through (size_t which, juce::AudioBuffer<float>& b, int n, int samples)      // plain delay
    {
        auto& l = line[which];
        const int size = l.getNumSamples();
        int pos = linePos[which];
        for (int c = 0; c < 2; ++c)
        {
            auto* x = b.getWritePointer (c);
            auto* m = l.getWritePointer (c);
            pos = linePos[which];
            for (int i = 0; i < n; ++i)
            {
                m[pos] = x[i];
                int rd = pos - samples; if (rd < 0) rd += size;
                x[i] = m[rd];
                if (++pos >= size) pos = 0;
            }
        }
        linePos[which] = pos;
    }

    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 4> os;
    std::array<int, 4> delay {};
    std::array<juce::AudioBuffer<float>, 2> line;
    std::array<int, 2> linePos {};
    juce::AudioBuffer<float> dry;
    std::array<Filters::Channel, 2> ch;
    Filters::DiodeCoeffs diode;
    std::array<float, 4> goal {}, now {}, hand {};
    std::array<float, (size_t) (tickLen * maxTicks)> mixes {};
    int total = 0, lastQuality = -1, kind = 2, mode = 0, slope = 2;
    bool first = true;
};

//==============================================================================
// Control modules: they make no sound, only signals.
class ControlProcessor : public UtilityProcessor
{
public:
    explicit ControlProcessor (NodeType t) : UtilityProcessor (t) { ensureControlStorage(); }
    void prepareToPlay (double, int) override { wasPlaying = open = false; env = 0.0f; }       // so a render starts it too
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}

    // a line from 0 to 1, bent: 0.5 = straight, below = early, above = late
    static float bend (float t, float b)
    {
        const float k = (b - 0.5f) * 16.0f;
        return std::abs (k) < 0.02f ? t : (std::exp (k * t) - 1.0f) / (std::exp (k) - 1.0f);
    }

    // the LFO's shape at t = 0..1
    static float shapeAt (const UtilityProcessor& u, float t, float peak)
    {
        using namespace NodeSpecs;
        t = juce::jlimit (0.0f, 1.0f, t);
        switch (juce::roundToInt (u.norm[rShape].load() * 3.0f))
        {
            case 0:  peak = juce::jlimit (0.01f, 0.99f, peak); return t < peak ? t / peak : (1.0f - t) / (1.0f - peak);
            case 1:  return t;
            case 2:  return 1.0f - t;
            default:
            {
                if (const int n = juce::roundToInt (u.norm[rCount].load() * (float) maxShapePts); n >= 2)
                {
                    auto pt = [&u] (int k, int what) { return u.norm[(size_t) (rShapePts + k * 3 + what)].load (std::memory_order_relaxed); };
                    int k = 0;
                    while (k < n - 2 && t >= pt (k + 1, 0)) ++k;
                    const float x0 = pt (k, 0), x1 = pt (k + 1, 0), y0 = pt (k, 1), y1 = pt (k + 1, 1);
                    return y0 + (y1 - y0) * bend (x1 - x0 < 1.0e-5f ? 1.0f : juce::jlimit (0.0f, 1.0f, (t - x0) / (x1 - x0)), pt (k, 2));
                }
                const float x = t * (float) (rampPoints - 1);
                const int i = juce::jlimit (0, rampPoints - 2, (int) x);
                const float a = u.norm[(size_t) (rPoints + i)].load(), b = u.norm[(size_t) (rPoints + i + 1)].load();
                return a + (b - a) * (x - (float) i);
            }
        }
    }

    std::atomic<float> position { -1.0f };       // where the LFO is (0..1), -1 = waiting
    std::atomic<float> levelNow { 0.0f };        // the track's audio, for the screen
    std::atomic<bool> tryIt { false };           // the play button

    void computeSignals (const NoteTicks& nt, int ticks, int samples, double rate, double bpm, bool bypassed) override
    {
        using namespace NodeSpecs;
        auto out = [this] (int port, int k) -> float& { return outBuf[(size_t) (port * maxTicks + k)]; };
        const double tickSec = (double) tickLen / rate, lastSec = (double) (samples - (ticks - 1) * tickLen) / rate;
        if (type == NodeType::notes)
        {
            for (int k = 0; k < ticks; ++k)
            {
                tick = k;
                const float goal = nt.pitch[(size_t) k], glide = value (0);
                // no glide from a note that was already over
                if (glide <= 0.0f || ! started || nt.first[(size_t) k]) pitch = goal;
                else pitch += (goal - pitch) * (float) (1.0 - std::exp (-tickSec / (glide * 0.25)));
                if (nt.on[(size_t) k]) started = true;
                out (0, k) = ! bypassed && nt.held[(size_t) k] > 0 ? 1.0f : 0.0f;
                out (1, k) = pitch;
                out (2, k) = bypassed ? 0.0f : nt.velocity[(size_t) k];
            }
            return;
        }

        const bool every = norm[rRestart].load() > 0.5f, wired = ctrlWired[0].load(), test = tryIt.exchange (false);
        const int mode = wired ? (int) startNotes : rampStart (norm[rStart].load());       // the Trigger pin comes first
        const bool follows = mode == startPlay || mode == startBars;
        if (follows && wasPlaying && ! nt.playing) { running = false; done = true; pulse = 0.0; }     // stopped: back to 0
        if (test) start();
        if (mode == startPlay && nt.playing && ! wasPlaying) start();
        wasPlaying = nt.playing;
        const float threshold = juce::Decibels::decibelsToGain (rampLevelDb (norm[rLevel].load()));
        const float fall = (float) std::exp (-tickSec / 0.05);
        const double beatsPerSec = juce::jmax (20.0, bpm) / 60.0;
        for (int k = 0; k < ticks; ++k)
        {
            tick = k;
            env = juce::jmax (nt.level[(size_t) k], env * fall);
            if (mode == startPlay) held = nt.playing;
            else if (mode == startAudio)
            {
                // starts when the sound goes over the level; the next start needs 150 ms below half of it first
                if (env > threshold) { if (! open) start(); open = true; quiet = 0.0; }
                else if (env < threshold * 0.5f && (quiet += tickSec) > 0.15) open = false;
                held = open;
            }
            else if (mode == startBars)
            {
                held = nt.playing;
                if (nt.playing)
                {
                    // always where the project is, so it's right from any starting point and after every jump
                    const double beat = nt.beat + (double) (k * tickLen) / rate * beatsPerSec, period = rampBars (norm[rBars].load()) * nt.barBeats;
                    double since = std::fmod (std::round (nt.barStart / nt.barBeats) * nt.barBeats + (beat - nt.barStart), period);
                    if (since < 0.0) since += period;
                    if (period - since < 1.0e-6) since = 0.0;
                    const double len = norm[rSync].load() > 0.5f ? (double) value (rTime) * beatsPerSec : (double) value (rLength);
                    t = since / juce::jmax (0.001, len);
                    if (t < 1.0) { running = true; done = false; }
                    else         { if (running || ! done) pulse = 0.02; running = false; done = true; }
                }
            }
            else if (wired)
            {
                const bool g = ctrl (0) > 0.5f;
                if (g && ! held) start();
                held = g;
            }
            else
            {
                if (nt.first[(size_t) k] || (every && nt.on[(size_t) k])) start();
                held = nt.held[(size_t) k] > 0;
            }
            float v = 0.0f, end = 0.0f;
            if (running)
            {
                v = shapeAt (*this, (float) t, eff (rPeak));
                const double sec = norm[rSync].load() > 0.5f ? (double) value (rTime) : (double) value (rLength) * 60.0 / juce::jmax (20.0, bpm);
                t += (k == ticks - 1 ? lastSec : tickSec) / juce::jmax (0.001, sec);
                if (t >= 1.0) { running = false; done = true; pulse = 0.02; }
            }
            else if (done)
            {
                pulse -= tickSec;
                end = held || pulse > 0.0 ? 1.0f : 0.0f;
                // it keeps its last value while the note is held, then goes back to 0 (over 10 ms, so nothing clicks)
                v = held ? shapeAt (*this, 1.0f, eff (rPeak)) : juce::jmax (0.0f, last - (float) (tickSec / 0.01));
                if (! held && v <= 0.0f && pulse <= 0.0) done = false;
            }
            last = v;
            out (0, k) = bypassed ? 0.0f : v;
            out (1, k) = bypassed ? 0.0f : end;
        }
        levelNow.store (env, std::memory_order_relaxed);
        position.store (running ? (float) t : done && held ? 1.0f : -1.0f, std::memory_order_relaxed);
    }

private:
    void start() { running = true; done = false; t = 0.0; }
    bool running = false, done = false, held = false, started = false, wasPlaying = false, open = false;
    double t = 0.0, pulse = 0.0, quiet = 0.0;
    float env = 0.0f, last = 0.0f, pitch = 60.0f;
};

inline std::unique_ptr<UtilityProcessor> makeUtility (NodeType t)
{
    switch (t)
    {
        case NodeType::oscSaw: case NodeType::oscTriangle: case NodeType::oscSquare: case NodeType::noise: return std::make_unique<SoundProcessor> (t);
        case NodeType::multiFilter: return std::make_unique<MultiFilterProcessor>();
        case NodeType::ramp: case NodeType::notes: return std::make_unique<ControlProcessor> (t);
        default: return std::make_unique<UtilityProcessor> (t);
    }
}
