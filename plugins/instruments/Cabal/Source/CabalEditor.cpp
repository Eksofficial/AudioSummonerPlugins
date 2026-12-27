#include "CabalEditor.h"
#include "ImpactView.h"
#include "Brand.h"
#include "CabalPresets.h"
#include "CabalPrefs.h"
#include "CabalSparks.h"

namespace cnc::ui
{
    struct Skin : juce::LookAndFeel_V4
    {
        Skin() { dress(); }
        void dress()
        {
            using P = juce::PopupMenu; using E = juce::TextEditor; setColour (P::backgroundColourId, col (T().tabClosed)); setColour (P::textColourId, col (T().text)); setColour (P::headerTextColourId, col (T().muted)); setColour (P::highlightedBackgroundColourId, col (T().sel, 0.35f)); setColour (P::highlightedTextColourId, col (T().text));
            setColour (E::backgroundColourId, col (T().inset)); setColour (E::textColourId, col (Scr().text)); setColour (E::highlightColourId, col (Scr().trace, 0.4f)); setColour (E::highlightedTextColourId, col (Scr().text)); setColour (E::outlineColourId, col (T().line2)); setColour (E::focusedOutlineColourId, col (T().accent)); setColour (juce::CaretComponent::caretColourId, col (Scr().value));
        }
        juce::Font getPopupMenuFont() override { return plex (12.5f, 1); }
        void drawPopupMenuBackground (G& g, int w, int hh) override { g.fillAll (col (T().tabClosed)); g.setColour (col (T().panelLine)); g.drawRect (0, 0, w, hh); }
        int getPopupMenuBorderSize() override { return 3; }
    };
    static Skin& skin() { static Skin s; return s; }
    static void wear (bool light) { setLight (light); skin().dress(); }

    static const char* const kPageName[kPages] = { "Mods & Ties", "Ties", "Crypt", "Forces", "Rites", "Grimoire", "Main" };
    static const char* const kPageSub[kPages] = { "modulators, ties and mix pad", "routing", "effects", "modulation", "sequence", "presets", "the whole sound on one screen" };
    static const float kPageX[kPages] = { 532, 0, 0, 0, 0, 680, 458 }, kPageW[kPages] = { 144, 45, 58, 70, 56, 124, 70 };
    static const int kPageOrder[3] = { kMain, 0, 5 };                                              // the tabs, left to right; the other pages open as pop-ups
    static bool isPop (int i) { return i >= 1 && i <= 4; }

