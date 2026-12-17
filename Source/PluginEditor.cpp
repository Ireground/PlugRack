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
                    laneH = 30.0f, bandsH = 84.0f, mixerW = 296.0f, bandsW = 344.0f, oscW = 304.0f, rampW = 296.0f, stepsW = 124.0f, rowLabelW = 40.0f, plugRowH = 30.0f, stepBoxW = 440.0f,
                    knobW = 52.0f, knobH = 56.0f, stepRowH = 26.0f, padB = 8.0f, gridStep = 24.0f;

    // opens the text box next to an area of a component
    void askForText (Component& where, Rectangle<int> area, const String& title, const String& current, std::function<void (String)> done)
    {
        if (auto* e = where.findParentComponentOfClass<PlugRackEditor>()) e->ask (title, current, where, area, std::move (done));
    }

    PopupMenu::Options menuAt (Component*)
    {
        const auto m = Desktop::getMousePosition();
        return PopupMenu::Options().withTargetScreenArea (Rectangle<int> (m.x, m.y, 1, 1)).withStandardItemHeight (22);
    }
}

//==============================================================================
void Pal::apply()
{
    const auto& T = ith::palette();
    const bool own = ith::state().skin == ith::numSkins;       // Grid, PlugRack's own look
    light = ! T.dark;
    accent = T.accent;
    onFill = T.accent;
    knobStyle = own ? -1 : T.knobStyle;
    text = T.text; dim = T.label; faint = T.track;

    // the boxes stay dark in every skin, so their colour code reads the same everywhere
    auto boxes = [] (Colour base, Colour header, Colour edge)
    {
        node = base; nodeHeader = header; nodeEdge = edge;
        nText = Colour (0xffe7e7ea); nDim = Colour (0xff92929c); nFaint = Colour (0xff55555e);
        knob = base.brighter (0.22f); well = base.darker (0.35f); soloOff = base.darker (0.2f);
    };

    if (own && T.dark)
    {
        // the original greys, moved by the theme panel's adjustments
        const auto& a = ith::state().adj[ith::numSkins];
        const float off = (14.0f - 40.0f * (a.bright - 0.5f)) / 100.0f;
        const auto& t = ith::tints[a.tint];
        auto c = [&] (uint32 argb)
        {
            const Colour k (argb);
            const float l = jlimit (0.0f, 1.0f, k.getLightness() + off);
            return a.tint == 0 ? Colour::fromHSL (k.getHue(), k.getSaturationHSL(), l, 1.0f)
                               : Colour::fromHSL (t.hue / 360.0f, jlimit (0.0f, 1.0f, t.sat / 100.0f * a.tintStrength), l, 1.0f);
        };
        bg = c (0xff1b1b1e); gridMinor = c (0xff222226); gridMajor = c (0xff29292e);
        bar = c (0xff232327); barEdge = c (0xff34343a);
        text = Colour (0xffe7e7ea); dim = Colour (0xff8d8d97); faint = c (0xff55555e);
        menu = c (0xff26262b); menuHi = c (0xff3d3d45); field = c (0xff1c1c20); masterFill = c (0xff2a2a30);
        btn = c (0xff2c2c32); btnOver = c (0xff36363d); btnDown = c (0xff44444c);
        boxes (c (0xff2e2e33), c (0xff37373d), c (0xff45454c));
        knob = c (0xff4a4a52); well = c (0xff232328); soloOff = c (0xff2a2a2f);
        return;
    }

    const bool graphite = T.dark && T.knobStyle == 3, simple = T.dark && T.knobStyle == 4;
    bg = T.bg;
    gridMinor = T.bg.interpolatedWith (T.line, light ? 0.30f : 0.28f);
    gridMajor = T.bg.interpolatedWith (T.line, light ? 0.65f : 0.50f);
    bar = light ? T.bgTop : graphite ? T.panel : T.inset;
    barEdge = T.line;
    menu = light ? T.panel : T.inset;  menuHi = T.inset2;  field = light ? Colours::white : T.bg;
    masterFill = light ? T.panel : graphite ? T.inset : T.inset2.interpolatedWith (T.inset, 0.5f);
    btn = light ? T.panel : graphite ? T.inset2 : T.inset2.interpolatedWith (T.inset, 0.4f);
    btnOver = light ? T.inset : btn.brighter (0.12f);
    btnDown = light ? T.inset2 : btn.brighter (0.25f);
    if (simple) { bar = T.inset; masterFill = T.panel; btn = T.panel; btnOver = T.hover; btnDown = T.track; menu = T.inset; field = T.inset; }
    if (graphite) onFill = T.accent.withMultipliedSaturation (0.62f).withMultipliedBrightness (0.94f);    // softer mint for buttons
    if (light)         boxes (Colour (0xff2b2d31), Colour (0xff36393e), Colour (0xff17181b));
    else if (graphite) boxes (T.panel, T.inset2, T.track);
    else if (simple) { boxes (T.panel, T.inset2, T.track); well = T.inset; soloOff = T.inset; nText = T.text; nDim = T.label; nFaint = T.inset; knob = T.inset; }
    else               boxes (T.inset2, T.inset2.brighter (0.10f), T.track);
}

//==============================================================================
GridLook::GridLook() { refreshColours(); }

void GridLook::refreshColours()
{
    setColour (PopupMenu::backgroundColourId, Pal::menu);
    setColour (PopupMenu::textColourId, Pal::text);
    setColour (PopupMenu::headerTextColourId, Pal::dim);
    setColour (PopupMenu::highlightedBackgroundColourId, Pal::menuHi);
    setColour (PopupMenu::highlightedTextColourId, Pal::text);
    setColour (TextButton::textColourOffId, Pal::text);
    setColour (TextEditor::textColourId, Pal::text);
    setColour (TextEditor::highlightColourId, Pal::accent.withAlpha (0.35f));
    setColour (CaretComponent::caretColourId, Pal::accent);
    setColour (ListBox::backgroundColourId, Colours::transparentBlack);
    setColour (AlertWindow::backgroundColourId, Pal::menu);
    setColour (AlertWindow::textColourId, Pal::text);
    setColour (AlertWindow::outlineColourId, Pal::barEdge);
    setColour (TooltipWindow::backgroundColourId, Pal::menu);
    setColour (TooltipWindow::textColourId, Pal::text);
    setColour (TooltipWindow::outlineColourId, Pal::barEdge);
    setColour (BubbleComponent::backgroundColourId, Pal::menu);
    setColour (BubbleComponent::outlineColourId, Pal::barEdge);
    setColour (ScrollBar::thumbColourId, Pal::faint);
    setColour (ResizableWindow::backgroundColourId, Pal::menu);
}

void GridLook::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const float round = Pal::knobStyle == 3 ? jmin (r.getHeight() * 0.5f, 11.0f) : 5.0f;      // Graphite has pill buttons
    if (b.getToggleState())
    {
        g.setColour (Pal::onFill.withMultipliedBrightness (over ? 1.1f : 1.0f));
        g.fillRoundedRectangle (r, round);
        return;
    }
    g.setColour (down ? Pal::btnDown : over ? Pal::btnOver : Pal::btn);
    g.fillRoundedRectangle (r, round);
    g.setColour (over ? Pal::faint.brighter (0.3f) : Pal::barEdge);
    g.drawRoundedRectangle (r, round, 1.0f);
}

void GridLook::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    g.setColour (b.getToggleState() ? ith::onColour (Pal::onFill) : b.isEnabled() ? Pal::text : Pal::dim);
    if (b.getButtonText() == "Undo" || b.getButtonText() == "Redo")
    {
        // curved arrow
        const bool redo = b.getButtonText() == "Redo";
        const auto c = b.getLocalBounds().toFloat().getCentre();
        Path p;
        p.startNewSubPath (c.x - 7.0f, c.y - 2.5f);
        p.lineTo (c.x + 2.5f, c.y - 2.5f);
        p.cubicTo (c.x + 9.0f, c.y - 2.5f, c.x + 9.0f, c.y + 6.0f, c.x + 2.5f, c.y + 6.0f);
        p.lineTo (c.x - 2.0f, c.y + 6.0f);
        p.startNewSubPath (c.x - 3.0f, c.y - 6.5f);
        p.lineTo (c.x - 7.0f, c.y - 2.5f);
        p.lineTo (c.x - 3.0f, c.y + 1.5f);
        if (redo) p.applyTransform (AffineTransform::scale (-1.0f, 1.0f, c.x, c.y));
        g.setColour (b.isEnabled() ? Pal::text : Pal::faint);
        g.strokePath (p, PathStrokeType (1.9f, PathStrokeType::curved, PathStrokeType::rounded));
        return;
    }
    g.setFont (uiFont (13.5f, true));
    g.drawText (b.getButtonText(), b.getLocalBounds().reduced (4, 0), Justification::centred);
}

void GridLook::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float start, float end, Slider& s)
{
    auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f - 4.0f;
    const auto c = b.getCentre();
    const float angle = start + pos * (end - start);
    const auto col = Pal::accent;

    if (Pal::knobStyle == 4)
    {
        // Simple: a flat disc, an arc and a round handle
        Path back, on;
        back.addCentredArc (c.x, c.y, r - 2.0f, r - 2.0f, 0.0f, start, end, true);
        on.addCentredArc (c.x, c.y, r - 2.0f, r - 2.0f, 0.0f, start, angle, true);
        g.setColour (ith::palette().inset);
        g.fillEllipse (c.x - r + 10.0f, c.y - r + 10.0f, (r - 10.0f) * 2, (r - 10.0f) * 2);
        g.setColour (ith::palette().track.withAlpha (0.55f));
        g.strokePath (back, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (col);
        g.strokePath (on, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));
        const auto h = c.getPointOnCircumference (r - 2.0f, angle);
        const float hr = s.isMouseOverOrDragging() ? 7.5f : 6.5f;
        g.setColour (Pal::bar);
        g.fillEllipse (h.x - hr - 2, h.y - hr - 2, hr * 2 + 4, hr * 2 + 4);
        g.setColour (col);
        g.fillEllipse (h.x - hr, h.y - hr, hr * 2, hr * 2);
        return;
    }
    Path track;
    track.addCentredArc (c.x, c.y, r, r, 0.0f, start, end, true);
    g.setColour (Pal::faint.withAlpha (0.6f));
    g.strokePath (track, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));
    Path arc;
    arc.addCentredArc (c.x, c.y, r, r, 0.0f, start, angle, true);
    g.setColour (col.withAlpha (s.isMouseOverOrDragging() ? 1.0f : 0.85f));
    g.strokePath (arc, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));

    const float ri = r - 6.0f;
    const auto& T = ith::palette();
    if (Pal::knobStyle < 0)
        g.setColour (Pal::knob.darker (0.25f));
    else
    {
        g.setColour (Colours::black.withAlpha (T.shadow * 0.7f));
        g.fillEllipse (c.x - ri - 0.5f, c.y - ri + 2.0f, ri * 2 + 1.0f, ri * 2 + 1.0f);
        g.setGradientFill ({ T.knobTop, c.x, c.y - ri, T.knobBottom, c.x, c.y + ri, false });
    }
    g.fillEllipse (c.x - ri, c.y - ri, ri * 2, ri * 2);
    if (Pal::knobStyle >= 0)
    {
        g.setColour (T.knobFace);
        g.fillEllipse (c.x - ri * 0.78f, c.y - ri * 0.78f, ri * 1.56f, ri * 1.56f);
    }
    g.setColour (Colours::white.withAlpha (0.08f));
    g.drawEllipse (c.x - ri, c.y - ri, ri * 2, ri * 2, 1.0f);
    g.setColour (Pal::knobStyle < 0 ? Colour (0xffe7e7ea) : T.knobPointer);
    g.drawLine (Line<float> (c.getPointOnCircumference (ri * 0.25f, angle), c.getPointOnCircumference (ri * 0.9f, angle)), 2.2f);
}

void GridLook::fillTextEditorBackground (Graphics& g, int w, int h, TextEditor&)
{
    g.setColour (Pal::field);
    g.fillRoundedRectangle (0, 0, (float) w, (float) h, 5.0f);
}

void GridLook::drawTextEditorOutline (Graphics& g, int w, int h, TextEditor& t)
{
    g.setColour (t.hasKeyboardFocus (true) ? Pal::accent.withAlpha (0.7f) : Pal::barEdge);
    g.drawRoundedRectangle (0.5f, 0.5f, (float) w - 1, (float) h - 1, 5.0f, 1.0f);
}

//==============================================================================
PluginWindow::PluginWindow (AudioPluginInstance& p, const String& title, std::function<void()> close)
    : DocumentWindow (title, Pal::menu, DocumentWindow::closeButton | DocumentWindow::minimiseButton),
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

void PluginBrowser::themeChanged()
{
    search.setTextToShowWhenEmpty ("Type to search your plugins...", Pal::dim);
    search.applyColourToAllText (Pal::text);
    repaint();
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
    g.setColour (Pal::menu);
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
        g.setColour (Pal::menuHi);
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
ParamPicker::ParamPicker()
{
    search.setFont (uiFont (15.0f));
    search.addListener (this);
    search.addKeyListener (this);
    addAndMakeVisible (search);
    list.setRowHeight (25);
    list.setColour (ListBox::backgroundColourId, Colours::transparentBlack);
    addAndMakeVisible (list);
    addAndMakeVisible (showButton);
    addAndMakeVisible (closeButton);
    showButton.onClick = [this] { auto f = showMe; close(); if (f) f(); };
    closeButton.onClick = [this] { close(); };
    setVisible (false);
}

void ParamPicker::open (const String& h, std::vector<Item> i, std::function<void()> show, std::function<void (int)> pick)
{
    heading = h;
    items = std::move (i);
    showMe = std::move (show);
    onPick = std::move (pick);
    search.clear();
    themeChanged();
    refilter();
    const auto area = getParentComponent()->getLocalBounds().reduced (8);
    const auto mouse = getParentComponent()->getMouseXYRelative();
    setBounds (Rectangle<int> (mouse.x - 30, mouse.y - 20, 380, jlimit (190, jmin (470, area.getHeight()), 140 + (int) items.size() * 25)).constrainedWithin (area));
    setVisible (true);
    toFront (false);
    search.grabKeyboardFocus();
}

void ParamPicker::close()
{
    setVisible (false);
    if (onClose) onClose();
}

void ParamPicker::themeChanged()
{
    search.setTextToShowWhenEmpty ("Type to search " + String ((int) items.size()) + " parameters...", Pal::dim);
    search.applyColourToAllText (Pal::text);
    repaint();
}

void ParamPicker::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Pal::menu);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (Pal::accent.withAlpha (0.8f));
    g.drawRoundedRectangle (r.reduced (0.6f), 10.0f, 1.2f);
    g.setColour (Pal::text);
    g.setFont (uiFont (14.0f, true));
    g.drawText (heading, getLocalBounds().removeFromTop (36).reduced (14, 0), Justification::centredLeft, true);
    if (shown.empty())
    {
        g.setColour (Pal::dim);
        g.setFont (uiFont (13.0f));
        g.drawText ("Nothing matches. Try fewer letters.", list.getBounds().removeFromTop (40), Justification::centred);
    }
}

void ParamPicker::resized()
{
    auto r = getLocalBounds().reduced (12, 0);
    r.removeFromTop (36);
    search.setBounds (r.removeFromTop (30));
    r.removeFromTop (6);
    auto foot = r.removeFromBottom (42);
    closeButton.setBounds (foot.removeFromRight (70).withSizeKeepingCentre (70, 27));
    foot.removeFromRight (8);
    showButton.setBounds (foot.withSizeKeepingCentre (foot.getWidth(), 27));
    list.setBounds (r);
}

bool ParamPicker::keyPressed (const KeyPress& k)
{
    if (k == KeyPress::downKey || k == KeyPress::upKey)
    {
        if (! shown.empty()) list.selectRow (jlimit (0, (int) shown.size() - 1, list.getSelectedRow() + (k == KeyPress::downKey ? 1 : -1)));
        return true;
    }
    if (k == KeyPress::escapeKey) { close(); return true; }
    return false;
}

void ParamPicker::paintListBoxItem (int row, Graphics& g, int w, int h, bool sel)
{
    if (! isPositiveAndBelow (row, (int) shown.size())) return;
    const auto& i = items[shown[(size_t) row]];
    if (sel)
    {
        g.setColour (Pal::menuHi);
        g.fillRoundedRectangle (2.0f, 1.0f, (float) w - 4.0f, (float) h - 2.0f, 4.0f);
    }
    g.setColour (i.free ? Pal::text : Pal::dim);
    g.setFont (uiFont (13.5f, sel));
    g.drawText (i.name, 10, 0, w - 110, h, Justification::centredLeft, true);
    g.setColour (Pal::dim);
    g.setFont (uiFont (11.5f));
    g.drawText (i.free ? i.value : String ("already wired"), w - 100, 0, 88, h, Justification::centredRight, true);
}

void ParamPicker::refilter()
{
    shown.clear();
    // every word has to be in the name, in any order; _ and - count as spaces
    auto plain = [] (const String& s) { return s.toLowerCase().replaceCharacters ("_-", "  "); };
    const auto words = StringArray::fromTokens (plain (search.getText()), " ", "");
    std::vector<size_t> starts, others;
    for (size_t k = 0; k < items.size(); ++k)
    {
        const auto name = plain (items[k].name);
        bool ok = true;
        for (auto& wd : words) if (wd.isNotEmpty() && ! name.contains (wd) && ! name.removeCharacters (" ").contains (wd)) ok = false;
        if (ok) (words.size() > 0 && name.startsWith (words[0]) ? starts : others).push_back (k);
    }
    shown = starts;
    shown.insert (shown.end(), others.begin(), others.end());
    list.updateContent();
    list.selectRow (0);
    repaint();
}

void ParamPicker::pick (int row)
{
    if (! isPositiveAndBelow (row, (int) shown.size()) || ! items[shown[(size_t) row]].free) return;
    const int id = items[shown[(size_t) row]].id;
    auto f = onPick;
    close();
    if (f) f (id);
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
    const auto c = NodeSpecs::categoryColour (n.spec().category);
    return Pal::knobStyle == 4 ? c.brighter (0.18f) : c;         // a tad brighter in the Simple skin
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
    const bool osc = n.type == NodeType::oscSaw || n.type == NodeType::oscTriangle || n.type == NodeType::oscSquare, ramp = n.type == NodeType::ramp;
    const bool lfo = n.type == NodeType::lfo, adsr = n.type == NodeType::adsr, steps = NodeSpecs::isSteps (n.type), named = ramp || lfo || adsr || steps;
    auto hiddenNow = [&] (const ParamSpec& p)      // the LFO shows only the settings its shape and sync use
    {
        const int i = (int) (&p - s.params.data());
        if (osc && i <= NodeSpecs::oFold) return true;         // drawn big, at the top
        if ((lfo || adsr || steps) && n.util != nullptr)
        {
            using namespace NodeSpecs;
            auto at = [&] (int k) { return n.util->norm[(size_t) k].load(); };
            const bool pin = n.util->ctrlWired[0].load();
            if (lfo)
            {
                const int shape = lfoShape (at (lShape)), restart = fourth (at (lRestart));
                if (i == lLength || i == lRate) return (at (lSync) > 0.5f) == (i == lLength);
                if (i == lWidth)   return shape != lfoSquare;
                if (i == lSmooth)  return shape == lfoSine;
                if (i == lRestart) return pin;
                if (i == lLevel)   return pin || restart != lfoAudio;
                return false;
            }
            if (adsr)
            {
                const int start = rampStart (at (eStart));
                if (i == eStart)    return pin;
                if (i == eVelocity || i == eRestart) return pin || start != startNotes;
                if (i == eHold || i == eBars)        return pin || start != startBars;
                if (i == eLevel)    return pin || start != startAudio;
                return false;
            }
            if (i == sRate || i == sSwing || i == sRun) return pin;                    // the Clock pin decides
            if (i == sLevel) return pin || at (sRun) < 0.75f;
            return false;
        }
        if (! ramp || n.util == nullptr) return false;
        const bool free = n.util->norm[NodeSpecs::rSync].load() > 0.5f, wired = n.util->ctrlWired[0].load();
        const int start = NodeSpecs::rampStart (n.util->norm[NodeSpecs::rStart].load());
        if (i == NodeSpecs::rStart)   return wired;            // the Trigger pin decides
        if (i == NodeSpecs::rRestart) return wired || start != NodeSpecs::startNotes;
        if (i == NodeSpecs::rBars)    return wired || start != NodeSpecs::startBars;
        if (i == NodeSpecs::rLevel)   return wired || start != NodeSpecs::startAudio;
        return (i == NodeSpecs::rLength && free) || (i == NodeSpecs::rTime && ! free) || (i == NodeSpecs::rPeak && n.util->norm[NodeSpecs::rShape].load() > 0.17f);
    };
    auto isKnob = [&] (const ParamSpec& p) { return p.kind == ParamKind::automatic && p.steps == 0 && ! hiddenNow (p); };
    auto isRow  = [&] (const ParamSpec& p) { return p.kind == ParamKind::automatic && p.steps > 0 && ! (named && hiddenNow (p)); };
    for (auto& p : s.params) if (isKnob (p)) ++cont;
    const bool mixer = n.type == NodeType::mixer, bands = n.type == NodeType::multiband;

    const bool io = n.type == NodeType::audioIn || n.type == NodeType::audioOut;
    const bool ioMeter = io;
    const bool stepped = mixer && n.util != nullptr && n.util->ctrlWired[0].load();
    const float w = osc ? oscW : ramp || lfo || adsr ? rampW : steps ? stepBoxW : mixer ? mixerW + (stepped ? stepsW : 0.0f) : bands ? bandsW : n.type == NodeType::plugin ? 176.0f : io ? 112.0f
                  : s.params.empty() ? 120.0f : jmax (140.0f, (float) cont * knobW + 24.0f);
    const float x = n.pos.x, y = n.pos.y;

    L.header = { x, y, w, headerH };
    if (! io)
    {
        L.power = { x + 8.0f, y + 7.0f, 12.0f, 12.0f };
        if (s.category != Category::control) L.solo = { x + w - 24.0f, y + 5.0f, 16.0f, 16.0f };
        if (n.type == NodeType::plugin)
            L.edit = { x + w - 44.0f, y + 5.0f, 16.0f, 16.0f };
    }

    // Bitwig-style pins: one pin per wire on each port, plus one free pin
    auto wiresOn = [&] (bool input, int port)
    {
        return rack.wiresOn (n.uid, input, port);
    };

    const float top = y + headerH + portPad;
    int rowsIn = 0, rowsOut = 0;
    L.params.resize (s.params.size());
    float laneY = top;
    for (int port = 0; port < n.numInputs(); ++port)
    {
        auto ids = wiresOn (true, port);
        if (! n.portInUse (true, port) && ids.empty()) continue;
        ids.push_back (0);
        if (mixer)
        {
            // one row per channel: its pins, number, on/off, fader and balance
            const float h = jmax (laneH, (float) ids.size() * portRow);
            const Rectangle<float> lane (x, laneY, w, h);
            L.lanes.push_back (lane);
            for (size_t k = 0; k < ids.size(); ++k)
                L.ins.push_back ({ { x, lane.getCentreY() + ((float) k - (float) (ids.size() - 1) * 0.5f) * portRow }, port, ids[k], k == 0 });
            const float cyl = lane.getCentreY();
            L.params[(size_t) NodeSpecs::mixerParam (port, 2)] = { x + 14.0f, cyl - 9.0f, 24.0f, 18.0f };
            L.params[(size_t) NodeSpecs::mixerParam (port, 0)] = { x + 48.0f, cyl - 11.0f, 122.0f, 22.0f };
            L.params[(size_t) NodeSpecs::mixerParam (port, 1)] = { x + 186.0f, cyl - 11.0f, 74.0f, 22.0f };
            if (stepped)
            {
                L.params[(size_t) NodeSpecs::mixerParam (port, 3)] = { x + 274.0f, cyl - 10.0f, 50.0f, 20.0f };
                L.params[(size_t) NodeSpecs::mixerParam (port, 4)] = { x + 330.0f, cyl - 10.0f, 56.0f, 20.0f };
            }
            laneY += h;
            continue;
        }
        for (size_t k = 0; k < ids.size(); ++k)
            L.ins.push_back ({ { x, top + (float) rowsIn++ * portRow + portRow * 0.5f }, port, ids[k], k == 0 });
    }
    for (int port = 0; port < n.numOutputs(); ++port)
    {
        auto ids = wiresOn (false, port);
        if (! n.portInUse (false, port) && ids.empty()) continue;
        ids.push_back (0);
        for (size_t k = 0; k < ids.size(); ++k)
            L.outs.push_back ({ { x + w, top + (float) rowsOut++ * portRow + portRow * 0.5f }, port, ids[k], k == 0 });
    }
    if (! mixer) for (int k = 0; k < (int) s.ctrlIns.size(); ++k) L.ctrlIns.push_back ({ { x, top + (float) rowsIn++ * portRow + portRow * 0.5f }, k });
    for (int port = 0; port < (int) s.ctrlOuts.size(); ++port)
    {
        auto ids = rack.modsOn (n.uid, port);
        if (n.type == NodeType::sequencer && port == 2 && ids.empty() && NodeSpecs::scaleOf (n.util->norm[NodeSpecs::sScale].load()) == 0) continue;      // Pitch comes with a scale
        ids.push_back (0);
        for (size_t k = 0; k < ids.size(); ++k)
            L.ctrlOuts.push_back ({ { x + w, top + (float) rowsOut++ * portRow + portRow * 0.5f }, port, ids[k], k == 0 });
    }
    float cy = top + (float) jmax (rowsIn, rowsOut) * portRow;
    L.body = { x + 14.0f, top, w - 28.0f, cy - top };
    if (ioMeter) cy += 22.0f;       // left / right levels
    if (mixer)
    {
        cy = jmax (laneY, cy);
        const int ch = NodeSpecs::mixerChannels (n.util->norm[0].load());
        if (ch > NodeSpecs::mixerMinChannels) L.removeLane = { x + 14.0f, cy + 3.0f, 26.0f, 18.0f };
        if (ch < NodeSpecs::mixerMaxChannels) L.addLane = { x + (ch > NodeSpecs::mixerMinChannels ? 44.0f : 14.0f), cy + 3.0f, 26.0f, 18.0f };
        // the LFO's pin, and what happens on the way down
        const float ly = cy + 26.0f + 13.0f;
        L.ctrlIns.push_back ({ { x, ly }, 0 });
        if (stepped) L.params[(size_t) NodeSpecs::mixerFall] = { x + 48.0f, ly - 11.0f, w - 62.0f, 21.0f };
        L.box = { x, y, w, cy + 54.0f - y };
        return L;
    }
    if (bands)
    {
        // the graph sits between the pins; output names are on its right
        cy = jmax (cy, top + bandsH);
        L.graph = { x + 74.0f, top + 4.0f, w - 74.0f - 78.0f, cy - top - 8.0f };
        for (int i = 1; i <= 3; ++i)
        {
            if (! NodeSpecs::xoverUsed (i, NodeSpecs::bandCount (n.util->norm[0].load()))) continue;
            const float hx = L.graph.getX() + n.util->norm[(size_t) i].load() * L.graph.getWidth();
            L.params[(size_t) i] = { hx - 8.0f, L.graph.getY(), 16.0f, L.graph.getHeight() };
        }
    }
    if (osc)
    {
        // laid out like Bitwig's: shape, wave, Fold, then ratio, semitones and Hz
        const bool fold = s.params[NodeSpecs::oFold].kind != ParamKind::hidden;
        L.types = { x + 8.0f, jmax (cy, top + 62.0f) + 2.0f, w - 16.0f, 20.0f };
        cy = jmax (cy, top + 62.0f);
        L.params[NodeSpecs::oShape] = { x + 62.0f, top + 2.0f, knobW, knobH };
        if (fold) L.params[NodeSpecs::oFold] = { x + 208.0f, top + 2.0f, knobW, knobH };
        L.graph = { x + 124.0f, top + 10.0f, fold ? 76.0f : 130.0f, 42.0f };
        cy += stepRowH;
        const float fw = (w - 24.0f) / 3.0f;
        for (int k = 0; k < 3; ++k) L.params[(size_t) (NodeSpecs::oRatio + k)] = { x + 8.0f + (float) k * (fw + 4.0f), cy + 2.0f, fw, 20.0f };
        cy += 28.0f;
    }
    if (ramp)
    {
        cy = jmax (cy, top + (n.util != nullptr && n.util->norm[NodeSpecs::rShape].load() > 0.84f ? 150.0f : 84.0f));      // more room to draw
        L.graph = { x + 62.0f, top + 4.0f, w - 62.0f - 44.0f, cy - top - 10.0f };
        L.play = { x + 14.0f, top + 34.0f, 34.0f, 34.0f };
    }
    if (lfo || adsr)
    {
        cy = jmax (cy, top + (isDrawn (n) ? 150.0f : adsr ? 100.0f : 84.0f));
        L.graph = { x + (lfo ? 62.0f : 62.0f), top + 4.0f, w - 62.0f - 48.0f, cy - top - 10.0f };
        if (adsr) L.play = { x + 14.0f, top + 34.0f, 34.0f, 34.0f };
    }
    if (steps)
    {
        cy = jmax (cy, top + 112.0f);
        L.graph = { x + 56.0f, top + 4.0f, w - 56.0f - 62.0f, cy - top - 10.0f };
        L.play = { x + 12.0f, cy - 42.0f, 32.0f, 32.0f };
    }
    const bool sound = s.category == Category::sound;
    auto rows = [&]
    {
        for (size_t j = 0; j < s.params.size(); ++j)
        {
            size_t i = j;
            if (ramp) i = j == NodeSpecs::rRestart ? (size_t) NodeSpecs::rStart : j == NodeSpecs::rStart ? (size_t) NodeSpecs::rRestart : j;      // Start comes first
            if (isRow (s.params[i]))
            {
                const float label = sound || named ? rowLabelW + (named ? 8.0f : 0.0f) : 0.0f;
                L.params[i] = { x + 8.0f + label, cy + 3.0f, w - 16.0f - label, 20.0f };
                cy += stepRowH;
            }
        }
    };
    if (! sound) rows();
    if (n.type == NodeType::sequencer)
    {
        const float x0 = x + 8.0f + rowLabelW + 8.0f, room = w - 16.0f - rowLabelW - 8.0f;
        const bool on = NodeSpecs::scaleOf (n.util->norm[NodeSpecs::sScale].load()) > 0;
        L.params[NodeSpecs::sScale] = { x0, cy + 3.0f, on ? room * 0.42f : room, 20.0f };
        if (on)
        {
            L.params[NodeSpecs::sRoot]  = { x0 + room * 0.42f + 4.0f, cy + 3.0f, room * 0.29f - 4.0f, 20.0f };
            L.params[NodeSpecs::sRange] = { x0 + room * 0.71f + 4.0f, cy + 3.0f, room * 0.29f - 4.0f, 20.0f };
        }
        cy += stepRowH;
    }
    if (n.type == NodeType::sidechain)
    {
        L.graph = { x + 14.0f, cy + 5.0f, w - 28.0f, 5.0f };
        cy += 18.0f;
    }
    if (cont > 0)
    {
        const float kw = osc ? 48.0f : jmin (knobW, (w - 12.0f) / (float) cont);
        float kx = x + (w - (float) cont * kw) * 0.5f;
        for (size_t j = 0; j < s.params.size(); ++j)
        {
            // the LFO's Delay sits next to Fade in
            const size_t i = ! lfo ? j : j == NodeSpecs::lFade ? (size_t) NodeSpecs::lDelay : j > NodeSpecs::lFade && j <= NodeSpecs::lDelay ? j - 1 : j;
            if (isKnob (s.params[i]))
            {
                L.params[i] = { kx, cy, kw, knobH };
                kx += kw;
            }
        }
        cy += knobH;
    }
    if (sound) rows();
    if (n.type == NodeType::plugin)
        for (int p : rack.moddedPluginParams (n.uid))
        {
            L.plugRows.push_back ({ p, { x + 12.0f, cy + 2.0f, w - 24.0f, plugRowH - 4.0f } });
            cy += plugRowH;
        }
    L.box = { x, y, w, cy + (s.params.empty() ? portPad : padB) - y };
    return L;
}

