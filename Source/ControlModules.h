#pragma once
#include "SoundModules.h"

//==============================================================================
// LFO, ADSR, Sequencer and Gate. Like the LFO Ramp they work in ticks of 16 samples, right before the audio.
class SignalProcessor : public UtilityProcessor
{
public:
    explicit SignalProcessor (NodeType t) : UtilityProcessor (t) { ensureControlStorage(); }

    std::atomic<float> position { -1.0f };       // where it is, for the screen. -1 = waiting
    std::atomic<float> levelNow { 0.0f };        // the track's audio
    std::atomic<float> outNow { 0.0f };
    std::atomic<bool> tryIt { false };           // the play button

    // the same number in always gives the same "random" number out, so a render sounds like what was heard
    static float chanceAt (juce::int64 n, float seed, int lane = 0)
    {
        auto x = (juce::uint64) n * 0x9E3779B97F4A7C15ull + (juce::uint64) juce::roundToInt (seed * 1.0e6f) * 0xBF58476D1CE4E5B9ull + (juce::uint64) lane * 0x94D049BB133111EBull;
        x ^= x >> 30; x *= 0xBF58476D1CE4E5B9ull; x ^= x >> 27; x *= 0x94D049BB133111EBull; x ^= x >> 31;
        return (float) (x >> 40) / 16777216.0f;
    }
    static juce::int64 wrap (juce::int64 a, juce::int64 n) { const auto m = a % n; return m < 0 ? m + n : m; }

protected:
    float& out (int port, int k) { return outBuf[(size_t) (port * maxTicks + k)]; }

    // the track's audio coming in: on above the level, off after 150 ms below half of it
    struct Listener
    {
        float env = 0.0f; bool open = false; double quiet = 0.0;
        void follow (float level, float threshold, double sec, float fall)
        {
            env = juce::jmax (level, env * fall);
            if (env > threshold) { open = true; quiet = 0.0; }
            else if (env < threshold * 0.5f && (quiet += sec) > 0.15) open = false;
        }
    } ears;

    // the project's position, and whether it just started or jumped
    struct Song
    {
        bool was = false; double next = 0.0;
        bool started (bool playing, double beat, double after)
        {
            const bool s = playing && (! was || std::abs (beat - next) > 0.02);
            was = playing; next = after;
            return s;
        }
    } song;

    static constexpr juce::int64 none = std::numeric_limits<juce::int64>::min();
    struct Edge { bool was = false; bool up (bool now) { const bool u = now && ! was; was = now; return u; } };
};

