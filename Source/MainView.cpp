#include "MainView.h"
using namespace juce;
using namespace look;

static constexpr float RH = 52.0f;                       // height of a row in the list
static String number (int n) { String s (n), o; for (int i = 0; i < s.length(); ++i) { if (i > 0 && (s.length() - i) % 3 == 0) o << String::charToString (0xa0); o << s[i]; } return o; }
static String lasting (double s) { return s < 60 ? String (s, s < 1 ? 2 : 1) + " s" : String ((int) s / 60) + ":" + String ((int) s % 60).paddedLeft ('0', 2); }
static String tempoText (double b) { return b <= 0 ? String() : (std::abs (b - std::round (b)) < 0.005 ? String (roundToInt (b)) : String (b, std::abs (b * 10 - std::round (b * 10)) < 0.05 ? 1 : 2)) + " BPM"; }
static float ease (float t) { t = jlimit (0.0f, 1.0f, t); const float u = 1 - t; return 1 - u * u * u * u; }
static String t8 (const char* s) { return String::fromUTF8 (s); }

// ================================================================ panels
// A part of the window with places to click. They light up softly under the mouse.
class MainView::Panel : public Component
{
public:
    struct Zone { int id; Rectangle<float> r; String tip; std::function<void (const MouseEvent&)> click; std::function<void()> drag; bool hand = true; };
    explicit Panel (MainView& v) : ui (v) { setAccessible (false); setRepaintsOnMouseActivity (false); setMouseClickGrabsKeyboardFocus (false); }
    virtual void step (float) {}
    // several zones that light up together
    virtual int groupOf (int) const { return 0; }
    float glow (int id) const { const auto i = lights.find (id); return i == lights.end() ? 0.0f : i->second; }
    float press (int id) const { return down == id && hotId == id ? 0.96f : 1.0f; }
    bool animate (float dt)
    {
        bool any = false; const float k = 1.0f - std::exp (-dt / 0.055f); const int group = hotId != 0 ? groupOf (hotId) : 0; if (hotId != 0) lights.try_emplace (hotId, 0.0f); if (group != 0) lights.try_emplace (group, 0.0f);
        for (auto i = lights.begin(); i != lights.end();) { const float want = i->first == hotId || i->first == group ? 1.0f : 0.0f; if (std::abs (i->second - want) > 0.004f) { i->second += (want - i->second) * k; any = true; } else i->second = want; if (want == 0 && i->second < 0.005f) i = lights.erase (i); else ++i; }
        return any;
    }
    void mouseMove (const MouseEvent& e) override { point (e.position); } void mouseEnter (const MouseEvent& e) override { point (e.position); } void mouseExit (const MouseEvent&) override { hover (0, {}); }
    void mouseDown (const MouseEvent& e) override { if (e.mods.isBackButtonDown() || e.mods.isForwardButtonDown()) { down = 0; return; } ui.grabKeyboardFocus(); point (e.position); down = hotId; pulled = false; quietId = hotId; hideTip(); if (down != 0) repaint(); }
    void mouseDrag (const MouseEvent& e) override { if (! pulled && down != 0 && e.getDistanceFromDragStart() > 6) { pulled = true; for (auto& z : zones()) if (z.id == down && z.drag) { auto f = z.drag; down = 0; f(); return; } } }
    void mouseUp (const MouseEvent& e) override { const int id = down; down = 0; repaint(); if (id == 0 || pulled) return; for (auto& z : zones()) if (z.id == id && z.r.contains (e.position)) { if (z.click) { auto f = z.click; f (e); } return; } }
    virtual std::vector<Zone> zones() = 0;
    virtual void point (Point<float> p) { const Zone* best = nullptr; const auto all = zones(); for (auto& z : all) if (z.r.contains (p)) best = &z; hover (best ? best->id : 0, best ? best->tip : String()); setMouseCursor (best && best->hand ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor); }
    void hover (int id, const String& t);
    // tells the tests where something is
    Rectangle<float> placeOf (int id) { for (auto& z : zones()) if (z.id == id) return z.r; return {}; }
    void look() { if (isShowing() && isMouseOver() && ! ui.testing) point (getMouseXYRelative().toFloat()); }
    int hotId = 0, down = 0, quietId = 0; void hideTip();
protected:
    // round button with a line icon
    void button (Graphics& g, int id, Rectangle<float> r, Icon i, float size, Colour c, Colour onHover = white, Colour behind = hi, float turn = 0) { const float a = glow (id); pill (g, r, behind.withMultipliedAlpha (a)); draw (g, i, r, size * press (id), mix (c, onHover, a), turn); }
    MainView& ui; std::unordered_map<int, float> lights; bool pulled = false;
};

class MainView::Tip : public Component
{
public:
    Tip() { setInterceptsMouseClicks (false, false); setAccessible (false); }
    void show (const String& s, Rectangle<int> over) { if (s != text) { text = s; since = 0; area = over; alpha = 0; setVisible (false); } }
    void step (float dt, Component& parent) { if (text.isEmpty()) return; since += dt; if (since < 0.65f) return; if (! isVisible()) { const auto f = font (13.5f, 500); const int w = jmin (parent.getWidth() - 20, roundToInt (width (f, text)) + 26); Rectangle<int> r (area.getCentreX() - w / 2, area.getBottom() + 7, w, 30); if (r.getBottom() > parent.getHeight() - 6) r.setY (area.getY() - 37); setBounds (r.constrainedWithin (parent.getLocalBounds().reduced (8))); setVisible (true); toFront (false); } if (alpha < 1) { alpha = jmin (1.0f, alpha + dt * 8); setAlpha (alpha); } }
    void paint (Graphics& g) override { pill (g, getLocalBounds().toFloat(), Colour (0xff3d4147), 10); look::words (g, text, getLocalBounds().toFloat().reduced (12, 0), font (13.5f, 500), look::text, Justification::centred); }
private:
    String text; float since = 0, alpha = 0; Rectangle<int> area;
};

void MainView::Panel::hideTip() { ui.tip->show ({}, {}); }
void MainView::Panel::hover (int id, const String& t)
{
    if (id != hotId) { hotId = id; quietId = 0; repaint(); } if (id == quietId && id != 0) return; Rectangle<int> r; if (t.isNotEmpty()) for (auto& z : zones()) if (z.id == id) r = ui.getLocalArea (this, z.r.toNearestInt()); ui.tip->show (id == 0 ? String() : t, r);
}

// buttons 4 and 5 on the side of the mouse: back and forward, never a click
static bool sideButton (const MouseEvent& e) { return e.mods.isBackButtonDown() || e.mods.isForwardButtonDown(); }

// text boxes
struct Box : TextEditor
{
    void mouseDown (const MouseEvent& e) override { if (! e.mods.isBackButtonDown() && ! e.mods.isForwardButtonDown()) TextEditor::mouseDown (e); }
    std::function<bool (const KeyPress&)> keys; std::function<void()> gone;
    Box (float px, int weight, Colour hint = dim) { setMultiLine (false); setFont (font (px, weight)); setIndents (0, 0); setBorder ({}); setPopupMenuEnabled (false); setSelectAllWhenFocused (false); hintColour = hint; setJustification (Justification::centredLeft); setEscapeAndReturnKeysConsumed (false); }
    bool keyPressed (const KeyPress& k) override { return (keys && keys (k)) || TextEditor::keyPressed (k); }
    void focusLost (FocusChangeType t) override { TextEditor::focusLost (t); if (gone) gone(); }
    Colour hintColour;
};

// ================================================================ the left side
class MainView::Side : public Panel
{
public:
    explicit Side (MainView& v) : Panel (v), name (15, 500) { addChildComponent (name); name.setIndents (14, 0); name.onReturnKey = [this] { finish(); }; name.onEscapeKey = [this] { finish(); }; name.gone = [this] { finish(); }; }
    enum { nav = 100, folderRow = 1000, folderPen = 2000, folderBin = 3000, add = 50, updateB = 60 };
    // only there when a new version waits
    bool news() const { return ui.setup.shared.updater.waiting(); }
    Rectangle<float> updateRow() const { const float h = rowH(); return { left(), (float) getHeight() - h - 12, (float) getWidth() - 2 * left(), h }; }
    int groupOf (int id) const override { return id >= folderRow ? -1 - (id % 1000) : 0; }
    // in a low window the rows move closer together, so that there is always room for a folder and the update
    float rowH() const { const float k = (float) kinds().size() + 1 + (news() ? 1.0f : 0.0f), room = (float) getHeight() - logoH() - 28 - 5 * (float) kinds().size() - (news() ? 20.0f : 0.0f); return jlimit (26.0f, ui.rowHeight(), room / (k + 1)); }
    float left() const { return ui.mid() ? 9.0f : 12.0f; }
    Rectangle<float> navRow (int i) const { const float h = rowH(); return { left(), logoH() + (float) i * (h + 5) + (i > 0 ? 16.0f : 0.0f), (float) getWidth() - 2 * left(), h }; }
    float logoH() const { return ui.mid() ? 70.0f : 76.0f; }
    Rectangle<float> heading() const { const auto r = navRow ((int) kinds().size() - 1); return r.withY (r.getBottom() + (ui.mid() ? 8.0f : 12.0f)); }
    Rectangle<float> folders() const { const auto r = heading(); return r.withY (r.getBottom() + 2).withBottom (news() ? updateRow().getY() - 8 : (float) getHeight()); }
    Rectangle<float> folderAt (int i) const { const auto a = folders(); return { a.getX(), a.getY() + (float) i * (rowH() + 2) - scroll, a.getWidth(), rowH() }; }
    std::vector<Zone> zones() override
    {
        std::vector<Zone> z; const auto& k = kinds(); for (int i = 0; i < (int) k.size(); ++i) { const String id = k[(size_t) i].id; z.push_back ({ nav + i, navRow (i), {}, [this, id] (auto&) { if (id == "Fav") ui.where.toBag (id); else ui.where.toKind (id); ui.changed(); }, {} }); }
        const auto h = heading(); z.push_back ({ add, { h.getRight() - 39, h.getCentreY() - 17, 34, 34 }, "New folder", [this] (auto&) { ui.newFolder ({}); }, {} }); if (news()) z.push_back ({ updateB, updateRow(), {}, [this] (auto&) { ui.openPop ("update"); }, {} });
        const auto area = folders(); for (int i = 0; i < (int) ui.prefs.folders.size(); ++i)
        {
            const auto r = folderAt (i); if (r.getBottom() < area.getY() + 4 || r.getY() > area.getBottom()) continue; const String id = ui.prefs.folders[(size_t) i].id; if (ui.editing == id) continue;
            z.push_back ({ folderRow + i, r, {}, [this, id] (auto&) { ui.where.toBag (id); ui.changed(); }, {} }); z.push_back ({ folderPen + i, pen (r), "Rename", [this, id] (auto&) { ui.editing = id; edit(); }, {} }); z.push_back ({ folderBin + i, bin (r), "Delete folder (your samples stay)", [this, id] (auto&) { ui.deleteFolder (id); }, {} });
        }
        return z;
    }
    static Rectangle<float> bin (Rectangle<float> r) { return { r.getRight() - 34, r.getCentreY() - 15, 30, 30 }; } static Rectangle<float> pen (Rectangle<float> r) { return bin (r).translated (-34, 0); }
    // where a dragged sound would land
    String dropAt (Point<float> p) const { if (! getLocalBounds().toFloat().contains (p)) return {}; if (navRow (0).expanded (0, 6).contains (p)) return "Fav"; if (heading().expanded (0, 2).contains (p)) return "new"; const auto a = folders(); if (a.contains (p)) for (int i = 0; i < (int) ui.prefs.folders.size(); ++i) if (folderAt (i).contains (p)) return ui.prefs.folders[(size_t) i].id; return {}; }
    void edit() { for (int i = 0; i < (int) ui.prefs.folders.size(); ++i) if (ui.prefs.folders[(size_t) i].id == ui.editing) { const auto a = folders(); const auto r0 = folderAt (i); if (r0.getBottom() > a.getBottom()) scroll = jmax (0.0f, scroll + r0.getBottom() - a.getBottom() + 14); name.setBounds (folderAt (i).toNearestInt()); name.setText (ui.prefs.folders[(size_t) i].name, false); name.setVisible (true); name.grabKeyboardFocus(); name.selectAll(); repaint(); return; } }
    void finish() { if (ui.editing.isEmpty()) return; const String id = ui.editing; ui.editing = {}; name.setVisible (false); ui.renameFolder (id, name.getText()); }
    void resized() override { slide = target(); clampScroll(); }
    void clampScroll() { const float full = (float) ui.prefs.folders.size() * (rowH() + 2) + 14; scroll = jlimit (0.0f, jmax (0.0f, full - folders().getHeight()), scroll); }
    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) override { if (e.position.y > heading().getBottom() && ui.editing.isEmpty()) { scroll -= w.deltaY * 220; clampScroll(); repaint(); point (e.position); } }
    int index() const { const auto& k = kinds(); for (int i = 0; i < (int) k.size(); ++i) if (ui.where.kind == k[(size_t) i].id) return i; return -1; }
    float target() const { return navRow (jmax (0, index())).getY(); }
    void step (float dt) override
    {
        const float want = target(); const bool on = index() >= 0; if (shown < 0.02f) slide = want; bool any = false; if (std::abs (want - slide) > 0.2f) { slide += (want - slide) * (1 - std::exp (-dt / 0.055f)); any = true; } else slide = want;
        const float a = on && ! ui.dragging ? 1.0f : 0.0f; if (std::abs (a - shown) > 0.01f) { shown += (a - shown) * (1 - std::exp (-dt / 0.05f)); any = true; } else shown = a; const float d = ui.dragging ? 1.0f : 0.0f; if (std::abs (d - fade) > 0.01f) { fade += (d - fade) * (1 - std::exp (-dt / 0.05f)); any = true; } else fade = d; if (any) repaint();
    }
    void paint (Graphics& g) override
    {
        g.fillAll (sidebar); const bool mid = ui.mid(); const float x = left() + (mid ? 12.0f : 14.0f); logo (g, { x, logoH() * 0.5f - 13, 24.4f, 26 }); look::words (g, "Obsidian Samples", { x + 24 + (mid ? 10.0f : 12.0f), 0, (float) getWidth() - x - 34, logoH() }, font (mid ? 15.0f : 17.0f, 700, -0.01f), text);
        const auto& k = kinds(); const int on = index(); if (shown > 0.01f) pill (g, navRow (0).withY (slide), cream.withMultipliedAlpha (shown), 14);
        for (int i = 0; i < (int) k.size(); ++i)
        {
            const String id = k[(size_t) i].id; const auto r = navRow (i); const bool fav = i == 0, sel = i == on, none = ! fav && ! ui.where.has (id); const bool lit = fav && (ui.hot == "Fav" || ui.flash == "Fav");
            if (i == 1) { g.setColour (Colour (0xff3d4045)); g.fillRoundedRectangle (r.getX() + 12, r.getY() - 12, r.getWidth() - 24, 2, 1); } else if (i > 1 && ! sel && i - 1 != on) { g.setColour (Colour (0xff33363a)); g.fillRect (r.getX() + 14, r.getY() - 3, r.getWidth() - 28, 1.0f); }
            Colour c = sel ? mix (soft, ink, shown * (1 - jmin (1.0f, std::abs (slide - r.getY()) / r.getHeight()))) : mix (soft, white, glow (nav + i)); float a = none && ! sel ? 0.34f : 1.0f;
            if (fav) { if (lit) { pill (g, r, cream, 14); c = ink; } else if (fade > 0.01f) { pill (g, r, Colour (0xff33373b).withMultipliedAlpha (fade), 14); c = mix (c, white, fade); } } else a *= 1 - 0.78f * fade;
            if (! sel && ! lit) pill (g, r, white.withAlpha (0.06f * glow (nav + i) * (1 - fade)), 14); c = c.withMultipliedAlpha (a); kind (g, id, Rectangle<float> (r.getX() + 14, r.getCentreY() - 12.5f, 25, 25), c);
            const String n = (ui.where.q.isNotEmpty() || ui.where.pack.isNotEmpty()) && ! fav && ui.where.count (id) > 0 ? number (ui.where.count (id)) : String(); look::words (g, k[(size_t) i].name, { r.getX() + 52, r.getY(), r.getWidth() - 62, r.getHeight() }, font (15, 600), c); if (n.isNotEmpty()) look::words (g, n, r.withTrimmedRight (14), font (13, 500), c.withMultipliedAlpha (0.7f), Justification::centredRight);
        }
        const auto h = heading(); { const bool lit = ui.hot == "new" || ui.flash == "new"; if (lit) pill (g, h, cream, 14); else if (fade > 0.01f) pill (g, h, Colour (0xff33373b).withMultipliedAlpha (fade), 14); const Colour c = lit ? ink : mix (dim, white, fade); look::words (g, ui.dragging ? "New folder" : "My folders", h.withTrimmedLeft (14), font (ui.dragging ? 15.0f : 14.0f, 600), c); button (g, add, { h.getRight() - 39, h.getCentreY() - 17, 34, 34 }, plus, 17, c); }
        const auto area = folders(); g.saveState(); g.reduceClipRegion (area.toNearestInt()); const float rh = rowH();
        for (int i = 0; i < (int) ui.prefs.folders.size(); ++i)
        {
            const auto& f = ui.prefs.folders[(size_t) i]; const auto r = folderAt (i); if (r.getBottom() < area.getY() || r.getY() > area.getBottom()) continue; if (ui.editing == f.id) { pill (g, r, Colour (0xff111214), 14); continue; }
            const bool sel = ui.where.kind == f.id, lit = ui.hot == f.id || ui.flash == f.id; const float over = glow (-1 - i); const bool dark = lit || (sel && ! ui.dragging); if (dark) pill (g, r, cream, 14); else { pill (g, r, white.withAlpha (0.06f * over), 14); if (fade > 0.01f) pill (g, r, Colour (0xff33373b).withMultipliedAlpha (fade), 14); }
            const Colour c = dark ? ink : mix (soft, white, jmax (over, fade)); draw (g, folder, { r.getX() + 16, r.getCentreY() - 10.5f, 21, 21 }, 21, c); const bool tools = over > 0.05f && ! ui.dragging; look::words (g, f.name, { r.getX() + 52, r.getY(), r.getWidth() - 58 - (tools ? 70.0f : 0.0f), rh }, font (15, 600), c);
            if (tools) { const Colour grey (0x47808080); pill (g, pen (r), grey.withMultipliedAlpha (glow (folderPen + i))); pill (g, bin (r), grey.withMultipliedAlpha (glow (folderBin + i))); draw (g, pencil, pen (r), 15, c.withMultipliedAlpha (over)); draw (g, look::close, bin (r), 13, c.withMultipliedAlpha (over)); }
        }
        g.restoreState(); const float end = area.getBottom(); g.setGradientFill (ColourGradient (sidebar.withAlpha (0.0f), 0, end - 16, sidebar, 0, end, false)); g.fillRect (0.0f, end - 16, (float) getWidth(), 16.0f);
        if (news()) { const auto r = updateRow(); const auto s = ui.setup.shared.updater.state(); pill (g, r, mix (Colour (0xff33373b), Colour (0xff43474d), glow (updateB)), 14); draw (g, look::refresh, { r.getX() + 16, r.getCentreY() - 10, 20, 20 }, 20, cream); look::words (g, s == Updater::installing ? String (t8 ("Updating…")) : s == Updater::restart || s == Updater::done ? "Restart to finish" : "Update ready", r.withTrimmedLeft (52), font (15, 600), cream); }
    }
    Box name; float slide = 0, shown = 0, fade = 0, scroll = 0;
};