Point<float> Canvas::Layout::socket (int i, const ParamSpec& ps) const
{
    const auto r = params[(size_t) i];
    if (ps.kind == ParamKind::automatic && ps.steps == 0) return Point<float> (r.getCentreX(), r.getY() + 28.0f).getPointOnCircumference (19.0f, MathConstants<float>::pi * 1.2f);
    if (ps.kind == ParamKind::crossover) return { r.getCentreX(), r.getBottom() - 6.0f };
    return { r.getX(), r.getCentreY() };
}

bool Canvas::modEnds (const ModWire& w, Point<float>& a, Point<float>& b) const
{
    auto* s = rack.findNode (w.srcNode);
    auto* d = rack.findNode (w.dstNode);
    if (s == nullptr || d == nullptr) return false;
    const auto S = layoutFor (*s), D = layoutFor (*d);
    bool found = false;
    for (auto& p : S.ctrlOuts) if (p.wire == w.uid) { a = p.pos; found = true; }
    if (! found) return false;
    b = { D.box.getX(), D.box.getY() + headerH };
    if (w.kind == ModWire::pin) { for (auto& p : D.ctrlIns) if (p.port == w.index) b = p.pos; }
    else if (w.kind == ModWire::plugin) { for (auto& r : D.plugRows) if (r.param == w.index) b = { r.area.getX(), r.area.getBottom() - 7.0f }; }
    else if (! D.params[(size_t) w.index].isEmpty()) b = D.socket (w.index, d->spec().params[(size_t) w.index]);
    return true;
}

// What a control wire dropped here would reach
Canvas::ModTarget Canvas::modTargetAt (Point<float> c, int src, int sp) const
{
    auto& nodes = rack.getNodes();
    for (int i = (int) nodes.size(); --i >= 0;)
    {
        auto& n = *nodes[(size_t) i];
        const auto L = layoutFor (n);
        if (! L.box.expanded (14.0f, 2.0f).contains (c)) continue;
        for (auto& p : L.ctrlIns)
            if (std::abs (p.pos.x - c.x) < 18.0f && std::abs (p.pos.y - c.y) <= portRow * 0.5f && rack.canMod (src, sp, n.uid, ModWire::pin, p.port, modHeld)) return { n.uid, ModWire::pin, p.port };
        if (! L.box.contains (c)) continue;
        for (size_t k = 0; k < L.params.size(); ++k)
            if (L.params[k].contains (c) && rack.canMod (src, sp, n.uid, ModWire::knob, (int) k, modHeld)) return { n.uid, ModWire::knob, (int) k };
        if (n.plugin != nullptr)
        {
            for (auto& r : L.plugRows)
                if (r.area.contains (c)) return rack.canMod (src, sp, n.uid, ModWire::plugin, r.param, modHeld) ? ModTarget { n.uid, ModWire::plugin, r.param } : ModTarget();
            if (auto* h = rack.findModWire (modHeld); h != nullptr && h->dstNode == n.uid) return {};       // pulled off its parameter
            return { n.uid, ModWire::plugin, -1 };       // pick the parameter from a list
        }
        if (auto* h = rack.findModWire (modHeld); h != nullptr && h->dstNode == n.uid) return {};
        for (auto& p : L.ctrlIns)
            if (rack.canMod (src, sp, n.uid, ModWire::pin, p.port, modHeld)) return { n.uid, ModWire::pin, p.port };
        return {};
    }
    return {};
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

Rectangle<float> Canvas::sideArea (const Sides& c, int side) const
{
    // outside the module when starting a wire, inside it when a wire arrives
    const float dir = c.input == c.target ? 1.0f : -1.0f;
    const float w = 40.0f, near0 = 12.0f + (float) side * w;
    const float x = dir > 0 ? c.pin.x + near0 : c.pin.x - near0 - w;
    return { x, c.pin.y - 10.0f, w, 20.0f };
}

int Canvas::sideAt (const Sides& c, Point<float> p) const
{
    if (c.node == 0 || std::abs (p.y - c.pin.y) > 11.0f) return -2;
    for (int k = 0; k < 3; ++k) if (sideArea (c, k).expanded (0.0f, 1.0f).contains (p)) return k;
    return std::abs (p.x - c.pin.x) <= 14.0f ? -1 : -2;
}

void Canvas::offerSides (const Hit& h, Point<float> p, bool target)
{
    auto* n = rack.findNode (h.node);
    const bool input = h.kind == HitKind::inPort;
    if (n == nullptr || ! (input || h.kind == HitKind::outPort)) { if (choice.node != 0) { choice = {}; repaint(); } return; }
    const auto L = layoutFor (*n);
    Point<float> pin;
    float best = 1.0e9f;
    for (auto& q : input ? L.ins : L.outs)
        if (q.port == h.index && (target || q.wire == 0))
            if (const float d = q.pos.getDistanceFrom (p); d < best) { best = d; pin = q.pos; }
    if (best > 1.0e8f) return;
    if (choice.node == h.node && choice.port == h.index && choice.input == input && choice.target == target && choice.pin == pin) return;
    choice = { h.node, h.index, input, target, target, pin, Time::getMillisecondCounter() };
    repaint();
}

void Canvas::drawSideChoice (Graphics& g)
{
    if (choice.node == 0 || ! choice.open) return;
    const auto mouse = wiring ? wireEnd : toCanvas (lastMouse);
    int sel = sideAt (choice, mouse);
    if (sel < 0) sel = choice.target ? dropDefault : 0;
    const auto all = sideArea (choice, 0).getUnion (sideArea (choice, 2)).expanded (2.0f);
    g.setColour (Colours::black.withAlpha (0.4f));
    g.fillRoundedRectangle (all.translated (0.0f, 2.0f), 7.0f);
    g.setColour (Colour (0xff202125));
    g.fillRoundedRectangle (all, 7.0f);
    g.setColour (NodeSpecs::audioColour.withAlpha (0.8f));
    g.drawRoundedRectangle (all, 7.0f, 1.0f);
    const char* names[] = { "Both", "Left", "Right" };
    for (int k = 0; k < 3; ++k)
    {
        const auto r = sideArea (choice, k).reduced (1.0f);
        if (k == sel) { g.setColour (NodeSpecs::audioColour); g.fillRoundedRectangle (r, 5.0f); }
        g.setColour (k == sel ? Colours::black : Colour (0xffe7e7ea));
        g.setFont (uiFont (11.5f, true));
        g.drawText (names[k], r, Justification::centred);
    }
}

// The wire's two round handles: level and, right next to it, balance
void Canvas::wireDots (const Path& p, Point<float>& gain, Point<float>& pan) const
{
    const float len = p.getLength();
    const float apart = jmin (10.0f * dotScale(), len * 0.3f);
    gain = p.getPointAlongPath (len * 0.5f - apart);
    pan  = p.getPointAlongPath (len * 0.5f + apart);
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
        for (auto& np : nodes)
        {
            const auto L = layoutFor (*np);
            for (auto& p : L.ctrlOuts) if (std::abs (c.x - p.pos.x) <= tolX && std::abs (c.y - p.pos.y) <= tolY) return { HitKind::ctrlOut, np->uid, p.port, p.wire };
            for (auto& p : L.ctrlIns)  if (std::abs (c.x - p.pos.x) <= tolX && std::abs (c.y - p.pos.y) <= tolY)
            {
                int w = 0;
                for (auto& m : rack.getModWires()) if (m.kind == ModWire::pin && m.dstNode == np->uid && m.index == p.port) w = m.uid;
                return { HitKind::ctrlIn, np->uid, p.port, w };
            }
        }
    }
    // the round handle where a knob's purple ring ends: how far its wire moves it
    for (auto& w : rack.getModWires())
    {
        Point<float> q;
        if (ringEnd (w, q) && q.getDistanceFrom (c) <= 6.0f) return { HitKind::modDot, 0, -1, w.uid };
    }
    // the end of a wire on a knob or on a VST3's parameter
    if (rack.learningMacro.load() < 0)
    {
        Hit best;
        float bestD = 7.0f / jmin (1.0f, rack.viewZoom);
        for (auto& w : rack.getModWires())
        {
            Point<float> a, b;
            if (w.kind == ModWire::pin || ! modEnds (w, a, b)) continue;
            if (const float d = b.getDistanceFrom (c); d <= (w.kind == ModWire::plugin ? jmin (bestD, 5.5f) : bestD)) { bestD = d; best = { HitKind::modEnd, w.dstNode, w.index, w.uid }; }
        }
        if (best.kind != HitKind::none) return best;
    }
    auto nearestMod = [&]() -> Hit
    {
        for (auto& w : rack.getModWires())
        {
            Point<float> a, b, near;
            if (! modEnds (w, a, b)) continue;
            bezier (a, b).getNearestPoint (c, near);
            if (near.getDistanceFrom (c) <= 5.0f / jmin (1.0f, rack.viewZoom)) return { HitKind::modWire, 0, -1, w.uid };
        }
        return {};
    };
    for (auto& w : rack.getModWires())
    {
        Point<float> a, b;
        if (! rack.signalOf (w).hasDepth || ! modEnds (w, a, b)) continue;
        const auto path = bezier (a, b);
        if (path.getPointAlongPath (path.getLength() * 0.5f).getDistanceFrom (c) <= 8.0f * dotScale()) return { HitKind::modDot, 0, -1, w.uid };
    }

    for (int i = (int) nodes.size(); --i >= 0;)
    {
        auto& n = *nodes[(size_t) i];
        const auto L = layoutFor (n);
        if (! L.box.contains (c)) continue;
        if (L.power.expanded (3).contains (c)) return { HitKind::power, n.uid };
        if (! L.solo.isEmpty() && L.solo.expanded (2).contains (c))  return { HitKind::solo, n.uid };
        if (L.edit.expanded (2).contains (c))  return { HitKind::edit, n.uid };
        if (L.addLane.contains (c))    return { HitKind::addLane, n.uid };
        if (L.removeLane.contains (c)) return { HitKind::removeLane, n.uid };
        for (size_t p = 0; p < L.params.size(); ++p)
            if (L.params[p].contains (c)) return { HitKind::param, n.uid, (int) p, 0 };
        for (auto& r : L.plugRows) if (r.area.contains (c)) return { HitKind::plugRow, n.uid, r.param };
        if (! L.types.isEmpty() && L.types.contains (c)) return { HitKind::oscType, n.uid, jlimit (0, 2, (int) ((c.x - L.types.getX()) / L.types.getWidth() * 3.0f)) };
        if (! L.play.isEmpty() && L.play.contains (c)) return { HitKind::play, n.uid };
        if (n.type == NodeType::adsr && L.graph.contains (c)) return { HitKind::env, n.uid, envHandleAt (n, L, c) };
        if (NodeSpecs::isSteps (n.type) && L.graph.contains (c)) { bool cell = false; const int k = stepAt (n, L, c, cell); return { HitKind::step, n.uid, k + (cell ? 100 : 0) }; }
        if (NodeSpecs::hasShape (n.type) && L.graph.contains (c)) return { HitKind::shape, n.uid, shapeHandleAt (n, c) };
        if (L.header.contains (c)) return { HitKind::header, n.uid };
        if (const auto m = nearestMod(); m.kind != HitKind::none) return m;
        for (size_t k = 0; k < L.lanes.size(); ++k)
            if (L.lanes[k].contains (c)) return { HitKind::lane, n.uid, (int) k };
        return { HitKind::node, n.uid };
    }
    if (const auto m = nearestMod(); m.kind != HitKind::none) return m;

    for (auto& w : rack.getWires())
    {
        auto path = wirePath (w);
        if (path.isEmpty()) continue;
        Point<float> gd, pd;
        wireDots (path, gd, pd);
        const float dg = gd.getDistanceFrom (c), dp = pd.getDistanceFrom (c);
        if (jmin (dg, dp) <= 9.0f * dotScale()) return { dg <= dp ? HitKind::wireHandle : HitKind::wirePan, 0, -1, w.uid };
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
namespace
{
    // two thin bars, L above R
    void drawSides (Graphics& g, Rectangle<float> r, float l, float rr, bool backdrop)
    {
        if (backdrop)
        {
            g.setColour (Colour (0xf0202125));
            g.fillRoundedRectangle (r, 4.0f);
            r = r.reduced (5.0f, 3.0f);
        }
        const float h = r.getHeight() * 0.5f;
        for (int c = 0; c < 2; ++c)
        {
            auto row = Rectangle<float> (r.getX(), r.getY() + h * (float) c, r.getWidth(), h);
            g.setColour (Pal::nDim);
            g.setFont (uiFont (9.0f, true));
            g.drawText (c == 0 ? "L" : "R", row.removeFromLeft (10.0f), Justification::centredLeft);
            row = row.withSizeKeepingCentre (row.getWidth(), 4.0f);
            g.setColour (Pal::well);
            g.fillRoundedRectangle (row, 2.0f);
            const float v = c == 0 ? l : rr;
            const float db = Decibels::gainToDecibels (v, -60.0f);
            if (db > -59.0f)
            {
                g.setColour (db > 0.0f ? Pal::danger : Colour (0xff86dc5c));
                g.fillRoundedRectangle (row.withWidth (row.getWidth() * jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f)), 2.0f);
            }
        }
    }
}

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
            auto* d = rack.findNode (w.dstNode);
            const auto col = NodeSpecs::audioColour;
            const bool muted = solo != 0 && d->type == NodeType::audioOut;
            const bool target = snap.wire == w.uid;        // letting go inserts the dragged box here
            const bool hot = hover.wire == w.uid || target;
            const auto path = bezier (a, b);
            const float lvl = levels.count (w.uid) ? levels[w.uid] : 0.0f;

            if (target)
            {
                g.setColour (Colours::white.withAlpha (Pal::light ? 0.9f : 0.35f));
                g.strokePath (path, PathStrokeType (11.0f, PathStrokeType::curved, PathStrokeType::rounded));
            }
            if (Pal::light)
            {
                g.setColour (Colours::black.withAlpha (0.35f));
                g.strokePath (path, PathStrokeType (hot ? 4.6f : 3.8f, PathStrokeType::curved, PathStrokeType::rounded));
            }
            if (lvl > 0.002f && ! muted)
            {
                g.setColour (col.withAlpha (jmin (0.45f, 0.08f + lvl * 0.6f)));
                g.strokePath (path, PathStrokeType (7.0f, PathStrokeType::curved, PathStrokeType::rounded));
            }
            // a wire that's turned down is fainter, so it shows without its dots
            const float loud = w.gainDb() <= -59.9f ? 0.25f : jmap (jlimit (-30.0f, 0.0f, w.gainDb()), -30.0f, 0.0f, 0.45f, 0.92f);
            g.setColour (muted ? col.withAlpha (0.25f) : (hot ? col.brighter (0.4f) : col.withAlpha (loud)));
            g.strokePath (path, PathStrokeType (hot ? 3.0f : 2.2f, PathStrokeType::curved, PathStrokeType::rounded));

            // which channel each end uses, when it isn't both
            auto tag = [&] (Point<float> p, int side)
            {
                if (side == 0) return;
                const auto r = Rectangle<float> (13.0f, 13.0f).withCentre (p);
                g.setColour (NodeSpecs::categoryColour (Category::stereo));
                g.fillRoundedRectangle (r, 3.5f);
                g.setColour (Colours::black);
                g.setFont (uiFont (10.5f, true));
                g.drawText (side == 1 ? "L" : "R", r, Justification::centred);
            };
            tag (path.getPointAlongPath (16.0f), w.srcSide());
            tag (path.getPointAlongPath (path.getLength() - 16.0f), w.dstSide());

            // the two dots, level and balance, only for the wire under the mouse
            if (hover.wire != w.uid || modding || wiring) continue;
            Point<float> gd, pd;
            wireDots (path, gd, pd);
            const float db = w.gainDb(), bal = w.balance(), big = dotScale();
            const bool gainHot = hover.kind == HitKind::wireHandle, panHot = hover.kind == HitKind::wirePan;
            auto dot = [&] (Point<float> p, float r, Colour fill)
            {
                g.setColour (Pal::light ? Colour (0xff26282c) : Pal::bg);
                g.fillEllipse (p.x - r - 2.0f, p.y - r - 2.0f, (r + 2.0f) * 2, (r + 2.0f) * 2);
                g.setColour (fill);
                g.fillEllipse (p.x - r, p.y - r, r * 2, r * 2);
            };
            dot (gd, (gainHot ? 6.0f : 4.5f) * big, std::abs (db) > 0.05f ? col : col.withMultipliedBrightness (0.72f));
            {
                // the balance dot is a little half moon: only the side that plays stays lit
                const auto pink = NodeSpecs::categoryColour (Category::stereo);
                const float r = (panHot ? 6.0f : 4.5f) * big;
                dot (pd, r, pink.withMultipliedBrightness (0.35f));
                Graphics::ScopedSaveState s2 (g);
                const float cut = std::abs (bal) * r;
                g.reduceClipRegion (Rectangle<float> (bal > 0 ? pd.x - r + cut * 1.0f : pd.x - r, pd.y - r, r * 2 - cut, r * 2).toNearestIntEdges());
                g.setColour (std::abs (bal) > 0.005f ? pink : pink.withMultipliedBrightness (0.8f));
                g.fillEllipse (pd.x - r, pd.y - r, r * 2, r * 2);
            }
            String t;
            if (std::abs (db) > 0.05f || gainHot) t = db <= -59.9f ? String ("-inf") : (db > 0 ? "+" : "") + String (db, 1) + " dB";
            if (std::abs (bal) > 0.005f || panHot) t << (t.isEmpty() ? "" : "   ") << NodeSpecs::balanceText (bal * 0.5f + 0.5f);
            const auto mid = (gd + pd) * 0.5f;
            if (hover.kind == HitKind::wire || gainHot || panHot)
            {
                // what's really in this wire, left and right
                const auto lv = sides.count (w.uid) ? sides[w.uid] : std::pair<float, float>();
                drawSides (g, { mid.x - 46.0f, jmax (gd.y, pd.y) + 12.0f * big, 92.0f, 22.0f }, lv.first, lv.second, true);
            }
            if (t.isNotEmpty())
            {
                g.setFont (uiFont (11.0f * big, true));
                const float tw = g.getCurrentFont().getStringWidthFloat (t) + 12.0f * big, th = 15.0f * big;
                const Rectangle<float> tr (mid.x - tw * 0.5f, jmin (gd.y, pd.y) - 9.0f * big - th, tw, th);
                g.setColour (Pal::bg.withAlpha (0.85f));
                g.fillRoundedRectangle (tr, 3.0f);
                g.setColour (Pal::text);
                g.drawText (t, tr, Justification::centred);
            }
        }

        // the connection that letting go would make
        if (snap.srcNode != 0)
        {
            auto* a = rack.findNode (snap.srcNode);
            auto* b = rack.findNode (snap.dstNode);
            if (a != nullptr && b != nullptr)
            {
                const auto pa = layoutFor (*a).freePin (false, snap.srcPort), pb = layoutFor (*b).freePin (true, snap.dstPort);
                const auto path = bezier (pa, pb);
                g.setColour (NodeSpecs::audioColour.withAlpha (0.3f));
                g.strokePath (path, PathStrokeType (9.0f, PathStrokeType::curved, PathStrokeType::rounded));
                Path dashed;
                const float dashes[] = { 6.0f, 5.0f };
                PathStrokeType (2.4f).createDashedStroke (dashed, path, dashes, 2);
                g.setColour (NodeSpecs::audioColour);
                g.fillPath (dashed);
            }
        }

        // nodes
        for (auto& n : rack.getNodes())
            drawNode (g, *n, layoutFor (*n));

        drawModWires (g);

        // wire being drawn
        if (wiring)
        {
            if (auto* n = rack.findNode (wireNode))
            {
                const auto L = layoutFor (*n);
                const auto p = L.freePin (! wiringFromOutput, wirePort);
                const auto path = wiringFromOutput ? bezier (p, wireEnd) : bezier (wireEnd, p);
                g.setColour (NodeSpecs::audioColour.withAlpha (0.9f));
                g.strokePath (path, PathStrokeType (2.2f, PathStrokeType::curved, PathStrokeType::rounded));
                g.fillEllipse (wireEnd.x - 4, wireEnd.y - 4, 8, 8);
            }
        }
        drawSideChoice (g);
        if (lasso)
        {
            const Rectangle<float> r (lassoStart, lassoEnd);
            g.setColour (Pal::accent.withAlpha (0.12f));
            g.fillRect (r);
            g.setColour (Pal::accent.withAlpha (0.9f));
            g.drawRect (r, 1.2f / rack.viewZoom);
        }
    }

    // overlays
    g.setFont (uiFont (12.5f));
    const int learn = rack.learningMacro.load();
    const bool flashing = message.isNotEmpty() && Time::getMillisecondCounter() < messageUntil;
    String text = flashing ? message : hint;
    if (learn >= 0)
        text = "Learning " + rack.macro (learn).name + ": move a control in a plugin window, or click a knob here. Esc cancels.";
    if (rack.learning.load()) text = "Move the knob you want in the plugin's window. Esc cancels.";
    if (text.isNotEmpty())
    {
        auto r = getLocalBounds().removeFromBottom (28).reduced (10, 4);
        g.setColour (Pal::bg.withAlpha (0.85f));
        g.fillRoundedRectangle (r.toFloat().withWidth (jmin ((float) r.getWidth() - 270.0f, g.getCurrentFont().getStringWidthFloat (text) + 16.0f)).translated (-6.0f, 0.0f), 4.0f);
        g.setColour (learn >= 0 || rack.learning.load() || flashing ? Pal::accent : Pal::dim);
        g.drawText (text, r, Justification::centredLeft);
    }
    {
        const double ms = proc.getLatencySamples() * 1000.0 / proc.rate();
        auto r = getLocalBounds().removeFromBottom (28).reduced (12, 4);
        g.setColour (Pal::dim);
        const String lat = "Latency " + String (ms, 1) + " ms";
        g.drawText (lat, r, Justification::centredRight);
        const char* names[] = { "Off", "2x", "4x", "8x" };
        const String q = "Quality " + String (names[rack.quality.live.load()]) + " / " + names[rack.quality.render.load()];
        const int qw = (int) g.getCurrentFont().getStringWidthFloat (q) + 14;
        qualityArea = { r.getRight() - 100 - qw, r.getY() - 1, qw, r.getHeight() + 2 };
        g.setColour (qualityArea.toFloat().contains (lastMouse) && isMouseOver() ? Pal::btnOver : Pal::btn);
        g.fillRoundedRectangle (qualityArea.toFloat(), 4.0f);
        g.setColour (Pal::dim);
        g.drawText (q, qualityArea, Justification::centred);
    }
    if (const int s = rack.anySolo())
        if (auto* n = rack.findNode (s))
        {
            auto r = getLocalBounds().removeFromTop (30).withSizeKeepingCentre (380, 24).translated (0, 8).toFloat();
            g.setColour (Pal::solo.withAlpha (0.95f));
            g.fillRoundedRectangle (r, 12.0f);
            g.setColour (Colours::black);
            g.setFont (uiFont (12.5f, true));
            g.drawText ("SOLO: you only hear \"" + n->title() + "\"", r, Justification::centred);
        }
}

