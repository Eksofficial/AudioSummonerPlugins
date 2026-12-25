#include "CabalEditor.h"
#include "PageEvent.h"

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

    static const char* const kPageName[7] = { "Event", "Spirits", "Ties", "Crypt", "Forces", "Rites", "Grimoire" };
    static const char* const kPageSub[7] = { "designer", "voice", "routing", "effects", "modulation", "sequence", "presets" };
    static const float kPageX[7] = { 189, 252, 322, 371, 435, 506, 562 }, kPageW[7] = { 60, 67, 46, 61, 68, 53, 86 };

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
            text (g, name(), R (38, 3, r.getWidth() - 100, 16), plex (13, 1), col (kDark.text)); const int i = h.p.getPresetIndex(); text (g, Str (h.p.isUserPreset (i) ? "Yours" : "Factory") + (h.p.presetIsEdited() ? ", changed" : ""), R (38, 17, r.getWidth() - 100, 13), plex (10.5f), col (kDark.muted));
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

    static void closeSheet (Host&);
    Window::Window (CabalProcessor& p) : h (p), worn (&T())
    {
        setOpaque (true); setSize (kW, kH); setLookAndFeel (&skin()); h.root = this; h.goTo = [this] (int i) { go (i); }; h.v = {}; p.copyView (h.v);
        page = { makeEvent (h), makeSpirits (h), makeTies (h), makeCrypt (h), makeForces (h), makeRites (h), makeGrimoire (h) }; for (auto& q : page) { q->setBounds (0, 0, kW, kH); q->setInterceptsMouseClicks (false, true); addChildComponent (*q); }
        head = std::make_unique<Page> (h); head->setBounds (0, 0, kW, 46); head->setInterceptsMouseClicks (false, true); addAndMakeVisible (*head); auto& t = *head;
        for (int i = 0; i < 7; ++i) t.add<PageKey> (R (kPageX[i], 10, kPageW[i], 28), i, [this, i] { go (i); });
        auto& pl = t.add<Button> (R (654, 9, 30, 30), "Play", [this] { if (! h.p.gestureReady()) { h.status = "The gesture engine is still being built."; return; } h.p.playGesture (true); }); pl.enabled = [this] { return h.p.gestureReady(); }; pl.icon = [] (G& g, R r, Col k) { juce::Path q; q.addTriangle (r.getCentreX() - 4, r.getCentreY() - 6, r.getCentreX() - 4, r.getCentreY() + 6, r.getCentreX() + 7, r.getCentreY()); g.setColour (k); g.fillPath (q); }; pl.tip = "Play the gesture drawn on Rites.";
        t.add<PresetField> (R (688, 8, 196, 32));
        auto& sv = t.add<Button> (R (888, 9, 42, 30), "SAVE", [this] { go (6); if (auto* q = dynamic_cast<Panel*> (page[6]->parts[2].get())) q->open (5); h.status = "Give the sound a name and save it."; }); sv.px = 11; sv.tip = "Save the sound as a preset of your own.";
        auto& sd = t.add<Button> (R (935, 9, 24, 30), "A", [this] { h.p.switchSide(); h.status = h.p.side() == 0 ? "This is A." : "This is B."; }); sd.setTitle ("A or B"); sd.on = [this] { return h.p.side() == 1; }; sd.tip = "Two versions of the whole sound: click to change to the other. B starts as a copy of A."; sd.icon = [this] (G& g, R r, Col k) { ui::text (g, h.p.side() == 0 ? "A" : "B", r, plex (13, 2), k, Just::centred); };
        for (int i = 0; i < 2; ++i) { auto& u = t.add<Button> (R (962.0f + 26.0f * (float) i, 9, 24, 30), i == 0 ? "Undo" : "Redo", [this, i] { step (i == 0); }); u.enabled = [this, i] { return i == 0 ? h.p.canUndo() : h.p.canRedo(); }; u.tip = i == 0 ? "Undo the last change." : "Redo what was undone."; u.icon = [i] (G& g, R r, Col k) { const float d = i == 0 ? 1.0f : -1.0f, x = r.getCentreX(), y = r.getCentreY(); juce::Path q; q.startNewSubPath (x - 6 * d, y - 2); q.lineTo (x + 2 * d, y - 2); q.quadraticTo (x + 6 * d, y - 2, x + 6 * d, y + 2); q.quadraticTo (x + 6 * d, y + 6, x + 2 * d, y + 6); q.lineTo (x - 2 * d, y + 6); q.startNewSubPath (x - 2 * d, y - 6); q.lineTo (x - 6 * d, y - 2); q.lineTo (x - 2 * d, y + 2); g.setColour (k); g.strokePath (q, juce::PathStrokeType (1.5f)); }; }
        t.add<Quiet> (R (1014, 7, 46, 34), glob (uVoices), "Voices", col (T().value)).tip = "Voices sounding, of the most allowed."; if (auto* q = dynamic_cast<Quiet*> (t.parts.back().get())) { q->last = true; q->fmt = [this] (float v) { return Str (h.sounding ? h.v.voices : 0) + " / " + Str (juce::roundToInt (v)); }; }
        auto& an = t.add<Knob> (R (1062, 2, 34, 44), glob (uWeight), "", col (T().value)); an.rad = 13; an.setBounds (1060, 2, 34, 44); auto& anV = t.add<Quiet> (R (1092, 7, 46, 34), glob (uWeight), "Weight", col (T().value)); anV.last = true; for (Ctl* c : { (Ctl*) &an, (Ctl*) &anV }) c->tip = "Holds the layers together as one full sound: soft saturation, parallel compression and warmth. Room and Width are on the Voicing tab at the bottom.";
        auto& k = t.add<Knob> (R (1178 - 34, 0, 68, 46), pMain, "", col (T().value)); k.rad = 13; k.setBounds (1140, 2, 34, 44);
        auto& mainV = t.add<Quiet> (R (1171, 7, 52, 34), pMain, "Main", col (T().value)); mainV.last = true;
        auto& mn = t.add<Button> (R (1240, 9, 24, 30), "Menu", [this]
        {
            juce::PopupMenu m, z; for (int s : { 75, 100, 125, 150, 175, 200 }) z.addItem (Str (s) + " %", true, std::abs (h.p.uiScale - (float) s / 100) < 0.02f, [this, s] { if (auto* e = findParentComponentOfClass<Editor>()) e->setSize (kW * s / 100, kH * s / 100); }); m.addSubMenu ("Window size", z); m.addItem (h.p.side() == 0 ? "Copy A to B" : "Copy B to A", [this] { h.p.copySide(); }); m.addSeparator(); m.addItem ("Capture: the last ten minutes", [this] { openCapture (h); }); m.addItem ("Render to a file", [this] { openRender (h); }); m.addItem ("Surround: the room", [this] { openSurround (h); }); m.addItem ("Variations of this sound", [this] { go (6); if (auto* q = dynamic_cast<Panel*> (page[6]->parts[1].get())) q->open (3); }); m.addSeparator(); m.addItem ("Keep sounds as links", true, h.on (glob (uSaveLink)), [this] { const bool o = ! h.on (glob (uSaveLink)); h.change (glob (uSaveLink), o ? 1.0f : 0.0f); h.status = o ? "Projects and presets now keep only the way to your sound files. Keep the files where they are." : "Projects and presets now hold your sounds themselves."; }); m.addItem ("Light theme", true, &T() == &kLight, [this] { juce::Component::SafePointer<Editor> e (findParentComponentOfClass<Editor>()); juce::MessageManager::callAsync ([e] { if (e) e->theme (&T() != &kLight); }); }); m.showMenuAsync (juce::PopupMenu::Options().withParentComponent (this).withTargetScreenArea (localAreaToGlobal (juce::Rectangle<int> (1240, 40, 30, 2))));
        }); mn.icon = [] (G& g, R r, Col c) { g.setColour (c); for (int i = -1; i < 2; ++i) g.fillRect (R (r.getCentreX() - 5.5f, r.getCentreY() - 0.8f + 5.0f * (float) i, 11, 1.6f)); };
        for (auto& c : t.parts) c->tick(); page[0]->setVisible (true); for (auto& q : page) q->make(); h.p.engine().show (0, 0); startTimerHz (30);
    }
    Window::~Window() { stopTimer(); h.p.keys.allNotesOff (0); setLookAndFeel (nullptr); }
    void Window::go (int i)
    {
        if (i == h.page) return; if (isShowing() && Host::moves()) { old = {}; old = page[(size_t) h.page]->createComponentSnapshot ({ 0, 48, kW, 750 }, true, juce::jmin (1.0f, juce::Component::getApproximateScaleFactorForComponent (this))); oldAt = Host::nowMs(); }
        Light::dropAll (&h); h.page = i; for (int k = 0; k < 7; ++k) page[(size_t) k]->setVisible (k == i); page[(size_t) i]->make(); h.status = Str (kPageName[i]) + ": " + kPageSub[i] + "."; for (auto& c : head->parts) c->repaint();
    }
    void Window::mouseUp (const juce::MouseEvent&) { picker.reset(); }
    void Window::step (bool back) { const bool did = back ? h.p.undo() : h.p.redo(); h.status = did ? (back ? "Undone." : "Done again.") : back ? "There is nothing to undo." : "There is nothing to redo."; }
    bool Window::keyPressed (const juce::KeyPress& k)
    {
        const auto m = k.getModifiers(); if (k.isKeyCode (juce::KeyPress::escapeKey) && dynamic_cast<Panel*> (picker.get()) != nullptr) { closeSheet (h); return true; } if (! m.isCommandDown()) return false; const int c = juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) k.getKeyCode());
        if (c == 'z') { step (! m.isShiftDown()); return true; } if (c == 'y') { step (false); return true; } if (c == 'c') { h.p.copySound(); h.status = "The whole sound is copied as text."; return true; } if (c == 'v') { if (h.p.pasteSound()) h.status = "The sound from the clipboard is here."; return true; } return false;
    }
    bool Window::isInterestedInFileDrag (const juce::StringArray& f) { for (const auto& p : f) if (h.p.readsFile (p)) return true; return false; }
    void Window::filesDropped (const juce::StringArray& f, int x, int y) { if (h.page == 1 && y >= 58 && y < 122) h.look (juce::jlimit (0, kLayers - 1, (int) (((float) x - 16) / kCellStep)), h.tie); h.p.importSounds (f, h.layer); }   // on a layer's card: that layer; anywhere else: the chosen one

    void Window::tick()
    {
        if (worn != &T()) { if (auto* e = findParentComponentOfClass<Editor>()) { worn = &T(); juce::Component::SafePointer<Editor> s (e); juce::MessageManager::callAsync ([s] { if (s) s->rebuild(); }); return; } }      // another window of this plugin changed the theme
        if (! old.isNull()) { if (Host::nowMs() - oldAt > 120) old = {}; repaint (0, 48, kW, 750); }
        h.p.copyView (h.v); bool any = h.v.voices > 0; float m[8]; h.p.copyMeters (m); for (int c = 0; c < 2; ++c) { const float t = juce::jmax (m[c], met[(size_t) c] * 0.926f); if (std::abs (t - met[(size_t) c]) > 1e-4f) { met[(size_t) c] = t; repaint (1223, 4, 14, 40); } any = any || m[c] > 1e-4f; }
        quietTicks = any ? 0 : quietTicks + 1; h.sounding = quietTicks < 60; if (h.sounding) { h.flownAt = (h.flownAt + 1) % Host::kFlown; h.flownMany = juce::jmin ((int) Host::kFlown, h.flownMany + 1); for (int i = 0; i < 4; ++i) h.flown[(size_t) i][(size_t) h.flownAt] = h.v.mod[(size_t) (mFlyAngle + i)]; } else h.flownMany = 0;                // the pictures stand still two seconds after silence
        ++h.beat; if (h.dragSrc > 0 && h.dragOver != nullptr && ++h.dragHeld == 15) if (auto* o = dynamic_cast<Ctl*> (h.dragOver.getComponent())) { o->heldOver(); repaint(); }
        if (h.dragSrc > 0 && h.dragOver != nullptr && h.dragHeld < 16) h.dragOver->repaint();
        if (const auto m2 = h.p.takeMessage(); m2.isNotEmpty()) h.status = m2; if (const int n = h.p.generation(); n != built) { built = n; h.rebuild = true; }
        if (h.rebuild && ! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown())      // never while something is being dragged: the drag would lose its control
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
        if (seen (12, 4, 600, 40))                                                          // the mark, the name and the tray of the six pages: one picture, made when the theme or the size changes
        {
            const float z = g.getInternalContext().getPhysicalPixelScaleFactor(); const float ox = std::round (12 * z) / z, oy = std::round (4 * z) / z; const std::uint64_t k = stir (T().bg, z); if (top.isNull() || k != topKey || textHook != nullptr)
            {
                topKey = k; top = juce::Image (juce::Image::RGB, juce::roundToInt (600 * z), juce::roundToInt (40 * z), false); G q (top); q.addTransform (juce::AffineTransform::translation (-ox, -oy).scaled (z)); q.fillAll (col (T().bg)); face (q, R (187, 8, 418, 32), Face::tray, 16, col (T().tabClosed));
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
    static int takenAs = 0; static std::int64_t takenFrom = 0, takenTo =...[truncated]