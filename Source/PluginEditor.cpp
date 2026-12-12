#include "PluginEditor.h"
#include "KeyForward.h"

using namespace juce;

Font uiFont (float h, bool bold)
{
    auto o = FontOptions (h);
    return Font (bold ? o.withStyle ("Bold") : o);
}

namespace
{
    constexpr float headerH = 26.0f, portRow = 18.0f, portPad = 4.0f,
                    knobW = 52.0f, knobH = 56.0f, stepRowH = 26.0f, padB = 8.0f, gridStep = 24.0f;

    void askForText (const String& title, const String& message, const String& current, std::function<void (String)> done)
    {
        auto* w = new AlertWindow (title, message, MessageBoxIconType::NoIcon);
        w->addTextEditor ("t", current);
        w->addButton ("OK", 1, KeyPress (KeyPress::returnKey));
        w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        w->enterModalState (true, ModalCallbackFunction::create ([w, done] (int r)
        {
            if (r == 1 && done) done (w->getTextEditorContents ("t"));
        }), true);
    }

    PopupMenu::Options menuAt (Component*)
    {
        const auto m = Desktop::getMousePosition();
        return PopupMenu::Options().withTargetScreenArea (Rectangle<int> (m.x, m.y, 1, 1)).withStandardItemHeight (22);
    }
}

//==============================================================================
GridLook::GridLook()
{
    setColour (PopupMenu::backgroundColourId, Colour (0xff26262b));
    setColour (PopupMenu::textColourId, Pal::text);
    setColour (PopupMenu::headerTextColourId, Pal::dim);
    setColour (PopupMenu::highlightedBackgroundColourId, Colour (0xff3d3d45));
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (TextButton::textColourOffId, Pal::text);
    setColour (TextEditor::textColourId, Pal::text);
    setColour (TextEditor::highlightColourId, Pal::accent.withAlpha (0.35f));
    setColour (CaretComponent::caretColourId, Pal::accent);
    setColour (ListBox::backgroundColourId, Colours::transparentBlack);
    setColour (AlertWindow::backgroundColourId, Colour (0xff26262b));
    setColour (AlertWindow::textColourId, Pal::text);
    setColour (AlertWindow::outlineColourId, Pal::nodeEdge);
    setColour (ScrollBar::thumbColourId, Pal::faint);
    setColour (ResizableWindow::backgroundColourId, Colour (0xff26262b));
}

void GridLook::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    if (b.getToggleState())
    {
        g.setColour (b.findColour (TextButton::buttonOnColourId).withMultipliedBrightness (over ? 1.1f : 1.0f));
        g.fillRoundedRectangle (r, 5.0f);
        return;
    }
    g.setColour (down ? Colour (0xff44444c) : over ? Colour (0xff36363d) : Colour (0xff2c2c32));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (over ? Pal::faint.brighter (0.3f) : Pal::barEdge);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

void GridLook::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    g.setColour (b.getToggleState() ? b.findColour (TextButton::textColourOnId) : b.isEnabled() ? Pal::text : Pal::dim);
    g.setFont (uiFont (13.5f, true));
    g.drawText (b.getButtonText(), b.getLocalBounds().reduced (8, 0), Justification::centred);
}

void GridLook::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float start, float end, Slider& s)
{
    auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f - 4.0f;
    const auto c = b.getCentre();
    const float angle = start + pos * (end - start);
    const auto col = Pal::accent;

    Path track;
    track.addCentredArc (c.x, c.y, r, r, 0.0f, start, end, true);
    g.setColour (Pal::faint.withAlpha (0.6f));
    g.strokePath (track, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));
    Path arc;
    arc.addCentredArc (c.x, c.y, r, r, 0.0f, start, angle, true);
    g.setColour (col.withAlpha (s.isMouseOverOrDragging() ? 1.0f : 0.85f));
    g.strokePath (arc, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));

    const float ri = r - 6.0f;
    g.setColour (Colour (0xff3b3b42));
    g.fillEllipse (c.x - ri, c.y - ri, ri * 2, ri * 2);
    g.setColour (Colours::white.withAlpha (0.08f));
    g.drawEllipse (c.x - ri, c.y - ri, ri * 2, ri * 2, 1.0f);
    g.setColour (Pal::text);
    g.drawLine (Line<float> (c.getPointOnCircumference (ri * 0.25f, angle), c.getPointOnCircumference (ri * 0.9f, angle)), 2.2f);
}

void GridLook::fillTextEditorBackground (Graphics& g, int w, int h, TextEditor&)
{
    g.setColour (Colour (0xff1c1c20));
    g.fillRoundedRectangle (0, 0, (float) w, (float) h, 5.0f);
}

void GridLook::drawTextEditorOutline (Graphics& g, int w, int h, TextEditor& t)
{
    g.setColour (t.hasKeyboardFocus (true) ? Pal::accent.withAlpha (0.7f) : Pal::barEdge);
    g.drawRoundedRectangle (0.5f, 0.5f, (float) w - 1, (float) h - 1, 5.0f, 1.0f);
}

//==============================================================================
PluginWindow::PluginWindow (AudioPluginInstance& p, const String& title, std::function<void()> close)
    : DocumentWindow (title, Colour (0xff26262b), DocumentWindow::closeButton | DocumentWindow::minimiseButton),
      onClose (std::move (close))
{
    setUsingNativeTitleBar (true);
    AudioProcessorEditor* ed = p.hasEditor() ? p.createEditorIfNeeded() : nullptr;
    if (ed == nullptr) ed = new GenericAudioProcessorEditor (p);
    setContentOwned (ed, true);
    setResizable (ed->isResizable(), false);
    setAlwaysOnTop (true);
}

void PluginWindow::showAndRegister()
{
    setVisible (true);
    if (registeredHandle == nullptr)
    {
        registeredHandle = getWindowHandle();
        KeyForward::addWindow (registeredHandle);
    }
}

PluginWindow::~PluginWindow()
{
    if (registeredHandle != nullptr)
        KeyForward::removeWindow (registeredHandle);
    clearContentComponent();
}

//==============================================================================
namespace
{
    std::vector<PluginList::Entry> gEntries;
    bool gScanned = false;
    String gSource;

    PropertiesFile& settings()
    {
        static std::unique_ptr<PropertiesFile> pf;
        if (pf == nullptr)
        {
            PropertiesFile::Options o;
            o.applicationName = "PlugRack";
            o.filenameSuffix = ".settings";
            o.folderName = "PlugRack";
            o.osxLibrarySubFolder = "Application Support";
            pf = std::make_unique<PropertiesFile> (o);
        }
        return *pf;
    }
}

std::vector<PluginList::Entry>& PluginBrowser::entries()
{
    if (! gScanned) rescan();
    return gEntries;
}

void PluginBrowser::rescan()
{
    gEntries = PluginList::scan (&gSource);
    gScanned = true;
}

StringArray PluginBrowser::recent()
{
    return StringArray::fromLines (settings().getValue ("recent"));
}

void PluginBrowser::addRecent (const String& path)
{
    auto r = recent();
    r.removeString (path);
    r.insert (0, path);
    r.removeEmptyStrings();
    while (r.size() > 8) r.remove (r.size() - 1);
    settings().setValue ("recent", r.joinIntoString ("\n"));
    settings().saveIfNeeded();
}

PluginBrowser::PluginBrowser()
{
    search.setTextToShowWhenEmpty ("Type to search your plugins...", Pal::dim);
    search.setFont (uiFont (15.0f));
    search.addListener (this);
    search.addKeyListener (this);
    addAndMakeVisible (search);
    list.setRowHeight (26);
    list.setColour (ListBox::backgroundColourId, Colours::transparentBlack);
    addAndMakeVisible (list);
    addAndMakeVisible (rescanButton);
    addAndMakeVisible (closeButton);
    rescanButton.onClick = [this] { rescan(); refilter(); };
    closeButton.onClick = [this] { if (onClose) onClose(); };
}

void PluginBrowser::open (const String& h)
{
    heading = h;
    search.clear();
    refilter();
    setVisible (true);
    toFront (false);
    search.grabKeyboardFocus();
    repaint();
}

void PluginBrowser::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (r.translated (0, 4), 10.0f);
    g.setColour (Colour (0xff26262b));
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (NodeSpecs::categoryColour (Category::plugin).withAlpha (0.8f));
    g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.2f);
    g.setColour (Pal::text);
    g.setFont (uiFont (16.0f, true));
    g.drawText (heading, getLocalBounds().removeFromTop (40).reduced (16, 0), Justification::centredLeft);
    g.setColour (Pal::dim);
    g.setFont (uiFont (11.5f));
    auto foot = getLocalBounds().removeFromBottom (44).reduced (16, 0);
    g.drawFittedText (String ((int) entries().size()) + " plugins from " + gSource, foot.withTrimmedRight (170), Justification::centredLeft, 2);
}

void PluginBrowser::resized()
{
    auto r = getLocalBounds().reduced (14, 0);
    r.removeFromTop (40);
    search.setBounds (r.removeFromTop (32));
    r.removeFromTop (8);
    auto foot = r.removeFromBottom (44);
    closeButton.setBounds (foot.removeFromRight (74).withSizeKeepingCentre (74, 28));
    foot.removeFromRight (8);
    rescanButton.setBounds (foot.removeFromRight (80).withSizeKeepingCentre (80, 28));
    list.setBounds (r);
}

bool PluginBrowser::keyPressed (const KeyPress& k)
{
    const int n = getNumRows();
    if (k == KeyPress::downKey || k == KeyPress::upKey)
    {
        if (n == 0) return true;
        int row = jlimit (0, n - 1, list.getSelectedRow() + (k == KeyPress::downKey ? 1 : -1));
        list.selectRow (row);
        return true;
    }
    if (k == KeyPress::escapeKey) { if (onClose) onClose(); return true; }
    return false;
}

void PluginBrowser::paintListBoxItem (int row, Graphics& g, int w, int h, bool sel)
{
    if (! isPositiveAndBelow (row, (int) shown.size())) return;
    auto& r = shown[(size_t) row];
    if (sel)
    {
        g.setColour (Colour (0xff3d3d45));
        g.fillRoundedRectangle (2.0f, 1.0f, (float) w - 4.0f, (float) h - 2.0f, 4.0f);
    }
    g.setColour (Pal::text);
    g.setFont (uiFont (14.0f, sel));
    g.drawText (r.e.name, 10, 0, w - 80, h, Justification::centredLeft);
    if (r.recent)
    {
        g.setColour (NodeSpecs::categoryColour (Category::plugin));
        g.setFont (uiFont (10.5f, true));
        g.drawText ("RECENT", w - 70, 0, 60, h, Justification::centredRight);
    }
}