// ================================================================ search and packs
class MainView::Top : public Panel
{
public:
    explicit Top (MainView& v) : Panel (v), box (16, 500)
    {
        addAndMakeVisible (box); box.onTextChange = [this] { ui.where.search (box.getText()); ui.changed(); };
        box.keys = [this] (const KeyPress& k) { if (k == KeyPress::downKey || k == KeyPress::returnKey) { ui.grabKeyboardFocus(); ui.move (ui.spotIn() >= 0 ? 1 : 0); return true; } if (k == KeyPress::escapeKey) { if (box.isEmpty()) ui.grabKeyboardFocus(); else clear(); return true; } if (k == KeyPress::upKey) return true; return false; };
    }
    enum { field = 1, clearQ, filterB, place, out, add };
    void clear() { box.setText ({}, false); ui.where.search ({}); ui.changed(); }
    float bh() const { return ui.mid() ? 44.0f : 48.0f; }
    bool noSounds() const { return ui.prefs.roots.isEmpty(); }
    String placeName() const { return ui.where.pack.isEmpty() ? String ("All packs") : ui.where.all->packName (ui.where.pack); }
    void layout()
    {
        const float gap = ui.mid() ? 8.0f : 12.0f, h = bh(), y = ((float) getHeight() - h) * 0.5f; float x = (float) getWidth(); const float pad = ui.mid() ? 16.0f : 20.0f;
        addR = {}; if (noSounds()) { const float w = width (font (15, 600), "Add my samples") + 2 * pad; addR = { x - w, y, w, h }; x -= w + gap; } outR = {}; if (ui.where.pack.isNotEmpty()) { outR = { x - 40, y + (h - 40) * 0.5f, 40, 40 }; x -= 40 + gap - 4; }
        const float w = jmin (ui.mid() ? 120.0f : 170.0f, std::ceil (width (font (15, 600), placeName())) + 1) + 23 + 2 * pad; placeR = { x - w, y, w, h }; x -= w + gap; findR = { 0, y, x, h }; filterR = { x - 44, y + (h - 40) * 0.5f, 40, 40 }; clearR = ui.where.q.isEmpty() ? Rectangle<float>() : filterR.translated (-40, 0);
        box.setBounds (Rectangle<float> (50, y, (clearR.isEmpty() ? filterR.getX() : clearR.getX()) - 62, h).toNearestInt()); if (box.getText() != ui.where.q) box.setText (ui.where.q, false); const String hint = ui.where.pack.isEmpty() ? String ("Search all your sounds") : "Search in " + placeName(); box.setTextToShowWhenEmpty (hint, dim);
    }
    void resized() override { layout(); }
    std::vector<Zone> zones() override
    {
        std::vector<Zone> z { { field, findR, {}, [this] (auto&) { box.grabKeyboardFocus(); }, {}, false }, { filterB, filterR, "Filter and sort", [this] (auto&) { ui.openPop ("filter"); }, {} }, { place, placeR, "Choose a pack", [this] (auto&) { ui.openPop ("place"); }, {} } };
        if (! clearR.isEmpty()) z.push_back ({ clearQ, clearR, "Clear search", [this] (auto&) { clear(); }, {} }); if (! outR.isEmpty()) z.push_back ({ out, outR, "Back to all packs", [this] (auto&) { ui.where.toPack ({}); ui.changed(); }, {} }); if (! addR.isEmpty()) z.push_back ({ add, addR, {}, [this] (auto&) { ui.addSamples(); }, {} }); return z;
    }
    void step (float dt) override { const float want = box.hasKeyboardFocus (true) || box.isMouseOver() ? 1.0f : 0.0f; if (std::abs (want - lit) > 0.01f) { lit += (want - lit) * (1 - std::exp (-dt / 0.05f)); repaint(); } else lit = want; }
    void paint (Graphics& g) override
    {
        g.fillAll (bg); pill (g, findR, mix (up, hi, jmax (lit, glow (field)))); draw (g, look::search, { 18, findR.getCentreY() - 9.5f, 19, 19 }, 19, dim); const Colour in (0xff3a3d42); if (! clearR.isEmpty()) button (g, clearQ, clearR, look::close, 14, icon, white, in); button (g, filterB, filterR, look::filter, 19, ui.where.filtered() ? cream : icon, ui.where.filtered() ? cream : white, in);
        const bool inPack = ui.where.pack.isNotEmpty(); pill (g, placeR, inPack ? chosen : mix (up, hi, glow (place))); const float pad = ui.mid() ? 16.0f : 20.0f; const Colour c = inPack ? white : text; look::words (g, placeName(), placeR.withTrimmedLeft (pad).withTrimmedRight (pad + 22), font (15, 600), c); draw (g, look::down, { placeR.getRight() - pad - 13, placeR.getCentreY() - 6.5f, 13, 13 }, 13, c);
        if (! outR.isEmpty()) button (g, out, outR, look::close, 14, icon); if (! addR.isEmpty()) { pill (g, addR, mix (cream, Colour (0xfffff8ea), glow (add))); look::words (g, "Add my samples", addR, font (15, 600), ink, Justification::centred); }
    }
    Box box; Rectangle<float> findR, filterR, clearR, placeR, outR, addR; float lit = 0;
};

// ================================================================ the words above the list
class MainView::Words : public Panel
{
public:
    Words (MainView& v, bool isSecond) : Panel (v), second (isSecond) {}
    enum { back = 1, kitStar, kitAll, first = 100 };
    struct Part { Rectangle<float> r; String id, name; };
    void layout()
    {
        parts.clear(); title = {}; sub = {}; float x = 0; const float y = second ? 0.0f : 4.0f, h = second ? 34.0f : 40.0f; if (second) { for (auto& w : ui.where.more()) { const float ww = std::ceil (width (font (14, 600), w.second)) + 28; parts.push_back ({ { x, y, ww, h }, w.first, w.second }); x += ww + 4; } full = x; scroll = jlimit (0.0f, jmax (0.0f, full - (float) getWidth()), scroll); return; } const auto* g = ui.where.kitGroup(); auto* f = ui.prefs.folder (ui.where.kind); const bool bad = ui.where.kind == "Bad"; backR = starR = allR = titleR = subR = {};
        if (g != nullptr) { backR = { x, y, 40, 40 }; x += 46; title = g->name; titleR = { x, y, width (font (19, 700, -0.01f), title) + 2, h }; x = titleR.getRight() + 6; starR = { x, y, 40, 40 }; x += 46; all = "Drag all " + String ((int) g->ids.size()); allR = { x, y + 5, width (font (13, 600), all) + 28, 30 }; x = allR.getRight(); }
        else if (ui.where.kind.isEmpty() || f != nullptr || bad) { title = f != nullptr ? f->name : bad ? String (t8 ("Can’t be played")) : ui.where.q.isNotEmpty() ? String ("Found") : ui.top->placeName(); titleR = { x, y, width (font (19, 700, -0.01f), title) + 2, h }; x = titleR.getRight() + 6; const int n = ui.where.sounds(); sub = number (n) + (n == 1 ? " sound" : " sounds"); subR = { x, y, width (font (15, 500), sub) + 2, h }; x = subR.getRight() + 14; }
        const auto list = ui.where.words(); float room = (float) getWidth() - x; for (auto& w : list) room -= std::ceil (width (font (15, 600), w.second)); const float side = jlimit (22.0f, 34.0f, std::floor (room / (float) jmax (1, (int) list.size())) - 6);     // a little closer together when that makes them all fit
        for (auto& w : list) { const float ww = std::ceil (width (font (15, 600), w.second)) + side; parts.push_back ({ { x, y, ww, h }, w.first, w.second }); x += ww + 6; } full = x; scroll = jlimit (0.0f, jmax (0.0f, full - (float) getWidth()), scroll);
    }
    void resized() override { layout(); }
    std::vector<Zone> zones() override
    {
        std::vector<Zone> z; int i = first; for (auto& p : parts) { const String id = p.id; z.push_back ({ i++, p.r.translated (-scroll, 0), {}, [this, id] (auto&) { ui.where.pick (id, second); ui.changed(); }, {} }); } if (second) return z;
        if (auto* g = ui.where.kitGroup()) { const String id = g->id; z.push_back ({ back, backR.translated (-scroll, 0), "Back", [this] (auto&) { ui.hop = true; ui.where.kit = {}; ui.changed(); }, {} }); z.push_back ({ kitStar, starR.translated (-scroll, 0), "Favourite this kit", [this, id] (auto&) { ui.star ("g|" + id); }, {} }); StringArray ids; for (int k : g->ids) ids.add (ui.where.all->sounds[(size_t) k]->id); z.push_back ({ kitAll, allR.translated (-scroll, 0), "Drag every sound of this kit", {}, [this, ids] { ui.grab (ids, this); } }); }
        return z;
    }
    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) override { const float d = std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY; scroll = jlimit (0.0f, jmax (0.0f, full - (float) getWidth()), scroll - d * 260); repaint(); point (e.position); }
    void paint (Graphics& g) override
    {
        g.fillAll (bg); const auto t = [&] (Rectangle<float> r) { return r.translated (-scroll, 0); }; if (title.isNotEmpty()) look::words (g, title, t (titleR), font (19, 700, -0.01f), text); if (sub.isNotEmpty()) look::words (g, sub, t (subR), font (15, 500), dim);
        if (auto* k = second ? nullptr : ui.where.kitGroup()) { button (g, back, t (backR), look::back, 18, icon); const bool f = ui.prefs.isFav ("g|" + k->id); button (g, kitStar, t (starR), f ? starFull : look::star, 20, f ? cream : icon, f ? cream : white); pill (g, t (allR), mix (hi, Colour (0xff50555b), glow (kitAll))); look::words (g, all, t (allR), font (13, 600), mix (Colour (0xffd5d7da), white, glow (kitAll)), Justification::centred); }
        int i = first; for (auto& p : parts) { const bool on = ui.where.chosen (second) == p.id; pill (g, t (p.r), on ? chosen : up.withMultipliedAlpha (glow (i))); look::words (g, p.name, t (p.r), font (second ? 14.0f : 15.0f, 600), on ? white : mix (second ? dim : icon, white, glow (i)), Justification::centred); ++i; }
        if (full > (float) getWidth() + 1) { const float w = (float) getWidth(), h = (float) getHeight(); if (scroll > 1) { g.setGradientFill (ColourGradient (bg, 0, 0, bg.withAlpha (0.0f), 28, 0, false)); g.fillRect (0.0f, 0.0f, 28.0f, h); } if (scroll < full - w - 1) { g.setGradientFill (ColourGradient (bg.withAlpha (0.0f), w - 28, 0, bg, w, 0, false)); g.fillRect (w - 28, 0.0f, 28.0f, h); } }
    }
    std::vector<Part> parts; String title, sub, all; Rectangle<float> backR, starR, allR, titleR, subR; float scroll = 0, full = 0; const bool second;
};

