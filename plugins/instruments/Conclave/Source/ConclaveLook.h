#pragma once
// Conclave: everything the pages are built from. Colour and font tokens, drawing helpers, and the controls: tabbed panel, dial, quiet value,
// slider, menu, segments, button, lamp, display, curve editor. Sizes are window pixels at 100 %. The window's one timer calls tick();
// a control repaints only when what it shows has changed. Every control is bound to one index of the control table (ConclaveParams.h).
#include "ConclaveProcessor.h"
#include "ConclaveColours.h"

namespace cnc::ui
{
    using G = juce::Graphics; using R = juce::Rectangle<float>; using P2 = juce::Point<float>; using Col = juce::Colour; using Str = juce::String; using Just = juce::Justification;

    // ---- tokens
    const Theme& T();                       // the page's theme
    void setLight (bool);
    inline Col col (std::uint32_t rgb, float a = 1) { return Col ((juce::uint8) (rgb >> 16), (juce::uint8) (rgb >> 8), (juce::uint8) rgb, a); }
    inline Col slotCol (int l, float a = 1) { return col (kDark.slot[l & 7], a); }         // inside displays
    inline Col slotPage (int l, float a = 1) { return col (T().slot[l & 7], a); }          // on the page
    Col srcCol (int source, bool page = true);                                             // a modulator's family colour
    Str srcName (int source); Str srcShort (int source);
    juce::Font plex (float px, int weight = 0);                                            // 0 regular, 1 medium, 2 semibold; px = em size
    juce::Font fell (float px);

    // ---- drawing
    void text (G&, const Str&, R, const juce::Font&, Col, Just = Just::centredLeft);
    juce::Path cut (R, float c = 5);                                                       // a box with cut corners
    void plate (G&, R, bool grid = true);                                                  // the dark inset of a display
    void halo (G&, P2, float r, Col, float strength);
    void meterRow (G&, R, float level, Col, int cells);                                    // little blocks, level 0..1
    void tieIcon (G&, int kind, R, Col);
    void curvePath (juce::Path&, const float* y, int n, R, float lo, float hi, bool start = true);
    template <int N> juce::Path pathOf (const Curve<N>& c, R r) { juce::Path p; for (int i = 0; i <= 160; ++i) { const float x = i / 160.0f, y = md::curveAt (c, x); const P2 q (r.getX() + x * r.getWidth(), r.getBottom() - y * r.getHeight()); if (i == 0) p.startNewSubPath (q); else p.lineTo (q); } return p; }
    void axisHz (G&, R, float lo, float hi);                                               // 100, 1k, 10k along the foot
    inline float hzX (float hz, float lo, float hi) { return std::log (juce::jmax (lo, hz) / lo) / std::log (hi / lo); }

    // the picture of an envelope set by dials: a width for each stage (longer times wider, not to scale), the engine's own bends
    struct EnvPic { EnvSet e; R r; std::array<float, 7> x {}; EnvPic (const EnvSet&, R); float y (float stage) const; P2 at (float stage) const; juce::Path path() const; P2 dot (const View::Cursor&) const; };
    struct Host;
    EnvSet envOf (Host&, int e, int layer);                                                // e 0 = the layer's amp, 1..3 = ENV 2..4

    // ---- values
    float normOf (const sk::ParamInfo&, float v); float valueOf (const sk::ParamInfo&, float n);
    Str show (float v, const char* unit, int decimals, bool sign);
    Str noteName (int note);
    bool readValue (const Str&, const char* unit, float& out);                             // "2k", "1.9 kHz", "-6", "1/8", "C3", "30L", "+7"

    //==========================================================================
    struct Ctl;
    struct Host                                                                            // one per window
    {
        explicit Host (ConclaveProcessor& q) : p (q) {}
        ConclaveProcessor& p; View v; bool sounding = false; float light = 1;
        int layer = 0, tie = 0, row = 0, page = 0; Str status; bool rebuild = false; juce::Component* root = nullptr;
        int dragSrc = 0; P2 dragAt; int lastSrc = mLfo1;                                    // a modulator on its way to a control

