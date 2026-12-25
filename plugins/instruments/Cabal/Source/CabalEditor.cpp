#include "CabalEditor.h"

namespace cnc::ui
{
    struct Skin : juce::LookAndFeel_V4
    {
        Skin() { dress(); }
        void dress()
        {
            using P = juce::PopupMenu; using E = juce::TextEditor; setColour (P::backgroundColourId, col (T().tabClosed)); setColour (P::textColourId, col (T().text)); setColour (P::headerTextColourId, col (T().muted)); setColour (P::highlightedBackgroundColourId, col (T().sel, 0.35f)); setColour (P::highlightedTextColourId, col (T().text));
            setColour (E::backgroundColourId, col (T().inset)); setColour (E::textColourId, col (kDark.text)); setColour (E::highlightColourId, col (kDark.trace, 0.4f)); setColour (E::highlightedTextColourId, col (kDark.text)); setColour (E::outlineColourId, col (T().line2)); setColour (E::focusedOutlineColourId, col (T().accent)); setColour (juce::CaretComponent::caretColourId, col (kDark.value));
        }
        juce::Font getPopupMenuFont() override { return plex (12.5f, 1); }
        void drawPopupMenuBackground (G& g, int w, int hh) override { g.fillAll (col (T().tabClosed)); g.setColour (col (T().panelLine)); g.drawRect (0, 0, w, hh); }
        int getPopupMenuBorderSize() override { return 3; }
    };
    static Skin& skin() { static Skin s; return s; }
    static void wear (bool light) { setLight (light); skin().dress(); }

    static const char* const kPageName[kPages] = { "Spirits", "Ties", "Crypt", "Forces", "Rites", "Grimoire", "Cue" };
    static const char* const kPageSub[kPages] = { "voice", "routing", "effects", "modulation", "sequence", "presets", "the whole sound over time" };
    static const float kPageX[kPages] = { 233, 301, 347, 407, 476, 528, 189 }, kPageW[kPages] = { 68, 46, 60, 69, 52, 86, 44 };
    static const int kPageOrder[kPages] = { kCue, 0, 1, 2, 3, 4, 5 };                              // as the tabs stand, left to right

