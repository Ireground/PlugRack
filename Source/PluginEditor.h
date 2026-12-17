#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"
#include "PluginList.h"
#include "IregroundTheme.h"

// The GUI's colours. They follow the skin; the boxes' own colours (NodeSpecs::categoryColour),
// the pins and the wires never change.
namespace Pal
{
    inline juce::Colour bg, gridMinor, gridMajor, bar, barEdge, text, dim, faint, accent, onFill,
        menu, menuHi, btn, btnOver, btnDown, field, masterFill,
        node, nodeHeader, nodeEdge, nText, nDim, nFaint, knob, well, soloOff;     // boxes
    inline int knobStyle = -1;       // -1 = Grid's own flat knob, otherwise as in IregroundTheme.h
    inline bool light = false;
    const juce::Colour danger { 0xffff5a6e }, solo { 0xffffb84d };
    void apply();                    // reads the current theme
}

juce::Font uiFont (float h, bool bold = false);

//==============================================================================
class GridLook : public juce::LookAndFeel_V4
{
public:
    GridLook();
    void refreshColours();
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    juce::Font getPopupMenuFont() override { return uiFont (14.0f); }
    void fillTextEditorBackground (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int w, int h, juce::TextEditor&) override;
};

//==============================================================================
class PluginWindow : public juce::DocumentWindow
{
public:
    PluginWindow (juce::AudioPluginInstance&, const juce::String& title, std::function<void()> onClose);
    ~PluginWindow() override;
    void closeButtonPressed() override { if (onClose) onClose(); }
    void showAndRegister();
private:
    std::function<void()> onClose;
    void* registeredHandle = nullptr;
};

//==============================================================================
class PluginBrowser : public juce::Component, private juce::ListBoxModel, private juce::TextEditor::Listener, private juce::KeyListener
{
public:
    PluginBrowser();
    void open (const juce::String& heading);
    void themeChanged();
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    bool keyPressed (const juce::KeyPress& k, juce::Component*) override { return keyPressed (k); }

    std::function<void (const juce::String& path, const juce::String& name)> onPick;
    std::function<void()> onClose;