        const State& st() const { return p.state(); }
        float get (int c) const { return p.value (c); }
        int geti (int c) const { return juce::roundToInt (p.value (c)); }
        bool on (int c) const { return p.value (c) > 0.5f; }
        template <class F> void edit (F&& f) { p.edit (std::forward<F> (f)); }
        void change (int c, float v) { p.change (c, v); }
        void remake() { rebuild = true; }                                                   // panels build themselves again at the next tick
        void look (int l, int t) { layer = l; tie = t; p.engine().show (l, t); remake(); }
        int engineOf (int l) const { return geti (layerS (l, sEngine)); }
        int mode (int l) const { const int e = engineOf (l); return e == eStrings || e == eBreath ? geti (layerS (l, sOpt)) : 0; }
        Str layerName (int l) const { return names::engine[juce::jlimit (0, (int) eEmpty, engineOf (l))]; }
        bool connect (int source, int dest, float amount = 35);                            // a new matrix row; false when all 64 are used
        void setEngine (int l, int e);
        int newTie (int from, int to, int kind);                                           // with the kind's own start values; -1 when full
        void setTieKind (int t, int kind);
        void cutTie (int t);
        int rowsOf (int dest) const { int n = 0; for (const auto& r : st().row) n += r.used() && r.dest == dest; return n; }
        int rowsFrom (int src) const { int n = 0; for (const auto& r : st().row) n += r.used() && r.source == src; return n; }
        Str destName (int dest) const;
    };

    struct Ctl : juce::Component
    {
        explicit Ctl (Host& x) : h (x) { setRepaintsOnMouseActivity (false); }
        Host& h; Str tip; bool hot = false;
        virtual void tick() {}
        void mouseEnter (const juce::MouseEvent&) override { hot = true; if (tip.isNotEmpty()) h.status = tip; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hot = false; repaint(); }
        void focusGained (FocusChangeType t) override { key = t == focusChangedByTabKey; repaint(); }
        void focusLost (FocusChangeType) override { key = false; repaint(); }
        void ring (G&, R, float c = 3);                                                     // hover and keyboard focus outline
        bool key = false;
    };

    // a number: drag, wheel, arrows, type, double-click for the default, right-click for the rest
    struct ValueCtl : Ctl
    {
        ValueCtl (Host&, int control, const Str& label, Col colour, const DialInfo* d = nullptr);
        int c; Str label; Col colour; const DialInfo* di; bool plusSign = false; std::function<Str (float)> fmt; std::function<bool()> enabled; float dragPx = 190, lo = -1.0e9f, hi = 1.0e9f;
        float norm() const; void setNorm (float n);
        float own() const { return di ? warp (norm(), di->lo, di->hi, di->centre) : h.get (c); }
        Str shown() const; bool twoSided() const; float zero() const;
        bool alive() const { return ! enabled || enabled(); }
        void tick() override;
        void mouseEnter (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override; void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        bool keyPressed (const juce::KeyPress&) override;
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
        virtual R valueArea() const { return getLocalBounds().toFloat(); }
        void type(); void menu(); void reset();
    protected:
        float from = 0, wasN = -1, wasL = 0; int wasRows = 0; bool dragging = false, moved = false; std::unique_ptr<juce::TextEditor> box;
    };
    struct Knob : ValueCtl { using ValueCtl::ValueCtl; float rad = 22; void paint (G&) override; R valueArea() const override; };
    struct Quiet : ValueCtl { using ValueCtl::ValueCtl; bool last = false; void paint (G&) override; };
    struct Num : ValueCtl { using ValueCtl::ValueCtl; void paint (G&) override; };       // one line: caption left, value right
    struct Slider : ValueCtl { using ValueCtl::ValueCtl; bool number = false; void paint (G&) override; void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; };

