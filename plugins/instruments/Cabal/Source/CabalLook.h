#pragma once
// Cabal: everything the pages are built from. Colour and font tokens, drawing helpers, and the controls: tabbed panel, dial, quiet value,
// slider, menu, segments, button, lamp, display, curve editor. Sizes are window pixels at 100 %. The window's one timer calls tick();
// a control repaints only when what it shows has changed. Every control is bound to one index of the control table (CabalParams.h).
#include "CabalProcessor.h"
#include "CabalColours.h"
#include "CabalLight.h"

namespace cnc::ui
{
    using G = juce::Graphics; using R = juce::Rectangle<float>; using P2 = juce::Point<float>; using Col = juce::Colour; using Str = juce::String; using Just = juce::Justification;

    // ---- tokens
    const Theme& T();                       // the page's theme
    const Theme& Scr();                     // what its displays draw with: dark in Dark, slate in Light
    void setLight (bool); bool savedLight(); void saveLight (bool);                         // one choice for every plugin that has a light skin (AudioSummoner/light-mode.txt)
    int savedOpen(); void saveOpen (int);                                                    // which modulator panel on SPIRITS stands open (0..2), -1 none; remembered for this computer
    inline float dimmed() { return &T() == &kDark ? 0.42f : 0.66f; }                       // the strength of a disabled control; on parchment it needs more to stay readable
    Col inkOn (Col fill);                                                                  // the text colour that reads on a filled button, tab or cell
    inline Col col (std::uint32_t rgb, float a = 1) { return Col ((juce::uint8) (rgb >> 16), (juce::uint8) (rgb >> 8), (juce::uint8) rgb, a); }
    inline Col slotCol (int l, float a = 1) { return col (l == kInput ? Scr().input : Scr().slot[l & 7], a); }         // inside displays
    inline Col slotPage (int l, float a = 1) { return col (l == kInput ? T().input : T().slot[l & 7], a); }          // on the page
    Col srcCol (int source, bool page = true);                                             // a modulator's family colour
    Str srcName (int source); Str srcShort (int source);
    juce::Font plex (float px, int weight = 0);                                            // 0 regular, 1 medium, 2 semibold; px = em size
    juce::Font mono (float px);                                                             // every number
    juce::Font serif (float px); juce::Font named (const Str&, float room, float px = 13);
    juce::Font fell (float px);                                                             // the Cabal name and the page titles, nothing else
    juce::Font fellItalic (float px);
    // ---- the Audio Summoner marks
    inline bool engraved = false;                       // the Workshop is up: its lettering is the engraved face throughout
    void gilt (G& g, R r, float cr, float inset, float arm, float alpha = 0.95f);      // gilt corners, a diamond at each turn
    void diamondRule (G& g, float x0, float x1, float y, float alpha = 0.8f);          // a fine line with a diamond on it
    void star4 (G& g, P2 c, float r, Col col_);
    void inkBlot (G& g, P2 c, float rad, Col k, int seed);      // a thrown blot of ink: a ragged round, a few long points and drops; the same for the same seed
    juce::Path cut (R r, float c);                        // a rectangle with its corners cut
    void hollowDiamond (G& g, P2 c, float r, Col k);
    void seal (G& g, P2 c, float rad);                                                  // Cabal's cover seal, as the website draws it

    // ---- drawing
    void text (G&, const Str&, R, const juce::Font&, Col, Just = Just::centredLeft);
    float wide (const Str&, const juce::Font&);                                            // how wide a word is drawn
    extern bool (*textHook) (G&, const Str&, R, const juce::Font&, Col, Just);             // tests only: takes over the drawing of words, to measure their contrast
    extern void (*textCheck) (const char* what, const Str&, float need, float have);       // tests only: every word measured against its room
    void snug (const Str&, const juce::Font&, float box);                                  // tells textCheck when a word comes nearer than 4 px to the edge of its box
    juce::Path tile (R, float c = 5);                                                       // a box with round corners
    void corners (G&, R, float c, Col);                                                    // rounds a display off: paints its corners in the colour around it
    float headLine (G&, R, const Str& name, const Str& live, Col = col (Scr().text));       // the one title line inside a display: its name left, its live value right; returns its foot
    void plate (G&, R, bool grid = true);                                                  // the dark inset of a display
    void halo (G&, P2, float r, Col, float strength);
    void meterRow (G&, R, float level, Col, int cells, Col off = col (Scr().line, 0.75f));                                    // little blocks, level 0..1
    void tieIcon (G&, int kind, R, Col);
    void curvePath (juce::Path&, const float* y, int n, R, float lo, float hi, bool start = true);
    template <int N> juce::Path pathOf (const Curve<N>& c, R r) { juce::Path p; for (int i = 0; i <= 160; ++i) { const float x = i / 160.0f, y = md::curveAt (c, x); const P2 q (r.getX() + x * r.getWidth(), r.getBottom() - y * r.getHeight()); if (i == 0) p.startNewSubPath (q); else p.lineTo (q); } return p; }
    void axisHz (G&, R, float lo, float hi);                                               // 100, 1k, 10k along the foot
    inline float hzX (float hz, float lo, float hi) { return std::log (juce::jmax (lo, hz) / lo) / std::log (hi / lo); }

