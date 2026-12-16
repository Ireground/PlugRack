#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

// Every port in PlugRack carries a stereo pair. These are the node kinds.
enum class NodeType
{
    audioIn = 0, audioOut, plugin,
    splitLR, joinLR, splitMS, joinMS,
    gain, pan, width, mono, invert, swapLR, mix, filter,
    multiband, mixer          // saved by number: only ever add at the end
};

// How a parameter is drawn on the box
enum class ParamKind { automatic, slider, balance, toggle, crossover, hidden };

enum class Category { io, plugin, split, level, stereo, filter };

struct ParamSpec
{
    juce::String name;
    float defaultNorm = 0.5f;
    int steps = 0;                 // 0 = continuous knob, 2 = toggle, 3+ = selector
    juce::StringArray choices;     // for stepped params
    std::function<float (float)> toValue;            // normalised -> real
    std::function<juce::String (float)> toText;      // normalised -> display text
    ParamKind kind = ParamKind::automatic;           // automatic: knob, or a row of buttons when steps > 0
};

struct NodeSpec
{
    NodeType type;
    juce::String name;
    Category category;
    juce::StringArray inputs, outputs;   // stereo port names
    std::vector<ParamSpec> params;
    juce::String help;
};

namespace NodeSpecs
{
    inline float dbFromNorm (float n)        { return n <= 0.0005f ? -100.0f : -60.0f + n * 84.0f; }
    inline float logMap (float n, float lo, float hi) { return lo * std::pow (hi / lo, juce::jlimit (0.0f, 1.0f, n)); }

    inline juce::String dbText (float n)
    {
        const float db = dbFromNorm (n);
        if (db <= -99.0f) return "-inf";
        return (db > 0.05f ? "+" : "") + juce::String (db, 1) + " dB";
    }

    inline juce::String hzText (float hz)
    {
        return hz >= 1000.0f ? juce::String (hz / 1000.0f, hz >= 10000.0f ? 1 : 2) + " kHz"
                             : juce::String ((int) std::round (hz)) + " Hz";
    }

    // ---- Mixer: parameter 0 = number of channels, then Gain / Balance / On per channel
    constexpr int mixerMaxChannels = 8, mixerMinChannels = 4, mixerPerChannel = 3;
    inline int mixerParam (int channel, int which) { return 1 + channel * mixerPerChannel + which; }
    inline int mixerChannels (float n) { return mixerMinChannels + juce::roundToInt (juce::jlimit (0.0f, 1.0f, n) * (float) (mixerMaxChannels - mixerMinChannels)); }
    inline float faderDb (float n)           { return n <= 0.0005f ? -100.0f : -60.0f + n * 72.0f; }

    // ---- Multiband: parameter 0 = 2, 3 or 4 bands, 1..3 = crossovers (2 bands use the first one, 3 bands the outer two)
    constexpr float xoverLo = 40.0f, xoverHi = 12000.0f;
    inline float xoverHz (float n)   { return logMap (n, xoverLo, xoverHi); }
    inline float xoverNorm (float f) { return std::log (f / xoverLo) / std::log (xoverHi / xoverLo); }
    inline int bandCount (float n)   { return 2 + juce::roundToInt (juce::jlimit (0.0f, 1.0f, n) * 2.0f); }
    inline bool xoverUsed (int p, int bands) { return p == 1 || (p == 3 && bands >= 3) || (p == 2 && bands == 4); }

    inline juce::String balanceText (float n)
    {
        const int v = juce::roundToInt ((n * 2.0f - 1.0f) * 100.0f);
        return v == 0 ? juce::String ("C") : v <= -100 ? juce::String ("L only") : v >= 100 ? juce::String ("R only")
             : (v < 0 ? "L" + juce::String (-v) : "R" + juce::String (v));
    }