    static std::vector<PluginList::Entry>& entries();
    static void rescan();
    static juce::StringArray recent();
    static void addRecent (const juce::String& path);

private:
    int getNumRows() override { return (int) shown.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override { pick (row); }
    void returnKeyPressed (int row) override { pick (row); }
    void textEditorTextChanged (juce::TextEditor&) override { refilter(); }
    void textEditorReturnKeyPressed (juce::TextEditor&) override { pick (juce::jmax (0, list.getSelectedRow())); }
    void textEditorEscapeKeyPressed (juce::TextEditor&) override { if (onClose) onClose(); }

    void refilter();
    void pick (int row);

    struct Row { PluginList::Entry e; bool recent = false; };
    std::vector<Row> shown;
    juce::String heading;
    juce::TextEditor search;
    juce::ListBox list { "plugins", this };
    juce::TextButton rescanButton { "Rescan" }, closeButton { "Close" };
};

//==============================================================================
// Searchable list of a plugin's parameters
class ParamPicker : public juce::Component, private juce::ListBoxModel, private juce::TextEditor::Listener, private juce::KeyListener
{
public:
    struct Item { juce::String name, value; int id = 0; bool free = true; };
    ParamPicker();
    void open (const juce::String& heading, std::vector<Item>, std::function<void()> showMe, std::function<void (int id)> onPick);
    void close();
    void themeChanged();
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    bool keyPressed (const juce::KeyPress& k, juce::Component*) override { return keyPressed (k); }
    std::function<void()> onClose;
    juce::TextEditor search;

private:
    int getNumRows() override { return (int) shown.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override { pick (row); }
    void returnKeyPressed (int row) override { pick (row); }
    void textEditorTextChanged (juce::TextEditor&) override { refilter(); }
    void textEditorReturnKeyPressed (juce::TextEditor&) override { pick (juce::jmax (0, list.getSelectedRow())); }
    void textEditorEscapeKeyPressed (juce::TextEditor&) override { close(); }
    void refilter();
    void pick (int row);
    juce::String heading;
    std::vector<Item> items;
    std::vector<size_t> shown;
    std::function<void()> showMe;
    std::function<void (int)> onPick;
    juce::ListBox list { "parameters", this };
    juce::TextButton showButton { "Show me: I'll move the knob" }, closeButton { "Close" };
};

//==============================================================================
// Skins and theme adjustments, shared with the other Ireground plugins
class ThemePanel : public juce::Component, private juce::ChangeListener
{
public:
    ThemePanel();
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    std::function<void()> onChange;
    static constexpr int panelW = 372, panelH = 352;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    juce::Rectangle<float> skinArea (int i) const, accentArea (int i) const, tintArea (int i) const, sliderArea (int which) const, resetArea() const, closeArea() const;
    void setSlider (int which, float x);
    void changed (bool store);
    int dragSlider = -1;
};

//==============================================================================
// Small text box that opens right where it's needed: type, Enter to confirm, Esc to cancel
class QuickPrompt : public juce::Component
{
public:
    QuickPrompt();
    void open (const juce::String& title, const juce::String& current, juce::Rectangle<int> near, std::function<void (juce::String)>);
    void finish (bool accept);
    void paint (juce::Graphics&) override;
    void resized() override;
    void themeChanged();
    juce::TextEditor box;
private:
    juce::String title;
    std::function<void (juce::String)> done;
};

class PlugRackEditor;

//==============================================================================
class Canvas : public juce::Component, private juce::Timer
{
public:
    Canvas (PlugRackProcessor&, PlugRackEditor&);
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = {}; if (! wiring) choice = {}; repaint(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

    void fitAll();
    void flash (const juce::String& message);       // a note at the bottom for a few seconds
    void clearSelection() { selected.clear(); repaint(); }
    juce::Point<float> centreInCanvas() const { return toCanvas (getLocalBounds().getCentre().toFloat()); }
    juce::String hint;

private:
    struct Layout
    {
        struct Pin { juce::Point<float> pos; int port = 0; int wire = 0; bool first = false; };
        juce::Rectangle<float> box, header, power, solo, edit, body;
        std::vector<Pin> ins, outs;
        juce::Point<float> freePin (bool input, int port) const;
        std::vector<juce::Rectangle<float>> params;
        std::vector<juce::Rectangle<float>> lanes;      // Mixer channel rows
        juce::Rectangle<float> graph, addLane, removeLane, play, types;      // types: Saw, Triangle, Square
        struct CtrlPin { juce::Point<float> pos; int port = 0, wire = 0; bool first = true; };     // outputs: one pin per wire, plus a free one
        std::vector<CtrlPin> ctrlIns, ctrlOuts;
        struct PlugRow { int param = 0; juce::Rectangle<float> area; };
        std::vector<PlugRow> plugRows;                  // a VST3's parameters that have wires on them
        juce::Point<float> socket (int param, const ParamSpec&) const;      // where a wire lands on a knob
    };
    enum class HitKind { none, node, header, power, solo, edit, inPort, outPort, param, wireHandle, wirePan, wire, lane, addLane, removeLane,
                         ctrlIn, ctrlOut, modDot, modWire, modEnd, plugRow, shape, play, step, env, oscType };
    struct Hit { HitKind kind = HitKind::none; int node = 0, index = -1, wire = 0; };

    Layout layoutFor (const RackNode&) const;
    Hit hitTest (juce::Point<float> canvasPos) const;
    juce::Path wirePath (const RackWire&) const;
    bool wireEnds (const RackWire&, juce::Point<float>& a, juce::Point<float>& b) const;
    static juce::Path bezier (juce::Point<float> a, juce::Point<float> b);
    juce::Point<float> toCanvas (juce::Point<float> screen) const;
    juce::Point<float> toScreen (juce::Point<float> canvas) const;
    juce::Colour colourOf (const RackNode&) const;

    void drawNode (juce::Graphics&, const RackNode&, const Layout&);
    void drawKnob (juce::Graphics&, juce::Rectangle<float>, float norm, const ParamSpec&, juce::Colour, bool hot, bool learn);
    void showNodeMenu (int uid);
    void showWireMenu (int wireUid, juce::Point<float> canvasPos);
    void showLaneMenu (int uid, int lane);
    void drawMixer (juce::Graphics&, const RackNode&, const Layout&, juce::Colour);
    void drawBands (juce::Graphics&, const RackNode&, const Layout&, juce::Colour);
    void wireDots (const juce::Path&, juce::Point<float>& gain, juce::Point<float>& pan) const;
    float dotScale() const { return juce::jlimit (1.0f, 2.2f, 1.0f / rack.viewZoom); }      // zoomed out, the dots of the wire under the mouse stay big enough to grab
    void setMixerChannels (RackNode&, int channels);

    // what letting go of the dragged box would do
    struct Snap { int wire = 0; int srcNode = 0, srcPort = 0, dstNode = 0, dstPort = 0; bool valid() const { return wire != 0 || srcNode != 0; } };
    Snap findSnap (int uid) const;
    Snap snap;
    void showCanvasMenu (juce::Point<float> canvasPos, int connectNode = 0, int connectPort = -1, bool connectFromOutput = true, int connectSide = 0);
    void showParamMenu (int uid, int param);
    void setParamNorm (RackNode&, int param, float v);
    juce::String paramText (const RackNode&, int param) const;

    // control wires (purple, yellow, orange)
    struct ModTarget { int node = 0, kind = 0, index = -1; bool valid() const { return node != 0; } };
    ModTarget modTargetAt (juce::Point<float> canvasPos, int srcNode, int srcPort) const;
    bool modEnds (const ModWire&, juce::Point<float>& a, juce::Point<float>& b) const;
    void drawModWires (juce::Graphics&);
    void drawRing (juce::Graphics&, const RackNode&, int param, const ParamSpec&, juce::Rectangle<float>);
    void drawWave (juce::Graphics&, const RackNode&, juce::Rectangle<float>, juce::Colour);
    void drawRamp (juce::Graphics&, const RackNode&, const Layout&, juce::Colour);
    // LFO, ADSR, Sequencer and Gate
    void drawLfo (juce::Graphics&, const RackNode&, const Layout&, juce::Colour);
    void drawAdsr (juce::Graphics&, const RackNode&, const Layout&, juce::Colour);
    void drawSteps (juce::Graphics&, const RackNode&, const Layout&, juce::Colour);
    void drawPoints (juce::Graphics&, const RackNode&, const Layout&, juce::Colour);
    void drawPlay (juce::Graphics&, const RackNode&, const Layout&, juce::Colour, bool on);
    void drawTrackLevel (juce::Graphics&, float now, float level, juce::Rectangle<float>, juce::Colour);
    static bool isDrawn (const RackNode&);              // its shape is set to Draw
    struct StepArea { juce::Rectangle<float> bar, cell; };
    static StepArea stepArea (const RackNode&, const Layout&, int step);
    int stepAt (const RackNode&, const Layout&, juce::Point<float>, bool& onCell) const;      // -1 = none
    void stepDown (RackNode&, juce::Point<float>, const juce::ModifierKeys&);
    void stepDrag (RackNode&, juce::Point<float> from, juce::Point<float> to, const juce::ModifierKeys&);
    void showStepMenu (int uid, int step);
    void showChoices (int uid, int param);              // a setting with a list
    void swapDelayUnit (RackNode&);                     // the LFO's Delay: note lengths or ms
    static std::array<juce::Point<float>, 6> envHandles (const RackNode&, juce::Rectangle<float> graph);      // attack, decay + sustain, release, then the three bends
    static int envHandleAt (const RackNode&, const Layout&, juce::Point<float>);
    void envDrag (RackNode&, int handle, juce::Point<float>, bool fine);
    bool stepCells = false;
    float stepPaint = 0.0f;
    bool stepRepeats = false;       // Ctrl held on the squares: the drag sets repeats
    std::array<float, 3> envStart {};
    void drawPlugRows (juce::Graphics&, const RackNode&, const Layout&);
    void showModMenu (int wireUid);
    void showPluginParamMenu (int node, int srcNode, int srcPort);
    void showShapeMenu (int uid, int handle = -1);
    void showQualityMenu();
    struct ShapePt { float x, y, bend; };
    std::vector<ShapePt> shapeOf (const RackNode&) const;
    void setShape (RackNode&, const std::vector<ShapePt>&);
    juce::Rectangle<float> shapeArea (const RackNode&) const;
    int shapeHandleAt (const RackNode&, juce::Point<float>) const;
    void shapeDown (RackNode&, juce::Point<float>);
    void shapeDrag (RackNode&, juce::Point<float>, bool snap);
    int shapeHandle = -1;
    bool shapeNew = false;
    static juce::Rectangle<float> plugTrack (juce::Rectangle<float> row);
    float plugDepth (int node, int param) const;
    void setPlugDepth (int node, int param, float depth);
    bool ringEnd (const ModWire&, juce::Point<float>&) const;
    float plugFrom = 0.0f, plugTo = 0.0f;
    int plugPart = 0;                              // 0 the whole range, 1 its start, 2 its end
    bool modding = false, modFromInput = false;
    int modNode = 0, modPort = 0;                  // where the wire being drawn starts
    float modDepth = 0.5f;
    ModTarget modOver;
    int modHeld = 0, modKind = 0;                  // the wire whose end is being moved, and what kind of target its other end is on
    void pickUpMod (int wireUid, bool sourceEnd);
    juce::Rectangle<int> qualityArea;
    void updateHint (const Hit&);
    void timerCallback() override;

    PlugRackProcessor& proc;
    PlugRackEditor& editor;
    Rack& rack;

    std::set<int> selected;
    Hit hover, down;
    juce::Point<float> lastMouse, downScreen, dragCanvas;
    std::map<int, juce::Point<float>> dragStart;
    bool dragging = false, panning = false, lasso = false;
    juce::Point<float> lassoStart, lassoEnd;
    std::set<int> lassoKeep;
    juce::String message;
    juce::uint32 messageUntil = 0;
    void rename (int uid);
    float paramStart = 0.0f;
    bool fineDrag = false;          // Shift held

    // wire being drawn
    bool wiring = false, wiringFromOutput = true;
    int wireNode = 0, wirePort = 0;
    bool rewiring = false;      // an existing wire was picked up
    float rewireGain = 0.0f, rewirePan = 0.0f;
    int keptPosition = 0;
    void untangle (int uid);        // 0 = every box

    // Both / Left / Right: opens beside a free pin when the mouse rests on it, and inside a module when a wire is dragged to its pin
    struct Sides
    {
        int node = 0, port = 0;
        bool input = false, target = false, open = false;
        juce::Point<float> pin;
        juce::uint32 since = 0;
    } choice;
    int wireSide = 0, dropDefault = 0;      // 0 both, 1 left, 2 right
    juce::Rectangle<float> sideArea (const Sides&, int side) const;
    int sideAt (const Sides&, juce::Point<float>) const;         // -2 = outside, -1 = on the pin itself
    void offerSides (const Hit&, juce::Point<float>, bool target);
    void drawSideChoice (juce::Graphics&);
    juce::Point<float> wireEnd;

    std::map<int, float> levels;
    std::map<int, std::pair<float, float>> sides;          // left / right level of each wire
    std::array<float, 4> ioLevels {};
    std::map<int, std::array<float, NodeSpecs::mixerMaxChannels>> meters;     // Mixer channels
    std::array<float, NodeSpecs::mixerPerChannel> copiedLane {};
    bool laneCopied = false;
};

//==============================================================================
// A slider where holding Shift moves ten times finer. Shift can be pressed or released mid-drag without a jump.
class FineSlider : public juce::Slider
{
public:
    void mouseDown (const juce::MouseEvent& e) override
    {
        juce::Slider::mouseDown (e);
        last = e.position;
        exact = valueToProportionOfLength (getValue());
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! isEnabled() || e.mods.isPopupMenu()) return;
        const auto d = e.position - last;
        last = e.position;
        const bool bar = getSliderStyle() == LinearBar;
        const double full = bar ? (double) juce::jmax (1, getWidth()) : 250.0;
        exact = juce::jlimit (0.0, 1.0, exact + (bar ? d.x : d.x - d.y) / full * (e.mods.isShiftDown() ? 0.1 : 1.0));
        setValue (proportionOfLengthToValue (exact), juce::sendNotificationSync);
    }
private:
    juce::Point<float> last;
    double exact = 0.0;
};

class MacroStrip : public juce::Component, private juce::Timer
{
public:
    MacroStrip (PlugRackProcessor&);
    ~MacroStrip() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();
    void themeChanged();