    // the picture of an envelope set by dials: a width for each stage (longer times wider, not to scale), the engine's own bends
    struct EnvPic { EnvSet e; R r; std::array<float, 7> x {}; EnvPic (const EnvSet&, R); float y (float stage) const; P2 at (float stage) const; juce::Path path() const; P2 dot (const View::Cursor&) const; };
    constexpr float kCellStep = kFxBuild ? 139.5f : 157.0f, kCell = kCellStep - 8;         // the strip of layers on SPIRITS: eight, or nine with the Input
    struct Host;
    EnvSet envOf (Host&, int e, int layer);                                                // e 0 = the layer's amp, 1..3 = ENV 2..4

    // ---- values
    float normOf (const sk::ParamInfo&, float v); float valueOf (const sk::ParamInfo&, float n);
    Str show (float v, const char* unit, int decimals, bool sign);
    Str noteName (int note);
    bool readValue (const Str&, const char* unit, float& out);                             // "2k", "1.9 kHz", "-6", "1/8", "C3", "30L", "+7"

    //==========================================================================
    struct Ctl; struct Comet; struct Grain;      // CabalSparks.h
    struct Host                                                                            // one per window
    {
        explicit Host (CabalProcessor& q) : p (q) {}
        CabalProcessor& p; View v; bool sounding = false; float light = 1;
        int layer = 0, tie = 0, row = 0, page = 0; int focusFx = -1; Str status;
        // a change the player made: the sound is played once the engine has it (Window::tick), unless "Hear changes" is off. focusFx: the effect MAIN shows in place of the layer
        struct Loss { float roomShown = -1, lostTo = 0, shapeWas = 0; double roomAt = 0, shapeAt = 0; int shapeLost = -1; } loss;      // the timeline's loss flash, kept while pages are remade
        double auditionAt = 0; void audition() { auditionAt = nowMs(); } bool rebuild = false; juce::Component* root = nullptr; std::function<void (int)> goTo;
        int dragSrc = 0; P2 dragAt; int lastSrc = mLfo1;                                    // a modulator on its way to a control
        juce::Component::SafePointer<juce::Component> dragFrom, dragOver; int dragDest = -1, dragHeld = 0; bool dragMinus = false; int touched = -1;   // touched: the control used last
        void dragSource (juce::Component&, const juce::MouseEvent&, int source); bool dropSource (juce::Component&, const juce::MouseEvent&);   // drop: true when a drag was under way
        void learn (int c);                                                                 // MIDI learn: the next controller moved takes this control
        int learnt (int c) const { for (const auto& l : st().learn) if (l.dest == c) return l.cc; return -2; }   // -1 waiting, -2 none
        std::array<float, kNumControls> glide {}; std::array<int, kNumControls> glideAt {}; int beat = 0; bool slow = false; static constexpr int kFlown = 32; std::array<std::array<float, kFlown>, 4> flown {}; int flownAt = 0, flownMany = 0;      // the flight's four sources over the last second
          // dials glide to a value set by a preset
        double ignitedAt = -1.0e9;                                                              // seconds: when the last preset was loaded (CabalSparks.h)
        std::shared_ptr<Grain> grain;                                                          // the timeline's lanes, kept while the page is built again
        std::array<double, kTies> born {}; Tie cutTieWas; double cutAt = 0;                 // a new tie draws itself, a cut one fades
        static bool moves(); static double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }

        const State& st() const { return p.state(); }
        float get (int c) const { return p.value (c); }
        int geti (int c) const { return juce::roundToInt (p.value (c)); }
        bool on (int c) const { return p.value (c) > 0.5f; }
        float moved (int c) const;                                                          // the value with what the modulators add to it now
        template <class F> void edit (F&& f) { p.edit (std::forward<F> (f)); }
        void change (int c, float v) { p.change (c, v); }
        void remake() { rebuild = true; }                                                   // panels build themselves again at the next tick
        // a node: one of the eight layers, or in Cabal FX the Input (kInput) after them
        bool onInput = false; void lookInput() { onInput = true; remake(); }                // SPIRITS shows the Input in place of a layer
        static bool isInput (int l) { return l == kInput; } static Str num (int l) { return isInput (l) ? Str ("In") : Str (l + 1); }
        static Str named (int l, const Str& n) { return isInput (l) ? Str ("Input") : Str (l + 1) + " " + n; } Str nodeName (int l) const { return named (l, layerName (l)); }
        static int muteOf (int l)
        {
#if CABAL_FX
            if (isInput (l)) return pInMute;
#endif
            return layerP (l, lMute);
        }
        float level (int l) const { return isInput (l) ? v.inputLevel : v.layerLevel[(size_t) l]; }
        void look (int l, int t) { focusFx = -1; if (l != layer || t == tie) onInput = false; layer = l; tie = t; p.engine().show (l, t); remake(); }
        int engineOf (int l) const { return isInput (l) ? 0 : geti (layerS (l, sEngine)); }
        int mode (int l) const { const int e = engineOf (l); return e == eStrings || e == eBreath || e == eLegion ? geti (layerS (l, sOpt)) : 0; }
        Str layerName (int l) const { return isInput (l) ? Str ("Input") : names::engine[juce::jlimit (0, (int) eEmpty, engineOf (l))]; }
        bool connect (int source, int dest, float amount = 35);                            // a new matrix row; false when all 64 are used
        void setEngine (int l, int e);
        int newTie (int from, int to, int kind);                                           // with the kind's own start values; -1 when full
        void setTieKind (int t, int kind);
        void cutTie (int t);
        int rowsOf (int dest) const { int n = 0; for (const auto& r : st().row) n += r.used() && r.dest == dest; return n; }
        float rowDepth (int i) const { return get (pRows + i) * 0.01f * (md::scaled (st().row[(size_t) i]) ? get (pModAmount) * 0.01f : 1.0f); }      // -2..2: a row's amount as it works, Modulation amount included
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
        bool key = false; int ctl = -1;                                                     // ctl: the control this switch or list belongs to, for its right-click menu
        void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu() && ctl >= 0) ctlMenu (ctl, {}); }
        void ctlMenu (int c, std::function<void (juce::PopupMenu&)> more);                  // the same right-click menu everywhere
        virtual int dropAt (P2) const { return -1; }                                        // the control a modulator would move when dropped here
        virtual void heldOver() {}                                                          // a modulator has been held over this for half a second
        void typeIn (R area, const Str& now, std::function<Str (const Str&)> take);         // a field to type in; take returns what is wrong, or nothing
        std::unique_ptr<juce::TextEditor> box;
    };

    inline bool resting (const Str& v) { return v == "off" || v == "0 %" || v == "0%"; }      // a value that does nothing: written only under the mouse
    // a number: drag, wheel, arrows, type, double-click for the default, right-click for the rest
    struct ValueCtl : Ctl
    {
        ValueCtl (Host&, int control, const Str& label, Col colour, const DialInfo* d = nullptr);
        int c; Str label; Col colour; const DialInfo* di; bool plusSign = false; std::function<Str (float)> fmt; std::function<bool()> enabled; std::function<void()> wake; float dragPx = 300, lo = -1.0e9f, hi = 1.0e9f;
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
        virtual R valueArea() const { return getLocalBounds().toFloat(); } int dropAt (P2) const override { return alive() ? c : -1; }
        virtual bool clickTypes() const { return true; }                                     // a plain click on the value opens the field; not where the number stands in a dial (that is where it is grabbed)
        void type(); void menu(); void reset();
    protected:
        bool wasTouched = false; P2 lastAt; float from = 0, wasN = -1, wasL = 0, wheelSum = 0; int wasRows = 0, depthRow = -1, clicks = 0; bool dragging = false, moved = false;
    };
    struct Slim : ValueCtl { using ValueCtl::ValueCtl; void paint (G&) override; bool clickTypes() const override { return false; } };      // a macro in the strip: name left, value right, a thin line for how far it is up
    struct Knob : ValueCtl { using ValueCtl::ValueCtl; float rad = 22; bool side = false; std::shared_ptr<Comet> trail; void tick() override; bool inside() const { return ! side && rad >= 17; } P2 mid() const { return { side ? 9 + rad : (float) getWidth() * 0.5f, (inside() ? 13 : 8) + rad }; }      // inside: the number stands in the ring
        void paint (G&) override; R valueArea() const override; bool clickTypes() const override { return ! inside(); } };
    struct Quiet : ValueCtl { using ValueCtl::ValueCtl; bool last = false; void paint (G&) override; };
    struct Num : ValueCtl { using ValueCtl::ValueCtl; void paint (G&) override; };       // one line: caption left, value right
    struct Slider : ValueCtl { using ValueCtl::ValueCtl; bool number = false; void paint (G&) override; R valueArea() const override { return number ? getLocalBounds().toFloat().removeFromRight (46) : R(); } void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; };

    struct Button : Ctl
    {
        Button (Host& x, const Str& t, std::function<void()> f) : Ctl (x), label (t), go (std::move (f)) { setWantsKeyboardFocus (true); setTitle (t); }
        Str label; std::function<void()> go; std::function<bool()> on, enabled; Col fill = col (T().sel); float px = 12; bool dashed = false, flat = false, primary = false, onCard = false; std::function<void (G&, R, Col)> icon; int source = 0;   // source: a modulator that can be dragged from here
        void paint (G&) override; void tick() override; void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; bool keyPressed (const juce::KeyPress&) override;
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    private: bool was = false;
    };
    struct Lamp : Ctl
    {
        Lamp (Host& x, std::function<bool()> g, std::function<void (bool)> s, Col k) : Ctl (x), get (std::move (g)), set (std::move (s)), colour (k) { setWantsKeyboardFocus (true); }
        std::function<bool()> get; std::function<void (bool)> set; Col colour; bool was = false;
        void paint (G&) override; void tick() override { if (get() != was) { was = get(); repaint(); } } void mouseUp (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu() || ! getLocalBounds().contains (e.getPosition())) return; set (! get()); h.remake(); repaint(); } bool keyPressed (const juce::KeyPress& k) override { if (! k.isKeyCode (juce::KeyPress::returnKey)) return false; set (! get()); h.remake(); repaint(); return true; }
    };
    // one of a list: a box with an arrow, wheel and small step arrows
    // ---- one material for every surface, the family's (docs/design-system, SkRite2.h). Plate: a panel. Key: a button. Down: a key pushed in. Tray: fields, sliders, segments. Glass: the rim of a display.
    enum class Face { plate, key, down, tray, glass };
    // Buttons are flat and quiet: a plain fill with small corners; on, a wash of its colour and a 2 px line of it along the foot. Only the main action is filled with the accent.
    constexpr float kBtn = 2.0f;
    Col keyFill (bool hot, bool down = false); Col quietInk();
    void flatKey (G&, R, bool hot, bool down = false, float alpha = 1);                    // a button that is off; also the tray of a segmented selector
    void diamond (G&, P2 centre, float r, Col fill, Col edge);                             // the family's lamp and slider thumb
    void flatOn (G&, R, Col, bool hot, bool down = false);                                 // a button that is on
    void chosen (G&, R, Col);                                                              // the chosen segment or tab: the line alone
   Col litCol (Col fill, const juce::Component* in = nullptr); Col litInk (Col);      // the lit outline of what is chosen; fill `sel` means the accent
    // the toys' colours as accents (CabalColours.h): one made readable on the theme's panels; a layer's engine; a tab; and where a component stands
    Col tinted (std::uint32_t); Col engineAccent (const Host&, int layer); Col tabAccent (const Host&, int page); Col accentOf (const juce::Component&, const Host&);
    void face (G&, R, Face, float corner, Col body, Col around = {}, int rings = 0);
    Col inkEdge (float alpha = 1);                                                          // the ink every toy part is edged and shadowed with
    // A small curve as light, quieter than the main displays: the moving point leaves a trail along the line, and `flash` relights all of it.
    struct Glim
    {
        Light L; std::array<float, 160> heat {}; std::array<P2, 160> p {}; int n = 0; float flash = 0, was = -1; std::pair<Col, Tint> tint; std::uint64_t mark = 0;
        bool sways = false;                                                                 // sways: the point goes both ways along the line, so going back is not a new turn
        const Tint& of (Col c) { if (tint.first != c) tint = { c, Tint (c) }; return tint.second; }
        void take (const juce::Path&); void curve (Host&, G&, R whole, R r, Col, float base, float rest, const P2* at, int points, bool ends, const std::function<void (G&)>& still);
    };
    // a long list to type in: it narrows as you type, Return takes the first, the arrows move (CabalEditor.cpp)
    void openFinder (Host&, juce::Component& from, const Str& title, juce::StringArray items, int current, std::function<void (int)> take);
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
        juce::StringArray items; std::function<int()> get; std::function<void (int)> set; Col fill = col (T().sel); int was = -99, over = -1;
        void paint (G&) override; void tick() override { if (get() != was) { was = get(); repaint(); } }
        void mouseMove (const juce::MouseEvent& e) override { const int k = at (e.x); if (k != over) { over = k; repaint(); } } void mouseExit (const juce::MouseEvent& e) override { over = -1; Ctl::mouseExit (e); }
        void mouseUp (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu() && getLocalBounds().contains (e.getPosition())) { set (at (e.x)); h.remake(); repaint(); } }
        bool keyPressed (const juce::KeyPress&) override; int at (int x) const { int k = 0; while (k + 1 < items.size() && (float) x >= edge (k + 1)) ++k; return k; }
        void resized() override { edges.clear(); } float edge (int i) const; R cell (int i) const { return { edge (i), 0, edge (i + 1) - edge (i), (float) getHeight() }; } mutable std::vector<float> edges;   // equal cells, or by the length of the words when one would not fit
    };
    static constexpr int kHead = 21;                                                        // the height of a title line that can be clicked
    // a picture. live: drawn again at every tick while there is sound
    struct Display : Ctl
    {
        Display (Host& x, std::function<void (G&, R)> f, bool l = true) : Ctl (x), draw (std::move (f)), live (l) {}
        std::function<void (G&, R)> draw; bool live, grid = true, box = true, lit = false; std::function<void (const juce::MouseEvent&, int)> mouse; Str head; std::function<Str()> says; Col glow = juce::Colours::transparentBlack; Col saysCol = col (Scr().text); std::function<void()> onHead; bool inHead = false;   // head, says: its title line; onHead: a click on that line. int: 0 down, 1 drag, 2 up, 3 double, 4 move. lit: it draws its own plate, with light on it
        std::function<void (float)> wheel; std::function<bool()> liveWhen; bool wasSounding = true, wasLive = false;
        void paint (G& g) override { const auto r = getLocalBounds().toFloat(); if (box && ! lit) { g.fillAll (col (T().inset)); plate (g, r, grid); if (! glow.isTransparent()) { g.setGradientFill (juce::ColourGradient (glow.withAlpha (0.13f), r.getCentreX(), r.getCentreY(), glow.withAlpha (0.0f), r.getRight(), r.getBottom(), true)); g.fillRect (r); } } draw (g, r); if (head.isNotEmpty() || says) headLine (g, r, head, says ? says() : Str(), saysCol); if (box) corners (g, r, 5, col (T().panel)); }
        int turn = -1;                                    // 0 or 1: drawn 15 times a second, on even or odd ticks; -1: 30, or 15 while the window draws slowly
        void tick() override { setOpaque (box); if (h.sounding && (turn >= 0 || h.slow) && ((h.beat + turn) & 1)) return; const bool l = liveWhen && liveWhen(); if ((live && (h.sounding || wasSounding)) || l || wasLive) repaint(); wasSounding = h.sounding; wasLive = l; }
        void mouseDown (const juce::MouseEvent& e) override { inHead = onHead && e.y < kHead && ! e.mods.isPopupMenu(); if (mouse && ! inHead) { mouse (e, 0); repaint(); } } void mouseDrag (const juce::MouseEvent& e) override { if (mouse && ! inHead) { mouse (e, 1); repaint(); } }
        void mouseUp (const juce::MouseEvent& e) override { if (inHead) { if (e.getDistanceFromDragStart() < 4) onHead(); return; } if (mouse) { mouse (e, 2); repaint(); } } void mouseDoubleClick (const juce::MouseEvent& e) override { if (mouse && ! (onHead && e.y < kHead)) { mouse (e, 3); repaint(); } }
        void mouseMove (const juce::MouseEvent& e) override { if (mouse) mouse (e, 4); }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { if (wheel) { wheel (w.deltaY); repaint(); } }
    };
    // a drawn curve: double-click adds or removes a point, drag moves it, drag a line up or down to bend it. 70 % strength at rest.
    struct CurveBox : Ctl
    {
        using C = Curve<32>;
        CurveBox (Host& x, int most, std::function<C()> g, std::function<void (const C&)> s, Col k) : Ctl (x), cap (most), get (std::move (g)), set (std::move (s)), colour (k) { setOpaque (true); tip = "Double-click to add or remove a point, drag a line to bend it."; }
        int cap; std::function<C()> get; std::function<void (const C&)> set; Col colour; std::function<void (G&, R)> under, over; std::function<juce::Path (R)> path; std::function<int (R, P2*)> points; bool ends = false; Glim glim; bool centre = false, fill = true, live = true; std::function<bool()> drawn; std::function<C()> first; std::function<void()> clear; Str clearName = "Clear the curve"; int grab = -1, bendAt = -1; float bend0 = 0; std::function<bool (const juce::MouseEvent&, int)> handles;   // handles: drags on a curve that is still set by dials
        std::function<juce::Path (const C&, R)> shape;                                      // the line between the points, where the engine bends it its own way
        bool freeEnd = false;                                                               // the last point moves across too (an envelope whose length is its own)
        std::function<void (G&, R)> behind; std::function<float()> behindKey;               // what stands still behind the line, and a number that changes with it
        float top = 0; Str head; std::function<Str()> says, name; Col saysCol = col (Scr().text); std::function<void()> onHead; bool inHead = false; Str said;       // top: the room of its title line
        R area() const { return getLocalBounds().toFloat().withTrimmedTop (top).reduced (8, 8); }
        void paint (G&) override; void tick() override { if (says) if (const auto s = says(); s != said) { said = s; repaint(); } if (live && (h.sounding ? ! h.slow || (h.beat & 1) == 0 : wasLive || glim.L.busy())) repaint(); wasLive = h.sounding; } bool wasLive = false;
        void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent& e) override { if (inHead) { inHead = false; if (e.getDistanceFromDragStart() < 4) onHead(); return; } if (handles) handles (e, 2); grab = bendAt = -1; repaint(); } void mouseDoubleClick (const juce::MouseEvent&) override;
    };
    //==========================================================================
    // Traces as light, one hand for every page: a soft fill, the line, a paler core. Restrained: a curve at rest is about as bright as a word.
    int trace (P2* out, const float* y, int n, R, float lo, float hi);                      // values as points across r; returns n
    void glow (Light&, const P2*, int n, const Tint&, float base, float strength = 0.36f, float fill = 0.05f, float width = 1.6f);      // base: the height the fill goes to
    void spark (Light&, P2, const Tint&, float strength = 1);                                // a moving point
    std::uint64_t stir (std::uint64_t key, float v);                                        // a key that changes with v
    using KeyOf = std::function<std::uint64_t()>;
    // still: behind the light, drawn again when the key changes; strokes: this frame's light; words: on top
    Display& lightBox (Display&, KeyOf key, std::function<void (G&, R)> still, std::function<void (Light&, R)> strokes, std::function<void (G&, R)> words = {}, float trail = 0.3f, float after = 0.3f);

    void sliderTrack (G&, R, float n, float zero, Col, bool hot, float alpha = 1);      // the one slider: track, value, round thumb
    // the ring, its ticks, the value lit along it and its bright point; shared by every dial
    float dragStep (const juce::MouseEvent&, P2& last);                                    // pixels moved since the last event along the axis that moved most (up and right are more); Shift or Ctrl/Cmd: a tenth
    Str fitValue (const Str& v, float room, float& px);                                     // a dial's number, shortened (2.6k, 38%) before it gets smaller than 10 px
    void ringDial (G&, P2 middle, float rad, float n, float zero, Col, bool alive, bool hot, bool busy, bool inside, bool ticks);
    // a dial for a number that is not in the control table: a field of a matrix row, or of the flight
    struct Ring : Ctl
    {
        Ring (Host& x, const Str& n, std::function<float()> g, std::function<void (float)> s, float lo_, float hi_, const char* u, int d, float back) : Ctl (x), label (n), get (std::move (g)), set (std::move (s)), lo (lo_), hi (hi_), unit (u), dec (d), def (back) { setMouseCursor (juce::MouseCursor::UpDownResizeCursor); setTitle (n); setWantsKeyboardFocus (true); }
        Str label; std::function<float()> get; std::function<void (float)> set; float lo, hi; const char* unit; int dec; float def; bool log = false; std::function<Col()> colour; std::function<Str (float)> fmt; float rad = 22;
        float toN (float v) const { return log ? std::log (v / lo) / std::log (hi / lo) : (v - lo) / (hi - lo); } float toV (float n) const { return log ? lo * std::pow (hi / lo, n) : lo + n * (hi - lo); }
        Str shown() const { return fmt ? fmt (get()) : show (get(), unit, dec, lo < 0); } P2 mid() const { return { (float) getWidth() * 0.5f, 13 + rad }; } R valueArea() const { return R (2 * rad - 4, 16).withCentre (mid()); }
        void put (float v) { set (juce::jlimit (lo, hi, v)); h.status = label + ": " + shown(); repaint(); } void tick() override { const float v = get(); if (v != was) { was = v; repaint(); } }
        void paint (G&) override; void type(); void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseDoubleClick (const juce::MouseEvent&) override { put (def); } void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { put (toV (juce::jlimit (0.0f, 1.0f, toN (get()) + (w.deltaY > 0 ? 0.01f : -0.01f)))); } bool keyPressed (const juce::KeyPress&) override;
    private: float from = 0, was = -1.0e9f; int clicks = 0; bool dragging = false; P2 lastAt;
    };
    juce::StringArray wrapped (const Str&, const juce::Font&, float width);                  // broken between words into lines that fit
    template <int N> CurveBox::C widen (const Curve<N>& c) { CurveBox::C o; o.n = std::min (c.n, 32); for (int i = 0; i < o.n; ++i) o.p[(size_t) i] = c.p[(size_t) i]; return o; }
    template <int N> void narrow (const CurveBox::C& c, Curve<N>& o) { o.n = std::min (c.n, N); for (int i = 0; i < o.n; ++i) o.p[(size_t) i] = c.p[(size_t) i]; }

    struct Note : Ctl { Note (Host& x, const Str& s, float px, Col k, Just j = Just::centredLeft, int w = 0) : Ctl (x), t (s), f (plex (px, w)), k0 (k), just (j) { setInterceptsMouseClicks (false, false); } Str t; juce::Font f; Col k0; Just just; std::function<Str()> live;
        void paint (G& g) override { text (g, live ? live() : t, getLocalBounds().toFloat(), f, k0, just); } void tick() override { if (live) { const auto s = live(); if (s != t) { t = s; repaint(); } } } };

    //==========================================================================
    // A panel with cut corners and tabs. Its build function places the controls of the open tab; positions count from the panel's corner.
    struct Panel : Ctl
    {
        struct Tab { Str name; Col colour; int source = 0; std::function<bool()> used; Str brief {}; };      // brief: what the tab shows when its full name is not needed
        Panel (Host& x, std::vector<Tab> t, std::function<void (Panel&, int)> b) : Ctl (x), tabs (std::move (t)), build (std::move (b)) {}
        std::vector<Tab> tabs; std::function<void (Panel&, int)> build; int cur = 0; std::function<void (int)> onTab; std::function<std::vector<Tab>()> retab; float pad = 8, trayY = 5, trayH = 23, trayW = 0; bool bare = false, marks = false; Col frame = juce::Colours::transparentBlack; std::function<void()> flip;      // the tabs are segments in a tray; bare: no panel behind it
        std::vector<std::unique_ptr<Ctl>> kids; juce::OwnedArray<Ctl> heads;
        void make(); void open (int t); juce::Image ground; std::uint64_t groundKey = 0; void parentHierarchyChanged() override; juce::Image old; double oldAt = 0; int oldCur = 0; void paintOverChildren (G&) override; void grow (float at, float by); R tray() const; float foot() const { return tabs.size() > 1 ? trayY + trayH : 0; }   // grow: what lies below at moves down, what crosses it gets taller
        void paint (G&) override; void tick() override; R tabRect (int i) const;

        // building; x, y as in docs/cabal/COORDS.txt
        template <class C, class... A> C& add (R r, A&&... a) { auto u = std::make_unique<C> (h, std::forward<A> (a)...); auto& c = *u; c.setBounds (r.toNearestInt()); addAndMakeVisible (c); kids.push_back (std::move (u)); return c; }
        Knob& dial (int c, float cx, float cy, float r, const Str& label, Col k, const DialInfo* d = nullptr);
        Knob& sideDial (int c, float x, float cy, float r, float w, const Str& label, Col k);     // its words to the right of it
        void quiet (R, std::vector<std::pair<int, Str>>, Col);                               // a row of quiet values
        Menu& menu (R, int c, juce::StringArray items); Menu& menu (R, juce::StringArray, std::function<int()>, std::function<void (int)>);
        Seg& seg (R, int c, juce::StringArray items); Seg& seg (R, juce::StringArray, std::function<int()>, std::function<void (int)>);
        Button& button (R, const Str&, std::function<void()>); Button& toggle (R, const Str&, int c);
        Lamp& lamp (float cx, float cy, int c, Col); Lamp& lamp (float cx, float cy, std::function<bool()>, std::function<void (bool)>, Col);
        Display& display (R, std::function<void (G&, R)>, bool live = true);
        Note& note (R, const Str&, Col, float px = 12, Just = Just::centredLeft, int w = 0);
    };
    juce::StringArray list (const char* const* n, int count); template <int N> juce::StringArray list (const char* const (&n)[N]) { return list (n, N); }

    inline constexpr int kPopW = 560;                        // Ties, Crypt, Forces and Rites are small windows, about a third of the whole
    inline int popH (int page) { return page == 4 ? 560 : page == 2 ? 500 : 520; }
    struct PopFrame : Ctl      // the thin frame inside a small window; rule: an upright line that many from the left
    {
        PopFrame (Host& x, float r = 0) : Ctl (x), rule (r) { setInterceptsMouseClicks (false, false); } float rule;
        void paint (G& g) override { const auto r = getLocalBounds().toFloat().reduced (0.5f); g.setColour (col (T().line2)); g.drawRect (r, 1.0f); if (rule > 0) { g.setColour (col (T().line)); g.fillRect (R (rule, 8, 1, r.getHeight() - 16)); } }
    };
    struct PopTab : Ctl        // a small window's tabs: spaced words, the open one underlined
    {
        PopTab (Host& x, const Str& n, std::function<bool()> o, std::function<void()> f) : Ctl (x), name (n), open (std::move (o)), go (std::move (f)) { setWantsKeyboardFocus (true); setTitle (n); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        Str name; std::function<bool()> open; std::function<void()> go;
        void paint (G& g) override { const auto r = getLocalBounds().toFloat(); const bool o = open(); text (g, name, r.withTrimmedBottom (5), fell (15).withExtraKerningFactor (0.08f), col (o ? T().accent : hot ? T().text : T().muted), Just::centred); if (o) { g.setColour (col (T().accent)); g.fillRect (R (r.getCentreX() - 14, r.getBottom() - 4, 28, 2.0f)); } if (key && hasKeyboardFocus (false)) ring (g, r); }
        void mouseUp (const juce::MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition())) go(); }
        bool keyPressed (const juce::KeyPress& k) override { if (! k.isKeyCode (juce::KeyPress::returnKey)) return false; go(); return true; }
    };
    void popTabs (Panel&, float y, const juce::StringArray& names, int& cur);                // centred; choosing one rebuilds the window
    void popStrip (Panel&, float y);                                                         // the modulators, three short rows, to drag onto a dial
    Panel& popPart (Panel&, R, std::function<void (Panel&)>, float scale = 1);               // a bare panel inside another: R is its own size at x, y
    std::unique_ptr<Panel> makeSynthPanel (Host&); std::unique_ptr<Panel> makeFilterPanel (Host&); std::unique_ptr<Panel> makeModPanel (Host&, int which);      // PageSpirits.cpp, for pop-ups
    void cryptShow (int fx);                                                                 // the effect Crypt opens on

    struct Page : juce::Component                                                            // one of the seven
    {
        explicit Page (Host& x) : h (x) {} Host& h; std::vector<std::unique_ptr<Ctl>> parts; std::function<void (G&)> back;
        Panel& panel (R r, std::vector<Panel::Tab> t, std::function<void (Panel&, int)> b) { auto u = std::make_unique<Panel> (h, std::move (t), std::move (b)); auto& c = *u; c.setBounds (r.toNearestInt()); addAndMakeVisible (c); parts.push_back (std::move (u)); return c; }
        template <class C, class... A> C& add (R r, A&&... a) { auto u = std::make_unique<C> (h, std::forward<A> (a)...); auto& c = *u; c.setBounds (r.toNearestInt()); addAndMakeVisible (c); parts.push_back (std::move (u)); return c; }
        virtual void make() { for (auto& c : parts) if (auto* q = dynamic_cast<Panel*> (c.get())) q->make(); repaint(); }
        virtual void tick() { for (auto& c : parts) if (c->isVisible()) c->tick(); }
        void paint (G& g) override; void visibilityChanged() override { if (! isVisible()) for (auto& c : parts) if (auto* q = dynamic_cast<Panel*> (c.get())) q->ground = {}; }      // the hidden pages keep no pictures
    };
    std::unique_ptr<Page> makeSpirits (Host&); std::unique_ptr<Page> makeTies (Host&); std::unique_ptr<Page> makeCrypt (Host&); std::unique_ptr<Page> makeForces (Host&); std::unique_ptr<Page> makeRites (Host&); std::unique_ptr<Page> makeGrimoire (Host&);
    std::unique_ptr<Page> makeMain (Host&); int mainLayerAt (Page&, int x, int y);    // PageMain.cpp; the layer of the tile under a point, -1 none