// ================================================================ the list of sounds
class MainView::List : public Panel
{
public:
    explicit List (MainView& v) : Panel (v) { setOpaque (true); }
    enum Part { rowP, dotP, chipP, starP, outP }; static int idOf (int row, Part p) { return 16 + row * 8 + p; } static int rowOf (int id) { return (id - 16) / 8; } enum { emptyB = 1, bar = 2 };
    int groupOf (int id) const override { return id >= 16 ? -1 - rowOf (id) : 0; }
    struct Geo { Rectangle<float> row, dot, name, chip, note, wave, info, out, star; };
    float edge() const { return 12.0f; } float rowW() const { return (float) getWidth() - 24.0f; }
    float contentH() const { return (float) ui.where.list().size() * RH + 22.0f; } float maxScroll() const { return jmax (0.0f, contentH() - (float) getHeight()); }
    float yOf (int row) const { return 4.0f + (float) row * RH - pos; }
    bool nested (int row) const { return ui.where.inner (row); }
    String nameOf (int row) const { const auto& i = ui.where.list()[(size_t) row]; auto& s = *ui.where.all->sounds[(size_t) i.sound]; return nested (row) || ui.where.word == "Sets" ? s.shortName : s.name; }
    Geo geo (int row) const
    {
        const auto& s = *ui.where.all->sounds[(size_t) ui.where.list()[(size_t) row].sound]; Geo g; const bool in = nested (row); g.row = { edge(), yOf (row), rowW(), RH }; const float cy = g.row.getCentreY(), pad = in ? 44.0f : 9.0f, d = in ? 28.0f : 34.0f; float x = g.row.getX() + pad, r = g.row.getRight() - 8;
        g.dot = { x, cy - d * 0.5f, d, d }; x += d + 14; g.star = { r - 40, cy - 20, 40, 40 }; r -= 54; if (ui.prefs.folder (ui.where.kind) != nullptr) { g.out = { r - 40, cy - 20, 40, 40 }; r -= 54; } const float iw = ui.mid() ? 104.0f : 112.0f; g.info = { r - iw, g.row.getY(), iw, RH }; r -= iw + 14;
        if (ui.prefs.showWaves) { const float w = (rowW() - pad - 8) * (ui.mid() ? 0.22f : 0.32f); g.wave = { r - w, cy - 14, w, 28 }; r -= w + 14; } g.name = { x, g.row.getY(), jmax (20.0f, r - x), RH };
        const bool sel = lit (row); const auto f = font (15.5f, sel ? 700 : 500); const float full = std::ceil (width (f, nameOf (row))) + 1;
        if (s.parts > 0 && ! in && ui.where.canFold()) { const String t = ui.where.partsText (s.index); const float cw = std::ceil (width (font (13, 600), t)) + 41, nw = jmin (full, g.name.getWidth() - cw - 12); g.chip = { x + nw + 12, cy - 15, cw, 30 }; g.name.setWidth (nw); }
        else if (s.bad || (s.sec == "preset" && s.twin < 0)) { const String t = noteOf (s); const float cw = std::ceil (width (font (14, 500), t)) + 2, nw = jmin (full, g.name.getWidth() - cw - 12); g.note = { x + nw + 12, g.row.getY(), cw, RH }; g.name.setWidth (nw); }
        return g;
    }
    static String noteOf (const Sound& s) { return s.bad ? t8 ("Can’t play this file") : String ("Drag it into Serum"); }
    bool active (int row) const { return row == ui.spot && ui.selected != nullptr && ui.where.list()[(size_t) row].sound >= 0 && ui.where.all->sounds[(size_t) ui.where.list()[(size_t) row].sound]->id == ui.selected->id; }
    bool lit (int row) const { return active (row) || (ui.picked.size() > 1 && ui.picked.contains (ui.where.all->sounds[(size_t) ui.where.list()[(size_t) row].sound]->id)); }
    std::pair<int, int> seen() const { const int n = (int) ui.where.list().size(); return { jlimit (0, jmax (0, n), (int) std::floor ((pos - 4) / RH)), jlimit (0, n, (int) std::ceil ((pos + (float) getHeight()) / RH)) }; }
    std::vector<Zone> zones() override
    {
        std::vector<Zone> z; const auto& l = ui.where.list(); if (l.empty()) { if (! emptyR.isEmpty()) z.push_back ({ emptyB, emptyR, {}, [this] (auto&) { if (emptyGo) emptyGo(); }, {} }); return z; } if (holding) return z; const auto v = seen();
        for (int i = v.first; i < v.second; ++i)
        {
            if (l[(size_t) i].head()) { if (l[(size_t) i].set >= 0) { const String id = "g|" + ui.where.all->groups[(size_t) l[(size_t) i].set].id; z.push_back ({ idOf (i, starP), headStar (i), "Favourite this set", [this, id] (auto&) { ui.star (id); }, {} }); } continue; }
            const auto g = geo (i); auto& s = *ui.where.all->sounds[(size_t) l[(size_t) i].sound]; const String id = s.id; auto take = [this, id] { ui.grab (ui.picked.contains (id) ? ui.picked : StringArray (id), this); };
            z.push_back ({ idOf (i, rowP), g.row, {}, [this, i] (const MouseEvent& e) { ui.choose (i, e.mods); }, take }); z.push_back ({ idOf (i, dotP), g.dot.expanded (4), {}, [this, i] (auto&) { if (active (i) && ui.player.playing()) ui.stop(); else ui.choose (i, {}, true); }, take });
            if (! g.chip.isEmpty()) { const int group = s.group; z.push_back ({ idOf (i, chipP), g.chip, "Show the parts, or drag this to take them all", [this, id] (auto&) { ui.fold (id); }, [this, group] { StringArray a; for (int k : ui.where.all->groups[(size_t) group].ids) a.add (ui.where.all->sounds[(size_t) k]->id); ui.grab (a, this); } }); }
            if (! g.out.isEmpty()) z.push_back ({ idOf (i, outP), g.out, "Take out of this folder", [this, id] (auto&) { if (auto* f = ui.prefs.folder (ui.where.kind)) { f->sounds.removeString (id); ui.prefs.changed(); ui.where.stamp++; ui.changed(); } }, {} }); z.push_back ({ idOf (i, starP), g.star, "Favourite", [this, id] (auto&) { ui.star (id); }, {} });
        }
        return z;
    }
    Rectangle<float> headStar (int i) const { const String t = ui.where.list()[(size_t) i].name; return { edge() + 8 + width (font (17, 700), t) + 10 + width (font (14, 500), number (ui.where.list()[(size_t) i].count)) + 6, yOf (i) + 12, 40, 40 }; }
    void mouseDoubleClick (const MouseEvent& e) override { if (hotId >= 16 && (hotId - 16) % 8 == rowP && ! ui.prefs.autoPlay && ! e.mods.isAnyModifierKeyDown()) ui.play(); }
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override { if (ui.dragging) return; const float d = w.deltaY * 220.0f * (w.isReversed ? -1.0f : 1.0f); target = jlimit (0.0f, maxScroll(), target - d); if (w.isSmooth || w.isInertial) pos = target; quiet = false; }
    // the bar on the right
    Rectangle<float> thumb() const { const float h = (float) getHeight() - 8, c = contentH(); if (maxScroll() <= 0) return {}; const float t = jmax (40.0f, h * (float) getHeight() / c); return { (float) getWidth() - 9, 4 + (h - t) * pos / maxScroll(), 6, t }; }
    void mouseDown (const MouseEvent& e) override
    {
        if (sideButton (e)) { down = 0; return; } ui.grabKeyboardFocus(); if (const auto t = thumb(); ! t.isEmpty() && e.position.x > (float) getWidth() - 13) { holding = true; holdAt = t.contains (e.position.withX (t.getCentreX())) ? e.position.y - t.getY() : t.getHeight() * 0.5f; mouseDrag (e); return; } Panel::mouseDown (e);
    }
    void mouseDrag (const MouseEvent& e) override { if (! holding) { Panel::mouseDrag (e); return; } const float h = (float) getHeight() - 8 - thumb().getHeight(); target = jlimit (0.0f, maxScroll(), (e.position.y - holdAt - 4) / jmax (1.0f, h) * maxScroll()); pos = target; repaint(); }
    void mouseUp (const MouseEvent& e) override { if (holding) { holding = false; repaint(); point (e.position); } else Panel::mouseUp (e); }
    void point (Point<float> p) override { const bool b = p.x > (float) getWidth() - 13 && maxScroll() > 0; if (b != barHot) { barHot = b; repaint(); } if (b || holding) { hover (0, {}); setMouseCursor (MouseCursor::NormalCursor); } else Panel::point (p); }
    void mouseExit (const MouseEvent& e) override { barHot = false; Panel::mouseExit (e); repaint(); }

