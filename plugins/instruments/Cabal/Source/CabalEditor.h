#pragma once
// Cabal: the window. 1280 x 820 at 100 %, 75 to 200 %.
#include "CabalToys.h"
#include "CabalLook.h"
#include "Brand.h"
namespace cnc::ui
{
    constexpr int kPages = 7, kMain = 6;                                                     // CUE is the first tab and the last index: the others keep their numbers
    // a number that is not in the control table: a field of the gesture
    void flightTab (Panel&);                                                                // PageFlight.cpp: the first tab of RITES
    struct Field : Ctl
    {
        Field (Host& x, Str n, std::function<float()> g, std::function<void (float)> s, float a, float b, bool l) : Ctl (x), label (n), get (std::move (g)), set (std::move (s)), lo (a), hi (b), log (l) { setMouseCursor (juce::MouseCursor::UpDownResizeCursor); setTitle (n); setWantsKeyboardFocus (true); tip = n + ": drag or use the wheel."; }
        Str label; std::function<float()> get; std::function<void (float)> set; float lo, hi; bool log; std::function<Str (float)> fmt; float n0 = 0;
        float norm() const { const float v = get(); return log ? std::log (v / lo) / std::log (hi / lo) : (v - lo) / (hi - lo); } void put (float n) { n = juce::jlimit (0.0f, 1.0f, n); set (log ? lo * std::pow (hi / lo, n) : lo + (hi - lo) * n); h.status = label + " " + fmt (get()); repaint(); }
        void paint (G& g) override { const auto r = getLocalBounds().toFloat(); g.setColour (col (&T() == &kLight ? T().tabClosed : T().inset)); g.fillPath (tile (r, 3)); ring (g, r); text (g, label, r.reduced (8, 0), plex (11.5f), col (T().muted)); if (box == nullptr) text (g, fmt (get()), r.reduced (8, 0), plex (12, 1), col (T().value), Just::centredRight); }
        void mouseDown (const juce::MouseEvent&) override { n0 = norm(); } std::function<bool (const Str&, float&)> read; void type() { typeIn (getLocalBounds().toFloat().withTrimmedLeft ((float) getWidth() * 0.4f), fmt (get()), [this] (const Str& s) -> Str { float v = 0; if (! (read ? read (s, v) : readValue (s, "s", v)) || v < lo - 1.0e-4f || v > hi + 1.0e-4f) return "Not understood, or out of range: " + fmt (lo) + " to " + fmt (hi) + "."; this->set (juce::jlimit (lo, hi, v)); return {}; }); }
        void mouseUp (const juce::MouseEvent& e) override { if (e.getDistanceFromDragStart() < 3 && e.mods.isLeftButtonDown() == false && ! e.mods.isPopupMenu()) type(); } void mouseDrag (const juce::MouseEvent& e) override { if (e.getDistanceFromDragStart() > 2) put (n0 + (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / 220 * (e.mods.isShiftDown() ? 0.1f : 1.0f)); } void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { put (norm() + (w.deltaY > 0 ? 0.01f : -0.01f)); }
        bool keyPressed (const juce::KeyPress& k) override { const int d = k.isKeyCode (juce::KeyPress::upKey) ? 1 : k.isKeyCode (juce::KeyPress::downKey) ? -1 : 0; if (d) put (norm() + 0.01f * (float) d); if (k.isKeyCode (juce::KeyPress::returnKey)) { type(); return true; } return d != 0; }
    };
    // files to drag into the host or a folder. They are written when the drag starts, into the folder for renders, and stay there: the host may only point at them
    struct Tile : Ctl
    {
        Tile (Host& x, const Str& t, std::function<juce::StringArray()> f) : Ctl (x), label (t), files (std::move (f)) { setTitle (t); setMouseCursor (juce::MouseCursor::DraggingHandCursor); setWantsKeyboardFocus (true); }
        Str label, under, none = "There is nothing to drag yet."; std::function<juce::StringArray()> files; std::function<bool()> ready; std::function<void()> go; std::function<Str()> live; bool thin = false, going = false, was = false;
        bool ok() const { return ! ready || ready(); } void tick() override { const bool n = ok(); if (live) { const auto s = live(); if (s != label) { label = s; repaint(); } } if (n != was) { was = n; repaint(); } }
        void paint (G& g) override { const auto r = getLocalBounds().toFloat(); const float a = ok() ? 1.0f : dimmed(); flatKey (g, r.reduced (0.5f), hot && ok(), false, ok() ? 1.0f : 0.55f); g.setColour (accentOf (*this, h).withAlpha (a)); for (int i = 0; i < 6; ++i) g.fillRect (R (r.getX() + 8 + 4.0f * (float) (i % 2), r.getCentreY() - 5 + 4.0f * (float) (i / 2), 2, 2)); if (key) ring (g, r, kBtn); auto t = r.withTrimmedLeft (22).withTrimmedRight (6); if (under.isNotEmpty()) { text (g, label, t.removeFromTop (r.getHeight() * 0.55f).withTrimmedTop (4), plex (12.5f, 1), col (T().text, a)); text (g, under, t.withTrimmedBottom (4), plex (11), col (T().muted, a)); } else text (g, label, t, plex (12, 1), col (T().text, a)); }
        void mouseDrag (const juce::MouseEvent& e) override { if (! going && e.getDistanceFromDragStart() > 5) drag(); } void mouseUp (const juce::MouseEvent& e) override { if (! going && ! e.mods.isPopupMenu() && go && getLocalBounds().contains (e.getPosition())) go(); going = false; }
        bool keyPressed (const juce::KeyPress& k) override { if (! k.isKeyCode (juce::KeyPress::returnKey) || ! go) return false; go(); return true; }
        void drag() { going = true; if (! ok()) { h.status = none; return; } const auto f = files(); if (f.isEmpty()) { if (h.status.isEmpty()) h.status = none; return; } h.status = Str (f.size()) + (f.size() == 1 ? " file is written to " : " files are written to ") + juce::File (f[0]).getParentDirectory().getFullPathName() + "."; juce::DragAndDropContainer::performExternalDragDropOfFiles (f, false, this); }
    };
    // a plain slider for a number that is not in the control table, 0..1
    struct Bar : Ctl
    {
        Bar (Host& x, const Str& t, std::function<float()> g, std::function<void (float)> s) : Ctl (x), get (std::move (g)), set (std::move (s)) { setTitle (t); setWantsKeyboardFocus (true); } std::function<float()> get; std::function<void (float)> set; float was = -1;
        void tick() override { if (get() != was) { was = get(); repaint(); } } void put (float n) { set (juce::jlimit (0.0f, 1.0f, n)); repaint(); }
        void paint (G& g) override { const auto r = getLocalBounds().toFloat().reduced (7, 0); const float y = r.getCentreY(), x = r.getX() + r.getWidth() * get(), q = 5.6f; g.setColour (col (T().inset)); g.fillRect (R (r.getX(), y - 1.8f, r.getWidth(), 3.6f)); g.setColour (col (T().line)); g.drawRect (R (r.getX(), y - 1.8f, r.getWidth(), 3.6f).expanded (0.5f), 0.7f); g.setColour (col (T().value)); g.fillRect (R (r.getX(), y - 1.8f, x - r.getX(), 3.6f)); juce::Path p; p.addQuadrilateral (x, y - q, x + q, y, x, y + q, x - q, y); g.setColour (col (T().panel)); g.fillPath (p); g.setColour (hot || key ? accentOf (*this, h) : col (T().value)); g.strokePath (p, juce::PathStrokeType (1.5f)); }
        void at (const juce::MouseEvent& e) { if (! e.mods.isPopupMenu()) put ((e.position.x - 7) / ((float) getWidth() - 14)); } void mouseDown (const juce::MouseEvent& e) override { at (e); } void mouseDrag (const juce::MouseEvent& e) override { at (e); } void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { put (get() + (w.deltaY > 0 ? 0.01f : -0.01f)); }
        bool keyPressed (const juce::KeyPress& k) override { const int d = k.isKeyCode (juce::KeyPress::rightKey) || k.isKeyCode (juce::KeyPress::upKey) ? 1 : k.isKeyCode (juce::KeyPress::leftKey) || k.isKeyCode (juce::KeyPress::downKey) ? -1 : 0; if (d) put (get() + 0.01f * (float) d); return d != 0; }
    };
    void drawClip (G&, R, const Picture&, Col, float playAt = -1);                           // a rendered sound, scaled to its own peak
    void openCapture (Host&); void openRender (Host&); void openSurround (Host&);            // the panels over any page
    void sheet (Host&, R, std::vector<Panel::Tab>, std::function<void (Panel&, int)>, int tab); void sheetHead (Panel&, const char* name, const Str& sub);      // what they are made with
    void chooseFolder (Host&, std::function<void (juce::File)>);                             // starts at the folder for renders
    // one engine toy drawn live (CabalToys.h) for a layer: keep one per place it is shown; update() at each tick, true when the picture changed
    struct LiveToy { juce::Image img; std::vector<std::uint32_t> buf; float last = 0; double struck = -1.0e9; int skip = 0; bool update (Host&, int layer, int w, int h); bool updateFx (Host&, int fx, int w, int h);      /* fx: the effect toy of that effect */ bool take (int w, int h); void draw (G& g, R r) const { if (img.isValid()) { g.setOpacity (1); g.drawImage (img, r, juce::RectanglePlacement::centred); } } };
    struct BigToy : Ctl      // a toy, large: drag it and the two dials it names move, its hint under it. layer >= 0: an engine's; fx >= 0: an effect's
    {
        BigToy (Host&, int layer, int fx = -1);
        int l, fx; LiveToy toy; int cx = -1, cy = -1; P2 lastAt; bool corner = false; std::array<float, 4> ghost {};      // corner: in a low panel, the picture larger and the hint smaller
        Str words() const;
        R box() const; toys::Grab grabbed() const; void tick() override; void paint (G&) override; void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override;
    };
    // the modulators as cells to drag from (CabalLook.cpp): the strip at the foot of a page, and on MAIN
    std::unique_ptr<Display> sourceCell (Host&, int source, bool quiet = false); std::vector<int> stripSources();    // quiet: a source that moves nothing is drawn as an outline
    void modulatorEditor (Panel&, int source);      // one modulator's picture and dials, as on SPIRITS (PageSpirits.cpp)
    void forcesShowSource (Host&, int source);      // FORCES, its Source tab (PageForces.cpp)
    // the small pictures beside MAIN's dials (PageSpirits.cpp)
    // the parts of an opened layer that are its engine's own, and the two filters' (PageSpirits.cpp)
    void layerSound (Panel&, int layer); void layerEnvelope (Panel&, int layer); Str layerDialName (Host&, int layer, int dial); Str layerDialTip (Host&, int layer, int dial);
    void layerFilter (Panel&, int filter); void layerRouting (Panel&); Str filterDialName (Host&, int filter, int which); std::function<Str (float)> filterDialWords (Host&, int filter, int which);
    void mainInsideView (Panel&, R, int layer); void mainFilterView (Panel&, R, int filter); void mainEnvView (Panel&, R, int layer);
    void openKeys (Host&);
    void openBrowser (Host&); void openHelp (Host&);      // the preset browser from the header (PageGrimoire.cpp), and "?"
    void closeSheet (Host&);
    // presets of one source (fx -1: the layer's) or of one effect (CabalModules.h)
    void moduleMenu (Host&, juce::Component& at, int layer, int fx);
    void stepModule (Host&, int layer, int fx, int by);
    struct ModulePill : Ctl      // "< name >": step through the presets, click the name for the list and "Save as preset"
    {
        ModulePill (Host& x, int layer_, int fx_) : Ctl (x), layer (layer_), fx (fx_) { setWantsKeyboardFocus (true); setTitle (fx_ >= 0 ? "Effect preset" : "Source preset"); tip = fx_ >= 0 ? "Presets of this effect. The arrows step through them." : "Presets of this layer's source. Level, pan, routing and delay stay as they are."; }
        int layer, fx; Str was;
        Str words() const; void tick() override; void paint (G&) override; void mouseUp (const juce::MouseEvent&) override; bool keyPressed (const juce::KeyPress&) override;
    };                                                                   // a keyboard along the foot (CabalLook.cpp)