void Canvas::drawKnob (Graphics& g, Rectangle<float> r, float norm, const ParamSpec& ps, Colour col, bool hot, bool learn)
{
    const bool simple = Pal::knobStyle == 4;
    g.setFont (uiFont (simple ? 10.5f : 10.0f, true));
    g.setColour (Pal::nDim);
    g.drawText (simple ? ps.name : ps.name.toUpperCase(), r.withHeight (12.0f), Justification::centred);

    const auto c = Point<float> (r.getCentreX(), r.getY() + 12.0f + 16.0f);
    const float rad = 13.0f;
    const float start = MathConstants<float>::pi * 1.25f, end = MathConstants<float>::pi * 2.75f;
    const float ang = start + norm * (end - start);

    if (learn)
    {
        g.setColour (Pal::solo.withAlpha (0.25f));
        g.fillEllipse (c.x - rad - 5, c.y - rad - 5, (rad + 5) * 2, (rad + 5) * 2);
    }
    Path track;
    track.addCentredArc (c.x, c.y, rad, rad, 0, start, end, true);
    g.setColour (Pal::nFaint);
    g.strokePath (track, PathStrokeType (2.5f, PathStrokeType::curved, PathStrokeType::rounded));
    Path arc;
    arc.addCentredArc (c.x, c.y, rad, rad, 0, start, ang, true);
    g.setColour (col);
    g.strokePath (arc, PathStrokeType (2.5f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (Pal::knob);
    g.fillEllipse (c.x - 9, c.y - 9, 18, 18);
    if (simple)
    {
        const auto h = c.getPointOnCircumference (rad, ang);
        g.setColour (Pal::node);
        g.fillEllipse (h.x - 5.5f, h.y - 5.5f, 11.0f, 11.0f);
        g.setColour (col);
        g.fillEllipse (h.x - 4.0f, h.y - 4.0f, 8.0f, 8.0f);
    }
    else
    {
        g.setColour (Pal::nText);
        g.drawLine (Line<float> (c.getPointOnCircumference (3.0f, ang), c.getPointOnCircumference (8.5f, ang)), 2.0f);
    }

    g.setFont (uiFont (10.0f, hot));
    g.setColour (hot ? col : Pal::nDim);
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
    const bool simple = Pal::knobStyle == 4;
    g.setColour (sel || simple ? col.withMultipliedAlpha (simple && dim ? 0.4f : 1.0f) : Pal::nodeEdge);
    g.drawRoundedRectangle (L.box, 6.0f, sel ? (simple ? 2.4f : 1.6f) : simple ? 1.3f : 1.0f);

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
        g.setColour (dim ? Pal::nFaint : col);
        Path pw;
        pw.addCentredArc (pr.getCentreX(), pr.getCentreY() + 0.5f, 5.0f, 5.0f, 0.0f, 0.6f, MathConstants<float>::twoPi - 0.6f, true);
        g.strokePath (pw, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));
        g.drawLine (pr.getCentreX(), pr.getY() - 0.5f, pr.getCentreX(), pr.getCentreY(), 1.6f);

        if (auto* s0 = dynamic_cast<SoundProcessor*> (n.util))
        {
            // yellow while it waits for its start, green while it plays
            const int p = s0->playing.load();
            g.setColour (p == 2 ? Colour (0xff86dc5c) : p == 1 ? NodeSpecs::signalColour (Signal::trigger) : Pal::soloOff);
            g.fillEllipse (L.solo.getX() - 14.0f, L.solo.getCentreY() - 3.5f, 7.0f, 7.0f);
        }
        if (! L.solo.isEmpty()) {
        g.setColour (n.soloed ? Pal::solo : Pal::soloOff);
        g.fillRoundedRectangle (L.solo, 3.0f);
        g.setColour (n.soloed ? Colours::black : Pal::nDim);
        g.setFont (uiFont (11.0f, true));
        g.drawText ("S", L.solo, Justification::centred);
        }
    }
    if (! L.edit.isEmpty() && n.plugin != nullptr)
    {
        const auto er = L.edit.reduced (2.5f);
        g.setColour (hover.kind == HitKind::edit && hover.node == n.uid ? Pal::nText : Pal::nDim);
        g.drawRoundedRectangle (er, 2.0f, 1.3f);
        g.fillRect (er.getX(), er.getY(), er.getWidth(), 3.0f);
    }

    if (n.type == NodeType::plugin)
    {
        g.setFont (uiFont (10.5f));
        g.setColour (n.missing ? Pal::danger : (n.plugin == nullptr ? col.withAlpha (0.8f) : Pal::nDim));
        g.drawText (n.plugin == nullptr && ! n.missing ? String ("Double-click to load a plugin") : n.subtitle(),
                    n.hasSidechain() ? L.body.withHeight (portRow).withTrimmedLeft (24.0f) : L.body.withHeight (portRow), Justification::centred, true);
    }

    if (n.type == NodeType::audioIn || n.type == NodeType::audioOut)
    {
        const size_t k = n.type == NodeType::audioIn ? 0 : 2;
        drawSides (g, { L.box.getX() + 12.0f, L.box.getBottom() - 23.0f, L.box.getWidth() - 24.0f, 16.0f }, ioLevels[k], ioLevels[k + 1], false);
    }
    if (n.isMono())
    {
        auto r = Rectangle<float> (L.box.getCentreX() - 22.0f, L.box.getBottom() - 17.0f, 44.0f, 12.0f);
        g.setColour (Pal::solo.withAlpha (0.9f));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (Colours::black);
        g.setFont (uiFont (9.0f, true));
        g.drawText ("MONO", r, Justification::centred);
    }

    // pins: one per wire, plus a free one at the end of each port
    auto drawPins = [&] (const std::vector<Layout::Pin>& pins, bool input)
    {
        const auto pinCol = NodeSpecs::audioColour;
        const bool showNames = (n.type == NodeType::plugin ? input && n.hasSidechain() : (input ? s.inputs : s.outputs).size() > 1) || n.type == NodeType::sidechain || n.type == NodeType::audioIn || n.type == NodeType::audioOut;
        const bool target = wiring && (wiringFromOutput == input) && wireNode != n.uid;
        for (auto& pin : pins)
        {
            const auto p = pin.pos;
            const bool hot = hover.kind == (input ? HitKind::inPort : HitKind::outPort) && hover.node == n.uid
                             && hover.index == pin.port && (wiring || hover.wire == pin.wire);
            if (hot || (target && pin.wire == 0))
            {
                g.setColour (pinCol.withAlpha (hot ? 0.45f : 0.2f));
                g.fillEllipse (p.x - 9.0f, p.y - 9.0f, 18.0f, 18.0f);
            }
            g.setColour (Pal::light ? Colour (0xff1b1c1f) : Pal::bg);
            g.fillEllipse (p.x - 5.5f, p.y - 5.5f, 11, 11);
            g.setColour (pin.wire != 0 ? pinCol : pinCol.withMultipliedBrightness (0.85f));
            if (pin.wire != 0) g.fillEllipse (p.x - 3.5f, p.y - 3.5f, 7, 7);
            g.drawEllipse (p.x - 4.5f, p.y - 4.5f, 9, 9, hot ? 2.0f : 1.3f);
            if (showNames && pin.first && ! (input && n.type == NodeType::mixer))
            {
                g.setColour (Pal::nDim);
                g.setFont (uiFont (10.5f, true));
                if (input) g.drawText (n.portName (input, pin.port), Rectangle<float> (p.x + 9, p.y - 8, 60, 16), Justification::centredLeft);
                else       g.drawText (n.portName (input, pin.port), Rectangle<float> (p.x - 69, p.y - 8, 60, 16), Justification::centredRight);
            }
        }
    };
    drawPins (L.ins, true);
    drawPins (L.outs, false);
    auto drawCtrl = [&] (const std::vector<Layout::CtrlPin>& pins, bool input)
    {
        const auto& names = input ? s.ctrlIns : s.ctrlOuts;
        for (auto& pin : pins)
        {
            const auto p = pin.pos;
            const auto c = NodeSpecs::signalColour (names[(size_t) pin.port].signal);
            bool wired = pin.wire != 0;
            if (input) for (auto& w : rack.getModWires()) if (w.kind == ModWire::pin && w.dstNode == n.uid && w.index == pin.port) wired = true;
            const bool hot = hover.kind == (input ? HitKind::ctrlIn : HitKind::ctrlOut) && hover.node == n.uid && hover.index == pin.port && (input || modding || hover.wire == pin.wire);
            const bool fits = modding && (modFromInput ? ! input && rack.canMod (n.uid, pin.port, modNode, modKind, modPort, modHeld) : input && rack.canMod (modNode, modPort, n.uid, ModWire::pin, pin.port, modHeld));
            const bool over = input && modding && modOver.node == n.uid && modOver.kind == ModWire::pin && modOver.index == pin.port;
            if (hot || fits) { g.setColour (c.withAlpha (hot || over ? 0.5f : 0.22f)); g.fillEllipse (p.x - 9.0f, p.y - 9.0f, 18.0f, 18.0f); }
            g.setColour (Pal::light ? Colour (0xff1b1c1f) : Pal::bg);
            g.fillEllipse (p.x - 5.5f, p.y - 5.5f, 11, 11);
            g.setColour (c);
            if (wired) g.fillEllipse (p.x - 3.5f, p.y - 3.5f, 7, 7);
            g.drawEllipse (p.x - 4.5f, p.y - 4.5f, 9, 9, hot ? 2.0f : 1.3f);
            if (! pin.first) continue;
            g.setColour (Pal::nDim);
            g.setFont (uiFont (10.5f, true));
            if (input) g.drawText (names[(size_t) pin.port].name, Rectangle<float> (p.x + 9, p.y - 8, 50, 16), Justification::centredLeft);
            else       g.drawText (names[(size_t) pin.port].name, Rectangle<float> (p.x - 59, p.y - 8, 50, 16), Justification::centredRight);
        }
    };
    drawCtrl (L.ctrlIns, true);
    drawCtrl (L.ctrlOuts, false);
    if (n.type == NodeType::ramp && n.util != nullptr) drawRamp (g, n, L, dim ? col.withAlpha (0.4f) : col);
    else if (n.type == NodeType::lfo && n.util != nullptr) drawLfo (g, n, L, dim ? col.withAlpha (0.4f) : col);
    else if (n.type == NodeType::adsr && n.util != nullptr) drawAdsr (g, n, L, dim ? col.withAlpha (0.4f) : col);
    else if (NodeSpecs::isSteps (n.type) && n.util != nullptr) drawSteps (g, n, L, dim ? col.withAlpha (0.4f) : col);
    else if (s.category == Category::sound && ! L.graph.isEmpty() && n.util != nullptr) drawWave (g, n, L.graph, dim ? col.withAlpha (0.4f) : col);
    drawPlugRows (g, n, L);

    // params
    if (n.type == NodeType::mixer && n.util != nullptr)          drawMixer (g, n, L, dim ? col.withAlpha (0.4f) : col);
    else if (n.type == NodeType::multiband && n.util != nullptr) drawBands (g, n, L, dim ? col.withAlpha (0.4f) : col);

    if (! L.types.isEmpty())
    {
        // which oscillator this is: a click swaps it, the settings and wires stay
        const NodeType kinds[] = { NodeType::oscSaw, NodeType::oscTriangle, NodeType::oscSquare };
        g.setColour (Pal::well);
        g.fillRoundedRectangle (L.types, 4.0f);
        g.setFont (uiFont (10.5f, true));
        const float tw = L.types.getWidth() / 3.0f;
        for (int k = 0; k < 3; ++k)
        {
            const auto r = Rectangle<float> (L.types.getX() + tw * (float) k, L.types.getY(), tw, L.types.getHeight()).reduced (1.5f);
            const bool on = kinds[k] == n.type, hot = hover.kind == HitKind::oscType && hover.node == n.uid && hover.index == k;
            if (on) { g.setColour (col.withAlpha (dim ? 0.35f : simple ? 1.0f : 0.85f)); g.fillRoundedRectangle (r, 3.0f); }
            g.setColour (on ? Colours::black : hot ? Pal::nText : Pal::nDim);
            g.drawText (NodeSpecs::get (kinds[k]).name, r, Justification::centred);
        }
    }
    if (n.type == NodeType::sidechain && n.util != nullptr && ! L.graph.isEmpty())
        drawTrackLevel (g, static_cast<SidechainProcessor*> (n.util)->levelNow.load(), n.util->norm[NodeSpecs::scThreshold].load(), L.graph, dim ? col.withAlpha (0.4f) : col);

    if (n.util != nullptr && n.type != NodeType::plugin)
    {
        const bool learning = rack.learningMacro.load() >= 0;
        for (size_t i = 0; i < s.params.size(); ++i)
        {
            const auto& ps = s.params[i];
            const auto r = L.params[i];
            if (r.isEmpty() || ps.kind == ParamKind::hidden) continue;
            if (modding && ! modFromInput && rack.canMod (modNode, modPort, n.uid, ModWire::knob, (int) i, modHeld))
            {
                // knobs a wire can be dropped on light up
                const bool over = modOver.node == n.uid && modOver.kind == ModWire::knob && modOver.index == (int) i;
                g.setColour (NodeSpecs::signalColour (Signal::modulation).withAlpha (over ? 0.45f : 0.14f));
                g.fillRoundedRectangle (r.reduced (1.0f), 6.0f);
            }
            drawRing (g, n, (int) i, ps, r);
            if (ps.kind != ParamKind::automatic && ps.kind != ParamKind::field && ps.kind != ParamKind::menu) continue;      // drawn above
            const float v = n.util->norm[i].load();
            const bool hot = (hover.kind == HitKind::param && hover.node == n.uid && hover.index == (int) i)
                          || (down.kind == HitKind::param && down.node == n.uid && down.index == (int) i && dragging);
            if (ps.kind == ParamKind::menu)
            {
                if ((int) i == NodeSpecs::sScale)
                {
                    g.setColour (Pal::nDim);
                    g.setFont (uiFont (10.5f, true));
                    g.drawText (ps.name, Rectangle<float> (L.box.getX() + 10.0f, r.getY(), r.getX() - L.box.getX() - 12.0f, r.getHeight()), Justification::centredLeft);
                }
                const bool on = (int) i != NodeSpecs::sScale || NodeSpecs::scaleOf (v) > 0;
                g.setColour (hot ? Pal::nodeEdge : Pal::well);
                g.fillRoundedRectangle (r, 4.0f);
                g.setColour (! on ? Pal::nDim : dim ? col.withAlpha (0.5f) : col);
                g.setFont (uiFont (10.5f, true));
                g.drawText (((int) i == NodeSpecs::sRoot && v > 0.04f ? "Root " : "") + ps.toText (v), r.withTrimmedRight (14.0f).withTrimmedLeft (8.0f), Justification::centred, true);
                Path arrow;
                arrow.addTriangle (r.getRight() - 15.0f, r.getCentreY() - 2.0f, r.getRight() - 7.0f, r.getCentreY() - 2.0f, r.getRight() - 11.0f, r.getCentreY() + 3.0f);
                g.fillPath (arrow);
                if (learning) { g.setColour (Pal::solo.withAlpha (0.6f)); g.drawRoundedRectangle (r.expanded (1), 5.0f, 1.0f); }
            }
            else if (ps.kind == ParamKind::field)
            {
                const bool pitch = s.category == Category::sound;
                const auto fc = NodeSpecs::signalColour (pitch ? Signal::pitch : Signal::modulation);
                g.setColour (hot ? Pal::nodeEdge : Pal::well);
                g.fillRoundedRectangle (r, 4.0f);
                g.setColour (dim ? fc.withAlpha (0.5f) : fc);
                g.setFont (uiFont (11.5f, true));
                g.drawText (paramText (n, (int) i), r, Justification::centred);
                if (learning) { g.setColour (Pal::solo.withAlpha (0.6f)); g.drawRoundedRectangle (r.expanded (1), 5.0f, 1.0f); }
            }
            else if (ps.steps == 0)
            {
                if (n.type == NodeType::lfo && (int) i == NodeSpecs::lDelay)
                {
                    auto inUnit = ps;
                    const bool ms = n.util->norm[NodeSpecs::lDelayMs].load() > 0.5f;
                    inUnit.toText = [ms] (float x) { return NodeSpecs::delayText (x, ms); };
                    drawKnob (g, r, v, inUnit, dim ? col.withAlpha (0.4f) : col, hot, learning);
                }
                else drawKnob (g, r, v, ps, dim ? col.withAlpha (0.4f) : col, hot, learning);
            }
            else
            {
                const int nSeg = ps.choices.size();
                const int cur = jlimit (0, nSeg - 1, (int) std::round (v * (float) (nSeg - 1)));
                const float sw = r.getWidth() / (float) nSeg;
                if (s.category == Category::sound || NodeSpecs::hasShape (n.type) || n.type == NodeType::adsr || NodeSpecs::isSteps (n.type))
                {
                    g.setColour (Pal::nDim);
                    g.setFont (uiFont (10.5f, true));
                    g.drawText (ps.name, Rectangle<float> (L.box.getX() + 10.0f, r.getY(), r.getX() - L.box.getX() - 12.0f, r.getHeight()), Justification::centredLeft);
                }
                g.setColour (Pal::well);
                g.fillRoundedRectangle (r, 4.0f);
                for (int k = 0; k < nSeg; ++k)
                {
                    auto sr = Rectangle<float> (r.getX() + sw * (float) k, r.getY(), sw, r.getHeight()).reduced (1.5f);
                    if (k == cur)
                    {
                        g.setColour (col.withAlpha (dim ? 0.35f : simple ? 1.0f : 0.85f));
                        g.fillRoundedRectangle (sr, 3.0f);
                    }
                    g.setColour (k == cur ? Colours::black : Pal::nDim);
                    g.setFont (uiFont (10.5f, true));
                    g.drawText (ps.choices[k], sr, Justification::centred);
                }
                if (learning)
                {
                    g.setColour (Pal::solo.withAlpha (0.6f));
                    g.drawRoundedRectangle (r.expanded (2), 5.0f, 1.0f);
                }
            }
        }
    }
}

//==============================================================================
void Canvas::drawMixer (Graphics& g, const RackNode& n, const Layout& L, Colour col)
{
    const bool learning = rack.learningMacro.load() >= 0;
    const auto pink = NodeSpecs::categoryColour (Category::stereo);
    const auto m = meters.find (n.uid);
    for (int ch = 0; ch < (int) L.lanes.size(); ++ch)
    {
        const auto lane = L.lanes[(size_t) ch];
        const int pg = NodeSpecs::mixerParam (ch, 0), pb = pg + 1, po = pg + 2;
        const bool on = n.util->norm[(size_t) po].load() > 0.5f && n.portInUse (true, ch);
        if (ch > 0)
        {
            g.setColour (Pal::nodeEdge.withAlpha (0.45f));
            g.fillRect (lane.getX() + 12.0f, lane.getY() - 0.5f, lane.getWidth() - 24.0f, 1.0f);
        }
        auto hot = [&] (int p) { return (hover.kind == HitKind::param && hover.node == n.uid && hover.index == p) || (dragging && down.kind == HitKind::param && down.node == n.uid && down.index == p); };

        // number = on/off
        const auto b = L.params[(size_t) po];
        const bool waits = n.util->ctrlWired[0].load();
        const float open = waits ? n.util->channelOpen[(size_t) ch].load() : 1.0f;        // lit while the LFO lets it through
        g.setColour (Pal::well);
        g.fillRoundedRectangle (b, 4.0f);
        if (on) { g.setColour (col.withMultipliedAlpha (0.35f + 0.65f * open)); g.fillRoundedRectangle (b, 4.0f); }
        if (hot (po)) { g.setColour (Pal::nText.withAlpha (0.6f)); g.drawRoundedRectangle (b, 4.0f, 1.0f); }
        g.setColour (on ? Colours::black : Pal::nDim);
        g.setFont (uiFont (12.0f, true));
        g.drawText (String (ch + 1), b, Justification::centred);

        // fader, with the channel's level inside the track
        const float alpha = on ? 1.0f : 0.35f;
        {
            const auto r = L.params[(size_t) pg];
            const float v = n.util->norm[(size_t) pg].load(), y = r.getCentreY();
            const float x0 = r.getX() + 6.0f, x1 = r.getRight() - 6.0f, hx = x0 + v * (x1 - x0);
            g.setColour (Pal::well);
            g.fillRoundedRectangle (x0 - 3.0f, y - 3.0f, x1 - x0 + 6.0f, 6.0f, 3.0f);
            const float zero = x0 + (60.0f / 72.0f) * (x1 - x0);
            g.fillRect (zero - 0.5f, y - 7.0f, 1.0f, 14.0f);
            g.setColour (col.withMultipliedAlpha (0.45f * alpha));
            g.fillRoundedRectangle (x0 - 3.0f, y - 3.0f, hx - x0 + 3.0f, 6.0f, 3.0f);
            if (m != meters.end() && m->second[(size_t) ch] > 0.001f)
            {
                const float db = Decibels::gainToDecibels (m->second[(size_t) ch], -60.0f);
                g.setColour (db > 0.0f ? Pal::danger : Colour (0xff86dc5c));
                g.fillRoundedRectangle (x0 - 1.0f, y - 1.25f, jlimit (0.0f, x1 - x0, (db + 60.0f) / 72.0f * (x1 - x0)), 2.5f, 1.25f);
            }
            const float rr = hot (pg) ? 6.5f : 5.5f;
            g.setColour (Pal::node);
            g.fillEllipse (hx - rr - 1.5f, y - rr - 1.5f, rr * 2 + 3.0f, rr * 2 + 3.0f);
            g.setColour (col.withMultipliedAlpha (on ? 1.0f : 0.5f));
            g.fillEllipse (hx - rr, y - rr, rr * 2, rr * 2);
            if (learning) { g.setColour (Pal::solo.withAlpha (0.6f)); g.drawRoundedRectangle (r, 5.0f, 1.0f); }
        }
        // balance, drawn from the centre
        {
            const auto r = L.params[(size_t) pb];
            const float v = n.util->norm[(size_t) pb].load(), y = r.getCentreY();
            const float x0 = r.getX() + 6.0f, x1 = r.getRight() - 6.0f, hx = x0 + v * (x1 - x0), mid = (x0 + x1) * 0.5f;
            g.setColour (Pal::well);
            g.fillRoundedRectangle (x0 - 3.0f, y - 3.0f, x1 - x0 + 6.0f, 6.0f, 3.0f);
            g.fillRect (mid - 0.5f, y - 7.0f, 1.0f, 14.0f);
            g.setColour (pink.withAlpha (0.5f * alpha));
            g.fillRect (jmin (mid, hx), y - 1.5f, std::abs (hx - mid), 3.0f);
            const float rr = hot (pb) ? 6.5f : 5.5f;
            g.setColour (Pal::node);
            g.fillEllipse (hx - rr - 1.5f, y - rr - 1.5f, rr * 2 + 3.0f, rr * 2 + 3.0f);
            g.setColour (pink.withAlpha (on ? 1.0f : 0.5f));
            g.fillEllipse (hx - rr, y - rr, rr * 2, rr * 2);
            if (learning) { g.setColour (Pal::solo.withAlpha (0.6f)); g.drawRoundedRectangle (r, 5.0f, 1.0f); }
        }
        for (int p : { pg, pb })
            if (hot (p))
            {
                const auto r = L.params[(size_t) p];
                const auto t = n.spec().params[(size_t) p].toText (n.util->norm[(size_t) p].load());
                auto tr = Rectangle<float> (r.getCentreX() - 30.0f, r.getY() - 11.0f, 60.0f, 14.0f);
                g.setColour (Pal::well.withAlpha (0.95f));
                g.fillRoundedRectangle (tr, 3.0f);
                g.setColour (Pal::nText);
                g.setFont (uiFont (10.5f, true));
                g.drawText (t, tr, Justification::centred);
            }
    }

    auto small = [&] (Rectangle<float> r, const char* t, HitKind k)
    {
        if (r.isEmpty()) return;
        g.setColour (hover.kind == k && hover.node == n.uid ? Pal::nodeEdge : Pal::well);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (Pal::nText);
        g.setFont (uiFont (14.0f, true));
        g.drawText (t, r, Justification::centred);
    };
    small (L.removeLane, "-", HitKind::removeLane);
    small (L.addLane, "+", HitKind::addLane);
    const auto foot = Rectangle<float> (L.box.getX(), L.box.getBottom() - 51.0f, L.box.getWidth(), 18.0f);
    g.setColour (Pal::nDim);
    g.setFont (uiFont (10.0f, true));
    const bool simple = Pal::knobStyle == 4;
    auto label = [&] (const char* t, float at, float width) { g.drawText (simple ? String (t) : String (t).toUpperCase(), foot.withX (L.box.getX() + at).withWidth (width), Justification::centred); };
    label ("Gain", 78.0f, 80.0f);
    label ("Pan", 183.0f, 80.0f);
    if (n.util->ctrlWired[0].load()) { label ("At", 274.0f, 50.0f); label ("Fade", 330.0f, 56.0f); }
    else
    {
        g.setColour (Pal::nDim.withAlpha (0.7f));
        g.setFont (uiFont (10.5f));
        g.drawText ("an LFO here opens the channels in turn", Rectangle<float> (L.box.getX() + 40.0f, L.ctrlIns[0].pos.y - 8.0f, L.box.getWidth() - 50.0f, 16.0f), Justification::centredLeft);
    }
}

void Canvas::drawBands (Graphics& g, const RackNode& n, const Layout& L, Colour col)
{
    const auto r = L.graph;
    const int bands = NodeSpecs::bandCount (n.util->norm[0].load());
    const bool learning = rack.learningMacro.load() >= 0;
    g.setColour (Pal::well);
    g.fillRoundedRectangle (r, 5.0f);

    std::vector<int> xs;
    for (int p = 1; p <= 3; ++p) if (NodeSpecs::xoverUsed (p, bands)) xs.push_back (p);
    std::vector<double> f;
    for (int p : xs) f.push_back (NodeSpecs::xoverHz (n.util->norm[(size_t) p].load()));

    // response of each band (Linkwitz-Riley, 24 dB)
    auto lp = [] (double hz, double fc) { const double q = std::pow (hz / fc, 4.0); return 1.0 / (1.0 + q); };
    const float floorY = r.getBottom() - 2.0f, topY = r.getY() + 14.0f;
    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (r.getSmallestIntegerContainer());
    for (int b = 0; b <= (int) f.size(); ++b)
    {
        Path p;
        for (float x = r.getX(); x <= r.getRight() + 1.0f; x += 2.0f)
        {
            const double hz = NodeSpecs::xoverHz ((x - r.getX()) / r.getWidth());
            double a = 1.0;
            if (b > 0) a *= 1.0 - lp (hz, f[(size_t) b - 1]);
            if (b < (int) f.size()) a *= lp (hz, f[(size_t) b]);
            const float db = (float) Decibels::gainToDecibels (a, -36.0);
            const float y = jmap (db, -36.0f, 0.0f, floorY, topY);
            if (x <= r.getX()) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        const auto c = col.withMultipliedBrightness (0.6f + 0.4f * (float) b / (float) f.size());
        g.setColour (c);
        g.strokePath (p, PathStrokeType (1.6f));
        p.lineTo (r.getRight() + 2.0f, floorY + 4.0f); p.lineTo (r.getX(), floorY + 4.0f); p.closeSubPath();
        g.setColour (c.withMultipliedAlpha (0.16f));
        g.fillPath (p);
    }
    float lastRight = r.getX();
    for (int p : xs)
    {
        const auto h = L.params[(size_t) p];
        const float x = h.getCentreX(), y = r.getCentreY() + 6.0f;
        const bool hot = (hover.kind == HitKind::param && hover.node == n.uid && hover.index == p) || (dragging && down.kind == HitKind::param && down.node == n.uid && down.index == p);
        g.setColour (Pal::nText.withAlpha (hot ? 0.8f : 0.35f));
        g.fillRect (x - 0.5f, topY - 1.0f, 1.0f, floorY - topY);
        const float rr = hot ? 6.5f : 5.5f;
        g.setColour (Pal::well);
        g.fillEllipse (x - rr - 1.5f, y - rr - 1.5f, rr * 2 + 3, rr * 2 + 3);
        g.setColour (learning ? Pal::solo : col);
        g.fillEllipse (x - rr, y - rr, rr * 2, rr * 2);
        const float hz = NodeSpecs::xoverHz (n.util->norm[(size_t) p].load());
        g.setFont (uiFont (10.0f, hot));
        g.setColour (hot ? Pal::nText : Pal::nDim);
        auto tr = Rectangle<float> (jlimit (lastRight, r.getRight() - 46.0f, x - 23.0f), r.getY() + 1.0f, 46.0f, 12.0f);
        g.drawText (NodeSpecs::hzText (hz), tr, Justification::centred);
        lastRight = tr.getRight();
    }
}

//==============================================================================
String Canvas::paramText (const RackNode& n, int i) const
{
    if (n.type == NodeType::mixer && i >= 25 && i < 25 + NodeSpecs::mixerMaxChannels)
        return String (roundToInt (NodeSpecs::enterAt (n.util->norm[(size_t) i].load(), i - 25, NodeSpecs::mixerChannels (n.util->norm[0].load())) * 100.0f)) + " %";
    return n.spec().params[(size_t) i].toText (n.util->norm[(size_t) i].load());
}

// Coloured ring: how far the wires move a knob, and where it is right now
void Canvas::drawRing (Graphics& g, const RackNode& n, int p, const ParamSpec& ps, Rectangle<float> r)
{
    if ((n.util->modMask.load() >> p & 1) == 0) return;
    float lo = 0.0f, hi = 0.0f;
    Signal sig = Signal::modulation;
    for (auto& w : rack.getModWires())
        if (w.kind == ModWire::knob && w.dstNode == n.uid && w.index == p)
        {
            const float d = w.amount();
            sig = rack.signalOf (w).signal;
            if (sig == Signal::pitch) { lo -= std::abs (d) * 0.3f; hi += std::abs (d) * 0.3f; }
            else if (rack.signalOf (w).bothWays) { lo -= std::abs (d); hi += std::abs (d); }
            else (d < 0 ? lo : hi) += d;
        }
    const float v = n.util->norm[(size_t) p].load(), now = n.util->modNow[(size_t) p].load();
    const float a = jlimit (0.0f, 1.0f, v + lo), b = jlimit (0.0f, 1.0f, v + hi);
    const auto c = NodeSpecs::signalColour (sig);
    if (ps.kind == ParamKind::automatic && ps.steps == 0)
    {
        const auto m = Point<float> (r.getCentreX(), r.getY() + 28.0f);
        const float s = MathConstants<float>::pi * 1.25f, span = MathConstants<float>::pi * 1.5f;
        Path arc;
        arc.addCentredArc (m.x, m.y, 17.5f, 17.5f, 0.0f, s + a * span, s + b * span, true);
        g.setColour (c.withAlpha (0.85f));
        g.strokePath (arc, PathStrokeType (2.2f, PathStrokeType::curved, PathStrokeType::rounded));
        for (auto& w : rack.getModWires())
            if (Point<float> e; w.dstNode == n.uid && w.index == p && ringEnd (w, e))
            {
                const bool hot = hover.kind == HitKind::modDot && hover.wire == w.uid;
                const float hr = hot ? 4.6f : 3.6f;
                g.setColour (Pal::node);
                g.fillEllipse (e.x - hr - 1.2f, e.y - hr - 1.2f, hr * 2 + 2.4f, hr * 2 + 2.4f);
                g.setColour (c);
                g.fillEllipse (e.x - hr, e.y - hr, hr * 2, hr * 2);
            }
        const auto q = m.getPointOnCircumference (17.5f, s + now * span);
        g.setColour (Colours::white);
        g.fillEllipse (q.x - 2.0f, q.y - 2.0f, 4.0f, 4.0f);
    }
    else if (ps.kind == ParamKind::slider || ps.kind == ParamKind::balance)
    {
        const float x0 = r.getX() + 6.0f, w = r.getWidth() - 12.0f, y = r.getBottom() - 2.0f;
        g.setColour (c.withAlpha (0.85f));
        g.fillRoundedRectangle (x0 + a * w, y - 1.0f, jmax (2.0f, (b - a) * w), 2.0f, 1.0f);
        g.setColour (Colours::white);
        g.fillEllipse (x0 + now * w - 2.0f, y - 2.0f, 4.0f, 4.0f);
    }
    else
    {
        g.setColour (c.withAlpha (0.85f));
        if (ps.kind == ParamKind::crossover)
        {
            if (auto L = layoutFor (n); ! L.graph.isEmpty())
            {
                const float y = L.graph.getBottom() - 6.0f;
                g.fillRect (L.graph.getX() + a * L.graph.getWidth(), y - 1.0f, (b - a) * L.graph.getWidth(), 2.0f);
                g.setColour (Colours::white);
                g.fillEllipse (L.graph.getX() + now * L.graph.getWidth() - 2.0f, y - 2.0f, 4.0f, 4.0f);
            }
        }
        else g.drawRoundedRectangle (r.expanded (1.0f), 5.0f, 1.2f);
    }
}

void Canvas::drawWave (Graphics& g, const RackNode& n, Rectangle<float> r, Colour col)
{
    using namespace NodeSpecs;
    g.setColour (Pal::well);
    g.fillRoundedRectangle (r, 5.0f);
    auto at = [&] (int p) { return (n.util->modMask.load() >> p & 1) != 0 ? n.util->modNow[(size_t) p].load() : n.util->norm[(size_t) p].load(); };
    const float sh = at (oShape), f = at (oFold), mix = jmin (1.0f, f * 10.0f), gain = MathConstants<float>::halfPi * (1.0f + f * 7.0f);
    const auto in = r.reduced (7.0f, 8.0f);
    Path p;
    const int steps = (int) in.getWidth() * 2;
    for (int i = 0; i <= steps; ++i)
    {
        const double t = (double) i / steps;
        double y;
        if (n.type == NodeType::oscSquare) y = t < 0.03 + 0.94 * sh ? 1.0 : -1.0;
        else
        {
            const double a = 0.02 + 0.96 * sh;
            y = n.type == NodeType::oscSaw ? (t < a ? t / a - 1.0 : (t - a) / (1.0 - a)) : (t < a ? 2.0 * t / a - 1.0 : 1.0 - 2.0 * (t - a) / (1.0 - a));
            y += (std::sin (gain * y) - y) * mix;
        }
        const Point<float> q (in.getX() + (float) t * in.getWidth(), in.getCentreY() - (float) y * in.getHeight() * 0.5f);
        if (i == 0) p.startNewSubPath (q); else p.lineTo (q);
    }
    g.setColour (Pal::nFaint.withAlpha (0.4f));
    g.fillRect (in.getX(), in.getCentreY() - 0.5f, in.getWidth(), 1.0f);
    g.setColour (col);
    g.strokePath (p, PathStrokeType (1.7f, PathStrokeType::mitered, PathStrokeType::rounded));
}

void Canvas::drawRamp (Graphics& g, const RackNode& n, const Layout& L, Colour col)
{
    const auto r = L.graph;
    g.setColour (Pal::well);
    g.fillRoundedRectangle (r, 5.0f);
    const auto in = r.reduced (8.0f, 8.0f);
    g.setColour (Pal::nDim.withAlpha (0.16f));
    for (int k = 1; k < 4; ++k)
    {
        g.fillRect (in.getX(), in.getY() + in.getHeight() * (float) k / 4.0f, in.getWidth(), 1.0f);
        g.fillRect (in.getX() + in.getWidth() * (float) k / 4.0f, in.getY(), 1.0f, in.getHeight());
    }
    const bool mod = (n.util->modMask.load() >> NodeSpecs::rPeak & 1) != 0;
    const float peak = mod ? n.util->modNow[NodeSpecs::rPeak].load() : n.util->norm[NodeSpecs::rPeak].load();
    auto point = [&] (float t) { return Point<float> (in.getX() + t * in.getWidth(), in.getBottom() - ControlProcessor::shapeAt (*n.util, t, peak) * in.getHeight()); };
    Path p;
    for (int i = 0; i <= 372; ++i) { const auto q = point ((float) i / 372.0f); if (i == 0) p.startNewSubPath (q); else p.lineTo (q); }
    Path fill (p);
    fill.lineTo (in.getBottomRight()); fill.lineTo (in.getBottomLeft()); fill.closeSubPath();
    g.setColour (col.withMultipliedAlpha (0.16f));
    g.fillPath (fill);
    g.setColour (col);
    g.strokePath (p, PathStrokeType (1.9f, PathStrokeType::curved, PathStrokeType::rounded));
    if (isDrawn (n)) drawPoints (g, n, L, col);
    const float pos = static_cast<ControlProcessor*> (n.util)->position.load();
    if (pos >= 0.0f)
    {
        const auto q = point (pos);
        g.setColour (Colours::white.withAlpha (0.4f));
        g.fillRect (q.x - 0.5f, in.getY(), 1.0f, in.getHeight());
        g.setColour (Colours::white);
        g.fillEllipse (q.x - 4.0f, q.y - 4.0f, 8.0f, 8.0f);
    }
    if (! n.util->ctrlWired[0].load() && NodeSpecs::rampStart (n.util->norm[NodeSpecs::rStart].load()) == NodeSpecs::startAudio)
    {
        // how loud the track is, and the level that starts the LFO
        drawTrackLevel (g, static_cast<ControlProcessor*> (n.util)->levelNow.load(), n.util->norm[NodeSpecs::rLevel].load(), { in.getX(), r.getBottom() - 6.0f, in.getWidth(), 3.0f }, col);
    }
    drawPlay (g, n, L, col, false);      // try it without a note
}

void Canvas::drawTrackLevel (Graphics& g, float now, float level, Rectangle<float> bar, Colour col)
{
    now = jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (now, -60.0f) + 60.0f) / 60.0f);
    g.setColour (Pal::nDim.withAlpha (0.25f));
    g.fillRoundedRectangle (bar, 1.5f);
    g.setColour (now > level ? col : Pal::nDim);
    g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * now), 1.5f);
    g.setColour (Colours::white);
    g.fillRect (bar.getX() + bar.getWidth() * level - 1.0f, bar.getY() - 2.0f, 2.0f, 7.0f);
}