    struct PageKey : Ctl
    {
        PageKey (Host& x, int n, std::function<void()> f) : Ctl (x), i (n), go (std::move (f)) { setWantsKeyboardFocus (true); setTitle (kPageName[n]); tip = Str (kPageName[n]) + ": " + kPageSub[n] + "."; } int i; std::function<void()> go; bool was = false; Col worn;
        bool used() const { if (i == 2) { for (int f = 0; f < kFx; ++f) if (h.on (fxOn (f))) return ! h.st().fxBypass; return false; } return i == 4 && (h.st().gesture.on || h.st().flight.on || h.on (glob (uArpOn)) || h.on (glob (uStepOn))); }
        void tick() override { const Col own = tabAccent (h, i); if (used() != was || own != worn) { was = used(); worn = own; repaint(); } }
        void paint (G& g) override
        {
            const auto r = getLocalBounds().toFloat(); const bool o = h.page == i; if (o || hot) { g.setColour (col (o ? T().accent : T().line2)); g.fillRect (R (r.getCentreX() - 14, r.getBottom() - 2, 28, 2)); } if (key) ring (g, r, kBtn); const Str s = Str (kPageName[i]).toUpperCase(); const auto f = fell (17).withExtraKerningFactor (0.1f); snug (s, f, r.getWidth()); text (g, s, r.expanded (4, 0).translated (0, -1.0f), f, o ? col (T().accent) : hot ? col (T().text) : quietInk(), Just::centred);
            if (was) { g.setColour (tabAccent (h, i)); g.fillEllipse (R (5, 5).withCentre ({ r.getRight() - 4, r.getY() + 3.5f })); }
        }
        void mouseUp (const juce::MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition()) && ! e.mods.isPopupMenu()) go(); } void heldOver() override { go(); } bool keyPressed (const juce::KeyPress& k) override { if (! k.isKeyCode (juce::KeyPress::returnKey)) return false; go(); return true; }
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override { return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::radioButton, juce::AccessibilityActions().addAction (juce::AccessibilityActionType::press, [this] { go(); })); }
    };
    struct PresetField : Ctl
    {
        PresetField (Host& x) : Ctl (x) { setWantsKeyboardFocus (true); setTitle ("Preset"); tip = "Click the name to browse and search, the arrows to step, the star to keep a favourite."; }
        Str key_() const { const int i = h.p.getPresetIndex(); return i >= 0 && i < h.p.numPresets() ? (h.p.isUserPreset (i) ? "user:" : "") + h.p.listName (i) : Str(); }
        Str was; Str name() const { const int i = h.p.getPresetIndex(); return i >= 0 && i < h.p.numPresets() ? h.p.presetName (i) : Str ("No preset"); }
        void tick() override { const Str n = name() + (h.p.presetIsEdited() ? "*" : "") + (prefs::isFavourite (key_()) ? "+" : ""); if (n != was) { was = n; repaint(); } }
        void paint (G& g) override
        {
            const auto r = getLocalBounds().toFloat(); const R body = r.reduced (1.5f); const Col ink = col (T().text);
            flatKey (g, body, hot); if (key) ring (g, r, kBtn);
            auto arrow = [&] (float x, float d) { juce::Path a; const float y = r.getCentreY(); a.startNewSubPath (x - 2.4f * d, y - 4.5f); a.lineTo (x + 2.4f * d, y); a.lineTo (x - 2.4f * d, y + 4.5f); g.setColour (col (hot ? T().text : T().muted)); g.strokePath (a, juce::PathStrokeType (1.7f)); };
            arrow (17, -1); arrow (r.getRight() - 17, 1);
            { juce::Path star; star.addStar ({ 41, r.getCentreY() }, 5, 4.0f, 9.0f); if (prefs::isFavourite (key_())) { g.setColour (col (T().accent)); g.fillPath (star); } else { g.setColour (col (T().muted, 0.8f)); g.strokePath (star, juce::PathStrokeType (1.2f)); } }
            const int i = h.p.getPresetIndex(); text (g, name(), R (56, 3, r.getWidth() - 96, 17), named (name(), r.getWidth() - 96, 16.0f), ink, Just::centred);
            const int type = h.p.isComposed() ? -1 : h.p.presetType (i);
            Str sub = h.p.isComposed() ? "Composed, not saved" : h.p.isUserPreset (i) ? "Yours" : "Factory"; if (type >= 0 && type < juce::numElementsInArray (factory::kKind)) sub = Str (factory::kKind[type]) + ", " + sub.toLowerCase();
            if (h.p.presetIsEdited()) sub << ", changed"; text (g, sub, R (56, 19, r.getWidth() - 96, 12), plex (10.5f), col (T().muted), Just::centred);
        }
        void step (int d) { const int n = h.p.numPresets(); if (n > 0) { h.p.applyPreset (((h.p.getPresetIndex() + d) % n + n) % n); h.audition(); h.remake(); } }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu() || ! getLocalBounds().contains (e.getPosition())) return; if (e.x > getWidth() - 32) { step (1); return; } if (e.x < 30) { step (-1); return; }
            if (e.x < 54) { if (const Str k = key_(); k.isNotEmpty()) { prefs::toggleFavourite (k); h.status = prefs::isFavourite (k) ? "Kept with your favourites." : "No longer a favourite."; repaint(); } return; }
            openBrowser (h);
        }
        bool keyPressed (const juce::KeyPress& k) override { if (k.isKeyCode (juce::KeyPress::rightKey)) { step (1); return true; } if (k.isKeyCode (juce::KeyPress::leftKey)) { step (-1); return true; } return false; }
    };

    // the frame behind a page that stands as a pop-up. Nothing is dimmed and only the frame takes the mouse, so the page under it stays in use;
    // dragging the title moves it, and it comes back where it was left.
    struct PopShade : juce::Component
    {
        PopShade (std::function<void()> f) : close (std::move (f)) { setTitle ("Pop-up"); }
        std::function<void()> close; std::function<void (juce::Point<int>)> dragged; R frame; Str name, sub; juce::Point<int> was; bool moving = false;
        R cross() const { return { frame.getRight() - 36, frame.getY() + 6, 26, 24 }; }
        R strip() const { return frame.withHeight (36); }
        bool hitTest (int x, int y) override { return frame.contains ((float) x, (float) y); }
        void paint (G& g) override
        {
            for (int k = 6; k > 0; --k) { g.setColour (juce::Colours::black.withAlpha (0.055f)); g.fillRoundedRectangle (frame.expanded ((float) k * 2).translated (0, 4), 14 + (float) k * 2); }
            g.setColour (col (T().panel).darker (0.04f)); g.fillRoundedRectangle (frame, 14); g.setColour (col (T().accent, 0.8f)); g.drawRoundedRectangle (frame, 14, 1.3f);
            const float w = wide (name, fell (20)); text (g, name, R (frame.getX() + 18, frame.getY() + 6, w + 6, 24), fell (20), col (T().text)); text (g, sub, R (frame.getX() + w + 34, frame.getY() + 7, 300, 24), plex (12), col (T().muted));
            g.setColour (col (T().line2)); for (int i = 0; i < 2; ++i) for (int k = 0; k < 6; ++k) g.fillEllipse (frame.getCentreX() - 15 + (float) k * 6, frame.getY() + 13 + (float) i * 6, 2, 2);
            const auto c = cross(); g.drawRoundedRectangle (c, 6, 1); const P2 m = c.getCentre(); g.setColour (col (T().text2)); g.drawLine (m.x - 5, m.y - 5, m.x + 5, m.y + 5, 1.5f); g.drawLine (m.x - 5, m.y + 5, m.x + 5, m.y - 5, 1.5f);
        }
        void mouseMove (const juce::MouseEvent& e) override { setMouseCursor (cross().contains (e.position) ? juce::MouseCursor::PointingHandCursor : strip().contains (e.position) ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor); }
        void mouseDown (const juce::MouseEvent& e) override { moving = strip().contains (e.position) && ! cross().contains (e.position); was = {}; }
        void mouseDrag (const juce::MouseEvent& e) override { if (! moving || ! dragged) return; const auto d = e.getScreenPosition() - e.getMouseDownScreenPosition(); const float scale = juce::Component::getApproximateScaleFactorForComponent (this); const juce::Point<int> now (juce::roundToInt ((float) d.x / scale), juce::roundToInt ((float) d.y / scale)); dragged (now - was); was = now; }
        void mouseUp (const juce::MouseEvent& e) override { moving = false; if (cross().contains (e.position) && e.getDistanceFromDragStart() < 6) close(); }
    };
    struct UndoKey : Ctl      // on the bottom line: what Undo would take back, by name
    {
        UndoKey (Host& x, std::function<void()> f) : Ctl (x), go (std::move (f)) { setTitle ("Undo"); tip = "Take the last step back."; setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        std::function<void()> go; Str was;
        void tick() override { const Str n = h.p.canUndo() ? h.p.undoName() : Str(); if (n != was) { was = n; repaint(); } }
        void paint (G& g) override { if (was.isEmpty()) return; const auto r = getLocalBounds().toFloat().reduced (0.5f); flatKey (g, r, hot); text (g, "Undo: " + was, r.reduced (8, 0), plex (11), col (T().text2), Just::centred); }
        void mouseUp (const juce::MouseEvent& e) override { if (was.isNotEmpty() && getLocalBounds().contains (e.getPosition())) go(); }
    };
    struct TakeDrag : Ctl      // on the bottom line: the last thing played, as MIDI, to drag into the DAW
    {
        TakeDrag (Host& x) : Ctl (x) { setTitle ("Drag last take"); tip = "Drag this into your DAW: the last thing you played, as a MIDI file, from Capture."; setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
        bool sent = false;
        void paint (G& g) override { const auto r = getLocalBounds().toFloat().reduced (0.5f); flatKey (g, r, hot); g.setColour (col (T().muted)); for (int i = 0; i < 2; ++i) for (int k = 0; k < 3; ++k) g.fillEllipse (R (2, 2).withCentre ({ 10.0f + 4.0f * (float) i, r.getCentreY() - 4 + 4.0f * (float) k })); text (g, "Drag last take", r.withTrimmedLeft (20), plex (11), col (T().text2), Just::centred); }
        void mouseDown (const juce::MouseEvent&) override { sent = false; }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (sent || e.getDistanceFromDragStart() < 5) return; sent = true; const auto items = h.p.capture.read(); const double sr = h.p.capture.rate(); const auto takes = Capture::takes (items, sr);
            if (takes.empty()) { h.status = "Play something first: Capture is empty."; return; }
            auto host = h.p.heard().host; auto& w = h.p.shop(); const auto f = writeMidi (Capture::score (items, takes.back().from, takes.back().to, sr, host), h.p.tempo(), w.format.place(), w.name() + " take");
            if (f == juce::File()) { h.status = "The file could not be written."; return; } juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
        }
        void mouseUp (const juce::MouseEvent& e) override { if (! sent && getLocalBounds().contains (e.getPosition())) openCapture (h); }
    };
    struct Finder : juce::Component, juce::TextEditor::Listener, juce::ListBoxModel
    {
        Finder (Host& x, const Str& title_, juce::StringArray i, int cur, std::function<void (int)> f) : h (x), title (title_), items (std::move (i)), current (cur), take (std::move (f))
        {
            addAndMakeVisible (field); field.addListener (this); field.setTextToShowWhenEmpty ("Type to search", col (T().muted)); field.setFont (plex (13)); field.setTitle ("Search");
            field.setColour (juce::TextEditor::backgroundColourId, col (T().inset)); field.setColour (juce::TextEditor::textColourId, col (T().text)); field.setColour (juce::TextEditor::outlineColourId, col (T().line2)); field.setColour (juce::TextEditor::focusedOutlineColourId, col (T().accent));
            list.setModel (this); list.setRowHeight (22); list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack); addAndMakeVisible (list); filter();
            list.selectRow (juce::jmax (0, shown.indexOf (current)));
        }
        Host& h; Str title; juce::StringArray items; int current; std::function<void (int)> take; juce::TextEditor field; juce::ListBox list; juce::Array<int> shown; R box;
        void filter()
        {
            const Str q = field.getText().trim(); shown.clear(); for (int i = 0; i < items.size(); ++i) if (q.isEmpty() || items[i].containsIgnoreCase (q)) shown.add (i);
            list.updateContent(); if (q.isNotEmpty()) list.selectRow (0); list.repaint();
        }
        int getNumRows() override { return shown.size(); }
        void paintListBoxItem (int row, G& g, int w, int hh, bool sel) override
        {
            if (row < 0 || row >= shown.size()) return; const int i = shown[row]; if (sel) { g.setColour (col (T().accent, 0.28f)); g.fillRoundedRectangle (R (0, 1, (float) w - 2, (float) hh - 2), 5); }
            if (i == current) { g.setColour (col (T().accent)); g.fillEllipse (R (5, 5).withCentre ({ 8, (float) hh * 0.5f })); }
            text (g, items[i], R (18, 0, (float) w - 22, (float) hh), plex (12.5f), col (T().text));
        }
        void pick (int row) { if (row < 0 || row >= shown.size()) return; const int i = shown[row]; auto f = take; closeSheet (h); juce::MessageManager::callAsync ([f, i] { f (i); }); }
        void listBoxItemClicked (int row, const juce::MouseEvent&) override { pick (row); }
        void returnKeyPressed (int row) override { pick (row); }
        void textEditorTextChanged (juce::TextEditor&) override { filter(); }
        void textEditorReturnKeyPressed (juce::TextEditor&) override { pick (juce::jmax (0, list.getSelectedRow())); }
        void textEditorEscapeKeyPressed (juce::TextEditor&) override { closeSheet (h); }
        bool keyPressed (const juce::KeyPress& k) override
        {
            if (k.isKeyCode (juce::KeyPress::escapeKey)) { closeSheet (h); return true; }
            if (k.isKeyCode (juce::KeyPress::upKey) || k.isKeyCode (juce::KeyPress::downKey)) { list.selectRow (juce::jlimit (0, juce::jmax (0, shown.size() - 1), list.getSelectedRow() + (k.isKeyCode (juce::KeyPress::upKey) ? -1 : 1))); return true; }
            return false;
        }
        void place (juce::Component& from)
        {
            const auto at = getLocalArea (&from, from.getLocalBounds()); const int w = juce::jmax (250, at.getWidth()), hh = juce::jlimit (130, 420, 62 + 22 * items.size());
            const int x = juce::jlimit (8, getWidth() - w - 8, at.getX()), y = at.getBottom() + 4 + hh <= getHeight() - 8 ? at.getBottom() + 4 : juce::jmax (8, at.getY() - 4 - hh);
            box = R ((float) x, (float) y, (float) w, (float) hh); field.setBounds (x + 10, y + 28, w - 20, 24); list.setBounds (x + 8, y + 58, w - 16, hh - 64);
        }
        void paint (G& g) override
        {
            for (int k = 5; k > 0; --k) { g.setColour (juce::Colours::black.withAlpha (0.06f)); g.fillRoundedRectangle (box.expanded ((float) k * 2), 12 + (float) k * 2); }
            g.setColour (col (T().panel)); g.fillRoundedRectangle (box, 12); g.setColour (col (T().accent, 0.8f)); g.drawRoundedRectangle (box, 12, 1.2f); text (g, title, box.withHeight (24).translated (0, 3).reduced (14, 0), fell (16), col (T().text));
        }
        void mouseDown (const juce::MouseEvent& e) override { if (! box.contains (e.position)) closeSheet (h); }
        void parentHierarchyChanged() override { if (isShowing()) field.grabKeyboardFocus(); }
    };
    void openFinder (Host& h, juce::Component& from, const Str& title, juce::StringArray items, int current, std::function<void (int)> take)
    {
        auto* w = dynamic_cast<Window*> (h.root); if (w == nullptr) return;
        auto u = std::make_unique<Finder> (h, title, std::move (items), current, std::move (take)); u->setBounds (w->getLocalBounds()); auto* f = u.get(); w->picker = std::move (u); w->addAndMakeVisible (*f); f->place (from); f->field.grabKeyboardFocus();
    }
    static void gear (G& g, R r, Col c)
    {
        const auto m = r.getCentre(); juce::Path p; for (int i = 0; i < 16; ++i) { const float a = 6.2831853f * (float) i / 16, q = (i & 1) ? 5.6f : 7.6f; const P2 v (m.x + q * std::sin (a), m.y - q * std::cos (a)); if (i == 0) p.startNewSubPath (v); else p.lineTo (v); } p.closeSubPath(); p.addEllipse (R (4.4f, 4.4f).withCentre (m)); p.setUsingNonZeroWinding (false); g.setColour (c); g.fillPath (p);
    }
    Window::Window (CabalProcessor& p) : h (p), worn (&T())
    {
        setOpaque (true); setSize (kW, heightFor (p)); setLookAndFeel (&skin()); h.root = this; h.goTo = [this] (int i) { go (i); }; h.v = {}; p.copyView (h.v);
        h.page = kMain; page = { makeSpirits (h), makeTies (h), makeCrypt (h), makeForces (h), makeRites (h), makeGrimoire (h), makeMain (h) }; for (auto& q : page) { q->setInterceptsMouseClicks (false, true); addChildComponent (*q); } shade = std::make_unique<PopShade> ([this] { go (base); }); addChildComponent (*shade);
        static_cast<PopShade*> (shade.get())->dragged = [this] (juce::Point<int> by) { h.p.desk.popX += by.x; h.p.desk.popY += by.y; place(); repaint(); };
        popTools = std::make_unique<Page> (h); popTools->setInterceptsMouseClicks (false, true); addChildComponent (*popTools);      // the effects' own on lamp and Mix, in their pop-up's header
        { auto& on = popTools->add<Button> (R (0, 5, 44, 22), "On", [this] { h.edit ([] (State& s) { s.fxBypass = ! s.fxBypass; }); h.remake(); }); on.on = [this] { return ! h.st().fxBypass; }; on.tip = "The whole effect chain in or out."; on.px = 11.5f;
          auto& mix = popTools->add<Knob> (R (96, 0, 32, 30), pFxMix, "", col (T().value)); mix.rad = 9; mix.tip = "How much of the effects is heard."; popTools->add<Note> (R (52, 6, 40, 20), "Mix", 11.5f, col (T().muted), Just::centredRight, 0); }
        place();
        head = std::make_unique<Page> (h); head->setBounds (0, 0, kW, getHeight()); head->setInterceptsMouseClicks (false, true); addAndMakeVisible (*head); auto& t = *head;
        for (int i : kPageOrder) t.add<PageKey> (R (kPageX[i], 16, kPageW[i], 32), i, [this, i] { go (i); });
        t.add<PresetField> (R (217, 13, 224, 39));
        auto& pl = t.add<Button> (R (997, 17, 70, 30), "Play", [this] { if (! h.p.gestureReady()) { h.status = "The gesture engine is still being built."; return; } const bool stop = h.p.gestureRunning() || h.p.desk.loop || h.p.desk.autoFire; if (stop) { h.p.desk.loop = h.p.desk.autoFire = false; h.p.playGesture (false); } else h.p.playGesture (true); });
        pl.primary = true; pl.enabled = [this] { return h.p.gestureReady(); }; pl.on = [this] { return h.p.gestureRunning(); }; pl.tip = "Play the sound (and the gesture drawn on Rites). Click again to stop.";
        pl.icon = [this] (G& g, R r, Col k) { const bool run = h.p.gestureRunning(); const auto f = fell (16.5f); const Str w = run ? "Stop" : "Play"; const float wd = wide (w, f), x = r.getCentreX() - (wd + 17) * 0.5f, y = r.getCentreY(); g.setColour (k); if (run) g.fillRect (R (x, y - 5, 10, 10)); else { juce::Path q; q.addTriangle (x, y - 6.5f, x, y + 6.5f, x + 11, y); g.fillPath (q); } ui::text (g, w, R (x + 17, r.getY(), wd + 4, r.getHeight()), f, k); };
        auto& an = t.add<Knob> (R (1078, 6, 34, 44), glob (uWeight), "", col (T().value)); an.rad = 14; an.tip = "OTT: three-band compression on the whole sound. Lifts the quiet detail and presses the peaks; 0 is off.";
        auto& k = t.add<Knob> (R (1117, 6, 34, 44), pMain, "", col (T().value)); k.rad = 14; k.tip = "Main level.";
        auto& mn = t.add<Button> (R (1234, 17, 30, 30), "Menu", [this] { menu(); }); mn.icon = [] (G& g, R r, Col c) { gear (g, r, c); }; mn.tip = "Window size, render, capture, surround and more.";
        if (! kFxBuild) { auto& back = t.add<Button> (R (868, 17, 112, 30), "< Instruments", [this] { h.p.impact().setOn (true); }); back.tip = "Back to the instruments, the front of Cabal."; }
        undoKey = &t.add<UndoKey> (R (590, 800, 190, 18), [this] { step (true); }); takeDrag = &t.add<TakeDrag> (R (788, 800, 130, 18));
        place();
        for (auto& c : t.parts) c->tick(); page[(size_t) h.page]->setVisible (true); for (auto& q : page) q->make(); h.p.engine().show (0, 0); startTimerHz (30);
    }
    int Window::heightFor (const CabalProcessor& p) { return kH + (p.desk.tall ? kTaller : 0); }
    // the pages but Main were laid out from 48 to 798: they stand under the tab row, a little smaller unless the window is tall
    void Window::place()
    {
        const int H = getHeight(); const float s = juce::jmin (1.0f, (float) (H - 22 - 66) / 752.0f);
        if (auto& q = page[kMain]) q->setBounds (0, 0, kW, H);
        for (int i = 0; i < kPages; ++i) if (auto& q = page[(size_t) i]; q != nullptr && i != kMain && ! isPop (i)) { q->setBounds (0, 0, kW, kH); q->setTransform (juce::AffineTransform::translation (-(float) kW / 2, -48).scaled (s).translated ((float) kW / 2, 66.0f + (i == 0 ? juce::jmax (0.0f, ((float) (H - 22 - 66) - 752.0f * s) * 0.5f) : 0.0f))); if (i == 5) q->setBounds (0, 0, kW, kH + juce::jmax (0, H - kH - 18)); }      // the Taller window: Spirits stands in the middle, Grimoire fills it
        // the small windows open in the middle; the player's own place is kept from there, the title always in reach
        auto& d = h.p.desk; R frame; const float cx = ((float) kW - kPopW - 14) * 0.5f, cy = 110;
        const float ox = juce::jlimit (60.0f - cx - kPopW, (float) kW - 60 - cx, (float) d.popX), oy = juce::jlimit (8 - cy, (float) H - 90 - cy, (float) d.popY);
        d.popX = juce::roundToInt (ox); d.popY = juce::roundToInt (oy);
        for (int i = 1; i <= 4; ++i) if (auto& q = page[(size_t) i]) { q->setBounds (0, 0, kPopW, popH (i) + 50); q->setTransform (juce::AffineTransform::translation (cx + 7 + ox, cy - 20 + oy)); if (h.page == i) frame = R (cx + ox, cy + oy, kPopW + 14, popH (i) + 36); }
        if (auto* z = static_cast<PopShade*> (shade.get())) { z->setBounds (0, 0, kW, H); z->frame = frame; z->repaint(); }
        if (popTools) popTools->setBounds (juce::roundToInt (frame.getRight()) - 176, juce::roundToInt (frame.getY()) + 3, 132, 32);
        if (head) head->setBounds (0, 0, kW, H);
        if (undoKey) undoKey->setTopLeftPosition (590, H - 20); if (takeDrag) takeDrag->setTopLeftPosition (788, H - 20);
    }
    void Window::setTall (bool tall)
    {
        h.p.desk.tall = tall; picker.reset(); setSize (kW, heightFor (h.p)); place(); page[kMain]->make(); page[5]->make(); h.rebuild = true; if (auto* e = findParentComponentOfClass<Editor>()) e->fit(); repaint();
    }
    void Window::menu()
    {
        juce::PopupMenu m;
        for (int i : { 1, 2, 3, 4 }) m.addItem (Str (kPageName[i]) + ": " + kPageSub[i] + "...", [this, i] { go (i); }); m.addSeparator();
        m.addItem ("Save the sound...", [this] { go (5); if (auto* q = dynamic_cast<Panel*> (page[5]->parts[2].get())) q->open (5); h.status = "Give the sound a name and save it."; });
        m.addItem ("Capture: the last ten minutes", [this] { openCapture (h); }); m.addItem ("Render to a file", [this] { openRender (h); }); m.addItem ("Surround: the room", [this] { openSurround (h); });
        m.addItem ("Variations of this sound", [this] { go (5); if (auto* q = dynamic_cast<Panel*> (page[5]->parts[1].get())) q->open (3); }); m.addSeparator();
        if (! kFxBuild) m.addItem ("Instruments", [this] { h.p.impact().setOn (true); });
        m.addItem ("Settings...", [this] { settings(); }); m.addItem ("Help", [this] { help(); });
        m.showMenuAsync (juce::PopupMenu::Options().withParentComponent (this).withTargetScreenArea (localAreaToGlobal (juce::Rectangle<int> (1207, 44, 30, 2))));
    }
    void Window::settings()      // what is set once in a while, with its state in sight
    {
        juce::Component::SafePointer<Window> w (this);
        sheet (h, R (700, 56, 560, 356), { { "Settings", col (T().accent) } }, [w] (Panel& p, int)
        {
            if (w == nullptr) return; Host& H = p.h; sheetHead (p, "Settings", "The window, and the floor of this sound."); const Col m = col (T().muted);
            auto row = [&p, m] (float y, const char* n) { p.note (R (16, y, 130, 22), n, m, 11.5f, Just::centredLeft, 1); };
            auto onOff = [&p] (float y, std::function<bool()> get, std::function<void (bool)> set) { p.seg (R (150, y, 130, 22), { "Off", "On" }, [get] { return get() ? 1 : 0; }, [set] (int v) { set (v != 0); }); };
            row (44, "A and B"); p.seg (R (150, 44, 130, 22), { "A", "B" }, [&H] { return H.p.side(); }, [&H] (int v) { if (v != H.p.side()) { H.p.switchSide(); H.status = v == 0 ? "This is A." : "This is B."; H.remake(); } });
            p.button (R (288, 44, 130, 22), "Copy to the other", [&H] { H.p.copySide(); });
            row (74, "Loop"); onOff (74, [&H] { return H.p.desk.loop; }, [&H] (bool o) { H.p.desk.loop = o; if (o) H.p.desk.autoFire = false; });
            row (104, "Hear changes"); onOff (104, [] { return prefs::hearChanges(); }, [] (bool o) { prefs::setHearChanges (o); });
            row (134, "Taller window"); onOff (134, [&H] { return H.p.desk.tall; }, [w] (bool o) { if (w != nullptr && o != w->h.p.desk.tall) w->setTall (o); });
            row (164, "Theme"); p.seg (R (150, 164, 130, 22), { "Dark", "Light" }, [] { return &T() == &kLight ? 1 : 0; }, [w] (int v) { const bool light = v == 1; if (w == nullptr || light == (&T() == &kLight)) return; juce::Component::SafePointer<Editor> e (w->findParentComponentOfClass<Editor>()); juce::MessageManager::callAsync ([e, light] { if (e) e->theme (light); }); });
            row (194, "Animations"); onOff (194, [] { return prefs::animations() && Host::moves(); }, [] (bool o) { prefs::setAnimations (o); });
            row (224, "Keep sounds as links"); onOff (224, [&H] { return H.on (glob (uSaveLink)); }, [&H] (bool o) { H.change (glob (uSaveLink), o ? 1.0f : 0.0f); H.status = o ? "Projects and presets now keep only the way to your sound files. Keep the files where they are." : "Projects and presets now hold your sounds themselves."; });
            row (256, "Window size"); p.seg (R (150, 256, 396, 22), { "75 %", "100 %", "125 %", "150 %", "175 %", "200 %" }, [&H] { static const int at[6] = { 75, 100, 125, 150, 175, 200 }; for (int i = 0; i < 6; ++i) if (std::abs (H.p.uiScale - (float) at[i] / 100) < 0.02f) return i; return -1; }, [w] (int v) { static const int at[6] = { 75, 100, 125, 150, 175, 200 }; if (w == nullptr) return; if (auto* e = w->findParentComponentOfClass<Editor>()) e->setSize (Window::kW * at[v] / 100, w->getHeight() * at[v] / 100); });
            row (290, "Subsonic filter"); onOff (290, [&H] { return H.on (glob (uSubFilter)); }, [&H] (bool o) { H.change (glob (uSubFilter), o ? 1.0f : 0.0f); H.status = o ? "Everything under 23 Hz is taken out of this sound." : "This sound keeps everything, down to the lowest rumble."; });
            row (320, "Mono bass"); onOff (320, [&H] { return H.on (glob (uMonoLow)); }, [&H] (bool o) { H.change (glob (uMonoLow), o ? 1.0f : 0.0f); H.status = o ? "Under 120 Hz this sound is in the middle." : "The low end keeps its width."; });
        }, 0);
    }
    void Window::help()      // to be read: a sheet, so that nothing on it looks clickable
    {
        static const char* const spirits[] = { "Click a layer at the top to choose whose envelope you edit.", "Ties: how the layers move each other. Mix pad: drag between the layers.", "Envelopes, LFOs, steps, random and your hands are below: drag one onto a dial to move it.", "The sounds and the filters live on Main: open a layer there." }, *const ties[] = { "Drag one spirit onto another: the first then drives the second.", "Drag a tie's tag for its amount, Alt-click it to mute, Delete cuts it.", "Patterns ties many layers at once." }, *const crypt[] = { "Click a block in the chain to open the effect below, its lamp to switch it on.", "Drag a block to change the order, or down onto Send A or Send B.", "S beside an effect lets you hear it alone." }, *const forces[] = { "Each row is one modulator moving one control. Drag its amount.", "Click a via or a target to change it; right-click a row for its source.", "MIDI learn: click Learn a controller, then move it on your keyboard." }, *const rites[] = { "Flight: draw how the sound moves round you.", "Gesture: draw pitch and level over the time of one Play.", "Chords, arp, steps and stutter play while keys are held." }, *const grimoire[] = { "Click a preset to load it; choose a type at the left, or type part of a name.", "Variations makes a set of related sounds; Cross makes one out of two.", "Save keeps the sound as a preset of your own." }, *const main_[] = { "Drag a layer's shape on the screen to move its start, its right end to change its length.", "Drag the HIT flag to move the hit and everything after it.", "Click a tile to choose a layer: its toy and dials stand below. Drag the toy to move the two dials it names.", "Click an effect to open it in the same place; click its picture to switch it on or off.", "Drag a modulator from the strip onto any dial.", "Takes are variations of the whole event: the star keeps one, the arrow rolls it again.", "Any dial: drag up or down, Shift for fine, double-click for the default, right-click for more.", "A change is played at once; switch Hear changes off if you would rather press Play." };
        std::vector<std::pair<Str, bool>> lines; auto say = [&lines] (const char* head, const char* const* l, int n) { lines.push_back ({ head, true }); for (int i = 0; i < n; ++i) for (const auto& w : wrapped (l[i], plex (12.5f), 560)) lines.push_back ({ w, false }); };
#define CABAL_SAY(head, list) say (head, list, juce::numElementsInArray (list))
        switch (h.page) { case 0: CABAL_SAY ("Mods & Ties", spirits); break; case 1: CABAL_SAY ("Ties", ties); break; case 2: CABAL_SAY ("Crypt", crypt); break; case 3: CABAL_SAY ("Forces", forces); break; case 4: CABAL_SAY ("Rites", rites); break; case 5: CABAL_SAY ("Grimoire", grimoire); break; default: break; }
        CABAL_SAY ("Main", main_);
#undef CABAL_SAY
        float tall = 44; for (const auto& l : lines) tall += l.second ? 28.0f : 19.0f;
        sheet (h, R (660, 50, 600, tall + 8), { { "Help", col (T().accent) } }, [lines] (Panel& q, int)
        {
            sheetHead (q, "Help", "How this window works."); float y = 40;
            for (const auto& l : lines) { if (l.second) { auto& n = q.note (R (16, y + 6, 570, 20), l.first, col (T().text)); n.f = fell (17); y += 28; } else { q.note (R (16, y, 570, 18), l.first, col (T().text2), 12.5f); y += 19; } }
        }, 0);
    }
    Window::~Window() { stopTimer(); h.p.keys.allNotesOff (0); setLookAndFeel (nullptr); }
    void Window::go (int i)
    {
        if (i == h.page) return; if (! isPop (i) && i == base && isPop (h.page)) old = {}; else if (isShowing() && Host::moves()) { old = {}; old = createComponentSnapshot ({ 0, 64, kW, getHeight() - 84 }, true, juce::jmin (1.0f, juce::Component::getApproximateScaleFactorForComponent (this))); oldAt = Host::nowMs(); }
        Light::dropAll (&h); picker.reset(); if (! isPop (i)) base = i; h.page = i; if (isPop (i)) place(); for (int k = 0; k < kPages; ++k) page[(size_t) k]->setVisible (k == i || k == base); page[(size_t) i]->make();
        if (auto* z = static_cast<PopShade*> (shade.get())) { z->setVisible (isPop (i)); if (isPop (i)) { z->name = kPageName[i]; z->sub = kPageSub[i]; z->toFront (false); page[(size_t) i]->toFront (false); popTools->toFront (false); z->repaint(); } popTools->setVisible (i == 2); if (head) head->toFront (false); } h.status = Str (kPageName[i]) + ": " + kPageSub[i] + "."; for (auto& c : head->parts) c->repaint();
    }
    void Window::mouseUp (const juce::MouseEvent&) { picker.reset(); }
    void Window::step (bool back) { const Str what = back ? h.p.undoName() : Str(); const bool did = back ? h.p.undo() : h.p.redo(); h.status = did ? (back ? "Undone: " + what + "." : Str ("Done again.")) : Str (back ? "There is nothing to undo." : "There is nothing to redo."); }
    bool Window::keyPressed (const juce::KeyPress& k)
    {
        const auto m = k.getModifiers(); if (k.isKeyCode (juce::KeyPress::escapeKey) && dynamic_cast<Panel*> (picker.get()) != nullptr) { closeSheet (h); return true; } if (k.isKeyCode (juce::KeyPress::escapeKey) && isPop (h.page)) { go (base); return true; } if (k.isKeyCode (juce::KeyPress::escapeKey) && h.p.desk.drawer != 0) { h.p.desk.drawer = 0; h.remake(); return true; } if (! m.isCommandDown()) return false; const int c = juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) k.getKeyCode());
        if (c == 'z') { step (! m.isShiftDown()); return true; } if (c == 'y') { step (false); return true; } if (c == 'c') { h.p.copySound(); h.status = "The whole sound is copied as text."; return true; } if (c == 'v') { if (h.p.pasteSound()) h.status = "The sound from the clipboard is here."; return true; } return false;
    }
    bool Window::isInterestedInFileDrag (const juce::StringArray& f) { for (const auto& p : f) if (h.p.readsFile (p)) return true; return false; }
    void Window::filesDropped (const juce::StringArray& f, int x, int y) { const int card = (int) (((float) x - 16) / kCellStep); if (h.page == 0) { const auto q = page[0]->getLocalPoint (this, juce::Point<int> (x, y)); const int c = (int) (((float) q.x - 16) / kCellStep); juce::ignoreUnused (card); if (q.y >= 58 && q.y < 122 && c >= 0 && c < kLayers) h.look (c, h.tie); } if (h.page == kMain) if (const int l = mainLayerAt (*page[kMain], x, y); l >= 0) h.look (l, h.tie); h.p.importSounds (f, h.layer); }   // on a layer's card or lane: that layer; anywhere else: the chosen one

    void Window::tick()
    {
        if (worn != &T()) { if (auto* e = findParentComponentOfClass<Editor>()) { worn = &T(); juce::Component::SafePointer<Editor> s (e); juce::MessageManager::callAsync ([s] { if (s) s->rebuild(); }); return; } }      // another window of this plugin changed the theme
        if (! old.isNull()) { if (Host::nowMs() - oldAt > 120) old = {}; repaint (0, 64, kW, getHeight() - 84); }
        transport(); listen(); playChange();
        h.p.copyView (h.v); bool any = h.v.voices > 0; float m[8]; h.p.copyMeters (m); for (int c = 0; c < 2; ++c) { const float t = juce::jmax (m[c], met[(size_t) c] * 0.926f); if (std::abs (t - met[(size_t) c]) > 1e-4f) { met[(size_t) c] = t; repaint (1050, 8, 20, 38); } any = any || m[c] > 1e-4f; }
        quietTicks = any ? 0 : quietTicks + 1; h.sounding = quietTicks < 60; if (h.sounding) { h.flownAt = (h.flownAt + 1) % Host::kFlown; h.flownMany = juce::jmin ((int) Host::kFlown, h.flownMany + 1); for (int i = 0; i < 4; ++i) h.flown[(size_t) i][(size_t) h.flownAt] = h.v.mod[(size_t) (mFlyAngle + i)]; } else h.flownMany = 0;                // the pictures stand still two seconds after silence
        ++h.beat; if (h.dragSrc > 0 && h.dragOver != nullptr && ++h.dragHeld == 15) if (auto* o = dynamic_cast<Ctl*> (h.dragOver.getComponent())) { o->heldOver(); repaint(); }
        if (h.dragSrc > 0 && h.dragOver != nullptr && h.dragHeld < 16) h.dragOver->repaint();
        if (const int n = h.p.presetsPicked(); n != picked) { if (picked >= 0 && sparksOn()) h.ignitedAt = sparkNow(); picked = n; }
        if (const auto m2 = h.p.takeMessage(); m2.isNotEmpty()) h.status = m2; if (const int n = h.p.generation(); n != built) { built = n; h.rebuild = true; }
        {   // nor under an open menu or a field being typed in (a right-click that also selects asks for a rebuild); a menu's action runs one message after it closes, hence two ticks more
            const auto* f = juce::Component::getCurrentlyFocusedComponent(); const auto* c = f != nullptr ? dynamic_cast<const Ctl*> (f->getParentComponent()) : nullptr;
            if (juce::Component::getNumCurrentlyModalComponents() > 0 || (c != nullptr && c->box.get() == f)) hold = 2; else if (hold > 0) --hold;
        }
        if (h.rebuild && hold == 0 && ! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown())      // never while something is being dragged: the drag would lose its control
        {
            h.rebuild = false; page[(size_t) h.page]->make(); if (isPop (h.page)) page[(size_t) base]->make(); if (auto* q = dynamic_cast<Panel*> (picker.get())) q->make();
        }
        page[(size_t) h.page]->tick(); if (isPop (h.page)) page[(size_t) base]->tick(); head->tick(); if (popTools->isVisible()) popTools->tick(); if (auto* q = dynamic_cast<Ctl*> (picker.get())) q->tick();
        const std::array<int, 6> now { h.sounding ? h.v.voices : 0, juce::roundToInt (h.v.cpu * 100), juce::roundToInt (h.p.uiScale * 100), 0, 0, 0 }; if (now != readout) { readout = now; repaint (1150, 6, 82, 56); for (auto& c : head->parts) if (dynamic_cast<Quiet*> (c.get())) c->repaint(); }
        if (h.status != lastStatus) { lastStatus = h.status; repaint (0, getHeight() - 20, 575, 20); }
    }

    void Window::playChange()      // a change the player made is played once the engine has it
    {
        if (h.auditionAt <= 0) return; const double age = Host::nowMs() - h.auditionAt; auto& d = h.p.desk;
        if (! prefs::hearChanges() || d.loop || d.autoFire || age > 6000) { h.auditionAt = 0; return; }
        if (age < 150 || ! h.p.gestureReady() || juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()) return; for (int l = 0; l < kLayers; ++l) if (h.p.importProgress (l) >= 0) return;
        h.auditionAt = 0; h.p.playGesture (true);
    }
    void Window::transport()      // Auto fires three times a second; Loop starts the sound again when it has ended
    {
        auto& d = h.p.desk; if (! (d.autoFire || d.loop) || ! h.p.gestureReady()) return; const double now = Host::nowMs();
        if (d.autoFire ? now - fired >= 333 : now - fired >= 250 && ! h.p.gestureRunning()) { fired = now; h.p.playGesture (true); }
    }
    void Window::listen()         // the loudness and the low end of the whole sound, from the shop's render of it: made again when the sound has changed and stood still a moment
    {
        auto& w = h.p.shop(); const double now = Host::nowMs();
        if (! w.all.working && ! w.allIsNew()) { if (stale == 0) stale = now; else if (now - stale > 350 && ! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()) { stale = 0; w.renderAll(); } } else stale = 0;
        if (! w.all.files.empty() && w.all.files[0].clip != heard)
        {
            heard = w.all.files[0].clip; const auto& c = *heard; const auto lv = vary::measure (c); lufs = lv.lufs;
            double all = 0, low = 0; const double k = 1 - std::exp (-6.2831853 * 100.0 / c.sr);
            for (const auto& ch : c.ch) { double a = 0, b = 0; for (float x : ch) { a += k * ((double) x - a); b += k * (a - b); low += b * b; all += (double) x * x; } }
            sub = all > 0 ? (float) (10 * std::log10 (juce::jmax (1.0e-9, low / all))) : -90.0f; repaint (1150, 6, 82, 56);
        }
    }
    static void pentagram (G& g, P2 m, float r, Col c)
    {
        g.setColour (c); g.drawEllipse (R (2 * r, 2 * r).withCentre (m), 1.6f); g.drawEllipse (R (2 * r - 7, 2 * r - 7).withCentre (m), 0.8f); juce::Path p; const float q = r - 3.5f;
        for (int i = 0; i < 6; ++i) { const float a = 6.2831853f * (float) ((i * 2) % 5) / 5; const P2 v (m.x + q * std::sin (a), m.y - q * std::cos (a)); if (i == 0) p.startNewSubPath (v); else p.lineTo (v); } g.strokePath (p, juce::PathStrokeType (1.3f));
    }
    void Window::paint (G& g)
    {
        began = Host::nowMs(); auto seen = [&g] (int x, int y, int w, int hh) { return g.clipRegionIntersects ({ x, y, w, hh }); }; const int H = getHeight();
        g.fillAll (col (T().bg));
        if (grimoire())
        {
            static juce::Image smoke;      // soft plum and wine clouds, made once at a quarter size
            if (smoke.isNull())
            {
                smoke = juce::Image (juce::Image::ARGB, 320, 240, true); juce::Graphics q (smoke); juce::Random rnd (1666);
                for (int i = 0; i < 46; ++i) { const float x = rnd.nextFloat() * 320, y = rnd.nextFloat() * 240, rr = 18 + rnd.nextFloat() * 46; const Col c = col (i % 3 == 0 ? 0x4a1c2a : i % 3 == 1 ? 0x3a2b52 : 0x05030a, 0.35f); q.setGradientFill (juce::ColourGradient (c, x, y, c.withAlpha (0.0f), x + rr, y, true)); q.fillEllipse (x - rr, y - rr, 2 * rr, 2 * rr); }
            }
            g.drawImage (smoke, R (0, 0, (float) kW, (float) H));
        }
        { const Col glow = col (&T() == &kLight ? 0xe6d9ba : 0x2b1915); g.setGradientFill (juce::ColourGradient (glow, 0, 0, col (T().bg), 0, (float) H * 0.46f, false)); g.fillRect (0, 0, kW, (int) ((float) H * 0.46f) + 1); }      // the family's warm head, and a rule under it
        if (seen (0, 0, 220, 64))      // the maker's mark: the seal, the name, and which side of Cabal this is
        {
            seal (g, { 36, 34 }, 27);
            text (g, "Audio Summoner", R (72, 7, 130, 15), fell (13), col (&T() == &kLight ? T().accent : T().muted));
            text (g, CABAL_FX ? "Cabal FX" : "Cabal", R (71, 20, 140, 30), fell (29), col (T().text));
            text (g, "Workshop", R (72, 48, 90, 13), fellItalic (10.5f), col (T().muted));
            brand::mark (brand::Spot::logo, R (9, 7, 54, 54)); brand::mark (brand::Spot::name, R (71, 7, 130, 43));
        }
        if (seen (1070, 0, 170, 62))
        {
            text (g, "OTT", R (1073, 46, 44, 13), plex (10), col (T().muted), Just::centred); text (g, "Main", R (1112, 46, 44, 13), plex (10), col (T().muted), Just::centred);
            for (int c = 0; c < 2; ++c) { const float db = juce::Decibels::gainToDecibels (met[(size_t) c], -60.0f), l = (db + 60) / 60; for (int i = 0; i < 12; ++i) { g.setColour (l * 12 > (float) i + 0.2f ? (i > 10 ? col (T().accent) : col (T().text)) : col (T().line2, 0.55f)); g.fillRect (R (1156 + 5.0f * (float) c, 44 - 2.9f * (float) i, 4, 1.9f)); } }
            text (g, (lufs > -90 ? Str (lufs, 1) : Str ("--")) + " LUFS", R (1170, 11, 64, 14), mono (10.5f), col (T().text));
            text (g, "sub " + (sub > -60 ? Str (juce::roundToInt (sub)) : Str ("--")) + " dB", R (1170, 24, 64, 14), mono (10), col (T().muted));
            text (g, "CPU " + Str (juce::roundToInt (h.v.cpu * 100)) + " %", R (1170, 36, 64, 14), mono (10), col (T().muted));
            text (g, Str (h.sounding ? h.v.voices : 0) + " voices", R (1170, 48, 64, 14), mono (10), col (T().muted));
        }
        if (seen (0, H - 20, kW, 20))
        {
            text (g, h.status, R (26, (float) H - 19, 545, 17), plex (11.5f), col (T().muted));
           #ifdef SK_PLUGIN_VERSION
            const Str v = SK_PLUGIN_VERSION;
           #else
            const Str v = "test";
           #endif
            text (g, "Made by Audio Summoner, with the help of AI  |  v" + v, R (840, (float) H - 19, 414, 17), fellItalic (11.5f), col (T().muted), Just::centredRight);
        }
    }
    void Window::paintOverChildren (G& g)
    {
        if (! old.isNull()) if (const float f = (float) (Host::nowMs() - oldAt) / 120; f < 1) { g.setOpacity (1 - juce::jmax (0.0f, f)); g.drawImage (old, R (0, 64, (float) kW, (float) getHeight() - 84)); g.setOpacity (1); }      // the page just left fades over the new one
        spent += Host::nowMs() - began; if (++frames >= 30) { const double mean = spent / frames; if (mean > 10) h.slow = true; else if (mean < 4) h.slow = false; spent = 0; frames = 0; }      // over 10 ms a frame for a second: the displays go to half their rate
        if (h.dragSrc <= 0) return; const Col k = srcCol (h.dragSrc);
        {                                                                                   // every control that would take it, faintly, so the drag has somewhere to go
            std::function<void (juce::Component&)> walk = [&] (juce::Component& c) { for (auto* ch : c.getChildren()) { if (! ch->isVisible()) continue; if (auto* v = dynamic_cast<ValueCtl*> (ch)) { if (v->alive() && routable (v->c) && ch != h.dragOver.getComponent()) { g.setColour (k.withAlpha (0.5f)); if (auto* kn = dynamic_cast<Knob*> (ch); kn != nullptr && ! kn->side) g.drawEllipse (R (2 * kn->rad + 12, 2 * kn->rad + 12).withCentre (getLocalPoint (ch, kn->mid())), 1.2f); else g.strokePath (tile (getLocalArea (ch, ch->getLocalBounds()).toFloat().expanded (1), 3), juce::PathStrokeType (1)); } continue; } walk (*ch); } };
            walk (*this);
        } if (h.dragDest >= 0 && h.dragOver != nullptr) { auto* o = h.dragOver.getComponent(); auto b = getLocalArea (o, o->getLocalBounds()).toFloat(); if (auto* kn = dynamic_cast<Knob*> (o)) b = R (2 * kn->rad + 18, 2 * kn->rad + 18).withCentre (getLocalPoint (o, kn->mid())); juce::Path p, d; if (dynamic_cast<Knob*> (o) != nullptr) p.addEllipse (b); else if (b.getWidth() < 250) p = tile (b.expanded (2), 3); const float l[] = { 5, 4 }; juce::PathStrokeType (1.6f).createDashedStroke (d, p, l, 2); g.setColour (k); g.fillPath (d); }
         const R r (h.dragAt.x + 10, h.dragAt.y - 10, 66, 20); halo (g, h.dragAt, 14, k, 0.9f); g.setColour (col (T().panel)); g.fillPath (tile (r, 3)); g.setColour (k); g.strokePath (tile (r, 3), juce::PathStrokeType (1.2f)); text (g, (h.dragMinus ? "- " : "") + srcName (h.dragSrc), r, plex (11.5f, 1), col (T().text), Just::centred);
    }

    //========================================================================== capture and render: panels over any page
    void drawClip (G& g, R r, const Picture& p, Col k, float at)
    {
        float top = 1e-5f; for (float v : p) top = juce::jmax (top, v); juce::Path w; const int n = (int) p.size(); const float y = r.getCentreY(), H = r.getHeight() * 0.5f; w.startNewSubPath (r.getX(), y); for (int i = 0; i < n; ++i) w.lineTo (r.getX() + r.getWidth() * (float) i / (float) (n - 1), y - juce::jmax (0.4f, H * p[(size_t) i] / top)); for (int i = n; --i >= 0;) w.lineTo (r.getX() + r.getWidth() * (float) i / (float) (n - 1), y + juce::jmax (0.4f, H * p[(size_t) i] / top)); w.closeSubPath(); g.setColour (k); g.fillPath (w); if (at >= 0) { g.setColour (col (Scr().text)); g.fillRect (R (r.getX() + r.getWidth() * juce::jmin (1.0f, at) - 0.6f, r.getY() - 2, 1.3f, r.getHeight() + 4)); }
    }
    void chooseFolder (Host& h, std::function<void (juce::File)> f) { const auto at = h.p.shop().format.place(); at.createDirectory(); auto fc = std::make_shared<juce::FileChooser> ("Choose a folder", at); juce::Component::SafePointer<juce::Component> root (h.root); fc->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [fc, f, root] (const juce::FileChooser& c) { if (root != nullptr && c.getResult() != juce::File()) f (c.getResult()); }); }
    void sheet (Host& h, R r, std::vector<Panel::Tab> t, std::function<void (Panel&, int)> b, int at) { if (auto* w = dynamic_cast<Window*> (h.root)) { auto u = std::make_unique<Panel> (h, std::move (t), std::move (b)); u->setBounds (r.toNearestInt()); u->cur = at; u->frame = u->tabs[(size_t) juce::jlimit (0, (int) u->tabs.size() - 1, at)].colour; w->picker.reset(); auto* q = u.get(); w->picker = std::move (u); w->addAndMakeVisible (*q); q->make(); } }
    void closeSheet (Host& h) { auto* w = dynamic_cast<Window*> (h.root); juce::Component::SafePointer<juce::Component> s (h.root); juce::MessageManager::callAsync ([w, s] { if (s != nullptr) w->picker.reset(); }); }
    void sheetHead (Panel& p, const char* name, const Str& sub) { const float y = p.tabs.size() > 1 ? 36.0f : 12.0f, x0 = p.tabs.size() > 1 ? 100.0f : 24 + wide (name, fell (20)); auto& a = p.note (R (12, y, 86, 22), name, col (T().text)); a.f = fell (20); p.note (R (x0, y + 1, juce::jmin (380.0f, (float) p.getWidth() - x0 - 34), 21), sub, col (T().muted), 11.5f); auto* h = &p.h; auto& x = p.button (R (p.getWidth() - 30.0f, y - 1, 22, 22), "Close", [h] { closeSheet (*h); }); x.icon = [] (G& g, R r, Col k) { const auto c = r.getCentre(); g.setColour (k); g.drawLine (c.x - 4, c.y - 4, c.x + 4, c.y + 4, 1.5f); g.drawLine (c.x + 4, c.y - 4, c.x - 4, c.y + 4, 1.5f); }; }
    static Str minutes (double s) { const int n = juce::jmax (0, juce::roundToInt (s)); return Str (n / 60) + ":" + Str (n % 60).paddedLeft ('0', 2); }

    // Capture: ten minutes across, the newest at the right. The stretch chosen is kept in the capture's own time, so it stands still while time goes on.
    struct Tape : Ctl
    {
        Tape (Host& x, bool lv) : Ctl (x), levels (lv) { setTitle ("The last ten minutes"); setMouseCursor (juce::MouseCursor::IBeamCursor); tip = "Drag over what you want, or click a take below."; } bool levels; std::vector<Capture::Item> items; juce::uint32 at = 0; static std::int64_t from, to;
        double span() const { return Capture::kKeep * h.p.capture.rate(); } float xOf (std::int64_t t) const { return (float) (getWidth() * (1 - (double) (h.p.capture.now() - t) / span())); } std::int64_t tOf (float x) const { return h.p.capture.now() - (std::int64_t) ((1 - juce::jlimit (0.0, 1.0, (double) x / getWidth())) * span()); }
        void tick() override { const auto t = juce::Time::getMillisecondCounter(); if (t - at > 500 || at == 0) { at = t; items = h.p.capture.read(); repaint(); } }
        void paint (G& g) override
        {
            const auto r = getLocalBounds().toFloat(); g.fillAll (col (T().inset)); plate (g, r, false); for (int i = 1; i < 10; ++i) { g.setColour (col (Scr().line, 0.7f)); g.fillRect (R (r.getWidth() * (float) i / 10, 0, 0.8f, r.getHeight())); } if (to > from) { const R s (xOf (from), 0, juce::jmax (2.0f, xOf (to) - xOf (from)), r.getHeight()); g.setColour (col (Scr().trace, 0.18f)); g.fillRect (s); g.setColour (col (Scr().trace)); g.fillRect (s.withWidth (1.4f)); g.fillRect (s.withX (s.getRight() - 1.4f).withWidth (1.4f)); }
            if (levels)
            {
                const float H = r.getHeight() - 26; g.setColour (col (Scr().trace, 0.75f)); for (int x = 0; x < getWidth(); x += 2) { float m = 0; const auto a = tOf ((float) x), b = tOf ((float) x + 2); for (auto t = a; t < b; t += (std::int64_t) (h.p.capture.rate() / 10)) m = juce::jmax (m, h.p.capture.levelAtTime (t)); const float d = juce::jlimit (0.0f, 1.0f, 1 + juce::Decibels::gainToDecibels (m, -60.0f) / 60); if (d > 0) g.fillRect (R ((float) x, r.getBottom() - 14 - H * d, 1.4f, H * d)); }
                float wx = -1, wy = 0; for (const auto& q : items) { if (q.type == 22) { g.setColour (col (Scr().value, 0.6f)); g.fillRect (R (xOf (q.at), r.getBottom() - 9, 1, 6)); } if (q.type != 4 || q.a != 1) continue; const float x = xOf (q.at), y = r.getY() + 6 + H * (1 - (float) q.b / 127); g.setColour (col (Scr().fam[famPlayed])); if (wx >= 0) { g.drawLine (wx, wy, x, wy, 1.4f); g.drawLine (x, wy, x, y, 1.4f); } wx = x; wy = y; } if (wx >= 0) g.drawLine (wx, wy, r.getRight(), wy, 1.4f); return;
            }
            int lo = 127, hi = 0; for (const auto& q : items) if (q.type == 1) { lo = juce::jmin (lo, (int) q.a); hi = juce::jmax (hi, (int) q.a); } if (lo > hi) { text (g, "Nothing was played yet. Everything you play is kept here for ten minutes.", r, plex (12), col (Scr().muted), Just::centred); return; } lo -= 4; hi += 4; const float H = (r.getHeight() - 10) / (float) juce::jmax (24, hi - lo); std::map<int, std::int64_t> down; auto bar = [&] (int n, std::int64_t a, std::int64_t b) { g.setColour (col (Scr().fam[famEnv])); g.fillRect (R (xOf (a), r.getBottom() - 5 - H * (float) (n - lo + 1), juce::jmax (1.6f, xOf (b) - xOf (a)), juce::jmax (1.6f, H - 0.6f))); };
            for (const auto& q : items) { const int k = q.data * 128 + (int) q.a; if (q.type == 1) down[k] = q.at; else if (q.type == 2) { if (auto i = down.find (k); i != down.end()) { bar ((int) q.a, i->second, q.at); down.erase (i); } } else if (q.type == 3) { for (auto& i : down) bar (i.first % 128, i.second, q.at); down.clear(); } else if (q.type == 20) { g.setColour (col (Scr().fam[famGesture])); g.fillRect (R (xOf (q.at), r.getY() + 3, 2, 8)); } } for (auto& i : down) bar (i.first % 128, i.second, h.p.capture.now());
        }
        void mouseDown (const juce::MouseEvent& e) override { from = to = tOf (e.position.x); repaint(); } void mouseDrag (const juce::MouseEvent& e) override { const auto a = tOf ((float) e.getMouseDownX()), b = tOf (e.position.x); from = juce::jmin (a, b); to = juce::jmax (a, b); repaint(); } void mouseUp (const juce::MouseEvent&) override { if (to - from < (std::int64_t) (0.3 * h.p.capture.rate())) { const auto x = from; from = to = 0; for (const auto& t : Capture::takes (items, h.p.capture.rate())) if (x >= t.from - (std::int64_t) (2 * h.p.capture.rate()) && x <= t.to + (std::int64_t) (2 * h.p.capture.rate())) { from = t.from; to = t.to; } } h.remake(); }
    };
    std::int64_t Tape::from = 0; std::int64_t Tape::to = 0;
    static int takenAs = 0; static std::int64_t takenFrom = 0, takenTo = 0; static bool playTaken = false;      // what the last render of the capture was of: 1 audio, 2 stems
    void openCapture (Host& h)
    {
        const Col a = col (T().accent); if (Tape::to <= Tape::from || Tape::from < h.p.capture.start() || Tape::to > h.p.capture.now()) { const auto t = Capture::takes (h.p.capture.read(), h.p.capture.rate()); Tape::from = Tape::to = 0; if (! t.empty()) { Tape::from = t.back().from; Tape::to = t.back().to; } }
        sheet (h, R (324, 120, 631, 316), { { "Notes", a }, { "Level and wheel", a } }, [] (Panel& p, int t)
        {
            Host& h = p.h; auto* w = &h.p.shop(); const Col m = col (T().muted); sheetHead (p, "Capture", "the last ten minutes, always kept"); for (int i = 0; i <= 5; ++i) p.note (R (8 + 123.0f * (float) i - (i == 5 ? 60.0f : i == 0 ? 0.0f : 30.0f), 61, 60, 15), i == 5 ? Str ("now") : Str (2 * i - 10) + " min", m, 10.5f, i == 0 ? Just::centredLeft : i == 5 ? Just::centredRight : Just::centred); p.add<Tape> (R (8, 78, 615, 108), t == 1);
            const auto items = h.p.capture.read(); const double sr = h.p.capture.rate(); const auto takes = Capture::takes (items, sr); p.note (R (12, 196, 40, 22), "Takes", m, 11.5f); const int n = (int) takes.size(), first = juce::jmax (0, n - 6); if (n == 0) p.note (R (54, 196, 300, 22), "none yet", m, 11.5f);
            for (int i = first; i < n; ++i) { const auto k = takes[(size_t) i]; auto& b = p.button (R (54 + 72.0f * (float) (i - first), 196, 68, 22), Str (i + 1) + "   " + minutes ((double) (k.to - k.from) / sr), [&h, k] { Tape::from = k.from; Tape::to = k.to; h.remake(); }); b.on = [k] { return Tape::from == k.from && Tape::to == k.to; }; }
            auto sel = [] { return Tape::to > Tape::from; }; auto same = [] (int as) { return takenAs == as && takenFrom == Tape::from && takenTo == Tape::to; }; auto start = [w, &h] (int as) { takenAs = as; takenFrom = Tape::from; takenTo = Tape::to; w->renderTaken (Tape::from, Tape::to, as == 2); h.status = "Making it with the sound it was played with."; };
            auto& pl = p.button (R (505, 196, 56, 22), "Play", [w, &h, same, start] { if (! w->taken.files.empty() && same (1) && ! w->taken.working) { const auto& c = w->taken.files[0].clip; if (w->isPlaying (c.get())) w->silence(); else w->play (c); return; } playTaken = true; start (1); }); pl.enabled = sel; p.button (R (567, 196, 56, 22), "Clear", [&h] { h.p.capture.clear(); Tape::from = Tape::to = 0; h.status = "The last ten minutes are forgotten."; h.remake(); });
            auto one = [] (const juce::File& f) { return f == juce::File() ? juce::StringArray() : juce::StringArray (f.getFullPathName()); }; auto part = [&h] { auto host = h.p.heard().host; return Capture::score (h.p.capture.read(), Tape::from, Tape::to, h.p.capture.rate(), host); };
            auto& t1 = p.add<Tile> (R (8, 230, 149, 44), Str ("MIDI"), [&h, w, one, part] { return one (writeMidi (part(), h.p.tempo(), w->format.place(), w->name() + " take")); }); t1.under = "keys and wheel"; auto& t2 = p.add<Tile> (R (163, 230, 149, 44), Str ("MIDI, as played"), [&h, w, one, part] { return one (writeMidi (playersScore (h.p.heard(), part(), h.p.tempo()), h.p.tempo(), w->format.place(), w->name() + " take, arp")); }); t2.under = "after chords and arp"; for (auto* q : { &t1, &t2 }) { q->ready = sel; q->none = "Choose a stretch with notes in it first."; }
            for (int as = 1; as < 3; ++as) { auto& q = p.add<Tile> (R (as == 1 ? 318.0f : 474.0f, 230, 149, 44), as == 1 ? Str ("Audio") : Str ("Stems"), [w, &h, same, start, as] { if (! same (as) || w->taken.files.empty()) { if (! w->taken.working || ! same (as)) start (as); h.status = "It is being made. Drag again when it is ready."; return juce::StringArray(); } Str why; const auto f = writeFiles (w->taken.files, w->format.place(), w->format, nullptr, why); h.status = why; return f; });
                q.ready = sel; q.go = [w, same, start, as] { if (! same (as) || (! w->taken.working && w->taken.files.empty())) start (as); }; const Str nm = as == 1 ? "Audio" : "Stems"; q.under = as == 1 ? "click to make, drag out" : "a file for each layer"; q.live = [w, same, nm, as] { return ! same (as) ? nm : w->taken.working ? nm + ", " + Str (juce::roundToInt (100 * w->taken.progress->load())) + " %" : w->taken.files.empty() ? nm : nm + " is ready"; }; }
            p.note (R (12, 286, 470, 20), "", m, 11.5f).live = [&h, w, sr] { if (playTaken && ! w->taken.working && ! w->taken.files.empty()) { playTaken = false; w->play (w->taken.files[0].clip); } if (w->taken.note.isNotEmpty()) return w->taken.note; if (Tape::to <= Tape::from) return Str ("Drag over the picture to choose a stretch."); return "Chosen: " + minutes ((double) (Tape::to - Tape::from) / sr) + ", ending " + minutes ((double) (h.p.capture.now() - Tape::to) / sr) + " ago."; };
            auto& st = p.button (R (561, 284, 62, 22), "Stop", [w] { w->stop (w->taken); w->silence(); playTaken = false; }); st.enabled = [w] { return w->taken.working || w->playAt() > 0; };
        }, 0);
    }

    static Shop::Order order; static bool useLast = true;
    void openRender (Host& h)
    {
        const Col a = col (T().accent); sheet (h, R (324, 120, 631, 400), { { "Note", a }, { "Chord", a }, { "Gesture", a }, { "Loop", a }, { "Stems", a }, { "File", a } }, [] (Panel& p, int t)
        {
            Host& h = p.h; auto* w = &h.p.shop(); const Col m = col (T().muted); static const char* const sub[6] = { "one key, until it is silent", "several keys", "the gesture drawn on Rites", "a file that runs round without a seam", "a file for each layer, all the same length", "the same for every tab" }; sheetHead (p, "Render", sub[t]);
            if (t == 5)
            {
                auto row = [&] (int i, const char* n, juce::StringArray l, int Format::* f) { const float y = 72 + 36.0f * (float) i; p.note (R (14, y, 90, 24), n, col (T().text), 12.5f, Just::centredLeft, 1); p.seg (R (110, y, 508, 24), std::move (l), [w, f] { return w->format.*f; }, [w, f] (int v) { w->format.*f = v; w->format.save(); }); };
                row (0, "Format", { "WAV", "AIFF", "FLAC" }, &Format::type); row (1, "Rate", { "44.1", "48", "88.2", "96 kHz" }, &Format::rate); row (2, "Bits", { "16", "24", "32 float" }, &Format::bits); row (3, "Channels", { "Mono", "Stereo", "7.1" }, &Format::channels); p.note (R (14, 216, 90, 24), "Level", col (T().text), 12.5f, Just::centredLeft, 1); p.seg (R (110, 216, 508, 24), { "As it is", "Peak at -1 dB" }, [w] { return (int) w->format.normalise; }, [w] (int v) { w->format.normalise = v != 0; w->format.save(); }); p.note (R (14, 252, 90, 24), "Quality", col (T().text), 12.5f, Just::centredLeft, 1); p.seg (R (110, 252, 508, 24), glob (uRender), list (names::overRender)); p.note (R (14, 288, 90, 24), "Folder", col (T().text), 12.5f, Just::centredLeft, 1); p.button (R (110, 288, 508, 24), w->format.place().getFullPathName(), [w, &h] { chooseFolder (h, [w, &h] (juce::File f) { w->format.folder = f.getFullPathName(); w->format.save(); h.remake(); }); }).tip = "Dragged and saved files are written here.";
                p.note (R (14, 324, 604, 36), "32 float is WAV only; the others are then written at 24 bit. Variations are always 24 bit WAV.", m, 11.5f); return;
            }
            const bool ges = h.st().gesture.on, keys = t < 2 || ((t == 3 || t == 4) && ! ges); order.kind = (Shop::Kind) t; float x = 8; if (keys)
            {
                if (t == 0) { auto& k = p.add<Field> (R (x, 66, 120, 22), Str ("Key"), [] { return (float) (order.keys.empty() ? 60 : order.keys[0]); }, [] (float v) { order.keys = { juce::roundToInt (v) }; }, 0.0f, 127.0f, false); k.fmt = [] (float v) { return noteName (juce::roundToInt (v)); }; k.read = [] (const Str& s, float& v) { return readValue (s, "", v); }; x += 126; }
                else { if (order.keys.size() < 2 && t == 1) order.keys = w->lastKeys(); auto& k = p.button (R (x, 66, 246, 22), "", [w] { order.keys = w->lastKeys(); }); k.icon = [] (G& g, R r, Col c) { Str s; for (int n : order.keys) s << noteName (n) << " "; text (g, "Keys", r.reduced (8, 0), plex (11.5f), col (T().muted)); text (g, s, r.reduced (8, 0).withTrimmedLeft (34), plex (12, 1), c, Just::centredRight); }; k.tip = "Click to take the keys you held last."; x += 252; }
            }
            if (t != 2 && (t == 3 || keys)) { auto& k = p.add<Field> (R (x, 66, 120, 22), Str (t == 3 ? "Length" : "Hold"), [] { return (float) order.hold; }, [] (float v) { order.hold = v; order.inTime = false; }, 0.1f, 60.0f, true); k.fmt = [] (float v) { return Str (v, 2) + " s"; }; x += 126; }
            if (t == 3 && ! ges) { p.toggle (R (x, 66, 60, 22), "Bars", 0).on = [] { return order.inTime; }; static_cast<Button&> (*p.kids.back()).go = [] { order.inTime = ! order.inTime; }; auto& k = p.add<Field> (R (x + 64, 66, 84, 22), Str ("Bars"), [] { return (float) order.bars; }, [] (float v) { order.bars = juce::roundToInt (v); order.inTime = true; }, 1.0f, 16.0f, false); k.fmt = [] (float v) { return Str (juce::roundToInt (v)); }; k.read = [] (const Str& s, float& v) { return readValue (s, "", v); }; x += 154; }
            else if (t == 3) p.note (R (x, 66, 300, 22), "whole turns of the gesture", m, 11.5f); if (t == 2 || (t == 4 && ges)) p.note (R (x + 4, 66, 420, 22), "The gesture: " + Str (h.st().gesture.seconds, 2) + " s" + (h.st().gesture.exact ? ", exact, tails included" : ", then its tail"), m, 12); if (t != 3) { auto& k = p.add<Field> (R (497, 66, 126, 22), Str ("Tail at most"), [] { return (float) order.tail; }, [] (float v) { order.tail = v; }, 0.1f, 60.0f, true); k.fmt = [] (float v) { return Str (v, 1) + " s"; }; }
            auto& d = p.display (R (8, 98, 615, 212), [w] (G& g, R r) { const auto& b = w->bounce; if (b.working) { const float f = b.progress->load(); text (g, "Rendering, " + Str (juce::roundToInt (100 * f)) + " %", r.withTrimmedBottom (20), plex (12.5f), col (Scr().text2), Just::centred); const R q (r.getCentreX() - 120, r.getCentreY() + 10, 240, 4); g.setColour (col (Scr().line2)); g.fillRect (q); g.setColour (col (Scr().trace)); g.fillRect (q.withWidth (240 * f)); return; } if (b.files.empty()) { text (g, b.note.isNotEmpty() ? b.note : Str ("Nothing rendered yet"), r, plex (12.5f), col (Scr().muted), Just::centred); return; }
                const int n = (int) b.files.size(); const float H = (r.getHeight() - 12) / (float) n; for (int i = 0; i < n; ++i) { const auto& f = b.files[(size_t) i]; const R q (r.getX() + 10, r.getY() + 6 + H * (float) i, r.getWidth() - 20, H - 3); const bool on = w->isPlaying (f.clip.get()); drawClip (g, q.reduced (0, n == 1 ? 16.0f : 1.0f), b.pics[(size_t) i], col (on ? Scr().trace : Scr().text2, n == 1 ? 0.9f : 0.45f), on ? w->playAt() : -1); text (g, f.name, q.withHeight (15), plex (11.5f, 1), col (Scr().text)); text (g, Str (f.clip->seconds(), 2) + " s", q.withHeight (15), plex (11.5f), col (Scr().text2), Just::centredRight); } });
            d.liveWhen = [w] { return w->bounce.working || w->playAt() > 0; }; d.mouse = [w] (const juce::MouseEvent& e, int k) { const int n = (int) w->bounce.files.size(); if (k != 2 || n == 0 || w->bounce.working) return; const auto& c = w->bounce.files[(size_t) juce::jlimit (0, n - 1, (int) ((e.position.y - 6) / (200.0f / (float) n)))].clip; if (w->isPlaying (c.get())) w->silence(); else w->play (c); }; d.tip = "Click to hear it, click again to stop.";
            auto& go = p.button (R (8, 320, 180, 38), "", [w, &h] { if (w->bounce.working) w->stop (w->bounce); else w->render (order); h.remake(); }); go.primary = true; go.icon = [w] (G& g, R r, Col k) { text (g, w->bounce.working ? "Stop" : "Render", r, plex (13.5f, 2), k, Just::centred); }; auto have = [w] { return ! w->bounce.working && ! w->bounce.files.empty(); };
            auto& tl = p.add<Tile> (R (196, 320, 262, 38), Str ("Drag it out"), [w, &h] { Str why; const auto f = writeFiles (w->bounce.files, w->format.place(), w->format, nullptr, why); h.status = why; return f; }); tl.ready = have; tl.live = [w] { const size_t n = w->bounce.files.size(); return n > 1 ? "Drag " + Str ((int) n) + " files out" : Str ("Drag it out"); };
            auto& sv = p.button (R (466, 320, 157, 38), "Save to the folder", [w, &h] { auto* hp = &h; const auto to = w->format.place(); juce::Component::SafePointer<juce::Component> root (h.root); w->saveFiles (w->bounce.files, to, w->format, [hp, root, to] (juce::StringArray f, Str why) { if (root != nullptr) hp->status = f.isEmpty() ? why : Str (f.size()) + (f.size() == 1 ? " file is in " : " files are in ") + to.getFullPathName() + "."; }); }); sv.enabled = have;
            static const char* const ft[3] = { "WAV", "AIFF", "FLAC" }; static const char* const rt[4] = { "44.1", "48", "88.2", "96" }; const Str line = Str (ft[w->format.type]) + ", " + rt[w->format.rate] + " kHz, " + Str (w->format.depth()) + " bit, " + (w->format.channels == 0 ? "mono" : w->format.channels == 1 ? "stereo" : "7.1") + ". Change it under File."; p.note (R (12, 368, 600, 20), "", m, 11.5f).live = [w, line] { return ! w->bounce.working && ! w->bounce.files.empty() && w->bounce.note.isNotEmpty() ? w->bounce.note : line; };
        }, 0);
    }

    //========================================================================== the engine picker
    static void enginePicture (G& g, R r, int e, Col k)                                      // a sign for each engine, not a reading
    {
        juce::Path p; const float x = r.getX(), w = r.getWidth(), y = r.getCentreY(), a = r.getHeight() * 0.42f; auto wave = [&] (auto f) { for (int i = 0; i <= 80; ++i) { const float t = (float) i / 80; const P2 q (x + t * w, y - a * f (t)); if (i == 0) p.startNewSubPath (q); else p.lineTo (q); } };
        const float pi2 = 6.2831853f; switch (e)
        {
            case eRelic: for (int i = 0; i < 14; ++i) { const float q = x + w * ((float) i + 0.5f) / 14, l = a * 1.8f / (1 + 0.35f * (float) i) * (i % 3 == 1 ? 0.6f : 1.0f); p.startNewSubPath (q, y + a); p.lineTo (q, y + a - l); } break;
            case eCodex: for (int j = 0; j < 4; ++j) { const float o = (float) j * 0.18f; for (int i = 0; i <= 40; ++i) { const float t = (float) i / 40; const P2 q (x + w * (0.12f * (float) j / 3 + t * 0.86f), y + a * (0.55f - o * 1.8f) - a * 0.45f * std::sin (pi2 * t) * (1 - 0.6f * o) - a * 0.3f * o * std::sin (3 * pi2 * t)); if (i == 0) p.startNewSubPath (q); else p.lineTo (q); } } break;
            case eDust: for (int i = 0; i < 26; ++i) { const float s = 1.5f + 3 * md::hash01 (3, (std::uint32_t) i); p.addEllipse (R (s, s).withCentre ({ x + w * md::hash01 (1, (std::uint32_t) i), y + 1.7f * a * (md::hash01 (2, (std::uint32_t) i) - 0.5f) })); } break;
            case eIron: p.addRectangle (R (w * 0.6f, a * 1.7f).withCentre ({ x + w / 2, y })); p.startNewSubPath (x + w * 0.35f, y - a * 0.85f); p.lineTo (x + w * 0.35f, y + a * 0.85f); p.startNewSubPath (x + w * 0.65f, y - a * 0.85f); p.lineTo (x + w * 0.65f, y + a * 0.85f); break;
            case eStrings: wave ([] (float t) { return 0.9f * std::sin (3.14159f * t); }); wave ([] (float t) { return -0.9f * std::sin (3.14159f * t); }); break;
            case eBreath: p.startNewSubPath (x, y - a * 0.2f); p.lineTo (x + w * 0.75f, y - a * 0.4f); p.quadraticTo (x + w * 0.92f, y - a * 0.5f, x + w, y - a); p.lineTo (x + w, y + a); p.quadraticTo (x + w * 0.92f, y + a * 0.5f, x + w * 0.75f, y + a * 0.4f); p.lineTo (x, y + a * 0.2f); p.closeSubPath(); break;
            case eChoir: wave ([] (float t) { auto b = [t] (float c, float q) { const float d = (t - c) / q; return std::exp (-d * d); }; return 1.7f * (b (0.18f, 0.09f) + 0.7f * b (0.42f, 0.07f) + 0.4f * b (0.72f, 0.07f)) - 0.9f; }); break;
            case eFlame: for (int i = 0; i < 4; ++i) { p.addRectangle (R (11, 11).withCentre ({ x + w * (0.14f + 0.24f * (float) i), y })); if (i < 3) { p.startNewSubPath (x + w * (0.14f + 0.24f * (float) i) + 6, y); p.lineTo (x + w * (0.38f + 0.24f * (float) i) - 6, y); } } break;
            case eIdol: wave ([] (float t) { const float q = std::fmod (t * 3, 1.0f); return 0.85f - 1.7f * q; }); break;
            case eLegion: for (int j = 0; j < 4; ++j) for (int i = 0; i < 10; ++i) { const P2 c (x + w * ((float) i + 0.5f) / 10, y + a * 1.8f * (((float) j + 0.5f) / 4 - 0.5f)); if ((i * 7 + j * 3) % 4 == 0) p.addRectangle (R (6, 6).withCentre (c)); else p.addEllipse (R (5, 5).withCentre (c)); } break;
            case eGeiger: { p.startNewSubPath (x, y + a * 0.6f); float q = x; for (int i = 0; i < 9; ++i) { q += w * (0.04f + 0.12f * md::hash01 (7, (std::uint32_t) i)); if (q > x + w - 3) break; p.lineTo (q, y + a * 0.6f); p.lineTo (q + 1.5f, y - a * (0.3f + 0.7f * md::hash01 (8, (std::uint32_t) i))); p.lineTo (q + 3, y + a * 0.6f); } p.lineTo (x + w, y + a * 0.6f); } break;
            case eNoise: wave ([] (float t) { const float a = md::hash01 (11, (std::uint32_t) (t * 80)), b = md::hash01 (12, (std::uint32_t) (t * 80)); return (a - b) * (0.45f + 0.55f * std::sin (3.14159f * t)) * 1.3f; }); break;
            default: wave ([pi2] (float t) { return std::exp (-2.6f * t) * std::sin (pi2 * 11 * t); }); break;
        }
        g.setColour (k); g.strokePath (p, juce::PathStrokeType (1.4f));
    }
    struct EnginePicker : juce::Component
    {
        EnginePicker (Host& x, int l) : h (x), layer (l), sel (h.engineOf (l)) { setWantsKeyboardFocus (true); setBounds (0, 0, Window::kW, h.root != nullptr ? h.root->getHeight() : Window::kH); setTitle ("Choose an engine"); }
        Host& h; int layer, sel; R box() const { return R (212, 200, 856, 360); }
        static constexpr int kCells = 15, kAcross = 5; R cell (int i) const { const auto b = box(); return { b.getX() + 14 + 166.0f * (float) (i % kAcross), b.getY() + 46 + 100.0f * (float) (i / kAcross), 163, 96 }; }   // room for the engines to come
        void paint (G& g) override
        {
            g.fillAll (col (0x000000, 0.55f)); const auto b = box(); g.setColour (col (T().panel)); g.fillPath (tile (b)); g.setColour (col (T().accent, 0.8f)); g.strokePath (tile (b), juce::PathStrokeType (1.2f)); text (g, "Layer " + Str (layer + 1), R (b.getX() + 16, b.getY() + 12, 200, 22), fell (20), col (T().text)); text (g, "Arrows and Enter, or 1 to 0, -, = and N. Escape closes.", R (b.getRight() - 316, b.getY() + 14, 300, 18), plex (11), col (T().muted), Just::centredRight);
            for (int i = 0; i < kCells; ++i)
            {
                const auto r = cell (i); if (i > kEngines) { g.setColour (col (T().line, 0.35f)); g.strokePath (tile (r.reduced (0.5f), 4), juce::PathStrokeType (1)); continue; } const bool o = i == sel; g.setColour (col (T().inset)); g.fillPath (tile (r, 4)); if (o) { g.setColour (tinted (i < kEngines ? kEngineTint[i] : Scr().accent).withAlpha (0.28f)); g.fillPath (tile (r, 4)); } g.setColour (o ? tinted (i < kEngines ? kEngineTint[i] : Scr().accent) : col (T().line2)); g.strokePath (tile (r.reduced (0.5f), 4), juce::PathStrokeType (o ? 1.4f : 1.0f)); const Col ink = col (&T() == &kLight ? Scr().text : T().text);
                if (i == kEngines) { text (g, "Empty layer", r, plex (13, 1), col (Scr().text2), Just::centred); continue; } text (g, names::engine[i], R (r.getX() + 12, r.getY() + 8, 110, 20), fell (17), ink); { const Col tint_ = col (kEngineTint[i]); g.setGradientFill (juce::ColourGradient (tint_.withAlpha (0.16f), r.getCentreX(), r.getBottom() - 22, tint_.withAlpha (0.0f), r.getCentreX(), r.getY(), true)); g.fillPath (tile (r, 4)); } g.setColour (col (kEngineTint[i])); g.fillEllipse (R (7, 7).withCentre ({ r.getX() + 6.5f, r.getY() + 18 })); text (g, kEngineKind[i], R (r.getX() + 12, r.getBottom() - 17, r.getWidth() - 20, 14), plex (11), col (Scr().muted), Just::centredRight); enginePicture (g, R (r.getX() + 14, r.getY() + 32, r.getWidth() - 28, 44), i, col (kEngineTint[i]));
            }
        }
        void done (int e) { juce::Component::SafePointer<juce::Component> p (getParentComponent()); auto* hp = &h; const int l = layer; juce::MessageManager::callAsync ([p, e, hp, l] { if (p == nullptr) return; if (e >= 0) hp->setEngine (l, e); if (auto* w = dynamic_cast<Window*> (p.getComponent())) w->picker.reset(); }); }      // the window may be closed by now
        int at (P2 q) const { for (int i = 0; i <= kEngines; ++i) if (cell (i).contains (q)) return i; return -1; }
        void mouseMove (const juce::MouseEvent& e) override { const int i = at (e.position); if (i >= 0 && i != sel) { sel = i; repaint(); } }
        void mouseUp (const juce::MouseEvent& e) override { const int i = at (e.position); if (i >= 0) done (i); else if (! box().contains (e.position)) done (-1); }
        bool keyPressed (const juce::KeyPress& k) override
        {
            using K = juce::KeyPress; if (k.isKeyCode (K::escapeKey)) { done (-1); return true; } if (k.isKeyCode (K::returnKey)) { done (sel); return true; } const int c = k.getTextCharacter(); if (c >= '0' && c <= '9') { done (c == '0' ? 9 : c - '1'); return true; } if (c == '-') { done (eLegion); return true; } if (c == '=') { done (eGeiger); return true; } if (c == 'n' || c == 'N') { done (eNoise); return true; } if (c == ' ') return false;
            const int d = k.isKeyCode (K::rightKey) ? 1 : k.isKeyCode (K::leftKey) ? -1 : k.isKeyCode (K::downKey) ? kAcross : k.isKeyCode (K::upKey) ? -kAcross : 0; if (d == 0) return false; sel = juce::jlimit (0, (int) kEngines, sel + d); repaint(); return true;
        }
    };
    // ---- the dark theme's picker: an ink wheel, the thirteen sources clockwise from the top, the chosen one's toy in the middle
    struct InkWheel : juce::Component, private juce::Timer
    {
        InkWheel (Host& x, int l) : h (x), layer (l), sel (h.engineOf (l)), seed (juce::Random::getSystemRandom().nextInt64()) { setWantsKeyboardFocus (true); setBounds (0, 0, Window::kW, h.root != nullptr ? h.root->getHeight() : Window::kH); setTitle ("Choose an engine"); startTimerHz (30); }
        Host& h; int layer, sel; juce::int64 seed; std::vector<std::uint32_t> buf; juce::Image blot; double opened = Host::nowMs();
        static constexpr float kOuter = 286, kInner = 137;
        P2 mid() const { return { (float) Window::kW * 0.5f, (float) getHeight() * 0.5f + 14 }; }
        static float turn (int i) { return 6.2831853f * (float) i / (float) kEngines; }
        P2 polar (float radius, float a) const { const auto c = mid(); return { c.x + radius * std::sin (a), c.y - radius * std::cos (a) }; }
        R emptyKey() const { return R (150, 26).withCentre ({ mid().x, mid().y + kOuter + 44 }); }
        juce::Path wedge (int i) const { const float half = turn (1) * 0.5f - 0.012f; juce::Path p; const auto c = mid(); p.addCentredArc (c.x, c.y, kOuter - 16, kOuter - 16, 0, turn (i) - half, turn (i) + half, true); p.addCentredArc (c.x, c.y, kInner + 14, kInner + 14, 0, turn (i) + half, turn (i) - half, false); p.closeSubPath(); return p; }
        void makeBlot()      // ink thrown from the middle: a ragged ring, long points and drops, different every time
        {
            blot = juce::Image (juce::Image::ARGB, 880, 880, true); juce::Graphics q (blot); juce::Random rnd (seed); const P2 c (440, 440); q.setColour (col (0x07040a, 0.96f));
            juce::Path p; for (int i = 0; i <= 220; ++i) { const float a = 6.2831853f * (float) (i % 220) / 220; float rr = kOuter + 6 + rnd.nextFloat() * 16; if (i % 7 == 3) rr += rnd.nextFloat() * rnd.nextFloat() * 120; const P2 v (c.x + rr * std::sin (a), c.y - rr * std::cos (a)); if (i == 0) p.startNewSubPath (v); else p.lineTo (v); } p.closeSubPath(); q.fillPath (p);
            for (int i = 0; i < 90; ++i) { const float a = rnd.nextFloat() * 6.2831853f, rr = kOuter + 14 + rnd.nextFloat() * rnd.nextFloat() * 130, d = 1.5f + rnd.nextFloat() * rnd.nextFloat() * 14; q.fillEllipse (R (d, d).withCentre ({ c.x + rr * std::sin (a), c.y - rr * std::cos (a) })); }
        }
        void paint (G& g) override
        {
            g.fillAll (col (0x120a18, 0.82f)); if (blot.isNull()) makeBlot(); const auto c = mid(); const float grown = juce::jlimit (0.0f, 1.0f, (float) (Host::nowMs() - opened) / 220);
            g.drawImageTransformed (blot, juce::AffineTransform::translation (-440, -440).scaled (0.7f + 0.3f * grown).translated (c.x, c.y));
            const Col gold = col (T().gold), bone = col (T().text);
            text (g, "Sources", R (c.x - 150, c.y - kOuter - 74, 300, 24), fell (21).withExtraKerningFactor (0.2f), gold, Just::centred); diamondRule (g, c.x - 120, c.x + 120, c.y - kOuter - 40);
            g.setColour (col (0x0e1110)); g.fillEllipse (R (2 * kOuter, 2 * kOuter).withCentre (c)); g.setColour (gold.withAlpha (0.75f)); g.drawEllipse (R (2 * kOuter, 2 * kOuter).withCentre (c), 1.2f); g.drawEllipse (R (2 * kInner, 2 * kInner).withCentre (c), 1.6f);
            for (int i = 0; i < kEngines; ++i)
            {
                const bool o = i == sel; const auto p = wedge (i); g.setColour (o ? bone : col (0x161a18)); g.fillPath (p); g.setColour (gold.withAlpha (0.35f)); g.strokePath (p, juce::PathStrokeType (1));
                const Col ink = o ? col (0x17121d) : bone; const auto at = polar ((kOuter + kInner) * 0.5f, turn (i)); enginePicture (g, R (46, 34).withCentre ({ at.x, at.y - 10 }), i, ink); text (g, names::engine[i], R (90, 18).withCentre ({ at.x, at.y + 22 }), fell (15), ink, Just::centred);
                diamond (g, polar (kOuter, turn (i)), 4.5f, col (kEngineTint[i]), col (kEngineTint[i]));
            }
            const bool in = sel < kEngines;
            { toys::Live v; v.time = Host::nowMs() * 0.001; for (auto& d : v.dial) d = 0.5f; v.hitAge = 10; const int w = 360, hh = 300; buf.assign ((size_t) (w * hh), 0u); toys::draw (sel, v, kEngineTint[in ? sel : 0], buf.data(), w, hh);
              juce::Image img (juce::Image::ARGB, w, hh, true, juce::SoftwareImageType()); { juce::Image::BitmapData px (img, juce::Image::BitmapData::writeOnly); for (int y = 0; y < hh; ++y) std::memcpy (px.getLinePointer (y), buf.data() + (size_t) y * (size_t) w, (size_t) w * 4); } g.drawImage (img, R (180, 150).withCentre ({ c.x, c.y - 40 })); }
            text (g, in ? kEngineKind[sel] : "", R (c.x - 100, c.y + 36, 200, 16), fell (13).withExtraKerningFactor (0.2f), gold, Just::centred);
            text (g, in ? names::engine[sel] : "Empty layer", R (c.x - 110, c.y + 52, 220, 36), fell (32), bone, Just::centred); diamondRule (g, c.x - 80, c.x + 80, c.y + 96, 0.6f);
            const auto e = emptyKey(); g.setColour (sel == kEngines ? bone : col (0x141614)); g.fillPath (cut (e, 6)); g.setColour (gold.withAlpha (0.65f)); g.strokePath (cut (e, 6), juce::PathStrokeType (1)); text (g, "Empty layer", e, fell (14), sel == kEngines ? col (0x17121d) : bone, Just::centred);
            text (g, "Layer " + Str (layer + 1) + ".  Click a source.  Keys 1 to 0, -, = and N.  Escape closes.", R (c.x - 300, e.getBottom() + 8, 600, 18), fellItalic (13), col (T().muted), Just::centred);
        }
        void timerCallback() override { repaint (R (2 * (kOuter + 160), 2 * (kOuter + 160)).withCentre (mid()).toNearestInt()); }
        int at (P2 q) const { if (emptyKey().contains (q)) return kEngines; const auto c = mid(); const float d = q.getDistanceFrom (c); if (d < kInner || d > kOuter + 10) return -1; const float a = std::atan2 (q.x - c.x, c.y - q.y); return ((int) std::floor (a / turn (1) + 0.5f) + 2 * kEngines) % kEngines; }
        void done (int e) { juce::Component::SafePointer<juce::Component> p (getParentComponent()); auto* hp = &h; const int l = layer; juce::MessageManager::callAsync ([p, e, hp, l] { if (p == nullptr) return; if (e >= 0) hp->setEngine (l, e); if (auto* w = dynamic_cast<Window*> (p.getComponent())) w->picker.reset(); }); }
        void mouseMove (const juce::MouseEvent& e) override { const int i = at (e.position); if (i >= 0 && i != sel) { sel = i; repaint(); } }
        void mouseDrag (const juce::MouseEvent& e) override { mouseMove (e); }
        void mouseUp (const juce::MouseEvent& e) override { const int i = at (e.position); if (i >= 0) done (i); else if (e.position.getDistanceFrom (mid()) > kOuter + 10) done (-1); }
        bool keyPressed (const juce::KeyPress& k) override
        {
            using K = juce::KeyPress; if (k.isKeyCode (K::escapeKey)) { done (-1); return true; } if (k.isKeyCode (K::returnKey)) { done (sel); return true; } const int ch = k.getTextCharacter(); if (ch >= '0' && ch <= '9') { done (ch == '0' ? 9 : ch - '1'); return true; } if (ch == '-') { done (eLegion); return true; } if (ch == '=') { done (eGeiger); return true; } if (ch == 'n' || ch == 'N') { done (eNoise); return true; } if (ch == ' ') return false;
            const int d = k.isKeyCode (K::rightKey) || k.isKeyCode (K::downKey) ? 1 : k.isKeyCode (K::leftKey) || k.isKeyCode (K::upKey) ? -1 : 0; if (d == 0) return false; sel = (sel + d + kEngines + 1) % (kEngines + 1); repaint(); return true;
        }
    };
    void openEnginePicker (Host& h, juce::Component&, int layer)
    {
        if (auto* w = dynamic_cast<Window*> (h.root)) { if (grimoire()) w->picker = std::make_unique<InkWheel> (h, layer); else w->picker = std::make_unique<EnginePicker> (h, layer); w->addAndMakeVisible (*w->picker); w->picker->grabKeyboardFocus(); }
    }

    //========================================================================== the host's window
    static CabalProcessor& dressed (CabalProcessor& p) { wear (savedLight()); return p; }
    void Editor::theme (bool light) { saveLight (light); wear (light); rebuild(); }
    void Editor::rebuild()                                                                  // a new window in the theme worn now, with the same page and tabs open
    {
        keep(); front.reset(); w.reset(); w = std::make_unique<Window> (pr); addAndMakeVisible (*w); restore(); show();
    }
    void Editor::keep()                                                                     // what is open: the page, the layer, the tie and every panel's tab
    {
        const auto& h = w->h; auto& v = pr.view; v.kept = true; v.page = h.page; v.layer = h.layer; v.tie = h.tie; v.row = h.row; v.touched = h.touched; v.input = h.onInput; v.tabs.clear(); for (auto& q : w->page) for (auto& c : q->parts) if (auto* z = dynamic_cast<Panel*> (c.get())) v.tabs.push_back (z->cur);
    }
    void Editor::restore()
    {
        const auto v = pr.view; if (! v.kept) return; auto& h = w->h; h.look (v.layer, v.tie); if (v.input) h.lookInput(); h.row = v.row; h.touched = v.touched; size_t i = 0; for (auto& q : w->page) for (auto& c : q->parts) if (auto* z = dynamic_cast<Panel*> (c.get()); z != nullptr && i < v.tabs.size()) { z->cur = v.tabs[i++]; if (z->onTab) z->onTab (z->cur); } w->go (v.page); if (v.page == 0) w->page[0]->make();
    }
    Editor::Editor (CabalProcessor& p) : juce::AudioProcessorEditor (&p), pr (p), w (std::make_unique<Window> (dressed (p)))
    {
        const float s = juce::jlimit (0.75f, 2.0f, p.uiScale); addAndMakeVisible (*w); setResizable (true, true); fit (s); ready = true; pr.windowUp = true; restore(); show(); startTimerHz (10);
    }
    void Editor::fit (float s)      // the editor takes the window's shape, at this scale (0: the scale it has)
    {
        if (s <= 0) s = juce::jlimit (0.75f, 2.0f, pr.uiScale); const int H = front != nullptr ? Window::kH : Window::heightFor (pr); setResizeLimits (Window::kW * 3 / 4, H * 3 / 4, Window::kW * 2, H * 2); if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) Window::kW / H); setSize (juce::roundToInt (Window::kW * s), juce::roundToInt ((float) H * s));
    }
    Editor::~Editor() { stopTimer(); front.reset(); keep(); pr.windowUp = false; }
    void Editor::show()
    {
        const bool impact = ! kFxBuild && pr.impact().on(); engraved = ! impact; const float s = juce::jlimit (0.75f, 2.0f, pr.uiScale); juce::Component::SafePointer<Editor> safe (this);
        if (impact && front == nullptr)
        {
            front = makeImpactView (pr, [safe] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) { safe->pr.impact().setOn (false); safe->show(); } }); },
                                    [safe] (bool light) { juce::MessageManager::callAsync ([safe, light] { if (safe != nullptr) safe->theme (light); }); });
            front->setLookAndFeel (&skin()); addAndMakeVisible (*front);
        }
        if (! impact) front.reset();
        w->setVisible (! impact); fit (s); resized();
    }
    void Editor::timerCallback() { if ((front != nullptr) != (! kFxBuild && pr.impact().on())) show(); }      // a project, a host's preset or the Workshop's own key
    void Editor::resized() { const float s = (float) getWidth() / (float) Window::kW; w->setTransform (juce::AffineTransform::scale (s)); if (front != nullptr) front->setTransform (juce::AffineTransform::scale (s)); if (ready) pr.uiScale = s; }
    juce::AudioProcessorEditor* makeWindow (CabalProcessor& p) { return new Editor (p); }
}