void PluginBrowser::refilter()
{
    shown.clear();
    const auto words = StringArray::fromTokens (search.getText(), " ", "");
    auto matches = [&] (const String& name)
    {
        for (auto& wd : words)
            if (wd.isNotEmpty() && ! name.containsIgnoreCase (wd))
                return false;
        return true;
    };

    auto& all = entries();
    for (auto& path : recent())
        for (auto& e : all)
            if (e.path == path && matches (e.name))
                shown.push_back ({ e, true });
    for (auto& e : all)
        if (matches (e.name))
            shown.push_back ({ e, false });

    list.updateContent();
    list.selectRow (0);
    repaint();
}

void PluginBrowser::pick (int row)
{
    if (! isPositiveAndBelow (row, (int) shown.size())) return;
    const auto e = shown[(size_t) row].e;
    if (onPick) onPick (e.path, e.name);
}

//==============================================================================
Canvas::Canvas (PlugRackProcessor& p, PlugRackEditor& e)
    : proc (p), editor (e), rack (*p.rack)
{
    setWantsKeyboardFocus (true);
    updateHint ({});
    startTimerHz (30);
}

Point<float> Canvas::toCanvas (Point<float> s) const { return s / rack.viewZoom - rack.viewOffset; }
Point<float> Canvas::toScreen (Point<float> c) const { return (c + rack.viewOffset) * rack.viewZoom; }

Colour Canvas::colourOf (const RackNode& n) const
{
    if (n.missing) return Pal::danger;
    return NodeSpecs::categoryColour (n.spec().category);
}

Point<float> Canvas::Layout::freePin (bool input, int port) const
{
    Point<float> p;
    for (auto& pin : input ? ins : outs)
        if (pin.port == port) p = pin.pos;     // the last pin of a port is always the free one
    return p;
}

Canvas::Layout Canvas::layoutFor (const RackNode& n) const
{
    Layout L;
    const auto& s = n.spec();
    int cont = 0;
    for (auto& p : s.params) if (p.steps == 0) ++cont;

    const bool io = n.type == NodeType::audioIn || n.type == NodeType::audioOut;
    const float w = n.type == NodeType::plugin ? 176.0f : io ? 112.0f
                  : s.params.empty() ? 120.0f : jmax (140.0f, (float) cont * knobW + 24.0f);
    const float x = n.pos.x, y = n.pos.y;

    L.header = { x, y, w, headerH };
    if (! io)
    {
        L.power = { x + 8.0f, y + 7.0f, 12.0f, 12.0f };
        L.solo  = { x + w - 24.0f, y + 5.0f, 16.0f, 16.0f };
        if (n.type == NodeType::plugin)
            L.edit = { x + w - 44.0f, y + 5.0f, 16.0f, 16.0f };
    }

    // Bitwig-style pins: one pin per wire on each port, plus one free pin
    auto wiresOn = [&] (bool input, int port)
    {
        std::vector<int> ids;
        for (auto& wr : rack.getWires())
            if (input ? (wr.dstNode == n.uid && wr.dstPort == port) : (wr.srcNode == n.uid && wr.srcPort == port))
                ids.push_back (wr.uid);
        std::sort (ids.begin(), ids.end());
        return ids;
    };

    const float top = y + headerH + portPad;
    int rowsIn = 0, rowsOut = 0;
    for (int port = 0; port < n.numInputs(); ++port)
    {
        auto ids = wiresOn (true, port);
        ids.push_back (0);
        for (size_t k = 0; k < ids.size(); ++k)
            L.ins.push_back ({ { x, top + (float) rowsIn++ * portRow + portRow * 0.5f }, port, ids[k], k == 0 });
    }
    for (int port = 0; port < n.numOutputs(); ++port)
    {
        auto ids = wiresOn (false, port);
        ids.push_back (0);
        for (size_t k = 0; k < ids.size(); ++k)
            L.outs.push_back ({ { x + w, top + (float) rowsOut++ * portRow + portRow * 0.5f }, port, ids[k], k == 0 });
    }
    float cy = top + (float) jmax (rowsIn, rowsOut) * portRow;
    L.body = { x + 14.0f, top, w - 28.0f, cy - top };

    L.params.resize (s.params.size());
    for (size_t i = 0; i < s.params.size(); ++i)
        if (s.params[i].steps > 0)
        {
            L.params[i] = { x + 8.0f, cy + 3.0f, w - 16.0f, 20.0f };
            cy += stepRowH;
        }
    if (cont > 0)
    {
        float kx = x + (w - (float) cont * knobW) * 0.5f;
        for (size_t i = 0; i < s.params.size(); ++i)
            if (s.params[i].steps == 0)
            {
                L.params[i] = { kx, cy, knobW, knobH };
                kx += knobW;
            }
        cy += knobH;
    }
    L.box = { x, y, w, cy + (s.params.empty() ? portPad : padB) - y };
    return L;
}

bool Canvas::wireEnds (const RackWire& w, Point<float>& a, Point<float>& b) const
{
    auto* s = rack.findNode (w.srcNode);
    auto* d = rack.findNode (w.dstNode);
    if (s == nullptr || d == nullptr) return false;
    bool fa = false, fb = false;
    for (auto& pin : layoutFor (*s).outs) if (pin.wire == w.uid) { a = pin.pos; fa = true; }
    for (auto& pin : layoutFor (*d).ins)  if (pin.wire == w.uid) { b = pin.pos; fb = true; }
    return fa && fb;
}

Path Canvas::bezier (Point<float> a, Point<float> b)
{
    Path p;
    const float dx = jmax (50.0f, std::abs (b.x - a.x) * 0.5f);
    p.startNewSubPath (a);
    p.cubicTo (a.x + dx, a.y, b.x - dx, b.y, b.x, b.y);
    return p;
}

Path Canvas::wirePath (const RackWire& w) const
{
    Point<float> a, b;
    if (! wireEnds (w, a, b)) return {};
    return bezier (a, b);
}

Canvas::Hit Canvas::hitTest (Point<float> c) const
{
    auto& nodes = rack.getNodes();

    // pins first: they sit on node edges. Generous area: 16 px either side, half a row up and down.
    {
        const float tolX = jmin (28.0f, 16.0f / rack.viewZoom);
        const float tolY = portRow * 0.5f;
        Hit best;
        float bestD = 1.0e9f;
        for (auto& np : nodes)
        {
            const auto L = layoutFor (*np);
            auto check = [&] (const std::vector<Layout::Pin>& pins, HitKind kind)
            {
                for (auto& pin : pins)
                {
                    const float dx = std::abs (c.x - pin.pos.x), dy = std::abs (c.y - pin.pos.y);
                    if (dx <= tolX && dy <= tolY)
                    {
                        const float d = dx + dy * 2.0f;
                        if (d < bestD) { bestD = d; best = { kind, np->uid, pin.port, pin.wire }; }
                    }
                }
            };
            check (L.outs, HitKind::outPort);
            check (L.ins, HitKind::inPort);
        }
        if (best.kind != HitKind::none) return best;
    }

    for (int i = (int) nodes.size(); --i >= 0;)
    {
        auto& n = *nodes[(size_t) i];
        const auto L = layoutFor (n);
        if (! L.box.contains (c)) continue;
        if (L.power.expanded (3).contains (c)) return { HitKind::power, n.uid };
        if (L.solo.expanded (2).contains (c))  return { HitKind::solo, n.uid };
        if (L.edit.expanded (2).contains (c))  return { HitKind::edit, n.uid };
        for (size_t p = 0; p < L.params.size(); ++p)
            if (L.params[p].contains (c)) return { HitKind::param, n.uid, (int) p, 0 };
        if (L.header.contains (c)) return { HitKind::header, n.uid };
        return { HitKind::node, n.uid };
    }

    for (auto& w : rack.getWires())
    {
        auto path = wirePath (w);
        if (path.isEmpty()) continue;
        const auto mid = path.getPointAlongPath (path.getLength() * 0.5f);
        if (mid.getDistanceFrom (c) <= 8.0f) return { HitKind::wireHandle, 0, -1, w.uid };
    }
    for (auto& w : rack.getWires())
    {
        auto path = wirePath (w);
        if (path.isEmpty()) continue;
        Point<float> near;
        path.getNearestPoint (c, near);
        if (near.getDistanceFrom (c) <= 5.0f / jmin (1.0f, rack.viewZoom)) return { HitKind::wire, 0, -1, w.uid };
    }
    return {};
}