    void settle() { target = jlimit (0.0f, maxScroll(), target); pos = jlimit (0.0f, maxScroll(), pos); }
    void resized() override { settle(); }
    void toTop() { pos = target = 0; lights.clear(); }
    void centre (int row) { target = pos = jlimit (0.0f, maxScroll(), (float) row * RH - (float) getHeight() * 0.5f + RH); lights.clear(); }
    void show (int row) { const float y = (float) row * RH; if (y < target + 10) target = jmax (0.0f, y - 10); else if (y + RH + 30 > target + (float) getHeight()) target = jmin (maxScroll(), y + RH + 30 - (float) getHeight()); }
    void unfold (int row, int count) { grow = 0; const float low = jmin ((float) (row + 1 + count) * RH + 30 - (float) getHeight(), (float) row * RH - 10); if (low > target) target = jmin (maxScroll(), low); }
    void step (float dt) override
    {
        if (std::abs (target - pos) > 0.3f) { pos += (target - pos) * (1 - std::exp (-dt / 0.05f)); repaint(); if (isMouseOver() && ! ui.testing) point (getMouseXYRelative().toFloat()); } else if (pos != target) { pos = target; repaint(); }
        if (grow < 1) { grow = jmin (1.0f, grow + dt / 0.24f); repaint(); }
    }
    void paint (Graphics& g) override
    {
        g.fillAll (bg); const auto& l = ui.where.list(); if (l.empty()) { paintEmpty (g); return; } emptyR = {}; const auto v = seen(); const auto sets = ui.where.bubbles(); auto setOf = [&] (int r) { for (auto& s : sets) if (r >= s.first && r <= s.second) return s; return std::pair<int, int> (-1, -1); };
        for (auto& s : sets) if (s.second >= v.first && s.first < v.second) { const float full = (float) (s.second - s.first + 1) * RH - 6, h = ui.where.open.isNotEmpty() ? 46 + (full - 46) * ease (grow) : full; const Rectangle<float> r (edge(), yOf (s.first) + 3, rowW(), h); pill (g, r, sidebar, 15); ring (g, r, Colour (0xff33363a), 15, 1); }
        const bool calm = std::abs (target - pos) < 1500;
        for (int i = v.first; i < v.second; ++i)
        {
            const auto& item = l[(size_t) i]; const float y = yOf (i);
            if (item.head()) { const auto f = font (17, 700); const float w = width (f, item.name); look::words (g, item.name, { edge() + 8, y + 20, w + 4, 23 }, f, text); look::words (g, number (item.count), { edge() + 8 + w + 10, y + 24, 90, 19 }, font (14, 500), dim); if (item.set >= 0) { const bool on = ui.prefs.isFav ("g|" + ui.where.all->groups[(size_t) item.set].id); button (g, idOf (i, starP), headStar (i), on ? starFull : look::star, 18, on ? cream : icon, on ? cream : white); } continue; }
            auto& s = *ui.where.all->sounds[(size_t) item.sound]; const auto z = geo (i); const auto set = setOf (i); const bool act = active (i), on = lit (i), in = nested (i), live = act && ui.player.playing(); const float a = glow (-1 - i);
            if (in && grow < 1) { g.saveState(); g.setOpacity (1); g.beginTransparencyLayer (jmin (1.0f, grow * 1.1f)); }
            if (set.first >= 0) { const auto r = z.row.reduced (5, 6); pill (g, r, on ? Colour (0xff373b41) : Colour (0xff292c30).withMultipliedAlpha (a), 12); if (i < set.second) { g.setColour (Colour (0xff2a2c30)); g.fillRect (z.row.getX() + (in ? 86.0f : 56.0f), z.row.getBottom() - 1, z.row.getWidth() - (in ? 102.0f : 72.0f), 1.0f); } }
            else { const auto r = z.row.reduced (0, 3); pill (g, r, on ? Colour (0xff33373c) : mix (sidebar, Colour (0xff26282c), a), 15); ring (g, r, on ? Colour (0xff464b51) : mix (Colour (0xff292c2f), Colour (0xff33363a), a), 15, 1); }
            // the round button
            pill (g, z.dot, act ? cream : mix (hi, chosen, a)); const Colour dc = act ? ink : mix (Colour (0xffd5d7da), white, a);
            if (live) { g.setColour (dc); const float x = z.dot.getCentreX() - 7, cy = z.dot.getCentreY(); const float off[3] { 0, 0.5f, 0.25f }; for (int k = 0; k < 3; ++k) { const float t = (float) std::fmod (ui.clock + off[k], 1.6) / 0.8f, u = t < 1 ? t : 2 - t, h = 14 * (0.35f + 0.65f * u * u * (3 - 2 * u)); g.fillRoundedRectangle (x + (float) k * 5.5f, cy - h * 0.5f, 3, h, 1.5f); } }
            else draw (g, playSmall, z.dot, 16 * press (idOf (i, dotP)), dc.withMultipliedAlpha (s.bad ? 0.35f : 1.0f));
            // its name, with the searched word lit up
            const String t = nameOf (i); const auto f = font (15.5f, on ? 700 : 500); look::words (g, t, z.name, f, s.bad ? dim : on ? white : text); const String w0 = ui.where.q.trim().upToFirstOccurrenceOf (" ", false, false); if (w0.isNotEmpty()) if (const int k = t.indexOfIgnoreCase (w0); k >= 0) { const float x = width (f, t.substring (0, k)), w = width (f, t.substring (k, k + w0.length())); if (x + w < z.name.getWidth() - 12 || width (f, t) <= z.name.getWidth()) { pill (g, Rectangle<float> (z.name.getX() + x, z.name.getCentreY() - 11, w + 1, 22), on ? (set.first >= 0 ? Colour (0xff373b41) : Colour (0xff33373c)) : set.first >= 0 ? mix (sidebar, Colour (0xff292c30), a) : mix (sidebar, Colour (0xff26282c), a), 0); look::words (g, t.substring (k, k + w0.length()), { z.name.getX() + x, z.name.getY(), w + 8, RH }, f, found); } }
            if (! z.chip.isEmpty()) { const bool open = ui.where.open == s.id; const float c = glow (idOf (i, chipP)); pill (g, z.chip, mix (on ? Colour (0xff42464b) : hi, Colour (0xff50555b), c)); const Colour cc = mix (Colour (0xffd5d7da), white, c); look::words (g, ui.where.partsText (s.index), z.chip.withTrimmedLeft (13).withTrimmedRight (26), font (13, 600), cc); draw (g, look::down, { z.chip.getRight() - 22, z.chip.getCentreY() - 5.5f, 11, 11 }, 11, cc, open ? MathConstants<float>::pi * ease (grow) : 0.0f); }
            if (! z.note.isEmpty()) look::words (g, noteOf (s), z.note, font (14, 500), dim);
            if (! z.wave.isEmpty()) paintWave (g, s, z.wave, live ? (float) ui.player.position() : act ? 1.0f : 0.0f, calm);
            { const auto f2 = font (14, 500); const String b = tempoText (s.bpm); const float bw = b.isEmpty() ? 0.0f : width (f2, b); look::words (g, b, z.info, f2, dim, Justification::centredRight); look::words (g, s.key, z.info.withTrimmedRight (b.isEmpty() ? 0.0f : bw + 12), f2, dim, Justification::centredRight); }
            if (! z.out.isEmpty()) { const float o = jmax (a, glow (idOf (i, outP))); if (o > 0.02f) button (g, idOf (i, outP), z.out, look::close, 14, icon.withMultipliedAlpha (o)); }
            const bool fav = ui.prefs.isFav (s.id); button (g, idOf (i, starP), z.star, fav ? starFull : look::star, 20, fav ? cream : Colour (0xff7d8187), fav ? cream : white, on ? Colour (0xff42464b) : hi);
            if (in && grow < 1) { g.endTransparencyLayer(); g.restoreState(); }
        }
        const float w = (float) getWidth() - 14, h = (float) getHeight(); if (pos > 0.5f) { g.setGradientFill (ColourGradient (bg, 0, 0, bg.withAlpha (0.0f), 0, 10, false)); g.fillRect (0.0f, 0.0f, w, 10.0f); } if (pos < maxScroll() - 0.5f) { g.setGradientFill (ColourGradient (bg.withAlpha (0.0f), 0, h - 26, bg, 0, h, false)); g.fillRect (0.0f, h - 26, w, 26.0f); }
        if (const auto t = thumb(); ! t.isEmpty()) pill (g, t, holding ? Colour (0xff6a6e75) : barHot ? Colour (0xff565a61) : Colour (0xff3f4247));
    }
    // the Serum preset shows the loop that was made with it
    const Sound& shown (const Sound& s) const { return s.sec == "preset" && s.twin >= 0 ? *ui.where.all->sounds[(size_t) s.twin] : s; }
    void paintWave (Graphics& g, const Sound& from, Rectangle<float> r, float at, bool ask)
    {
        auto& s = const_cast<Sound&> (shown (from)); if (const auto p = s.small()) { const auto t = AffineTransform::scale (r.getWidth(), r.getHeight()).translated (r.getPosition()); if (! p->up.isEmpty()) { g.setColour (Colour (0xff6f7379)); g.fillPath (p->up, t); g.setColour (Colour (0xff474b50)); g.fillPath (p->down, t); if (at > 0) { g.saveState(); g.reduceClipRegion (r.withWidth (r.getWidth() * at).expanded (0, 2).getSmallestIntegerContainer()); g.setColour (cream); g.fillPath (p->up, t); g.setColour (Colour (0xffa39c8d)); g.fillPath (p->down, t); g.restoreState(); } } }
        else { if (! s.bad && s.sec != "preset") { g.setColour (Colour (0xff474b50)); g.fillRect (r.withSizeKeepingCentre (r.getWidth(), 1)); } if (ask) ui.library.wantShape (&s, false); }
    }
    Rectangle<int> waveArea() const { return ui.spot >= 0 && ui.spot < (int) ui.where.list().size() && active (ui.spot) ? geo (ui.spot).wave.getUnion (geo (ui.spot).dot).getSmallestIntegerContainer().expanded (2) : Rectangle<int>(); }
    void paintEmpty (Graphics& g)
    {
        const auto r = getLocalBounds().toFloat(); String t, sub, b; emptyGo = {}; auto& w = ui.where; const bool none = w.all->sounds.empty(), fold = ui.prefs.folder (w.kind) != nullptr;
        if (none && ui.prefs.roots.isEmpty()) { t = "Drop your sample folder here"; sub = "Your files stay where they are."; b = "Add my samples"; emptyGo = [this] { ui.addSamples(); }; }
        else if (none && (ui.library.busy() || ! ui.library.loadedOnce())) { const int n = ui.library.done(), all = ui.library.total(); t = t8 ("Getting your sounds…"); sub = all > 0 && n >= all ? String ("Sorting them now") : all > 0 ? number (n) + " of " + number (all) : String (t8 ("Looking through your folder")); if (all > 0) { const auto bar = r.withSizeKeepingCentre (260, 6).translated (0, 46); pill (g, bar, hi); pill (g, bar.withWidth (jmax (6.0f, 260 * (float) n / (float) all)), cream); } }
        else if (none) { t = t8 ("I can’t find any sounds in that folder."); b = "Choose another folder"; emptyGo = [this] { ui.addSamples(); }; }
        else
        {
            t = w.q.isNotEmpty() ? "Nothing found." : w.kind == "Fav" ? "Press a star and the sound lands here." : fold ? "Drag sounds onto this folder to fill it." : "Nothing here."; const bool own = w.ownList();
            if (w.filtered()) { b = "Turn off the filter"; emptyGo = [this] { ui.where.unfilter(); ui.changed(); }; } else if (! own && w.pack.isNotEmpty()) { b = "Look in all packs"; emptyGo = [this] { ui.where.pack = {}; ui.where.word = {}; ui.changed(); }; }
        }
        const float bh = 48, total = 24 + (sub.isNotEmpty() ? 24 : 0) + (b.isNotEmpty() ? 18 + bh : 0); float y = r.getCentreY() - total * 0.5f; look::words (g, t, { 0, y, r.getWidth(), 24 }, font (none ? 19.0f : 17.0f, none ? 700 : 500), none ? text : dim, Justification::centred); y += 24; if (sub.isNotEmpty()) { look::words (g, sub, { 0, y + 2, r.getWidth(), 22 }, font (15, 500), dim, Justification::centred); y += 24; }
        emptyR = {}; if (b.isNotEmpty()) { const float bw = width (font (15, 600), b) + 44; emptyR = { r.getCentreX() - bw * 0.5f, y + 18, bw, bh }; const bool go = none; pill (g, emptyR, go ? mix (cream, Colour (0xfffff8ea), glow (emptyB)) : mix (up, hi, glow (emptyB))); look::words (g, b, emptyR, font (15, 600), go ? ink : text, Justification::centred); }
    }
    float pos = 0, target = 0, grow = 1, holdAt = 0; bool holding = false, barHot = false, quiet = true; Rectangle<float> emptyR; std::function<void()> emptyGo;
};