void Canvas::drawPlay (Graphics& g, const RackNode& n, const Layout& L, Colour col, bool on)
{
    const bool hot = hover.kind == HitKind::play && hover.node == n.uid;
    const auto b = L.play.reduced (4.0f);
    g.setColour (hot ? col.withMultipliedAlpha (0.35f) : Pal::well);
    g.fillEllipse (b);
    g.setColour (col);
    if (on) { g.fillRect (b.withSizeKeepingCentre (10.0f, 10.0f)); return; }
    Path tri;
    tri.addTriangle (b.getCentreX() - 4.0f, b.getCentreY() - 6.0f, b.getCentreX() - 4.0f, b.getCentreY() + 6.0f, b.getCentreX() + 7.0f, b.getCentreY());
    g.fillPath (tri);
}

// the points and bends of a drawn shape
void Canvas::drawPoints (Graphics& g, const RackNode& n, const Layout& L, Colour col)
{
    const auto in = L.graph.reduced (8.0f, 8.0f);
    const auto pts = shapeOf (n);
    const int hotHandle = hover.kind == HitKind::shape && hover.node == n.uid ? hover.index : -1;
    auto at = [&] (float x, float y) { return Point<float> (in.getX() + x * in.getWidth(), in.getBottom() - y * in.getHeight()); };
    for (size_t k = 0; k + 1 < pts.size(); ++k)
        if (pts[k + 1].x - pts[k].x > 0.03f && std::abs (pts[k + 1].y - pts[k].y) > 0.01f)
        {
            const auto q = at ((pts[k].x + pts[k + 1].x) * 0.5f, pts[k].y + (pts[k + 1].y - pts[k].y) * ControlProcessor::bend (0.5f, pts[k].bend));
            const float hr = hotHandle == (int) k * 2 + 1 ? 4.2f : 2.8f;
            g.setColour (Pal::well);
            g.fillEllipse (q.x - hr, q.y - hr, hr * 2, hr * 2);
            g.setColour (col);
            g.drawEllipse (q.x - hr, q.y - hr, hr * 2, hr * 2, 1.3f);
        }
    for (size_t k = 0; k < pts.size(); ++k)
    {
        const auto q = at (pts[k].x, pts[k].y);
        const float hr = hotHandle == (int) k * 2 ? 5.6f : 4.2f;
        g.setColour (Pal::well);
        g.fillEllipse (q.x - hr - 1.2f, q.y - hr - 1.2f, hr * 2 + 2.4f, hr * 2 + 2.4f);
        g.setColour (col);
        g.fillEllipse (q.x - hr, q.y - hr, hr * 2, hr * 2);
    }
}

//==============================================================================
bool Canvas::isDrawn (const RackNode& n) { return n.util != nullptr && NodeSpecs::hasShape (n.type) && n.util->norm[0].load() > (n.type == NodeType::lfo ? 0.92f : 0.84f); }

void Canvas::drawLfo (Graphics& g, const RackNode& n, const Layout& L, Colour col)
{
    using namespace NodeSpecs;
    const auto& lfo = *static_cast<LfoProcessor*> (n.util);
    const auto r = L.graph, in = r.reduced (8.0f, 8.0f);
    auto at = [&] (int p) { return (n.util->modMask.load() >> p & 1) != 0 ? n.util->modNow[(size_t) p].load() : n.util->norm[(size_t) p].load(); };
    const bool both = n.util->norm[lDir].load() > 0.5f;
    g.setColour (Pal::well);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (Pal::nDim.withAlpha (0.16f));
    for (int k = 1; k < 4; ++k)
    {
        g.fillRect (in.getX(), in.getY() + in.getHeight() * (float) k / 4.0f, in.getWidth(), 1.0f);
        g.fillRect (in.getX() + in.getWidth() * (float) k / 4.0f, in.getY(), 1.0f, in.getHeight());
    }
    const float zero = both ? in.getCentreY() : in.getBottom();
    if (both) { g.setColour (Pal::nDim.withAlpha (0.5f)); g.fillRect (in.getX(), zero - 0.5f, in.getWidth(), 1.0f); }

    // one round; Random shows the eight it's in
    const int shape = lfoShape (n.util->norm[lShape].load());
    const float width = at (lWidth), smooth = at (lSmooth);
    const auto now = lfo.roundNow.load();
    const auto first = now - SignalProcessor::wrap (now, 8);
    auto wave = [&] (float t)
    {
        if (shape != lfoRandom) return LfoProcessor::waveAt (*n.util, shape, (double) t, width, smooth, 0);
        const int k = jmin (7, (int) (t * 8.0f));
        return LfoProcessor::waveAt (*n.util, shape, (double) (t * 8.0f - (float) k), width, smooth, first + k);
    };
    Path p;
    const int count = 360;
    float y = wave (0.0f);
    const bool rounds = smooth > 0.005f && shape != lfoRandom && shape != lfoSine;
    if (rounds) for (int i = 0; i < count; ++i) y += (wave ((float) i / (float) count) - y) * (1.0f - std::exp (-1.0f / ((float) count * 0.16f * smooth * smooth)));
    for (int i = 0; i <= count; ++i)
    {
        const float t = (float) i / (float) count, v = wave (jmin (t, 0.99999f));
        y = rounds ? y + (v - y) * (1.0f - std::exp (-1.0f / ((float) count * 0.16f * smooth * smooth))) : v;
        const Point<float> q (in.getX() + t * in.getWidth(), in.getBottom() - y * in.getHeight());
        if (i == 0) p.startNewSubPath (q); else p.lineTo (q);
    }
    Path fill (p);
    fill.lineTo (in.getRight(), zero); fill.lineTo (in.getX(), zero); fill.closeSubPath();
    g.setColour (col.withMultipliedAlpha (0.16f));
    g.fillPath (fill);
    g.setColour (col);
    g.strokePath (p, PathStrokeType (1.9f, PathStrokeType::curved, PathStrokeType::rounded));
    if (isDrawn (n)) drawPoints (g, n, L, col);
    if (const float phase = at (lPhase); phase > 0.003f && shape != lfoRandom)
    {
        // where a round begins
        const float x = in.getX() + phase * in.getWidth();
        Path mark;
        mark.addTriangle (x - 4.0f, r.getY() + 1.0f, x + 4.0f, r.getY() + 1.0f, x, r.getY() + 7.0f);
        g.setColour (NodeSpecs::signalColour (Signal::trigger));
        g.fillPath (mark);
    }
    if (const float pos = lfo.position.load(); pos >= 0.0f)
    {
        const float x = in.getX() + pos * in.getWidth(), v = in.getBottom() - jlimit (0.0f, 1.0f, lfo.outNow.load()) * in.getHeight();
        g.setColour (Colours::white.withAlpha (0.4f));
        g.fillRect (x - 0.5f, in.getY(), 1.0f, in.getHeight());
        g.setColour (Colours::white);
        g.fillEllipse (x - 4.0f, v - 4.0f, 8.0f, 8.0f);
    }
    if (! n.util->ctrlWired[0].load() && fourth (n.util->norm[lRestart].load()) == lfoAudio)
        drawTrackLevel (g, lfo.levelNow.load(), n.util->norm[lLevel].load(), { in.getX(), r.getBottom() - 6.0f, in.getWidth(), 3.0f }, col);
}

//==============================================================================
// Each of attack, decay and release gets up to 29 % of the picture; what's left is the sustain
std::array<Point<float>, 6> Canvas::envHandles (const RackNode& n, Rectangle<float> graph)
{
    using namespace NodeSpecs;
    const auto in = graph.reduced (8.0f, 8.0f);
    auto v = [&] (int p) { return n.util->norm[(size_t) p].load(); };
    const float part = in.getWidth() * 0.29f, x0 = in.getX(), xa = x0 + v (eAttack) * part, xd = xa + v (eDecay) * part;
    const float xs = in.getRight() - part, xr = xs + v (eRelease) * part;
    const float bottom = in.getBottom(), top = in.getY(), ys = bottom - v (eSustain) * in.getHeight();
    auto mid = [&] (float xx0, float y0, float xx1, float y1, int bend) { return Point<float> ((xx0 + xx1) * 0.5f, y0 + (y1 - y0) * ControlProcessor::bend (0.5f, v (bend))); };
    return { Point<float> (xa, top), Point<float> (xd, ys), Point<float> (xr, bottom), mid (x0, bottom, xa, top, eBendA), mid (xa, top, xd, ys, eBendD), mid (xs, ys, xr, bottom, eBendR) };
}

int Canvas::envHandleAt (const RackNode& n, const Layout& L, Point<float> c)
{
    const auto h = envHandles (n, L.graph);
    int best = -1;
    float d = 11.0f;
    for (int k = 0; k < 3; ++k) if (const float e = h[(size_t) k].getDistanceFrom (c); e < d) { d = e; best = k; }
    if (best >= 0) return best;
    d = 9.0f;
    for (int k = 3; k < 6; ++k) if (const float e = h[(size_t) k].getDistanceFrom (c); e < d) { d = e; best = k; }
    return best;
}

void Canvas::envDrag (RackNode& n, int handle, Point<float> c, bool fine)
{
    using namespace NodeSpecs;
    const auto in = layoutFor (n).graph.reduced (8.0f, 8.0f);
    const float part = in.getWidth() * 0.29f, dx = (c.x - dragCanvas.x) / part * (fine ? 0.1f : 1.0f);
    auto set = [&] (int p, float v) { n.util->norm[(size_t) p] = jlimit (0.0f, 1.0f, v); };
    if (handle < 3)
    {
        set (handle == 0 ? eAttack : handle == 1 ? eDecay : eRelease, envStart[(size_t) handle] + dx);
        if (handle == 1) set (eSustain, (in.getBottom() - c.y) / in.getHeight());
    }
    else
    {
        // how far along the line's middle is, from its start to its end
        const float s = n.util->norm[eSustain].load(), y = (in.getBottom() - c.y) / in.getHeight();
        const float a = handle == 3 ? 0.0f : handle == 4 ? 1.0f : s, b = handle == 3 ? 1.0f : handle == 4 ? s : 0.0f;
        if (std::abs (b - a) < 0.01f) return;
        const float q = jlimit (0.02f, 0.98f, (y - a) / (b - a));
        float bend = 0.5f + 2.0f * std::log (1.0f / q - 1.0f) / 16.0f;
        if (std::abs (bend - 0.5f) < 0.02f) bend = 0.5f;
        set (eBendA + handle - 3, bend);
    }
    repaint();
}

void Canvas::drawAdsr (Graphics& g, const RackNode& n, const Layout& L, Colour col)
{
    using namespace NodeSpecs;
    const auto& env = *static_cast<AdsrProcessor*> (n.util);
    const auto r = L.graph, in = r.reduced (8.0f, 8.0f);
    g.setColour (Pal::well);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (Pal::nDim.withAlpha (0.16f));
    for (int k = 1; k < 4; ++k) g.fillRect (in.getX(), in.getY() + in.getHeight() * (float) k / 4.0f, in.getWidth(), 1.0f);
    const auto h = envHandles (n, r);
    const float xs = in.getRight() - in.getWidth() * 0.29f;
    Path p;
    p.startNewSubPath (in.getBottomLeft());
    auto line = [&] (Point<float> a, Point<float> b, int bend)
    {
        const float k = n.util->norm[(size_t) bend].load();
        for (int i = 1; i <= 24; ++i) { const float t = (float) i / 24.0f; p.lineTo (a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * ControlProcessor::bend (t, k)); }
    };
    line (in.getBottomLeft(), h[0], eBendA);
    line (h[0], h[1], eBendD);
    p.lineTo (xs, h[1].y);
    line ({ xs, h[1].y }, h[2], eBendR);
    Path fill (p);
    fill.closeSubPath();
    g.setColour (col.withMultipliedAlpha (0.16f));
    g.fillPath (fill);
    g.setColour (col);
    g.strokePath (p, PathStrokeType (1.9f, PathStrokeType::curved, PathStrokeType::rounded));
    const int hot = hover.kind == HitKind::env && hover.node == n.uid ? hover.index : -1;
    for (int k = 5; k >= 0; --k)
    {
        const auto q = h[(size_t) k];
        const bool small = k >= 3;
        const float hr = small ? (hot == k ? 4.2f : 2.8f) : hot == k ? 5.6f : 4.2f;
        g.setColour (Pal::well);
        g.fillEllipse (q.x - hr - 1.2f, q.y - hr - 1.2f, hr * 2 + 2.4f, hr * 2 + 2.4f);
        g.setColour (col);
        if (small) g.drawEllipse (q.x - hr, q.y - hr, hr * 2, hr * 2, 1.3f); else g.fillEllipse (q.x - hr, q.y - hr, hr * 2, hr * 2);
    }
    if (const float pos = env.position.load(); pos >= 0.0f)
    {
        const float t = pos - std::floor (pos);
        const float x = pos < 1.0f ? in.getX() + t * (h[0].x - in.getX()) : pos < 2.0f ? h[0].x + t * (h[1].x - h[0].x) : pos < 3.0f ? (h[1].x + xs) * 0.5f : xs + t * (h[2].x - xs);
        const float y = in.getBottom() - jlimit (0.0f, 1.0f, env.outNow.load()) * in.getHeight();
        g.setColour (Colours::white);
        g.fillEllipse (x - 4.0f, y - 4.0f, 8.0f, 8.0f);
    }
    if (! n.util->ctrlWired[0].load() && rampStart (n.util->norm[eStart].load()) == startAudio)
        drawTrackLevel (g, env.levelNow.load(), n.util->norm[eLevel].load(), { in.getX(), r.getBottom() - 5.0f, in.getWidth(), 3.0f }, col);
    drawPlay (g, n, L, col, false);
}

//==============================================================================
Canvas::StepArea Canvas::stepArea (const RackNode& n, const Layout& L, int step)
{
    const auto in = L.graph.reduced (5.0f, 5.0f);
    const float w = in.getWidth() / (float) NodeSpecs::stepCount (n.util->norm[NodeSpecs::sSteps].load());
    const Rectangle<float> col (in.getX() + w * (float) step, in.getY(), w, in.getHeight());
    const float gap = jmin (1.5f, w * 0.1f);
    return { col.withTrimmedBottom (18.0f).reduced (gap, 0.0f), col.withTop (col.getBottom() - 14.0f).reduced (gap, 0.0f) };
}

int Canvas::stepAt (const RackNode& n, const Layout& L, Point<float> c, bool& onCell) const
{
    const auto in = L.graph.reduced (5.0f, 5.0f);
    const int count = NodeSpecs::stepCount (n.util->norm[NodeSpecs::sSteps].load());
    onCell = c.y > in.getBottom() - 16.0f;
    return jlimit (0, count - 1, (int) std::floor ((c.x - in.getX()) / in.getWidth() * (float) count));
}

void Canvas::stepDown (RackNode& n, Point<float> c, const ModifierKeys& mods)
{
    using namespace NodeSpecs;
    const auto L = layoutFor (n);
    const int k = stepAt (n, L, c, stepCells);
    auto& state = n.util->norm[(size_t) (sOns + k)];
    stepRepeats = stepCells && mods.isCtrlDown();
    if (stepRepeats)
    {
        // once, twice, three times, four times, and back. The rest of the drag gets the same.
        stepPaint = repsNorm (repsOf (n.util->norm[(size_t) (sReps + k)].load()) % maxReps + 1);
        n.util->norm[(size_t) (sReps + k)] = stepPaint;
        if (state.load() <= 0.25f) state = 0.5f;
    }
    else if (stepCells)
    {
        // the first step decides what the rest of the drag does
        stepPaint = mods.isShiftDown() ? (state.load() > 0.75f ? 0.5f : 1.0f) : state.load() > 0.25f ? 0.0f : 0.5f;
        state = stepPaint;
    }
    else stepDrag (n, c, c, mods);
    repaint();
}

void Canvas::stepDrag (RackNode& n, Point<float> from, Point<float> to, const ModifierKeys& mods)
{
    using namespace NodeSpecs;
    const auto L = layoutFor (n);
    bool ignore = false;
    const int a = stepAt (n, L, from, ignore), b = stepAt (n, L, to, ignore);
    for (int k = jmin (a, b); k <= jmax (a, b); ++k)
    {
        if (stepCells) { n.util->norm[(size_t) ((stepRepeats ? sReps : sOns) + k)] = stepPaint; continue; }
        // a fast drag skips steps: those get a value on the line between
        const auto bar = stepArea (n, L, k).bar;
        const float t = a == b ? 1.0f : (float) (k - a) / (float) (b - a), y = from.y + (to.y - from.y) * t;
        float v = jlimit (0.0f, 1.0f, (bar.getBottom() - y) / bar.getHeight());
        if (mods.isCtrlDown()) v = std::round (v * 10.0f) / 10.0f;
        if (n.type == NodeType::sequencer)       // in a scale, the bars jump from note to note
            if (const int scale = scaleOf (n.util->norm[sScale].load()))
            {
                const int oct = octavesOf (n.util->norm[sRange].load());
                v = (float) snapSemis (v, scale, oct) / (float) (oct * 12);
            }
        n.util->norm[(size_t) (sVals + k)] = v;
    }
    repaint();
}

void Canvas::drawSteps (Graphics& g, const RackNode& n, const Layout& L, Colour col)
{
    using namespace NodeSpecs;
    const auto& seq = *static_cast<StepProcessor*> (n.util);
    const int count = stepCount (n.util->norm[sSteps].load()), now = seq.stepNow.load();
    const auto yellow = signalColour (Signal::trigger);
    g.setColour (Pal::well);
    g.fillRoundedRectangle (L.graph, 5.0f);
    const bool here = (hover.kind == HitKind::step && hover.node == n.uid) || (down.kind == HitKind::step && down.node == n.uid);
    for (int k = 0; k < count; ++k)
    {
        const auto a = stepArea (n, L, k);
        const float v = seq.height (k), state = n.util->norm[(size_t) (sOns + k)].load();
        const bool on = state > 0.25f, tied = state > 0.75f, playing = k == now;
        // every group of four is a touch lighter, so it's easy to count
        g.setColour (Pal::nDim.withAlpha (playing ? 0.3f : (k / 4) % 2 == 0 ? 0.13f : 0.07f));
        g.fillRect (a.bar);
        const float h = jmax (1.5f, v * a.bar.getHeight());
        g.setColour ((playing ? col.brighter (0.5f) : col).withMultipliedAlpha (on ? 1.0f : 0.35f));
        g.fillRect (a.bar.withTop (a.bar.getBottom() - h));
        auto cell = a.cell;
        if (tied && k + 1 < count) cell = cell.withRight (stepArea (n, L, k + 1).cell.getX());
        g.setColour (on ? yellow.withMultipliedAlpha (playing ? 1.0f : 0.75f) : Pal::nDim.withAlpha (0.18f));
        if (tied) g.fillRect (cell); else g.fillRoundedRectangle (cell, 2.5f);
        const int reps = repsOf (n.util->norm[(size_t) (sReps + k)].load());
        const float part = a.bar.getWidth() / (float) reps;
        if (on && playing)
        {
            const int rep = reps > 1 ? seq.repNow.load() : 0;
            g.setColour (Colours::white.withAlpha (0.5f));
            g.fillRoundedRectangle (a.cell.withX (a.cell.getX() + part * (float) rep).withWidth (part), 2.5f);
        }
        if (reps > 1)
        {
            // cut into as many pieces as it plays
            const float cut = jlimit (1.0f, 2.5f, part * 0.22f);
            g.setColour (Pal::well);
            for (int q = 1; q < reps; ++q)
            {
                const float qx = a.bar.getX() + part * (float) q - cut * 0.5f;
                g.fillRect (qx, a.bar.getBottom() - h, cut, h);
                g.fillRect (qx, a.cell.getY(), cut, a.cell.getHeight());
            }
        }
    }
    if (const int k = (dragging ? -1 : hover.index); here && (k < 100))
    {
        bool cell = false;
        const int s = k >= 0 ? jmin (k, count - 1) : stepAt (n, L, toCanvas (lastMouse), cell);
        if (! (dragging && stepCells))
        {
            const auto b = stepArea (n, L, s).bar;
            String t = String (roundToInt (n.util->norm[(size_t) (sVals + s)].load() * 100.0f)) + " %";
            if (n.type == NodeType::sequencer && scaleOf (n.util->norm[sScale].load()) > 0)
            {
                const int semis = roundToInt (seq.height (s) * (float) (octavesOf (n.util->norm[sRange].load()) * 12)), root = rootOf (n.util->norm[sRoot].load());
                t = (root >= 0 ? String (noteNames[(root + semis) % 12]) + "   " : String()) + "+" + String (semis) + " st";
            }
            const float half = t.length() > 6 ? 34.0f : 20.0f;
            auto tr = Rectangle<float> (half * 2.0f, 14.0f).withCentre ({ jlimit (L.graph.getX() + half, L.graph.getRight() - half, b.getCentreX()), L.graph.getY() - 4.0f });
            g.setColour (Pal::node);
            g.fillRoundedRectangle (tr, 3.0f);
            g.setColour (Pal::nText);
            g.setFont (uiFont (10.5f, true));
            g.drawText (t, tr, Justification::centred);
        }
    }
    if (! n.util->ctrlWired[0].load() && n.util->norm[sRun].load() > 0.75f)
        drawTrackLevel (g, seq.levelNow.load(), n.util->norm[sLevel].load(), { L.graph.getX() + 6.0f, L.graph.getBottom() - 3.0f, L.graph.getWidth() - 12.0f, 2.5f }, col);
    drawPlay (g, n, L, col, seq.previewing.load());
}

void Canvas::showStepMenu (int uid, int step)
{
    using namespace NodeSpecs;
    auto* node = rack.findNode (uid);
    if (node == nullptr || node->util == nullptr) return;
    using Row = std::array<float, (size_t) maxSteps>;
    const bool isGate = node->type == NodeType::gate;
    PopupMenu m;
    auto change = [this, uid] (std::function<void (Row& values, Row& ons, int count)> f)
    {
        return [this, uid, f]
        {
            auto* n = rack.findNode (uid);
            if (n == nullptr) return;
            Row v, o;
            for (size_t k = 0; k < v.size(); ++k) { v[k] = n->util->norm[(size_t) sVals + k].load(); o[k] = n->util->norm[(size_t) sOns + k].load(); }
            f (v, o, stepCount (n->util->norm[sSteps].load()));
            for (size_t k = 0; k < v.size(); ++k) { n->util->norm[(size_t) sVals + k] = jlimit (0.0f, 1.0f, v[k]); n->util->norm[(size_t) sOns + k] = o[k]; }
            rack.captureHistory();
            repaint();
        };
    };
    const float state = node->util->norm[(size_t) (sOns + step)].load();
    const size_t st = (size_t) step;
    m.addSectionHeader ("Step " + String (step + 1));
    m.addItem ("On", true, state > 0.25f, change ([st] (Row&, Row& o, int) { o[st] = o[st] > 0.25f ? 0.0f : 0.5f; }));
    m.addItem ("Tied to the next one", true, state > 0.75f, change ([st] (Row&, Row& o, int) { o[st] = o[st] > 0.75f ? 0.5f : 1.0f; }));

    PopupMenu times;
    const int reps = repsOf (node->util->norm[(size_t) (sReps + step)].load());
    for (int r = 1; r <= maxReps; ++r)
        times.addItem (r == 1 ? String ("Once") : String (r) + "x", true, r == reps, [this, uid, step, r]
        {
            if (auto* n = rack.findNode (uid))
            {
                n->util->norm[(size_t) (sReps + step)] = repsNorm (r);
                if (r > 1 && n->util->norm[(size_t) (sOns + step)].load() <= 0.25f) n->util->norm[(size_t) (sOns + step)] = 0.5f;
                rack.captureHistory();
                repaint();
            }
        });
    times.addSeparator();
    auto allReps = [this, uid] (std::function<int (int)> f) { return [this, uid, f] { if (auto* n = rack.findNode (uid)) { for (int k = 0; k < maxSteps; ++k) n->util->norm[(size_t) (sReps + k)] = repsNorm (f (k)); rack.captureHistory(); repaint(); } }; };
    times.addItem ("All steps once", allReps ([] (int) { return 1; }));
    times.addItem ("A few at random", allReps ([] (int) { return Random::getSystemRandom().nextFloat() < 0.75f ? 1 : 2 + Random::getSystemRandom().nextInt (3); }));
    m.addSubMenu ("Repeat: " + (reps == 1 ? String ("once") : String (reps) + "x"), times);

    PopupMenu rhythm, heights;
    auto pattern = [&] (const char* name, std::function<bool (int)> on) { rhythm.addItem (name, change ([on] (Row&, Row& o, int) { for (size_t k = 0; k < o.size(); ++k) o[k] = on ((int) k) ? 0.5f : 0.0f; })); };
    pattern ("All on", [] (int) { return true; });
    pattern ("All off", [] (int) { return false; });
    pattern ("Every second one", [] (int k) { return k % 2 == 0; });
    pattern ("On the beat", [] (int k) { return k % 4 == 0; });
    pattern ("Off the beat", [] (int k) { return k % 4 == 2; });
    pattern ("Gallop", [] (int k) { return k % 4 != 1; });
    pattern ("Trance", [] (int k) { static const char* p = "1011011010110111"; return p[k % 16] == '1'; });
    rhythm.addSeparator();
    for (int hits : { 3, 5, 7, 9, 11 })
        rhythm.addItem (String (hits) + " spread evenly", change ([hits] (Row&, Row& o, int n) { for (int k = 0; k < maxSteps; ++k) o[(size_t) k] = k < n && (k * hits) % n < jmin (hits, n) ? 0.5f : 0.0f; }));
    rhythm.addSeparator();
    rhythm.addItem ("Random", change ([] (Row&, Row& o, int) { for (size_t k = 0; k < o.size(); ++k) o[k] = k == 0 || Random::getSystemRandom().nextFloat() < 0.6f ? 0.5f : 0.0f; }));
    rhythm.addItem ("Swap on and off", change ([] (Row&, Row& o, int) { for (auto& x : o) x = x > 0.25f ? 0.0f : 0.5f; }));
    m.addSubMenu ("Rhythm", rhythm);

    auto values = [&] (const char* name, std::function<float (int, int)> f) { heights.addItem (name, change ([f] (Row& v, Row&, int n) { for (int k = 0; k < maxSteps; ++k) v[(size_t) k] = f (k % n, n); })); };
    values ("All 100 %", [] (int, int) { return 1.0f; });
    values ("All 50 %", [] (int, int) { return 0.5f; });
    values ("Rising", [] (int k, int n) { return (float) (k + 1) / (float) n; });
    values ("Falling", [] (int k, int n) { return 1.0f - (float) k / (float) n; });
    values ("Up and down", [] (int k, int n) { return 1.0f - std::abs (2.0f * ((float) k + 0.5f) / (float) n - 1.0f); });
    values ("Accent on the beat", [] (int k, int) { return k % 4 == 0 ? 1.0f : k % 2 == 0 ? 0.7f : 0.5f; });
    heights.addSeparator();
    heights.addItem ("Random", change ([] (Row& v, Row&, int) { for (auto& x : v) x = Random::getSystemRandom().nextFloat(); }));
    heights.addItem ("A little random", change ([] (Row& v, Row&, int) { for (auto& x : v) x += Random::getSystemRandom().nextFloat() * 0.3f - 0.15f; }));
    heights.addItem ("Upside down", change ([] (Row& v, Row&, int) { for (auto& x : v) x = 1.0f - x; }));
    m.addSubMenu (isGate ? "Levels" : "Values", heights);
    m.addSeparator();
    auto every = [this, uid] (std::function<void (Row&, int count)> f)      // the same for heights, on / off and repeats
    {
        return [this, uid, f]
        {
            auto* n = rack.findNode (uid);
            if (n == nullptr) return;
            for (int first : { (int) sVals, (int) sOns, (int) sReps })
            {
                Row r;
                for (size_t k = 0; k < r.size(); ++k) r[k] = n->util->norm[(size_t) first + k].load();
                f (r, stepCount (n->util->norm[sSteps].load()));
                for (size_t k = 0; k < r.size(); ++k) n->util->norm[(size_t) first + k] = r[k];
            }
            rack.captureHistory();
            repaint();
        };
    };
    m.addItem ("Move everything left", every ([] (Row& r, int n) { std::rotate (r.begin(), r.begin() + 1, r.begin() + n); }));
    m.addItem ("Move everything right", every ([] (Row& r, int n) { std::rotate (r.begin(), r.begin() + n - 1, r.begin() + n); }));
    m.addItem ("Repeat the first half", every ([] (Row& r, int n) { for (int k = n / 2; k < n; ++k) r[(size_t) k] = r[(size_t) (k - n / 2)]; }));
    m.addItem ("New order for Random and Chance", [this, uid] { if (auto* n = rack.findNode (uid)) { n->util->norm[sSeed] = Random::getSystemRandom().nextFloat(); rack.captureHistory(); } });
    m.showMenuAsync (menuAt (this));
}