//==============================================================================
void Canvas::paint (Graphics& g)
{
    g.fillAll (Pal::bg);

    // grid
    {
        const float step = gridStep * rack.viewZoom;
        if (step > 5.0f)
        {
            const auto origin = toScreen ({ 0, 0 });
            const int startI = (int) std::floor (-origin.x / step), startJ = (int) std::floor (-origin.y / step);
            for (int i = startI; ; ++i)
            {
                const float x = origin.x + (float) i * step;
                if (x > (float) getWidth()) break;
                g.setColour (i % 4 == 0 ? Pal::gridMajor : Pal::gridMinor);
                g.drawVerticalLine ((int) x, 0.0f, (float) getHeight());
            }
            for (int j = startJ; ; ++j)
            {
                const float y = origin.y + (float) j * step;
                if (y > (float) getHeight()) break;
                g.setColour (j % 4 == 0 ? Pal::gridMajor : Pal::gridMinor);
                g.drawHorizontalLine ((int) y, 0.0f, (float) getWidth());
            }
        }
    }

    {
        Graphics::ScopedSaveState ss (g);
        g.addTransform (AffineTransform::translation (rack.viewOffset).scaled (rack.viewZoom));

        // wires
        const int solo = rack.anySolo();
        for (auto& w : rack.getWires())
        {
            Point<float> a, b;
            if (! wireEnds (w, a, b)) continue;
            auto* s = rack.findNode (w.srcNode);
            auto* d = rack.findNode (w.dstNode);
            auto col = colourOf (*s);
            const bool muted = (solo != 0 && d->type == NodeType::audioOut) || (s->bypassed && s->type == NodeType::plugin && false);
            const bool hot = hover.wire == w.uid;
            const auto path = bezier (a, b);
            const float lvl = levels.count (w.uid) ? levels[w.uid] : 0.0f;

            if (lvl > 0.002f && ! muted)
            {
                g.setColour (col.withAlpha (jmin (0.45f, 0.08f + lvl * 0.6f)));
                g.strokePath (path, PathStrokeType (7.0f, PathStrokeType::curved, PathStrokeType::rounded));
            }
            g.setColour (muted ? col.withAlpha (0.25f) : (hot ? col.brighter (0.4f) : col.withAlpha (0.92f)));
            g.strokePath (path, PathStrokeType (hot ? 3.0f : 2.2f, PathStrokeType::curved, PathStrokeType::rounded));

            // gain handle
            const auto mid = path.getPointAlongPath (path.getLength() * 0.5f);
            const float db = w.gainDb();
            const bool handleHot = hover.kind == HitKind::wireHandle && hover.wire == w.uid;
            const float hr = handleHot ? 6.0f : 4.5f;
            g.setColour (Pal::bg);
            g.fillEllipse (mid.x - hr - 1.5f, mid.y - hr - 1.5f, (hr + 1.5f) * 2, (hr + 1.5f) * 2);
            g.setColour (std::abs (db) > 0.05f ? col : col.withAlpha (0.6f));
            g.fillEllipse (mid.x - hr, mid.y - hr, hr * 2, hr * 2);
            if (std::abs (db) > 0.05f || handleHot)
            {
                const String t = db <= -59.9f ? "-inf" : (db > 0 ? "+" : "") + String (db, 1) + " dB";
                g.setFont (uiFont (11.0f, true));
                auto tr = Rectangle<float> (mid.x - 34.0f, mid.y - 22.0f, 68.0f, 14.0f);
                g.setColour (Pal::bg.withAlpha (0.8f));
                g.fillRoundedRectangle (tr, 3.0f);
                g.setColour (Pal::text);
                g.drawText (t, tr, Justification::centred);
            }
        }

        // nodes
        for (auto& n : rack.getNodes())
            drawNode (g, *n, layoutFor (*n));

        // wire being drawn
        if (wiring)
        {
            if (auto* n = rack.findNode (wireNode))
            {
                const auto L = layoutFor (*n);
                const auto p = L.freePin (! wiringFromOutput, wirePort);
                const auto path = wiringFromOutput ? bezier (p, wireEnd) : bezier (wireEnd, p);
                g.setColour (colourOf (*n).withAlpha (0.9f));
                g.strokePath (path, PathStrokeType (2.2f, PathStrokeType::curved, PathStrokeType::rounded));
                g.fillEllipse (wireEnd.x - 4, wireEnd.y - 4, 8, 8);
            }
        }
    }

    // overlays
    g.setFont (uiFont (12.5f));
    const int learn = rack.learningMacro.load();
    String text = hint;
    if (learn >= 0)
        text = "Learning " + rack.macro (learn).name + ": move a control in a plugin window, or click a knob here. Esc cancels.";
    if (text.isNotEmpty())
    {
        auto r = getLocalBounds().removeFromBottom (28).reduced (10, 4);
        g.setColour (Pal::bg.withAlpha (0.85f));
        g.fillRoundedRectangle (r.toFloat().withWidth (jmin ((float) r.getWidth() - 120.0f, g.getCurrentFont().getStringWidthFloat (text) + 16.0f)).translated (-6.0f, 0.0f), 4.0f);
        g.setColour (learn >= 0 ? Pal::accent : Pal::dim);
        g.drawText (text, r, Justification::centredLeft);
    }
    {
        const double ms = proc.getLatencySamples() * 1000.0 / proc.rate();
        auto r = getLocalBounds().removeFromBottom (28).reduced (12, 4);
        g.setColour (Pal::dim);
        g.drawText ("Latency " + String (ms, 1) + " ms", r, Justification::centredRight);
    }
    if (const int s = rack.anySolo())
        if (auto* n = rack.findNode (s))
        {
            auto r = getLocalBounds().removeFromTop (30).withSizeKeepingCentre (380, 24).translated (0, 8).toFloat();
            g.setColour (Pal::accent.withAlpha (0.9f));
            g.fillRoundedRectangle (r, 12.0f);
            g.setColour (Colours::black);
            g.setFont (uiFont (12.5f, true));
            g.drawText ("SOLO: you only hear \"" + n->title() + "\"", r, Justification::centred);
        }
}

