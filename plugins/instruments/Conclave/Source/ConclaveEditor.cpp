#include "ConclaveEditor.h"

namespace cnc::ui
{
    struct Skin : juce::LookAndFeel_V4
    {
        Skin() { dress(); }
        void dress()
        {
            using P = juce::PopupMenu; using E = juce::TextEditor; setColour (P::backgroundColourId, col (T().tabClosed)); setColour (P::textColourId, col (T().text)); setColour (P::headerTextColourId, col (T().muted)); setColour (P::highlightedBackgroundColourId, col (T().accent, 0.28f)); setColour (P::highlightedTextColourId, col (T().text));
            setColour (E::backgroundColourId, col (T().inset)); setColour (E::textColourId, col (kDark.text)); setColour (E::highlightColourId, col (kDark.accent, 0.4f)); setColour (E::highlightedTextColourId, col (kDark.text)); setColour (E::outlineColourId, col (T().line2)); setColour (E::focusedOutlineColourId, col (T().accent)); setColour (juce::CaretComponent::caretColourId, col (kDark.value));
        }
        juce::Font getPopupMenuFont() override { return plex (12.5f, 1); }
        void drawPopupMenuBackground (G& g, int w, int hh) override { g.fillAll (col (T().tabClosed)); g.setColour (col (T().panelLine)); g.drawRect (0, 0, w, hh); }
        int getPopupMenuBorderSize() override { return 3; }
    };
    static Skin& skin() { static Skin s; return s; }
    static void wear (bool light) { setLight (light); skin().dress(); }

    static const char* const kPageName[6] = { "Spirits", "Ties", "Crypt", "Forces", "Rites", "Grimoire" };
    static const char* const kPageSub[6] = { "voice", "routing", "effects", "modulation", "sequence", "presets" };
    static const float kPageX[6] = { 176, 249, 302, 370, 446, 509 }, kPageW[6] = { 71, 51, 66, 74, 61, 94 };