    struct PageKey : Ctl
    {
        PageKey (Host& x, int n, std::function<void()> f) : Ctl (x), i (n), go (std::move (f)) { setWantsKeyboardFocus (true); setTitle (kPageName[n]); tip = Str (kPageName[n]) + ": " + kPageSub[n] + "."; } int i; std::function<void()> go;
        void paint (G& g) override
        {
            const auto r = getLocalBounds().toFloat(); const bool o = h.page == i; if (o) chosen (g, r.reduced (2, 1.5f), col (T().accent), 14); ring (g, r, 4); const Str s = Str (kPageName[i]).toUpperCase(); snug (s, fell (14), r.getWidth()); text (g, s, r.expanded (6, 0).translated (0, 0.5f), fell (14), o ? litInk (col (T().accent)) : col (hot ? T().text : T().text2), Just::centred);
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
            const auto r = getLocalBounds().toFloat(); g.setColour (col (T().inset)); g.fillPath (tile (r.reduced (0.5f), 5)); face (g, r.reduced (1), Face::glass, 5, col (T().bg)); ring (g, r, 5);
            for (int i = 0; i < 4; ++i) { g.setColour (col (i == 3 ? kDark.trace : kDark.text2)); juce::Path b; const float x = 12 + 4.0f * (float) i; b.addLineSegment ({ x, 10, x + (i == 3 ? 3.0f : 0.0f), 24 }, 1.8f); g.fillPath (b); }
            text (g, name(), R (38, 3, r.getWidth() - 100, 16), plex (13, 1), col (kDark.text)); const int i = h.p.getPresetIndex(); text (g, Str (h.p.isComposed() ? "Composed, not saved" : h.p.isUserPreset (i) ? "Yours" : "Factory") + (h.p.presetIsEdited() ? ", changed" : ""), R (38, 17, r.getWidth() - 100, 13), plex (10.5f), col (kDark.muted));
            for (int k = 0; k < 2; ++k) { const float x = r.getRight() - 44 + 28.0f * (float) k, d = k == 0 ? -1.0f : 1.0f, y = r.getCentreY(); juce::Path a; a.startNewSubPath (x - 3 * d, y - 6); a.lineTo (x + 3 * d, y); a.lineTo (x - 3 * d, y + 6); g.setColour (col (kDark.text)); g.strokePath (a, juce::PathStrokeType (1.7f)); }
        }
        void step (int d) { const int n = h.p.numPresets(); if (n > 0) { h.p.applyPreset (((h.p.getPresetIndex() + d) % n + n) % n); h.remake(); } }
        void mouseUp (const juce::MouseEvent& e) override
        {
            const int x = getWidth() - e.x; if (x < 30) { step (1); return; } if (x < 58) { step (-1); return; } juce::PopupMenu m; for (int i = 0; i < h.p.numPresets(); ++i) m.addItem (h.p.listName (i), true, i == h.p.getPresetIndex() && ! h.p.isComposed(), [this, i] { h.p.applyPreset (i); h.remake(); });
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withParentComponent (h.root).withMinimumWidth (getWidth()));
        }
        bool keyPressed (const juce::KeyPress& k) override { if (k.isKeyCode (juce::KeyPress::rightKey)) { step (1); return true; } if (k.isKeyCode (juce::KeyPress::leftKey)) { step (-1); return true; } return false; }
    };

    static void closeSheet (Host&);
    Window::Window (CabalProcessor& p) : h (p), worn (&T())
    {
        setOpaque (true); setSize (kW, kH); setLookAndFeel (&skin()); h.root = this; h.goTo = [this] (int i) { go (i); }; h.v = {}; p.copyView (h.v);
        h.page = kCue; page = { makeSpirits (h), makeTies (h), makeCrypt (h), makeForces (h), makeRites (h), makeGrimoire (h), makeCue (h) }; for (auto& q : page) { q->setBounds (0, 0, kW, kH); q->setInterceptsMouseClicks (false, true); addChildComponent (*q); }
        head = std::make_unique<Page> (h); head->setBounds (0, 0, kW, 46); head->setInterceptsMouseClicks (false, true); addAndMakeVisible (*head); auto& t = *head;
        for (int i : kPageOrder) t.add<PageKey> (R (kPageX[i], 10, kPageW[i], 28), i, [this, i] { go (i); });
        auto& pl = t.add<Button> (R (620, 9, 30, 30), "Play", [this] { if (! h.p.gestureReady()) { h.status = "The gesture engine is still being built."; return; } h.p.playGesture (! h.p.gestureRunning()); }); pl.enabled = [this] { return h.p.gestureReady(); }; pl.on = [this] { return h.p.gestureRunning(); }; pl.icon = [this] (G& g, R r, Col k) { g.setColour (k); if (h.p.gestureRunning()) { g.fillRect (R (r.getCentreX() - 5, r.getCentreY() - 5, 10, 10)); return; } juce::Path q; q.addTriangle (r.getCentreX() - 4, r.getCentreY() - 6, r.getCentreX() - 4, r.getCentreY() + 6, r.getCentreX() + 7, r.getCentreY()); g.fillPath (q); }; pl.tip = "Play the sound (and the gesture drawn on Rites). Click again to stop.";
        t.add<PresetField> (R (656, 8, 228, 32));
        auto& sv = t.add<Button> (R (888, 9, 42, 30), "SAVE", [this] { go (5); if (auto* q = dynamic_cast<Panel*> (page[5]->parts[2].get())) q->open (5); h.status = "Give the sound a name and save it."; }); sv.px = 11; sv.tip = "Save the sound as a preset of your own.";
        auto& sd = t.add<Button> (R (935, 9, 24, 30), "A", [this] { h.p.switchSide(); h.status = h.p.side() == 0 ? "This is A." : "This is B."; }); sd.setTitle ("A or B"); sd.on = [this] { return h.p.side() == 1; }; sd.tip = "Two versions of the whole sound: click to change to the other. B starts as a copy of A."; sd.icon = [this] (G& g, R r, Col k) { ui::text (g, h.p.side() == 0 ? "A" : "B", r, plex (13, 2), k, Just::centred); };
        for (int i = 0; i < 2; ++i) { auto& u = t.add<Button> (R (962.0f + 26.0f * (float) i, 9, 24, 30), i == 0 ? "Undo" : "Redo", [this, i] { step (i == 0); }); u.enabled = [this, i] { return i == 0 ? h.p.canUndo() : h.p.canRedo(); }; u.tip = i == 0 ? "Undo the last change." : "Redo what was undone."; u.icon = [i] (G& g, R r, Col k) { const float d = i == 0 ? 1.0f : -1.0f, x = r.getCentreX(), y = r.getCentreY(); juce::Path q; q.startNewSubPath (x - 6 * d, y - 2); q.lineTo (x + 2 * d, y - 2); q.quadraticTo (x + 6 * d, y - 2, x + 6 * d, y + 2); q.quadraticTo (x + 6 * d, y + 6, x + 2 * d, y + 6); q.lineTo (x - 2 * d, y + 6); q.startNewSubPath (x - 2 * d, y - 6); q.lineTo (x - 6 * d, y - 2); q.lineTo (x - 2 * d, y + 2); g.setColour (k); g.strokePath (q, juce::PathStrokeType (1.5f)); }; }
        t.add<Quiet> (R (1014, 7, 46, 34), glob (uVoices), "Voices", col (T().value)).tip = "Voices sounding, of the most allowed."; if (auto* q = dynamic_cast<Quiet*> (t.parts.back().get())) { q->last = true; q->fmt = [this] (float v) { return Str (h.sounding ? h.v.voices : 0) + " / " + Str (juce::roundToInt (v)); }; }
        auto& an = t.add<Knob> (R (1062, 2, 34, 44), glob (uWeight), "", col (T().value)); an.rad = 13; an.setBounds (1060, 2, 34, 44); auto& anV = t.add<Quiet> (R (1092, 7, 46, 34), glob (uWeight), "Weight", col (T().value)); anV.last = true; for (Ctl* c : { (Ctl*) &an, (Ctl*) &anV }) c->tip = "Holds the layers together as one full sound: soft saturation, parallel compression and warmth. Room and Width are on the Voicing tab at the bottom.";
        auto& k = t.add<Knob> (R (1178 - 34, 0, 68, 46), pMain, "", col (T().value)); k.rad = 13; k.setBounds (1140, 2, 34, 44);
        auto& mainV = t.add<Quiet> (R (1171, 7, 52, 34), pMain, "Main", col (T().value)); mainV.last = true;
        auto& mn = t.add<Button> (R (1240, 9, 24, 30), "Menu", [this]
        {
            juce::PopupMenu m, z; for (int s : { 75, 100, 125, 150, 175, 200 }) z.addItem (Str (s) + " %", true, std::abs (h.p.uiScale - (float) s / 100) < 0.02f, [this, s] { if (auto* e = findParentComponentOfClass<Editor>()) e->setSize (kW * s / 100, kH * s / 100); }); m.addSubMenu ("Window size", z); m.addItem (h.p.side() == 0 ? "Copy A to B" : "Copy B to A", [this] { h.p.copySide(); }); m.addSeparator(); m.addItem ("Capture: the last ten minutes", [this] { openCapture (h); }); m.addItem ("Render to a file", [this] { openRender (h); }); m.addItem ("Surround: the room", [this] { openSurround (h); }); m.addItem ("Variations of this sound", [this] { go (5); if (auto* q = dynamic_cast<Panel*> (page[5]->parts[1].get())) q->open (3); }); m.addSeparator(); m.addItem ("Keep sounds as links", true, h.on (glob (uSaveLink)), [this] { const bool o = ! h.on (glob (uSaveLink)); h.change (glob (uSaveLink), o ? 1.0f : 0.0f); h.status = o ? "Projects and presets now keep only the way to your sound files. Keep the files where they are." : "Projects and presets now hold your sounds themselves."; }); m.addItem ("Light theme", true, &T() == &kLight, [this] { juce::Component::SafePointer<Editor> e (findParentComponentOfClass<Editor>()); juce::MessageManager::callAsync ([e] { if (e) e->theme (&T() != &kLight); }); }); m.showMenuAsync (juce::PopupMenu::Options().withParentComponent (this).withTargetScreenArea (localAreaToGlobal (juce::Rectangle<int> (1240, 40, 30, 2))));
        }); mn.icon = [] (G& g, R r, Col c) { g.setColour (c); for (int i = -1; i < 2; ++i) g.fillRect (R (r.getCentreX() - 5.5f, r.getCentreY() - 0.8f + 5.0f * (float) i, 11, 1.6f)); };
        for (auto& c : t.parts) c->tick(); page[(size_t) h.page]->setVisible (true); for (auto& q : page) q->make(); h.p.engine().show (0, 0); startTimerHz (30);
    }
    Window::~Window() { stopTimer(); h.p.keys.allNotesOff (0); setLookAndFeel (nullptr); }
    void Window::go (int i)
    {
        if (i == h.page) return; if (isShowing() && Host::moves()) { old = {}; old = page[(size_t) h.page]->createComponentSnapshot ({ 0, 48, kW, 750 }, true, juce::jmin (1.0f, juce::Component::getApproximateScaleFactorForComponent (this))); oldAt = Host::nowMs(); }
        Light::dropAll (&h); h.page = i; for (int k = 0; k < kPages; ++k) page[(size_t) k]->setVisible (k == i); page[(size_t) i]->make(); h.status = Str (kPageName[i]) + ": " + kPageSub[i] + "."; for (auto& c : head->parts) c->repaint();
    }
    void Window::mouseUp (const juce::MouseEvent&) { picker.reset(); }
    void Window::step (bool back) { const bool did = back ? h.p.undo() : h.p.redo(); h.status = did ? (back ? "Undone." : "Done again.") : back ? "There is nothing to undo." : "There is nothing to redo."; }
    bool Window::keyPressed (const juce::KeyPress& k)
    {
        const auto m = k.getModifiers(); if (k.isKeyCode (juce::KeyPress::escapeKey) && dynamic_cast<Panel*> (picker.get()) != nullptr) { closeSheet (h); return true; } if (! m.isCommandDown()) return false; const int c = juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) k.getKeyCode());
        if (c == 'z') { step (! m.isShiftDown()); return true; } if (c == 'y') { step (false); return true; } if (c == 'c') { h.p.copySound(); h.status = "The whole sound is copied as text."; return true; } if (c == 'v') { if (h.p.pasteSound()) h.status = "The sound from the clipboard is here."; return true; } return false;
    }
    bool Window::isInterestedInFileDrag (const juce::StringArray& f) { for (const auto& p : f) if (h.p.readsFile (p)) return true; return false; }
    void Window::filesDropped (const juce::StringArray& f, int x, int y) { const int card = (int) (((float) x - 16) / kCellStep); if (h.page == 0 && y >= 58 && y < 122 && card >= 0 && card < kLayers) h.look (card, h.tie); if (h.page == kCue) if (const int l = cueLaneAt (*page[kCue], x, y); l >= 0) h.look (l, h.tie); h.p.importSounds (f, h.layer); }   // on a layer's card or lane: that layer; anywhere else: the chosen one

    void Window::tick()
    {
        if (worn != &T()) { if (auto* e = findParentComponentOfClass<Editor>()) { worn = &T(); juce::Component::SafePointer<Editor> s (e); juce::MessageManager::callAsync ([s] { if (s) s->rebuild(); }); return; } }      // another window of this plugin changed the theme
        if (! old.isNull()) { if (Host::nowMs() - oldAt > 120) old = {}; repaint (0, 48, kW, 750); }
        h.p.copyView (h.v); bool any = h.v.voices > 0; float m[8]; h.p.copyMeters (m); for (int c = 0; c < 2; ++c) { const float t = juce::jmax (m[c], met[(size_t) c] * 0.926f); if (std::abs (t - met[(size_t) c]) > 1e-4f) { met[(size_t) c] = t; repaint (1223, 4, 14, 40); } any = any || m[c] > 1e-4f; }
        quietTicks = any ? 0 : quietTicks + 1; h.sounding = quietTicks < 60; if (h.sounding) { h.flownAt = (h.flownAt + 1) % Host::kFlown; h.flownMany = juce::jmin ((int) Host::kFlown, h.flownMany + 1); for (int i = 0; i < 4; ++i) h.flown[(size_t) i][(size_t) h.flownAt] = h.v.mod[(size_t) (mFlyAngle + i)]; } else h.flownMany = 0;                // the pictures stand still two seconds after silence
        ++h.beat; if (h.dragSrc > 0 && h.dragOver != nullptr && ++h.dragHeld == 15) if (auto* o = dynamic_cast<Ctl*> (h.dragOver.getComponent())) { o->heldOver(); repaint(); }
        if (h.dragSrc > 0 && h.dragOver != nullptr && h.dragHeld < 16) h.dragOver->repaint();
        if (const auto m2 = h.p.takeMessage(); m2.isNotEmpty()) h.status = m2; if (const int n = h.p.generation(); n != built) { built = n; h.rebuild = true; }
        {   // nor under an open menu or a field being typed in (a right-click that also selects asks for a rebuild); a menu's action runs one message after it closes, hence two ticks more
            const auto* f = juce::Component::getCurrentlyFocusedComponent(); const auto* c = f != nullptr ? dynamic_cast<const Ctl*> (f->getParentComponent()) : nullptr;
            if (juce::Component::getNumCurrentlyModalComponents() > 0 || (c != nullptr && c->box.get() == f)) hold = 2; else if (hold > 0) --hold;
        }
        if (h.rebuild && hold == 0 && ! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown())      // never while something is being dragged: the drag would lose its control
        {
            h.rebuild = false; page[(size_t) h.page]->make(); if (auto* q = dynamic_cast<Panel*> (picker.get())) q->make();
        }
        page[(size_t) h.page]->tick(); head->tick(); if (auto* q = dynamic_cast<Ctl*> (picker.get())) q->tick();
        const std::array<int, 6> now { h.sounding ? h.v.voices : 0, juce::roundToInt (h.v.cpu * 100), juce::roundToInt (h.p.uiScale * 100), 0, 0, 0 }; if (now != readout) { readout = now; repaint (1040, 800, 240, 20); for (auto& c : head->parts) if (dynamic_cast<Quiet*> (c.get())) c->repaint(); }
        if (h.status != lastStatus) { lastStatus = h.status; repaint (0, 800, 1100, 20); }
    }

    void Window::paint (G& g)
    {
        began = Host::nowMs(); auto seen = [&g] (int x, int y, int w, int hh) { return g.clipRegionIntersects ({ x, y, w, hh }); };
        g.fillAll (col (T().bg)); g.setColour (col (T().line)); g.fillRect (0, 47, kW, 1);
        { g.setColour (col (T().accent, 0.8f)); const float W = (float) kW, H = (float) kH; for (int c = 0; c < 4; ++c) { const float x = c & 1 ? W - 3.7f : 2.3f, y = c & 2 ? H - 3.7f : 2.3f; g.fillRect (R (c & 1 ? W - 18 : 2.3f, y, 15.7f, 1.4f)); g.fillRect (R (x, c & 2 ? H - 18 : 3.7f, 1.4f, 14.3f)); } }      // the family's corner marks
        if (seen (12, 4, 600, 40))                                                          // the mark, the name and the tray of the seven pages: one picture, made when the theme or the size changes
        {
            const float z = g.getInternalContext().getPhysicalPixelScaleFactor(); const float ox = std::round (12 * z) / z, oy = std::round (4 * z) / z; const std::uint64_t k = stir (T().bg, z); if (top.isNull() || k != topKey || textHook != nullptr)
            {
                topKey = k; top = juce::Image (juce::Image::RGB, juce::roundToInt (600 * z), juce::roundToInt (40 * z), false); G q (top); q.addTransform (juce::AffineTransform::translation (-ox, -oy).scaled (z)); q.fillAll (col (T().bg)); face (q, R (187, 8, 429, 32), Face::tray, 16, col (T().tabClosed));
                const P2 m (29, 24); q.setColour (col (T().text2)); q.drawEllipse (R (26, 26).withCentre (m), 1.3f); for (int l = 0; l < kNodes; ++l) { const float a = 6.2831853f / (float) kNodes * (float) l; q.setColour (slotPage (l)); q.fillEllipse (R (4.4f, 4.4f).withCentre ({ m.x + 8 * std::sin (a), m.y - 8 * std::cos (a) })); }
                text (q, CABAL_FX ? "CABAL FX" : "CABAL", R (50, 9, 134, 28), fell (25), col (T().text));
            }
            g.setOpacity (1); g.drawImageTransformed (top, juce::AffineTransform::scale (1 / z).translated (ox, oy));
        }
        if (seen (1223, 4, 14, 40)) for (int c = 0; c < 2; ++c) { const float db = juce::Decibels::gainToDecibels (met[(size_t) c], -60.0f), l = (db + 60) / 60; for (int i = 0; i < 12; ++i) { g.setColour (l * 12 > (float) i + 0.2f ? col (i > 10 ? T().solo : T().meter, 0.9f) : col (T().line)); g.fillRect (R (1225 + 5.0f * (float) c, 39 - 2.8f * (float) i, 4, 2)); } }
        if (seen (0, 800, kW, 20)) { text (g, h.status, R (16, 800, 620, 17), plex (11.5f), col (T().text2)); text (g, "CPU " + Str (juce::roundToInt (h.v.cpu * 100)) + " %    1280 x 820, " + Str (juce::roundToInt (h.p.uiScale * 100)) + " %", R (1034, 800, 230, 17), mono (10), col (T().muted), Just::centredRight); }
    }
    void Window::paintOverChildren (G& g)
    {
        if (! old.isNull()) if (const float f = (float) (Host::nowMs() - oldAt) / 120; f < 1) { g.setOpacity (1 - juce::jmax (0.0f, f)); g.drawImage (old, R (0, 48, (float) kW, 750)); g.setOpacity (1); }      // the page just left fades over the new one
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
        float top = 1e-5f; for (float v : p) top = juce::jmax (top, v); juce::Path w; const int n = (int) p.size(); const float y = r.getCentreY(), H = r.getHeight() * 0.5f; w.startNewSubPath (r.getX(), y); for (int i = 0; i < n; ++i) w.lineTo (r.getX() + r.getWidth() * (float) i / (float) (n - 1), y - juce::jmax (0.4f, H * p[(size_t) i] / top)); for (int i = n; --i >= 0;) w.lineTo (r.getX() + r.getWidth() * (float) i / (float) (n - 1), y + juce::jmax (0.4f, H * p[(size_t) i] / top)); w.closeSubPath(); g.setColour (k); g.fillPath (w); if (at >= 0) { g.setColour (col (kDark.text)); g.fillRect (R (r.getX() + r.getWidth() * juce::jmin (1.0f, at) - 0.6f, r.getY() - 2, 1.3f, r.getHeight() + 4)); }
    }
    void chooseFolder (Host& h, std::function<void (juce::File)> f) { const auto at = h.p.shop().format.place(); at.createDirectory(); auto fc = std::make_shared<juce::FileChooser> ("Choose a folder", at); juce::Component::SafePointer<juce::Component> root (h.root); fc->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [fc, f, root] (const juce::FileChooser& c) { if (root != nullptr && c.getResult() != juce::File()) f (c.getResult()); }); }
    void sheet (Host& h, R r, std::vector<Panel::Tab> t, std::function<void (Panel&, int)> b, int at) { if (auto* w = dynamic_cast<Window*> (h.root)) { auto u = std::make_unique<Panel> (h, std::move (t), std::move (b)); u->setBounds (r.toNearestInt()); u->cur = at; w->picker.reset(); auto* q = u.get(); w->picker = std::move (u); w->addAndMakeVisible (*q); q->make(); } }
    static void closeSheet (Host& h) { auto* w = dynamic_cast<Window*> (h.root); juce::Component::SafePointer<juce::Component> s (h.root); juce::MessageManager::callAsync ([w, s] { if (s != nullptr) w->picker.reset(); }); }
    void sheetHead (Panel& p, const char* name, const Str& sub) { auto& a = p.note (R (12, 36, 86, 22), name, col (T().text)); a.f = plex (17, 2); p.note (R (100, 37, 380, 21), sub, col (T().muted), 11.5f); auto* h = &p.h; auto& x = p.button (R (p.getWidth() - 30.0f, 35, 22, 22), "Close", [h] { closeSheet (*h); }); x.icon = [] (G& g, R r, Col k) { const auto c = r.getCentre(); g.setColour (k); g.drawLine (c.x - 4, c.y - 4, c.x + 4, c.y + 4, 1.5f); g.drawLine (c.x + 4, c.y - 4, c.x - 4, c.y + 4, 1.5f); }; }
    static Str minutes (double s) { const int n = juce::jmax (0, juce::roundToInt (s)); return Str (n / 60) + ":" + Str (n % 60).paddedLeft ('0', 2); }

    // Capture: ten minutes across, the newest at the right. The stretch chosen is kept in the capture's own time, so it stands still while time goes on.
    struct Tape : Ctl
    {
        Tape (Host& x, bool lv) : Ctl (x), levels (lv) { setTitle ("The last ten minutes"); setMouseCursor (juce::MouseCursor::IBeamCursor); tip = "Drag over what you want, or click a take below."; } bool levels; std::vector<Capture::Item> items; juce::uint32 at = 0; static std::int64_t from, to;
        double span() const { return Capture::kKeep * h.p.capture.rate(); } float xOf (std::int64_t t) const { return (float) (getWidth() * (1 - (double) (h.p.capture.now() - t) / span())); } std::int64_t tOf (float x) const { return h.p.capture.now() - (std::int64_t) ((1 - juce::jlimit (0.0, 1.0, (double) x / getWidth())) * span()); }
        void tick() override { const auto t = juce::Time::getMillisecondCounter(); if (t - at > 500 || at == 0) { at = t; items = h.p.capture.read(); repaint(); } }
        void paint (G& g) override
        {
            const auto r = getLocalBounds().toFloat(); g.fillAll (col (T().inset)); plate (g, r, false); for (int i = 1; i < 10; ++i) { g.setColour (col (kDark.line, 0.7f)); g.fillRect (R (r.getWidth() * (float) i / 10, 0, 0.8f, r.getHeight())); } if (to > from) { const R s (xOf (from), 0, juce::jmax (2.0f, xOf (to) - xOf (from)), r.getHeight()); g.setColour (col (kDark.trace, 0.18f)); g.fillRect (s); g.setColour (col (kDark.trace)); g.fillRect (s.withWidth (1.4f)); g.fillRect (s.withX (s.getRight() - 1.4f).withWidth (1.4f)); }
            if (levels)
            {
                const float H = r.getHeight() - 26; g.setColour (col (kDark.trace, 0.75f)); for (int x = 0; x < getWidth(); x += 2) { float m = 0; const auto a = tOf ((float) x), b = tOf ((float) x + 2); for (auto t = a; t < b; t += (std::int64_t) (h.p.capture.rate() / 10)) m = juce::jmax (m, h.p.capture.levelAtTime (t)); const float d = juce::jlimit (0.0f, 1.0f, 1 + juce::Decibels::gainToDecibels (m, -60.0f) / 60); if (d > 0) g.fillRect (R ((float) x, r.getBottom() - 14 - H * d, 1.4f, H * d)); }
                float wx = -1, wy = 0; for (const auto& q : items) { if (q.type == 22) { g.setColour (col (kDark.value, 0.6f)); g.fillRect (R (xOf (q.at), r.getBottom() - 9, 1, 6)); } if (q.type != 4 || q.a != 1) continue; const float x = xOf (q.at), y = r.getY() + 6 + H * (1 - (float) q.b / 127); g.setColour (col (kDark.fam[famPlayed])); if (wx >= 0) { g.drawLine (wx, wy, x, wy, 1.4f); g.drawLine (x, wy, x, y, 1.4f); } wx = x; wy = y; } if (wx >= 0) g.drawLine (wx, wy, r.getRight(), wy, 1.4f); return;
            }
            int lo = 127, hi = 0; for (const auto& q : items) if (q.type == 1) { lo = juce::jmin (lo, (int) q.a); hi = juce::jmax (hi, (int) q.a); } if (lo > hi) { text (g, "Nothing was played yet. Everything you play is kept here for ten minutes.", r, plex (12), col (kDark.muted), Just::centred); return; } lo -= 4; hi += 4; const float H = (r.getHeight() - 10) / (float) juce::jmax (24, hi - lo); std::map<int, std::int64_t> down; auto bar = [&] (int n, std::int64_t a, std::int64_t b) { g.setColour (col (kDark.fam[famEnv])); g.fillRect (R (xOf (a), r.getBottom() - 5 - H * (float) (n - lo + 1), juce::jmax (1.6f, xOf (b) - xOf (a)), juce::jmax (1.6f, H - 0.6f))); };
            for (const auto& q : items) { const int k = q.data * 128 + (int) q.a; if (q.type == 1) down[k] = q.at; else if (q.type == 2) { if (auto i = down.find (k); i != down.end()) { bar ((int) q.a, i->second, q.at); down.erase (i); } } else if (q.type == 3) { for (auto& i : down) bar (i.first % 128, i.second, q.at); down.clear(); } else if (q.type == 20) { g.setColour (col (kDark.fam[famGesture])); g.fillRect (R (xOf (q.at), r.getY() + 3, 2, 8)); } } for (auto& i : down) bar (i.first % 128, i.second, h.p.capture.now());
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
            auto& d = p.display (R (8, 98, 615, 212), [w] (G& g, R r) { const auto& b = w->bounce; if (b.working) { const float f = b.progress->load(); text (g, "Rendering, " + Str (juce::roundToInt (100 * f)) + " %", r.withTrimmedBottom (20), plex (12.5f), col (kDark.text2), Just::centred); const R q (r.getCentreX() - 120, r.getCentreY() + 10, 240, 4); g.setColour (col (kDark.line2)); g.fillRect (q); g.setColour (col (kDark.trace)); g.fillRect (q.withWidth (240 * f)); return; } if (b.files.empty()) { text (g, b.note.isNotEmpty() ? b.note : Str ("Nothing rendered yet"), r, plex (12.5f), col (kDark.muted), Just::centred); return; }
                const int n = (int) b.files.size(); const float H = (r.getHeight() - 12) / (float) n; for (int i = 0; i < n; ++i) { const auto& f = b.files[(size_t) i]; const R q (r.getX() + 10, r.getY() + 6 + H * (float) i, r.getWidth() - 20, H - 3); const bool on = w->isPlaying (f.clip.get()); drawClip (g, q.reduced (0, n == 1 ? 16.0f : 1.0f), b.pics[(size_t) i], col (on ? kDark.trace : kDark.text2, n == 1 ? 0.9f : 0.45f), on ? w->playAt() : -1); text (g, f.name, q.withHeight (15), plex (11.5f, 1), col (kDark.text)); text (g, Str (f.clip->seconds(), 2) + " s", q.withHeight (15), plex (11.5f), col (kDark.text2), Just::centredRight); } });
            d.liveWhen = [w] { return w->bounce.working || w->playAt() > 0; }; d.mouse = [w] (const juce::MouseEvent& e, int k) { const int n = (int) w->bounce.files.size(); if (k != 2 || n == 0 || w->bounce.working) return; const auto& c = w->bounce.files[(size_t) juce::jlimit (0, n - 1, (int) ((e.position.y - 6) / (200.0f / (float) n)))].clip; if (w->isPlaying (c.get())) w->silence(); else w->play (c); }; d.tip = "Click to hear it, click again to stop.";
            auto& go = p.button (R (8, 320, 180, 38), "", [w, &h] { if (w->bounce.working) w->stop (w->bounce); else w->render (order); h.remake(); }); go.on = [] { return true; }; go.icon = [w] (G& g, R r, Col k) { text (g, w->bounce.working ? "Stop" : "Render", r, plex (13.5f, 2), k, Just::centred); }; auto have = [w] { return ! w->bounce.working && ! w->bounce.files.empty(); };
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
            g.fillAll (col (0x000000, 0.55f)); const auto b = box(); g.setColour (col (T().panel)); g.fillPath (tile (b)); g.setColour (col (T().accent, 0.8f)); g.strokePath (tile (b), juce::PathStrokeType (1.2f)); text (g, "Layer " + Str (layer + 1), R (b.getX() + 16, b.getY() + 12, 200, 22), plex (17, 2), col (T().text)); text (g, "Arrows and Enter, or 1 to 0 and -. Escape closes.", R (b.getRight() - 316, b.getY() + 14, 300, 18), plex (11), col (T().muted), Just::centredRight);
            for (int i = 0; i < kCells; ++i)
            {
                const auto r = cell (i); if (i > kEngines) { g.setColour (col (T().line, 0.35f)); g.strokePath (tile (r.reduced (0.5f), 4), juce::PathStrokeType (1)); continue; } const bool o = i == sel; g.setColour (o ? col (T().accent, 0.2f) : col (T().inset)); g.fillPath (tile (r, 4)); g.setColour (o ? col (T().accent) : col (T().line2)); g.strokePath (tile (r.reduced (0.5f), 4), juce::PathStrokeType (o ? 1.4f : 1.0f)); const Col ink = col (&T() == &kLight ? kDark.text : T().text);
                if (i == kEngines) { text (g, "Empty layer", r, plex (13, 1), col (kDark.text2), Just::centred); continue; } text (g, names::engine[i], R (r.getX() + 12, r.getY() + 8, 110, 20), plex (15, 2), ink); text (g, kEngineKind[i], R (r.getX() + 90, r.getY() + 10, 102, 16), plex (11.5f), col (kDark.muted), Just::centredRight); enginePicture (g, R (r.getX() + 14, r.getY() + 36, 176, 48), i, col (o ? kDark.text : kDark.text2));
            }
        }
        void done (int e) { juce::Component::SafePointer<juce::Component> p (getParentComponent()); auto* hp = &h; const int l = layer; juce::MessageManager::callAsync ([p, e, hp, l] { if (p == nullptr) return; if (e >= 0) hp->setEngine (l, e); if (auto* w = dynamic_cast<Window*> (p.getComponent())) w->picker.reset(); }); }      // the window may be closed by now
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
    static CabalProcessor& dressed (CabalProcessor& p) { wear (savedLight()); return p; }
    void Editor::theme (bool light) { saveLight (light); wear (light); rebuild(); }
    void Editor::rebuild()                                                                  // a new window in the theme worn now, with the same page and tabs open
    {
        keep(); w.reset(); w = std::make_unique<Window> (pr); addAndMakeVisible (*w); restore(); resized();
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
        const float s = juce::jlimit (0.75f, 2.0f, p.uiScale); addAndMakeVisible (*w); setResizable (true, true); setResizeLimits (Window::kW * 3 / 4, Window::kH * 3 / 4, Window::kW * 2, Window::kH * 2); if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) Window::kW / Window::kH); setSize (juce::roundToInt (Window::kW * s), juce::roundToInt (Window::kH * s)); ready = true; pr.windowUp = true; restore(); resized();
    }
    Editor::~Editor() { keep(); pr.windowUp = false; }
    void Editor::resized() { const float s = (float) getWidth() / (float) Window::kW; w->setTransform (juce::AffineTransform::scale (s)); if (ready) pr.uiScale = s; }
    juce::AudioProcessorEditor* makeWindow (CabalProcessor& p) { return new Editor (p); }
}