void Canvas::drawKnob (Graphics& g, Rectangle<float> r, float norm, const ParamSpec& ps, Colour col, bool hot, bool learn)
{
    g.setFont (uiFont (10.0f, true));
    g.setColour (Pal::dim);
    g.drawText (ps.name.toUpperCase(), r.withHeight (12.0f), Justification::centred);

    const auto c = Point<float> (r.getCentreX(), r.getY() + 12.0f + 16.0f);
    const float rad = 13.0f;
    const float start = MathConstants<float>::pi * 1.25f, end = MathConstants<float>::pi * 2.75f;
    const float ang = start + norm * (end - start);

    if (learn)
    {
        g.setColour (Pal::accent.withAlpha (0.25f));
        g.fillEllipse (c.x - rad - 5, c.y - rad - 5, (rad + 5) * 2, (rad + 5) * 2);
    }
    Path track;
    track.addCentredArc (c.x, c.y, rad, rad, 0, start, end, true);
    g.setColour (Pal::faint);
    g.strokePath (track, PathStrokeType (2.5f, PathStrokeType::curved, PathStrokeType::rounded));
    Path arc;
    arc.addCentredArc (c.x, c.y, rad, rad, 0, start, ang, true);
    g.setColour (col);
    g.strokePath (arc, PathStrokeType (2.5f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (Pal::knob);
    g.fillEllipse (c.x - 9, c.y - 9, 18, 18);
    g.setColour (Pal::text);
    g.drawLine (Line<float> (c.getPointOnCircumference (3.0f, ang), c.getPointOnCircumference (8.5f, ang)), 2.0f);

    g.setFont (uiFont (10.0f, hot));
    g.setColour (hot ? col : Pal::dim);
    g.drawText (ps.toText (norm), Rectangle<float> (r.getX() - 6, r.getBottom() - 13.0f, r.getWidth() + 12, 12.0f), Justification::centred);
}

void Canvas::drawNode (Graphics& g, const RackNode& n, const Layout& L)
{
    const auto col = colourOf (n);
    const bool sel = selected.count (n.uid) > 0;
    const bool dim = n.bypassed;
    const auto& s = n.spec();

    // shadow + body
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (L.box.translated (0, 3), 6.0f);
    g.setColour (Pal::node);
    g.fillRoundedRectangle (L.box, 6.0f);
    {
        Graphics::ScopedSaveState ss (g);
        Path clip; clip.addRoundedRectangle (L.box, 6.0f);
        g.reduceClipRegion (clip);
        g.setColour (Pal::nodeHeader);
        g.fillRect (L.header);
        g.setColour (col.withAlpha (dim ? 0.3f : 0.9f));
        g.fillRect (L.header.getX(), L.header.getBottom() - 1.5f, L.header.getWidth(), 1.5f);
    }
    g.setColour (sel ? col : Pal::nodeEdge);
    g.drawRoundedRectangle (L.box, 6.0f, sel ? 1.6f : 1.0f);

    // title
    const float titleX = L.power.isEmpty() ? L.header.getX() + 10.0f : L.power.getRight() + 7.0f;
    const float titleRight = ! L.edit.isEmpty() ? L.edit.getX() - 4.0f : ! L.solo.isEmpty() ? L.solo.getX() - 4.0f : L.header.getRight() - 8.0f;
    g.setColour (dim ? col.withAlpha (0.45f) : col);
    g.setFont (uiFont (13.0f, true));
    g.drawText (n.title(), Rectangle<float> (titleX, L.header.getY(), titleRight - titleX, headerH), Justification::centredLeft, true);

    if (! L.power.isEmpty())
    {
        // power (bypass) button: lit when the node is active
        const auto pr = L.power;
        g.setColour (dim ? Pal::faint : col);
        Path pw;
        pw.addCentredArc (pr.getCentreX(), pr.getCentreY() + 0.5f, 5.0f, 5.0f, 0.0f, 0.6f, MathConstants<float>::twoPi - 0.6f, true);
        g.strokePath (pw, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));
        g.drawLine (pr.getCentreX(), pr.getY() - 0.5f, pr.getCentreX(), pr.getCentreY(), 1.6f);

        g.setColour (n.soloed ? Pal::accent : Colour (0xff2a2a2f));
        g.fillRoundedRectangle (L.solo, 3.0f);
        g.setColour (n.soloed ? Colours::black : Pal::dim);
        g.setFont (uiFont (11.0f, true));
        g.drawText ("S", L.solo, Justification::centred);
    }
    if (! L.edit.isEmpty() && n.plugin != nullptr)
    {
        const auto er = L.edit.reduced (2.5f);
        g.setColour (hover.kind == HitKind::edit && hover.node == n.uid ? Pal::text : Pal::dim);
        g.drawRoundedRectangle (er, 2.0f, 1.3f);
        g.fillRect (er.getX(), er.getY(), er.getWidth(), 3.0f);
    }

    if (n.type == NodeType::plugin)
    {
        g.setFont (uiFont (10.5f));
        g.setColour (n.missing ? Pal::danger : (n.plugin == nullptr ? col.withAlpha (0.8f) : Pal::dim));
        g.drawText (n.plugin == nullptr && ! n.missing ? String ("Double-click to load a plugin") : n.subtitle(),
                    L.body.withHeight (portRow), Justification::centred, true);
    }

    // pins: one per wire, plus a free one at the end of each port
    auto drawPins = [&] (const std::vector<Layout::Pin>& pins, bool input)
    {
        const auto& names = input ? s.inputs : s.outputs;
        const bool showNames = names.size() > 1 || n.type == NodeType::audioIn || n.type == NodeType::audioOut;
        const bool target = wiring && (wiringFromOutput == input) && wireNode != n.uid;
        for (auto& pin : pins)
        {
            const auto p = pin.pos;
            const bool hot = hover.kind == (input ? HitKind::inPort : HitKind::outPort) && hover.node == n.uid
                             && hover.index == pin.port && (wiring || hover.wire == pin.wire);
            if (hot || (target && pin.wire == 0))
            {
                g.setColour (col.withAlpha (hot ? 0.35f : 0.12f));
                g.fillEllipse (p.x - 9.0f, p.y - 9.0f, 18.0f, 18.0f);
            }
            g.setColour (Pal::bg);
            g.fillEllipse (p.x - 5.5f, p.y - 5.5f, 11, 11);
            g.setColour (pin.wire != 0 ? col : col.withAlpha (0.7f));
            if (pin.wire != 0) g.fillEllipse (p.x - 3.5f, p.y - 3.5f, 7, 7);
            g.drawEllipse (p.x - 4.5f, p.y - 4.5f, 9, 9, hot ? 2.0f : 1.3f);
            if (showNames && pin.first)
            {
                g.setColour (Pal::dim);
                g.setFont (uiFont (10.5f, true));
                if (input) g.drawText (names[pin.port], Rectangle<float> (p.x + 9, p.y - 8, 60, 16), Justification::centredLeft);
                else       g.drawText (names[pin.port], Rectangle<float> (p.x - 69, p.y - 8, 60, 16), Justification::centredRight);
            }
        }
    };
    drawPins (L.ins, true);
    drawPins (L.outs, false);

    // params
    if (n.util != nullptr && n.type != NodeType::plugin)
    {
        const bool learning = rack.learningMacro.load() >= 0;
        for (size_t i = 0; i < s.params.size(); ++i)
        {
            const auto& ps = s.params[i];
            const float v = n.util->norm[i].load();
            const auto r = L.params[i];
            const bool hot = (hover.kind == HitKind::param && hover.node == n.uid && hover.index == (int) i)
                          || (down.kind == HitKind::param && down.node == n.uid && down.index == (int) i && dragging);
            if (ps.steps == 0)
            {
                drawKnob (g, r, v, ps, dim ? col.withAlpha (0.4f) : col, hot, learning);
            }
            else
            {
                const int nSeg = ps.choices.size();
                const int cur = jlimit (0, nSeg - 1, (int) std::round (v * (float) (nSeg - 1)));
                const float sw = r.getWidth() / (float) nSeg;
                g.setColour (Colour (0xff232328));
                g.fillRoundedRectangle (r, 4.0f);
                for (int k = 0; k < nSeg; ++k)
                {
                    auto sr = Rectangle<float> (r.getX() + sw * (float) k, r.getY(), sw, r.getHeight()).reduced (1.5f);
                    if (k == cur)
                    {
                        g.setColour (col.withAlpha (dim ? 0.35f : 0.85f));
                        g.fillRoundedRectangle (sr, 3.0f);
                    }
                    g.setColour (k == cur ? Colours::black : Pal::dim);
                    g.setFont (uiFont (10.5f, true));
                    g.drawText (ps.choices[k], sr, Justification::centred);
                }
                if (learning)
                {
                    g.setColour (Pal::accent.withAlpha (0.6f));
                    g.drawRoundedRectangle (r.expanded (2), 5.0f, 1.0f);
                }
            }
        }
    }
}

//==============================================================================
void Canvas::updateHint (const Hit& h)
{
    String t;
    switch (h.kind)
    {
        case HitKind::outPort:
        case HitKind::inPort:     t = h.wire != 0 ? "Drag this wire's end to another pin to re-plug it, or drop it on empty space to remove it."
                                                  : "Drag to connect. A new free pin appears every time you plug something in."; break;
        case HitKind::wireHandle: t = "Drag up/down to set this wire's level. Double-click = 0 dB. Right-click for options."; break;
        case HitKind::wire:       t = "Alt+click or right-click to delete this wire."; break;
        case HitKind::power:      t = "Bypass on/off."; break;
        case HitKind::solo:       t = "Solo: hear only this node's output."; break;
        case HitKind::edit:       t = "Open the plugin's window."; break;
        case HitKind::param:      t = "Drag to change (Shift = fine). Double-click = default. Right-click to assign to a macro."; break;
        case HitKind::header:
        case HitKind::node:
            if (auto* n = rack.findNode (h.node))
                t = n->type == NodeType::plugin ? (n->plugin != nullptr ? "Double-click to open the plugin. Right-click for more."
                                                                        : "Double-click to load a plugin into this slot.")
                                                : n->spec().help;
            break;
        case HitKind::none:
        default:
            t = "Drag empty space to move around, mouse wheel to zoom. Right-click or double-click empty space to add something.";
            break;
    }
    if (t != hint) { hint = t; repaint(); }
}

void Canvas::mouseMove (const MouseEvent& e)
{
    const auto h = hitTest (toCanvas (e.position));
    if (h.kind != hover.kind || h.node != hover.node || h.index != hover.index || h.wire != hover.wire)
    {
        hover = h;
        repaint();
    }
    updateHint (h);
    setMouseCursor (h.kind == HitKind::param || h.kind == HitKind::wireHandle ? MouseCursor::UpDownResizeCursor
                    : h.kind == HitKind::header || h.kind == HitKind::node ? MouseCursor::DraggingHandCursor
                    : MouseCursor::NormalCursor);
}

void Canvas::setParamNorm (RackNode& n, int p, float v)
{
    if (n.util == nullptr) return;
    n.util->norm[(size_t) p].store (jlimit (0.0f, 1.0f, v));
    repaint();
}

void Canvas::mouseDown (const MouseEvent& e)
{
    grabKeyboardFocus();
    const auto c = toCanvas (e.position);
    down = hitTest (c);
    lastMouse = e.position;
    downScreen = e.position;
    dragging = false;
    panning = false;

    const int learn = rack.learningMacro.load();
    if (learn >= 0 && down.kind == HitKind::param && ! e.mods.isPopupMenu())
    {
        rack.learningMacro = -1;
        rack.addMacroTarget (learn, down.node, down.index, false);
        down = {};
        repaint();
        return;
    }

    if (e.mods.isPopupMenu())
    {
        switch (down.kind)
        {
            case HitKind::param:      showParamMenu (down.node, down.index); break;
            case HitKind::wire:
            case HitKind::wireHandle: showWireMenu (down.wire); break;
            case HitKind::none:       showCanvasMenu (c); break;
            default:                  if (down.node != 0) { selected = { down.node }; showNodeMenu (down.node); } break;
        }
        down = {};
        return;
    }

    switch (down.kind)
    {
        case HitKind::outPort:
        case HitKind::inPort:
        {
            const bool input = down.kind == HitKind::inPort;
            rewiring = false;
            if (auto* w = down.wire != 0 ? rack.findWire (down.wire) : nullptr)
            {
                // pick up this wire and keep its other end: re-plug it or drop it to remove it
                rewiring = true;
                rewireGain = w->gainDb();
                wiringFromOutput = input;
                wireNode = input ? w->srcNode : w->dstNode;
                wirePort = input ? w->srcPort : w->dstPort;
                rack.removeWire (down.wire);
            }
            else
            {
                wiringFromOutput = ! input;
                wireNode = down.node;
                wirePort = down.index;
            }
            wiring = true; wireEnd = c;
            break;
        }
        case HitKind::wire:
            if (e.mods.isAltDown()) rack.removeWire (down.wire);
            break;
        case HitKind::wireHandle:
            if (auto* w = rack.findWire (down.wire)) paramStart = w->gainDb();
            break;
        case HitKind::power:
            if (auto* n = rack.findNode (down.node)) rack.setBypassed (n->uid, ! n->bypassed);
            break;
        case HitKind::solo:
            if (auto* n = rack.findNode (down.node)) rack.setSoloed (n->uid, ! n->soloed);
            break;
        case HitKind::edit:
            editor.openPluginWindow (down.node);
            break;
        case HitKind::param:
            if (auto* n = rack.findNode (down.node))
            {
                const auto& ps = n->spec().params[(size_t) down.index];
                if (ps.steps > 0)
                {
                    const auto r = layoutFor (*n).params[(size_t) down.index];
                    const int seg = jlimit (0, ps.steps - 1, (int) ((c.x - r.getX()) / r.getWidth() * (float) ps.steps));
                    setParamNorm (*n, down.index, (float) seg / (float) (ps.steps - 1));
                }
                else paramStart = n->util->norm[(size_t) down.index].load();
            }
            break;
        case HitKind::header:
        case HitKind::node:
            if (e.mods.isShiftDown() || e.mods.isCommandDown())
            {
                if (selected.count (down.node)) selected.erase (down.node);
                else selected.insert (down.node);
            }
            else if (! selected.count (down.node))
                selected = { down.node };
            dragStart.clear();
            for (int uid : selected)
                if (auto* n = rack.findNode (uid)) dragStart[uid] = n->pos;
            dragCanvas = c;
            break;
        case HitKind::none:
        default:
            if (! e.mods.isShiftDown()) selected.clear();
            panning = true;
            break;
    }
    repaint();
}

void Canvas::mouseDrag (const MouseEvent& e)
{
    const auto c = toCanvas (e.position);
    if (e.position.getDistanceFrom (downScreen) > 2.0f) dragging = true;

    if (wiring)
    {
        wireEnd = c;
        hover = hitTest (c);
        repaint();
        return;
    }

    switch (down.kind)
    {
        case HitKind::wireHandle:
            if (auto* w = rack.findWire (down.wire))
            {
                const float sens = e.mods.isShiftDown() ? 0.02f : 0.12f;
                float db = jlimit (-60.0f, 12.0f, paramStart - (e.position.y - downScreen.y) * sens);
                if (std::abs (db) < 0.25f && ! e.mods.isShiftDown()) db = 0.0f;
                rack.setWireGain (w->uid, db);
                repaint();
            }
            break;
        case HitKind::param:
            if (auto* n = rack.findNode (down.node))
                if (n->spec().params[(size_t) down.index].steps == 0)
                {
                    const float sens = e.mods.isShiftDown() ? 1.0f / 1000.0f : 1.0f / 200.0f;
                    setParamNorm (*n, down.index, paramStart - (e.position.y - downScreen.y) * sens);
                }
            break;
        case HitKind::header:
        case HitKind::node:
            for (auto& [uid, start] : dragStart)
            {
                auto p = start + (c - dragCanvas);
                if (! e.mods.isAltDown())
                    p = { std::round (p.x / (gridStep * 0.5f)) * gridStep * 0.5f, std::round (p.y / (gridStep * 0.5f)) * gridStep * 0.5f };
                rack.moveNode (uid, p);
            }
            repaint();
            break;
        default:
            if (panning)
            {
                rack.viewOffset += (e.position - lastMouse) / rack.viewZoom;
                repaint();
            }
            break;
    }
    lastMouse = e.position;
}

void Canvas::mouseUp (const MouseEvent& e)
{
    if (wiring)
    {
        wiring = false;
        const auto c = toCanvas (e.position);
        const auto h = hitTest (c);
        int made = 0;
        if (wiringFromOutput && h.kind == HitKind::inPort)
            made = rack.addWire (wireNode, wirePort, h.node, h.index, rewiring ? rewireGain : 0.0f);
        else if (! wiringFromOutput && h.kind == HitKind::outPort)
            made = rack.addWire (h.node, h.index, wireNode, wirePort, rewiring ? rewireGain : 0.0f);
        else if (! rewiring && h.kind == HitKind::none && e.position.getDistanceFrom (downScreen) > 12.0f)
            showCanvasMenu (c, wireNode, wirePort, wiringFromOutput);   // drop on empty space: add something already wired
        ignoreUnused (made);
        rewiring = false;
        repaint();
    }
    if (down.kind == HitKind::header || down.kind == HitKind::node)
        if (! dragging && ! e.mods.isShiftDown() && ! e.mods.isCommandDown())
            selected = { down.node };
    down = {};
    dragging = false;
    panning = false;
    repaint();
}

void Canvas::mouseDoubleClick (const MouseEvent& e)
{
    const auto c = toCanvas (e.position);
    const auto h = hitTest (c);
    switch (h.kind)
    {
        case HitKind::wireHandle: rack.setWireGain (h.wire, 0.0f); break;
        case HitKind::param:
            if (auto* n = rack.findNode (h.node))
                if (n->spec().params[(size_t) h.index].steps == 0)
                    setParamNorm (*n, h.index, n->spec().params[(size_t) h.index].defaultNorm);
            break;
        case HitKind::header:
        case HitKind::node:
            if (auto* n = rack.findNode (h.node))
            {
                if (n->type == NodeType::plugin)
                {
                    if (n->plugin != nullptr) editor.openPluginWindow (n->uid);
                    else editor.openBrowserForSlot (n->uid);
                }
                else if (n->type != NodeType::audioIn && n->type != NodeType::audioOut)
                {
                    const int uid = n->uid;
                    askForText ("Rename", "Name for this node:", n->title(), [this, uid] (String s) { rack.setLabel (uid, s); });
                }
            }
            break;
        case HitKind::none:
            editor.openBrowserForNewNode (c);
            break;
        default: break;
    }
    repaint();
}

void Canvas::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    const auto before = toCanvas (e.position);
    const float factor = std::pow (1.15f, (w.deltaY != 0.0f ? w.deltaY : w.deltaX) * (w.isReversed ? -1.0f : 1.0f) * 4.0f);
    rack.viewZoom = jlimit (0.3f, 2.0f, rack.viewZoom * factor);
    rack.viewOffset = e.position / rack.viewZoom - before;
    repaint();
}