#if CABAL_FX
    std::vector<Panel::Tab> inputTabs (Host&); void inputPanel (Panel&, int tab);           // the track's input on SPIRITS (PageInput.cpp)
#endif
    // shared pieces: the three (or six) tabs at the foot, the mix pad, one modulator's picture
    Panel& footBar (Page&, R, int openTab, bool six);
    void drawSource (G&, R, Host&, int source, Col, bool live);                             // a small picture of a modulator's shape and where it is
    void drawPad (G&, R, Host&, bool names); void padMouse (Host&, const juce::MouseEvent&, int, R);
    struct TieCircle : Ctl                                                                  // spirits on a ring, ties between them; drag one spirit onto another to tie
    {
        TieCircle (Host&, bool big); bool big, amount = false, onlySel = false; int from = -1, hoverTie = -1, barTie = -1; float bar0 = 0; P2 at; int next = tExcite;
        P2 spot (int l) const; float ringR() const { return big ? juce::jmin (197.0f, (float) getHeight() * 0.5f - 68) : juce::jmin ((float) getWidth() * 0.5f - 34, (centre().y - (float) kHead) - 34); } P2 centre() const { return { (float) getWidth() * 0.5f, big ? (float) getHeight() * 0.5f : ((float) getHeight() + (float) kHead) * 0.5f }; } float node() const { return big ? 21.0f : 14.0f; } juce::Path line (int t, float part = 1) const; int tieAt (P2) const; int spiritAt (P2) const;
        struct Bend { P2 a, c, b; P2 at (float u) const { const float v = 1 - u; return a * (v * v) + c * (2 * u * v) + b * (u * u); } }; Bend bend (int t) const; bool shown (int t) const;
        mutable std::array<P2, kTies> tag {}; mutable std::array<R, kTies> chip {}; void place() const; float disc() const { return big ? 12.0f : 8.5f; }   // the kind on a disc; the amount on a chip beside it
        int dropAt (P2 q) const override { const int t = tieAt (q); return t < 0 ? -1 : tieP (t, yAmount); }
        void still (G&) const; void paint (G&) override; void light (float beatMs); void tick() override; bool moving = false, lighting = false; Light L; Motes sparks; std::array<std::uint32_t, kTies> hits {}; std::array<float, kTies> flash {}, glow {}; std::array<Tint, kNodes> tint; std::shared_ptr<void> toys;
        void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent&) override; void mouseDoubleClick (const juce::MouseEvent&) override; bool keyPressed (const juce::KeyPress&) override;
    };
    void tieList (Panel&, float top, float rowH);
    void pickDest (Host&, juce::Component& by, std::function<void (int)>, bool any = false); // every control a row may move, in a menu by place; the last used one first
    void pickSource (Host&, juce::Component& by, const char* none, std::function<void (int)>);
    inline const char* const kTieName[kTieKinds] = { "Strike", "Excite", "Vocode", "FM", "Ring", "Duck" };
    int tieCount (Host&);
    void openEnginePicker (Host&, juce::Component& over, int layer);
    void pickAlgorithm (Host&, int layer, int algorithm);      // Flame: with operators 3 and 4 both at zero the algorithms sound alike, so they are raised
    void chooseSound (Host&, int layer); void soundMenu (Host&, int layer, int slice = -1); // the file picker; the menu of a layer that plays a sound
    juce::AudioProcessorEditor* makeWindow (CabalProcessor&);
#if CABAL_BENCH
    juce::AudioProcessorEditor* makeBenchWindow (CabalProcessor&);      // CabalBench.cpp
    juce::LookAndFeel& benchSkin();                                     // CabalEditor.cpp
    std::unique_ptr<Panel> makeEffectPanel (Host&);                     // PageCrypt.cpp, the effect cryptShow() chose
#endif
}