    void mouseDown (const juce::MouseEvent&) override;

private:
    struct MacroKnob;
    struct Targets : public juce::Component
    {
        explicit Targets (MacroKnob& k) : owner (k) {}
        static constexpr int rowH = 26;
        struct Part { int row = -1, part = 0; };      // 0 the whole range, 1 its start, 2 its end
        void paint (juce::Graphics&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override { over = {}; repaint(); }
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override { held = {}; repaint(); }
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        juce::Rectangle<float> track (int row) const;
        int count() const;
        Part partAt (juce::Point<float>) const;
        juce::String valueText (const MacroTarget&, float v) const;
        MacroKnob& owner;
        Part over, held;
        float lo = 0, hi = 0, lastX = 0;
        int scroll = 0;
    };
    struct MacroKnob : public juce::Component
    {
        MacroKnob (MacroStrip&, int index);
        void paint (juce::Graphics&) override;
        void paintOverChildren (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void update();
        MacroStrip& owner;
        int index;
        FineSlider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        Targets targets { *this };
        juce::Rectangle<int> labelArea;
    };
    void showMenu (int index);
    void showMasterMenu();
    void showTargetMenu (int index, int target);
    void pickFor (int index, int node);
    void rename (int index);
    juce::PopupMenu delayMenu (int index, bool rise);
    void timerCallback() override;