bool Canvas::keyPressed (const KeyPress& k)
{
    if (k == KeyPress::escapeKey)
    {
        rack.learningMacro = -1;
        selected.clear();
        repaint();
        return true;
    }
    if (k == KeyPress::deleteKey || k == KeyPress::backspaceKey)
    {
        for (int uid : std::set<int> (selected))
            rack.removeNode (uid);
        selected.clear();
        repaint();
        return true;
    }
    if (k == KeyPress ('d', ModifierKeys::commandModifier, 0))
    {
        std::set<int> made;
        for (int uid : std::set<int> (selected))
            if (const int nu = rack.duplicateNode (uid)) made.insert (nu);
        if (! made.empty()) selected = made;
        repaint();
        return true;
    }
    if (k == KeyPress ('f')) { fitAll(); return true; }
    return false;
}

void Canvas::fitAll()
{
    Rectangle<float> b;
    for (auto& n : rack.getNodes())
        b = b.isEmpty() ? layoutFor (*n).box : b.getUnion (layoutFor (*n).box);
    if (b.isEmpty() || getWidth() <= 0 || getHeight() <= 0) return;
    b = b.expanded (60.0f, 70.0f);
    rack.viewZoom = jlimit (0.3f, 1.25f, jmin ((float) getWidth() / b.getWidth(), (float) getHeight() / b.getHeight()));
    rack.viewOffset = getLocalBounds().toFloat().getCentre() / rack.viewZoom - b.getCentre();
    repaint();
}

//==============================================================================
void Canvas::showNodeMenu (int uid)
{
    auto* n = rack.findNode (uid);
    if (n == nullptr) return;
    PopupMenu m;
    m.addSectionHeader (n->title());
    const bool io = n->type == NodeType::audioIn || n->type == NodeType::audioOut;

    if (n->type == NodeType::plugin)
    {
        if (n->plugin != nullptr) m.addItem ("Open plugin window", [this, uid] { editor.openPluginWindow (uid); });
        m.addItem (n->plugin != nullptr || n->missing ? "Replace plugin..." : "Load plugin...", [this, uid] { editor.openBrowserForSlot (uid); });
        if (n->plugin != nullptr || n->missing) m.addItem ("Empty this slot", [this, uid] { rack.clearSlot (uid); });
        m.addSeparator();
    }
    if (! io)
    {
        m.addItem ("Bypass", true, n->bypassed, [this, uid] { if (auto* x = rack.findNode (uid)) rack.setBypassed (uid, ! x->bypassed); });
        m.addItem ("Solo", true, n->soloed, [this, uid] { if (auto* x = rack.findNode (uid)) rack.setSoloed (uid, ! x->soloed); });
        m.addSeparator();
        m.addItem ("Rename...", [this, uid]
        {
            if (auto* x = rack.findNode (uid))
                askForText ("Rename", "Name for this node (leave empty for the default):", x->label, [this, uid] (String s) { rack.setLabel (uid, s); });
        });
        m.addItem ("Duplicate   (Ctrl+D)", [this, uid] { if (const int nu = rack.duplicateNode (uid)) selected = { nu }; repaint(); });
        m.addItem ("Disconnect all wires", [this, uid]
        {
            std::vector<int> ws;
            for (auto& w : rack.getWires()) if (w.srcNode == uid || w.dstNode == uid) ws.push_back (w.uid);
            for (int w : ws) rack.removeWire (w);
        });
        m.addSeparator();
        m.addItem ("Delete   (Del)", [this, uid] { rack.removeNode (uid); selected.erase (uid); repaint(); });
    }
    else
        m.addItem ("Audio In and Audio Out are always there.", false, false, [] {});
    m.showMenuAsync (menuAt (this));
}

void Canvas::showWireMenu (int wireUid)
{
    PopupMenu m;
    m.addItem ("Level to 0 dB", [this, wireUid] { rack.setWireGain (wireUid, 0.0f); repaint(); });
    m.addItem ("Level to -6 dB", [this, wireUid] { rack.setWireGain (wireUid, -6.0f); repaint(); });
    m.addItem ("Mute (-inf)", [this, wireUid] { rack.setWireGain (wireUid, -60.0f); repaint(); });
    m.addSeparator();
    m.addItem ("Delete wire", [this, wireUid] { rack.removeWire (wireUid); repaint(); });
    m.showMenuAsync (menuAt (this));
}

void Canvas::showParamMenu (int uid, int param)
{
    auto* n = rack.findNode (uid);
    if (n == nullptr || n->util == nullptr) return;
    PopupMenu m;
    m.addSectionHeader (n->title() + " > " + n->spec().params[(size_t) param].name);
    PopupMenu assign;
    for (int i = 0; i < Rack::numMacros; ++i)
    {
        bool already = false;
        for (auto& t : rack.macro (i).targets)
            if (t.nodeUid == uid && t.param == param && ! t.pluginParam) already = true;
        assign.addItem (rack.macro (i).name, true, already, [this, i, uid, param, already]
        {
            if (! already) { rack.addMacroTarget (i, uid, param, false); return; }
            auto& ts = rack.macro (i).targets;
            for (int k = 0; k < (int) ts.size(); ++k)
                if (ts[(size_t) k].nodeUid == uid && ts[(size_t) k].param == param && ! ts[(size_t) k].pluginParam)
                { rack.removeMacroTarget (i, k); break; }
        });
    }
    m.addSubMenu ("Assign to macro", assign);
    m.addItem ("Reset to default", [this, uid, param]
    {
        if (auto* x = rack.findNode (uid)) setParamNorm (*x, param, x->spec().params[(size_t) param].defaultNorm);
    });
    m.showMenuAsync (menuAt (this));
}

void Canvas::showCanvasMenu (Point<float> pos, int connectNode, int connectPort, bool fromOutput)
{
    PopupMenu m;
    m.addItem ("Add plugin...", [this, pos, connectNode, connectPort, fromOutput]
    {
        editor.openBrowserForNewNode (pos, connectNode, connectPort, fromOutput);
    });
    m.addItem ("Add empty plugin slot", [this, pos, connectNode, connectPort, fromOutput]
    {
        const int uid = rack.addEmptySlot (pos);
        if (connectNode != 0)
        {
            if (fromOutput) rack.addWire (connectNode, connectPort, uid, 0);
            else rack.addWire (uid, 0, connectNode, connectPort);
        }
    });
    m.addSeparator();
    PlugRackEditor::addUtilityItems (m, [this, pos, connectNode, connectPort, fromOutput] (NodeType t)
    {
        const int uid = rack.addUtility (t, pos);
        if (connectNode != 0 && uid != 0)
        {
            if (fromOutput) rack.addWire (connectNode, connectPort, uid, 0);
            else rack.addWire (uid, 0, connectNode, connectPort);
        }
        selected = { uid };
        repaint();
    });
    if (connectNode == 0)
    {
        m.addSeparator();
        m.addItem ("Fit view   (F)", [this] { fitAll(); });
    }
    m.showMenuAsync (menuAt (this));
}