// ================================================================ the player
class MainView::Deck : public Panel
{
public:
    explicit Deck (MainView& v) : Panel (v) {}
    enum { prevB = 1, playB, nextB, packB, kitB, waveB, starB, volB, optB };
    Rectangle<float> prevR, playR, nextR, nameR, packR, kitR, timeR, waveR, starR, volR, optR; int kitOf() const { auto* s = ui.selected.get(); if (s == nullptr || s->group < 0 || s->group >= (int) ui.where.all->groups.size()) return -1; auto& g = ui.where.all->groups[(size_t) s->group]; return g.what == "Drum kit" && ui.where.kit != g.id && ui.where.all->find (s->id) >= 0 ? s->group : -1; }
    void layout()
    {
        const float h = (float) getHeight(), cy = h * 0.5f; prevR = { 14, cy - 22, 44, 44 }; playR = { 64, cy - 31, 62, 62 }; nextR = { 132, cy - 22, 44, 44 }; float r = (float) getWidth() - 14; optR = { r - 40, cy - 20, 40, 40 }; r -= 50; volR = {}; if (getWidth() >= 640) { const float vw = ui.mid() ? 64.0f : 88.0f; volR = { r - vw - 28, cy - 14, vw + 28, 28 }; r -= vw + 38; } starR = { r - 40, cy - 20, 40, 40 }; r -= 50 + 6;
        const float x = 194; waveR = { x, cy - 39.5f + 33, r - x, 46 }; const float y = cy - 39.5f; const auto* s = ui.selected.get(); const String name = s != nullptr ? s->title : String ("Pick a sound"), pack = s != nullptr ? ui.where.all->packName (s->pack) : String(); const float tw = std::ceil (width (font (14, 500), timeText().replaceCharacters ("123456789", "000000000"))) + 3; timeR = { r - 4 - tw, y, tw, 28 };
        const float room = timeR.getX() - 14 - (x + 4), kw0 = std::ceil (width (font (13, 600), "Same kit")) + 24; const bool kit = kitOf() >= 0 && room - kw0 - 12 > 80; const float kw = kit ? kw0 : 0; const float nw = jmin (std::ceil (width (font (16.5f, 700), name)) + 1, room - (kit ? kw + 12 : 0)); float pw = jmin (std::ceil (width (font (14, 500), pack)) + 1, room - nw - 12 - (kit ? kw + 12 : 0)); if (pw < 40) pw = 0;
        nameR = { x + 4, y, nw, 28 }; packR = pw > 0 ? Rectangle<float> (nameR.getRight() + 12, y, pw, 28) : Rectangle<float>(); kitR = kit ? Rectangle<float> ((pw > 0 ? packR.getRight() : nameR.getRight()) + 12, y + 1, kw, 26) : Rectangle<float>();
    }
    void resized() override { layout(); }
    std::vector<Zone> zones() override
    {
        std::vector<Zone> z { { prevB, prevR, "Previous (Up arrow)", [this] (auto&) { ui.move (-1); }, {} }, { playB, playR, ui.player.playing() ? "Stop (Space)" : "Play (Space)", [this] (auto&) { ui.flip(); }, {} }, { nextB, nextR, "Next (Down arrow)", [this] (auto&) { ui.move (1); }, {} }, { optB, optR, "Playing options", [this] (auto&) { ui.openPop ("opts"); }, {} }, { volB, volR.isEmpty() ? Rectangle<float> (-9, -9, 1, 1) : volR, {}, {}, {} } };
        if (auto* s = ui.selected.get()) { const String id = s->id; auto take = [this, id] { ui.grab (StringArray (id), this); }; if (! packR.isEmpty()) z.push_back ({ packB, packR, "Show this pack", [this] (auto&) { if (ui.selected != nullptr) { ui.where.toSound (ui.where.all->find (ui.selected->id)); ui.hop = true; ui.changed(); } }, {} }); z.push_back ({ starB, starR, "Favourite (F)", [this, id] (auto&) { ui.star (id); }, {} }); z.push_back ({ waveB, waveR, {}, [this] (const MouseEvent& e) { ui.play (jlimit (0.0, 0.99, (double) ((e.position.x - waveR.getX() - 4) / (waveR.getWidth() - 8)))); }, take }); if (! kitR.isEmpty()) z.push_back ({ kitB, kitR, "Show every sound in this drum kit", [this] (auto&) { const int k = kitOf(); if (k >= 0) { ui.hop = true; ui.where.kit = ui.where.all->groups[(size_t) k].id; ui.where.open = ui.where.q = {}; ui.changed(); } }, {} }); }
        return z;
    }
    void mouseDown (const MouseEvent& e) override { Panel::mouseDown (e); if (down == volB) { sliding = true; slide (e.position.x); } }
    void mouseDrag (const MouseEvent& e) override { if (sliding) slide (e.position.x); else { mouseX = e.position.x; Panel::mouseDrag (e); } }
    void mouseUp (const MouseEvent& e) override { if (sliding) { sliding = false; down = 0; repaint(); } else Panel::mouseUp (e); }
    void mouseMove (const MouseEvent& e) override { mouseX = e.position.x; Panel::mouseMove (e); if (hotId == waveB) repaint (waveR.toNearestInt()); }
    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) override { if (volR.expanded (6).contains (e.position)) { ui.prefs.volume = jlimit (0, 100, ui.prefs.volume + (w.deltaY > 0 ? 4 : -4)); ui.player.setVolume ((float) ui.prefs.volume / 100.0f); ui.prefs.changed(); repaint(); } }
    void slide (float x) { const float w = volR.getWidth() - 28; ui.prefs.volume = jlimit (0, 100, roundToInt ((x - volR.getX() - 28 - 9) / (w - 18) * 100)); ui.player.setVolume ((float) ui.prefs.volume / 100.0f); ui.prefs.changed(); repaint(); }
    void paint (Graphics& g) override
    {
        layout(); const auto all = getLocalBounds().toFloat(); pill (g, all, up, 26); auto* s = ui.selected.get(); const bool live = ui.player.playing(); button (g, prevB, prevR, previous, 22, icon); button (g, nextB, nextR, next, 22, icon);
        { const float k = (1 + 0.05f * glow (playB)) * (down == playB && hotId == playB ? 0.92f : 1.0f); pill (g, playR.withSizeKeepingCentre (62 * k, 62 * k), cream); draw (g, live ? stopBig : playBig, playR, 26 * k, ink); }
        look::words (g, s != nullptr ? s->title : String ("Pick a sound"), nameR, font (16.5f, 700), text); if (s != nullptr) { const float a = glow (packB); const Colour c = mix (dim, white, a); look::words (g, ui.where.all->packName (s->pack), packR, font (14, 500), c); if (a > 0.02f) { g.setColour (c.withMultipliedAlpha (a)); g.fillRect (packR.getX(), packR.getCentreY() + 8.5f, packR.getWidth() - 1, 1.0f); } }
        if (! kitR.isEmpty()) { pill (g, kitR, mix (Colour (0xff33373b), Colour (0xff50555b), glow (kitB))); look::words (g, "Same kit", kitR, font (13, 600), mix (Colour (0xffd5d7da), white, glow (kitB)), Justification::centred); }
        paintTime (g); paintWave (g); if (s != nullptr) { const bool f = ui.prefs.isFav (s->id); button (g, starB, starR, f ? starFull : look::star, 21, f ? cream : icon, f ? cream : white, Colour (0xff33373b)); }
        if (! volR.isEmpty()) { draw (g, volume, { volR.getX(), volR.getCentreY() - 10, 20, 20 }, 20, dim); const float x = volR.getX() + 28, w = volR.getWidth() - 28, cy = volR.getCentreY(); pill (g, { x, cy - 3, w, 6 }, Colour (0xff43474c)); const float k = 18 * (1 + 0.1f * glow (volB)); pill (g, Rectangle<float> (x + (w - 18) * (float) ui.prefs.volume / 100.0f, cy - 9, 18, 18).withSizeKeepingCentre (k, k), cream); }
        const bool on = ui.prefs.keepGoing || ui.prefs.repeat || ui.prefs.matchTempo || ui.prefs.pitch != 0; button (g, optB, optR, options, 21, on ? cream : icon, on ? cream : white, Colour (0xff33373b));
    }
    double lengthOf (const Sound& s) const { if (s.sec == "midi") return s.beats * 60.0 / (s.bpm > 0 ? s.bpm : s.midiBpm > 0 ? s.midiBpm : 120.0); return ui.list->shown (s).seconds; }
    String timeText() const { auto* s = ui.selected.get(); if (s == nullptr || s->bad) return {}; const double len = ui.player.length(); return ui.player.playing() && len > 0 ? String (ui.player.position() * len, 1) + " / " + lasting (len) : lengthOf (*s) > 0 ? lasting (lengthOf (*s)) : String(); }
    void paintTime (Graphics& g) { auto f = font (14, 500); f.setFeatureSetting ({ FontFeatureTag ("tnum"), 1 }); look::words (g, timeText(), timeR.withTrimmedLeft (-6), f, dim, Justification::centredRight); }
    void paintWave (Graphics& g)
    {
        auto* sel = ui.selected.get(); if (sel == nullptr) return; if (ui.noSound) { g.setColour (found); g.setFont (font (14, 500)); g.drawFittedText (ui.setup.plugin ? "Your music program isn't asking for sound right now. Is its audio engine on?" : "No sound gets out. Choose another audio device in the options on the right.", waveR.reduced (4, 0).toNearestInt(), Justification::centredLeft, 2, 1.0f); return; } auto& s = const_cast<Sound&> (ui.list->shown (*sel)); const auto r = waveR.reduced (4, 0); const bool live = ui.player.playing(); const float at = live ? (float) ui.player.position() : 1.0f; auto p = s.big(); if (p == nullptr) { ui.library.wantShape (&s, true); p = s.small(); }
        if (p != nullptr && ! p->up.isEmpty()) { const auto t = AffineTransform::scale (r.getWidth(), r.getHeight()).translated (r.getPosition()); g.setColour (Colour (0xff7a7e84)); g.fillPath (p->up, t); g.setColour (Colour (0xff4d5156)); g.fillPath (p->down, t); { g.saveState(); g.reduceClipRegion (r.withWidth (r.getWidth() * at).getSmallestIntegerContainer()); g.setColour (cream); g.fillPath (p->up, t); g.setColour (Colour (0xffa39c8d)); g.fillPath (p->down, t); g.restoreState(); } }
        else if (! s.bad) { g.setColour (Colour (0xff4d5156)); g.fillRect (r.withSizeKeepingCentre (r.getWidth(), 1)); }
        if (s.bad) look::words (g, List::noteOf (s) + (s.why.isNotEmpty() ? ": " + s.why : String()), r, font (14, 500), dim); if (const float a = glow (waveB); a > 0.02f && ! s.bad) { g.setColour (Colour (0xff8a8d93).withMultipliedAlpha (a)); g.fillRoundedRectangle (jlimit (r.getX(), r.getRight(), mouseX) - 1, r.getY(), 2, r.getHeight(), 1); } if (live) { g.setColour (white); g.fillRoundedRectangle (r.getX() + r.getWidth() * at - 1.5f, r.getY(), 3, r.getHeight(), 2); }
    }
    float mouseX = 0; bool sliding = false;
};