    PlugRackProcessor& proc;
    juce::OwnedArray<MacroKnob> knobs;
    FineSlider masterKnob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> masterAttachment;
    juce::Rectangle<int> masterArea;
    bool blink = false;
};

//==============================================================================
class PlugRackEditor : public juce::AudioProcessorEditor, private juce::ChangeListener, private juce::Timer
{
public:
    explicit PlugRackEditor (PlugRackProcessor&);
    ~PlugRackEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void parentHierarchyChanged() override;
    void ask (const juce::String& title, const juce::String& current, juce::Component& where, juce::Rectangle<int> area, std::function<void (juce::String)>);

    void openPluginWindow (int uid);
    void closePluginWindow (int uid);
    void openBrowserForNewNode (juce::Point<float> canvasPos, int connectNode = 0, int connectPort = -1, bool fromOutput = true, int insertOnWire = 0, int side = 0);
    void openBrowserForSlot (int uid);
    void showUtilityMenu (juce::Point<float> canvasPos);
    static void addUtilityItems (juce::PopupMenu&, std::function<void (NodeType)> onPick);
    void showError (const juce::String&);
    ParamPicker picker;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void themeChanged();
    void undo();
    void redo();
    void clearPatch();
    bool hostKey (int keyCode, bool ctrl, bool shift);
    void* keyWindow = nullptr;
    void pickPlugin (const juce::String& path, const juce::String& name);
    void loadDescription (const juce::PluginDescription&);
    void showTemplates();
    void fillTransitionTemplate();
    void savePatch();
    void openPatch();

    PlugRackProcessor& proc;
    GridLook look;
    Canvas canvas;
    MacroStrip macros;
    PluginBrowser browser;
    ThemePanel themePanel;
    QuickPrompt prompt;
    juce::TextButton addPluginButton { "+ Plugin" }, addUtilButton { "+ Module" }, templatesButton { "Templates" },
                     openButton { "Open..." }, saveButton { "Save As..." }, fitButton { "Fit" }, themeButton { "Theme" }, clearButton { "Clear" },
                     undoButton { "Undo" }, redoButton { "Redo" };
    std::map<int, std::unique_ptr<PluginWindow>> windows;
    std::map<int, juce::Point<int>> windowPositions;
    std::unique_ptr<juce::FileChooser> chooser;

    // where the next picked plugin goes
    struct Pending { int slot = 0; juce::Point<float> pos; int connectNode = 0, connectPort = -1; bool fromOutput = true; int wire = 0, side = 0; } pending;

    juce::Rectangle<int> topBar;
    bool sizeReady = false;
    int shownTheme = -1, timerTicks = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlugRackEditor)
};