void Canvas::showChoices (int uid, int param)
{
    auto* n = rack.findNode (uid);
    if (n == nullptr || n->util == nullptr) return;
    const auto& ps = n->spec().params[(size_t) param];
    const int last = ps.choices.size() - 1, now = roundToInt (n->util->norm[(size_t) param].load() * (float) last);
    PopupMenu m;
    m.addSectionHeader (ps.name);
    for (int k = 0; k <= last; ++k)
        m.addItem (ps.choices[k], true, k == now, [this, uid, param, k, last]
        {
            if (auto* x = rack.findNode (uid))
            {
                setParamNorm (*x, param, (float) k / (float) last);
                rack.tuneSteps (uid);
                rack.captureHistory();
            }
        });
    m.showMenuAsync (menuAt (this));
}

void Canvas::swapDelayUnit (RackNode& n)
{
    using namespace NodeSpecs;
    auto& v = n.util->norm[lDelay];
    auto& unit = n.util->norm[lDelayMs];
    const bool ms = unit.load() > 0.5f;
    const double beatsPerSec = jmax (20.0, proc.lastBpm.load()) / 60.0, sec = delaySeconds (v.load(), ms, beatsPerSec);
    // about as long as it was, in the other unit
    float best = 0.0f;
    if (sec > 0.0)
    {
        if (! ms) best = (float) jlimit (0.01, 1.0, std::log (sec / 0.01) / std::log (1000.0));
        else
        {
            double off = 1.0e9;
            for (int k = 1; k <= numRates; ++k)
                if (const double d = std::abs (std::log (delaySeconds ((float) k / (float) numRates, false, beatsPerSec) / sec)); d < off) { off = d; best = (float) k / (float) numRates; }
        }
    }
    v = best;
    unit = ms ? 0.0f : 1.0f;
}

Rectangle<float> Canvas::plugTrack (Rectangle<float> row) { return { row.getX() + 13.0f, row.getBottom() - 10.0f, row.getWidth() - 19.0f, 6.0f }; }

float Canvas::plugDepth (int node, int param) const
{
    float d = 0.0f;
    for (auto& w : rack.getModWires()) if (w.kind == ModWire::plugin && w.dstNode == node && w.index == param) d += w.amount();
    return d;
}

void Canvas::setPlugDepth (int node, int param, float depth)
{
    std::vector<int> ids;
    for (auto& w : rack.getModWires()) if (w.kind == ModWire::plugin && w.dstNode == node && w.index == param) ids.push_back (w.uid);
    const float old = plugDepth (node, param);
    // several wires on one parameter: the last one makes up the difference
    if (! ids.empty()) rack.setModDepth (ids.back(), rack.findModWire (ids.back())->amount() + depth - old);
}

bool Canvas::ringEnd (const ModWire& w, Point<float>& q) const
{
    if (w.kind != ModWire::knob || ! rack.signalOf (w).hasDepth || rack.signalOf (w).signal == Signal::pitch) return false;
    auto* n = rack.findNode (w.dstNode);
    if (n == nullptr || n->util == nullptr) return false;
    const auto& ps = n->spec().params[(size_t) w.index];
    const auto r = layoutFor (*n).params[(size_t) w.index];
    if (r.isEmpty() || ps.kind != ParamKind::automatic || ps.steps != 0) return false;
    int count = 0;
    for (auto& x : rack.getModWires()) if (x.kind == ModWire::knob && x.dstNode == w.dstNode && x.index == w.index) ++count;
    if (count != 1) return false;
    const float v = jlimit (0.0f, 1.0f, n->util->norm[(size_t) w.index].load() + w.amount());
    q = Point<float> (r.getCentreX(), r.getY() + 28.0f).getPointOnCircumference (17.5f, MathConstants<float>::pi * (1.25f + 1.5f * v));
    return true;
}

void Canvas::drawPlugRows (Graphics& g, const RackNode& n, const Layout& L)
{
    const auto purple = NodeSpecs::signalColour (Signal::modulation);
    for (auto& row : L.plugRows)
    {
        auto* pm = rack.pluginMod (n.uid, row.param);
        if (pm == nullptr || pm->target == nullptr) continue;
        const bool hot = (hover.kind == HitKind::plugRow && hover.node == n.uid && hover.index == row.param) || (down.kind == HitKind::plugRow && down.node == n.uid && down.index == row.param);
        float lo = 0.0f, hi = 0.0f;
        for (auto& w : rack.getModWires())
            if (w.kind == ModWire::plugin && w.dstNode == n.uid && w.index == row.param) { (w.amount() < 0 ? lo : hi) += w.amount(); if (rack.signalOf (w).bothWays) (w.amount() < 0 ? hi : lo) -= w.amount(); }
        const float v = pm->base.load(), now = pm->now.load();
        const auto r = row.area;
        g.setFont (uiFont (10.5f, true));
        g.setColour (Pal::nDim);
        g.drawText (pm->target->getName (40), r.withHeight (13.0f).withTrimmedRight (50.0f), Justification::centredLeft, true);
        g.setColour (hot ? Pal::nText : Pal::nDim);
        const float a = jlimit (0.0f, 1.0f, v + lo), b = jlimit (0.0f, 1.0f, v + hi), end = jlimit (0.0f, 1.0f, v + plugDepth (n.uid, row.param));
        g.drawText (String (roundToInt (v * 100.0f)) + " - " + String (roundToInt (end * 100.0f)) + " %", r.withHeight (13.0f), Justification::centredRight);
        const float x0 = plugTrack (r).getX(), w = plugTrack (r).getWidth(), y = r.getBottom() - 7.0f;
        g.setColour (Pal::well);
        g.fillRoundedRectangle (x0 - 3.0f, y - 3.0f, w + 6.0f, 6.0f, 3.0f);
        g.setColour (purple.withAlpha (0.6f));
        g.fillRoundedRectangle (x0 + a * w, y - 2.0f, jmax (2.0f, (b - a) * w), 4.0f, 2.0f);
        const float hr = hot ? 6.0f : 5.0f;
        g.setColour (Pal::node);
        g.fillEllipse (x0 + v * w - hr - 1.5f, y - hr - 1.5f, hr * 2 + 3, hr * 2 + 3);
        g.setColour (NodeSpecs::categoryColour (Category::plugin));
        g.fillEllipse (x0 + v * w - hr, y - hr, hr * 2, hr * 2);
        g.setColour (Pal::node);                          // how far the wire takes it
        g.fillEllipse (x0 + end * w - hr - 1.5f, y - hr - 1.5f, hr * 2 + 3, hr * 2 + 3);
        g.setColour (purple);
        g.fillEllipse (x0 + end * w - hr, y - hr, hr * 2, hr * 2);
        g.setColour (Colours::white);
        g.fillEllipse (x0 + now * w - 2.0f, y - 2.0f, 4.0f, 4.0f);
    }
}

void Canvas::drawModWires (Graphics& g)
{
    for (auto& w : rack.getModWires())
    {
        Point<float> a, b;
        if ((modding && w.uid == modHeld) || ! modEnds (w, a, b)) continue;
        const auto info = rack.signalOf (w);
        const auto col = NodeSpecs::signalColour (info.signal);
        const bool hot = hover.wire == w.uid && (hover.kind == HitKind::modDot || hover.kind == HitKind::modWire || hover.kind == HitKind::modEnd || hover.kind == HitKind::ctrlIn || hover.kind == HitKind::ctrlOut);
        const auto path = bezier (a, b);
        if (Pal::light)
        {
            g.setColour (Colours::black.withAlpha (0.35f));
            g.strokePath (path, PathStrokeType (3.4f, PathStrokeType::curved, PathStrokeType::rounded));
        }
        g.setColour (col.withAlpha (hot ? 1.0f : 0.85f));
        g.strokePath (path, PathStrokeType (hot ? 2.6f : 1.8f, PathStrokeType::curved, PathStrokeType::rounded));
        if (w.kind != ModWire::pin) g.fillEllipse (b.x - 3.0f, b.y - 3.0f, 6.0f, 6.0f);
        if (! info.hasDepth || ! hot) continue;       // its depth shows when the mouse is on it
        const float big = dotScale();
        const auto m = path.getPointAlongPath (path.getLength() * 0.5f);
        const float r = 6.5f * big, d = w.amount();
        g.setColour (Pal::light ? Colour (0xff26282c) : Pal::bg);
        g.fillEllipse (m.x - r - 2, m.y - r - 2, r * 2 + 4, r * 2 + 4);
        g.setColour (col.withMultipliedBrightness (0.4f));
        g.fillEllipse (m.x - r, m.y - r, r * 2, r * 2);
        Path pie;      // fills up with the depth, to the left when it's negative
        pie.addPieSegment (m.x - r, m.y - r, r * 2, r * 2, 0.0f, d * MathConstants<float>::twoPi, 0.0f);
        g.setColour (col);
        g.fillPath (pie);
        {
            const String t = (d > 0 ? "+" : "") + String (roundToInt (d * 100.0f)) + " %";
            const auto tr = Rectangle<float> (50.0f * big, 15.0f * big).withCentre ({ m.x, m.y - 17.0f * big });
            g.setColour (Pal::bg.withAlpha (0.9f));
            g.fillRoundedRectangle (tr, 3.0f);
            g.setColour (Pal::light ? Colours::black : Colours::white);
            g.setFont (uiFont (11.0f * big, true));
            g.drawText (t, tr, Justification::centred);
        }
    }
    if (! modding) return;
    if (auto* h = rack.findModWire (modHeld))
    {
        Point<float> a, b;
        if (! modEnds (*h, a, b)) return;
        g.setColour (NodeSpecs::signalColour (rack.signalOf (*h).signal));
        g.strokePath (modFromInput ? bezier (wireEnd, b) : bezier (a, wireEnd), PathStrokeType (2.2f, PathStrokeType::curved, PathStrokeType::rounded));
        g.fillEllipse (wireEnd.x - 4, wireEnd.y - 4, 8, 8);
    }
    else if (auto* n = rack.findNode (modNode))
        {
            const auto L = layoutFor (*n);
            auto& pins = modFromInput ? L.ctrlIns : L.ctrlOuts;
            Point<float> p;
            bool found = false;
            for (auto& q : pins) if (q.port == modPort && q.wire == 0) { p = q.pos; found = true; }
            if (! found) return;
            const auto path = modFromInput ? bezier (wireEnd, p) : bezier (p, wireEnd);
            g.setColour (NodeSpecs::signalColour ((modFromInput ? n->spec().ctrlIns : n->spec().ctrlOuts)[(size_t) modPort].signal));
            g.strokePath (path, PathStrokeType (2.2f, PathStrokeType::curved, PathStrokeType::rounded));
            g.fillEllipse (wireEnd.x - 4, wireEnd.y - 4, 8, 8);
        }
}

//==============================================================================
void Canvas::showModMenu (int uid)
{
    auto* w = rack.findModWire (uid);
    if (w == nullptr) return;
    PopupMenu m;
    const float d = w->amount();
    if (rack.signalOf (*w).hasDepth)
    {
        m.addSectionHeader ("Depth");
        for (int v : { 100, 50, 25, -25, -50, -100 })
            m.addItem ((v > 0 ? "+" : "") + String (v) + " %", true, roundToInt (d * 100.0f) == v, [this, uid, v] { rack.setModDepth (uid, (float) v / 100.0f); repaint(); });
        m.addItem ("Turn it around", [this, uid, d] { rack.setModDepth (uid, -d); repaint(); });
        m.addSeparator();
    }
    m.addItem ("Delete wire", [this, uid] { rack.removeModWire (uid); repaint(); });
    m.showMenuAsync (menuAt (this));
}

void Canvas::showPluginParamMenu (int node, int src, int sp)
{
    auto* n = rack.findNode (node);
    if (n == nullptr || n->plugin == nullptr) return;
    auto showMe = [this, node, src, sp]
    {
        rack.learnMod ({ src, sp });
        editor.openPluginWindow (node);
        repaint();
    };
    std::vector<ParamPicker::Item> ps;
    auto& all = n->plugin->getParameters();
    for (int i = 0; i < all.size(); ++i)
    {
        const auto name = all[i]->getName (40).trim();
        if (name.isNotEmpty() && all[i]->isAutomatable() && ! name.startsWithIgnoreCase ("MIDI CC")) ps.push_back ({ name, all[i]->getCurrentValueAsText(), i, rack.canMod (src, sp, node, ModWire::plugin, i) });
    }
    editor.picker.open (n->title() + ": what should this wire move?", std::move (ps), showMe, [this, node, src, sp] (int index)
    {
        rack.addModWire (src, sp, node, ModWire::plugin, index, 0.5f);
        rack.captureHistory();
        repaint();
    });
}

std::vector<Canvas::ShapePt> Canvas::shapeOf (const RackNode& n) const
{
    using namespace NodeSpecs;
    auto& v = n.util->norm;
    std::vector<ShapePt> p;
    const int count = roundToInt (v[rCount].load() * (float) maxShapePts);
    int kind = roundToInt (v[rShape].load() * 3.0f);
    if (n.type == NodeType::lfo)
    {
        const float w = jlimit (0.01f, 0.99f, v[lWidth].load());
        switch (lfoShape (v[lShape].load()))
        {
            case lfoSine:     return { { 0, 0, 0.61f }, { 0.25f, 0.5f, 0.39f }, { 0.5f, 1, 0.61f }, { 0.75f, 0.5f, 0.39f }, { 1, 0, 0.5f } };
            case lfoTriangle: return { { 0, 0, 0.5f }, { 0.5f, 1, 0.5f }, { 1, 0, 0.5f } };
            case lfoUp:       kind = 1; break;
            case lfoDown:     kind = 2; break;
            case lfoSquare:   return { { 0, 1, 0.5f }, { w, 1, 0.5f }, { w, 0, 0.5f }, { 1, 0, 0.5f } };
            case lfoRandom:
                for (int k = 0; k < 8; ++k) { const float y = SignalProcessor::chanceAt (k, v[lSeed].load()); p.push_back ({ (float) k / 8.0f, y, 0.5f }); p.push_back ({ (float) (k + 1) / 8.0f, y, 0.5f }); }
                return p;
            default:          kind = 3; break;
        }
    }
    if (kind == 0) return { { 0, 0, 0.5f }, { jlimit (0.01f, 0.99f, v[rPeak].load()), 1, 0.5f }, { 1, 0, 0.5f } };
    if (kind == 1) return { { 0, 0, 0.5f }, { 1, 1, 0.5f } };
    if (kind == 2) return { { 0, 1, 0.5f }, { 1, 0, 0.5f } };
    if (count >= 2)
    {
        for (int k = 0; k < count; ++k) p.push_back ({ v[(size_t) (rShapePts + k * 3)].load(), v[(size_t) (rShapePts + k * 3 + 1)].load(), v[(size_t) (rShapePts + k * 3 + 2)].load() });
        return p;
    }
    // an old freehand drawing: keep the points that matter
    std::vector<ShapePt> all;
    for (int k = 0; k < rampPoints; ++k) all.push_back ({ (float) k / (float) (rampPoints - 1), v[(size_t) (rPoints + k)].load(), 0.5f });
    for (float tolerance = 0.015f; ; tolerance *= 1.4f)
    {
        std::vector<bool> keep (all.size(), false);
        keep.front() = keep.back() = true;
        std::function<void (size_t, size_t)> split = [&] (size_t a, size_t b)
        {
            float worst = tolerance; size_t at = 0;
            for (size_t k = a + 1; k < b; ++k)
            {
                const float y = all[a].y + (all[b].y - all[a].y) * (float) (k - a) / (float) (b - a);
                if (std::abs (all[k].y - y) > worst) { worst = std::abs (all[k].y - y); at = k; }
            }
            if (at != 0) { keep[at] = true; split (a, at); split (at, b); }
        };
        split (0, all.size() - 1);
        p.clear();
        for (size_t k = 0; k < all.size(); ++k) if (keep[k]) p.push_back (all[k]);
        if ((int) p.size() <= maxShapePts) return p;
    }
}

void Canvas::setShape (RackNode& n, const std::vector<ShapePt>& p)
{
    using namespace NodeSpecs;
    for (size_t k = 0; k < p.size() && k < (size_t) maxShapePts; ++k)
    {
        n.util->norm[rShapePts + k * 3] = jlimit (0.0f, 1.0f, p[k].x);
        n.util->norm[rShapePts + k * 3 + 1] = jlimit (0.0f, 1.0f, p[k].y);
        n.util->norm[rShapePts + k * 3 + 2] = jlimit (0.0f, 1.0f, p[k].bend);
    }
    n.util->norm[rCount] = (float) jmin ((int) p.size(), maxShapePts) / (float) maxShapePts;
    n.util->norm[rShape] = 1.0f;
    repaint();
}

Rectangle<float> Canvas::shapeArea (const RackNode& n) const { return layoutFor (n).graph.reduced (8.0f, 8.0f); }

// Which handle is here: a point (2 k), the bend in the middle of a line (2 k + 1), or -1
int Canvas::shapeHandleAt (const RackNode& n, Point<float> c) const
{
    if (n.util == nullptr || ! isDrawn (n)) return -1;
    const auto in = shapeArea (n);
    const auto p = shapeOf (n);
    auto at = [&] (float x, float y) { return Point<float> (in.getX() + x * in.getWidth(), in.getBottom() - y * in.getHeight()); };
    int best = -1;
    float d = 9.0f;
    for (size_t k = 0; k < p.size(); ++k) if (const float e = at (p[k].x, p[k].y).getDistanceFrom (c); e < d) { d = e; best = (int) k * 2; }
    if (best >= 0) return best;
    d = 8.0f;
    for (size_t k = 0; k + 1 < p.size(); ++k)
        if (p[k + 1].x - p[k].x > 0.03f && std::abs (p[k + 1].y - p[k].y) > 0.01f)
            if (const float e = at ((p[k].x + p[k + 1].x) * 0.5f, p[k].y + (p[k + 1].y - p[k].y) * ControlProcessor::bend (0.5f, p[k].bend)).getDistanceFrom (c); e < d) { d = e; best = (int) k * 2 + 1; }
    return best;
}

void Canvas::showShapeMenu (int uid, int handle)
{
    auto* node = rack.findNode (uid);
    if (node == nullptr || node->util == nullptr) return;
    using Pts = std::vector<ShapePt>;
    PopupMenu m;
    auto change = [this, uid] (std::function<void (Pts&)> f)
    {
        return [this, uid, f]
        {
            auto* n = rack.findNode (uid);
            if (n == nullptr) return;
            auto p = shapeOf (*n);
            f (p);
            setShape (*n, p);
            rack.captureHistory();
        };
    };
    if (handle >= 0)
    {
        const size_t k = (size_t) handle / 2, count = shapeOf (*node).size();
        if (handle % 2 == 0) m.addItem ("Delete this point", k > 0 && k + 1 < count, false, change ([k] (Pts& p) { p.erase (p.begin() + (int) k); }));
        else m.addItem ("Make this line straight", change ([k] (Pts& p) { p[k].bend = 0.5f; }));
        m.addSeparator();
    }
    m.addSectionHeader ("Ready-made shapes");
    auto add = [&] (const char* name, Pts pts) { m.addItem (name, change ([pts] (Pts& p) { p = pts; })); };
    add ("Straight line", { { 0, 0, 0.5f }, { 1, 1, 0.5f } });
    add ("Slow start (good for risers)", { { 0, 0, 0.7f }, { 1, 1, 0.5f } });
    add ("Fast start", { { 0, 0, 0.3f }, { 1, 1, 0.5f } });
    add ("Smooth rise", { { 0, 0, 0.64f }, { 0.5f, 0.5f, 0.36f }, { 1, 1, 0.5f } });
    add ("Smooth hill", { { 0, 0, 0.36f }, { 0.5f, 1, 0.64f }, { 1, 0, 0.5f } });
    add ("Four steps", { { 0, 0.25f, 0.5f }, { 0.25f, 0.25f, 0.5f }, { 0.25f, 0.5f, 0.5f }, { 0.5f, 0.5f, 0.5f }, { 0.5f, 0.75f, 0.5f }, { 0.75f, 0.75f, 0.5f }, { 0.75f, 1, 0.5f }, { 1, 1, 0.5f } });
    m.addSeparator();
    m.addItem ("Flip upside down", change ([] (Pts& p) { for (auto& x : p) x.y = 1.0f - x.y; }));
    m.addItem ("Flip left to right", change ([] (Pts& p)
    {
        Pts r;
        for (size_t k = p.size(); k-- > 0;) r.push_back ({ 1.0f - p[k].x, p[k].y, k > 0 ? 1.0f - p[k - 1].bend : 0.5f });
        p = r;
    }));
    m.addItem ("Make all lines straight", change ([] (Pts& p) { for (auto& x : p) x.bend = 0.5f; }));
    m.showMenuAsync (menuAt (this));
}

void Canvas::shapeDown (RackNode& n, Point<float> c)
{
    shapeHandle = shapeHandleAt (n, c);
    shapeNew = false;
    if (shapeHandle >= 0) return;
    // anywhere else: a new point, ready to be dragged
    auto p = shapeOf (n);
    if ((int) p.size() >= NodeSpecs::maxShapePts) { flash ("That's the most points a shape can have (16). Double-click a point to delete it."); return; }
    const auto in = shapeArea (n);
    const float x = jlimit (0.0f, 1.0f, (c.x - in.getX()) / in.getWidth());
    size_t k = 1;
    while (k + 1 < p.size() && p[k].x <= x) ++k;
    p.insert (p.begin() + (int) k, { x, jlimit (0.0f, 1.0f, (in.getBottom() - c.y) / in.getHeight()), 0.5f });
    setShape (n, p);
    shapeHandle = (int) k * 2;
    shapeNew = true;
}

void Canvas::shapeDrag (RackNode& n, Point<float> c, bool snap)
{
    auto p = shapeOf (n);
    const size_t k = (size_t) (shapeHandle / 2);
    if (shapeHandle < 0 || k >= p.size()) return;
    const auto in = shapeArea (n);
    float x = (c.x - in.getX()) / in.getWidth(), y = jlimit (0.0f, 1.0f, (in.getBottom() - c.y) / in.getHeight());
    if (shapeHandle % 2 == 0)
    {
        if (snap) { x = std::round (x * 16.0f) / 16.0f; y = std::round (y * 8.0f) / 8.0f; }
        p[k].y = y;
        if (k > 0 && k + 1 < p.size()) p[k].x = jlimit (p[k - 1].x, p[k + 1].x, x);       // the first and last one stay at the ends
    }
    else if (k + 1 < p.size() && std::abs (p[k + 1].y - p[k].y) > 0.001f)
    {
        const float q = jlimit (0.02f, 0.98f, (y - p[k].y) / (p[k + 1].y - p[k].y));
        float b = 0.5f + 2.0f * std::log (1.0f / q - 1.0f) / 16.0f;
        if (std::abs (b - 0.5f) < 0.02f) b = 0.5f;
        p[k].bend = jlimit (0.0f, 1.0f, b);
    }
    setShape (n, p);
}

void Canvas::showQualityMenu()
{
    PopupMenu m;
    m.addSectionHeader ("Oversampling of the oscillators and Multi Filter");
    const char* names[] = { "Off", "2x", "4x", "8x" };
    for (int which = 0; which < 2; ++which)
    {
        PopupMenu s;
        auto& q = which == 0 ? rack.quality.live : rack.quality.render;
        for (int k = 0; k < 4; ++k) s.addItem (names[k], true, q.load() == k, [this, &q, k] { q = k; proc.updateHostDisplay (AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true)); repaint(); });
        m.addSubMenu ((which == 0 ? "While playing: " : "When rendering: ") + String (names[q.load()]), s);
    }
    m.showMenuAsync (menuAt (this));
}

//==============================================================================
void Canvas::updateHint (const Hit& h)
{
    String t;
    switch (h.kind)
    {
        case HitKind::outPort:
        case HitKind::inPort:     t = h.wire != 0 ? "Drag this wire's end to another pin to move it there, or drop it on empty space to remove it."
                                                  : "Drag to connect (left and right together). Rest here to pick only Left or Right."; break;
        case HitKind::wireHandle: t = "Level: drag up or down (Shift = fine). Double-click = 0 dB. Right-click for options."; break;
        case HitKind::wirePan:    t = "Pan: drag left or right (Shift = fine). Fully left = only the left channel, fully right = only the right one. Double-click = centre."; break;
        case HitKind::lane:       t = "Right-click a channel to copy, paste or reset its settings."; break;
        case HitKind::addLane:    t = "Add a channel (up to 8)."; break;
        case HitKind::removeLane: t = "Remove the last channel."; break;
        case HitKind::oscType:    t = "Swap the oscillator. Its settings and wires stay."; break;
        case HitKind::wire:       t = "The two dots are level and pan. Right-click: split into left + right, insert a module, or delete. Alt+click deletes."; break;
        case HitKind::ctrlOut:    t = h.wire != 0 ? "Drag this wire off to unplug it, or onto another output. Right-click for depth and delete."
                                                  : "Drag this to any knob to move it, or onto a VST3 to pick one of its parameters."; break;
        case HitKind::ctrlIn:
            if (auto* n = rack.findNode (h.node))
                t = n->type == NodeType::mixer ? "LFO: brings the channels in one after the other as it rises."
                  : h.wire != 0 ? "Drag this wire's end to another pin, or drop it on empty space to remove it."
                  : n->type == NodeType::lfo ? "Trigger: starts the LFO from the beginning. With nothing here, Restart decides."
                  : n->type == NodeType::adsr ? "Trigger: plays the envelope while the signal is on. With nothing here, Start decides."
                  : NodeSpecs::isSteps (n->type) ? (h.index == 0 ? "Clock: every signal moves it one step on, instead of the project's tempo." : "Reset: the next step is the first one again.")
                  : n->type == NodeType::ramp ? "Trigger: starts the LFO. With nothing here, Start decides: notes, play, audio or bars."
                  : h.index == 0 ? "Gate: plays while the signal is on. With nothing here, the track's notes play it." : "Pitch: follows this signal instead of the note.";
            break;
        case HitKind::modDot:     t = "Depth: drag up or down (Shift = fine), below zero turns it around. Double-click = 50 %. Right-click for options."; break;
        case HitKind::modWire:    t = "Right-click for depth and delete. Alt+click deletes."; break;
        case HitKind::modEnd:     t = "Drag this wire's end off to unplug it, or onto another knob. Right-click for depth and delete."; break;
        case HitKind::plugRow:    t = "Blue handle: where it starts. Purple handle: where the wire takes it. Drag the bar between them to move both. Shift = fine."; break;
        case HitKind::shape:      t = "Click to add a point, drag it to move it (Ctrl = grid), double-click to delete it. Drag the small dot on a line to bend it. Right-click for ready-made shapes."; break;
        case HitKind::step:
            if (auto* n = rack.findNode (h.node))
                t = h.index >= 100 ? "Click or drag: steps on and off. Ctrl+click: play the step 2x, 3x or 4x. Shift+click: tie it to the next one. Right-click for patterns."
                  : n->type == NodeType::gate ? "Drag across the bars: how loud each step is. Ctrl = steps of 10 %. Right-click for ready-made patterns."
                                              : NodeSpecs::scaleOf (n->util->norm[NodeSpecs::sScale].load()) > 0 ? "Drag across the bars: they snap to the notes of the scale. Right-click for repeats and ready-made patterns."
                                              : "Drag across the bars to draw the values. Ctrl = steps of 10 %. Right-click for ready-made patterns.";
            break;
        case HitKind::env:        t = h.index >= 3 ? "Drag up or down to bend this line. Double-click = back to normal." : h.index == 1 ? "Left and right: decay. Up and down: sustain. Shift = fine."
                                    : h.index == 0 ? "Attack: drag left or right (Shift = fine)." : h.index == 2 ? "Release: drag left or right (Shift = fine)." : "Drag the points to shape the envelope."; break;
        case HitKind::play:
            if (auto* n = rack.findNode (h.node)) t = NodeSpecs::isSteps (n->type) ? "Run it without playing the project. Click again to stop." : "Play it once, without a note.";
            break;
        case HitKind::power:      t = "Bypass on/off."; break;
        case HitKind::solo:       t = "Solo: hear only this node's output."; break;
        case HitKind::edit:       t = "Open the plugin's window."; break;
        case HitKind::param:
            if (auto* n = rack.findNode (h.node); n != nullptr && n->type == NodeType::ramp && (h.index == NodeSpecs::rStart || h.index == NodeSpecs::rBars || h.index == NodeSpecs::rLevel))
            {
                t = h.index == NodeSpecs::rStart ? "What starts it: the track's notes, pressing play, the track's audio getting louder than Level, or every few bars of the project."
                  : h.index == NodeSpecs::rBars  ? "How often it starts again, locked to the project's bars." : "The track's audio has to get louder than this to start it. The bar under the picture shows both.";
                break;
            }
            if (auto* n = rack.findNode (h.node))
            {
                using namespace NodeSpecs;
                const char* x = nullptr;
                if (n->type == NodeType::sidechain)
                    x = h.index == scGain ? "Louder or quieter, for all three outputs." : h.index == scThreshold ? "The yellow output ticks every time the sound gets louder than this." : "How slowly Level (purple) comes back down.";
                if (n->type == NodeType::lfo)
                    x = h.index == lRestart ? "Song: follows the project. Notes: every note starts it again. Audio: when the track's sound comes in. Free: never."
                      : h.index == lDelay ? "How long it waits before it starts, after every restart. Click the number to switch between note lengths and ms."
                      : h.index == lFade ? "Grows from nothing to its full depth over this time, once the Delay is over."
                      : h.index == lDir ? "One way: from where the knob is. Both ways: swings around it." : h.index == lSmooth ? "Rounds the corners. On Random it glides from one value to the next." : nullptr;
                else if (n->type == NodeType::adsr)
                    x = h.index == eStart ? "What plays it: the track's notes, pressing play, the track's audio getting louder than Level, or every few bars."
                      : h.index == eHold ? "How long it's held before the release." : h.index == eVelocity ? "How much softer notes make it lower." : nullptr;
                else if (isSteps (n->type))
                    x = h.index == sRun ? (n->type == NodeType::gate ? "Song: while the project plays. Notes: only while a note is held. Audio: from the moment a sound comes in. The rest goes through untouched."
                                                                     : "Song: follows the project. Notes: while a note is held. Audio: from the moment a sound comes in.")
                      : h.index == sScale && n->type == NodeType::sequencer ? "Snaps the bars to the notes of a scale. Pitch (orange) plays an oscillator with them, Steps (purple) on Semitones lands on them too."
                      : h.index == sRoot && n->type == NodeType::sequencer ? "The note at the bottom of the bars. Played note: follows what you play."
                      : h.index == sRange && n->type == NodeType::sequencer ? "How many octaves the bars cover."
                      : h.index == sLength ? "How long each step stays on." : h.index == sChance ? "How often the steps play. The same every time you play the song." : h.index == sSwing ? "Makes every second step late. 67 % = triplet feel."
                      : h.index == sFloor && n->type == NodeType::gate ? "How much still comes through when it's closed." : h.index == sGlide && n->type == NodeType::sequencer ? "Slides from one value to the next." : nullptr;
                if (x != nullptr) { t = x; break; }
            }
            t = "Drag to change (Shift = fine). Double-click = default. Right-click to assign to a macro."; break;
        case HitKind::header:
        case HitKind::node:
            if (auto* n = rack.findNode (h.node))
                t = n->type == NodeType::plugin ? (n->plugin != nullptr ? "Double-click to open the plugin. Right-click for more."
                                                                        : "Double-click to load a plugin into this slot.")
                                                : n->spec().help;
            break;
        case HitKind::none:
        default:
            t = "Drag = move around, Ctrl+drag = select several, wheel = zoom. Right-click or double-click to add something.";
            break;
    }
    if (t != hint) { hint = t; repaint(); }
}