// ================================================================ the cards that open: packs, filter, playing options
class MainView::Pop : public Panel
{
public:
    explicit Pop (MainView& v) : Panel (v), num (15, 600)
    {
        addChildComponent (num); num.setJustification (Justification::centred); num.setInputRestrictions (6, "0123456789."); num.onTextChange = [this] { const double b = num.getText().getDoubleValue(); if (b >= 40 && b <= 300) { ui.prefs.tempo = b; ui.prefs.changed(); if (ui.prefs.matchTempo) ui.again(); } }; num.onReturnKey = num.onEscapeKey = [this] { ui.grabKeyboardFocus(); };
    }
    enum { veil = 1, allPacks, addB, lookB, badB, keyB, waveSw, unfilterB, autoSw, nextSw, loopSw, syncSw, lower, zero, higher, instB, deviceB, lookForB, updateNow, formB = 40, orderB = 50, rootB = 60, packBase = 1000, packStar = 2000 };
    int groupOf (int id) const override { return id >= packBase ? -1 - id % 1000 : 0; }
    // packs you starred come first
    void sortPacks() { packs.clear(); auto& c = *ui.where.all; std::vector<std::tuple<int, String, String>> p; for (int i = 0; i < c.packs.size(); ++i) p.push_back ({ ui.prefs.isFav ("p|" + c.packs[i]) ? 0 : 1, c.packNames[i], c.packs[i] }); std::sort (p.begin(), p.end(), [] (auto& a, auto& b) { return std::get<0> (a) != std::get<0> (b) ? std::get<0> (a) < std::get<0> (b) : std::get<1> (a).compareNatural (std::get<1> (b)) < 0; }); for (auto& x : p) packs.push_back ({ std::get<2> (x), std::get<1> (x) }); }
    void open() { age = 0; scroll = 0; lights.clear(); slides.clear(); sortPacks(); num.setText (String (ui.prefs.tempo, std::abs (ui.prefs.tempo - std::round (ui.prefs.tempo)) < 0.005 ? 0 : 2), false); setVisible (true); toFront (false); layout(); }
    void resized() override { if (isVisible()) layout(); }
    void layout()
    {
        const float W = (float) getWidth(), H = (float) getHeight(); const String& n = ui.popName; rows.clear(); if (n != "opts" || ui.setup.plugin) num.setVisible (false);
        if (n == "place")
        {
            const float w = jmin (720.0f, W - 32); card = { W - 24 - w, 72, w, 0 }; const int lines = ((int) packs.size() + 1 + 2) / 3; gridH = (float) lines * 54 - 6; const float below = 14 + (float) ui.prefs.roots.size() * 36 + 34, room = H - 96 - 20 - 48 - 12 - below - 16; view = { card.getX() + 12, card.getY() + 20 + 48 + 12, w - 24, jmin (gridH, jmax (102.0f, room)) }; card.setHeight (view.getBottom() - card.getY() + below + 16); scroll = jlimit (0.0f, jmax (0.0f, gridH - view.getHeight()), scroll);
        }
        else if (n == "filter") { const float w = jmin (460.0f, W - 32); card = { W - 24 - w, 72, w, 0 }; float y = card.getY() + 20; auto put = [&] (float h, float gap) { rows.push_back ({ card.getX() + 20, y, w - 40, h }); y += h + gap; }; put (23, 18); put (40, 18); put (23, 18); put (40, 18); put (44, 18); put (44, 18); if (ui.where.filtered()) put (48, 18); card.setHeight (y - 18 + 20 - card.getY()); }
        else if (n == "update")
        {
            const float w = jmin (440.0f, W - 32); body = {}; body.setWordWrap (AttributedString::byWord); body.setLineSpacing (4); const auto s = updates().state(); if (s == Updater::ready) { int i = 0; for (auto& t : updates().notes()) if (i++ < 6) body.append ((i > 1 ? "\n" : "") + t, font (15, 500), text); if (i == 0) body.append ("Small fixes.", font (15, 500), text); } else body.append (message(), font (15, 500), text);
            textBox.createLayout (body, w - 48); const float th = std::ceil (textBox.getHeight()), foot = footnote().isEmpty() ? 0.0f : 30.0f, bh = buttonText().isEmpty() ? 0.0f : 20.0f + 48, h = 24 + 26 + 12 + th + bh + foot + 24; card = { 24, jmax (12.0f, H - h - ui.rowHeight() - 24), w, h }; rows.push_back ({ card.getX() + 24, card.getY() + 24, w - 48, 26 }); rows.push_back ({ card.getX() + 24, card.getY() + 62, w - 48, th }); if (bh > 0) rows.push_back ({ card.getX() + 24, card.getY() + 62 + th + 20, w - 48, 48 });
        }
        else { const float w = jmin (380.0f, W - 32); const int k = ui.setup.plugin ? 7 : 8; const float each = jmin (50.0f, (H - 126 - 12 - 34) / (float) k), h = (float) k * each - 6 + 40; card = { W - 24 - w, H - 126 - h, w, h }; for (int i = 0; i < k; ++i) rows.push_back ({ card.getX() + 20, card.getY() + 20 + (float) i * each, w - 40, each - 6 }); if (! ui.setup.plugin) { const auto r = rows[3]; numR = { r.getRight() - 62 - 68, r.getCentreY() - 20, 68, 40 }; num.setBounds (numR.toNearestInt()); num.setVisible (true); } }
        const int sw = (int) card.getWidth(), sh = (int) card.getHeight(); if (shade.isNull() || shadeW != sw || shadeH != sh) { shade = shadow (sw, sh); shadeW = sw; shadeH = sh; }
    }
    Updater& updates() const { return ui.setup.shared.updater; }
    // the words on the update card
    String heading() const { switch (updates().state()) { case Updater::installing: return t8 ("Updating…"); case Updater::restart: case Updater::done: return "Almost there"; case Updater::refused: case Updater::failed: return t8 ("The update didn’t happen"); default: return "Version " + updates().offered() + " is ready"; } }
    String message() const { switch (updates().state()) { case Updater::installing: return "If Windows asks for permission, press Yes. That is for the plugin."; case Updater::restart: case Updater::done: return ui.setup.plugin ? "The new version is in place. Close your music program and open it again to use it." : "The new version is in place. It is used the next time the app starts."; case Updater::refused: return "Nothing was changed. Windows needs your Yes to update the plugin."; case Updater::failed: return updates().problem() + " The version you have still works."; default: return {}; } }
    String buttonText() const { switch (updates().state()) { case Updater::ready: return "Update now"; case Updater::refused: case Updater::failed: return "Try again"; case Updater::restart: case Updater::done: return ui.setup.restart ? "Restart the app" : String(); default: return {}; } }
    String footnote() const { return updates().state() == Updater::ready && Updater::plugin().exists() ? "The plugin too. Windows asks for a Yes." : String(); }
    // what the line in the options says
    String lookText() const { auto& u = updates(); if (Updater::thisBuild() == 0 && ! u.waiting()) return "Test version"; switch (u.state()) { case Updater::checking: return t8 ("Looking…"); case Updater::getting: return "Getting it: " + String (u.progress()) + "%"; case Updater::newest: return "You have the newest"; case Updater::offline: return "Couldn't look. Try again"; case Updater::ready: return "Update to " + u.offered(); case Updater::idle: return "Look for updates"; default: return "Show the update"; } }
    static Rectangle<float> sw (Rectangle<float> r) { return { r.getRight() - 50, r.getCentreY() - 15, 50, 30 }; }
    Rectangle<float> cell (int i) const { const float w = (view.getWidth() - 16 - 12) / 3; return { view.getX() + 8 + (float) (i % 3) * (w + 6), view.getY() + (float) (i / 3) * 54 - scroll, w, 48 }; }
    Rectangle<float> select (Rectangle<float> r, const String& t, bool arrow = true) const { const float w = jmin (r.getWidth() - 110, std::ceil (width (font (15, 600), t)) + (arrow ? 54.0f : 34.0f)); return { r.getRight() - w, r.getCentreY() - 20, w, 40 }; }
    std::vector<std::pair<String, String>> forms() const { return { { "all", "Everything" }, { "one", "One-shots" }, { "loop", "Loops" }, { "stem", "Stems" } }; } std::vector<std::pair<String, String>> orders() const { return { { "name", "Name" }, { "bpm", "Slow to fast" }, { "key", "Key" } }; }
    std::vector<Rectangle<float>> chips (Rectangle<float> r, const std::vector<std::pair<String, String>>& t) const { std::vector<Rectangle<float>> o; float x = r.getX(); for (auto& p : t) { const float w = std::ceil (width (font (15, 600), p.second)) + 32; o.push_back ({ x, r.getY(), w, 40 }); x += w + 6; } return o; }
    static String instrument (const String& id) { return id == "lute" ? "Lute" : id == "choir" ? "Choir" : id == "saw" ? "Synth" : "Piano"; }
    String device() const { return ui.setup.deviceName ? ui.setup.deviceName() : String(); }
    std::vector<Zone> zones() override
    {
        std::vector<Zone> z { { veil, getLocalBounds().toFloat(), {}, [this] (const MouseEvent& e) { if (! card.contains (e.position)) ui.openPop ({}); }, {}, false } }; const String& n = ui.popName; auto& p = ui.prefs; auto flip = [this] (bool& b, bool replay = false) { return [this, &b, replay] (const MouseEvent&) { b = ! b; ui.prefs.changed(); if (replay) ui.again(); ui.changed(); }; };
        if (n == "place")
        {
            z.push_back ({ allPacks, { view.getX() + 8, card.getY() + 20, view.getWidth() - 16, 48 }, {}, [this] (auto&) { ui.where.toPack ({}); ui.openPop ({}); ui.changed(); }, {} });
            for (int i = 0; i <= (int) packs.size(); ++i)
            {
                const auto r = cell (i).getIntersection (view); if (r.getHeight() < 6) continue; if (i == (int) packs.size()) { z.push_back ({ addB, r, {}, [this] (auto&) { ui.openPop ({}); ui.addSamples(); }, {} }); break; }
                const String id = packs[(size_t) i].first; z.push_back ({ packBase + i, r, {}, [this, id] (auto&) { ui.where.toPack (id); ui.openPop ({}); ui.changed(); }, {} }); z.push_back ({ packStar + i, starAt (cell (i)).getIntersection (view), "Keep at the top", [this, id] (auto&) { ui.prefs.setFav ("p|" + id, ! ui.prefs.isFav ("p|" + id)); sortPacks(); repaint(); }, {} });
            }
            for (int i = 0; i < p.roots.size(); ++i) { const String path = p.roots[i]; z.push_back ({ rootB + i, rootX (i), "Stop using this folder (nothing is deleted)", [this, path] (auto&) { ui.removeFolder (path); layout(); repaint(); }, {} }); } if (p.roots.size() > 0) z.push_back ({ lookB, againR(), "Look for new sounds", [this] (auto&) { ui.library.lookAgain(); spin = 1; repaint(); }, {} }); if (ui.where.all->broken > 0) z.push_back ({ badB, statusR(), "Show them", [this] (auto&) { ui.where.toBag ("Bad"); ui.openPop ({}); ui.changed(); }, {} });
        }
        else if (n == "filter")
        {
            { const auto t = forms(); const auto c = chips (rows[1], t); for (int i = 0; i < (int) t.size(); ++i) { const String id = t[(size_t) i].first; z.push_back ({ formB + i, c[(size_t) i], {}, [this, id] (auto&) { ui.where.form = id; ui.where.open = {}; ui.changed(); layout(); }, {} }); } } { const auto t = orders(); const auto c = chips (rows[3], t); for (int i = 0; i < (int) t.size(); ++i) { const String id = t[(size_t) i].first; z.push_back ({ orderB + i, c[(size_t) i], {}, [this, id] (auto&) { ui.where.order = id; ui.changed(); layout(); }, {} }); } }
            z.push_back ({ keyB, select (rows[4], ui.where.key.isEmpty() ? String ("Any key") : ui.where.key), {}, [this] (auto&) { PopupMenu m; const StringArray k { "Any key", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; for (int i = 0; i < k.size(); ++i) m.addItem (i + 1, k[i], true, i == 0 ? ui.where.key.isEmpty() : ui.where.key == k[i]); ui.showMenu (m, select (rows[4], "Any key").toNearestInt(), [this, k] (int r) { if (r > 0) { ui.where.key = r == 1 ? String() : k[r - 1]; ui.changed(); layout(); } }); }, {} });
            z.push_back ({ waveSw, sw (rows[5]), {}, flip (p.showWaves), {} }); if (rows.size() > 6) z.push_back ({ unfilterB, rows[6], {}, [this] (auto&) { ui.where.unfilter(); ui.openPop ({}); ui.changed(); }, {} });
        }
        else if (n == "update") { if (rows.size() > 2) z.push_back ({ updateNow, rows[2], {}, [this] (auto&) { const auto s = updates().state(); if (s == Updater::restart || s == Updater::done) { if (ui.setup.restart) ui.setup.restart(); } else updates().install(); layout(); repaint(); }, {} }); }
        else if (! rows.empty())
        {
            { const auto r = select (rows.back(), lookText(), false); z.push_back ({ lookForB, r, {}, [this] (auto&) { if (updates().waiting()) ui.openPop ("update"); else updates().look(); repaint(); }, {} }); }
            z.push_back ({ autoSw, sw (rows[0]), {}, flip (p.autoPlay), {} }); z.push_back ({ nextSw, sw (rows[1]), {}, [this] (auto&) { auto& q = ui.prefs; q.keepGoing = ! q.keepGoing; if (q.keepGoing) q.repeat = false; q.changed(); if (q.keepGoing) { if (ui.spotIn() < 0) ui.move (1, true); else ui.play (ui.player.playing() ? ui.player.position() : 0); } repaint(); }, {} }); z.push_back ({ loopSw, sw (rows[2]), {}, [this] (auto&) { auto& q = ui.prefs; q.repeat = ! q.repeat; if (q.repeat) q.keepGoing = false; q.changed(); ui.again(); repaint(); }, {} }); z.push_back ({ syncSw, sw (rows[3]), {}, flip (p.matchTempo, true), {} });
            const auto r = rows[4]; auto shift = [this] (int by) { return [this, by] (const MouseEvent&) { ui.prefs.pitch = by == 0 ? 0 : jlimit (-12, 12, ui.prefs.pitch + by); ui.prefs.changed(); ui.again(); repaint(); }; }; z.push_back ({ lower, { r.getRight() - 128, r.getCentreY() - 20, 40, 40 }, "Lower", shift (-1), {} }); z.push_back ({ zero, { r.getRight() - 84, r.getCentreY() - 20, 40, 40 }, "Back to 0", shift (0), {} }); z.push_back ({ higher, { r.getRight() - 40, r.getCentreY() - 20, 40, 40 }, "Higher", shift (1), {} });
            z.push_back ({ instB, select (rows[5], instrument (p.instrument)), {}, [this] (auto&) { PopupMenu m; const StringArray id { "piano", "lute", "choir", "saw" }; for (int i = 0; i < 4; ++i) m.addItem (i + 1, instrument (id[i]), true, ui.prefs.instrument == id[i]); ui.showMenu (m, select (rows[5], instrument (ui.prefs.instrument)).toNearestInt(), [this, id] (int k) { if (k > 0) { ui.prefs.instrument = id[k - 1]; ui.prefs.changed(); ui.again(); repaint(); } }); }, {} });
            if (rows.size() > 7) z.push_back ({ deviceB, select (rows[6], device()), {}, [this] (auto&) { PopupMenu m; if (ui.setup.deviceMenu) ui.setup.deviceMenu (m); ui.showMenu (m, select (rows[6], device()).toNearestInt(), [this] (int) { repaint(); }); }, {} });
        }
        return z;
    }
    static Rectangle<float> starAt (Rectangle<float> r) { return { r.getRight() - 34, r.getCentreY() - 15, 30, 30 }; }
    Rectangle<float> rootRow (int i) const { return { view.getX() + 8, view.getBottom() + 14 + (float) i * 36, view.getWidth() - 16, 36 }; } Rectangle<float> rootX (int i) const { const auto r = rootRow (i); return { r.getRight() - 34, r.getCentreY() - 15, 30, 30 }; }
    Rectangle<float> statusR() const { const auto r = rootRow (ui.prefs.roots.size()); return { r.getX(), r.getY(), r.getWidth() - 44, 34 }; } Rectangle<float> againR() const { const auto r = rootRow (ui.prefs.roots.size()); return { r.getRight() - 34, r.getY() + 2, 30, 30 }; }
    void mouseDown (const MouseEvent& e) override { if (! sideButton (e) && num.isVisible() && ! numR.contains (e.position)) ui.grabKeyboardFocus(); Panel::mouseDown (e); }
    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) override { if (ui.popName == "place") { scroll = jlimit (0.0f, jmax (0.0f, gridH - view.getHeight()), scroll - w.deltaY * 220); repaint(); point (e.position); } }
    void step (float dt) override { if (age < 1) { age = jmin (1.0f, age + dt / 0.2f); repaint(); } if (spin > 0 && ! ui.library.busy()) spin = jmax (0.0f, spin - dt * 1.4f); else if (ui.library.busy() && ui.popName == "place") spin = spin <= 0.05f ? 1.0f : spin - dt; if (spin > 0) repaint(); }
    void toggle (Graphics& g, Rectangle<float> r, bool on, int id) { auto i = slides.try_emplace (id, on ? 1.0f : 0.0f).first; float& v = i->second; const float want = on ? 1.0f : 0.0f; v += (want - v) * 0.35f; if (std::abs (v - want) > 0.01f) MessageManager::callAsync ([w = SafePointer<Pop> (this)] { if (w != nullptr) w->repaint(); }); else v = want; pill (g, r, mix (Colour (0xff484c52), cream, v)); pill (g, { r.getX() + 4 + 20 * v, r.getY() + 4, 22, 22 }, mix (Colour (0xffd5d7da), ink, v)); }
    void paint (Graphics& g) override
    {
        const float a = ease (age); g.fillAll (Colour (0xff0e0f10).withAlpha (0.5f * jmin (1.0f, age * 1.2f))); g.saveState(); if (age < 1) { g.beginTransparencyLayer (jmin (1.0f, a)); g.addTransform (AffineTransform::translation (0, -8 * (1 - a))); }
        g.setOpacity (1); g.drawImage (shade, { card.getX() - 80, card.getY() - 56, card.getWidth() + 160, card.getHeight() + 160 }); pill (g, card, look::card, 28); const String& n = ui.popName; if (n == "place") paintPacks (g); else if (n == "filter" && rows.size() >= 6) paintFilter (g); else if (n == "update" && rows.size() >= 2) paintUpdate (g); else if (rows.size() >= 6) paintOptions (g);
        if (age < 1) g.endTransparencyLayer(); g.restoreState();
    }
    void paintPacks (Graphics& g)
    {
        const Colour b (0xff33373b), h (0xff3e4247); { const Rectangle<float> r (view.getX() + 8, card.getY() + 20, view.getWidth() - 16, 48); const bool on = ui.where.pack.isEmpty(); pill (g, r, on ? cream : mix (b, h, glow (allPacks)), 18); look::words (g, "All packs", r.withTrimmedLeft (18), font (15, 600), on ? ink : text); }
        g.saveState(); g.reduceClipRegion (view.getSmallestIntegerContainer()); for (int i = 0; i <= (int) packs.size(); ++i)
        {
            const auto r = cell (i); if (! r.intersects (view)) continue; if (i == (int) packs.size()) { pill (g, r, b.withMultipliedAlpha (glow (addB)), 18); ring (g, r, Colour (0xff3c4045), 18, 2); look::words (g, "+ Add samples", r.withTrimmedLeft (18), font (15, 600), text); break; }
            const bool on = ui.where.pack == packs[(size_t) i].first, fav = ui.prefs.isFav ("p|" + packs[(size_t) i].first); const float o = glow (-1 - i); pill (g, r, on ? cream : mix (b, h, o), 18); const Colour c = on ? ink : text; look::words (g, packs[(size_t) i].second, r.withTrimmedLeft (18).withTrimmedRight (fav || o > 0.05f ? 38.0f : 10.0f), font (15, 600), c);
            if (fav || o > 0.05f) { const auto s = starAt (r); pill (g, s, Colour (0x47808080).withMultipliedAlpha (glow (packStar + i))); draw (g, fav ? starFull : look::star, s, 17, (on ? ink : fav ? cream : text).withMultipliedAlpha (fav ? 1.0f : o)); }
        }
        if (scroll > 1) { g.setGradientFill (ColourGradient (look::card, 0, view.getY(), look::card.withAlpha (0.0f), 0, view.getY() + 18, false)); g.fillRect (view.withHeight (18)); } if (scroll < gridH - view.getHeight() - 1) { g.setGradientFill (ColourGradient (look::card.withAlpha (0.0f), 0, view.getBottom() - 26, look::card, 0, view.getBottom(), false)); g.fillRect (view.withTop (view.getBottom() - 26)); } g.restoreState();
        // where the sounds come from
        auto& p = ui.prefs; for (int i = 0; i < p.roots.size(); ++i) { const auto r = rootRow (i); draw (g, folder, { r.getX() + 4, r.getCentreY() - 9, 18, 18 }, 18, dim); const bool there = File (p.roots[i]).exists(); look::words (g, p.roots[i] + (there ? String() : String (t8 ("  (can’t be reached right now)"))), r.withTrimmedLeft (34).withTrimmedRight (44), font (14, 500), there ? text : found); button (g, rootB + i, rootX (i), look::close, 12, dim, white, Colour (0xff43474d)); }
        const auto& c = *ui.where.all; const auto s = statusR(); String t; if (ui.library.busy() && ui.library.total() > 0) t = "Reading " + number (ui.library.done()) + " of " + number (ui.library.total()); else if (! c.sounds.empty()) t = number ((int) c.sounds.size()) + " sounds, " + (c.broken == 0 ? String ("every file checked and fine") : number (c.broken) + (c.broken == 1 ? t8 (" of them can’t be played") : t8 (" of them can’t be played"))); look::words (g, t, s.withTrimmedLeft (34), font (14, 500), mix (dim, white, glow (badB))); if (p.roots.size() > 0) button (g, lookB, againR(), look::refresh, 17, dim, white, Colour (0xff43474d), (1 - spin) * MathConstants<float>::twoPi);
    }
    void chipRow (Graphics& g, Rectangle<float> r, const std::vector<std::pair<String, String>>& t, const String& now, int base) { const auto c = chips (r, t); for (int i = 0; i < (int) t.size(); ++i) { const bool on = t[(size_t) i].first == now; pill (g, c[(size_t) i], on ? cream : mix (look::field, Colour (0xff43474d), glow (base + i))); look::words (g, t[(size_t) i].second, c[(size_t) i], font (15, 600), on ? ink : text, Justification::centred); } }
    void choice (Graphics& g, Rectangle<float> r, const String& t, int id) { const auto s = select (r, t); pill (g, s, mix (look::field, Colour (0xff43474d), glow (id))); look::words (g, t, s.withTrimmedLeft (18).withTrimmedRight (34), font (15, 600), text); draw (g, look::down, { s.getRight() - 28, s.getCentreY() - 6, 12, 12 }, 12, icon); }
    void line (Graphics& g, Rectangle<float> r, const String& t) { look::words (g, t, r, font (15, 500), text); }
    void paintFilter (Graphics& g)
    {
        look::words (g, "Show", rows[0], font (17, 700), text); chipRow (g, rows[1], forms(), ui.where.form, formB); look::words (g, "Order", rows[2], font (17, 700), text); chipRow (g, rows[3], orders(), ui.where.order, orderB); line (g, rows[4], "Key"); choice (g, rows[4], ui.where.key.isEmpty() ? String ("Any key") : ui.where.key, keyB); line (g, rows[5], "Waveforms in the list"); toggle (g, sw (rows[5]), ui.prefs.showWaves, waveSw);
        if (rows.size() > 6) { pill (g, rows[6], mix (look::field, Colour (0xff43474d), glow (unfilterB))); look::words (g, "Show everything again", rows[6], font (15, 600), text, Justification::centred); }
    }
    void paintUpdate (Graphics& g)
    {
        look::words (g, heading(), rows[0], font (19, 700, -0.01f), text); textBox.draw (g, rows[1]); if (rows.size() < 3) return; const String b = buttonText(); pill (g, rows[2], mix (cream, Colour (0xfffff8ea), glow (updateNow))); look::words (g, b, rows[2], font (15, 600), ink, Justification::centred); if (const String f = footnote(); f.isNotEmpty()) look::words (g, f, rows[2].withY (rows[2].getBottom() + 8).withHeight (22), font (13, 500), dim, Justification::centred);
    }
    void paintOptions (Graphics& g)
    {
        auto& p = ui.prefs; line (g, rows[0], "Play when I click"); toggle (g, sw (rows[0]), p.autoPlay, autoSw); line (g, rows[1], "Keep going to the next sound"); toggle (g, sw (rows[1]), p.keepGoing, nextSw); line (g, rows[2], "Repeat"); toggle (g, sw (rows[2]), p.repeat, loopSw); line (g, rows[3], "Match my tempo"); toggle (g, sw (rows[3]), p.matchTempo, syncSw);
        if (num.isVisible()) pill (g, numR, look::field); else { const double t = ui.tempo(); look::words (g, tempoText (std::round (t * 100) / 100), rows[3].withTrimmedRight (62), font (15, 500), dim, Justification::centredRight); }
        line (g, rows[4], "Pitch"); const auto r = rows[4]; const Colour b (0xff3a3e43); auto sign = [&] (int id, float x, const String& s) { const Rectangle<float> q (x, r.getCentreY() - 20, 40, 40); pill (g, q, b.withMultipliedAlpha (glow (id))); look::words (g, s, q.translated (0, -1), font (22, 500), mix (icon, white, glow (id)), Justification::centred); }; sign (lower, r.getRight() - 128, t8 ("−")); sign (higher, r.getRight() - 40, "+"); look::words (g, (p.pitch > 0 ? "+" : p.pitch < 0 ? t8 ("−") : String()) + String (std::abs (p.pitch)), { r.getRight() - 84, r.getY(), 40, r.getHeight() }, font (15, 700), text, Justification::centred);
        line (g, rows[5], "MIDI plays as"); choice (g, rows[5], instrument (p.instrument), instB); if (rows.size() > 7) { line (g, rows[6], "Audio device"); choice (g, rows[6], device(), deviceB); }
        look::words (g, "Version " + updates().version(), rows.back(), font (15, 500), dim); { const auto s = select (rows.back(), lookText(), false); const bool go = updates().waiting(); pill (g, s, go ? cream : mix (look::field, Colour (0xff43474d), glow (lookForB))); look::words (g, lookText(), s, font (14, 600), go ? ink : text, Justification::centred); }
    }
    AttributedString body; TextLayout textBox; Box num; Rectangle<float> card, view, numR; std::vector<Rectangle<float>> rows; std::vector<std::pair<String, String>> packs; float age = 1, scroll = 0, gridH = 0, spin = 0; Image shade; int shadeW = 0, shadeH = 0; std::unordered_map<int, float> slides;
};