//==============================================================================
class LfoProcessor : public SignalProcessor
{
public:
    LfoProcessor() : SignalProcessor (NodeType::lfo) {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    void prepareToPlay (double, int) override { ears = {}; song = {}; trig = sound = {}; pos = 0.0; age = 0.0; lastCycle = none; earlier = 0; smooth = 0.0f; fresh = true; pulse = 0.0; }

    // the wave at t = 0..1. Random needs to know which round it is.
    static float waveAt (const UtilityProcessor& u, int shape, double t, float width, float glide, juce::int64 round)
    {
        using namespace NodeSpecs;
        const float x = juce::jlimit (0.0f, 1.0f, (float) t);
        switch (shape)
        {
            case lfoSine:     return 0.5f - 0.5f * std::cos (x * juce::MathConstants<float>::twoPi);
            case lfoTriangle: return x < 0.5f ? x * 2.0f : 2.0f - x * 2.0f;
            case lfoUp:       return x;
            case lfoDown:     return 1.0f - x;
            case lfoSquare:   return x < juce::jlimit (0.01f, 0.99f, width) ? 1.0f : 0.0f;
            case lfoRandom:
            {
                const float seed = u.norm[lSeed].load(), b = chanceAt (round, seed);
                if (glide < 0.005f || x >= glide) return b;
                const float a = chanceAt (round - 1, seed), q = x / glide;
                return a + (b - a) * q * q * (3.0f - 2.0f * q);
            }
            default:          return ControlProcessor::pointsAt (u, x);
        }
    }

    void computeSignals (const NoteTicks& nt, int ticks, int samples, double rate, double bpm, bool bypassed) override
    {
        using namespace NodeSpecs;
        const double tickSec = (double) tickLen / rate, lastSec = (double) (samples - (ticks - 1) * tickLen) / rate, bps = juce::jmax (20.0, bpm) / 60.0;
        const bool wired = ctrlWired[0].load(), synced = norm[lSync].load() < 0.5f, both = norm[lDir].load() > 0.5f;
        const int restart = fourth (norm[lRestart].load()), shape = lfoShape (norm[lShape].load());
        const float threshold = juce::Decibels::decibelsToGain (rampLevelDb (norm[lLevel].load())), fall = (float) std::exp (-tickSec / 0.05);
        const bool jumped = song.started (nt.playing, nt.beat, nt.beat + samples / rate * bps);
        const bool inSong = ! wired && restart == lfoSong;
        if (jumped) { age = 0.0; earlier = 0; if (inSong && ! synced) pos = nt.beat / bps * (double) value (lRate); }
        for (int k = 0; k < ticks; ++k)
        {
            tick = k;
            const double sec = k == ticks - 1 ? lastSec : tickSec;
            ears.follow (nt.level[(size_t) k], threshold, tickSec, fall);
            const bool heard = sound.up (ears.open), pulled = trig.up (wired && ctrl (0) > 0.5f);
            if (wired ? pulled : restart == lfoNotes ? nt.on[(size_t) k] : restart == lfoAudio && heard) { pos = 0.0; age = 0.0; earlier += lastCycle == none ? 0 : lastCycle + 1; lastCycle = none; fresh = true; }

            const double hz = synced ? bps / (double) value (lLength) : (double) value (lRate);
            // in the song and in sync, it's always where the project is, unless something moves its length
            if (inSong && synced && nt.playing && (modMask.load (std::memory_order_relaxed) >> lLength & 1) == 0)
                pos = (nt.beat + (double) (k * tickLen) / rate * bps) / (double) value (lLength) + 1.0e-9;

            const double at = pos + (double) eff (lPhase);
            const auto round = (juce::int64) std::floor (at);
            const double t = at - (double) round;
            if (round != lastCycle) { lastCycle = round; pulse = juce::jmin (0.01, 0.5 / hz); }
            const float glide = eff (lSmooth);
            float v = waveAt (*this, shape, t, eff (lWidth), glide, round + earlier);
            if (both) v = v * 2.0f - 1.0f;
            if (shape != lfoRandom && shape != lfoSine && glide > 0.005f && ! fresh)
                smooth += (v - smooth) * (float) (1.0 - std::exp (-tickSec * hz / (0.16 * (double) (glide * glide))));      // rounds the corners, the same at any speed
            else smooth = v;
            fresh = false;
            v = smooth;
            const float fade = value (lFade);
            if (fade > 0.0f) v *= (float) juce::jmin (1.0, age / (double) fade);
            out (0, k) = bypassed ? 0.0f : v;
            out (1, k) = ! bypassed && pulse > 0.0 ? 1.0f : 0.0f;
            pulse -= tickSec;
            pos += sec * hz;
            age += sec;
            position.store ((float) (shape == lfoRandom ? ((double) wrap (round + earlier, 8) + t) / 8.0 : t), std::memory_order_relaxed);
            outNow.store (both ? v * 0.5f + 0.5f : v, std::memory_order_relaxed);
        }
        roundNow.store (lastCycle + earlier, std::memory_order_relaxed);
        levelNow.store (ears.env, std::memory_order_relaxed);
    }
    std::atomic<juce::int64> roundNow { 0 };

private:
    Edge trig, sound;
    double pos = 0.0, age = 0.0, pulse = 0.0;      // in rounds, seconds, seconds
    juce::int64 lastCycle = none, earlier = 0;      // earlier: rounds before the last restart, so Random goes on with new values
    float smooth = 0.0f;
    bool fresh = true;
};

//==============================================================================
class AdsrProcessor : public SignalProcessor
{
public:
    AdsrProcessor() : SignalProcessor (NodeType::adsr) {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    void prepareToPlay (double, int) override { ears = {}; song = {}; stage = idle; held = false; v = 0.0f; pulse = testing = 0.0; since0 = -1.0; }
    enum Stage { idle = -1, attack = 0, decay, sustain, release };

    void computeSignals (const NoteTicks& nt, int ticks, int samples, double rate, double bpm, bool bypassed) override
    {
        using namespace NodeSpecs;
        const double tickSec = (double) tickLen / rate, bps = juce::jmax (20.0, bpm) / 60.0;
        const bool wired = ctrlWired[0].load(), every = norm[eRestart].load() > 0.5f;
        const int mode = wired ? -1 : rampStart (norm[eStart].load());
        const float threshold = juce::Decibels::decibelsToGain (rampLevelDb (norm[eLevel].load())), fall = (float) std::exp (-tickSec / 0.05);
        const bool jumped = song.started (nt.playing, nt.beat, nt.beat + samples / rate * bps);
        if (tryIt.exchange (false)) { testing = (double) value (eAttack) + (double) value (eDecay) + 0.35; start (1.0f); }
        for (int k = 0; k < ticks; ++k)
        {
            tick = k;
            ears.follow (nt.level[(size_t) k], threshold, tickSec, fall);
            bool on = false, hit = false;
            if (wired) on = ctrl (0) > 0.5f;
            else if (mode == startNotes) { on = nt.held[(size_t) k] > 0; hit = nt.first[(size_t) k] || (every && nt.on[(size_t) k]); }
            else if (mode == startPlay)  { on = nt.playing; hit = jumped && k == 0; }
            else if (mode == startAudio) on = ears.open;
            else if (nt.playing)
            {
                const double beat = nt.beat + (double) (k * tickLen) / rate * bps, period = rampBars (norm[eBars].load()) * nt.barBeats;
                double since = std::fmod (std::round (nt.barStart / nt.barBeats) * nt.barBeats + (beat - nt.barStart), period);
                if (since < 0.0) since += period;
                if (period - since < 1.0e-6) since = 0.0;
                on = since < juce::jmin (period * 0.999, (double) value (eHold));
                hit = on && since < since0;
                since0 = since;
            }
            if (testing > 0.0) { testing -= tickSec; if (! on && testing > 0.0) on = true; }
            if (hit || (on && ! held)) start (mode == startNotes ? nt.velocity[(size_t) k] : 1.0f);
            if (! on && (stage == attack || stage == decay || stage == sustain)) { stage = release; t = 0.0; from = v; }
            held = on;

            const float s = eff (eSustain);
            auto run = [&] (int which, float bend, float a, float b)
            {
                t += tickSec / juce::jmax (0.0005, (double) value (which));
                v = a + (b - a) * ControlProcessor::bend ((float) juce::jmin (1.0, t), norm[(size_t) bend].load());
                return t >= 1.0;
            };
            float shown = -1.0f;
            switch (stage)
            {
                case attack:  shown = (float) t;        if (run (eAttack, eBendA, from, 1.0f)) { stage = decay; t = 0.0; } break;
                case decay:   shown = 1.0f + (float) t; if (run (eDecay, eBendD, 1.0f, s)) { stage = sustain; t = 0.0; } break;
                case sustain: shown = 2.0f; v += (s - v) * (float) (1.0 - std::exp (-tickSec / 0.005)); break;
                case release: shown = 3.0f + (float) juce::jmin (0.999, t); if (run (eRelease, eBendR, from, 0.0f)) { stage = idle; v = 0.0f; pulse = 0.02; } break;
                default: v = 0.0f; break;
            }
            const float amount = wired || mode != startNotes ? 0.0f : eff (eVelocity);
            out (0, k) = bypassed ? 0.0f : v * (1.0f - amount * (1.0f - velocity));
            out (1, k) = ! bypassed && stage == idle && pulse > 0.0 ? 1.0f : 0.0f;
            pulse -= tickSec;
            position.store (shown, std::memory_order_relaxed);
        }
        outNow.store (v, std::memory_order_relaxed);
        levelNow.store (ears.env, std::memory_order_relaxed);
    }

private:
    void start (float vel) { stage = attack; t = 0.0; from = v; velocity = vel; }     // from where it is, so nothing clicks
    int stage = idle;
    bool held = false;
    float v = 0.0f, from = 0.0f, velocity = 1.0f;
    double t = 0.0, pulse = 0.0, testing = 0.0, since0 = -1.0;
};

//==============================================================================
// Sequencer, and Gate: the same steps, opening and closing the audio
class StepProcessor : public SignalProcessor
{
public:
    explicit StepProcessor (NodeType t) : SignalProcessor (t) { gains.fill (1.0f); }
    std::atomic<int> stepNow { -1 };
    std::atomic<bool> previewing { false };