void Canvas::mouseMove (const MouseEvent& e)
{
    const auto c = toCanvas (e.position);
    lastMouse = e.position;
    if (choice.node != 0 && choice.open && ! choice.target && sideAt (choice, c) > -2)
    {
        hover = { choice.input ? HitKind::inPort : HitKind::outPort, choice.node, choice.port, 0 };
        hint = "Drag from Both, Left or Right.";
        setMouseCursor (MouseCursor::PointingHandCursor);
        repaint();
        return;
    }
    const auto h = hitTest (c);
    offerSides (h.wire == 0 ? h : Hit(), c, false);
    if (h.kind != hover.kind || h.node != hover.node || h.index != hover.index || h.wire != hover.wire)
    {
        hover = h;
        repaint();
    }
    updateHint (h);
    bool sideways = h.kind == HitKind::wirePan;
    if (h.kind == HitKind::param)
        if (auto* n = rack.findNode (h.node))
        {
            const auto k = n->spec().params[(size_t) h.index].kind;
            sideways = k == ParamKind::slider || k == ParamKind::balance || k == ParamKind::crossover;
        }
    if (h.kind == HitKind::plugRow) sideways = true;
    if (h.kind == HitKind::play || h.kind == HitKind::ctrlOut || h.kind == HitKind::modEnd || qualityArea.contains (e.getPosition())) { setMouseCursor (MouseCursor::PointingHandCursor); return; }
    if (h.kind == HitKind::shape) { setMouseCursor (MouseCursor::CrosshairCursor); return; }
    setMouseCursor (sideways ? MouseCursor::LeftRightResizeCursor
                    : h.kind == HitKind::param || h.kind == HitKind::wireHandle || h.kind == HitKind::modDot ? MouseCursor::UpDownResizeCursor
                    : h.kind == HitKind::header || h.kind == HitKind::node ? MouseCursor::DraggingHandCursor
                    : MouseCursor::NormalCursor);
}

Canvas::Snap Canvas::findSnap (int uid) const
{
    Snap best;
    auto* n = rack.findNode (uid);
    if (n == nullptr) return best;
    const auto L = layoutFor (*n);

    // a box with no wires, held over a wire: insert it there
    if (n->numInputs() > 0 && n->numOutputs() > 0 && ! rack.hasWires (uid))
    {
        const auto area = L.box.reduced (6.0f, 0.0f);
        float bestD = 1.0e9f;
        for (auto& w : rack.getWires())
        {
            const auto path = wirePath (w);
            if (path.isEmpty()) continue;
            Point<float> near;
            path.getNearestPoint (area.getCentre(), near);
            const float d = near.getDistanceFrom (area.getCentre());
            if (area.contains (near) && d < bestD) { bestD = d; best = {}; best.wire = w.uid; }
        }
        if (best.valid()) return best;
    }

    // right next to a free pin of another box: connect them
    float bestD = 1.0e9f;
    auto freePorts = [&] (const RackNode& x, bool input)
    {
        std::vector<int> ports;
        for (int p = 0; p < (input ? x.numInputs() : x.numOutputs()); ++p)
            if (x.portInUse (input, p) && ! rack.portHasWires (x.uid, input, p)) ports.push_back (p);
        return ports;
    };
    auto sideFree = [&] (const RackNode& x, bool input)
    {
        for (int p = 0; p < (input ? x.numInputs() : x.numOutputs()); ++p) if (rack.portHasWires (x.uid, input, p)) return false;
        return true;
    };
    for (auto& op : rack.getNodes())
    {
        auto& o = *op;
        if (o.uid == uid) continue;
        const auto O = layoutFor (o);
        auto tryPair = [&] (const RackNode& src, const Layout& LS, const RackNode& dst, const Layout& LD)
        {
            for (int sp : freePorts (src, false))
                for (int dp : freePorts (dst, true))
                {
                    const auto a = LS.freePin (false, sp), b = LD.freePin (true, dp);
                    const float dx = b.x - a.x, dy = std::abs (b.y - a.y);
                    if (dx < -14.0f || dx > 40.0f || dy > 22.0f) continue;
                    const float d = std::abs (dx) + dy * 2.0f;
                    if (d < bestD && rack.canConnect (src.uid, sp, dst.uid, dp)) { bestD = d; best = { 0, src.uid, sp, dst.uid, dp }; }
                }
        };
        if (sideFree (*n, true))  tryPair (o, O, *n, L);
        if (sideFree (*n, false)) tryPair (*n, L, o, O);
    }
    return best;
}

void Canvas::setMixerChannels (RackNode& n, int ch)
{
    ch = jlimit (NodeSpecs::mixerMinChannels, NodeSpecs::mixerMaxChannels, ch);
    setParamNorm (n, 0, (float) (ch - NodeSpecs::mixerMinChannels) / (float) (NodeSpecs::mixerMaxChannels - NodeSpecs::mixerMinChannels));
}

void Canvas::showLaneMenu (int uid, int lane)
{
    auto* n = rack.findNode (uid);
    if (n == nullptr || n->util == nullptr) return;
    PopupMenu m;
    m.addSectionHeader ("Channel " + String (lane + 1));
    m.addItem ("Copy channel", [this, uid, lane]
    {
        if (auto* x = rack.findNode (uid))
            for (int k = 0; k < NodeSpecs::mixerPerChannel; ++k) copiedLane[(size_t) k] = x->util->norm[(size_t) NodeSpecs::mixerParam (lane, k)].load();
        laneCopied = true;
    });
    m.addItem ("Paste channel", laneCopied, false, [this, uid, lane]
    {
        if (auto* x = rack.findNode (uid))
            for (int k = 0; k < NodeSpecs::mixerPerChannel; ++k) setParamNorm (*x, NodeSpecs::mixerParam (lane, k), copiedLane[(size_t) k]);
    });
    m.addItem ("Reset channel", [this, uid, lane]
    {
        if (auto* x = rack.findNode (uid))
            for (int k = 0; k < NodeSpecs::mixerPerChannel; ++k)
                setParamNorm (*x, NodeSpecs::mixerParam (lane, k), x->spec().params[(size_t) NodeSpecs::mixerParam (lane, k)].defaultNorm);
    });
    m.addSeparator();
    m.addItem ("Module menu...", [this, uid] { showNodeMenu (uid); });
    m.showMenuAsync (menuAt (this));
}

// Puts the wires of every input and output in the order of the boxes they go to, so they don't cross at the pins
void Canvas::untangle (int uid)
{
    for (int pass = 0; pass < (uid != 0 ? 1 : 4); ++pass)      // moving one end changes where the other ones point
        for (auto& np : rack.getNodes())
        {
            auto& n = *np;
            if (uid != 0 && n.uid != uid) continue;
            auto sorted = [&] (std::vector<int> ids, std::function<float (int)> farEnd)
            {
                std::map<int, float> y;
                for (int w : ids) y[w] = farEnd (w);
                std::stable_sort (ids.begin(), ids.end(), [&] (int a, int b) { return y[a] < y[b]; });
                return ids;
            };
            for (bool input : { true, false })
                for (int port = 0; port < (input ? n.numInputs() : n.numOutputs()); ++port)
                    rack.orderWires (sorted (rack.wiresOn (n.uid, input, port), [&] (int w)
                    {
                        Point<float> a, b;
                        auto* x = rack.findWire (w);
                        return x != nullptr && wireEnds (*x, a, b) ? (input ? a.y : b.y) : 0.0f;
                    }), input);
            for (int port = 0; port < (int) n.spec().ctrlOuts.size(); ++port)
                rack.orderMods (sorted (rack.modsOn (n.uid, port), [&] (int w)
                {
                    Point<float> a, b;
                    auto* x = rack.findModWire (w);
                    return x != nullptr && modEnds (*x, a, b) ? b.y : 0.0f;
                }));
        }
    rack.captureHistory();
    repaint();
}

void Canvas::setParamNorm (RackNode& n, int p, float v)
{
    if (n.util == nullptr) return;
    n.util->norm[(size_t) p].store (jlimit (0.0f, 1.0f, v));
    repaint();
}

// Take hold of one end of a control wire. It stays connected until the mouse is let go.
void Canvas::pickUpMod (int wireUid, bool sourceEnd)
{
    auto* w = rack.findModWire (wireUid);
    if (w == nullptr) return;
    modding = true;
    modHeld = wireUid;
    modOver = {};
    modDepth = w->amount();
    modKind = w->kind;
    modFromInput = sourceEnd;       // the end that stays is the one on the knob
    modNode = sourceEnd ? w->dstNode : w->srcNode;
    modPort = sourceEnd ? w->index   : w->srcPort;
}

void Canvas::mouseDown (const MouseEvent& e)
{
    if (editor.picker.isVisible()) { editor.picker.close(); down = {}; return; }       // clicking elsewhere closes the list
    grabKeyboardFocus();
    if (qualityArea.contains (e.getPosition())) { down = {}; showQualityMenu(); return; }
    const auto c = toCanvas (e.position);
    down = hitTest (c);
    message = {};
    wireSide = 0;
    if (choice.node != 0 && choice.open && ! choice.target && sideAt (choice, c) > -2)
    {
        down = { choice.input ? HitKind::inPort : HitKind::outPort, choice.node, choice.port, 0 };
        wireSide = jmax (0, sideAt (choice, c));
    }
    choice = {};
    lastMouse = e.position;
    downScreen = e.position;
    fineDrag = e.mods.isShiftDown();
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
            case HitKind::modDot:
            case HitKind::modWire:
            case HitKind::modEnd:     showModMenu (down.wire); break;
            case HitKind::ctrlOut:
            case HitKind::ctrlIn:     if (down.wire != 0) showModMenu (down.wire); else showNodeMenu (down.node); break;
            case HitKind::step:       showStepMenu (down.node, down.index % 100); break;
            case HitKind::shape:      if (auto* n = rack.findNode (down.node)) showShapeMenu (down.node, shapeHandleAt (*n, c)); break;
            case HitKind::wire:
            case HitKind::wirePan:
            case HitKind::wireHandle: showWireMenu (down.wire, c); break;
            case HitKind::lane:       showLaneMenu (down.node, down.index); break;
            case HitKind::none:       showCanvasMenu (c); break;
            default:                  if (down.node != 0) { selected = { down.node }; showNodeMenu (down.node); } break;
        }
        down = {};
        return;
    }

    switch (down.kind)
    {
        case HitKind::ctrlOut:
            if (down.wire != 0)
            {
                if (e.mods.isAltDown()) rack.removeModWire (down.wire); else pickUpMod (down.wire, true);
                wireEnd = c;
                break;
            }
            modding = true; modFromInput = false; modHeld = 0;
            modNode = down.node; modPort = down.index; modDepth = 0.0f;
            wireEnd = c; modOver = {};
            break;
        case HitKind::ctrlIn:
        case HitKind::modEnd:
            wireEnd = c;
            if (rack.findModWire (down.wire) != nullptr)
            {
                if (e.mods.isAltDown()) rack.removeModWire (down.wire); else pickUpMod (down.wire, false);
                break;
            }
            modding = true; modOver = {}; modDepth = 0.0f; modHeld = 0;
            modFromInput = true; modKind = ModWire::pin; modNode = down.node; modPort = down.index;
            break;
        case HitKind::modWire:
            if (e.mods.isAltDown()) rack.removeModWire (down.wire);
            break;
        case HitKind::modDot:
            if (auto* w = rack.findModWire (down.wire)) paramStart = w->amount();
            break;
        case HitKind::plugRow:
            if (auto* p = rack.pluginMod (down.node, down.index))
            {
                // the two round handles are the ends, anything else moves the whole range
                plugFrom = p->base.load();
                plugTo = jlimit (0.0f, 1.0f, plugFrom + plugDepth (down.node, down.index));
                plugPart = 0;
                if (auto* n = rack.findNode (down.node))
                    for (auto& r : layoutFor (*n).plugRows)
                        if (r.param == down.index)
                        {
                            const auto t = plugTrack (r.area);
                            const float a = std::abs (c.x - (t.getX() + plugFrom * t.getWidth())), b = std::abs (c.x - (t.getX() + plugTo * t.getWidth()));
                            if (jmin (a, b) < 9.0f) plugPart = b <= a + 1.0f ? 2 : 1;
                        }
            }
            break;
        case HitKind::oscType:
        {
            const NodeType kinds[] = { NodeType::oscSaw, NodeType::oscTriangle, NodeType::oscSquare };
            rack.setOscType (down.node, kinds[down.index]);
            break;
        }
        case HitKind::play:
            if (auto* n = rack.findNode (down.node)) 
            {
                if (auto* x = dynamic_cast<SignalProcessor*> (n->util)) x->tryIt = true;
                else static_cast<ControlProcessor*> (n->util)->tryIt = true;
            }
            break;
        case HitKind::step:
            if (auto* n = rack.findNode (down.node)) stepDown (*n, c, e.mods);
            dragCanvas = c;
            break;
        case HitKind::env:
            if (auto* n = rack.findNode (down.node))
            {
                for (size_t k = 0; k < 3; ++k) envStart[k] = n->util->norm[k == 0 ? (size_t) NodeSpecs::eAttack : k == 1 ? (size_t) NodeSpecs::eDecay : (size_t) NodeSpecs::eRelease].load();
                dragCanvas = c;
            }
            break;
        case HitKind::shape:
            if (auto* n = rack.findNode (down.node)) shapeDown (*n, c);
            break;
        case HitKind::outPort:
        case HitKind::inPort:
        {
            const bool input = down.kind == HitKind::inPort;
            rewiring = false;
            dropDefault = wireSide;         // a wire that starts on the left arrives on the left, unless another side is chosen
            if (auto* w = down.wire != 0 ? rack.findWire (down.wire) : nullptr)
            {
                // pick up this wire and keep its other end: re-plug it or drop it to remove it
                rewiring = true;
                rewireGain = w->gainDb();
                rewirePan = w->balance();
                wireSide    = input ? w->srcSide() : w->dstSide();      // the end that stays
                dropDefault = input ? w->dstSide() : w->srcSide();      // the end being moved keeps its side unless another is chosen
                wiringFromOutput = input;
                wireNode = input ? w->srcNode : w->dstNode;
                wirePort = input ? w->srcPort : w->dstPort;
                {
                    const auto ids = rack.wiresOn (wireNode, ! input, wirePort);
                    keptPosition = (int) (std::find (ids.begin(), ids.end(), w->uid) - ids.begin());
                }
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
        case HitKind::wirePan:
            if (auto* w = rack.findWire (down.wire)) paramStart = w->balance();
            break;
        case HitKind::addLane:
        case HitKind::removeLane:
            if (auto* n = rack.findNode (down.node))
                setMixerChannels (*n, NodeSpecs::mixerChannels (n->util->norm[0].load()) + (down.kind == HitKind::addLane ? 1 : -1));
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
                if (ps.kind == ParamKind::menu) { showChoices (down.node, down.index); down = {}; return; }
                if (ps.kind == ParamKind::toggle)
                    setParamNorm (*n, down.index, n->util->norm[(size_t) down.index].load() > 0.5f ? 0.0f : 1.0f);
                else if (ps.steps > 0)
                {
                    const auto r = layoutFor (*n).params[(size_t) down.index];
                    const int seg = jlimit (0, ps.steps - 1, (int) ((c.x - r.getX()) / r.getWidth() * (float) ps.steps));
                    setParamNorm (*n, down.index, (float) seg / (float) (ps.steps - 1));
                }
                else paramStart = n->util->norm[(size_t) down.index].load();
                if (n->type == NodeType::mixer && down.index >= 25 && down.index < 25 + NodeSpecs::mixerMaxChannels && paramStart < 0.005f)      // from where it is by itself
                    paramStart = 0.005f + 0.995f * NodeSpecs::enterAt (0.0f, down.index - 25, NodeSpecs::mixerChannels (n->util->norm[0].load()));
            }
            break;
        case HitKind::header:
        case HitKind::lane:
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
            if (e.mods.isCommandDown() || e.mods.isShiftDown())
            {
                // draw a box around the modules to select; with Shift they're added to the selection
                if (! e.mods.isShiftDown()) selected.clear();
                lasso = true;
                lassoStart = lassoEnd = c;
                lassoKeep = selected;
                break;
            }
            selected.clear();
            panning = true;
            break;
    }
    repaint();
}