// ================================================================ the window itself
MainView::MainView (Setup s) : setup (std::move (s)), prefs (setup.shared.prefs), library (setup.shared.library), player (setup.player), where (prefs), screen (this, [this] (double t) { if (! testing) frame (t); })
{
    setLookAndFeel (&theme); setOpaque (true); setWantsKeyboardFocus (true); tip = std::make_unique<Tip>(); side = std::make_unique<Side> (*this); top = std::make_unique<Top> (*this); words = std::make_unique<Words> (*this, false); subs = std::make_unique<Words> (*this, true); list = std::make_unique<List> (*this); deck = std::make_unique<Deck> (*this); pop = std::make_unique<Pop> (*this);
    for (Component* c : std::initializer_list<Component*> { side.get(), words.get(), subs.get(), top.get(), list.get(), deck.get() }) addAndMakeVisible (c); addChildComponent (pop.get()); addChildComponent (tip.get());
    addMouseListener (&sideButtons, true); setup.shared.updater.addChangeListener (this); setup.shared.updater.begin(); library.addChangeListener (this); prefs.addChangeListener (this); player.setVolume ((float) prefs.volume / 100.0f); endings = player.finished();
    // the very first time: a folder called Samples on the desktop is taken as yours
    if (prefs.first) { prefs.first = false; const File desk = File::getSpecialLocation (File::userDesktopDirectory).getChildFile ("Samples"); if (prefs.roots.isEmpty() && desk.isDirectory()) prefs.roots.add (desk.getFullPathName()); prefs.changed(); }
    library.setFolders (prefs.roots); takeSounds(); setSize (1240, 800);
}
MainView::~MainView() { removeMouseListener (&sideButtons); setup.shared.updater.removeChangeListener (this); library.removeChangeListener (this); prefs.removeChangeListener (this); player.stop(); setLookAndFeel (nullptr); }

void MainView::resized()
{
    side->setBounds (0, 0, mid() ? 192 : 232, getHeight()); arrange(); pop->setBounds (getLocalBounds()); side->resized();
}
// everything right of the sidebar
void MainView::arrange()
{
    const int w = getWidth(), h = getHeight(), sideW = mid() ? 192 : 232, pad = mid() ? 16 : 22, foot = mid() ? 16 : 20, topH = mid() ? 70 : 76; const int x = sideW + pad, mw = w - x - pad; top->setBounds (x, 0, mw, topH); const int more = roundToInt (subsNow), top2 = topH + 56 + more; words->setBounds (x, topH, mw, 56); subs->setBounds (x, topH + 52, mw, jmax (1, jmin (34, more))); deck->setBounds (x, h - foot - 103, mw, 103); list->setBounds (x - 12, top2, mw + 24, h - foot - 103 - 6 - top2);
}
void MainView::paint (Graphics& g) { g.fillAll (bg); }
void MainView::paintOverChildren (Graphics& g) { if (! dropHint) return; g.fillAll (Colour (0xe6141517)); look::words (g, "Drop it here", getLocalBounds().toFloat(), font (26, 700), text, Justification::centred); }

double MainView::tempo() const { const double t = setup.songTempo ? setup.songTempo() : 0.0; return t > 0 ? t : prefs.tempo; }
Player::Settings MainView::settings() const { return { prefs.repeat, prefs.matchTempo, tempo(), prefs.pitch, prefs.instrument }; }

// after anything changed about where you are
void MainView::changed (bool jump)
{
    where.settle(); noteStep(); where.list(); const bool fresh = where.isNew(); spot = -1; subsWant = where.more().empty() ? 0.0f : 40.0f; spotIn(); if (fresh || jump || hop) { if (hop && spot >= 0) list->centre (spot); else if (fresh || jump) { list->toTop(); restart = true; } } hop = false; list->settle(); top->layout(); words->layout(); if (subsWant > 0) subs->layout(); subs->repaint(); side->repaint(); top->repaint(); words->repaint(); list->repaint(); deck->repaint(); if (pop->isVisible()) pop->repaint(); for (Panel* p : std::initializer_list<Panel*> { side.get(), top.get(), words.get(), subs.get(), list.get(), deck.get() }) p->look();
}

// ---- where you have been
MainView::Step MainView::stepNow() const { return { where.pack, where.kind, where.word, where.sub, where.kit, where.q, where.open, 0 }; }
void MainView::noteStep()
{
    if (travelling || where.all->sounds.empty()) return; const Step s = stepNow(); if (here < 0) { path = { s }; here = 0; return; } auto& was = path[(size_t) here]; if (s == was) { was.open = s.open; return; }
    was.at = list->target; if (s.q.isNotEmpty() && was.q.isNotEmpty() && s.pack == was.pack) { was = s; return; }                     // typing a word is one step, not one for every letter
    path.resize ((size_t) here + 1); path.push_back (s); if (path.size() > 100) path.erase (path.begin()); here = (int) path.size() - 1;
}
void MainView::go (int by)
{
    if (dragging) return; if (pop->isVisible()) { if (by < 0) openPop ({}); return; } if (here < 0) return; if (editing.isNotEmpty()) side->finish(); path[(size_t) here].at = list->target; path[(size_t) here].open = where.open;
    auto still = [this] (const Step& s) { bool known = s.kind.isEmpty() || s.kind == "Fav" || s.kind == "Bad" || prefs.folder (s.kind) != nullptr; for (auto& k : kinds()) known = known || s.kind == k.id; return known && (s.pack.isEmpty() || where.all->packs.contains (s.pack)) && (s.kit.isEmpty() || where.findGroup (s.kit) >= 0); };
    for (int i = here + by; i >= 0 && i < (int) path.size(); i += by)
    {
        const Step s = path[(size_t) i]; if (! still (s)) continue;                     // a folder or pack that is gone is skipped
        travelling = true; here = i; where.pack = s.pack; where.kind = s.kind; where.word = s.word; where.sub = s.sub; where.kit = s.kit; where.q = s.q; where.open = where.all->find (s.open) >= 0 ? s.open : String(); changed(); travelling = false;
        subsNow = subsWant; arrange(); list->target = s.at; list->pos = s.at; list->settle(); list->repaint(); grabKeyboardFocus(); return;
    }
}

void MainView::changeListenerCallback (ChangeBroadcaster* c)
{
    if (c == &setup.shared.updater) { side->clampScroll(); side->repaint(); if (pop->isVisible()) { pop->layout(); pop->repaint(); } return; }
    if (c == &library) { if (library.get() != where.all) takeSounds(); else { list->repaint(); if (pop->isVisible()) pop->repaint(); } return; }
    ++where.stamp; library.setFolders (prefs.roots); player.setVolume ((float) prefs.volume / 100.0f); const auto r = editing; side->clampScroll(); changed(); if (r.isNotEmpty()) side->edit();
}

void MainView::takeSounds()
{
    where.setCollection (library.get()); auto& all = *where.all; if (selected != nullptr) if (const int i = all.find (selected->id); i >= 0) selected = all.sounds[(size_t) i];
    if (goTo.isNotEmpty() && ! all.sounds.empty() && ! library.busy()) { StringArray packs; for (auto& s : all.sounds) if (s->file.getFullPathName().startsWith (goTo)) packs.addIfNotAlreadyThere (s->pack); goTo = {}; if (packs.size() == 1) where.toPack (packs[0]); else where.toPack ({}); }
    if (pop->isVisible()) { pop->sortPacks(); pop->layout(); } changed(); if (selected == nullptr) pickFirst();
}
void MainView::pickFirst() { auto& l = where.list(); for (int i = 0; i < (int) l.size(); ++i) if (! l[(size_t) i].head()) { selected = where.all->sounds[(size_t) l[(size_t) i].sound]; picked = selected->id; spot = i; list->repaint(); deck->repaint(); return; } }