    void prepareToPlay (double, int) override
    {
        ears = {}; song = {}; clock = reset = sound = {}; preview = false; origin = pos = 0.0; current = none; env = 1.0f; lastGain = 1.0f; value0 = glideFrom = 0.0f;
        gateWas = false; lastClock = 0.125; sinceClock = 0.0; clocked = -1; playedNow = false; any = false; tiedInto = false;
    }

    void processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&) override
    {
        if (type != NodeType::gate) return;
        const int n = buf.getNumSamples();
        for (int at = 0, k = 0; at < n; at += tickLen, ++k)
        {
            const int len = juce::jmin (tickLen, n - at);
            const float g = gains[(size_t) juce::jmin (k, maxTicks - 1)];
            if (g != 1.0f || lastGain != 1.0f) for (int c = 0; c < 2; ++c) buf.applyGainRamp (c, at, len, lastGain, g);
            lastGain = g;
        }
    }
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override { lastGain = 1.0f; }

    // position in steps -> which step, how far into it (0..1) and how long it is (in steps). Swing makes every second one late.
    struct Where { juce::int64 n; double frac, length; };
    static Where locate (double p, float swing)
    {
        const double pair = std::floor (p * 0.5), q = p - pair * 2.0, first = 1.0 + 0.5 * (double) swing;
        if (q < first) return { (juce::int64) pair * 2, q / first, first };
        return { (juce::int64) pair * 2 + 1, (q - first) / (2.0 - first), 2.0 - first };
    }
    int slot (juce::int64 n, int count) const
    {
        using namespace NodeSpecs;
        switch (fourth (norm[sOrder].load()))
        {
            case orderBackward: return count - 1 - (int) wrap (n, count);
            case orderPingPong: { if (count < 2) return 0; const int k = (int) wrap (n, 2 * count - 2); return k < count ? k : 2 * count - 2 - k; }
            case orderRandom:   return juce::jmin (count - 1, (int) (chanceAt (n, norm[sSeed].load(), 1) * (float) count));
            default:            return (int) wrap (n, count);
        }
    }