void Canvas::mouseDrag (const MouseEvent& e)
{
    const auto c = toCanvas (e.position);
    if (e.position.getDistanceFrom (downScreen) > 2.0f) dragging = true;

    if (e.mods.isShiftDown() != fineDrag)
    {
        // Shift pressed or released mid-drag: carry on from the current value, so nothing jumps
        fineDrag = e.mods.isShiftDown();
        if (down.kind == HitKind::modDot) { if (auto* w = rack.findModWire (down.wire)) { paramStart = w->amount(); downScreen = lastMouse; } }
        else if (down.kind == HitKind::plugRow) { if (auto* p = rack.pluginMod (down.node, down.index)) { plugFrom = p->base.load(); plugTo = jlimit (0.0f, 1.0f, plugFrom + plugDepth (down.node, down.index)); downScreen = lastMouse; } }
        else if (down.kind == HitKind::param)
        {
            if (auto* n = rack.findNode (down.node)) if (n->util != nullptr) { paramStart = n->util->norm[(size_t) down.index].load(); downScreen = lastMouse; }
        }
        else if (down.kind == HitKind::wireHandle || down.kind == HitKind::wirePan)
        {
            if (auto* w = rack.findWire (down.wire)) { paramStart = down.kind == HitKind::wirePan ? w->balance() : w->gainDb(); downScreen = lastMouse; }
        }
    }

    if (lasso)
    {
        lassoEnd = c;
        const Rectangle<float> r (lassoStart, lassoEnd);
        selected = lassoKeep;
        for (auto& n : rack.getNodes())
            if (layoutFor (*n).box.intersects (r)) selected.insert (n->uid);
        repaint();
        return;
    }
    if (modding)
    {
        wireEnd = c;
        if (modFromInput) hover = hitTest (c);
        else modOver = modTargetAt (c, modNode, modPort);
        if (modHeld != 0 && ! modOver.valid() && ! (modFromInput && hover.kind == HitKind::ctrlOut)) hint = "Let go to unplug this wire.";
        else hint = modFromInput ? String ("Drag to a purple, yellow or orange output.") : modOver.kind == ModWire::plugin && modOver.valid() ? String ("Let go to pick a parameter of this plugin.")
             : modOver.valid() ? String ("Let go to connect.") : String ("Drag to a knob, a pin or a VST3. Let go on empty space to cancel.");
        lastMouse = e.position;
        repaint();
        return;
    }
    if (wiring)
    {
        wireEnd = c;
        if (choice.node != 0 && choice.target && sideAt (choice, c) > -2)
            hover = { choice.input ? HitKind::inPort : HitKind::outPort, choice.node, choice.port, 0 };
        else
        {
            hover = hitTest (c);
            const bool fits = hover.kind == (wiringFromOutput ? HitKind::inPort : HitKind::outPort) && hover.node != wireNode;
            offerSides (fits ? hover : Hit(), c, true);
        }
        hint = choice.node != 0 ? "Let go for " + String (dropDefault == 1 ? "Left" : dropDefault == 2 ? "Right" : "Both") + ", or move onto Both, Left or Right first." : String ("Drag to a pin, or drop on empty space to add a module.");
        repaint();
        return;
    }

    switch (down.kind)
    {
        case HitKind::wireHandle:
            if (auto* w = rack.findWire (down.wire))
            {
                const float sens = e.mods.isShiftDown() ? 0.012f : 0.12f;
                float db = jlimit (-60.0f, 12.0f, paramStart - (e.position.y - downScreen.y) * sens);
                if (std::abs (db) < 0.25f && ! e.mods.isShiftDown()) db = 0.0f;
                rack.setWireGain (w->uid, db);
                repaint();
            }
            break;
        case HitKind::modDot:
            if (rack.findModWire (down.wire) != nullptr)
            {
                float d = jlimit (-1.0f, 1.0f, paramStart - (e.position.y - downScreen.y) * (e.mods.isShiftDown() ? 0.0008f : 0.008f));
                if (std::abs (d) < 0.025f && ! e.mods.isShiftDown()) d = 0.0f;
                rack.setModDepth (down.wire, d);
                repaint();
            }
            break;
        case HitKind::plugRow:
            if (auto* n = rack.findNode (down.node))
            {
                const float width = (layoutFor (*n).box.getWidth() - 43.0f) * rack.viewZoom;
                float d = (e.position.x - downScreen.x) / width * (e.mods.isShiftDown() ? 0.1f : 1.0f);
                if (plugPart == 0) d = jlimit (-jmin (plugFrom, plugTo), 1.0f - jmax (plugFrom, plugTo), d);      // keeps its length
                const float from = jlimit (0.0f, 1.0f, plugFrom + (plugPart != 2 ? d : 0.0f)), to = jlimit (0.0f, 1.0f, plugTo + (plugPart != 1 ? d : 0.0f));
                rack.setPluginBase (n->uid, down.index, from);
                setPlugDepth (n->uid, down.index, to - from);
                repaint();
            }
            break;
        case HitKind::shape:
            if (auto* n = rack.findNode (down.node)) if (dragging) shapeDrag (*n, c, e.mods.isCtrlDown());
            break;
        case HitKind::step:
            if (auto* n = rack.findNode (down.node)) if (dragging) stepDrag (*n, dragCanvas, c, e.mods);
            dragCanvas = c;
            break;
        case HitKind::env:
            if (auto* n = rack.findNode (down.node)) if (dragging && down.index >= 0) envDrag (*n, down.index, c, e.mods.isShiftDown());
            break;
        case HitKind::wirePan:
            if (auto* w = rack.findWire (down.wire))
            {
                float b = jlimit (-1.0f, 1.0f, paramStart + (e.position.x - downScreen.x) * (e.mods.isShiftDown() ? 0.0014f : 0.014f));
                if (std::abs (b) < 0.06f && ! e.mods.isShiftDown()) b = 0.0f;
                rack.setWireBalance (w->uid, b);
                repaint();
            }
            break;
        case HitKind::param:
            if (auto* n = rack.findNode (down.node))
                if (const auto kind = n->spec().params[(size_t) down.index].kind; kind == ParamKind::slider || kind == ParamKind::balance || kind == ParamKind::crossover)
                {
                    const auto L = layoutFor (*n);
                    const float width = (kind == ParamKind::crossover ? L.graph.getWidth() : L.params[(size_t) down.index].getWidth() - 12.0f) * rack.viewZoom;
                    float v = jlimit (0.0f, 1.0f, paramStart + (e.position.x - downScreen.x) / width * (e.mods.isShiftDown() ? 0.1f : 1.0f));
                    if (kind == ParamKind::crossover)
                    {
                        // crossovers push against each other instead of crossing
                        const int bands = NodeSpecs::bandCount (n->util->norm[0].load());
                        const float gap = 0.04f;
                        auto at = [&] (int p) { return n->util->norm[(size_t) p].load(); };
                        int below = 0, above = 4;
                        for (int p = 1; p <= 3; ++p)
                            if (NodeSpecs::xoverUsed (p, bands))
                            {
                                if (p < down.index) below = p;
                                if (p > down.index && above == 4) above = p;
                            }
                        v = jlimit (below >= 1 ? at (below) + gap : 0.0f, jmax (below >= 1 ? at (below) + gap : 0.0f, above <= 3 ? at (above) - gap : 1.0f), v);
                    }
                    else if (! e.mods.isShiftDown() && std::abs (v - n->spec().params[(size_t) down.index].defaultNorm) < 0.02f)
                        v = n->spec().params[(size_t) down.index].defaultNorm;       // catches at 0 dB / centre
                    setParamNorm (*n, down.index, v);
                }
                else if (kind == ParamKind::field)
                {
                    // numbers: up or down, in steps that make sense for each (Shift = fine)
                    const bool fine = e.mods.isShiftDown();
                    const float up = downScreen.y - e.position.y;
                    float v = paramStart;
                    if (n->spec().category == Category::sound)
                    {
                        if (down.index == NodeSpecs::oRatio) v += up / 10.0f / (float) (NodeSpecs::numRatios - 1);
                        else if (down.index == NodeSpecs::oSemi)
                        {
                            v += up * (fine ? 0.01f : 0.2f) / 96.0f;
                            if (! fine) v = 0.5f + std::round ((v - 0.5f) * 96.0f) / 96.0f;
                        }
                        else v += up * (fine ? 0.01f : 0.25f) / 200.0f;
                    }
                    else v += up * (fine ? 0.0005f : 0.005f);
                    setParamNorm (*n, down.index, v);
                }
                else if (n->spec().params[(size_t) down.index].steps == 0)
                {
                    const float sens = e.mods.isShiftDown() ? 1.0f / 2000.0f : 1.0f / 200.0f;
                    setParamNorm (*n, down.index, paramStart - (e.position.y - downScreen.y) * sens);
                }
            break;
        case HitKind::header:
        case HitKind::lane:
        case HitKind::node:
            for (auto& [uid, start] : dragStart)
            {
                auto p = start + (c - dragCanvas);
                if (! e.mods.isAltDown())
                    p = { std::round (p.x / (gridStep * 0.5f)) * gridStep * 0.5f, std::round (p.y / (gridStep * 0.5f)) * gridStep * 0.5f };
                rack.moveNode (uid, p);
            }
            // only shown while dragging: nothing is connected until the mouse is released
            snap = dragging && dragStart.size() == 1 ? findSnap (dragStart.begin()->first) : Snap();
            if (snap.valid()) hint = snap.wire != 0 ? "Let go to insert this module on the wire." : "Let go to connect.";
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
    if (modding)
    {
        modding = false;
        const auto c = toCanvas (e.position);
        if (modHeld != 0)
        {
            // The end of an existing wire: onto something else, back where it was, or unplugged.
            // A click without a drag changes nothing.
            const int held = modHeld;
            auto* w = rack.findModWire (held);
            if (w != nullptr && dragging)
            {
                const int src = w->srcNode, sp = w->srcPort, dst = w->dstNode, kind = w->kind, index = w->index;
                if (modFromInput)
                {
                    const auto h = hitTest (c);
                    if (h.kind != HitKind::ctrlOut) rack.removeModWire (held);
                    else if (h.node == src && h.index == sp)
                    {
                        // another pin of the same output: they change places
                        const auto ids = rack.modsOn (src, sp);
                        rack.placeMod (held, h.wire == 0 ? (int) ids.size() : (int) (std::find (ids.begin(), ids.end(), h.wire) - ids.begin()));
                    }
                    else if (rack.canMod (h.node, h.index, dst, kind, index, held)) { rack.removeModWire (held); rack.addModWire (h.node, h.index, dst, kind, index, modDepth); }
                    else flash ("That output can't go there, so the wire stays where it was.");
                }
                else
                {
                    const auto t = modTargetAt (c, src, sp);
                    if (! t.valid()) rack.removeModWire (held);
                    else if (t.node != dst || t.kind != kind || t.index != index)
                    {
                        const auto ids = rack.modsOn (src, sp);
                        const int at = (int) (std::find (ids.begin(), ids.end(), held) - ids.begin());
                        rack.removeModWire (held);
                        if (t.kind == ModWire::plugin && t.index < 0) showPluginParamMenu (t.node, src, sp);
                        else rack.placeMod (rack.addModWire (src, sp, t.node, t.kind, t.index, modDepth), at);
                    }
                }
            }
            modHeld = 0;
        }
        else if (modFromInput)
        {
            const auto h = hitTest (c);
            if (h.kind == HitKind::ctrlOut && rack.addModWire (h.node, h.index, modNode, ModWire::pin, modPort, 1.0f) == 0)
                flash ("Those two don't go together: yellow and purple open gates, orange is for pitch.");
        }
        else if (const auto t = modTargetAt (c, modNode, modPort); t.valid())
        {
            if (t.kind == ModWire::plugin && t.index < 0) showPluginParamMenu (t.node, modNode, modPort);
            else
            {
                auto* s = rack.findNode (modNode);
                const bool pitch = s != nullptr && s->spec().ctrlOuts[(size_t) modPort].signal == Signal::pitch;
                rack.addModWire (modNode, modPort, t.node, t.kind, t.index, modDepth != 0.0f ? modDepth : t.kind == ModWire::pin || pitch ? 1.0f : 0.5f);
                if (t.kind == ModWire::knob && modPort == 0) rack.tuneSteps (modNode);
            }
        }
        else if (const auto h = hitTest (c); h.node != 0 && h.node != modNode) flash ("This wire can't go there. Try one of the knobs that light up.");
        modOver = {};
        down = {};
        dragging = false;
        rack.captureHistory();
        repaint();
        return;
    }
    if (wiring)
    {
        wiring = false;
        const auto c = toCanvas (e.position);
        auto h = hitTest (c);
        const int overWire = h.wire;
        int side = dropDefault;
        if (choice.node != 0 && choice.target)
            if (const int k = sideAt (choice, c); k > -2)
            {
                h = { choice.input ? HitKind::inPort : HitKind::outPort, choice.node, choice.port, 0 };
                if (k >= 0) side = k;
            }
        choice = {};
        int made = 0, position = -1;
        if (rewiring && overWire != 0)       // dropped on a pin that's taken: in between, so two wires swap
        {
            const auto ids = rack.wiresOn (h.node, wiringFromOutput, h.index);
            position = (int) (std::find (ids.begin(), ids.end(), overWire) - ids.begin());
        }
        if (wiringFromOutput && h.kind == HitKind::inPort)
            made = rack.connect (wireNode, wirePort, h.node, h.index, rewiring ? rewireGain : 0.0f, rewiring ? rewirePan : 0.0f, wireSide, side);
        else if (! wiringFromOutput && h.kind == HitKind::outPort)
            made = rack.connect (h.node, h.index, wireNode, wirePort, rewiring ? rewireGain : 0.0f, rewiring ? rewirePan : 0.0f, side, wireSide);
        else if (! rewiring && h.kind == HitKind::none && e.position.getDistanceFrom (downScreen) > 12.0f)
            showCanvasMenu (c, wireNode, wirePort, wiringFromOutput, wireSide);   // drop on empty space: add something already wired
        if (made != 0 && rewiring)
        {
            rack.placeWire (made, ! wiringFromOutput, keptPosition);
            if (position >= 0) rack.placeWire (made, wiringFromOutput, position);
        }
        if (made != 0 && rack.lastConnectMadePair)
            flash ("These two wires are now a pair: one carries only the left channel, the other only the right.");
        else if (made == 0 && ! rewiring && (h.kind == HitKind::inPort || h.kind == HitKind::outPort) && h.node != wireNode && (h.kind == HitKind::inPort) == wiringFromOutput)
            flash ("Can't connect these: they're already connected that way, or it would make a loop.");
        rewiring = false;
        repaint();
    }
    if (snap.valid() && dragging && ! dragStart.empty())
    {
        const auto s = snap;
        snap = {};
        if (s.wire != 0) rack.insertOnWire (dragStart.begin()->first, s.wire);
        else             rack.addWire (s.srcNode, s.srcPort, s.dstNode, s.dstPort);
    }
    snap = {};
    lasso = false;
    if (down.kind == HitKind::param && down.index == NodeSpecs::lDelay && ! dragging)
        if (auto* n = rack.findNode (down.node); n != nullptr && n->type == NodeType::lfo)
            if (toCanvas (e.position).y > layoutFor (*n).params[NodeSpecs::lDelay].getBottom() - 15.0f) swapDelayUnit (*n);      // a click on the number
    if (down.kind == HitKind::header || down.kind == HitKind::node || down.kind == HitKind::lane)
        if (! dragging && ! e.mods.isShiftDown() && ! e.mods.isCommandDown())
            selected = { down.node };
    down = {};
    dragging = false;
    panning = false;
    hover = getLocalBounds().toFloat().contains (e.position) ? hitTest (toCanvas (e.position)) : Hit();
    rack.captureHistory();
    repaint();
}

void Canvas::mouseDoubleClick (const MouseEvent& e)
{
    const auto c = toCanvas (e.position);
    const auto h = hitTest (c);
    switch (h.kind)
    {
        case HitKind::wireHandle: rack.setWireGain (h.wire, 0.0f); break;
        case HitKind::wirePan:    rack.setWireBalance (h.wire, 0.0f); break;
        case HitKind::modDot:     rack.setModDepth (h.wire, 0.5f); break;
        case HitKind::shape:
            if (auto* n = rack.findNode (h.node); n != nullptr && ! shapeNew)
                if (const int i = shapeHandleAt (*n, c); i >= 0)
                {
                    auto p = shapeOf (*n);
                    const size_t k = (size_t) i / 2;
                    if (i % 2 == 1) p[k].bend = 0.5f;
                    else if (k > 0 && k + 1 < p.size()) p.erase (p.begin() + (int) k);
                    setShape (*n, p);
                    shapeHandle = -1;
                    rack.captureHistory();
                }
            break;
        case HitKind::env:
            if (auto* n = rack.findNode (h.node); n != nullptr && h.index >= 0)
            {
                using namespace NodeSpecs;
                auto back = [&] (int p) { n->util->norm[(size_t) p] = n->spec().params[(size_t) p].defaultNorm; };
                if (h.index >= 3) back (eBendA + h.index - 3);
                else { back (h.index == 0 ? eAttack : h.index == 1 ? eDecay : eRelease); if (h.index == 1) back (eSustain); }
                rack.captureHistory();
            }
            break;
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
                    rename (n->uid);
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
        rack.learnMod ({});
        modding = false;
        snap = {};
        choice = {};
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
    if (k == KeyPress ('a', ModifierKeys::commandModifier, 0))
    {
        selected.clear();
        for (auto& n : rack.getNodes()) selected.insert (n->uid);
        repaint();
        return true;
    }
    if (k == KeyPress (KeyPress::F2Key) && selected.size() == 1) { rename (*selected.begin()); return true; }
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
void Canvas::rename (int uid)
{
    auto* n = rack.findNode (uid);
    if (n == nullptr || n->type == NodeType::audioIn || n->type == NodeType::audioOut) return;
    const auto h = layoutFor (*n).header;
    const Rectangle<float> r (toScreen (h.getTopLeft()), toScreen (h.getBottomRight()));
    askForText (*this, r.getSmallestIntegerContainer(), "Rename", n->title(), [this, uid] (String s)
    {
        if (auto* x = rack.findNode (uid))
        {
            s = s.trim();
            const bool isDefault = x->type == NodeType::plugin ? (x->desc != nullptr && s == x->desc->name) : s == x->spec().name;
            rack.setLabel (uid, isDefault ? String() : s);       // empty or the original name = back to the default
        }
    });
}

void Canvas::flash (const String& m)
{
    message = m;
    messageUntil = Time::getMillisecondCounter() + 6000;
    repaint();
}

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
        m.addItem ("Rename...   (F2)", [this, uid] { rename (uid); });
        m.addItem ("Duplicate   (Ctrl+D)", [this, uid] { if (const int nu = rack.duplicateNode (uid)) selected = { nu }; repaint(); });
        m.addItem ("Untangle its wires", [this, uid] { untangle (uid); });
        m.addItem ("Disconnect all wires", [this, uid]
        {
            std::vector<int> ws;
            for (auto& w : rack.getWires()) if (w.srcNode == uid || w.dstNode == uid) ws.push_back (w.uid);
            for (int w : ws) rack.removeWire (w);
            rack.removeModsFor (uid, false);        // the purple, yellow and orange ones
            rack.captureHistory();
            repaint();
        });
        m.addSeparator();
        m.addItem ("Delete   (Del)", [this, uid] { rack.removeNode (uid); selected.erase (uid); repaint(); });
    }
    else
    {
        m.addItem ("Untangle its wires", [this, uid] { untangle (uid); });
        m.addItem ("Audio In and Audio Out are always there.", false, false, [] {});
    }
    m.showMenuAsync (menuAt (this));
}

void Canvas::showWireMenu (int wireUid, Point<float> pos)
{
    auto* w = rack.findWire (wireUid);
    if (w == nullptr) return;
    const float b = w->balance();
    PopupMenu m;
    const int from = w->srcSide(), to = w->dstSide();
    m.addItem ("Split into left + right", from == 0 && to == 0, false, [this, wireUid] { rack.splitWire (wireUid); repaint(); });
    const char* names[] = { "Both", "Left", "Right" };
    PopupMenu fromMenu, toMenu;
    for (int k = 0; k < 3; ++k)
    {
        fromMenu.addItem (names[k], true, from == k, [this, wireUid, k, to]   { rack.setWireSides (wireUid, k, to);   repaint(); });
        toMenu.addItem   (names[k], true, to == k,   [this, wireUid, k, from] { rack.setWireSides (wireUid, from, k); repaint(); });
    }
    m.addSubMenu ("From output: " + String (names[from]), fromMenu);
    m.addSubMenu ("To input: " + String (names[to]), toMenu);
    PopupMenu ins;
    auto place = [this, wireUid] (int uid)
    {
        // centre the new box on the spot that was clicked
        if (auto* n = rack.findNode (uid))
        {
            const auto box = layoutFor (*n).box;
            rack.moveNode (uid, n->pos - Point<float> (box.getWidth(), box.getHeight()) * 0.5f);
            rack.insertOnWire (uid, wireUid);
            selected = { uid };
            repaint();
        }
    };
    ins.addItem ("Plugin...", [this, pos, wireUid] { editor.openBrowserForNewNode (pos, 0, -1, true, wireUid); });
    ins.addItem ("Empty plugin slot", [this, pos, place] { place (rack.addEmptySlot (pos)); });
    ins.addSeparator();
    PlugRackEditor::addUtilityItems (ins, [this, pos, place] (NodeType t) { place (rack.addUtility (t, pos)); });
    m.addSubMenu ("Insert here", ins);
    m.addSeparator();
    m.addSectionHeader ("Pan");
    m.addItem ("Left only", true, b < -0.995f, [this, wireUid] { rack.setWireBalance (wireUid, -1.0f); repaint(); });
    m.addItem ("Centre (stereo)", true, std::abs (b) < 0.005f, [this, wireUid] { rack.setWireBalance (wireUid, 0.0f); repaint(); });
    m.addItem ("Right only", true, b > 0.995f, [this, wireUid] { rack.setWireBalance (wireUid, 1.0f); repaint(); });
    m.addSeparator();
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
    if (NodeSpecs::canBeModulated (n->type, param))
    {
        PopupMenu by;
        for (auto& o : rack.getNodes())
            for (int k = 0; k < (int) o->spec().ctrlOuts.size(); ++k)
                if (const int src = o->uid; rack.canMod (src, k, uid, ModWire::knob, param))
                    by.addItem (o->title() + " > " + o->spec().ctrlOuts[(size_t) k].name, [this, src, k, uid, param] { rack.addModWire (src, k, uid, ModWire::knob, param, rack.findNode (src)->spec().ctrlOuts[(size_t) k].signal == Signal::pitch ? 1.0f : 0.5f); if (k == 0) rack.tuneSteps (src); repaint(); });
        by.addSeparator();
        for (auto type : { NodeType::lfo, NodeType::adsr, NodeType::sequencer })
            by.addItem ("New " + NodeSpecs::get (type).name, [this, uid, param, type]
            {
                auto* x = rack.findNode (uid);
                if (x == nullptr) return;
                const int made = rack.addUtility (type, x->pos + Point<float> (-(type == NodeType::sequencer ? stepBoxW : rampW) - 48.0f, 72.0f));
                rack.addModWire (made, 0, uid, ModWire::knob, param, 0.5f);
                selected = { made };
                repaint();
            });
        by.addItem ("New LFO Ramp", [this, uid, param]
        {
            auto* x = rack.findNode (uid);
            if (x == nullptr) return;
            const int made = rack.addUtility (NodeType::ramp, x->pos + Point<float> (-rampW - 48.0f, 72.0f));
            rack.addModWire (made, 0, uid, ModWire::knob, param, 0.5f);
            selected = { made };
            repaint();
        });
        m.addSubMenu ("Move it with", by);
        std::vector<int> on;
        for (auto& w : rack.getModWires()) if (w.kind == ModWire::knob && w.dstNode == uid && w.index == param) on.push_back (w.uid);
        if (! on.empty()) m.addItem (on.size() == 1 ? "Remove its wire" : "Remove its wires", [this, on] { for (int w : on) rack.removeModWire (w); repaint(); });
    }
    if (n->type == NodeType::lfo && param == NodeSpecs::lDelay)
    {
        const bool ms = n->util->norm[NodeSpecs::lDelayMs].load() > 0.5f;
        m.addItem ("In note lengths", true, ! ms, [this, uid, ms] { if (auto* x = rack.findNode (uid); x != nullptr && ms) { swapDelayUnit (*x); rack.captureHistory(); repaint(); } });
        m.addItem ("In milliseconds", true, ms, [this, uid, ms] { if (auto* x = rack.findNode (uid); x != nullptr && ! ms) { swapDelayUnit (*x); rack.captureHistory(); repaint(); } });
    }
    m.addItem ("Reset to default", [this, uid, param]
    {
        if (auto* x = rack.findNode (uid)) setParamNorm (*x, param, x->spec().params[(size_t) param].defaultNorm);
    });
    m.showMenuAsync (menuAt (this));
}

void Canvas::showCanvasMenu (Point<float> pos, int connectNode, int connectPort, bool fromOutput, int side)
{
    PopupMenu m;
    m.addItem ("Add plugin...", [this, pos, connectNode, connectPort, fromOutput, side]
    {
        editor.openBrowserForNewNode (pos, connectNode, connectPort, fromOutput, 0, side);
    });
    m.addItem ("Add empty plugin slot", [this, pos, connectNode, connectPort, fromOutput, side]
    {
        const int uid = rack.addEmptySlot (pos);
        if (connectNode != 0)
        {
            if (fromOutput) rack.setWireSides (rack.addWire (connectNode, connectPort, uid, 0), side, 0);
            else rack.setWireSides (rack.addWire (uid, rack.findNode (uid)->mainOutput(), connectNode, connectPort), 0, side);
        }
    });
    m.addSeparator();
    PlugRackEditor::addUtilityItems (m, [this, pos, connectNode, connectPort, fromOutput, side] (NodeType t)
    {
        const int uid = rack.addUtility (t, pos);
        if (connectNode != 0 && uid != 0)
        {
            if (fromOutput) rack.setWireSides (rack.addWire (connectNode, connectPort, uid, 0), side, 0);
            else rack.setWireSides (rack.addWire (uid, rack.findNode (uid)->mainOutput(), connectNode, connectPort), 0, side);
        }
        selected = { uid };
        repaint();
    });
    if (connectNode == 0)
    {
        m.addSeparator();
        m.addItem ("Untangle all wires", [this] { untangle (0); });
        m.addItem ("Fit view   (F)", [this] { fitAll(); });
    }
    m.showMenuAsync (menuAt (this));
}

void Canvas::timerCallback()
{
    bool changed = false;
    if (choice.node != 0 && ! choice.open && ! wiring && Time::getMillisecondCounter() - choice.since > 200) { choice.open = true; changed = true; }
    std::map<int, float> next;
    for (auto& w : rack.getWires())
    {
        float pk = w.proc != nullptr ? w.proc->peak.exchange (0.0f) : 0.0f;
        if (w.proc != nullptr)
        {
            auto& lr = sides[w.uid];
            lr.first  = jmax (w.proc->peakL.exchange (0.0f), lr.first * 0.82f);
            lr.second = jmax (w.proc->peakR.exchange (0.0f), lr.second * 0.82f);
        }
        const float old = levels.count (w.uid) ? levels[w.uid] : 0.0f;
        const float v = jmax (pk, old * 0.82f);
        if (std::abs (v - old) > 0.004f) changed = true;
        next[w.uid] = v < 0.001f ? 0.0f : v;
    }
    levels.swap (next);
    for (size_t k = 0; k < ioLevels.size(); ++k)
    {
        const float v = jmax (proc.ioPeak[k].exchange (0.0f), ioLevels[k] * 0.82f);
        if (std::abs (v - ioLevels[k]) > 0.004f) changed = true;
        ioLevels[k] = v < 0.0005f ? 0.0f : v;
    }
    for (auto& n : rack.getNodes())
        if (n->type == NodeType::mixer && n->util != nullptr)
        {
            auto& m = meters[n->uid];
            for (size_t k = 0; k < m.size(); ++k)
            {
                const float v = jmax (n->util->channelPeak[k].exchange (0.0f), m[k] * 0.82f);
                if (std::abs (v - m[k]) > 0.004f) changed = true;
                m[k] = v < 0.001f ? 0.0f : v;
            }
        }
    for (auto& n : rack.getNodes())
        if (n->type == NodeType::ramp && n->util != nullptr && (static_cast<ControlProcessor*> (n->util)->position.load() >= 0.0f || static_cast<ControlProcessor*> (n->util)->levelNow.load() > 0.0005f)) changed = true;
    for (auto& n : rack.getNodes())
        if (auto* x = dynamic_cast<SignalProcessor*> (n->util); x != nullptr && (x->position.load() >= 0.0f || x->levelNow.load() > 0.0005f || (NodeSpecs::isSteps (n->type) && static_cast<StepProcessor*> (x)->stepNow.load() >= 0))) changed = true;
    static int tick = 0;
    // the mouse may have left without telling: a menu or another window on top, or the view zoomed away under it
    if (hover.wire != 0 && down.kind == HitKind::none && ! modding && ! wiring && tick % 3 == 0)
    {
        const auto m = getMouseXYRelative().toFloat();
        if (! isMouseOver() || ! getLocalBounds().toFloat().contains (m) || hitTest (toCanvas (m)).wire != hover.wire) { hover = {}; updateHint ({}); changed = true; }
    }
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

    addAndMakeVisible (targets);
    update();
}

void MacroStrip::MacroKnob::update()
{
    const bool f = owner.proc.rack->macro (index).follow.load();
    slider.setEnabled (! f);
    slider.setAlpha (f ? 0.35f : 1.0f);
    targets.repaint();
    repaint();
}

void MacroStrip::MacroKnob::resized()
{
    auto b = getLocalBounds().reduced (4, 0);
    targets.setBounds (b.removeFromBottom (4 * Targets::rowH));
    labelArea = b.removeFromBottom (30);
    slider.setBounds (b.withSizeKeepingCentre (jmin (b.getWidth(), b.getHeight()), jmin (b.getWidth(), b.getHeight())));
}

//==============================================================================
// What the macro moves: a slider each, with a handle at both ends of its range
Rectangle<float> MacroStrip::Targets::track (int row) const
{
    const float w = (float) getWidth() - (count() * rowH > getHeight() ? 8.0f : 0.0f);
    return { 9.0f, (float) (row * rowH - scroll) + 16.0f, w - 18.0f, 5.0f };
}

int MacroStrip::Targets::count() const { return (int) owner.owner.proc.rack->macro (owner.index).targets.size(); }

MacroStrip::Targets::Part MacroStrip::Targets::partAt (Point<float> p) const
{
    const int row = (int) std::floor ((p.y + (float) scroll) / (float) rowH);
    if (! isPositiveAndBelow (row, count())) return {};
    const auto& t = owner.owner.proc.rack->macro (owner.index).targets[(size_t) row];
    const auto tr = track (row);
    const float a = std::abs (p.x - (tr.getX() + t.lo * tr.getWidth())), b = std::abs (p.x - (tr.getX() + t.hi * tr.getWidth()));
    if (p.y < tr.getY() - 6.0f) return { row, 0 };
    return { row, jmin (a, b) > 9.0f ? 0 : b <= a + 1.0f ? 2 : 1 };
}

String MacroStrip::Targets::valueText (const MacroTarget& t, float v) const
{
    if (t.hostedParam != nullptr)
    {
        const auto s = t.hostedParam->getText (v, 12).trim();
        return s.isEmpty() ? String (roundToInt (v * 100.0f)) + " %" : s + (t.hostedParam->getLabel().isNotEmpty() && ! s.endsWithIgnoreCase (t.hostedParam->getLabel()) ? " " + t.hostedParam->getLabel() : String());
    }
    auto* n = owner.owner.proc.rack->findNode (t.nodeUid);
    return n != nullptr ? n->spec().params[(size_t) t.param].toText (v) : String();
}

void MacroStrip::Targets::paint (Graphics& g)
{
    auto& rack = *owner.owner.proc.rack;
    const auto& list = rack.macro (owner.index).targets;
    scroll = jlimit (0, jmax (0, count() * rowH - getHeight()), scroll);
    if (list.empty())
    {
        g.setColour (Pal::dim.withAlpha (0.55f));
        g.setFont (uiFont (11.0f));
        g.drawFittedText ("Right-click to choose what it moves", getLocalBounds().reduced (8, 0).withHeight (44), Justification::centred, 3);
        return;
    }
    for (int k = 0; k < (int) list.size(); ++k)
    {
        const auto& t = list[(size_t) k];
        const auto tr = track (k);
        if (tr.getBottom() < -6.0f || tr.getY() > (float) getHeight() + 16.0f) continue;
        const bool hot = over.row == k || held.row == k;
        const int part = held.row == k ? held.part : over.row == k ? over.part : -1;
        auto text = Rectangle<float> (4.0f, tr.getY() - 15.0f, tr.getRight() + 4.0f, 13.0f);
        g.setFont (uiFont (10.5f, true));
        g.setColour (hot ? Pal::text : Pal::dim);
        // the name, and while the mouse is here what the range means
        if (hot) g.drawText (valueText (t, t.lo) + "  >  " + valueText (t, t.hi), text, Justification::centredLeft, true);
        else
        {
            const auto full = rack.describeTarget (t);
            const auto name = full.fromLastOccurrenceOf (" > ", false, false), box = full.upToLastOccurrenceOf (" > ", false, false);
            g.drawText (name, text, Justification::centredLeft, true);
            const float used = GlyphArrangement::getStringWidth (g.getCurrentFont(), name) + 7.0f;
            if (text.getWidth() - used > 26.0f)
            {
                g.setColour (Pal::dim.withMultipliedAlpha (0.55f));
                g.setFont (uiFont (10.0f));
                g.drawText (box, text.withTrimmedLeft (used), Justification::centredLeft, true);
            }
        }
        g.setColour (Pal::faint.withAlpha (0.45f));
        g.fillRoundedRectangle (tr.expanded (3.0f, 0.0f), 2.5f);
        const float a = tr.getX() + t.lo * tr.getWidth(), b = tr.getX() + t.hi * tr.getWidth(), y = tr.getCentreY();
        g.setColour (Pal::accent.withAlpha (0.6f));
        g.fillRoundedRectangle (jmin (a, b), y - 2.0f, jmax (2.0f, std::abs (b - a)), 4.0f, 2.0f);
        for (int which : { 1, 2 })
        {
            const float x = which == 1 ? a : b, r = part == which ? 6.2f : 5.0f;
            g.setColour (Pal::bar);
            g.fillEllipse (x - r - 1.5f, y - r - 1.5f, r * 2 + 3, r * 2 + 3);
            g.setColour (Pal::accent);
            if (which == 2) g.fillEllipse (x - r, y - r, r * 2, r * 2);
            else            g.drawEllipse (x - r + 1.0f, y - r + 1.0f, r * 2 - 2, r * 2 - 2, 2.0f);      // a ring: where the macro is at 0
        }
        const float v = tr.getX() + jlimit (0.0f, 1.0f, rack.currentTargetValue (t)) * tr.getWidth();
        g.setColour (Colours::white);
        g.fillEllipse (v - 2.0f, y - 2.0f, 4.0f, 4.0f);
    }
    if (count() * rowH > getHeight())
    {
        const float h = (float) getHeight(), all = (float) (count() * rowH);
        g.setColour (Pal::dim.withAlpha (0.5f));
        g.fillRoundedRectangle ((float) getWidth() - 5.0f, (float) scroll / all * h, 3.5f, h * h / all, 1.7f);
    }
}

void MacroStrip::Targets::mouseMove (const MouseEvent& e)
{
    over = partAt (e.position);
    setMouseCursor (over.row >= 0 ? MouseCursor::LeftRightResizeCursor : MouseCursor::NormalCursor);
    repaint();
}

void MacroStrip::Targets::mouseDown (const MouseEvent& e)
{
    const auto p = partAt (e.position);
    if (e.mods.isPopupMenu())
    {
        if (p.row >= 0) owner.owner.showTargetMenu (owner.index, p.row); else owner.owner.showMenu (owner.index);
        return;
    }
    held = p;
    if (held.row < 0) return;
    const auto& t = owner.owner.proc.rack->macro (owner.index).targets[(size_t) held.row];
    lo = t.lo; hi = t.hi;
    lastX = e.position.x;
}

void MacroStrip::Targets::mouseDrag (const MouseEvent& e)
{
    if (held.row < 0 || held.row >= count()) return;
    float d = (e.position.x - lastX) / track (held.row).getWidth() * (e.mods.isShiftDown() ? 0.1f : 1.0f);
    lastX = e.position.x;
    if (held.part != 2) lo += d;
    if (held.part != 1) hi += d;
    float a = jlimit (0.0f, 1.0f, lo), b = jlimit (0.0f, 1.0f, hi);
    if (held.part == 0)      // the whole range keeps its length
    {
        const float shift = jmax (0.0f, -jmin (lo, hi)) - jmax (0.0f, jmax (lo, hi) - 1.0f);
        a = jlimit (0.0f, 1.0f, lo + shift); b = jlimit (0.0f, 1.0f, hi + shift);
    }
    owner.owner.proc.rack->setMacroTargetRange (owner.index, held.row, a, b);
}

void MacroStrip::Targets::mouseDoubleClick (const MouseEvent& e)
{
    const auto p = partAt (e.position);
    if (p.row < 0) return;
    const auto t = owner.owner.proc.rack->macro (owner.index).targets[(size_t) p.row];
    owner.owner.proc.rack->setMacroTargetRange (owner.index, p.row, p.part == 2 ? t.lo : 0.0f, p.part == 1 ? t.hi : 1.0f);
    held = {};
}

void MacroStrip::Targets::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    const int before = scroll;
    scroll = jlimit (0, jmax (0, count() * rowH - getHeight()), scroll - roundToInt (w.deltaY * (w.isReversed ? -1.0f : 1.0f) * 130.0f));
    if (scroll != before) { over = partAt (e.position); repaint(); }
}

//==============================================================================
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
    g.setColour (learning ? Pal::accent : Pal::light ? Pal::dim : Pal::faint.brighter (0.2f));
    g.setFont (uiFont (10.0f));
    const auto n = m.targets.size();
    String under = learning ? "Move a knob..." : n > 4 ? String ((int) n) + " targets" : String();
    if (m.follow.load() && ! learning)
    {
        const bool rise = m.riseVal.load() > 0.0001f, fall = m.fallVal.load() > 0.0001f;
        under = "Follows" + (rise ? ", rise " + delayLabel (m.riseMode.load(), m.riseVal.load()) : String()) + (fall ? ", fall " + delayLabel (m.fallMode.load(), m.fallVal.load()) : String());
    }
    g.drawText (under, lab, Justification::centredTop, true);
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

    masterKnob.addMouseListener (this, false);
    themeChanged();
    startTimerHz (20);
}

MacroStrip::~MacroStrip() { stopTimer(); }

void MacroStrip::timerCallback()
{
    static int t = 0;
    if (++t % 5 == 0) blink = ! blink;
    for (auto* k : knobs)
    {
        if (proc.rack->macro (k->index).follow.load() || proc.rack->learningMacro.load() == k->index)
            k->repaint();
        if (! proc.rack->macro (k->index).targets.empty()) k->targets.repaint();
    }
}

void MacroStrip::refresh()
{
    repaint();
    for (auto* k : knobs) k->update();
}

void MacroStrip::themeChanged() { refresh(); }

void MacroStrip::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu() && (e.eventComponent == &masterKnob || masterArea.contains (e.getEventRelativeTo (this).getPosition()))) showMasterMenu();
}

void MacroStrip::showMasterMenu()
{
    auto& rack = *proc.rack;
    int following = 0;
    for (auto& k : rack.macrosForAudio()) if (k.follow.load()) ++following;
    PopupMenu m;
    m.addSectionHeader ("Master: moves the macros that follow it");
    PopupMenu who;
    for (int i = 0; i < Rack::numMacros; ++i)
    {
        const bool on = rack.macro (i).follow.load();
        who.addItem (rack.macro (i).name, true, on, [this, i, on] { proc.rack->macro (i).follow = ! on; refresh(); });
    }
    m.addSubMenu ("Macros that follow", who);
    m.addItem ("All of them", following < Rack::numMacros, false, [this] { for (auto& k : proc.rack->macrosForAudio()) k.follow = true; refresh(); });
    m.addItem ("None", following > 0, false, [this] { for (auto& k : proc.rack->macrosForAudio()) k.follow = false; refresh(); });
    m.addSeparator();
    m.addItem ("Reverse fall: what came in last leaves first", following > 0, false, [this] { proc.rack->reverseFall (proc.lastBpm.load()); refresh(); });
    m.addItem ("Fall together: everything drops at once", following > 0, false, [this] { proc.rack->fallTogether(); refresh(); });
    m.showMenuAsync (menuAt (this));
}