int MainView::spotIn()
{
    if (selected == nullptr) return spot = -1; const auto& l = where.list(); auto same = [&] (int i) { return i >= 0 && i < (int) l.size() && ! l[(size_t) i].head() && where.all->sounds[(size_t) l[(size_t) i].sound]->id == selected->id; }; if (same (spot)) return spot; const int id = where.all->find (selected->id); if (id < 0) return spot = -1;
    for (int i = 0; i < (int) l.size(); ++i) if (l[(size_t) i].sound == id) return spot = i; if (selected->group >= 0) for (int i = 0; i < (int) l.size(); ++i) if (! l[(size_t) i].head()) { auto& s = *where.all->sounds[(size_t) l[(size_t) i].sound]; if (s.group == where.all->sounds[(size_t) id]->group && s.parts > 0) return spot = i; } return spot = -1;
}

void MainView::choose (int row, const ModifierKeys& mods, bool force)
{
    const auto& l = where.list(); if (row < 0 || row >= (int) l.size() || l[(size_t) row].head()) return; auto s = where.all->sounds[(size_t) l[(size_t) row].sound];
    if (mods.isCommandDown()) { if (picked.contains (s->id)) picked.removeString (s->id); else picked.add (s->id); list->repaint(); return; }
    if (mods.isShiftDown() && spotIn() >= 0) { picked.clear(); for (int i = jmin (spot, row); i <= jmax (spot, row); ++i) if (! l[(size_t) i].head()) picked.add (where.all->sounds[(size_t) l[(size_t) i].sound]->id); list->repaint(); return; }
    restart = false; selected = s; picked = StringArray (s->id); spot = row; if (prefs.autoPlay || force) play(); else stop(); list->repaint(); deck->repaint();
}

bool MainView::move (int by, bool force)
{
    if (restart && ! force && spotIn() >= 0 && list->yOf (spot) > (float) list->getHeight() - 20) { selected = nullptr; spot = -1; } const auto& l = where.list(); const int n = (int) l.size(), i = spotIn(), d = by < 0 ? -1 : 1; if (n == 0 || (force && (i < 0 || i + by >= n))) return false; int j = i < 0 ? 0 : jlimit (0, n - 1, i + by); while (j >= 0 && j < n && l[(size_t) j].head()) j += d;
    if (j < 0 || j >= n) { if (force) return false; if (d < 0) { j = 0; while (j < n && l[(size_t) j].head()) ++j; list->show (0); } else j = i; } if (j < 0 || j >= n) return false; if (! force && j == i && by != 0) { list->show (jmax (0, j - (j > 0 && l[(size_t) (j - 1)].head() ? 1 : 0))); return false; }
    list->show (j > 0 && l[(size_t) (j - 1)].head() && d < 0 ? j - 1 : j); choose (j, {}, force); return true;
}

void MainView::play (double from)
{
    if (selected == nullptr) return; Sound::Ptr hear = selected->sec == "preset" ? (selected->twin >= 0 && selected->twin < (int) where.all->sounds.size() ? where.all->sounds[(size_t) selected->twin] : nullptr) : selected; if (hear == nullptr || hear->bad) { stop(); return; }
    player.setVolume ((float) prefs.volume / 100.0f); player.play (selected, hear, from, settings()); endings = player.finished(); nextAt = prefs.keepGoing ? clock + 4.0 : 0; lookAhead(); list->repaint(); deck->repaint();
}
void MainView::lookAhead() { std::vector<File> f; const auto& l = where.list(); for (int i = spot + 1; i > 0 && i < (int) l.size() && f.size() < 2; ++i) if (! l[(size_t) i].head()) f.push_back (where.all->sounds[(size_t) l[(size_t) i].sound]->file); std::reverse (f.begin(), f.end()); player.soon (f); }
void MainView::stop() { player.stop(); nextAt = 0; list->repaint(); deck->repaint(); }
void MainView::flip() { if (player.playing()) stop(); else play(); }
void MainView::again() { if (player.playing()) player.change (settings()); deck->repaint(); }

void MainView::fold (const String& id)
{
    const bool open = where.open != id; where.open = open ? id : String(); changed(); if (! open) return; const auto& l = where.list(); const int i = where.all->find (id); for (int r = 0; r < (int) l.size(); ++r) if (l[(size_t) r].sound == i) { list->unfold (r, (int) where.partsOf (i).size()); break; }
}
void MainView::star (const String& id)
{
    if (id.isEmpty()) return; const StringArray ids = picked.size() > 1 && picked.contains (id) ? picked : StringArray (id); bool all = true; for (auto& x : ids) all = all && prefs.isFav (x); for (auto& x : ids) prefs.setFav (x, ! all); ++where.stamp; changed();
}
void MainView::openPop (const String& n) { popName = n; editing = {}; tip->show ({}, {}); if (n.isEmpty()) { pop->setVisible (false); grabKeyboardFocus(); } else { grabKeyboardFocus(); pop->open(); } }
void MainView::showMenu (PopupMenu m, Rectangle<int> under, std::function<void (int)> done) { m.setLookAndFeel (&theme); m.showMenuAsync (PopupMenu::Options().withParentComponent (this).withTargetScreenArea (localAreaToGlobal (under)).withMinimumWidth (under.getWidth()).withMaximumNumColumns (1), [w = SafePointer<MainView> (this), done] (int r) { if (w != nullptr) done (r); }); }

// ---- your own samples and folders
void MainView::addSamples()
{
    const File start = prefs.roots.isEmpty() ? File::getSpecialLocation (File::userDesktopDirectory) : File (prefs.roots[0]).getParentDirectory(); chooser = std::make_unique<FileChooser> ("Choose your sample folder", start); chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories, [w = SafePointer<MainView> (this)] (const FileChooser& c) { if (w != nullptr && c.getResult().exists()) w->addFolders ({ c.getResult().getFullPathName() }); });
}
void MainView::addFolders (const StringArray& paths)
{
    bool any = false; String last; for (auto& p : paths)
    {
        const File f (p); if (! f.isDirectory() && ! (f.existsAsFile() && Library::isSound (f))) continue; any = true; last = f.getFullPathName(); bool inside = false; for (auto& r : prefs.roots) inside = inside || last == r || f.isAChildOf (File (r)); if (inside) continue; for (int i = prefs.roots.size(); --i >= 0;) if (File (prefs.roots[i]).isAChildOf (f)) prefs.roots.remove (i); prefs.roots.add (last);
    }
    if (! any) return; goTo = last; where.unfilter(); where.q = {}; prefs.changed(); library.setFolders (prefs.roots); library.lookAgain();
}
void MainView::removeFolder (const String& p) { prefs.roots.removeString (p); prefs.changed(); library.setFolders (prefs.roots); }
void MainView::newFolder (const StringArray& ids) { const String id = "m" + String (Time::currentTimeMillis()); prefs.folders.push_back ({ id, "New folder", ids }); prefs.changed(); editing = id; side->edit(); }
void MainView::renameFolder (const String& id, const String& n) { if (auto* f = prefs.folder (id)) if (n.trim().isNotEmpty() && f->name != n.trim()) { f->name = n.trim(); prefs.changed(); } changed(); if (hasKeyboardFocus (true) || isShowing()) grabKeyboardFocus(); }
void MainView::deleteFolder (const String& id) { auto& f = prefs.folders; f.erase (std::remove_if (f.begin(), f.end(), [&] (auto& x) { return x.id == id; }), f.end()); if (where.kind == id) { where.kind = "Drums"; where.word = where.sub = {}; } prefs.changed(); }

// ---- dragging sounds out, or onto a folder
void MainView::grab (StringArray ids, Component* from)
{
    StringArray files; for (auto& id : ids) if (const int i = where.all->find (id); i >= 0 && where.all->sounds[(size_t) i]->file.existsAsFile()) files.add (where.all->sounds[(size_t) i]->file.getFullPathName()); if (files.isEmpty()) return;
    dragged = ids; dragging = true; hot = {}; tip->show ({}, {}); side->repaint(); if (testing) return;
    auto done = [w = SafePointer<MainView> (this)] { if (w != nullptr) { w->dragged.clear(); w->hot = {}; w->list->hover (0, {}); w->deck->hover (0, {}); w->words->hover (0, {}); w->subs->hover (0, {}); if (w->flash.isEmpty()) w->dragging = false; w->side->repaint(); } }; if (! performExternalDragDropOfFiles (files, false, from, done)) done();
}
void MainView::dropOn (const String& id)
{
    const StringArray ids = dragged; dragged.clear(); hot = {}; if (id.isEmpty() || ids.isEmpty()) { dragging = false; side->repaint(); return; } flash = id; flashUntil = clock + 0.6; if (id == "Fav") { for (auto& x : ids) prefs.setFav (x, true); } else if (id == "new") newFolder (ids); else if (auto* f = prefs.folder (id)) { for (auto& x : ids) f->sounds.addIfNotAlreadyThere (x); prefs.changed(); } ++where.stamp; changed();
}
void MainView::fileDragEnter (const StringArray& f, int x, int y) { fileDragMove (f, x, y); }
void MainView::fileDragMove (const StringArray&, int x, int y) { if (dragged.isEmpty()) { if (! dropHint) { dropHint = true; repaint(); } return; } const String h = side->dropAt (side->getLocalPoint (this, Point<int> (x, y)).toFloat()); if (h != hot) { hot = h; side->repaint(); } }
void MainView::fileDragExit (const StringArray&) { hot = {}; dropHint = false; side->repaint(); repaint(); }
void MainView::filesDropped (const StringArray& f, int x, int y) { dropHint = false; repaint(); if (dragged.isEmpty()) { addFolders (f); return; } dropOn (side->dropAt (side->getLocalPoint (this, Point<int> (x, y)).toFloat())); }

bool MainView::keyPressed (const KeyPress& k)
{
    const int c = k.getKeyCode(); const bool cmd = k.getModifiers().isCommandDown(); if (c == KeyPress::escapeKey) { if (pop->isVisible()) { openPop ({}); return true; } if (where.q.isNotEmpty()) { top->clear(); return true; } return false; } if (pop->isVisible()) return false;
    if (cmd && (c == 'f' || c == 'F')) { top->box.grabKeyboardFocus(); top->box.selectAll(); return true; } if (cmd) return false;
    if (k.getModifiers().isAltDown()) { if (c == KeyPress::leftKey || c == KeyPress::rightKey) { go (c == KeyPress::leftKey ? -1 : 1); return true; } return false; }
    if (c == KeyPress::downKey) move (1); else if (c == KeyPress::upKey) move (-1); else if (c == KeyPress::pageDownKey) move (8); else if (c == KeyPress::pageUpKey) move (-8); else if (c == KeyPress::homeKey) move (-1000000); else if (c == KeyPress::endKey) move (1000000); else if (c == KeyPress::spaceKey || c == KeyPress::returnKey) flip(); else if (c == 'f' || c == 'F') { if (selected != nullptr) star (selected->id); }
    else if ((c == KeyPress::rightKey || c == KeyPress::leftKey) && selected != nullptr && selected->parts > 0 && where.canFold()) { if ((c == KeyPress::rightKey) != (where.open == selected->id)) fold (selected->id); } else return false; return true;
}

void MainView::frame (double t)
{
    const float dt = last > 0 ? (float) jlimit (0.0, 0.1, t - last) : 0.016f; last = t; clock += dt; for (Panel* p : std::initializer_list<Panel*> { side.get(), top.get(), words.get(), subs.get(), list.get(), deck.get(), pop.get() }) if (p->isVisible()) { p->step (dt); if (p->animate (dt)) p->repaint(); } tip->step (dt, *this);
    if (subsNow != subsWant) { subsNow += (subsWant - subsNow) * (1 - std::exp (-dt / 0.045f)); if (std::abs (subsWant - subsNow) < 0.6f) subsNow = subsWant; arrange(); }
    if (flash.isNotEmpty() && clock > flashUntil) { flash = {}; if (dragged.isEmpty()) dragging = false; side->repaint(); }
    if (const int p = player.pulse(); p != pulse || ! player.playing()) { pulse = p; pulseAt = clock; } if (const bool n = clock - pulseAt > 1.0; n != noSound) { noSound = n; deck->repaint(); }
    if (player.playing()) { deck->repaint (deck->waveR.getUnion (deck->timeR.withTrimmedLeft (-12)).getSmallestIntegerContainer()); if (const auto r = list->waveArea(); ! r.isEmpty()) list->repaint (r); }
    if (const int e = player.finished(); e != endings) { endings = e; if (! (prefs.keepGoing && move (1, true))) { list->repaint(); deck->repaint(); } } else if (nextAt > 0 && clock > nextAt && player.playing() && prefs.keepGoing) { nextAt = 0; if (player.length() * (1 - player.position()) > 0.2 && ! move (1, true)) stop(); }
    if (const int s = library.shapes; s != shapes) { shapes = s; list->repaint(); deck->repaint (deck->waveR.getSmallestIntegerContainer()); }
    if (library.busy()) { if (where.all->sounds.empty()) list->repaint(); if (pop->isVisible()) pop->repaint(); }
}

var MainView::saveState() const { auto* o = new DynamicObject(); o->setProperty ("kind", where.kind); o->setProperty ("word", where.word); o->setProperty ("pack", where.pack); o->setProperty ("sound", selected != nullptr ? selected->id : String()); o->setProperty ("w", getWidth()); o->setProperty ("h", getHeight()); return var (o); }
void MainView::loadState (const var& v)
{
    if (! v.isObject()) return; where.kind = v.getProperty ("kind", "Drums").toString(); where.word = v["word"].toString(); where.pack = v["pack"].toString(); if (! where.all->sounds.empty()) { if (! where.all->packs.contains (where.pack)) where.pack = {}; if (const int i = where.all->find (v["sound"].toString()); i >= 0) { selected = where.all->sounds[(size_t) i]; picked = StringArray (selected->id); hop = true; } } changed();
}