    void computeSignals (const NoteTicks& nt, int ticks, int samples, double rate, double bpm, bool bypassed) override
    {
        using namespace NodeSpecs;
        const bool isGate = type == NodeType::gate;
        const double tickSec = (double) tickLen / rate, bps = juce::jmax (20.0, bpm) / 60.0;
        const int run = juce::jlimit (0, 2, juce::roundToInt (norm[sRun].load() * 2.0f));
        const bool byClock = ctrlWired[0].load(), byReset = ctrlWired[1].load();
        const float threshold = juce::Decibels::decibelsToGain (rampLevelDb (norm[sLevel].load())), fall = (float) std::exp (-tickSec / 0.05), seed = norm[sSeed].load();
        if (song.started (nt.playing, nt.beat, nt.beat + samples / rate * bps)) { origin = 0.0; clocked = -1; preview = false; current = none; }
        if (tryIt.exchange (false)) { preview = ! preview && ! nt.playing; pos = 0.0; current = none; }
        for (int k = 0; k < ticks; ++k)
        {
            tick = k;
            const double stepBeats = (double) value (sRate), stepSec = stepBeats / bps;
            ears.follow (nt.level[(size_t) k], threshold, tickSec, fall);
            const bool heard = sound.up (ears.open), back = reset.up (byReset && ctrl (1) > 0.5f);
            bool going = true;
            Where w { 0, 0.0, 1.0 };
            double dur = stepSec;
            if (byClock)
            {
                sinceClock += tickSec;
                if (back) clocked = -1;
                if (clock.up (ctrl (0) > 0.5f))
                {
                    ++clocked;
                    if (sinceClock < 4.0) lastClock = juce::jmax (tickSec * 2.0, sinceClock);
                    sinceClock = 0.0;
                }
                going = clocked >= 0;
                dur = lastClock;
                w = { clocked, juce::jmin (1.0, sinceClock / dur), 1.0 };
            }
            else
            {
                if (preview && ! nt.playing) pos += tickSec / stepSec;
                else if (run == runSong)
                {
                    going = nt.playing;
                    pos = (nt.beat + (double) (k * tickLen) / rate * bps) / stepBeats + 1.0e-7;
                }
                else
                {
                    if (run == runNotes ? nt.first[(size_t) k] : heard) { pos = 0.0; origin = 0.0; current = none; }
                    else pos += tickSec / stepSec;
                    going = run == runNotes ? nt.held[(size_t) k] > 0 : ears.open;
                }
                if (back) origin = pos;
                w = locate (pos - origin, eff (sSwing));
                dur = stepSec * w.length;
            }

            bool gateOn = false, signal = false;
            float level = 0.0f;
            const int count = stepCount (eff (sSteps));
            if (going)
            {
                const bool next = w.n != current;
                const int s = slot (w.n, count);
                const float state = norm[(size_t) (sOns + s)].load();
                if (next)
                {
                    tiedInto = any && playedNow && tied && w.n == current + 1;
                    current = w.n;
                    any = true;
                    const bool lucky = chanceAt (w.n, seed, 2) < eff (sChance) + 1.0e-4f;
                    playedNow = state > 0.25f && lucky;
                    glideFrom = fresh ? norm[(size_t) (sVals + s)].load() : value0;
                    if (lucky || fresh) target = s;
                    fresh = false;
                }
                tied = state > 0.75f;
                level = norm[(size_t) (sVals + s)].load();
                const float goal = norm[(size_t) (sVals + target)].load();
                const double glide = isGate ? 0.0 : (double) eff (sGlide);
                value0 = glide < 0.005 || w.frac >= glide ? goal : glideFrom + (goal - glideFrom) * (float) (w.frac / glide);
                const double open = juce::jmax (0.02, (double) eff (sLength));
                gateOn = playedNow && (tied || w.frac < open || (byClock && w.frac >= 1.0 && open >= 0.999));
                signal = gateOn && ! (next && gateWas && ! tiedInto);      // a short gap between two steps, so each one starts what's behind it
                stepNow.store (s, std::memory_order_relaxed);
            }
            else { current = none; any = false; fresh = true; stepNow.store (-1, std::memory_order_relaxed); }
            gateWas = signal;

            if (isGate)
            {
                // waiting: the sound goes through untouched
                const float goal = going ? (gateOn ? level : 0.0f) : 1.0f, floor = eff (sFloor);
                const double time = (double) (goal > env ? value (sAttack) : value (sRelease));
                env += (goal - env) * (float) (1.0 - std::exp (-tickSec * 3.0 / time));
                gains[(size_t) k] = floor + (1.0f - floor) * env;
                out (0, k) = bypassed || ! going ? 0.0f : env;
            }
            else out (0, k) = bypassed ? 0.0f : going ? value0 : 0.0f;
            out (1, k) = signal && ! bypassed ? 1.0f : 0.0f;
        }
        outNow.store (out (0, ticks - 1), std::memory_order_relaxed);
        levelNow.store (ears.env, std::memory_order_relaxed);
        previewing.store (preview, std::memory_order_relaxed);
    }

private:
    Edge clock, reset, sound;
    bool preview = false, gateWas = false, playedNow = false, any = false, tied = false, tiedInto = false, fresh = true;
    double origin = 0.0, pos = 0.0, lastClock = 0.125, sinceClock = 0.0;
    juce::int64 current = none, clocked = -1;
    int target = 0;
    float env = 1.0f, lastGain = 1.0f, value0 = 0.0f, glideFrom = 0.0f;
    std::array<float, (size_t) maxTicks> gains {};
};

inline std::unique_ptr<UtilityProcessor> makeUtility (NodeType t)
{
    switch (t)
    {
        case NodeType::oscSaw: case NodeType::oscTriangle: case NodeType::oscSquare: case NodeType::noise: return std::make_unique<SoundProcessor> (t);
        case NodeType::multiFilter: return std::make_unique<MultiFilterProcessor>();
        case NodeType::ramp: case NodeType::notes: return std::make_unique<ControlProcessor> (t);
        case NodeType::lfo:  return std::make_unique<LfoProcessor>();
        case NodeType::adsr: return std::make_unique<AdsrProcessor>();
        case NodeType::sequencer: case NodeType::gate: return std::make_unique<StepProcessor> (t);
        default: return std::make_unique<UtilityProcessor> (t);
    }
}