void Canvas::timerCallback()
{
    bool changed = false;
    std::map<int, float> next;
    for (auto& w : rack.getWires())
    {
        float pk = w.proc != nullptr ? w.proc->peak.exchange (0.0f) : 0.0f;
        const float old = levels.count (w.uid) ? levels[w.uid] : 0.0f;
        const float v = jmax (pk, old * 0.82f);
        if (std::abs (v - old) > 0.004f) changed = true;
        next[w.uid] = v < 0.001f ? 0.0f : v;
    }
    levels.swap (next);
    static int tick = 0;
    if (++tick % 6 == 0) changed = true;   // latency text, macro-driven knobs
    if (changed) repaint();
}

//==============================================================================
namespace
{
    struct Division { const char* name; double beats; };
    const Division divisions[] = {
        { "Off", 0.0 }, { "1/32", 0.125 }, { "1/16T", 1.0 / 6.0 }, { "1/16", 0.25 }, { "1/16D", 0.375 },
        { "1/8T", 1.0 / 3.0 }, { "1/8", 0.5 }, { "1/8D", 0.75 }, { "1/4T", 2.0 / 3.0 }, { "1/4", 1.0 }, { "1/4D", 1.5 },
        { "1/2T", 4.0 / 3.0 }, { "1/2", 2.0 }, { "1/2D", 3.0 }, { "1 bar", 4.0 }, { "2 bars", 8.0 }, { "4 bars", 16.0 } };

    String delayLabel (int mode, float v)
    {
        if (mode == 1) return v <= 0.0f ? String ("Off") : String (roundToInt (v)) + " ms";
        if (v <= 0.0001f) return "Off";
        for (auto& d : divisions)
            if (std::abs (d.beats - v) < 0.001) return d.name;
        const double sixteenths = v * 4.0;
        if (std::abs (sixteenths - std::round (sixteenths)) < 0.01) return String (roundToInt (sixteenths)) + "/16";
        return String (v, 2) + " beats";
    }

    void styleSmallButton (TextButton& b)
    {
        b.setColour (TextButton::buttonOnColourId, Pal::accent);
        b.setColour (TextButton::textColourOnId, Colours::black);
    }
}

MacroStrip::MacroKnob::MacroKnob (MacroStrip& o, int i) : owner (o), index (i)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setDoubleClickReturnValue (true, 0.0);
    slider.setPopupDisplayEnabled (true, true, nullptr);
    slider.addMouseListener (this, false);
    addAndMakeVisible (slider);
    attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (owner.proc.apvts, "macro" + String (i + 1), slider);

    for (auto* b : { &followButton, &riseButton, &fallButton }) { styleSmallButton (*b); addAndMakeVisible (b); }
    followButton.setClickingTogglesState (true);
    followButton.setTooltip ("Follow the Master knob (with the delays below)");
    followButton.onClick = [this]
    {
        owner.proc.rack->macro (index).follow = followButton.getToggleState();
        update();
    };
    riseButton.onClick = [this] { owner.showDelayMenu (index, true, &riseButton); };
    fallButton.onClick = [this] { owner.showDelayMenu (index, false, &fallButton); };

    startSlider.setSliderStyle (Slider::LinearBar);
    startSlider.setRange (0.0, 95.0, 1.0);
    startSlider.setDoubleClickReturnValue (true, 0.0);
    startSlider.setColour (Slider::trackColourId, Pal::accent.withAlpha (0.35f));
    startSlider.setColour (Slider::textBoxTextColourId, Pal::text);
    startSlider.setColour (Slider::textBoxOutlineColourId, Pal::barEdge);
    startSlider.setColour (Slider::backgroundColourId, Colour (0xff2c2c32));
    startSlider.textFromValueFunction = [] (double v) { return "Start " + String (roundToInt (v)) + " %"; };
    startSlider.onValueChange = [this] { owner.proc.rack->macro (index).startAt = (float) (startSlider.getValue() / 100.0); };
    startSlider.setTooltip ("Start: this macro waits until the delayed Master passes this point (for a swing feel)");
    startSlider.updateText();
    addAndMakeVisible (startSlider);
    update();
}

void MacroStrip::MacroKnob::update()
{
    auto& m = owner.proc.rack->macro (index);
    const bool f = m.follow.load();
    followButton.setToggleState (f, dontSendNotification);
    riseButton.setButtonText ("Rise  " + delayLabel (m.riseMode.load(), m.riseVal.load()));
    fallButton.setButtonText ("Fall  " + delayLabel (m.fallMode.load(), m.fallVal.load()));
    startSlider.setValue (std::round (m.startAt.load() * 100.0f), dontSendNotification);
    startSlider.updateText();
    for (Component* c : { (Component*) &riseButton, (Component*) &fallButton, (Component*) &startSlider })
        c->setEnabled (f), c->setAlpha (f ? 1.0f : 0.45f);
    slider.setEnabled (! f);
    slider.setAlpha (f ? 0.35f : 1.0f);
    repaint();
}

void MacroStrip::MacroKnob::resized()
{
    auto b = getLocalBounds().reduced (4, 0);
    auto bottom = b.removeFromBottom (4 * 24);
    labelArea = b.removeFromBottom (30);
    slider.setBounds (b.withSizeKeepingCentre (jmin (b.getWidth(), b.getHeight()), jmin (b.getWidth(), b.getHeight())));
    for (Component* c : { (Component*) &followButton, (Component*) &riseButton, (Component*) &fallButton, (Component*) &startSlider })
        c->setBounds (bottom.removeFromTop (24).reduced (2, 2));
}

void MacroStrip::MacroKnob::paint (Graphics& g)
{
    auto& rack = *owner.proc.rack;
    const bool learning = rack.learningMacro.load() == index;
    const auto& m = rack.macro (index);
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    if (learning)
    {
        g.setColour (Pal::accent.withAlpha (owner.blink ? 0.35f : 0.12f));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (Pal::accent);
        g.drawRoundedRectangle (r, 6.0f, 1.2f);
    }
    auto lab = labelArea;
    g.setColour (m.targets.empty() ? Pal::dim : Pal::text);
    g.setFont (uiFont (12.0f, true));
    g.drawText (m.name, lab.removeFromTop (16), Justification::centred, true);
    g.setColour (learning ? Pal::accent : Pal::faint.brighter (0.2f));
    g.setFont (uiFont (10.0f));
    const auto n = m.targets.size();
    g.drawText (learning ? "LEARNING..." : n == 0 ? "right-click" : String ((int) n) + (n == 1 ? " target" : " targets"),
                lab, Justification::centredTop);
}

void MacroStrip::MacroKnob::paintOverChildren (Graphics& g)
{
    auto& m = owner.proc.rack->macro (index);
    if (! m.follow.load()) return;
    // when following, the knob shows the cascaded value in the accent colour
    auto b = slider.getBounds().toFloat();
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f - 4.0f;
    const auto c = b.getCentre();
    const float start = MathConstants<float>::pi * 1.25f, end = MathConstants<float>::pi * 2.75f;
    const float v = jlimit (0.0f, 1.0f, m.effective.load());
    Path track; track.addCentredArc (c.x, c.y, r, r, 0.0f, start, end, true);
    g.setColour (Pal::faint.withAlpha (0.6f));
    g.strokePath (track, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));
    Path arc; arc.addCentredArc (c.x, c.y, r, r, 0.0f, start, start + v * (end - start), true);
    g.setColour (Pal::accent);
    g.strokePath (arc, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setFont (uiFont (10.5f, true));
    g.drawText (String (roundToInt (v * 100.0f)) + "%", b, Justification::centred);
}

void MacroStrip::MacroKnob::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu()) owner.showMenu (index);
}

void MacroStrip::MacroKnob::mouseDoubleClick (const MouseEvent& e)
{
    if (e.eventComponent == this && labelArea.contains (e.getPosition())) owner.rename (index);
}

MacroStrip::MacroStrip (PlugRackProcessor& p) : proc (p)
{
    for (int i = 0; i < Rack::numMacros; ++i)
        addAndMakeVisible (knobs.add (new MacroKnob (*this, i)));

    masterKnob.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    masterKnob.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    masterKnob.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    masterKnob.setDoubleClickReturnValue (true, 0.0);
    masterKnob.setPopupDisplayEnabled (true, true, nullptr);
    addAndMakeVisible (masterKnob);
    masterAttachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "master", masterKnob);

    addAndMakeVisible (reverseButton);
    addAndMakeVisible (togetherButton);
    reverseButton.setTooltip ("Fill in the fall delays so whatever came in last leaves first");
    togetherButton.setTooltip ("Set every fall delay to Off: everything drops at once");
    reverseButton.onClick = [this] { proc.rack->reverseFall (proc.lastBpm.load()); refresh(); };
    togetherButton.onClick = [this] { proc.rack->fallTogether(); refresh(); };
    startTimerHz (20);
}

MacroStrip::~MacroStrip() { stopTimer(); }

void MacroStrip::timerCallback()
{
    static int t = 0;
    if (++t % 5 == 0) blink = ! blink;
    for (auto* k : knobs)
        if (proc.rack->macro (k->index).follow.load() || proc.rack->learningMacro.load() == k->index)
            k->repaint();
}

void MacroStrip::refresh()
{
    repaint();
    for (auto* k : knobs) k->update();
}

void MacroStrip::paint (Graphics& g)
{
    g.fillAll (Pal::bar);
    g.setColour (Pal::barEdge);
    g.drawHorizontalLine (0, 0.0f, (float) getWidth());
    g.setColour (Pal::dim);
    g.setFont (uiFont (11.0f, true));
    g.drawText ("MACROS", 12, 6, 80, 14, Justification::centredLeft);

    // master column
    auto m = masterArea.toFloat();
    g.setColour (Colour (0xff2a2a30));
    g.fillRoundedRectangle (m.reduced (2.0f), 8.0f);
    g.setColour (Pal::accent.withAlpha (0.5f));
    g.drawRoundedRectangle (m.reduced (2.0f), 8.0f, 1.0f);
    g.setColour (Pal::accent);
    g.setFont (uiFont (12.0f, true));
    g.drawText ("MASTER", masterArea.withHeight (22).translated (0, 4), Justification::centred);
    g.setColour (Pal::dim);
    g.setFont (uiFont (10.0f));
    g.drawText (String (proc.lastBpm.load(), 1) + " BPM", masterArea.withHeight (14).translated (0, masterKnob.getBottom() - masterArea.getY() + 2), Justification::centred);
}