void MacroStrip::showTargetMenu (int mi, int ti)
{
    auto& rack = *proc.rack;
    const auto t = rack.macro (mi).targets[(size_t) ti];
    PopupMenu m;
    m.addSectionHeader (rack.describeTarget (t));
    m.addItem ("Start here: use the parameter's value now", [this, mi, ti, t] { proc.rack->setMacroTargetRange (mi, ti, proc.rack->currentTargetValue (t), t.hi); });
    m.addItem ("End here: use the parameter's value now", [this, mi, ti, t] { proc.rack->setMacroTargetRange (mi, ti, t.lo, proc.rack->currentTargetValue (t)); });
    m.addItem ("Full range", [this, mi, ti] { proc.rack->setMacroTargetRange (mi, ti, 0.0f, 1.0f); });
    m.addItem ("Turn it around", [this, mi, ti, t] { proc.rack->setMacroTargetRange (mi, ti, t.hi, t.lo); });
    m.addSeparator();
    m.addItem ("Remove", [this, mi, ti] { proc.rack->removeMacroTarget (mi, ti); refresh(); });
    m.showMenuAsync (menuAt (this));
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
    g.setColour (Pal::masterFill);
    g.fillRoundedRectangle (m.reduced (2.0f), 8.0f);
    g.setColour (Pal::accent.withAlpha (0.5f));
    g.drawRoundedRectangle (m.reduced (2.0f), 8.0f, 1.0f);
    g.setColour (Pal::accent);
    g.setFont (uiFont (12.0f, true));
    g.drawText ("MASTER", masterArea.withHeight (22).translated (0, 4), Justification::centred);
    g.setColour (Pal::dim);
    g.setFont (uiFont (10.0f));
    g.drawText (String (proc.lastBpm.load(), 1) + " BPM", masterArea.withHeight (14).translated (0, masterKnob.getBottom() - masterArea.getY() + 4), Justification::centred);
    int following = 0;
    for (auto& k : proc.rack->macrosForAudio()) if (k.follow.load()) ++following;
    g.drawText (following == 0 ? String ("moves macros that follow it") : String (following) + (following == 1 ? " macro follows" : " macros follow"), masterArea.withHeight (14).translated (0, masterKnob.getBottom() - masterArea.getY() + 20), Justification::centred);
}

void MacroStrip::resized()
{
    auto r = getLocalBounds().reduced (8, 0);
    r.removeFromTop (20);
    r.removeFromBottom (6);
    masterArea = r.removeFromRight (150).withTrimmedLeft (8).withTop (4);
    {
        auto m = masterArea.reduced (10, 0).withTrimmedBottom (6);
        m.removeFromTop (26);
        m.removeFromBottom (40);
        masterKnob.setBounds (m.withSizeKeepingCentre (jmin (m.getWidth(), m.getHeight()), jmin (m.getWidth(), m.getHeight())));
    }
    const int w = r.getWidth() / knobs.size();
    for (int i = 0; i < knobs.size(); ++i)
        knobs[i]->setBounds (r.getX() + i * w, r.getY(), w, r.getHeight());
}

PopupMenu MacroStrip::delayMenu (int mi, bool rise)
{
    auto& m = proc.rack->macro (mi);
    const int mode = rise ? m.riseMode.load() : m.fallMode.load();
    const float val = rise ? m.riseVal.load() : m.fallVal.load();
    PopupMenu menu;
    auto set = [this, mi, rise] (int md, float v)
    {
        auto& mm = proc.rack->macro (mi);
        (rise ? mm.riseMode : mm.fallMode) = md;
        (rise ? mm.riseVal : mm.fallVal) = v;
        refresh();
    };
    for (auto& d : divisions)
    {
        const double beats = d.beats;
        menu.addItem (d.name, true, mode == 0 && std::abs (val - beats) < 0.001, [set, beats] { set (0, (float) beats); });
    }
    menu.addSeparator();
    menu.addItem ("Free time (ms)..." + (mode == 1 ? "   (" + delayLabel (mode, val) + ")" : String()), [this, mi, rise, mode, val, set]
    {
        askForText (*knobs[mi], knobs[mi]->labelArea, rise ? "Rise delay in ms" : "Fall delay in ms", mode == 1 ? String (roundToInt (val)) : "250",
                    [set] (String s) { set (1, jlimit (0.0f, 60000.0f, s.getFloatValue())); });
    });
    return menu;
}

void MacroStrip::rename (int i)
{
    askForText (*knobs[i], knobs[i]->labelArea, "Rename macro", proc.rack->macro (i).name, [this, i] (String s)
    {
        proc.rack->macro (i).name = s.trim().isEmpty() ? "Macro " + String (i + 1) : s.trim();
        refresh();
    });
}

void MacroStrip::pickFor (int mi, int uid)
{
    auto* n = proc.rack->findNode (uid);
    auto* e = findParentComponentOfClass<PlugRackEditor>();
    if (n == nullptr || n->plugin == nullptr || e == nullptr) return;
    std::vector<ParamPicker::Item> ps;
    auto& all = n->plugin->getParameters();
    for (int i = 0; i < all.size(); ++i)
    {
        const auto name = all[i]->getName (60).trim();
        bool taken = false;
        for (auto& t : proc.rack->macro (mi).targets) if (t.nodeUid == uid && t.pluginParam && t.param == i) taken = true;
        if (name.isNotEmpty() && all[i]->isAutomatable() && ! name.startsWithIgnoreCase ("MIDI CC")) ps.push_back ({ name, all[i]->getCurrentValueAsText(), i, ! taken });
    }
    e->picker.open (n->title() + ": what should " + proc.rack->macro (mi).name + " move?", std::move (ps),
        [this, mi, uid] { proc.rack->learningMacro = mi; refresh(); if (auto* x = findParentComponentOfClass<PlugRackEditor>()) x->openPluginWindow (uid); },
        [this, mi, uid] (int i) { proc.rack->addMacroTarget (mi, uid, i, true); refresh(); });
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
        if (n.plugin != nullptr) assign.addItem (n.title() + "...", [this, mi, uid] { pickFor (mi, uid); });
        else if (n.util != nullptr && n.type != NodeType::plugin)
            for (int i = 0; i < (int) n.spec().params.size(); ++i)
                if (n.spec().params[(size_t) i].kind != ParamKind::hidden) sub.addItem (n.spec().params[(size_t) i].name, [this, mi, uid, i] { proc.rack->addMacroTarget (mi, uid, i, false); refresh(); });
        if (sub.getNumItems() > 0) assign.addSubMenu (n.title(), sub);
    }
    m.addSubMenu ("Assign to", assign, assign.getNumItems() > 0);

    auto& targets = rack.macro (mi).targets;
    // the cascade: later than the Master by a delay
    auto& mac = rack.macro (mi);
    const bool f = mac.follow.load();
    m.addSeparator();
    m.addItem ("Follow the Master knob", true, f, [this, mi, f] { proc.rack->macro (mi).follow = ! f; refresh(); });
    m.addSubMenu ("Rise delay: " + delayLabel (mac.riseMode.load(), mac.riseVal.load()), delayMenu (mi, true), f);
    m.addSubMenu ("Fall delay: " + delayLabel (mac.fallMode.load(), mac.fallVal.load()), delayMenu (mi, false), f);
    const int at = roundToInt (mac.startAt.load() * 100.0f);
    PopupMenu start;
    for (int v : { 0, 10, 25, 33, 50, 66, 75 }) start.addItem (String (v) + " %", true, v == at, [this, mi, v] { proc.rack->macro (mi).startAt = (float) v / 100.0f; refresh(); });
    start.addItem ("Other...", [this, mi, at] { askForText (*knobs[mi], knobs[mi]->labelArea, "Start at (%)", String (at), [this, mi] (String t) { proc.rack->macro (mi).startAt = jlimit (0.0f, 0.95f, t.getFloatValue() / 100.0f); refresh(); }); });
    m.addSubMenu ("Waits until the Master passes: " + String (at) + " %", start, f);
    m.addSeparator();
    m.addItem ("Rename...", [this, mi] { rename (mi); });
    m.addItem ("Remove all targets", ! targets.empty(), false, [this, mi] { proc.rack->clearMacro (mi); refresh(); });
    m.showMenuAsync (menuAt (this));
}

//==============================================================================
namespace
{
    // PlugRack's own look ("Grid") is the default; the other skins are shared with all Ireground plugins
    void loadTheme()
    {
        auto& l = ith::localSkin();
        if (! l.used)
        {
            l.used = true;
            ith::ownAccent() = Colour (0xffffc24d);      // PlugRack's colour in the Simple skin
            l.def = { "Grid", 0.85f, 0xffffb84d, 0, 0xffffb84d, 0, 0.35f };
            l.file = ith::folder().getChildFile ("PlugRackTheme.json");
        }
        ith::ensureLoaded();
        ith::poll();
        Pal::apply();
    }

    const char* const themeSliders[] = { "BRIGHTNESS", "TINT STRENGTH" };
}

ThemePanel::ThemePanel() { setSize (panelW, panelH); }

Rectangle<float> ThemePanel::skinArea (int i) const
{
    const float w = ((float) panelW - 32.0f - 24.0f) / 5.0f;
    return { 16.0f + (float) i * (w + 6.0f), 46.0f, w, 28.0f };
}
Rectangle<float> ThemePanel::sliderArea (int which) const { return { 16.0f, which == 0 ? 102.0f : 270.0f, (float) panelW - 32.0f, 22.0f }; }
Rectangle<float> ThemePanel::accentArea (int i) const { return { 16.0f + (float) i * 36.0f, 154.0f, 26.0f, 26.0f }; }
Rectangle<float> ThemePanel::tintArea (int i) const { return { 16.0f + (float) i * 36.0f, 212.0f, 26.0f, 26.0f }; }
Rectangle<float> ThemePanel::resetArea() const { return { 16.0f, (float) panelH - 42.0f, 120.0f, 26.0f }; }
Rectangle<float> ThemePanel::closeArea() const { return { (float) panelW - 38.0f, 12.0f, 22.0f, 22.0f }; }

void ThemePanel::paint (Graphics& g)
{
    auto& st = ith::state();
    const auto& a = st.cur();
    const auto mouse = getMouseXYRelative().toFloat();
    const bool over = isMouseOver (true);
    auto r = getLocalBounds().toFloat();
    g.setColour (Pal::menu);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (Pal::barEdge);
    g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.2f);

    g.setColour (Pal::text);
    g.setFont (uiFont (16.0f, true));
    g.drawText ("Theme", 16, 10, 200, 26, Justification::centredLeft);
    {
        const auto c = closeArea().reduced (6.0f);
        g.setColour (over && closeArea().contains (mouse) ? Pal::text : Pal::dim);
        g.drawLine ({ c.getTopLeft(), c.getBottomRight() }, 1.8f);
        g.drawLine ({ c.getTopRight(), c.getBottomLeft() }, 1.8f);
    }

    // skins: the plugin's own look first
    for (int i = 0; i < ith::skinCount(); ++i)
    {
        const int skin = i == 0 ? ith::numSkins : i - 1;
        const auto b = skinArea (i);
        const bool on = st.skin == skin;
        g.setColour (on ? Pal::onFill : over && b.contains (mouse) ? Pal::btnOver : Pal::btn);
        g.fillRoundedRectangle (b, 7.0f);
        g.setColour (on ? ith::onColour (Pal::onFill) : Pal::text);
        g.setFont (uiFont (12.0f, true));
        g.drawText (ith::skinDef (skin).name, b, Justification::centred);
    }

    g.setFont (uiFont (10.5f, true));
    g.setColour (Pal::dim);
    g.drawText ("ACCENT", 16, 134, 200, 14, Justification::centredLeft);
    g.drawText ("BACKGROUND TINT", 16, 192, 200, 14, Justification::centredLeft);
    for (int k = 0; k < 2; ++k)
    {
        const auto s = sliderArea (k);
        const float v = k == 0 ? a.bright : a.tintStrength;
        const bool enabled = k == 0 || a.tint != 0;
        g.setFont (uiFont (10.5f, true));
        g.setColour (Pal::dim.withMultipliedAlpha (enabled ? 1.0f : 0.5f));
        g.drawText (themeSliders[k], s.translated (0, -17).withHeight (14), Justification::centredLeft);
        // as a bright setting: more to the right = lighter
        const float shown = k == 0 ? 1.0f - v : v;
        const float x0 = s.getX() + 8.0f, x1 = s.getRight() - 8.0f, y = s.getCentreY(), hx = x0 + shown * (x1 - x0);
        g.setColour (Pal::faint.withAlpha (enabled ? 0.8f : 0.4f));
        g.fillRoundedRectangle (x0, y - 2.0f, x1 - x0, 4.0f, 2.0f);
        g.setColour (Pal::accent.withMultipliedAlpha (enabled ? 1.0f : 0.4f));
        g.fillRoundedRectangle (x0, y - 2.0f, hx - x0, 4.0f, 2.0f);
        g.setColour (Pal::menu);
        g.fillEllipse (hx - 9.0f, y - 9.0f, 18.0f, 18.0f);
        g.setColour (Pal::accent.withMultipliedAlpha (enabled ? 1.0f : 0.4f));
        g.fillEllipse (hx - 7.0f, y - 7.0f, 14.0f, 14.0f);
    }

    bool isSwatch = false;
    for (int i = 0; i < ith::numAccents; ++i) if (a.accent == Colour (ith::accents[i])) isSwatch = true;
    for (int i = 0; i <= ith::numAccents; ++i)
    {
        const auto b = accentArea (i);
        const bool custom = i == ith::numAccents;
        const bool on = custom ? ! isSwatch : a.accent == Colour (ith::accents[i]);
        g.setColour (custom ? st.accentNow() : Colour (ith::accents[i]));
        g.fillEllipse (b.reduced (2.0f));
        if (custom)
        {
            g.setColour (ith::onColour (st.accentNow()));
            g.setFont (uiFont (15.0f, true));
            g.drawText ("+", b, Justification::centred);
        }
        if (on) { g.setColour (Pal::text); g.drawEllipse (b, 2.0f); }
    }
    for (int i = 0; i < ith::numTints; ++i)
    {
        const auto b = tintArea (i);
        const auto& t = ith::tints[i];
        g.setColour (ith::hsl (t.hue, jmin (100.0f, t.sat * 1.8f), 55));
        g.fillEllipse (b.reduced (2.0f));
        if (a.tint == i) { g.setColour (Pal::text); g.drawEllipse (b, 2.0f); }
    }

    const auto rb = resetArea();
    g.setColour (over && rb.contains (mouse) ? Pal::btnOver : Pal::btn);
    g.fillRoundedRectangle (rb, 6.0f);
    g.setColour (Pal::text);
    g.setFont (uiFont (12.5f, true));
    g.drawText ("Reset this skin", rb, Justification::centred);
    g.setColour (Pal::dim);
    g.setFont (uiFont (11.0f));
    g.drawFittedText (st.skin == ith::numSkins ? "Grid is PlugRack's own look" : "Shared with your other plugins",
                      Rectangle<int> (146, panelH - 42, panelW - 162, 26), Justification::centredRight, 1);
}

void ThemePanel::changed (bool store)
{
    ith::rebuild();
    if (store) ith::save();
    if (onChange) onChange();
    repaint();
}

void ThemePanel::setSlider (int which, float x)
{
    const auto s = sliderArea (which);
    const float v = jlimit (0.0f, 1.0f, (x - s.getX() - 8.0f) / (s.getWidth() - 16.0f));
    auto& a = ith::state().cur();
    if (which == 0) a.bright = 1.0f - v; else a.tintStrength = v;
    changed (false);
}

void ThemePanel::mouseDown (const MouseEvent& e)
{
    const auto p = e.position;
    auto& st = ith::state();
    auto& a = st.cur();
    dragSlider = -1;
    if (closeArea().contains (p)) { setVisible (false); return; }
    if (resetArea().contains (p)) { a = ith::State::defaults (st.skin); changed (true); return; }
    for (int i = 0; i < ith::skinCount(); ++i)
        if (skinArea (i).contains (p)) { st.skin = i == 0 ? ith::numSkins : i - 1; changed (true); return; }
    for (int i = 0; i < ith::numAccents; ++i)
        if (accentArea (i).contains (p)) { a.accent = Colour (ith::accents[i]); changed (true); return; }
    if (accentArea (ith::numAccents).contains (p))
    {
        auto pick = std::make_unique<ColourSelector> (ColourSelector::showColourAtTop | ColourSelector::showSliders | ColourSelector::showColourspace);
        pick->setCurrentColour (st.accentNow(), dontSendNotification);
        pick->setSize (260, 290);
        pick->addChangeListener (this);
        CallOutBox::launchAsynchronously (std::move (pick), localAreaToGlobal (accentArea (ith::numAccents).getSmallestIntegerContainer()), nullptr);
        return;
    }
    for (int i = 0; i < ith::numTints; ++i)
        if (tintArea (i).contains (p)) { a.tint = i; changed (true); return; }
    for (int k = 0; k < 2; ++k)
        if (sliderArea (k).contains (p)) { dragSlider = k; setSlider (k, p.x); return; }
}

void ThemePanel::mouseDrag (const MouseEvent& e) { if (dragSlider >= 0) setSlider (dragSlider, e.position.x); }
void ThemePanel::mouseUp (const MouseEvent&)     { if (dragSlider >= 0) { dragSlider = -1; changed (true); } }

void ThemePanel::mouseDoubleClick (const MouseEvent& e)
{
    const auto d = ith::State::defaults (ith::state().skin);
    if (sliderArea (0).contains (e.position)) { ith::state().cur().bright = d.bright; changed (true); }
    if (sliderArea (1).contains (e.position)) { ith::state().cur().tintStrength = d.tintStrength; changed (true); }
}

void ThemePanel::changeListenerCallback (ChangeBroadcaster* b)
{
    if (auto* c = dynamic_cast<ColourSelector*> (b)) { ith::state().cur().accent = c->getCurrentColour().withAlpha (1.0f); changed (true); }
}

//==============================================================================
QuickPrompt::QuickPrompt()
{
    setSize (250, 74);
    addAndMakeVisible (box);
    box.setFont (uiFont (15.0f));
    box.setJustification (Justification::centredLeft);
    box.setSelectAllWhenFocused (true);
    box.onReturnKey = [this] { finish (true); };
    box.onEscapeKey = [this] { finish (false); };
    box.onFocusLost = [this] { finish (true); };          // clicking elsewhere keeps what you typed
    setVisible (false);
}

void QuickPrompt::open (const String& t, const String& current, Rectangle<int> near, std::function<void (String)> f)
{
    finish (true);
    title = t;
    done = std::move (f);
    const auto area = getParentComponent()->getLocalBounds().reduced (6);
    setBounds (Rectangle<int> (near.getX() - 8, near.getY() - 30, getWidth(), getHeight()).constrainedWithin (area));
    box.setText (current, dontSendNotification);
    setVisible (true);
    toFront (false);
    box.grabKeyboardFocus();
    box.selectAll();
    // once more after a menu has closed, in case it took the focus with it
    Component::SafePointer<QuickPrompt> safe (this);
    Timer::callAfterDelay (60, [safe] { if (safe != nullptr && safe->isVisible() && ! safe->box.hasKeyboardFocus (true)) { safe->box.grabKeyboardFocus(); safe->box.selectAll(); } });
    repaint();
}

void QuickPrompt::finish (bool accept)
{
    if (done == nullptr) return;
    auto f = std::move (done);
    done = nullptr;
    const auto text = box.getText();
    setVisible (false);
    if (accept) f (text);
}

void QuickPrompt::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Pal::menu);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (Pal::accent);
    g.drawRoundedRectangle (r.reduced (0.75f), 8.0f, 1.5f);
    g.setFont (uiFont (12.0f, true));
    g.setColour (Pal::text);
    g.drawText (title, 10, 6, 130, 18, Justification::centredLeft);
    g.setFont (uiFont (10.5f));
    g.setColour (Pal::dim);
    g.drawText ("Enter = OK   Esc = cancel", 10, 6, getWidth() - 20, 18, Justification::centredRight);
}

void QuickPrompt::resized() { box.setBounds (getLocalBounds().reduced (9).removeFromBottom (32)); }
void QuickPrompt::themeChanged() { box.applyColourToAllText (Pal::text); repaint(); }

void PlugRackEditor::ask (const String& title, const String& current, Component& where, Rectangle<int> area, std::function<void (String)> done)
{
    prompt.open (title, current, getLocalArea (&where, area), [this, done] (String s)
    {
        done (s);
        proc.rack->captureHistory();
    });
}

//==============================================================================
void PlugRackEditor::undo()
{
    if (! proc.rack->undo()) return;
    canvas.clearSelection();
    canvas.flash ("Undone. Ctrl+Y brings it back.");
}

void PlugRackEditor::redo()
{
    if (! proc.rack->redo()) return;
    canvas.clearSelection();
    canvas.flash ("Redone.");
}

void PlugRackEditor::clearPatch()
{
    auto& rack = *proc.rack;
    rack.captureHistory();
    windows.clear();
    rack.makeDefault();
    rack.captureHistory();
    canvas.clearSelection();
    canvas.fitAll();
    canvas.flash ("Cleared. Undo (Ctrl+Z) brings everything back, with the plugins' settings.");
}

bool PlugRackEditor::keyPressed (const KeyPress& k)
{
    const auto mods = k.getModifiers();
    if (! mods.isCommandDown()) return false;
    const int c = CharacterFunctions::toLowerCase ((juce_wchar) k.getKeyCode());
    if (c == 'z') { if (mods.isShiftDown()) redo(); else undo(); return true; }
    if (c == 'y') { redo(); return true; }
    return false;
}

// Keys REAPER would otherwise take: passed to whatever has the focus in this window
bool PlugRackEditor::hostKey (int vk, bool ctrl, bool shift)
{
    int code = 0;
    if (ctrl && (vk == 'Z' || vk == 'Y' || vk == 'D' || vk == 'A')) code = CharacterFunctions::toLowerCase ((juce_wchar) vk);
    else if (! ctrl)
        switch (vk)
        {
            case 0x0d: code = KeyPress::returnKey; break;
            case 0x1b: code = KeyPress::escapeKey; break;
            case 0x2e: code = KeyPress::deleteKey; break;
            case 0x71: code = KeyPress::F2Key; break;
            default: break;
        }
    if (code == 0) return false;

    const KeyPress k (code, ModifierKeys ((ctrl ? ModifierKeys::commandModifier : 0) | (shift ? ModifierKeys::shiftModifier : 0)), 0);
    Component::SafePointer<Component> c (Component::getCurrentlyFocusedComponent());
    if (c == nullptr || ! (c == this || isParentOf (c))) return false;
    while (c != nullptr)
    {
        Component::SafePointer<Component> parent (c == this ? nullptr : c->getParentComponent());
        if (c->keyPressed (k)) return true;
        c = parent.getComponent();
    }
    return false;
}

void PlugRackEditor::parentHierarchyChanged()
{
    auto* peer = getPeer();
    void* h = peer != nullptr ? peer->getNativeHandle() : nullptr;
    if (h == keyWindow) return;
    if (keyWindow != nullptr) KeyForward::removeEditor (keyWindow);
    keyWindow = h;
    if (h != nullptr)
    {
        Component::SafePointer<PlugRackEditor> safe (this);
        KeyForward::addEditor (h, [safe] (int vk, bool ctrl, bool shift) { return safe != nullptr && safe->hostKey (vk, ctrl, shift); });
    }
}

//==============================================================================
PlugRackEditor::PlugRackEditor (PlugRackProcessor& p)
    : AudioProcessorEditor (p), proc ((loadTheme(), p)), canvas (p, *this), macros (p)
{
    setLookAndFeel (&look);
    for (auto* b : { &addPluginButton, &addUtilButton, &templatesButton, &openButton, &saveButton, &fitButton, &themeButton, &clearButton, &undoButton, &redoButton })
        addAndMakeVisible (b);
    addAndMakeVisible (canvas);
    addAndMakeVisible (macros);
    addChildComponent (browser);
    addChildComponent (themePanel);
    addChildComponent (prompt);
    addChildComponent (picker);
    picker.onClose = [this] { canvas.grabKeyboardFocus(); };
    clearButton.onClick = [this] { clearPatch(); };
    undoButton.onClick  = [this] { undo(); };
    redoButton.onClick  = [this] { redo(); };
    undoButton.setTooltip ("Undo (Ctrl+Z)");
    redoButton.setTooltip ("Redo (Ctrl+Y)");
    clearButton.setTooltip ("Start over with an empty patch. Undo brings it back.");
    themePanel.onChange = [this] { themeChanged(); };
    themeButton.onClick = [this] { themePanel.setVisible (! themePanel.isVisible()); themePanel.toFront (false); };

    addPluginButton.onClick = [this] { openBrowserForNewNode (canvas.centreInCanvas() - Point<float> (100.0f, 40.0f)); };
    proc.rack->onModLearned = [this] (int) { proc.rack->captureHistory(); canvas.flash ("Connected. Drag the purple dot on the wire to set how far it moves the knob."); };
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
    themeChanged();
    rack.captureHistory();
    startTimer (250);
}

void PlugRackEditor::timerCallback()
{
    // record whatever changed since the last look (menus, macros...), but never in the middle of a drag
    if (! ModifierKeys::currentModifiers.isAnyMouseButtonDown()) proc.rack->captureHistory();
    undoButton.setEnabled (proc.rack->canUndo());
    redoButton.setEnabled (proc.rack->canRedo());

    // another plugin (or another PlugRack) changed the theme
    if (++timerTicks % 4 != 0 || themePanel.isMouseButtonDown (true)) return;
    const bool reloaded = ith::poll();
    if (reloaded || shownTheme != ith::palette().version) themeChanged();
}

void PlugRackEditor::themeChanged()
{
    shownTheme = ith::palette().version;
    Pal::apply();
    look.refreshColours();
    browser.themeChanged();
    prompt.themeChanged();
    picker.themeChanged();
    macros.themeChanged();
    sendLookAndFeelChange();
    repaint();
}

PlugRackEditor::~PlugRackEditor()
{
    stopTimer();
    if (keyWindow != nullptr) KeyForward::removeEditor (keyWindow);
    keyWindow = nullptr;
    proc.rack->captureHistory();
    auto& rack = *proc.rack;
    rack.removeChangeListener (this);
    rack.onPluginGoing = nullptr;
    rack.onLearned = nullptr;
    rack.onModLearned = nullptr;
    rack.learnMod ({});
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
    if (undoButton.getX() > 270) g.drawText ("wire your plugins", t.removeFromLeft (130), Justification::centredLeft);
}

void PlugRackEditor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (46);
    {
        auto b = topBar.reduced (10, 8);
        auto put = [&b] (Component& c, int w, int gap) { c.setBounds (b.removeFromRight (w)); b.removeFromRight (gap); };
        put (themeButton, 66, 6); put (fitButton, 44, 6); put (saveButton, 84, 6); put (openButton, 72, 14);
        put (clearButton, 58, 6); put (templatesButton, 90, 6); put (addUtilButton, 84, 6); put (addPluginButton, 80, 14);
        put (redoButton, 34, 4); put (undoButton, 34, 0);
    }
    macros.setBounds (r.removeFromBottom (232));
    canvas.setBounds (r);
    browser.setBounds (canvas.getBounds().withSizeKeepingCentre (jmin (480, canvas.getWidth() - 40), jmin (560, canvas.getHeight() - 30)));

    themePanel.setTopRightPosition (getWidth() - 10, topBar.getBottom() + 8);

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

void PlugRackEditor::openBrowserForNewNode (Point<float> pos, int connectNode, int connectPort, bool fromOutput, int insertOnWire, int side)
{
    pending = { 0, pos, connectNode, connectPort, fromOutput, insertOnWire, side };
    browser.open ("Add a plugin");
}

void PlugRackEditor::openBrowserForSlot (int uid)
{
    auto* n = proc.rack->findNode (uid);
    pending = { uid, {}, 0, -1, true, 0, 0 };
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
        if (uid != 0 && pending.wire != 0) rack.insertOnWire (uid, pending.wire);
        if (uid != 0 && pending.connectNode != 0)
        {
            if (pending.fromOutput) rack.setWireSides (rack.addWire (pending.connectNode, pending.connectPort, uid, 0), pending.side, 0);
            else rack.setWireSides (rack.addWire (uid, 0, pending.connectNode, pending.connectPort), 0, pending.side);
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
    m.addSectionHeader ("Input");
    add (m, NodeType::sidechain);
    m.addSectionHeader ("Sound");
    for (auto t : { NodeType::oscSaw, NodeType::oscTriangle, NodeType::oscSquare, NodeType::noise }) add (m, t);
    m.addSectionHeader ("Modulation");
    for (auto t : { NodeType::lfo, NodeType::ramp, NodeType::adsr, NodeType::sequencer, NodeType::notes }) add (m, t);
    m.addSectionHeader ("Split / Join");
    for (auto t : { NodeType::multiband, NodeType::splitLR, NodeType::joinLR, NodeType::splitMS, NodeType::joinMS }) add (m, t);
    m.addSectionHeader ("Level");
    for (auto t : { NodeType::mixer, NodeType::gain, NodeType::gate, NodeType::mix }) add (m, t);
    m.addSectionHeader ("Stereo");
    for (auto t : { NodeType::pan, NodeType::width, NodeType::mono, NodeType::swapLR, NodeType::invert }) add (m, t);
    m.addSectionHeader ("Tone");
    for (auto t : { NodeType::multiFilter, NodeType::filter }) add (m, t);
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
            if (safe == nullptr) return;
            proc.rack->captureHistory();
            windows.clear();
            proc.rack->loadTemplate (i);
            if (i == 5) fillTransitionTemplate();
            canvas.clearSelection();
            canvas.fitAll();
            proc.rack->captureHistory();
            if (proc.rack->canUndo()) canvas.flash ("Template loaded. Undo (Ctrl+Z) brings back what you had.");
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
