#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"
#include "PluginList.h"

namespace Pal
{
    const juce::Colour bg { 0xff1b1b1e }, gridMinor { 0xff222226 }, gridMajor { 0xff29292e },
        bar { 0xff232327 }, barEdge { 0xff34343a }, node { 0xff2e2e33 }, nodeHeader { 0xff37373d },
        nodeEdge { 0xff45454c }, text { 0xffe7e7ea }, dim { 0xff8d8d97 }, faint { 0xff55555e },
        knob { 0xff4a4a52 }, accent { 0xffffb84d }, danger { 0xffff5a6e };
}

juce::Font uiFont (float h, bool bold = false);

//==============================================================================
class GridLook : public juce::LookAndFeel_V4
{
public:
    GridLook();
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
    void mouseExit (const juce::MouseEvent&) override { hover = {}; repaint(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

    void fitAll();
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
    };
    enum class HitKind { none, node, header, power, solo, edit, inPort, outPort, param, wireHandle, wire };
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
    void showWireMenu (int wireUid);
    void showCanvasMenu (juce::Point<float> canvasPos, int connectNode = 0, int connectPort = -1, bool connectFromOutput = true);
    void showParamMenu (int uid, int param);
    void setParamNorm (RackNode&, int param, float v);
    void updateHint (const Hit&);
    void timerCallback() override;

    PlugRackProcessor& proc;
    PlugRackEditor& editor;
    Rack& rack;

    std::set<int> selected;
    Hit hover, down;
    juce::Point<float> lastMouse, downScreen, dragCanvas;
    std::map<int, juce::Point<float>> dragStart;
    bool dragging = false, panning = false;
    float paramStart = 0.0f;

    // wire being drawn
    bool wiring = false, wiringFromOutput = true;
    int wireNode = 0, wirePort = 0;
    bool rewiring = false;      // an existing wire was picked up
    float rewireGain = 0.0f;
    juce::Point<float> wireEnd;

    std::map<int, float> levels;
};

//==============================================================================
class MacroStrip : public juce::Component, private juce::Timer
{
public:
    MacroStrip (PlugRackProcessor&);
    ~MacroStrip() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();

private:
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
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        juce::TextButton followButton { "Follow" }, riseButton, fallButton;
        juce::Slider startSlider;
        juce::Rectangle<int> labelArea;
    };
    void showMenu (int index);
    void rename (int index);
    void showDelayMenu (int index, bool rise, juce::Component* target);
    void timerCallback() override;

    PlugRackProcessor& proc;
    juce::OwnedArray<MacroKnob> knobs;
    juce::Slider masterKnob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> masterAttachment;
    juce::TextButton reverseButton { "Reverse fall" }, togetherButton { "Fall together" };
    juce::Rectangle<int> masterArea;
    bool blink = false;
};

//==============================================================================
class PlugRackEditor : public juce::AudioProcessorEditor, private juce::ChangeListener
{
public:
    explicit PlugRackEditor (PlugRackProcessor&);
    ~PlugRackEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    void openPluginWindow (int uid);
    void closePluginWindow (int uid);
    void openBrowserForNewNode (juce::Point<float> canvasPos, int connectNode = 0, int connectPort = -1, bool fromOutput = true);
    void openBrowserForSlot (int uid);
    void showUtilityMenu (juce::Point<float> canvasPos);
    static void addUtilityItems (juce::PopupMenu&, std::function<void (NodeType)> onPick);
    void showError (const juce::String&);

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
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
    juce::TextButton addPluginButton { "+ Plugin" }, addUtilButton { "+ Utility" }, templatesButton { "Templates" },
                     openButton { "Open..." }, saveButton { "Save As..." }, fitButton { "Fit" };
    std::map<int, std::unique_ptr<PluginWindow>> windows;
    std::map<int, juce::Point<int>> windowPositions;
    std::unique_ptr<juce::FileChooser> chooser;

    // where the next picked plugin goes
    struct Pending { int slot = 0; juce::Point<float> pos; int connectNode = 0, connectPort = -1; bool fromOutput = true; } pending;

    juce::Rectangle<int> topBar;
    bool sizeReady = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlugRackEditor)
};
