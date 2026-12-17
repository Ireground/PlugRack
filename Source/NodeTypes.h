#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

// Every port in PlugRack carries a stereo pair. These are the node kinds.
enum class NodeType
{
    audioIn = 0, audioOut, plugin,
    splitLR, joinLR, splitMS, joinMS,
    gain, pan, width, mono, invert, swapLR, mix, filter,
    multiband, mixer,
    oscSaw, oscTriangle, oscSquare, noise, multiFilter, ramp, notes,
    lfo, adsr, sequencer, gate, sidechain,
    last = sidechain              // saved by number: only ever add at the end
};

// How a parameter is drawn on the box
enum class ParamKind { automatic, slider, balance, toggle, crossover, field, menu, hidden };      // field: a number to drag, menu: click for a list

enum class Category { io, plugin, split, level, stereo, filter, sound, control };

// What a control wire carries. Modulation: 0..1. Trigger: 0 or 1. Pitch: a MIDI note number.
enum class Signal { modulation, trigger, pitch };
struct ControlPin { juce::String name; Signal signal; };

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
    std::vector<ControlPin> ctrlIns, ctrlOuts;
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
    // followed by Enters at and Fade per channel, and the Reverse fall / Fall together switch
    constexpr int mixerMaxChannels = 8, mixerMinChannels = 4, mixerPerChannel = 5;
    inline int mixerParam (int channel, int which) { return which < 3 ? 1 + channel * 3 + which : 25 + (which - 3) * mixerMaxChannels + channel; }
    constexpr int mixerFall = 41;
    inline int mixerChannels (float n) { return mixerMinChannels + juce::roundToInt (juce::jlimit (0.0f, 1.0f, n) * (float) (mixerMaxChannels - mixerMinChannels)); }
    inline float faderDb (float n)           { return n <= 0.0005f ? -100.0f : -60.0f + n * 72.0f; }

    // where a Mixer channel comes in on the LFO's way up (0..1). At its default it's spread evenly: 0, 25, 50, 75 % with four channels.
    inline float enterAt (float n, int channel, int channels) { return n < 0.005f ? (float) channel / (float) juce::jmax (1, channels) : (n - 0.005f) / 0.995f; }
    inline float fadeSeconds (float n) { return n < 0.005f ? 0.0f : 0.01f * std::pow (1000.0f, n); }      // 10 ms .. 10 s
    inline juce::String secondsText (float s) { return s < 0.9995f ? juce::String (juce::roundToInt (s * 1000.0f)) + " ms" : juce::String (s, s < 9.95f ? 2 : 1) + " s"; }

    // ---- sound modules
    enum OscParam { oShape = 0, oFold, oRatio, oSemi, oHz, oVoices, oDetune, oStereo, oAttack, oRelease, oLevel, oPlay, oStart, oCount };
    enum NoiseParam { nColour = 0, nStereo, nAttack, nRelease, nLevel, nPlay, nStart, nCount };
    enum FilterParam { fType = 0, fMode, fSlope, fCutoff, fReso, fDrive, fMix };
    struct Ratio { int a, b; };
    constexpr Ratio ratios[] = { { 1, 8 }, { 1, 4 }, { 1, 3 }, { 1, 2 }, { 2, 3 }, { 3, 4 }, { 1, 1 }, { 5, 4 }, { 4, 3 }, { 3, 2 }, { 2, 1 }, { 3, 1 }, { 4, 1 }, { 5, 1 }, { 6, 1 }, { 7, 1 }, { 8, 1 } };
    constexpr int numRatios = 17;
    inline Ratio ratioOf (float n) { return ratios[juce::jlimit (0, numRatios - 1, juce::roundToInt (n * (float) (numRatios - 1)))]; }
    inline float attackSec (float n)  { return 0.001f * std::pow (10000.0f, n); }       // 1 ms .. 10 s
    inline float releaseSec (float n) { return 0.005f * std::pow (2000.0f, n); }        // 5 ms .. 10 s
    inline float levelGain (float n)  { return n * n * 1.9953f; }                       // up to +6 dB
    constexpr double startBeats[] = { 0.0, 0.25, 0.5, 1.0, 2.0, 4.0 };

    // ---- LFO Ramp: 8 parameters, then the drawn shape (32 points), then what came later
    enum RampParam { rShape = 0, rSync, rLength, rTime, rPeak, rRestart, rStart, rBars, rPoints = 8, rLevel = 40, rCount = 41, rShapePts = 42 };
    constexpr int maxShapePts = 16;            // a drawn shape: x, y and bend per point. Count 0 = the freehand table from before 2.2.
    constexpr int rampPoints = 32;
    enum RampStart { startNotes = 0, startPlay, startAudio, startBars };
    inline int rampStart (float n) { return juce::jlimit (0, 3, juce::roundToInt (n * 3.0f)); }
    inline int rampBars (float n)  { return 1 << juce::jlimit (0, 3, juce::roundToInt (n * 3.0f)); }      // 1, 2, 4, 8
    inline float rampLevelDb (float n) { return n * 60.0f - 60.0f; }
    struct Length { const char* name; double beats; };
    constexpr Length lengths[] = { { "1/16", 0.25 }, { "1/8", 0.5 }, { "1/4", 1 }, { "1/2", 2 }, { "1 bar", 4 }, { "2 bars", 8 }, { "4 bars", 16 }, { "8 bars", 32 }, { "16 bars", 64 } };
    constexpr int numLengths = 9;
    inline const Length& lengthOf (float n) { return lengths[juce::jlimit (0, numLengths - 1, juce::roundToInt (n * (float) (numLengths - 1)))]; }
    inline float rampSeconds (float n) { return 0.05f * std::pow (1200.0f, n); }        // 50 ms .. 60 s

    // ---- LFO: the drawn shape sits at the same numbers as the LFO Ramp's, so both use the same editor
    enum LfoParam { lShape = 0, lSync, lLength, lRate, lPhase, lFade, lWidth, lSmooth, lDir, lRestart, lLevel, lSeed, lDelay, lDelayMs, lCount = rCount, lShapePts = rShapePts };
    enum LfoShape { lfoSine = 0, lfoTriangle, lfoUp, lfoDown, lfoSquare, lfoRandom, lfoDraw };
    enum LfoRestart { lfoSong = 0, lfoNotes, lfoAudio, lfoFree };
    inline int lfoShape (float n)   { return juce::jlimit (0, 6, juce::roundToInt (n * 6.0f)); }
    inline int fourth (float n)     { return juce::jlimit (0, 3, juce::roundToInt (n * 3.0f)); }
    constexpr Length rates[] = { { "1/64", 0.0625 }, { "1/32", 0.125 }, { "1/16T", 1.0 / 6.0 }, { "1/16", 0.25 }, { "1/16D", 0.375 }, { "1/8T", 1.0 / 3.0 }, { "1/8", 0.5 }, { "1/8D", 0.75 },
                                 { "1/4T", 2.0 / 3.0 }, { "1/4", 1 }, { "1/4D", 1.5 }, { "1/2T", 4.0 / 3.0 }, { "1/2", 2 }, { "1/2D", 3 }, { "1 bar", 4 }, { "2 bars", 8 }, { "4 bars", 16 }, { "8 bars", 32 }, { "16 bars", 64 } };
    constexpr int numRates = 19;
    inline float rateNorm (int k) { return (float) k / (float) (numRates - 1); }
    inline const Length& rateOf (float n) { return rates[juce::jlimit (0, numRates - 1, juce::roundToInt (n * (float) (numRates - 1)))]; }
    // Delay: how long the LFO waits before it starts. Note lengths, or milliseconds.
    inline int delayStep (float n) { return juce::jlimit (0, numRates, juce::roundToInt (n * (float) numRates)); }      // 0 = off
    inline double delaySeconds (float n, bool ms, double beatsPerSec) { return ms ? (double) fadeSeconds (n) : delayStep (n) == 0 ? 0.0 : rates[delayStep (n) - 1].beats / beatsPerSec; }
    inline juce::String delayText (float n, bool ms) { return ms ? (n < 0.005f ? juce::String ("0 ms") : secondsText (fadeSeconds (n))) : delayStep (n) == 0 ? juce::String ("Off") : juce::String (rates[delayStep (n) - 1].name); }
    inline float lfoHz (float n) { return 0.02f * std::pow (2000.0f, n); }              // 0.02 .. 40 Hz

    // ---- ADSR: the curves (bends) are set in the picture
    enum AdsrParam { eAttack = 0, eDecay, eSustain, eRelease, eVelocity, eHold, eLevel, eStart, eBars, eRestart, eBendA, eBendD, eBendR };

    // ---- Sequencer and Gate: the same settings, then a height and a state (off, on, tied to the next) per step
    enum StepParam { sSteps = 0, sRate, sSwing, sLength, sRun, sOrder, sLevel, sChance, sSeed, sGlide, sRelease, sFloor, sVals, sOns = sVals + 32, sReps = sOns + 32, sScale = sReps + 32, sRoot, sRange, sAttack = sGlide };
    constexpr int maxSteps = 32;
    enum StepRun { runSong = 0, runNotes, runAudio };
    enum StepOrder { orderForward = 0, orderBackward, orderPingPong, orderRandom };
    inline int stepCount (float n) { return 1 + juce::roundToInt (juce::jlimit (0.0f, 1.0f, n) * (float) (maxSteps - 1)); }
    constexpr int maxReps = 4;                  // a step can play up to four times
    inline int repsOf (float n)     { return 1 + juce::jlimit (0, maxReps - 1, juce::roundToInt (n * (float) (maxReps - 1))); }
    inline float repsNorm (int r)   { return (float) (r - 1) / (float) (maxReps - 1); }

    // ---- scales: one bit per semitone above the root
    struct Scale { const char* name; int notes; };
    constexpr Scale scales[] = { { "Off", 0 }, { "Major", 0xab5 }, { "Minor", 0x5ad }, { "Harmonic minor", 0x9ad }, { "Melodic minor", 0xaad }, { "Dorian", 0x6ad }, { "Phrygian", 0x5ab }, { "Lydian", 0xad5 },
                                 { "Mixolydian", 0x6b5 }, { "Major pentatonic", 0x295 }, { "Minor pentatonic", 0x4a9 }, { "Blues", 0x4e9 }, { "Chromatic", 0xfff } };
    constexpr int numScales = 13;
    constexpr const char* noteNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    inline int scaleOf (float n) { return juce::jlimit (0, numScales - 1, juce::roundToInt (n * (float) (numScales - 1))); }
    inline int rootOf (float n)  { return juce::jlimit (0, 12, juce::roundToInt (n * 12.0f)) - 1; }      // -1 = the note that's played, 0..11 = C..B
    inline int octavesOf (float n) { return 1 + juce::jlimit (0, 3, juce::roundToInt (n * 3.0f)); }
    // the nearest note of the scale, in semitones above the root
    inline int snapSemis (float v, int scale, int octaves)
    {
        const float want = juce::jlimit (0.0f, 1.0f, v) * (float) (octaves * 12);
        int best = 0;
        for (int k = 0; k <= octaves * 12; ++k)
            if ((scales[scale].notes >> (k % 12) & 1) != 0 && std::abs ((float) k - want) < std::abs ((float) best - want)) best = k;
        return best;
    }
    inline float gateAttack (float n)  { return 0.0005f * std::pow (1000.0f, n); }      // 0.5 ms .. 0.5 s
    inline float gateRelease (float n) { return 0.001f * std::pow (2000.0f, n); }       // 1 ms .. 2 s
    inline bool isSteps (NodeType t) { return t == NodeType::sequencer || t == NodeType::gate; }
    inline bool hasShape (NodeType t) { return t == NodeType::ramp || t == NodeType::lfo; }

    enum SideParam { scGain = 0, scThreshold, scRelease };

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
            s.push_back ({ NodeType::plugin,   "Plugin",    Category::plugin, { "In", "Sidechain" }, { "Out" }, {}, "A VST3 plugin. Double-click to open its window." });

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
                for (int c = 1; c <= mixerMaxChannels; ++c)
                    m.params.push_back ({ "Ch " + juce::String (c) + " Enters at", 0.0f, 0, {}, [] (float n) { return n; },
                                          [c] (float n) { return juce::String (juce::roundToInt (enterAt (n, c - 1, mixerMinChannels) * 100.0f)) + " %"; }, ParamKind::field });
                for (int c = 1; c <= mixerMaxChannels; ++c)
                    m.params.push_back ({ "Ch " + juce::String (c) + " Fade", 0.0f, 0, {}, fadeSeconds,
                                          [] (float n) { return n < 0.005f ? juce::String ("0") : secondsText (fadeSeconds (n)); }, ParamKind::field });
                m.params.push_back ({ "Fall", 0.0f, 2, { "Reverse fall", "Fall together" }, [] (float n) { return n; },
                                      [] (float n) { return juce::String (n > 0.5f ? "Fall together" : "Reverse fall"); } });
                m.ctrlIns = { { "LFO", Signal::modulation } };
                s.push_back (m);
            }
            // ---- sound modules
            {
                auto pct = [] (float n) { return juce::String (juce::roundToInt (n * 100.0f)) + " %"; };
                auto same = [] (float n) { return n; };
                auto pctP = [=] (const char* name, float d) { return ParamSpec { name, d, 0, {}, same, pct }; };
                const ParamSpec attack { "Attack", 0.175f, 0, {}, attackSec, [] (float n) { return secondsText (attackSec (n)); } };
                const ParamSpec release { "Release", 0.54f, 0, {}, releaseSec, [] (float n) { return secondsText (releaseSec (n)); } };
                const ParamSpec level { "Level", 0.708f, 0, {}, levelGain, [] (float n) { return n < 0.01f ? juce::String ("-inf") : juce::String (juce::Decibels::gainToDecibels (levelGain (n)), 1) + " dB"; } };
                const ParamSpec play { "Play", 0.0f, 2, { "Notes", "Always" }, same, [] (float n) { return juce::String (n > 0.5f ? "Always" : "Notes"); } };
                const ParamSpec start { "Start", 0.0f, 6, { "Off", "1/16", "1/8", "1/4", "1/2", "1 bar" }, same,
                                        [] (float n) { const char* t[] = { "Off", "1/16", "1/8", "1/4", "1/2", "1 bar" }; return juce::String (t[juce::jlimit (0, 5, juce::roundToInt (n * 5.0f))]); } };
                const std::vector<ControlPin> pins { { "Gate", Signal::trigger }, { "Pitch", Signal::pitch } };
                auto osc = [&] (NodeType t, const char* name, ParamSpec shape, bool fold, float voices, const char* help)
                {
                    NodeSpec o { t, name, Category::sound, {}, { "Out" }, {}, help, pins, {} };
                    ParamSpec f = pctP ("Fold", 0.0f);
                    if (! fold) f.kind = ParamKind::hidden;
                    o.params = { shape, f,
                        { "Ratio", 6.0f / (float) (numRatios - 1), 0, {}, same, [] (float n) { const auto r = ratioOf (n); return juce::String (r.a) + ":" + juce::String (r.b); }, ParamKind::field },
                        { "Semitones", 0.5f, 0, {}, [] (float n) { return (n - 0.5f) * 96.0f; },
                          [] (float n) { const float v = (n - 0.5f) * 96.0f; return (v > 0.004f ? "+" : "") + juce::String (std::abs (v) < 0.005f ? 0.0f : v, 2) + " st"; }, ParamKind::field },
                        { "Hz", 0.5f, 0, {}, [] (float n) { return (n - 0.5f) * 200.0f; },
                          [] (float n) { const float v = (n - 0.5f) * 200.0f; return (v > 0.004f ? "+" : "") + juce::String (std::abs (v) < 0.005f ? 0.0f : v, 2) + " Hz"; }, ParamKind::field },
                        { "Voices", voices, 0, {}, [] (float n) { return (float) (1 + juce::roundToInt (n * 15.0f)); }, [] (float n) { return juce::String (1 + juce::roundToInt (n * 15.0f)); } },
                        pctP ("Detune", 0.35f), pctP ("Stereo", 0.8f), attack, release, level, play, start };
                    s.push_back (o);
                };
                osc (NodeType::oscSaw, "Saw", pctP ("Skew", 0.5f), true, 6.0f / 15.0f, "Saw oscillator, played by the track's notes. Start = how long after the note it comes in.");
                osc (NodeType::oscTriangle, "Triangle", pctP ("Skew", 0.5f), true, 0.0f, "Triangle oscillator. Fold adds harmonics; Skew leans it towards a saw.");
                osc (NodeType::oscSquare, "Square", pctP ("PWM", 0.5f), false, 0.0f, "Square oscillator with pulse width. Drop an LFO on PWM to make it move.");
                NodeSpec z { NodeType::noise, "Noise", Category::sound, {}, { "Out" }, {}, "Noise, played by the track's notes. Start = how long after the note it comes in.", { { "Gate", Signal::trigger } }, {} };
                z.params = { { "Colour", 0.0f, 3, { "White", "Pink", "Brown" }, same, [] (float n) { return juce::String (n < 0.25f ? "White" : n < 0.75f ? "Pink" : "Brown"); } },
                             pctP ("Stereo", 1.0f), attack, release, level, play, start };
                s.push_back (z);

                NodeSpec f { NodeType::multiFilter, "Multi Filter", Category::filter, { "In" }, { "Out" }, {}, "The five filters of MultiFilter: Moog, Sallen-Key, State Variable, Acid and Scream." };
                auto names = [] (juce::StringArray a) { return [a] (float n) { return a[juce::jlimit (0, a.size() - 1, juce::roundToInt (n * (float) (a.size() - 1)))]; }; };
                const juce::StringArray types { "Moog", "S-Key", "SVF", "Acid", "Scream" }, modes { "Low-pass", "High-pass", "Band-pass" }, slopes { "6 dB", "12 dB", "24 dB" };
                f.params = { { "Type", 0.5f, 5, types, same, names (types) }, { "Mode", 0.0f, 3, modes, same, names (modes) }, { "Slope", 1.0f, 3, slopes, same, names (slopes) },
                             { "Cutoff", 0.566f, 0, {}, [] (float n) { return logMap (n, 20.0f, 20000.0f); }, [] (float n) { return hzText (logMap (n, 20.0f, 20000.0f)); } },
                             pctP ("Reso", 0.3f),
                             { "Drive", 0.0f, 0, {}, [] (float n) { return n * 24.0f; }, [] (float n) { return juce::String (n * 24.0f, 1) + " dB"; } },
                             pctP ("Mix", 1.0f) };
                s.push_back (f);

                NodeSpec r { NodeType::ramp, "LFO Ramp", Category::control, {}, {}, {}, "Plays its shape once per note, or when you press play, when a sound comes in, or every few bars (Start). Drag the purple pin to any knob, or to a Mixer's LFO pin to bring its channels in one after the other.",
                             { { "Trigger", Signal::trigger } }, { { "LFO", Signal::modulation }, { "End", Signal::trigger } } };
                const juce::StringArray shapes { "Triangle", "Up", "Down", "Draw" };
                r.params = { { "Shape", 0.0f, 4, shapes, same, names (shapes) },
                             { "Sync", 0.0f, 2, { "Synced", "Free" }, same, [] (float n) { return juce::String (n > 0.5f ? "Free" : "Synced"); } },
                             { "Rate", 0.75f, 0, {}, [] (float n) { return (float) lengthOf (n).beats; }, [] (float n) { return juce::String (lengthOf (n).name); } },
                             { "Time", 0.62f, 0, {}, rampSeconds, [] (float n) { return secondsText (rampSeconds (n)); } },
                             pctP ("Peak", 0.5f),
                             { "Restart", 0.0f, 2, { "After release", "Every note" }, same, [] (float n) { return juce::String (n > 0.5f ? "Every note" : "After release"); } },
                             { "Start", 0.0f, 4, { "Notes", "Play", "Audio", "Bars" }, same, names ({ "Notes", "Play", "Audio", "Bars" }) },
                             { "Every", 0.0f, 4, { "1 bar", "2 bars", "4 bars", "8 bars" }, same, names ({ "1 bar", "2 bars", "4 bars", "8 bars" }) } };
                for (int k = 0; k < rampPoints; ++k)
                {
                    const float t = (float) k / (float) (rampPoints - 1);
                    r.params.push_back ({ "Point " + juce::String (k + 1), t * t * (3.0f - 2.0f * t), 0, {}, same, pct, ParamKind::hidden });
                }
                r.params.push_back ({ "Level", 0.4f, 0, {}, rampLevelDb, [] (float n) { return juce::String (juce::roundToInt (rampLevelDb (n))) + " dB"; } });
                r.params.push_back ({ "Points", 2.0f / (float) maxShapePts, 0, {}, same, pct, ParamKind::hidden });
                for (int k = 0; k < maxShapePts; ++k)
                    for (const char* what : { " x", " y", " bend" })
                        r.params.push_back ({ "Point " + juce::String (k + 1) + what, what[1] == 'b' ? 0.5f : k == 0 ? 0.0f : 1.0f, 0, {}, same, pct, ParamKind::hidden });
                s.push_back (r);

                NodeSpec m { NodeType::notes, "Notes", Category::control, {}, {}, {}, "The track's notes as signals: Gate (on while a note is held), Pitch and Velocity.", {},
                             { { "Gate", Signal::trigger }, { "Pitch", Signal::pitch }, { "Velocity", Signal::modulation } } };
                m.params = { { "Glide", 0.0f, 0, {}, fadeSeconds, [] (float n) { return n < 0.005f ? juce::String ("Off") : secondsText (fadeSeconds (n)); } } };
                s.push_back (m);

                auto hid = [=] (const char* name, float d) { return ParamSpec { name, d, 0, {}, same, pct, ParamKind::hidden }; };
                const ParamSpec trackLevel { "Level", 0.4f, 0, {}, rampLevelDb, [] (float n) { return juce::String (juce::roundToInt (rampLevelDb (n))) + " dB"; } };
                auto rate = [=] (const char* name, int k) { return ParamSpec { name, rateNorm (k), 0, {}, [] (float n) { return (float) rateOf (n).beats; }, [] (float n) { return juce::String (rateOf (n).name); } }; };

                NodeSpec l { NodeType::lfo, "LFO", Category::control, {}, {}, {}, "Goes round and round. Drag the purple pin to any knob. Cycle (yellow) ticks at the start of every round.",
                             { { "Trigger", Signal::trigger } }, { { "LFO", Signal::modulation }, { "Cycle", Signal::trigger } } };
                const juce::StringArray lfoShapes { "Sine", "Tri", "Up", "Down", "Sqr", "Rnd", "Draw" }, dirs { "One way", "Both ways" }, restarts { "Song", "Notes", "Audio", "Free" };
                l.params = { { "Shape", 0.0f, 7, lfoShapes, same, names (lfoShapes) },
                             { "Sync", 0.0f, 2, { "Synced", "Free" }, same, names ({ "Synced", "Free" }) },
                             rate ("Rate", 9),
                             { "Rate", 0.515f, 0, {}, lfoHz, [] (float n) { const float h = lfoHz (n); return juce::String (h, h < 1.0f ? 2 : h < 10.0f ? 1 : 0) + " Hz"; } },
                             { "Phase", 0.0f, 0, {}, same, [] (float n) { return juce::String (juce::roundToInt (n * 360.0f)) + juce::String (juce::CharPointer_UTF8 ("\xc2\xb0")); } },
                             { "Fade in", 0.0f, 0, {}, fadeSeconds, [] (float n) { return n < 0.005f ? juce::String ("Off") : secondsText (fadeSeconds (n)); } },
                             pctP ("Width", 0.5f), pctP ("Smooth", 0.0f),
                             { "Moves", 0.0f, 2, dirs, same, names (dirs) },
                             { "Restart", 0.0f, 4, restarts, same, names (restarts) },
                             trackLevel, hid ("Seed", 0.37f) };
                l.params.push_back ({ "Delay", 0.0f, 0, {}, same, [] (float n) { return delayText (n, false); } });
                l.params.push_back (hid ("Delay in ms", 0.0f));
                while ((int) l.params.size() < lCount) l.params.push_back (hid ("-", 0.0f));
                l.params.push_back (hid ("Points", 3.0f / (float) maxShapePts));
                for (int k = 0; k < maxShapePts; ++k)
                {
                    const juce::String pt = "Point " + juce::String (k + 1);
                    l.params.push_back (hid ("x", k == 0 ? 0.0f : k == 1 ? 0.5f : 1.0f)); l.params.back().name = pt + " x";
                    l.params.push_back (hid ("y", k == 1 ? 1.0f : 0.0f));                 l.params.back().name = pt + " y";
                    l.params.push_back (hid ("b", 0.5f));                                 l.params.back().name = pt + " bend";
                }
                s.push_back (l);

                NodeSpec e { NodeType::adsr, "ADSR", Category::control, {}, {}, {}, "Attack, decay, sustain, release. Drag the points in the picture, or the small dots to bend the lines. Start chooses what plays it, so it works on audio tracks too.",
                             { { "Trigger", Signal::trigger } }, { { "Env", Signal::modulation }, { "End", Signal::trigger } } };
                const juce::StringArray starts { "Notes", "Play", "Audio", "Bars" }, everyBars { "1 bar", "2 bars", "4 bars", "8 bars" }, again { "After release", "Every note" };
                auto env = [=] (const char* name, float d, float (*f) (float)) { return ParamSpec { name, d, 0, {}, f, [f] (float n) { return secondsText (f (n)); } }; };
                e.params = { env ("Attack", 0.25f, attackSec), env ("Decay", 0.5f, releaseSec), pctP ("Sustain", 0.6f), env ("Release", 0.54f, releaseSec), pctP ("Velocity", 0.0f),
                             rate ("Hold", 9), trackLevel,
                             { "Start", 0.0f, 4, starts, same, names (starts) }, { "Every", 0.0f, 4, everyBars, same, names (everyBars) }, { "Restart", 1.0f, 2, again, same, names (again) },
                             hid ("Attack bend", 0.5f), hid ("Decay bend", 0.35f), hid ("Release bend", 0.35f) };
                s.push_back (e);

                const juce::StringArray runs { "Song", "Notes", "Audio" }, orders { "Forward", "Backward", "Ping-pong", "Random" };
                auto steps = [&] (NodeSpec n, bool gateBox)
                {
                    n.params = { { "Steps", 15.0f / 31.0f, 0, {}, [] (float v) { return (float) stepCount (v); }, [] (float v) { return juce::String (stepCount (v)); } },
                                 rate ("Rate", 3), pctP ("Swing", 0.0f), pctP ("Length", gateBox ? 0.7f : 0.5f),
                                 { "Run", 0.0f, 3, runs, same, names (runs) }, { "Order", 0.0f, 4, orders, same, names (orders) },
                                 trackLevel, pctP ("Chance", 1.0f), hid ("Seed", 0.37f) };
                    if (gateBox)
                    {
                        n.params.push_back (env ("Attack", 0.2f, gateAttack));
                        n.params.push_back (env ("Release", 0.4f, gateRelease));
                        n.params.push_back (pctP ("Floor", 0.0f));
                    }
                    else { n.params.push_back (pctP ("Glide", 0.0f)); n.params.push_back (hid ("-", 0.0f)); n.params.push_back (hid ("-", 0.0f)); }
                    static constexpr float tune[16] = { 1.0f, 0.3f, 0.55f, 0.2f, 0.8f, 0.35f, 0.65f, 0.1f, 0.9f, 0.3f, 0.5f, 0.7f, 0.2f, 0.6f, 0.4f, 0.75f };
                    static constexpr int chop[16] = { 1, 0, 1, 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 1, 1 };
                    for (int k = 0; k < maxSteps; ++k) { n.params.push_back (hid ("-", gateBox ? 1.0f : tune[k % 16])); n.params.back().name = "Step " + juce::String (k + 1); }
                    for (int k = 0; k < maxSteps; ++k) { n.params.push_back (hid ("-", ! gateBox || chop[k % 16] != 0 ? 0.5f : 0.0f)); n.params.back().name = "Step " + juce::String (k + 1) + " on"; }
                    for (int k = 0; k < maxSteps; ++k) { n.params.push_back (hid ("-", 0.0f)); n.params.back().name = "Step " + juce::String (k + 1) + " repeat"; }
                    if (! gateBox)
                    {
                        auto list = [=] (const char* name, int first, juce::StringArray a) { return ParamSpec { name, (float) first / (float) (a.size() - 1), a.size(), a, same, names (a), ParamKind::menu }; };
                        juce::StringArray sc, roots { "Played note" };
                        for (auto& x : scales) sc.add (x.name);
                        for (auto* x : noteNames) roots.add (x);
                        n.params.push_back (list ("Scale", 0, sc));
                        n.params.push_back (list ("Root", 1, roots));
                        n.params.push_back (list ("Range", 1, { "1 octave", "2 octaves", "3 octaves", "4 octaves" }));
                    }
                    s.push_back (n);
                };
                const std::vector<ControlPin> clock { { "Clock", Signal::trigger }, { "Reset", Signal::trigger } };
                steps ({ NodeType::sequencer, "Sequencer", Category::control, {}, {}, {}, "Steps (purple) moves knobs, Gate (yellow) starts sounds, LFOs and ADSRs. Draw in the bars; click the squares below to switch steps on or off.",
                         clock, { { "Steps", Signal::modulation }, { "Gate", Signal::trigger }, { "Pitch", Signal::pitch } } }, false);
                steps ({ NodeType::gate, "Gate", Category::level, { "In" }, { "Out" }, {}, "Chops the sound that goes through it. Its pattern also comes out: Pattern (purple) moves knobs, Gate (yellow) starts things.",
                         clock, { { "Pattern", Signal::modulation }, { "Gate", Signal::trigger } } }, true);

                NodeSpec sc { NodeType::sidechain, "Sidechain", Category::io, {}, { "Out" }, {}, "What another track sends to this one's channels 3/4. Out is its sound, Level (purple) follows how loud it is, Trigger (yellow) ticks on every hit.",
                              {}, { { "Level", Signal::modulation }, { "Trigger", Signal::trigger } } };
                sc.params = { { "Gain", 0.5f, 0, {}, [] (float n) { return n * 48.0f - 24.0f; }, [] (float n) { const float db = n * 48.0f - 24.0f; return (db > 0.05f ? "+" : "") + juce::String (db, 1) + " dB"; } },
                              { "Trigger", 0.6f, 0, {}, rampLevelDb, [] (float n) { return juce::String (juce::roundToInt (rampLevelDb (n))) + " dB"; } },
                              env ("Release", 0.42f, releaseSec) };
                s.push_back (sc);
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

    // switches and settings that only make sense by hand stay out of reach of the wires
    inline bool canBeModulated (NodeType t, int i)
    {
        const auto& p = get (t).params[(size_t) i];
        if (p.kind == ParamKind::hidden) return false;
        if (t == NodeType::mixer) return i >= 1 && i <= mixerMaxChannels * 3;
        if (t == NodeType::ramp)  return i == rLength || i == rTime || i == rPeak;
        if (t == NodeType::lfo)   return (i >= lLength && i <= lSmooth) || i == lDelay;
        if (t == NodeType::adsr)  return i <= eHold;
        if (isSteps (t))          return i <= sLength || i == sChance || (i >= sGlide && i <= sFloor);
        if (t == NodeType::noise) return i < nPlay;
        if (get (t).category == Category::sound) return i < oPlay;
        return true;
    }

    // Colour code: the same in every skin, so a colour always means the same thing.
    const juce::Colour audioColour { 0xffff5a6e };         // red: audio wires and pins

    inline juce::Colour signalColour (Signal s)
    {
        return s == Signal::modulation ? juce::Colour (0xffb78cff)      // purple: modulation
             : s == Signal::trigger    ? juce::Colour (0xffffe14d)      // yellow: triggers
                                       : juce::Colour (0xffff9d42);     // orange: pitch
    }
    // purple and yellow can open gates and move knobs; pitch goes to pitch pins, or to a knob as keyboard tracking
    struct SignalInfo { Signal signal = Signal::modulation; bool hasDepth = true, bothWays = false; };      // bothWays: swings around the knob
    inline bool signalFits (Signal from, Signal pin) { return (from == Signal::pitch) == (pin == Signal::pitch); }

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
            case Category::sound:  return audioColour;                 // red: where sound starts
            case Category::control: return signalColour (Signal::modulation);   // purple
        }
        return juce::Colours::white;
    }
}