    struct Window : juce::Component, juce::FileDragAndDropTarget, private juce::Timer
    {
        explicit Window (CabalProcessor&);
        brand::Hook brandHook { *this };      // the seal and the name open the website
        ~Window() override;
        void paint (G&) override; void paintOverChildren (G&) override;
        void go (int page); void tick(); void step (bool back);
        static int heightFor (const CabalProcessor&); void place(); void setTall (bool); void menu(); void settings(); void help(); void transport(); void listen(); void playChange();
        Button* lightKey = nullptr; Button* darkKey = nullptr; juce::Component* undoKey = nullptr; juce::Component* takeDrag = nullptr; double fired = 0, stale = 0; ClipPtr heard; float lufs = -120, sub = -90;
        void mouseUp (const juce::MouseEvent&) override; bool keyPressed (const juce::KeyPress&) override;
        bool isInterestedInFileDrag (const juce::StringArray&) override; void filesDropped (const juce::StringArray&, int x, int y) override;
        Host h; int base = kMain; std::unique_ptr<juce::Component> shade; std::array<std::unique_ptr<Page>, kPages> page; std::unique_ptr<Page> head, popTools; std::unique_ptr<juce::Component> picker;
        static constexpr int kW = 1280, kH = 820, kTaller = 140;
    private:
        void timerCallback() override { tick(); }
        int quietTicks = 0, built = 0, picked = -1, hold = 0; Str lastStatus; std::array<float, 8> met {}; std::array<int, 6> readout {}; bool alarm = false; const Theme* worn; juce::Image top; std::uint64_t topKey = 0; juce::Image old; double oldAt = 0, began = 0, spent = 0; int frames = 0;
    };
    struct Editor : juce::AudioProcessorEditor, private juce::Timer
    {
        explicit Editor (CabalProcessor&); ~Editor() override; void resized() override; Window& inner() { return *w; }
        void theme (bool light); void rebuild(); void fit (float scale = 0);                                            // light or dark, remembered for every plugin that has a light skin
    private: void keep(); void restore(); void timerCallback() override; void show();      // Impact in front, or the Workshop
        CabalProcessor& pr; std::unique_ptr<Window> w; std::unique_ptr<juce::Component> front; bool ready = false;
    };
}