void MacroStrip::resized()
{
    auto r = getLocalBounds().reduced (8, 0);
    r.removeFromTop (20);
    r.removeFromBottom (6);
    masterArea = r.removeFromRight (150).withTrimmedLeft (8).withTop (4);
    {
        auto m = masterArea.reduced (10, 0);
        m.removeFromTop (26);
        auto buttons = m.removeFromBottom (56);
        m.removeFromBottom (16);
        masterKnob.setBounds (m.withSizeKeepingCentre (jmin (m.getWidth(), m.getHeight()), jmin (m.getWidth(), m.getHeight())));
        reverseButton.setBounds (buttons.removeFromTop (26).reduced (0, 1));
        buttons.removeFromTop (3);
        togetherButton.setBounds (buttons.removeFromTop (26).reduced (0, 1));
    }
    const int w = r.getWidth() / knobs.size();
    for (int i = 0; i < knobs.size(); ++i)
        knobs[i]->setBounds (r.getX() + i * w, r.getY(), w, r.getHeight());
}

void MacroStrip::showDelayMenu (int mi, bool rise, Component* target)
{
    auto& m = proc.rack->macro (mi);
    const int mode = rise ? m.riseMode.load() : m.fallMode.load();
    const float val = rise ? m.riseVal.load() : m.fallVal.load();
    PopupMenu menu;
    menu.addSectionHeader (rise ? "Rise delay (while the Master goes up)" : "Fall delay (while the Master comes down)");
    for (auto& d : divisions)
    {
        const double beats = d.beats;
        const bool ticked = mode == 0 && std::abs (val - beats) < 0.001;
        menu.addItem (d.name, true, ticked, [this, mi, rise, beats]
        {
            auto& mm = proc.rack->macro (mi);
            if (rise) { mm.riseMode = 0; mm.riseVal = (float) beats; }
            else      { mm.fallMode = 0; mm.fallVal = (float) beats; }
            refresh();
        });
    }
    menu.addSeparator();
    menu.addItem ("Free time (ms)..." + (mode == 1 ? "   (" + delayLabel (mode, val) + ")" : String()), [this, mi, rise, mode, val]
    {
        askForText (rise ? "Rise delay" : "Fall delay", "Delay in milliseconds:", mode == 1 ? String (roundToInt (val)) : "250",
                    [this, mi, rise] (String s)
        {
            const float ms = jlimit (0.0f, 60000.0f, s.getFloatValue());
            auto& mm = proc.rack->macro (mi);
            if (rise) { mm.riseMode = 1; mm.riseVal = ms; }
            else      { mm.fallMode = 1; mm.fallVal = ms; }
            refresh();
        });
    });
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (target));
}

void MacroStrip::rename (int i)
{
    askForText ("Rename macro", "Name for " + proc.rack->macro (i).name + ":", proc.rack->macro (i).name, [this, i] (String s)
    {
        proc.rack->macro (i).name = s.trim().isEmpty() ? "Macro " + String (i + 1) : s.trim();
        refresh();
    });
}

void MacroStrip::showMenu (int mi)
{
    auto& rack = *proc.rack;
    PopupMenu m;
    m.addSectionHeader (rack.macro (mi).name);
    const bool learning = rack.learningMacro.load() == mi;
    m.addItem (learning ? "Stop learning" : "Learn (then move any control in a plugin window, or click a PlugRack knob)", [this, mi, learning]
    {
        proc.rack->learningMacro = learning ? -1 : mi;
        refresh();
        if (auto* p = getParentComponent()) p->repaint();
    });

    PopupMenu assign;
    for (auto& np : rack.getNodes())
    {
        auto& n = *np;
        PopupMenu sub;
        const int uid = n.uid;
        if (n.plugin != nullptr)
        {
            auto& ps = n.plugin->getParameters();
            int count = 0;
            for (int i = 0; i < ps.size() && count < 600; ++i)
                if (ps[i]->isAutomatable() && ! ps[i]->getName (60).startsWith ("MIDI CC"))
                {
                    sub.addItem (ps[i]->getName (60), [this, mi, uid, i] { proc.rack->addMacroTarget (mi, uid, i, true); refresh(); });
                    ++count;
                }
        }
        else if (n.util != nullptr && n.type != NodeType::plugin)
            for (int i = 0; i < (int) n.spec().params.size(); ++i)
                sub.addItem (n.spec().params[(size_t) i].name, [this, mi, uid, i] { proc.rack->addMacroTarget (mi, uid, i, false); refresh(); });
        if (sub.getNumItems() > 0) assign.addSubMenu (n.title(), sub);
    }
    m.addSubMenu ("Assign to", assign, assign.getNumItems() > 0);

    auto& targets = rack.macro (mi).targets;
    if (! targets.empty())
    {
        m.addSeparator();
        m.addSectionHeader ("Targets (range follows the knob)");
        for (int ti = 0; ti < (int) targets.size(); ++ti)
        {
            const auto t = targets[(size_t) ti];
            PopupMenu sub;
            sub.addItem ("Set MIN to the parameter's current value", [this, mi, ti, t] { proc.rack->setMacroTargetRange (mi, ti, proc.rack->currentTargetValue (t), t.hi); });
            sub.addItem ("Set MAX to the parameter's current value", [this, mi, ti, t] { proc.rack->setMacroTargetRange (mi, ti, t.lo, proc.rack->currentTargetValue (t)); });
            sub.addItem ("Full range (0 to 100 %)", [this, mi, ti] { proc.rack->setMacroTargetRange (mi, ti, 0.0f, 1.0f); });
            sub.addItem ("Invert", [this, mi, ti, t] { proc.rack->setMacroTargetRange (mi, ti, t.hi, t.lo); });
            sub.addSeparator();
            sub.addItem ("Remove", [this, mi, ti] { proc.rack->removeMacroTarget (mi, ti); refresh(); });
            m.addSubMenu (rack.describeTarget (t) + "   (" + String ((int) std::round (t.lo * 100)) + "-" + String ((int) std::round (t.hi * 100)) + " %)", sub);
        }
    }
    m.addSeparator();
    m.addItem ("Rename...", [this, mi] { rename (mi); });
    m.addItem ("Remove all targets", ! targets.empty(), false, [this, mi] { proc.rack->clearMacro (mi); refresh(); });
    m.showMenuAsync (menuAt (this));
}

//==============================================================================
PlugRackEditor::PlugRackEditor (PlugRackProcessor& p)
    : AudioProcessorEditor (p), proc (p), canvas (p, *this), macros (p)
{
    setLookAndFeel (&look);
    for (auto* b : { &addPluginButton, &addUtilButton, &templatesButton, &openButton, &saveButton, &fitButton })
        addAndMakeVisible (b);
    addAndMakeVisible (canvas);
    addAndMakeVisible (macros);
    addChildComponent (browser);

    addPluginButton.onClick = [this] { openBrowserForNewNode (canvas.centreInCanvas() - Point<float> (100.0f, 40.0f)); };
    addUtilButton.onClick   = [this] { showUtilityMenu (canvas.centreInCanvas() - Point<float> (70.0f, 30.0f)); };
    templatesButton.onClick = [this] { showTemplates(); };
    openButton.onClick      = [this] { openPatch(); };
    saveButton.onClick      = [this] { savePatch(); };
    fitButton.onClick       = [this] { canvas.fitAll(); };

    browser.onPick  = [this] (const String& path, const String& name) { pickPlugin (path, name); };
    browser.onClose = [this] { browser.setVisible (false); canvas.grabKeyboardFocus(); };

    auto& rack = *proc.rack;
    rack.addChangeListener (this);
    rack.onPluginGoing = [this] (int uid) { closePluginWindow (uid); };
    rack.onLearned = [this] (int) { macros.refresh(); canvas.repaint(); };

    // read the saved size first: setting the limits triggers resized(), which would overwrite it
    const int savedW = proc.editorWidth, savedH = proc.editorHeight;
    setResizable (true, true);
    setResizeLimits (900, 600, 3200, 2200);
    setSize (jlimit (900, 3200, savedW), jlimit (600, 2200, savedH));
    sizeReady = true;
    proc.editorWidth = getWidth();
    proc.editorHeight = getHeight();

    if (rack.viewOffset == Point<float>() && std::abs (rack.viewZoom - 1.0f) < 0.0001f)
        canvas.fitAll();
}

PlugRackEditor::~PlugRackEditor()
{
    auto& rack = *proc.rack;
    rack.removeChangeListener (this);
    rack.onPluginGoing = nullptr;
    rack.onLearned = nullptr;
    rack.learningMacro = -1;
    windows.clear();
    setLookAndFeel (nullptr);
}