    struct PageKey : Ctl
    {
        PageKey (Host& x, int n, std::function<void()> f) : Ctl (x), i (n), go (std::move (f)) { setWantsKeyboardFocus (true); setTitle (kPageName[n]); } int i; std::function<void()> go;
        void paint (G& g) override
        {
            const auto r = getLocalBounds().toFloat(); const bool o = h.page == i; if (o) { g.setColour (col (T().accent)); g.fillPath (cut (r, 4)); } ring (g, r); const Col k = o ? inkOn (col (T().accent)) : col (hot ? T().text : T().text2);
            snug (Str (kPageName[i]).toUpperCase(), fell (13.6f), r.getWidth()); text (g, Str (kPageName[i]).toUpperCase(), R (-6, 5, r.getWidth() + 12, 17), fell (13.6f), k, Just::centred); text (g, kPageSub[i], R (-4, 20, r.getWidth() + 8, 13), plex (10.5f), o ? k : col (T().muted), Just::centred);
        }
        void mouseUp (const juce::MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition()) && ! e.mods.isPopupMenu()) go(); } void heldOver() override { go(); } bool keyPressed (const juce::KeyPress& k) override { if (! k.isKeyCode (juce::KeyPress::returnKey)) return false; go(); return true; }
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override { return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::radioButton, juce::AccessibilityActions().addAction (juce::AccessibilityActionType::press, [this] { go(); })); }
    };
    struct PresetField : Ctl
    {
        PresetField (Host& x) : Ctl (x) { setWantsKeyboardFocus (true); setTitle ("Preset"); tip = "Click for the list, arrows step through the presets."; }
        Str was; Str name() const { const int i = h.p.getPresetIndex(); return i >= 0 && i < h.p.numPresets() ? h.p.presetName (i) : Str ("No preset"); }
        void tick() override { const Str n = name() + (h.p.presetIsEdited() ? "*" : ""); if (n != was) { was = n; repaint(); } }
        void paint (G& g) override
        {
            const auto r = getLocalBounds().toFloat(); g.setColour (col (T().inset)); g.fillPath (cut (r.reduced (0.5f), 4)); g.setColour (col (T().line2)); g.strokePath (cut (r.reduced (0.5f), 4), juce::PathStrokeType (1)); ring (g, r);
            for (int i = 0; i < 4; ++i) { g.setColour (col (i == 3 ? kDark.accent : kDark.text2)); juce::Path b; const float x = 12 + 4.0f * (float) i; b.addLineSegment ({ x, 10, x + (i == 3 ? 3.0f : 0.0f), 24 }, 1.8f); g.fillPath (b); }
            g.setColour (col (kDark.line)); g.fillRect (R (34, 6, 1, r.getHeight() - 12)); text (g, name(), R (44, 3, r.getWidth() - 110, 16), fell (14), col (kDark.text)); const int i = h.p.getPresetIndex(); text (g, Str (h.p.isUserPreset (i) ? "Yours" : "Factory") + (h.p.presetIsEdited() ? ", changed" : ""), R (44, 18, r.getWidth() - 110, 13), plex (10.5f), col (kDark.muted));
            for (int k = 0; k < 2; ++k) { const float x = r.getRight() - 44 + 28.0f * (float) k, d = k == 0 ? -1.0f : 1.0f, y = r.getCentreY(); juce::Path a; a.startNewSubPath (x - 3 * d, y - 6); a.lineTo (x + 3 * d, y); a.lineTo (x - 3 * d, y + 6); g.setColour (col (kDark.text)); g.strokePath (a, juce::PathStrokeType (1.7f)); }
        }
        void step (int d) { const int n = h.p.numPresets(); if (n > 0) { h.p.applyPreset (((h.p.getPresetIndex() + d) % n + n) % n); h.remake(); } }
        void mouseUp (const juce::MouseEvent& e) override
        {
            const int x = getWidth() - e.x; if (x < 30) { step (1); return; } if (x < 58) { step (-1); return; } juce::PopupMenu m; for (int i = 0; i < h.p.numPresets(); ++i) m.addItem (h.p.presetName (i), true, i == h.p.getPresetIndex(), [this, i] { h.p.applyPreset (i); h.remake(); });
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withParentComponent (h.root).withMinimumWidth (getWidth()));
        }
        bool keyPressed (const juce::KeyPress& k) override { if (k.isKeyCode (juce::KeyPress::rightKey)) { step (1); return true; } if (k.isKeyCode (juce::KeyPress::leftKey)) { step (-1); return true; } return false; }
    };

    Window::Window (ConclaveProcessor& p) : h (p), worn (&T())
    {
        setOpaque (true); setSize (kW, kH); setLookAndFeel (&skin()); h.root = this; h.goTo = [this] (int i) { go (i); }; h.v = {}; p.copyView (h.v);
        page = { makeSpirits (h), makeTies (h), makeCrypt (h), makeForces (h), makeRites (h), makeGrimoire (h) }; for (auto& q : page) { q->setBounds (0, 0, kW, kH); q->setInterceptsMouseClicks (false, true); addChildComponent (*q); }
        head = std::make_unique<Page> (h); head->setBounds (0, 0, kW, 46); head->setInterceptsMouseClicks (false, true); addAndMakeVisible (*head); auto& t = *head;
        for (int i = 0; i < 6; ++i) t.add<PageKey> (R (kPageX[i], 6, kPageW[i], 35), i, [this, i] { go (i); });
        auto& pl = t.add<Button> (R (608, 9, 34, 29), "Play", [this] { if (! h.p.gestureReady()) { h.status = "The gesture engine is still being built."; return; } h.p.playGesture (true); }); pl.enabled = [this] { return h.p.gestureReady(); }; pl.icon = [] (G& g, R r, Col k) { juce::Path q; q.addTriangle (r.getCentreX() - 4, r.getCentreY() - 6, r.getCentreX() - 4, r.getCentreY() + 6, r.getCentreX() + 7, r.getCentreY()); g.setColour (k); g.fillPath (q); }; pl.tip = "Play the gesture drawn on Rites.";
        t.add<PresetField> (R (648, 7, 274, 33));
        auto& sv = t.add<Button> (R (927, 8, 40, 30), "SAVE", [this] { go (5); if (auto* q = dynamic_cast<Panel*> (page[5]->parts[2].get())) q->open (2); h.status = "Give the sound a name and save it."; }); sv.px = 10.5f; sv.tip = "Save the sound as a preset of your own.";
        auto& sd = t.add<Button> (R (974, 8, 20, 30), "A", [this] { h.p.switchSide(); h.status = h.p.side() == 0 ? "This is A." : "This is B."; }); sd.setTitle ("A or B"); sd.on = [this] { return h.p.side() == 1; }; sd.tip = "Two versions of the whole sound: click to change to the other. B starts as a copy of A."; sd.icon = [this] (G& g, R r, Col k) { text (g, h.p.side() == 0 ? "A" : "B", r, plex (13, 2), k, Just::centred); };
        for (int i = 0; i < 2; ++i) { auto& u = t.add<Button> (R (1000.0f + 23.0f * (float) i, 8, 20, 30), i == 0 ? "Undo" : "Redo", [this, i] { step (i == 0); }); u.enabled = [this, i] { return i == 0 ? h.p.canUndo() : h.p.canRedo(); }; u.tip = i == 0 ? "Undo the last change." : "Redo what was undone."; u.icon = [i] (G& g, R r, Col k) { const float d = i == 0 ? 1.0f : -1.0f, x = r.getCentreX(), y = r.getCentreY(); juce::Path q; q.startNewSubPath (x - 6 * d, y - 2); q.lineTo (x + 2 * d, y - 2); q.quadraticTo (x + 6 * d, y - 2, x + 6 * d, y + 2); q.quadraticTo (x + 6 * d, y + 6, x + 2 * d, y + 6); q.lineTo (x - 2 * d, y + 6); q.startNewSubPath (x - 2 * d, y - 6); q.lineTo (x - 6 * d, y - 2); q.lineTo (x - 2 * d, y + 2); g.setColour (k); g.strokePath (q, juce::PathStrokeType (1.5f)); }; }
        t.add<Quiet> (R (1050, 5, 50, 34), glob (uVoices), "Voices", col (T().value)).tip = "Voices sounding, of the most allowed."; if (auto* q = dynamic_cast<Quiet*> (t.parts.back().get())) { q->last = true; q->fmt = [this] (float v) { return Str (h.sounding ? h.v.voices : 0) + " / " + Str (juce::roundToInt (v)); }; }
        auto& k = t.add<Knob> (R (1178 - 34, 0, 68, 46), pMain, "", col (T().value)); k.rad = 13; k.setBounds (1151, 1, 34, 44);
        auto& mainV = t.add<Quiet> (R (1185, 6, 48, 34), pMain, "Main", col (T().value)); mainV.last = true;
        auto& mn = t.add<Button> (R (1250, 8, 24, 30), "Menu", [this]
        {
            juce::PopupMenu m, z; for (int s : { 75, 100, 125, 150, 175, 200 }) z.addItem (Str (s) + " %", true, std::abs (h.p.uiScale - (float) s / 100) < 0.02f, [this, s] { if (auto* e = findParentComponentOfClass<Editor>()) e->setSize (kW * s / 100, kH * s / 100); }); m.addSubMenu ("Window size", z); m.addItem (h.p.side() == 0 ? "Copy A to B" : "Copy B to A", [this] { h.p.copySide(); }); m.addSeparator(); m.addItem ("Light theme", true, &T() == &kLight, [this] { juce::Component::SafePointer<Editor> e (findParentComponentOfClass<Editor>()); juce::MessageManager::callAsync ([e] { if (e) e->theme (&T() != &kLight); }); }); m.showMenuAsync (juce::PopupMenu::Options().withParentComponent (this).withTargetScreenArea (localAreaToGlobal (juce::Rectangle<int> (1240, 40, 30, 2))));
        }); mn.icon = [] (G& g, R r, Col c) { g.setColour (c); for (int i = -1; i < 2; ++i) g.fillRect (R (r.getCentreX() - 5.5f, r.getCentreY() - 0.8f + 5.0f * (float) i, 11, 1.6f)); };
        for (auto& c : t.parts) c->tick(); page[0]->setVisible (true); for (auto& q : page) q->make(); h.p.engine().show (0, 0); startTimerHz (30);
    }
    Window::~Window() { stopTimer(); h.p.keys.allNotesOff (0); setLookAndFeel (nullptr); }
    void Window::go (int i)
    {
        if (i == h.page) return; if (isShowing() && Host::moves()) { old = {}; old = page[(size_t) h.page]->createComponentSnapshot ({ 0, 48, kW, 750 }, true, juce::jmin (1.0f, juce::Component::getApproximateScaleFactorForComponent (this))); oldAt = Host::nowMs(); }
        h.page = i; for (int k = 0; k < 6; ++k) page[(size_t) k]->setVisible (k == i); page[(size_t) i]->make(); h.status = Str (kPageName[i]) + ": " + kPageSub[i] + "."; for (auto& c : head->parts) c->repaint();
    }
    void Window::mouseUp (const juce::MouseEvent&) { picker.reset(); }
    void Window::step (bool back) { const bool did = back ? h.p.undo() : h.p.redo(); h.status = did ? (back ? "Undone." : "Done again.") : back ? "There is nothing to undo." : "There is nothing to redo."; }
    bool Window::keyPressed (const juce::KeyPress& k)
    {
        const auto m = k.getModifiers(); if (! m.isCommandDown()) return false; const int c = juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) k.getKeyCode());
        if (c == 'z') { step (! m.isShiftDown()); return true; } if (c == 'y') { step (false); return true; } if (c == 'c') { h.p.copySound(); h.status = "The whole sound is copied as text."; return true; } if (c == 'v') { if (h.p.pasteSound()) h.status = "The sound from the clipboard is here."; return true; } return false;
    }
    bool Window::isInterestedInFileDrag (const juce::StringArray& f) { for (const auto& p : f) if (h.p.readsFile (p)) return true; return false; }
    void Window::filesDropped (const juce::StringArray& f, int x, int y) { if (h.page == 0 && y >= 50 && y < 110) h.look (juce::jlimit (0, kLayers - 1, (int) (((float) x - 8) / 158.5f)), h.tie); h.p.importSounds (f, h.layer); }   // on a layer's card: that layer; anywhere else: the chosen one

    void Window::tick()
    {
        if (worn != &T()) { if (auto* e = findParentComponentOfClass<Editor>()) { worn = &T(); juce::Component::SafePointer<Editor> s (e); juce::MessageManager::callAsync ([s] { if (s) s->rebuild(); }); return; } }      // another window of this plugin changed the theme
        if (! old.isNull()) { if (Host::nowMs() - oldAt > 120) old = {}; repaint (0, 48, kW, 750); }
        h.p.copyView (h.v); bool any = h.v.voices > 0; float m[8]; h.p.copyMeters (m); for (int c = 0; c < 2; ++c) { const float t = juce::jmax (m[c], met[(size_t) c] * 0.926f); if (std::abs (t - met[(size_t) c]) > 1e-4f) { met[(size_t) c] = t; repaint (1233, 4, 14, 38); } any = any || m[c] > 1e-4f; }
        quietTicks = any ? 0 : quietTicks + 1; h.sounding = quietTicks < 120;               // the pictures stand still four seconds after silence
        ++h.beat; if (h.dragSrc > 0 && h.dragOver != nullptr && ++h.dragHeld == 15) if (auto* o = dynamic_cast<Ctl*> (h.dragOver.getComponent())) { o->heldOver(); repaint(); }
        if (h.dragSrc > 0 && h.dragOver != nullptr && h.dragHeld < 16) h.dragOver->repaint();
        if (const auto m2 = h.p.takeMessage(); m2.isNotEmpty()) h.status = m2; if (const int n = h.p.generation(); n != built) { built = n; h.rebuild = true; }
        if (h.rebuild && ! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown())      // never while something is being dragged: the drag would lose its control
        {
            h.rebuild = false; page[(size_t) h.page]->make();
        }
        page[(size_t) h.page]->tick(); head->tick();
        const std::array<int, 6> now { h.sounding ? h.v.voices : 0, juce::roundToInt (h.v.cpu * 100), juce::roundToInt (h.p.uiScale * 100), 0, 0, 0 }; if (now != readout) { readout = now; repaint (1050, 0, 104, 46); repaint (1100, 800, 180, 20); for (auto& c : head->parts) if (dynamic_cast<Quiet*> (c.get())) c->repaint(); }
        if (h.status != lastStatus) { lastStatus = h.status; repaint (0, 800, 1100, 20); }
    }

    void Window::paint (G& g)
    {
        began = Host::nowMs(); auto seen = [&g] (int x, int y, int w, int hh) { return g.clipRegionIntersects ({ x, y, w, hh }); };
        g.fillAll (col (T().bg)); g.setGradientFill (juce::ColourGradient (col (&T() == &kDark ? 0x241829 : 0xfbf7ec), 0, 0, col (T().bg), 0, 46, false)); g.fillRect (0, 0, kW, 46); g.setColour (col (T().gold, 0.6f)); g.fillRect (R (0, 45, (float) kW, 0.7f)); g.fillRect (R (0, 47, (float) kW, 0.5f));
        if (seen (0, 0, 175, 46)) {
        const P2 m (23, 23); g.setColour (col (T().text2)); g.drawEllipse (R (26, 26).withCentre (m), 1.3f); for (int l = 0; l < kLayers; ++l) { const float a = 0.785398f * (float) l; g.setColour (slotPage (l)); g.fillEllipse (R (4.4f, 4.4f).withCentre ({ m.x + 8 * std::sin (a), m.y - 8 * std::cos (a) })); }
        text (g, "CONCLAVE", R (43, 9, 132, 28), fell (21), col (T().text)); }
        if (seen (1102, 0, 42, 46)) {        text (g, Str (juce::roundToInt (h.v.cpu * 100)) + " %", R (1102, 6, 42, 17), plex (13, 1), col (T().text), Just::centred); text (g, "CPU", R (1102, 23, 42, 13), plex (11), col (T().muted), Just::centred); }
        if (seen (1233, 4, 14, 38)) for (int c = 0; c < 2; ++c) { const float db = juce::Decibels::gainToDecibels (met[(size_t) c], -60.0f), l = (db + 60) / 60; for (int i = 0; i < 12; ++i) { g.setColour (l * 12 > (float) i + 0.2f ? col (i > 10 ? T().mute : T().meter, 0.9f) : col (T().line)); g.fillRect (R (1235 + 5.0f * (float) c, 38 - 2.8f * (float) i, 4, 2)); } }
        if (seen (0, 800, kW, 20)) { text (g, h.status, R (10, 801, 560, 17), plex (11), col (T().text2)); text (g, "AUDIO SUMMONER", R (540, 801, 200, 17), fell (12), col (T().muted), Just::centred); text (g, "1280 x 820, " + Str (juce::roundToInt (h.p.uiScale * 100)) + " %", R (1100, 801, 170, 17), plex (11), col (T().muted), Just::centredRight); }
    }
    void Window::paintOverChildren (G& g)
    {
        if (! old.isNull()) if (const float f = (float) (Host::nowMs() - oldAt) / 120; f < 1) { g.setOpacity (1 - juce::jmax (0.0f, f)); g.drawImage (old, R (0, 48, (float) kW, 750)); g.setOpacity (1); }      // the page just left fades over the new one
        spent += Host::nowMs() - began; if (++frames >= 30) { const double mean = spent / frames; if (mean > 10) h.slow = true; else if (mean < 4) h.slow = false; spent = 0; frames = 0; }      // over 10 ms a frame for a second: the displays go to half their rate
        if (h.dragSrc <= 0) return; const Col k = srcCol (h.dragSrc); if (h.dragDest >= 0 && h.dragOver != nullptr) { auto* o = h.dragOver.getComponent(); auto b = getLocalArea (o, o->getLocalBounds()).toFloat(); if (auto* kn = dynamic_cast<Knob*> (o)) b = R (2 * kn->rad + 18, 2 * kn->rad + 18).withCentre (getLocalPoint (o, kn->mid())); juce::Path p, d; if (dynamic_cast<Knob*> (o) != nullptr) p.addEllipse (b); else if (b.getWidth() < 250) p = cut (b.expanded (2), 3); const float l[] = { 5, 4 }; juce::PathStrokeType (1.6f).createDashedStroke (d, p, l, 2); g.setColour (k); g.fillPath (d); }
         const R r (h.dragAt.x + 10, h.dragAt.y - 10, 66, 20); halo (g, h.dragAt, 14, k, 0.9f); g.setColour (col (T().panel)); g.fillPath (cut (r, 3)); g.setColour (k); g.strokePath (cut (r, 3), juce::PathStrokeType (1.2f)); text (g, (h.dragMinus ? "- " : "") + srcName (h.dragSrc), r, plex (11.5f, 1), col (T().text), Just::centred);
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
            default: wave ([pi2] (float t) { return std::exp (-2.6f * t) * std::sin (pi2 * 11 * t); }); break;
        }
        g.setColour (k); g.strokePath (p, juce::PathStrokeType (1.4f));
    }
    struct EnginePicker : juce::Component
    {
        EnginePicker (Host& x, int l) : h (x), layer (l), sel (h.engineOf (l)) { setWantsKeyboardFocus (true); setBounds (0, 0, Window::kW, Window::kH); setTitle ("Choose an engine"); }
        Host& h; int layer, sel; R box() const { return R (212, 190, 856, 392); }
        static constexpr int kCells = 12; R cell (int i) const { const auto b = box(); return { b.getX() + 14 + 208.0f * (float) (i % 4), b.getY() + 46 + 100.0f * (float) (i / 4), 204, 96 }; }   // room for the engines to come
        void paint (G& g) override
        {
            g.fillAll (col (0x000000, 0.55f)); const auto b = box(); g.setColour (col (T().panel)); g.fillPath (cut (b)); g.setColour (col (T().accent, 0.8f)); g.strokePath (cut (b), juce::PathStrokeType (1.2f)); text (g, "Layer " + Str (layer + 1), R (b.getX() + 16, b.getY() + 12, 200, 22), fell (17), col (T().text)); text (g, "Arrows and Enter, or 1 to 0 and -. Escape closes.", R (b.getRight() - 316, b.getY() + 14, 300, 18), plex (11), col (T().muted), Just::centredRight);
            for (int i = 0; i < kCells; ++i)
            {
                const auto r = cell (i); if (i > kEngines) { g.setColour (col (T().line, 0.35f)); g.strokePath (cut (r.reduced (0.5f), 4), juce::PathStrokeType (1)); continue; } const bool o = i == sel; g.setColour (o ? col (T().accent, 0.2f) : col (T().inset)); g.fillPath (cut (r, 4)); g.setColour (o ? col (T().accent) : col (T().line2)); g.strokePath (cut (r.reduced (0.5f), 4), juce::PathStrokeType (o ? 1.4f : 1.0f)); const Col ink = col (&T() == &kLight ? kDark.text : T().text);
                if (i == kEngines) { text (g, "Empty layer", r, plex (13, 1), col (kDark.text2), Just::centred); continue; } text (g, names::engine[i], R (r.getX() + 12, r.getY() + 8, 110, 20), fell (15), ink); text (g, kEngineKind[i], R (r.getX() + 90, r.getY() + 10, 102, 16), plex (11.5f), col (kDark.muted), Just::centredRight); enginePicture (g, R (r.getX() + 14, r.getY() + 36, 176, 48), i, col (o ? kDark.text : kDark.text2));
            }
        }
        void done (int e) { auto* p = getParentComponent(); auto& hh = h; const int l = layer; juce::MessageManager::callAsync ([p, e, &hh, l] { if (e >= 0) hh.setEngine (l, e); if (auto* w = dynamic_cast<Window*> (p)) w->picker.reset(); }); }
        int at (P2 q) const { for (int i = 0; i <= kEngines; ++i) if (cell (i).contains (q)) return i; return -1; }
        void mouseMove (const juce::MouseEvent& e) override { const int i = at (e.position); if (i >= 0 && i != sel) { sel = i; repaint(); } }
        void mouseUp (const juce::MouseEvent& e) override { const int i = at (e.position); if (i >= 0) done (i); else if (! box().contains (e.position)) done (-1); }
        bool keyPressed (const juce::KeyPress& k) override
        {
            using K = juce::KeyPress; if (k.isKeyCode (K::escapeKey)) { done (-1); return true; } if (k.isKeyCode (K::returnKey)) { done (sel); return true; } const int c = k.getTextCharacter(); if (c >= '0' && c <= '9') { done (c == '0' ? 9 : c - '1'); return true; } if (c == '-') { done (eLegion); return true; } if (c == ' ') return false;
            const int d = k.isKeyCode (K::rightKey) ? 1 : k.isKeyCode (K::leftKey) ? -1 : k.isKeyCode (K::downKey) ? 4 : k.isKeyCode (K::upKey) ? -4 : 0; if (d == 0) return false; sel = juce::jlimit (0, (int) kEngines, sel + d); repaint(); return true;
        }
    };
    void openEnginePicker (Host& h, juce::Component&, int layer) { if (auto* w = dynamic_cast<Window*> (h.root)) { w->picker = std::make_unique<EnginePicker> (h, layer); w->addAndMakeVisible (*w->picker); w->picker->grabKeyboardFocus(); } }

    //========================================================================== the host's window
    static ConclaveProcessor& dressed (ConclaveProcessor& p) { wear (savedLight()); return p; }
    void Editor::theme (bool light) { saveLight (light); wear (light); rebuild(); }
    void Editor::rebuild()                                                                  // a new window in the theme worn now, with the same page and tabs open
    {
        const int pg = w->h.page, l = w->h.layer, t = w->h.tie, row = w->h.row, touched = w->h.touched; std::vector<int> open; for (auto& q : w->page) for (auto& c : q->parts) if (auto* z = dynamic_cast<Panel*> (c.get())) open.push_back (z->cur);
        w.reset(); w = std::make_unique<Window> (pr); addAndMakeVisible (*w); auto& h = w->h; h.look (l, t); h.row = row; h.touched = touched; size_t i = 0; for (auto& q : w->page) { for (auto& c : q->parts) if (auto* z = dynamic_cast<Panel*> (c.get()); z != nullptr && i < open.size()) { z->cur = open[i++]; if (z->onTab) z->onTab (z->cur); } } w->go (pg); if (pg == 0) w->page[0]->make(); resized();
    }
    Editor::Editor (ConclaveProcessor& p) : juce::AudioProcessorEditor (&p), pr (p), w (std::make_unique<Window> (dressed (p)))
    {
        const float s = juce::jlimit (0.75f, 2.0f, p.uiScale); addAndMakeVisible (*w); setResizable (true, true); setResizeLimits (Window::kW * 3 / 4, Window::kH * 3 / 4, Window::kW * 2, Window::kH * 2); if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) Window::kW / Window::kH); setSize (juce::roundToInt (Window::kW * s), juce::roundToInt (Window::kH * s)); ready = true; resized();
    }
    void Editor::resized() { const float s = (float) getWidth() / (float) Window::kW; w->setTransform (juce::AffineTransform::scale (s)); if (ready) pr.uiScale = s; }
    juce::AudioProcessorEditor* makeWindow (ConclaveProcessor& p) { return new Editor (p); }
}
