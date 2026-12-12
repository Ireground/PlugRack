#pragma once
#include "Rack.h"

// Turns the Master knob into delayed copies for every macro set to "Follow".
// While the Master rises, a macro uses its Rise delay; while it falls, its Fall delay.
// Around a turn (top or bottom) the two delayed curves are joined without jumps:
// on the way down a macro keeps rising until its delayed fall catches up with it, and so on.
class Cascade
{
public:
    static constexpr int ticksPerSecond = 1000;      // the Master is recorded once per millisecond
    static constexpr int historySize = 1 << 16;      // ~65 seconds of delay

    void prepare (double sampleRate)
    {
        fs = sampleRate > 0 ? sampleRate : 48000.0;
        samplesPerTick = fs / ticksPerSecond;
        hist.assign ((size_t) historySize, 0.0f);
        tick = 0; acc = 0.0; started = false;
        smooth.fill (-1.0f);
    }

    static double delayMs (int mode, float value, double bpm)
    {
        if (value <= 0.0f) return 0.0;
        return mode == 1 ? (double) value : (double) value * 60000.0 / juce::jmax (20.0, bpm);
    }

    // vals: the macro knob values; following macros are replaced by their cascaded value
    void process (int numSamples, double bpm, float master, std::array<Macro, Rack::numMacros>& macros, float* vals)
    {
        if (hist.empty()) prepare (fs);
        if (! started)
        {
            std::fill (hist.begin(), hist.end(), master);
            lastMaster = extreme = turnVal = master;
            started = true;
        }

        // record the Master once per millisecond (interpolated across the block)
        acc += numSamples;
        const int newTicks = (int) (acc / samplesPerTick);
        acc -= newTicks * samplesPerTick;
        for (int k = 1; k <= newTicks; ++k)
        {
            const float m = lastMaster + (master - lastMaster) * (float) k / (float) newTicks;
            ++tick;
            hist[(size_t) (tick & (historySize - 1))] = m;
            trackDirection (m);
        }
        lastMaster = master;

        const float coeff = (float) std::exp (-(double) numSamples / (fs * 0.006));   // 6 ms smoothing
        for (int i = 0; i < Rack::numMacros; ++i)
        {
            auto& m = macros[(size_t) i];
            if (! m.follow.load())
            {
                smooth[(size_t) i] = -1.0f;
                m.effective.store (vals[i]);
                continue;
            }
            const auto dR = (juce::int64) std::round (delayMs (m.riseMode.load(), m.riseVal.load(), bpm));
            const auto dF = (juce::int64) std::round (delayMs (m.fallMode.load(), m.fallVal.load(), bpm));
            const float A = at (tick - dR), B = at (tick - dF);
            float f;
            if (! haveTurn)
                f = rising ? A : B;
            else if (rising)    // last turn was a bottom
            {
                const float a = (tick - dR < turnTick) ? turnVal : A;   // this macro's rise hasn't started yet
                const float b = (tick - dF > turnTick) ? turnVal : B;   // its fall has finished
                f = juce::jmax (a, b);
            }
            else                // last turn was a top
            {
                const float a = (tick - dR > turnTick) ? turnVal : A;   // its rise has finished
                const float b = (tick - dF < turnTick) ? turnVal : B;   // its fall hasn't started yet
                f = juce::jmin (a, b);
            }

            const float s = juce::jlimit (0.0f, 0.95f, m.startAt.load());
            if (s > 0.0f) f = juce::jlimit (0.0f, 1.0f, (f - s) / (1.0f - s));

            float& sm = smooth[(size_t) i];
            sm = sm < 0.0f ? f : f + (sm - f) * coeff;
            vals[i] = sm;
            m.effective.store (sm);
        }
    }

private:
    float at (juce::int64 t) const
    {
        const juce::int64 oldest = juce::jmax ((juce::int64) 0, tick - historySize + 1);
        t = juce::jlimit (oldest, tick, t);
        return hist[(size_t) (t & (historySize - 1))];
    }

    void trackDirection (float m)
    {
        constexpr float eps = 0.003f;
        if (rising)
        {
            if (m > extreme) { extreme = m; extremeTick = tick; }
            else if (m < extreme - eps) { turnVal = extreme; turnTick = extremeTick; haveTurn = true; rising = false; extreme = m; extremeTick = tick; }
        }
        else
        {
            if (m < extreme) { extreme = m; extremeTick = tick; }
            else if (m > extreme + eps) { turnVal = extreme; turnTick = extremeTick; haveTurn = true; rising = true; extreme = m; extremeTick = tick; }
        }
    }

    double fs = 48000.0, samplesPerTick = 48.0, acc = 0.0;
    std::vector<float> hist;
    juce::int64 tick = 0, extremeTick = 0, turnTick = 0;
    float lastMaster = 0.0f, extreme = 0.0f, turnVal = 0.0f;
    bool rising = true, haveTurn = false, started = false;
    std::array<float, Rack::numMacros> smooth {};
};