void PlugRackEditor::paint (Graphics& g)
{
    g.fillAll (Pal::bg);
    g.setColour (Pal::bar);
    g.fillRect (topBar);
    g.setColour (Pal::barEdge);
    g.drawHorizontalLine (topBar.getBottom() - 1, 0.0f, (float) getWidth());

    auto t = topBar.reduced (14, 0);
    // little logo: three coloured wires
    auto logo = t.removeFromLeft (26).toFloat().withSizeKeepingCentre (22, 18);
    const Colour cs[] = { NodeSpecs::categoryColour (Category::io), NodeSpecs::categoryColour (Category::plugin), NodeSpecs::categoryColour (Category::split) };
    for (int i = 0; i < 3; ++i)
    {
        Path p;
        const float y0 = logo.getY() + 3.0f + (float) i * 6.0f, y1 = logo.getY() + 3.0f + (float) ((i + 1) % 3) * 6.0f;
        p.startNewSubPath (logo.getX(), y0);
        p.cubicTo (logo.getCentreX(), y0, logo.getCentreX(), y1, logo.getRight(), y1);
        g.setColour (cs[i]);
        g.strokePath (p, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    t.removeFromLeft (8);
    g.setColour (Pal::text);
    g.setFont (uiFont (18.0f, true));
    g.drawText ("PlugRack", t.removeFromLeft (90), Justification::centredLeft);
    g.setColour (Pal::dim);
    g.setFont (uiFont (12.0f));
    g.drawText ("wire your plugins", t.removeFromLeft (130), Justification::centredLeft);
}

void PlugRackEditor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (46);
    {
        auto b = topBar.reduced (10, 8);
        b.removeFromLeft (jmax (0, jmin (270, b.getWidth() - 566)));
        fitButton.setBounds (b.removeFromRight (56)); b.removeFromRight (6);
        saveButton.setBounds (b.removeFromRight (96)); b.removeFromRight (6);
        openButton.setBounds (b.removeFromRight (84)); b.removeFromRight (18);
        templatesButton.setBounds (b.removeFromRight (98)); b.removeFromRight (6);
        addUtilButton.setBounds (b.removeFromRight (92)); b.removeFromRight (6);
        addPluginButton.setBounds (b.removeFromRight (92));
    }
    macros.setBounds (r.removeFromBottom (232));
    canvas.setBounds (r);
    browser.setBounds (canvas.getBounds().withSizeKeepingCentre (jmin (480, canvas.getWidth() - 40), jmin (560, canvas.getHeight() - 30)));

    if (sizeReady)
    {
        proc.editorWidth = getWidth();
        proc.editorHeight = getHeight();
    }
}

void PlugRackEditor::changeListenerCallback (ChangeBroadcaster*)
{
    canvas.repaint();
    macros.refresh();
}

void PlugRackEditor::showError (const String& msg)
{
    AlertWindow::showAsync (MessageBoxOptions().withIconType (MessageBoxIconType::WarningIcon)
                                               .withTitle ("PlugRack").withMessage (msg).withButton ("OK"), nullptr);
}

//==============================================================================
void PlugRackEditor::openPluginWindow (int uid)
{
    auto* n = proc.rack->findNode (uid);
    if (n == nullptr || n->plugin == nullptr) return;
    if (auto it = windows.find (uid); it != windows.end())
    {
        it->second->setVisible (true);
        it->second->toFront (true);
        return;
    }
    Component::SafePointer<PlugRackEditor> safe (this);
    auto w = std::make_unique<PluginWindow> (*n->plugin, n->title() + "  -  PlugRack", [safe, uid]
    {
        MessageManager::callAsync ([safe, uid] { if (safe != nullptr) safe->closePluginWindow (uid); });
    });
    if (auto pos = windowPositions.find (uid); pos != windowPositions.end())
        w->setTopLeftPosition (pos->second);
    else
    {
        const auto sp = getScreenPosition();
        w->setTopLeftPosition (sp.x + 60 + (int) windows.size() * 30, sp.y + 80 + (int) windows.size() * 30);
    }
    w->showAndRegister();
    windows[uid] = std::move (w);
}

void PlugRackEditor::closePluginWindow (int uid)
{
    if (auto it = windows.find (uid); it != windows.end())
    {
        windowPositions[uid] = it->second->getPosition();
        windows.erase (it);
    }
}

void PlugRackEditor::openBrowserForNewNode (Point<float> pos, int connectNode, int connectPort, bool fromOutput)
{
    pending = { 0, pos, connectNode, connectPort, fromOutput };
    browser.open ("Add a plugin");
}

void PlugRackEditor::openBrowserForSlot (int uid)
{
    auto* n = proc.rack->findNode (uid);
    pending = { uid, {}, 0, -1, true };
    browser.open (n != nullptr && n->label.isNotEmpty() ? "Load a plugin into \"" + n->label + "\"" : "Load a plugin");
}

void PlugRackEditor::pickPlugin (const String& path, const String& name)
{
    browser.setVisible (false);
    MouseCursor::showWaitCursor();
    auto types = PluginList::describe (path);
    MouseCursor::hideWaitCursor();

    if (types.isEmpty())
    {
        showError ("Could not read \"" + name + "\". It may not be a VST3 effect, or it failed to load.");
        return;
    }
    PluginBrowser::addRecent (path);

    if (types.size() == 1)
    {
        loadDescription (*types[0]);
        return;
    }
    auto shared = std::make_shared<std::vector<PluginDescription>>();
    PopupMenu m;
    m.addSectionHeader (name + " contains several plugins");
    for (auto* d : types)
    {
        shared->push_back (*d);
        const int idx = (int) shared->size() - 1;
        m.addItem (d->name, [this, shared, idx] { loadDescription ((*shared)[(size_t) idx]); });
    }
    m.showMenuAsync (menuAt (this));
}

void PlugRackEditor::loadDescription (const PluginDescription& d)
{
    auto& rack = *proc.rack;
    String err;
    int uid = 0;
    MouseCursor::showWaitCursor();
    if (pending.slot != 0)
    {
        if (rack.loadPluginIntoNode (pending.slot, d, err)) uid = pending.slot;
    }
    else
    {
        uid = rack.addPlugin (d, pending.pos, err);
        if (uid != 0 && pending.connectNode != 0)
        {
            if (pending.fromOutput) rack.addWire (pending.connectNode, pending.connectPort, uid, 0);
            else rack.addWire (uid, 0, pending.connectNode, pending.connectPort);
        }
    }
    MouseCursor::hideWaitCursor();
    pending = {};
    if (uid == 0) { showError (err.isNotEmpty() ? err : "Could not load " + d.name); return; }
    openPluginWindow (uid);
}

void PlugRackEditor::addUtilityItems (PopupMenu& m, std::function<void (NodeType)> onPick)
{
    auto add = [&] (PopupMenu& menu, NodeType t) { menu.addItem (NodeSpecs::get (t).name, [onPick, t] { onPick (t); }); };
    m.addSectionHeader ("Split / Join");
    for (auto t : { NodeType::splitLR, NodeType::joinLR, NodeType::splitMS, NodeType::joinMS }) add (m, t);
    m.addSectionHeader ("Level");
    for (auto t : { NodeType::gain, NodeType::mix }) add (m, t);
    m.addSectionHeader ("Stereo");
    for (auto t : { NodeType::pan, NodeType::width, NodeType::mono, NodeType::swapLR, NodeType::invert }) add (m, t);
    m.addSectionHeader ("Tone");
    add (m, NodeType::filter);
}

void PlugRackEditor::showUtilityMenu (Point<float> pos)
{
    PopupMenu m;
    addUtilityItems (m, [this, pos] (NodeType t) { proc.rack->addUtility (t, pos); });
    m.addSeparator();
    m.addItem ("Empty plugin slot", [this, pos] { proc.rack->addEmptySlot (pos); });
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&addUtilButton));
}

void PlugRackEditor::showTemplates()
{
    PopupMenu m;
    m.addSectionHeader ("Start from a template (replaces the current patch)");
    const auto names = Rack::templateNames();
    Component::SafePointer<PlugRackEditor> safe (this);
    for (int i = 0; i < names.size(); ++i)
        m.addItem (names[i], [this, safe, i]
        {
            if (proc.rack->getNodes().size() <= 2) { proc.rack->loadTemplate (i); if (i == 5) fillTransitionTemplate(); canvas.fitAll(); return; }
            AlertWindow::showAsync (MessageBoxOptions().withIconType (MessageBoxIconType::QuestionIcon)
                                        .withTitle ("Replace the current patch?")
                                        .withMessage ("This removes everything in PlugRack right now, including loaded plugins.")
                                        .withButton ("Replace").withButton ("Cancel"),
                                    [safe, i] (int r)
                                    {
                                        if (safe != nullptr && r == 1)
                                        {
                                            safe->windows.clear();
                                            safe->proc.rack->loadTemplate (i);
                                            if (i == 5) safe->fillTransitionTemplate();
                                            safe->canvas.fitAll();
                                        }
                                    });
        });
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&templatesButton));
}

void PlugRackEditor::fillTransitionTemplate()
{
    // load Noise / SuperOsc / MultiFilter into the slots if they're installed, and wire their Level to the macros
    auto& rack = *proc.rack;
    auto findPath = [] (const String& name) -> String
    {
        for (auto& e : PluginBrowser::entries())
            if (e.name.equalsIgnoreCase (name)) return e.path;
        return {};
    };
    StringArray missing;
    MouseCursor::showWaitCursor();
    std::vector<int> slots;
    for (auto& n : rack.getNodes()) if (n->type == NodeType::plugin) slots.push_back (n->uid);
    for (int uid : slots)
    {
        auto* n = rack.findNode (uid);
        if (n == nullptr) continue;
        const String want = n->label.upToFirstOccurrenceOf (" ", false, false);
        const auto path = findPath (want);
        if (path.isEmpty()) { missing.addIfNotAlreadyThere (want); continue; }
        auto types = PluginList::describe (path);
        String err;
        if (types.isEmpty() || ! rack.loadPluginIntoNode (uid, *types[0], err)) { missing.addIfNotAlreadyThere (want); continue; }

        n = rack.findNode (uid);
        for (int k = 0; k < Rack::numMacros; ++k)
            if (rack.macro (k).name.equalsIgnoreCase (n->label + " level"))
            {
                auto& ps = n->plugin->getParameters();
                for (int pi = 0; pi < ps.size(); ++pi)
                    if (ps[pi]->getName (40).equalsIgnoreCase ("Level"))
                    {
                        rack.addMacroTarget (k, uid, pi, true);
                        rack.setMacroTargetRange (k, (int) rack.macro (k).targets.size() - 1, 0.0f, 1.0f);
                        break;
                    }
            }
    }
    MouseCursor::hideWaitCursor();
    for (int k = 0; k < 4; ++k) proc.setMacroValue (k, 0.0f);
    if (auto* mp = proc.masterParam()) { mp->beginChangeGesture(); mp->setValueNotifyingHost (0.0f); mp->endChangeGesture(); }
    macros.refresh();
    if (! missing.isEmpty())
        showError ("These modules weren't found in REAPER's VST folders, so their slots are empty: " + missing.joinIntoString (", ")
                   + ". Install PlugRackModules, then double-click a slot to load it.");
}

void PlugRackEditor::savePatch()
{
    chooser = std::make_unique<FileChooser> ("Save PlugRack patch", File::getSpecialLocation (File::userDocumentsDirectory), "*.plugrack");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
                          [this] (const FileChooser& fc)
    {
        auto f = fc.getResult();
        if (f == File()) return;
        if (! f.hasFileExtension ("plugrack")) f = f.withFileExtension ("plugrack");
        if (! proc.savePatch (f)) showError ("Could not save " + f.getFullPathName());
    });
}

void PlugRackEditor::openPatch()
{
    chooser = std::make_unique<FileChooser> ("Open PlugRack patch", File::getSpecialLocation (File::userDocumentsDirectory), "*.plugrack");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (f == File()) return;
        windows.clear();
        if (! proc.loadPatch (f)) showError ("That file is not a PlugRack patch.");
        canvas.fitAll();
    });
}