    inline const std::vector<NodeSpec>& all()
    {
        static const std::vector<NodeSpec> specs = []
        {
            std::vector<NodeSpec> s;

            ParamSpec gainP { "Gain", 60.0f / 84.0f, 0, {}, [] (float n) { return dbFromNorm (n); }, [] (float n) { return dbText (n); } };

            s.push_back ({ NodeType::audioIn,  "Audio In",  Category::io, {}, { "Out" }, {}, "The track's audio coming into PlugRack." });
            s.push_back ({ NodeType::audioOut, "Audio Out", Category::io, { "In" }, {}, {}, "Everything wired here goes back to the track." });
            s.push_back ({ NodeType::plugin,   "Plugin",    Category::plugin, { "In" }, { "Out" }, {}, "A VST3 plugin. Double-click to open its window." });

            s.push_back ({ NodeType::splitLR, "Split L/R", Category::split, { "In" }, { "L", "R" },
                           { { "Keep sides", 1.0f, 2, { "Centre", "Keep sides" },
                               [] (float n) { return n; }, [] (float n) { return n > 0.5f ? juce::String ("Keep sides") : juce::String ("Centre"); } } },
                           "Keep sides: L stays on the left, R on the right. Centre: each side becomes a centred mono signal." });
            s.push_back ({ NodeType::joinLR, "Join L/R", Category::split, { "L", "R" }, { "Out" }, {},
                           "Left channel from the L input, right channel from the R input." });
            s.push_back ({ NodeType::splitMS, "Split M/S", Category::split, { "In" }, { "Mid", "Side" }, {},
                           "Splits into mid (centre) and side (width) signals." });
            s.push_back ({ NodeType::joinMS, "Join M/S", Category::split, { "Mid", "Side" }, { "Out" }, {},
                           "Turns mid and side back into left and right." });

            s.push_back ({ NodeType::gain, "Gain", Category::level, { "In" }, { "Out" }, { gainP }, "Volume." });
            s.push_back ({ NodeType::mix, "Mix", Category::level, { "A", "B" }, { "Out" },
                           { { "A / B", 0.5f, 0, {}, [] (float n) { return n; },
                               [] (float n) { return juce::String ((int) std::round ((1.0f - n) * 100.0f)) + " / " + juce::String ((int) std::round (n * 100.0f)); } } },
                           "Crossfades between A and B (like a dry/wet knob)." });

            s.push_back ({ NodeType::pan, "Pan", Category::stereo, { "In" }, { "Out" },
                           { { "Pan", 0.5f, 0, {}, [] (float n) { return n * 2.0f - 1.0f; },
                               [] (float n) { const int v = (int) std::round ((n * 2.0f - 1.0f) * 100.0f);
                                              return v == 0 ? juce::String ("C") : (v < 0 ? "L" + juce::String (-v) : "R" + juce::String (v)); } } },
                           "Moves the sound left or right." });
            s.push_back ({ NodeType::width, "Width", Category::stereo, { "In" }, { "Out" },
                           { { "Width", 0.5f, 0, {}, [] (float n) { return n * 2.0f; },
                               [] (float n) { return juce::String ((int) std::round (n * 200.0f)) + " %"; } } },
                           "0 % = mono, 100 % = unchanged, 200 % = extra wide." });
            s.push_back ({ NodeType::mono, "Mono", Category::stereo, { "In" }, { "Out" }, {}, "Sums left and right to mono." });
            s.push_back ({ NodeType::swapLR, "Swap L/R", Category::stereo, { "In" }, { "Out" }, {}, "Left becomes right and right becomes left." });
            s.push_back ({ NodeType::invert, "Invert", Category::stereo, { "In" }, { "Out" },
                           { { "Invert", 1.0f, 3, { "L", "R", "Both" }, [] (float n) { return std::round (n * 2.0f); },
                               [] (float n) { const int i = (int) std::round (n * 2.0f); return juce::String (i == 0 ? "Left" : i == 1 ? "Right" : "Both"); } } },
                           "Flips the polarity (phase) of one or both sides." });

            s.push_back ({ NodeType::filter, "Filter", Category::filter, { "In" }, { "Out" },
                           { { "Low Cut", 0.0f, 0, {}, [] (float n) { return logMap (n, 20.0f, 2000.0f); },
                               [] (float n) { return n < 0.005f ? juce::String ("Off") : hzText (logMap (n, 20.0f, 2000.0f)); } },
                             { "High Cut", 1.0f, 0, {}, [] (float n) { return logMap (n, 500.0f, 20000.0f); },
                               [] (float n) { return n > 0.995f ? juce::String ("Off") : hzText (logMap (n, 500.0f, 20000.0f)); } } },
                           "12 dB low cut and high cut. Handy for darker, thinner echoes." });

            {
                auto xo = [] (const char* name, float hz)
                {
                    return ParamSpec { name, xoverNorm (hz), 0, {}, [] (float n) { return xoverHz (n); },
                                       [] (float n) { return hzText (xoverHz (n)); }, ParamKind::crossover };
                };
                s.push_back ({ NodeType::multiband, "Multiband", Category::split, { "All", "Low", "Low Mid", "High Mid", "High" }, { "Low", "Low Mid", "High Mid", "High", "Mix" },
                               { { "Bands", 0.5f, 3, { "2 bands", "3 bands", "4 bands" },
                                   [] (float n) { return n; }, [] (float n) { return juce::String (bandCount (n)) + " bands"; } },
                                 xo ("Crossover 1", 200.0f), xo ("Crossover 2", 800.0f), xo ("Crossover 3", 3000.0f) },
                               "Plug into All to split a sound into bands, or into one band's input to keep only that band of it. Each band has its own output; Mix is all of them together." });
            }
            {
                NodeSpec m { NodeType::mixer, "Mixer", Category::level, {}, { "Out" }, {},
                             "Level, balance and on/off for each channel. Right-click a channel to copy, paste or reset it." };
                m.params.push_back ({ "Channels", 0.0f, 0, {}, [] (float n) { return (float) mixerChannels (n); },
                                      [] (float n) { return juce::String (mixerChannels (n)); }, ParamKind::hidden });
                for (int c = 1; c <= mixerMaxChannels; ++c)
                {
                    const juce::String ch = "Ch " + juce::String (c) + " ";
                    m.inputs.add (juce::String (c));
                    m.params.push_back ({ ch + "Gain", 60.0f / 72.0f, 0, {}, [] (float n) { return faderDb (n); },
                                          [] (float n) { const float db = faderDb (n); return db <= -99.0f ? juce::String ("-inf") : (db > 0.05f ? "+" : "") + juce::String (db, 1) + " dB"; },
                                          ParamKind::slider });
                    m.params.push_back ({ ch + "Balance", 0.5f, 0, {}, [] (float n) { return n * 2.0f - 1.0f; },
                                          [] (float n) { return balanceText (n); }, ParamKind::balance });
                    m.params.push_back ({ ch + "On", 1.0f, 2, { "Off", "On" }, [] (float n) { return n; },
                                          [] (float n) { return juce::String (n > 0.5f ? "On" : "Off"); }, ParamKind::toggle });
                }
                s.push_back (m);
            }
            return s;
        }();
        return specs;
    }

    inline const NodeSpec& get (NodeType t)
    {
        for (auto& s : all())
            if (s.type == t)
                return s;
        jassertfalse;
        return all().front();
    }

    // Colour code: the same in every skin, so a colour always means the same thing.
    const juce::Colour audioColour { 0xffff5a6e };         // red: audio wires and pins

    inline juce::Colour categoryColour (Category c)
    {
        switch (c)
        {
            case Category::io:     return audioColour;                 // red
            case Category::plugin: return juce::Colour (0xff4fb4ff);   // blue
            case Category::split:  return juce::Colour (0xff2fd3c3);   // teal
            case Category::level:  return juce::Colour (0xffffb84d);   // amber
            case Category::stereo: return juce::Colour (0xffff8fd2);   // pink
            case Category::filter: return juce::Colour (0xff86dc5c);   // green
        }
        return juce::Colours::white;
    }
}