    struct Button : Ctl
    {
        Button (Host& x, const Str& t, std::function<void()> f) : Ctl (x), label (t), go (std::move (f)) { setWantsKeyboardFocus (true); setTitle (t); }
        Str label; std::function<void()> go; std::function<bool()> on, enabled; Col fill = col (T().accent); float px = 12; bool dashed = false; std::function<void (G&, R, Col)> icon;
        void paint (G&) override; void tick() override; void mouseUp (const juce::MouseEvent&) override; bool keyPressed (const juce::KeyPress&) override;
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    private: bool was = false;
    };
    struct Lamp : Ctl
    {
        Lamp (Host& x, std::function<bool()> g, std::function<void (bool)> s, Col k) : Ctl (x), get (std::move (g)), set (std::move (s)), colour (k) { setWantsKeyboardFocus (true); }
        std::function<bool()> get; std::function<void (bool)> set; Col colour; bool was = false;
        void paint (G&) override; void tick() override { if (get() != was) { was = get(); repaint(); } } void mouseUp (const juce::MouseEvent&) override { set (! get()); h.remake(); repaint(); }
    };
    // one of a list: a box with an arrow, wheel and small step arrows
    struct Menu : Ctl
    {
        Menu (Host& x, juce::StringArray i, std::function<int()> g, std::function<void (int)> s) : Ctl (x), items (std::move (i)), get (std::move (g)), set (std::move (s)) { setWantsKeyboardFocus (true); }
        juce::StringArray items; std::function<int()> get; std::function<void (int)> set; Col colour = col (T().text); bool arrows = true, wrapGroups = false; int was = -99; Str prefix; std::vector<std::pair<int, Str>> heads;   // heads: a heading before item n
        void paint (G&) override; void tick() override { if (get() != was) { was = get(); repaint(); } }
        void mouseUp (const juce::MouseEvent&) override; void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override; bool keyPressed (const juce::KeyPress&) override;
        void step (int d); void open();
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    };
    struct Seg : Ctl
    {
        Seg (Host& x, juce::StringArray i, std::function<int()> g, std::function<void (int)> s) : Ctl (x), items (std::move (i)), get (std::move (g)), set (std::move (s)) { setWantsKeyboardFocus (true); }
        juce::StringArray items; std::function<int()> get; std::function<void (int)> set; Col fill = col (T().accent); int was = -99, over = -1;
        void paint (G&) override; void tick() override { if (get() != was) { was = get(); repaint(); } }
        void mouseMove (const juce::MouseEvent& e) override { const int k = at (e.x); if (k != over) { over = k; repaint(); } } void mouseExit (const juce::MouseEvent& e) override { over = -1; Ctl::mouseExit (e); }
        void mouseUp (const juce::MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition())) { set (at (e.x)); h.remake(); repaint(); } }
        bool keyPressed (const juce::KeyPress&) override; int at (int x) const { return juce::jlimit (0, items.size() - 1, x * items.size() / juce::jmax (1, getWidth())); }
    };
    // a picture. live: drawn again at every tick while there is sound
    struct Display : Ctl
    {
        Display (Host& x, std::function<void (G&, R)> f, bool l = true) : Ctl (x), draw (std::move (f)), live (l) {}
        std::function<void (G&, R)> draw; bool live, grid = true, box = true; std::function<void (const juce::MouseEvent&, int)> mouse;   // int: 0 down, 1 drag, 2 up, 3 double, 4 move
        std::function<void (float)> wheel; bool wasSounding = true;
        void paint (G& g) override { const auto r = getLocalBounds().toFloat(); if (box) plate (g, r, grid); draw (g, r); }
        void tick() override { if (live && (h.sounding || wasSounding)) repaint(); wasSounding = h.sounding; }
        void mouseDown (const juce::MouseEvent& e) override { if (mouse) { mouse (e, 0); repaint(); } } void mouseDrag (const juce::MouseEvent& e) override { if (mouse) { mouse (e, 1); repaint(); } }
        void mouseUp (const juce::MouseEvent& e) override { if (mouse) { mouse (e, 2); repaint(); } } void mouseDoubleClick (const juce::MouseEvent& e) override { if (mouse) { mouse (e, 3); repaint(); } }
        void mouseMove (const juce::MouseEvent& e) override { if (mouse) mouse (e, 4); }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { if (wheel) { wheel (w.deltaY); repaint(); } }
    };
    // a drawn curve: double-click adds or removes a point, drag moves it, drag a line up or down to bend it. 55 % strength at rest.
    struct CurveBox : Ctl
    {
        using C = Curve<32>;
        CurveBox (Host& x, int most, std::function<C()> g, std::function<void (const C&)> s, Col k) : Ctl (x), cap (most), get (std::move (g)), set (std::move (s)), colour (k) { tip = "Double-click to add or remove a point, drag a line to bend it."; }
        int cap; std::function<C()> get; std::function<void (const C&)> set; Col colour; std::function<void (G&, R)> under, over; bool centre = false, fill = true, live = true; std::function<bool()> drawn; std::function<C()> first; std::function<void()> clear; Str clearName = "Clear the curve"; int grab = -1, bendAt = -1; float bend0 = 0;
        R area() const { return getLocalBounds().toFloat().reduced (7, 9); }
        void paint (G&) override; void tick() override { if (live && h.sounding) repaint(); }
        void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override { grab = bendAt = -1; repaint(); } void mouseDoubleClick (const juce::MouseEvent&) override;
    };
    template <int N> CurveBox::C widen (const Curve<N>& c) { CurveBox::C o; o.n = std::min (c.n, 32); for (int i = 0; i < o.n; ++i) o.p[(size_t) i] = c.p[(size_t) i]; return o; }
    template <int N> void narrow (const CurveBox::C& c, Curve<N>& o) { o.n = std::min (c.n, N); for (int i = 0; i < o.n; ++i) o.p[(size_t) i] = c.p[(size_t) i]; }

    struct Note : Ctl { Note (Host& x, const Str& s, float px, Col k, Just j = Just::centredLeft, int w = 0) : Ctl (x), t (s), f (plex (px, w)), k0 (k), just (j) { setInterceptsMouseClicks (false, false); } Str t; juce::Font f; Col k0; Just just; std::function<Str()> live;
        void paint (G& g) override { text (g, live ? live() : t, getLocalBounds().toFloat(), f, k0, just); } void tick() override { if (live) { const auto s = live(); if (s != t) { t = s; repaint(); } } } };

    //==========================================================================
    // A panel with cut corners and tabs. Its build function places the controls of the open tab; positions count from the panel's corner.
    struct Panel : Ctl
    {
        struct Tab { Str name; Col colour; int source = 0; std::function<bool()> used; };
        Panel (Host& x, std::vector<Tab> t, std::function<void (Panel&, int)> b) : Ctl (x), tabs (std::move (t)), build (std::move (b)) {}
        std::vector<Tab> tabs; std::function<void (Panel&, int)> build; int cur = 0; std::function<void (int)> onTab; std::function<std::vector<Tab>()> retab; std::vector<float> widths;
        std::vector<std::unique_ptr<Ctl>> kids; juce::OwnedArray<Ctl> heads;
        void make(); void open (int t) { if (t != cur) { cur = t; if (onTab) onTab (t); make(); } }
        void paint (G&) override; void tick() override; R tabRect (int i) const;

        // building; x, y as in docs/conclave/COORDS.txt
        template <class C, class... A> C& add (R r, A&&... a) { auto u = std::make_unique<C> (h, std::forward<A> (a)...); auto& c = *u; c.setBounds (r.toNearestInt()); addAndMakeVisible (c); kids.push_back (std::move (u)); return c; }
        Knob& dial (int c, float cx, float cy, float r, const Str& label, Col k, const DialInfo* d = nullptr);
        void quiet (R, std::vector<std::pair<int, Str>>, Col);                               // a row of quiet values
        Menu& menu (R, int c, juce::StringArray items); Menu& menu (R, juce::StringArray, std::function<int()>, std::function<void (int)>);
        Seg& seg (R, int c, juce::StringArray items); Seg& seg (R, juce::StringArray, std::function<int()>, std::function<void (int)>);
        Button& button (R, const Str&, std::function<void()>); Button& toggle (R, const Str&, int c);
        Lamp& lamp (float cx, float cy, int c, Col); Lamp& lamp (float cx, float cy, std::function<bool()>, std::function<void (bool)>, Col);
        Display& display (R, std::function<void (G&, R)>, bool live = true);
        Note& note (R, const Str&, Col, float px = 12, Just = Just::centredLeft, int w = 0);
    };
    juce::StringArray list (const char* const* n, int count); template <int N> juce::StringArray list (const char* const (&n)[N]) { return list (n, N); }

    struct Page : juce::Component                                                            // one of the six
    {
        explicit Page (Host& x) : h (x) {} Host& h; std::vector<std::unique_ptr<Ctl>> parts; std::function<void (G&)> back;
        Panel& panel (R r, std::vector<Panel::Tab> t, std::function<void (Panel&, int)> b) { auto u = std::make_unique<Panel> (h, std::move (t), std::move (b)); auto& c = *u; c.setBounds (r.toNearestInt()); addAndMakeVisible (c); parts.push_back (std::move (u)); return c; }
        template <class C, class... A> C& add (R r, A&&... a) { auto u = std::make_unique<C> (h, std::forward<A> (a)...); auto& c = *u; c.setBounds (r.toNearestInt()); addAndMakeVisible (c); parts.push_back (std::move (u)); return c; }
        void make() { for (auto& c : parts) if (auto* q = dynamic_cast<Panel*> (c.get())) q->make(); repaint(); }
        virtual void tick() { for (auto& c : parts) if (c->isVisible()) c->tick(); }
        void paint (G& g) override { if (back) back (g); }
    };
    std::unique_ptr<Page> makeSpirits (Host&); std::unique_ptr<Page> makeTies (Host&); std::unique_ptr<Page> makeCrypt (Host&); std::unique_ptr<Page> makeForces (Host&); std::unique_ptr<Page> makeRites (Host&); std::unique_ptr<Page> makeGrimoire (Host&);

    // shared pieces: the three (or six) tabs at the foot, the mix pad, one modulator's picture
    Panel& footBar (Page&, R, int openTab, bool six);
    void drawSource (G&, R, Host&, int source, Col, bool live);                             // a small picture of a modulator's shape and where it is
    void drawPad (G&, R, Host&, bool names); void padMouse (Host&, const juce::MouseEvent&, int, R);
    struct TieCircle : Ctl                                                                  // spirits on a ring, ties between them; drag one spirit onto another to tie
    {
        TieCircle (Host&, bool big); bool big, amount = false, onlySel = false; int from = -1, hoverTie = -1, barTie = -1; float bar0 = 0; P2 at; int next = tExcite;
        P2 spot (int l) const; float ringR() const; float node() const { return big ? 21.0f : 13.0f; } juce::Path line (int t) const; P2 badge (int t) const; int tieAt (P2) const; int spiritAt (P2) const;
        void paint (G&) override; void tick() override { if (h.sounding || moving) repaint(); moving = h.sounding; } bool moving = false;
        void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent&) override; void mouseDoubleClick (const juce::MouseEvent&) override;
    };
    void tieList (Panel&, float top, float rowH);
    inline const char* const kTieName[kTieKinds] = { "Strike", "Excite", "Vocode", "FM", "Ring", "Duck" };
    int tieCount (Host&);
    void openEnginePicker (Host&, juce::Component& over, int layer);
    juce::AudioProcessorEditor* makeWindow (ConclaveProcessor&);
}
