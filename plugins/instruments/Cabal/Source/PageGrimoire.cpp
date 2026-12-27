// Cabal: GRIMOIRE, the presets. Names, the user's own files and what is loaded now; and one sound into many: Similar, Cross, Randomise, Variations (the work is CabalRender.h's Shop).
#include "CabalEditor.h"
#include "CabalPrefs.h"

namespace cnc::ui
{
    static const char* const kKind[] = { "Impacts", "Whooshes", "Creatures", "Machines", "Weapons", "Magic", "Ambiences", "Interface", "Risers and falls", "Textures", "Drones", "Pads", "Basses", "Keys and plucks" };
    struct Entry : Ctl                                                                       // a plain text field
    {
        Entry (Host& x, const Str& hint, float px) : Ctl (x) { addAndMakeVisible (e); e.setFont (plex (px)); e.setTextToShowWhenEmpty (hint, col (T().muted)); e.setColour (juce::TextEditor::backgroundColourId, col (&T() == &kLight ? T().tabClosed : T().inset)); e.setColour (juce::TextEditor::textColourId, col (T().text)); e.setColour (juce::TextEditor::outlineColourId, col (T().line2)); e.setColour (juce::TextEditor::focusedOutlineColourId, tinted (kPageTint[5])); e.setColour (juce::CaretComponent::caretColourId, tinted (kPageTint[5])); e.setIndents (8, 4); }
        juce::TextEditor e; void resized() override { e.setBounds (getLocalBounds()); }
    };
    static Str find; static int group = 0; static int kindShown = 0;                          // group: 0 all, 1 factory, 2 yours
    static std::vector<int> listed (Host& h) { std::vector<int> o; for (int i = 0; i < h.p.numPresets(); ++i) { if (kindShown > 0 && h.p.presetType (i) != kindShown - 1) continue; const bool mine = h.p.isUserPreset (i); if ((group == 1 && mine) || (group == 2 && ! mine)) continue; if (find.isEmpty() || (h.p.listName (i) + " " + h.p.presetTags (i) + " " + h.p.presetAuthor (i)).containsIgnoreCase (find)) o.push_back (i); } return o; }
    struct Names : Ctl
    {
        explicit Names (Host& x) : Ctl (x) { setWantsKeyboardFocus (true); tip = "Click a preset to load it."; } int top = 0; static constexpr float kH = 45; void tick() override { const int n = h.p.getPresetIndex() + 1000 * h.p.numPresets(); if (n != was) { was = n; repaint(); } } int was = -1;
        void paint (G& g) override
        {
            const auto l = listed (h); const float W = (float) getWidth(); if (l.empty()) { text (g, kindShown > 0 ? Str ("No presets here yet") : find.isNotEmpty() ? "Nothing is called \"" + find + "\"" : Str ("You have not saved a preset yet"), getLocalBounds().toFloat().withHeight (120), plex (12.5f), col (T().muted), Just::centred); return; }
            const int n = (int) ((float) getHeight() / kH); top = juce::jlimit (0, juce::jmax (0, (int) l.size() - n), top); for (int i = 0; i < n && top + i < (int) l.size(); ++i) { const int q = l[(size_t) (top + i)]; const R r (0, kH * (float) i, W, kH - 4); const bool on = q == h.p.getPresetIndex(); g.setColour (col (&T() == &kLight ? T().tabClosed : T().inset, on ? 1.0f : 0.75f)); g.fillRect (r); if (on) { g.setColour (tinted (kPageTint[5]).withAlpha (0.16f)); g.fillRect (r); g.setColour (tinted (kPageTint[5])); g.drawRect (r, 1.2f); } const Str about = h.p.presetDescription (q); const R z = r.reduced (14, 0); text (g, h.p.listName (q), about.isEmpty() ? z : z.withHeight (23).translated (0, 3), plex (13.5f, 1), col (T().text)); if (about.isNotEmpty()) { const auto f = plex (11.5f); auto l2 = wrapped (about, f, z.getWidth() - 14); text (g, l2.size() > 1 ? l2[0] + " ..." : about, R (z.getX(), r.getY() + 22, z.getWidth(), 15), f, col (on ? T().text2 : T().muted)); } text (g, h.p.isUserPreset (q) ? "yours" : "factory", about.isEmpty() ? z : z.withHeight (23).translated (0, 3), plex (11.5f), col (T().muted), Just::centredRight); }
        }
        void mouseUp (const juce::MouseEvent& e) override { const auto l = listed (h); const int i = top + (int) (e.position.y / kH); if (i >= 0 && i < (int) l.size()) { h.p.applyPreset (l[(size_t) i]); h.audition(); h.status = h.p.listName (l[(size_t) i]) + " is loaded."; h.remake(); } } void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { top = juce::jmax (0, top + (w.deltaY > 0 ? -1 : 1)); repaint(); }
    };
    //========================================================================== variation sets
    static Str secs (double s) { return Str (s, s < 10 ? 2 : 1) + " s"; }
    struct SetGrid : Ctl                                                                     // up to 64 sounds: a click plays, the corner rolls one again, dragging takes the files out
    {
        explicit SetGrid (Host& x) : Ctl (x) { setTitle ("The variations"); setWantsKeyboardFocus (true); tip = "Click to hear one, click its corner to roll it again, drag it out. Shift-click chooses several."; }
        Shop& w() const { return h.p.shop(); } int over = -1, focus = 0; bool corner = false, going = false; std::array<int, 64> seen {}; float at = 0; bool old = false; int counted = -1;
        int many() const { return w().setCount; } int cols() const { const int n = many(); return n <= 4 ? 2 : n <= 16 ? 4 : n <= 36 ? 6 : 8; } int rows() const { return juce::jmax (1, (many() + cols() - 1) / cols()); }
        R cell (int i) const { const int c = cols(); const float W = (float) (getWidth() + 5) / (float) c, H = juce::jmin (110.0f, (float) (getHeight() + 5) / (float) rows()); return { W * (float) (i % c), H * (float) (i / c), W - 5, H - 5 }; } int cellAt (P2 p) const { for (int i = 0; i < many(); ++i) if (cell (i).contains (p)) return i; return -1; } static R cornerOf (R r) { return r.getWidth() < 40 ? R (-99, -99, 0, 0) : R (r.getRight() - 19, r.getY() + 2, 17, 17); }
        void tick() override { bool ch = counted != many(); counted = many(); for (int i = 0; i < 64; ++i) { const auto& s = w().slot[(size_t) i]; const int v = s.state + 8 * s.chosen + 16 * w().isPlaying (s.clip.get()); if (v != seen[(size_t) i]) { seen[(size_t) i] = v; ch = true; } } const bool o = many() > 0 && w().setIsOld(); if (o != old) { old = o; ch = true; } const float a = w().playAt(); if (a != at) { at = a; ch = true; } if (ch) repaint(); }
        void paint (G& g) override
        {
            if (many() == 0) { const auto r = getLocalBounds().toFloat(); g.setColour (col (T().inset)); g.fillPath (tile (r)); plate (g, r, true); text (g, "Many related sounds from the one you have.", r.withTrimmedBottom (30), plex (17, 2), col (Scr().text), Just::centred); text (g, "Choose how many and how far, then make them. The same numbers always give the same set.", r.withTrimmedTop (24), plex (12), col (Scr().muted), Just::centred); return; }
            for (int i = 0; i < many(); ++i)
            {
                const auto r = cell (i); const auto& s = w().slot[(size_t) i]; const bool on = w().isPlaying (s.clip.get()); g.setColour (col (T().inset)); g.fillPath (tile (r, 3)); if (s.chosen) { g.setColour (tinted (kPageTint[5]).withAlpha (0.2f)); g.fillPath (tile (r, 3)); } g.setColour (on || s.chosen ? tinted (kPageTint[5]) : i == over || (key && i == focus) ? tinted (kPageTint[5]).withAlpha (0.7f) : col (T().line2)); g.strokePath (tile (r.reduced (0.5f), 3), juce::PathStrokeType (on ? 1.6f : 1.0f));
                const bool low = r.getHeight() < 62, thin = r.getWidth() < 66; const float a = old ? 0.5f : 1.0f; text (g, Str (i + 1), R (r.getX() + (thin ? 3 : 6), r.getY() + 3, 24, 14), plex (thin ? 10.5f : 11.5f, 2), col (Scr().text2, a)); if (s.state == 2) { if (! thin && (! low || i != over)) text (g, secs (s.clip->seconds()), R (r.getX() + 26, r.getY() + 3, r.getWidth() - 33, 14), plex (10.5f), col (Scr().muted, i == over ? 0.0f : a), Just::centredRight); drawClip (g, r.reduced (thin ? 2.0f : 6.0f, 5).withTrimmedTop (14), s.pic, col (on ? Scr().trace : Scr().text2, a), on ? at : -1); }
                else text (g, thin ? Str (s.state == 1 ? "..." : "-") : Str (s.state == 1 ? "making" : s.state == 3 ? "none found" : "stopped"), r, plex (11), col (Scr().muted), Just::centred);
                if (i == over && s.state >= 2) { const auto c = cornerOf (r).getCentre(); juce::Path p; p.addCentredArc (c.x, c.y, 5, 5, 0, 0.6f, 5.6f, true); p.startNewSubPath (c.x - 6.2f, c.y - 5.6f); p.lineTo (c.x - 3.2f, c.y - 3.9f); p.lineTo (c.x - 5.0f, c.y - 0.6f); g.setColour (col (corner ? Scr().trace : Scr().text2)); g.strokePath (p, juce::PathStrokeType (1.4f)); }
            }
        }
        void mouseMove (const juce::MouseEvent& e) override { const int i = cellAt (e.position); const bool c = i >= 0 && cornerOf (cell (i)).expanded (2).contains (e.position); if (i != over || c != corner) { over = i; corner = c; if (c) h.status = "Roll number " + Str (i + 1) + " again; the others stay."; else if (i >= 0) h.status = tip; repaint(); } }
        void mouseExit (const juce::MouseEvent& e) override { over = -1; Ctl::mouseExit (e); }
        void hear (int i) { const auto& s = w().slot[(size_t) i]; focus = i; if (s.state != 2) return; if (w().isPlaying (s.clip.get())) w().silence(); else w().play (s.clip); repaint(); }
        void mouseDown (const juce::MouseEvent& e) override { going = false; const int i = cellAt (e.position); if (i < 0 || ! e.mods.isPopupMenu()) return; juce::PopupMenu m; const bool ok = w().slot[(size_t) i].state == 2; m.addSectionHeader ("Variation " + Str (i + 1)); m.addItem ("Roll this one again", [this, i] { w().again (i); }); m.addItem ("Use it as the sound", ok, false, [this, i] { w().useSlot (i); h.remake(); }); m.addItem ("Choose it for the files", ok, w().slot[(size_t) i].chosen, [this, i] { auto& c = w().slot[(size_t) i].chosen; c = ! c; repaint(); }); m.addItem ("Choose none", [this] { for (auto& s : w().slot) s.chosen = false; repaint(); }); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withDeletionCheck (*this).withParentComponent (h.root).withMousePosition()); }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (going || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 6) return; going = true; const int i = cellAt (e.mouseDownPosition); if (i < 0 || w().slot[(size_t) i].state != 2) return; auto f = w().setFiles (w().slot[(size_t) i].chosen); if (! w().slot[(size_t) i].chosen) { const Str n = "_" + Str (i + 1).paddedLeft ('0', 2); f.erase (std::remove_if (f.begin(), f.end(), [&n] (const FileItem& q) { return ! q.name.endsWith (n); }), f.end()); }
            Str why; auto fm = Format {}; fm.normalise = false; fm.channels = w().format.channels; const auto got = writeFiles (f, w().format.place(), fm, nullptr, why); if (got.isEmpty()) { h.status = why; return; } h.status = Str (got.size()) + (got.size() == 1 ? " file is" : " files are") + " written to " + w().format.place().getFullPathName() + "."; juce::DragAndDropContainer::performExternalDragDropOfFiles (got, false, this);
        }
        void mouseUp (const juce::MouseEvent& e) override { const int i = cellAt (e.position); if (going || e.mods.isPopupMenu() || i < 0) { going = false; return; } if (e.mods.isShiftDown() || e.mods.isCommandDown()) { if (w().slot[(size_t) i].state == 2) w().slot[(size_t) i].chosen = ! w().slot[(size_t) i].chosen; repaint(); return; } if (cornerOf (cell (i)).expanded (2).contains (e.position)) { w().again (i); return; } hear (i); }
        bool keyPressed (const juce::KeyPress& k) override { using K = juce::KeyPress; if (many() == 0) return false; if (k.isKeyCode (K::returnKey)) { hear (focus); return true; } const int d = k.isKeyCode (K::rightKey) ? 1 : k.isKeyCode (K::leftKey) ? -1 : k.isKeyCode (K::downKey) ? cols() : k.isKeyCode (K::upKey) ? -cols() : 0; if (d == 0) return false; focus = juce::jlimit (0, many() - 1, focus + d); repaint(); return true; }
    };
    static void variations (Panel& q)
    {
        Host& h = q.h; auto* w = &h.p.shop(); const Col m = col (T().muted); auto put = [&h] (auto f) { h.edit ([&] (State& s) { f (s.vary); }); }; auto V = [&h] () -> const VarySet& { return h.st().vary; };
        auto& a = q.add<Field> (R (8, 36, 128, 22), Str ("How many"), [V] { return (float) V().count; }, [put] (float v) { put ([v] (VarySet& s) { s.count = (std::int16_t) juce::roundToInt (v); }); }, 1.0f, 64.0f, false); a.fmt = [] (float v) { return Str (juce::roundToInt (v)); }; a.read = [] (const Str& s, float& v) { return readValue (s, "", v); };
        auto& b = q.add<Field> (R (141, 36, 128, 22), Str ("How far"), [V] { return V().reach; }, [put] (float v) { put ([v] (VarySet& s) { s.reach = std::round (v); }); }, 0.0f, 100.0f, false); b.fmt = [] (float v) { return Str (juce::roundToInt (v)) + " %"; }; b.read = [] (const Str& s, float& v) { return readValue (s, "%", v); };
        const bool ges = h.st().gesture.on; if (! ges) { auto& c = q.add<Field> (R (274, 36, 128, 22), Str ("Key held"), [V] { return V().hold; }, [put] (float v) { put ([v] (VarySet& s) { s.hold = v; }); }, 0.05f, 30.0f, true); c.fmt = [] (float v) { return secs (v); }; auto& d = q.add<Field> (R (407, 36, 129, 22), Str ("Key"), [V] { return (float) V().note; }, [put] (float v) { put ([v] (VarySet& s) { s.note = (std::int16_t) juce::roundToInt (v); }); }, 0.0f, 127.0f, false); d.fmt = [] (float v) { return noteName (juce::roundToInt (v)); }; d.read = [] (const Str& s, float& v) { return readValue (s, "", v); }; }
        else q.note (R (274, 36, 262, 22), "Each one plays the gesture, " + secs (h.st().gesture.seconds), m, 11.5f, Just::centredRight);
        q.note (R (12, 64, 60, 21), "Also vary", m, 11.5f); auto tog = [&] (float x, float wd, const char* s, bool VarySet::* f, const char* tip) { auto& t = q.button (R (x, 64, wd, 21), s, [put, f] { put ([f] (VarySet& v) { v.*f = ! (v.*f); }); }); t.on = [V, f] { return V().*f; }; t.tip = tip; }; tog (72, 52, "Time", &VarySet::time, "Lengths by up to half an octave of time either way at 100 %."); tog (128, 52, "Pitch", &VarySet::pitch, "Pitch by up to two semitones either way at 100 %."); tog (184, 64, "Gesture", &VarySet::gesture, "The drawn gesture curves.");
        int locked = 0; for (int i = 0; i < kLockGroups; ++i) locked += h.st().lockedGroup (i); q.button (R (268, 64, 116, 21), locked == 0 ? Str ("Lock parts") : Str (locked) + (locked == 1 ? " part locked" : " parts locked"), [&h] { if (auto* win = dynamic_cast<Window*> (h.root)) if (auto* o = dynamic_cast<Panel*> (win->page[5]->parts[2].get())) o->open (4); }).tip = "The locks are Randomise's own, on the right.";
        auto& sd = q.button (R (392, 64, 144, 21), "", [put, w, &h] { put ([] (VarySet& v) { v.seed = (std::uint32_t) (juce::Random::getSystemRandom().nextInt (899999) + 100000); v.turn.fill (0); }); w->makeSet(); h.remake(); }); sd.icon = [V] (G& g, R r, Col k) { text (g, "New seed", r.reduced (9, 0), plex (12, 1), k); text (g, Str ((juce::int64) V().seed), r.reduced (9, 0), plex (11.5f), col (T().value), Just::centredRight); }; sd.tip = "Another set. The number makes the same set again.";
        q.add<SetGrid> (R (8, 94, 528, 452)); auto& go = q.button (R (8, 556, 176, 30), "", [w, &h] { if (w->setLeft > 0) w->stopSet(); else w->makeSet(); h.remake(); }); go.on = [] { return true; }; go.icon = [w, V] (G& g, R r, Col k) { text (g, w->setLeft > 0 ? "Stop, " + Str (w->setLeft) + " left" : "Make " + Str ((int) V().count), r, plex (13, 2), k, Just::centred); };
        auto& t = q.add<Tile> (R (192, 556, 204, 30), Str ("Drag all"), [w, &h] { Str why; auto fm = Format {}; fm.normalise = false; fm.channels = w->format.channels; const auto f = writeFiles (w->setFiles (true), w->format.place(), fm, nullptr, why); h.status = why; return f; }); t.ready = [w] { for (const auto& s : w->slot) if (s.state == 2) return true; return false; }; t.live = [w] { int c = 0, n = 0; for (const auto& s : w->slot) { c += s.chosen; n += s.state == 2; } return c == 1 ? Str ("Drag the chosen one out") : c > 0 ? "Drag the " + Str (c) + " chosen out" : n > 0 ? "Drag all " + Str (n) + " out" : Str ("Drag them out"); }; t.tip = "24 bit WAV files, named " + w->name() + "_01 and on.";
        auto& sv = q.button (R (404, 556, 132, 30), "Save to a folder", [w, &h] { auto* hp = &h; juce::Component::SafePointer<juce::Component> root (h.root); chooseFolder (h, [w, hp, root] (juce::File to) { auto fm = Format {}; fm.normalise = false; fm.channels = w->format.channels; w->saveFiles (w->setFiles (true), to, fm, [hp, root, to] (juce::StringArray f, Str why) { if (root != nullptr) hp->status = f.isEmpty() ? why : Str (f.size()) + " files are in " + to.getFullPathName() + "."; }); }); }); sv.enabled = t.ready;
        q.note (R (12, 592, 524, 20), "", m, 11.5f).live = [w] { if (w->setLeft > 0) return "Making them in the background, " + Str (w->setCount - w->setLeft) + " of " + Str (w->setCount) + " are done."; if (w->setCount == 0) return Str ("All at one loudness, silence cut off, with short fades."); if (w->setIsOld()) return Str ("The sound or the numbers have changed since this set was made."); return "Made in " + secs (w->setTook) + ". All at one loudness, silence cut off, with short fades."; };
    }

    //========================================================================== similar, cross, randomise
    static void squares (G& g, float x, float y, const std::array<int, kLayers>& e, float s = 8, float gap = 11) { for (int l = 0; l < kLayers; ++l) { const R r (x + gap * (float) l, y, s, s); if (e[(size_t) l] < kEngines) { g.setColour (slotPage (l)); g.fillRect (r); } else { g.setColour (col (T().line)); g.drawRect (r, 1); } } }
    struct LikeList : Ctl
    {
        explicit LikeList (Host& x) : Ctl (x) { tip = "Click to load it. Undo brings back what you had."; } int top = 0, over = -1; float done = -1; size_t n = 0; static constexpr float kH = 34;
        void tick() override { auto& w = h.p.shop(); w.lookForSimilar(); float s = w.likeDone; for (size_t i = 0; i < std::min<size_t> (16, w.like.size()); ++i) s += w.like[i].alike + (float) w.like[i].preset; if (s != done || n != w.like.size()) { done = s; n = w.like.size(); repaint(); } }
        std::vector<Shop::Like> shown() const { std::vector<Shop::Like> o; const int now = h.p.getPresetIndex(); for (const auto& l : h.p.shop().like) if (l.preset < h.p.numPresets() && (l.preset != now || h.p.presetIsEdited())) o.push_back (l); return o; }
        void paint (G& g) override { const auto l = shown(); const int rows = getHeight() / (int) kH; top = juce::jlimit (0, juce::jmax (0, (int) l.size() - rows), top); if (l.empty()) { text (g, h.p.shop().likeDone < 1 ? "Listening to the presets." : "There is no other preset yet.", getLocalBounds().toFloat().withHeight (90), plex (12.5f), col (T().muted), Just::centred); return; } for (int i = 0; i < rows && top + i < (int) l.size(); ++i) { const auto& q = l[(size_t) (top + i)]; const R r (0, kH * (float) i, (float) getWidth(), kH - 3); if (i == over) { g.setColour (tinted (kPageTint[5]).withAlpha (0.16f)); g.fillRect (r); } text (g, h.p.listName (q.preset), r.withTrimmedLeft (8).withWidth (190), plex (13, 1), col (T().text)); squares (g, 210, r.getCentreY() - 4, q.layer); text (g, Str (juce::roundToInt (100 * q.alike)) + " %", r.withTrimmedRight (6).withTrimmedBottom (8), plex (12, 1), col (T().value), Just::centredRight); g.setColour (col (T().line2)); g.fillRect (R (330, r.getBottom() - 8, 52, 2.4f)); g.setColour (tinted (kPageTint[5])); g.fillRect (R (330, r.getBottom() - 8, 52 * q.alike, 2.4f)); g.setColour (col (T().line, 0.6f)); g.fillRect (R (0, r.getBottom() + 1, r.getWidth(), 0.8f)); } }
        void mouseMove (const juce::MouseEvent& e) override { const int i = (int) (e.position.y / kH); if (i != over) { over = i; repaint(); } } void mouseExit (const juce::MouseEvent& e) override { over = -1; Ctl::mouseExit (e); } void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { top = juce::jmax (0, top + (w.deltaY > 0 ? -1 : 1)); repaint(); }
        void mouseUp (const juce::MouseEvent& e) override { const auto l = shown(); const int i = top + (int) (e.position.y / kH); if (i < (int) l.size()) { h.p.applyPreset (l[(size_t) i].preset); h.audition(); h.status = h.p.presetName (l[(size_t) i].preset) + " is loaded."; h.remake(); } }
    };
    static void crossTab (Panel& q)
    {
        Host& h = q.h; auto* w = &h.p.shop(); const Col m = col (T().muted); q.note (R (10, 36, 380, 21), "Make a new sound out of two", col (T().text), 12.5f, Just::centredLeft, 1); auto big = [&] (float y, const char* s, bool on) { q.display (R (10, y, 22, 24), [s, on] (G& g, R r) { g.setColour (on ? tinted (kPageTint[5]) : slotPage (4)); g.fillPath (tile (r, 3)); text (g, s, r, plex (13, 2), inkOn (on ? tinted (kPageTint[5]) : slotPage (4)), Just::centred); }, false).box = false; }; big (64, "A", true); big (96, "B", false);
        q.note (R (42, 64, 350, 24), "", col (T().text), 13, Just::centredLeft, 1).live = [&h] { const int i = h.p.getPresetIndex(); return (i >= 0 && i < h.p.numPresets() ? h.p.presetName (i) : Str ("Unsaved")) + (h.p.presetIsEdited() ? ", as it is now" : ""); };
        juce::StringArray names { "Choose the other sound" }; for (int i = 0; i < h.p.numPresets(); ++i) names.add (h.p.listName (i)); q.menu (R (38, 96, 358, 24), names, [w] { return w->partner + 1; }, [w, &h] (int i) { w->setPartner (i - 1); h.remake(); });
        q.add<Bar> (R (6, 128, 392, 20), Str ("How much from A"), [w] { return 1 - w->fromA; }, [w] (float v) { w->fromA = 1 - v; }).tip = "What a mix takes more of."; q.note (R (12, 150, 180, 18), "", m, 11.5f).live = [w] { return Str (juce::roundToInt (100 * w->fromA)) + " % from A"; }; q.note (R (212, 150, 180, 18), "", m, 11.5f, Just::centredRight).live = [w] { return Str (juce::roundToInt (100 - 100 * w->fromA)) + " % from B"; };
        for (int i = 0; i < vary::kParts; ++i) { const float y = 176 + 29.0f * (float) i; q.note (R (12, y, 94, 22), vary::kPartName[i], col (T().text), 12.5f, Just::centredLeft, 1); q.seg (R (108, y, 288, 22), { "From A", "Mix", "From B" }, [w, i] { return w->pick[(size_t) i]; }, [w, i] (int v) { w->pick[(size_t) i] = v; }); }
        auto& d = q.display (R (8, 358, 388, 148), [w, &h] (G& g, R r) { auto row = [&] (float y, const char* s, auto&& used, bool nums) { text (g, s, R (r.getX() + 10, y, 40, 26), plex (12, 1), col (Scr().text2)); for (int l = 0; l < kLayers; ++l) { const R b (r.getX() + 50 + 41.5f * (float) l, y + 2, 39, 22); const int e = used (l); if (e >= kEngines) { g.setColour (col (Scr().line)); g.drawRect (b, 1); continue; } g.setColour (slotCol (l, nums ? 1.0f : 0.75f)); g.fillPath (tile (b, 3)); float px = 11; while (px > 8.5f && wide (names::engine[e], plex (px, 1)) > b.getWidth() - 3) px -= 0.25f; text (g, names::engine[e], b, plex (px, 1), inkOn (slotCol (l)), Just::centred); } }; row (r.getY() + 8, "A", [&h] (int l) { return h.engineOf (l); }, false); row (r.getY() + 38, "B", [w] (int l) { return w->haveB ? w->B.engine (l) : (int) eEmpty; }, false); const auto& c = w->child[(size_t) w->childNow]; row (r.getY() + 68, "New", [&c] (int l) { return c.state == 2 ? c.sound.engine (l) : (int) eEmpty; }, true); const R z (r.getX() + 10, r.getY() + 102, r.getWidth() - 20, 38); if (c.state == 2) drawClip (g, z, c.pic, col (Scr().trace), w->isPlaying (c.clip.get()) ? w->playAt() : -1); else text (g, w->crossing ? "Making four" : w->partner < 0 ? "Choose the other sound above" : w->wrongWay ? "This preset could not be read" : ! w->haveB ? "Reading its sounds" : c.state == 3 ? "Nothing to hear came out of this one" : "", z, plex (12), col (Scr().muted), Just::centred); }); d.grid = false; d.liveWhen = [w] { return w->crossing || w->playAt() > 0 || (w->partner >= 0 && ! w->haveB); }; d.mouse = [w] (const juce::MouseEvent&, int k) { if (k == 2) { const auto& c = w->child[(size_t) w->childNow]; if (c.clip) w->play (c.clip); } }; d.tip = "Click to hear the new sound.";
        q.note (R (12, 516, 30, 24), "Try", m, 11.5f); q.seg (R (42, 516, 160, 24), { "1", "2", "3", "4" }, [w] { return w->childNow; }, [w] (int i) { w->childNow = i; if (const auto& c = w->child[(size_t) i]; c.clip) w->play (c.clip); }).tip = "Four children. A click plays one."; auto& mk = q.button (R (210, 516, 186, 24), "Make four more", [w] { w->makeCross(); }); mk.enabled = [w] { return w->haveB && ! w->crossing; };
        auto& ld = q.button (R (8, 550, 388, 30), "", [w, &h] { w->useChild(); h.audition(); h.remake(); }); ld.enabled = [w] { return w->child[(size_t) w->childNow].state == 2; }; ld.on = ld.enabled; ld.icon = [w] (G& g, R r, Col k) { text (g, "Load number " + Str (w->childNow + 1), r, plex (13, 2), k, Just::centred); }; q.note (R (12, 588, 380, 20), "Output level and tuning stay those of A.", m, 11.5f);
    }
    static void randomise (Panel& q)
    {
        Host& h = q.h; auto* w = &h.p.shop(); const Col m = col (T().muted); int n = 0; for (int i = 0; i < kLockGroups; ++i) n += h.st().lockedGroup (i); q.note (R (12, 35, 250, 20), "Click a part to lock it as it is", m, 12); q.note (R (262, 35, 130, 20), n == 0 ? Str ("none locked") : Str (n) + " locked", tinted (kPageTint[5]), 12, Just::centredRight, 1);
        const auto s = h.p.heard(); std::array<int, kLockGroups> free {}; int single = 0, most = 1; for (int c = 0; c < kNumControls; ++c) { const int g = vary::groupOf (c); vary::Span z; if (s.st.locked (c)) ++single; if (g >= 0 && ! s.st.locked (c) && (control (c).kind == 0 ? vary::musical (s, c, z) : false)) ++free[(size_t) g]; } for (int f : free) most = std::max (most, f);
        for (int i = 0; i < kLockGroups; ++i)
        {
            auto& b = q.button (R (8, 57 + 25.2f * (float) i, 388, 22.5f), vary::kGroupName[i], [&h, i] { h.edit ([i] (State& x) { x.lockGroups ^= 1u << i; }); h.remake(); }); b.on = [&h, i] { return h.st().lockedGroup (i); }; b.fill = tinted (kPageTint[5]).withAlpha (0.2f); const int k = free[(size_t) i]; const float part = (float) k / (float) most; const auto& fl = h.st().flight; const Str much = i == gFlight ? (fl.on && fl.n > 0 ? Str (fl.n) + (fl.n == 1 ? " point" : " points") : Str ("no flight")) : k == 0 ? Str ("not in use") : Str (k) + (k == 1 ? " value" : " values"); const bool meter = i != gFlight;
            b.icon = [&h, i, much, meter, part] (G& g, R r, Col ink) { const bool on = h.st().lockedGroup (i); const float x = r.getX() + 12, y = r.getCentreY(); juce::Path p; p.addRectangle (x, y - 1, 9, 6); g.setColour (on ? ink : col (T().muted)); if (on) g.fillPath (p); else g.strokePath (p, juce::PathStrokeType (1)); juce::Path a; a.addCentredArc (x + 4.5f, y - 1.5f, 3, 3.4f, 0, -1.57f, on ? 1.57f : 0.7f, true); g.strokePath (a, juce::PathStrokeType (1.2f)); text (g, vary::kGroupName[i], r.withTrimmedLeft (32), plex (12.5f, 1), on ? ink : col (T().text)); if (on) text (g, "kept", r.withTrimmedRight (12), plex (12), ink, Just::centredRight); else { text (g, much, r.withTrimmedRight (12), plex (11.5f), col (T().muted), Just::centredRight); if (meter) { g.setColour (col (T().line)); g.fillRect (R (r.getX() + 200, y - 1.2f, 90, 2.4f)); g.setColour (tinted (kPageTint[5])); g.fillRect (R (r.getX() + 200, y - 1.2f, 90 * part, 2.4f)); } } };
        }
        q.note (R (12, 388, 62, 20), "How far", col (T().text), 12.5f, Just::centredLeft, 1); q.add<Bar> (R (76, 388, 264, 20), Str ("How far"), [w] { return w->reach; }, [w] (float v) { w->reach = v; }); q.note (R (346, 388, 48, 20), "", col (T().value), 12.5f, Just::centredRight, 1).live = [w] { return Str (juce::roundToInt (100 * w->reach)) + " %"; }; q.note (R (82, 409, 120, 14), "a relative", m, 11); q.note (R (214, 409, 120, 14), "a new sound", m, 11, Just::centredRight);
        q.note (R (12, 426, 200, 17), "The last six rolls", m, 11.5f); auto& d = q.display (R (8, 445, 388, 52), [w] (G& g, R r) { for (int i = 0; i < 6; ++i) { const R b (r.getX() + 65.0f * (float) i, r.getY(), 62, r.getHeight()); g.setColour (col (T().inset)); g.fillPath (tile (b, 3)); const bool have = i < (int) w->rolls.size(), on = have && i == w->rollNow; g.setColour (on ? tinted (kPageTint[5]) : col (T().line2)); g.strokePath (tile (b.reduced (0.6f), 3), juce::PathStrokeType (on ? 1.5f : 1.0f)); if (have) { drawClip (g, b.reduced (5, 4).withTrimmedBottom (12), w->rolls[(size_t) i]->pic, col (on ? Scr().trace : Scr().text2)); text (g, Str (i + 1), b.withTrimmedTop (36), plex (11, 1), col (Scr().text2), Just::centred); } else if (w->rolling && i == (int) w->rolls.size()) text (g, "rolling", b, plex (11), col (Scr().muted), Just::centred); } }); d.box = false; d.liveWhen = [w] { return w->rolling; }; d.mouse = [w, &h] (const juce::MouseEvent& e, int k) { if (k != 2) return; const int i = (int) (e.position.x / 65); if (i < (int) w->rolls.size()) { w->useRoll (i); h.remake(); } }; d.tip = "Click a roll to go back to it.";
        auto& go = q.button (R (8, 508, 294, 34), "", [w] { w->roll(); }); go.on = [w] { return ! w->rolling; }; go.icon = [w] (G& g, R r, Col k) { text (g, w->rolling ? "Listening for a good one" : w->rolls.empty() ? "Roll" : "Roll again", r, plex (13.5f, 2), k, Just::centred); }; go.tip = "Every roll is played quietly first: silence and loud surprises are thrown away."; auto& un = q.button (R (310, 508, 86, 34), "Undo", [&h] { h.p.undo(); h.remake(); }); un.enabled = [&h] { return h.p.canUndo(); };
        q.note (R (12, 552, 384, 18), "Never touches output level, tuning or MIDI.", m, 11.5f); if (single > 0) { q.note (R (12, 578, 240, 22), Str (single) + (single == 1 ? " control is locked by hand" : " controls are locked by hand"), m, 11.5f); q.button (R (310, 578, 86, 22), "Free them", [&h] { h.edit ([] (State& x) { x.lockControl.fill (0); }); h.remake(); }); } else q.note (R (12, 572, 384, 18), "Right-click any control to lock just that one.", m, 11.5f);
    }
    //========================================================================== the living book the header's preset field opens: a chapter a type, ribbons, turning pages
    static Str sought; static int shelf = 0, leaf = 0;                                       // shelf: 0 all, 1 favourites, 2 yours, then the types; leaf: the page of the chapter
    static Str favouriteKey (Host& h, int i) { return (h.p.isUserPreset (i) ? "user:" : "") + h.p.listName (i); }
    static bool onShelf (Host& h, int i, int s) { return s == 0 || (s == 1 ? prefs::isFavourite (favouriteKey (h, i)) : s == 2 ? h.p.isUserPreset (i) : h.p.presetType (i) == s - 3); }
    static std::vector<int> found (Host& h)      // a search looks through every chapter
    {
        std::vector<int> o; for (int i = 0; i < h.p.numPresets(); ++i) if (sought.isEmpty() ? onShelf (h, i, shelf) : (h.p.listName (i) + " " + h.p.presetTags (i) + " " + h.p.presetAuthor (i)).containsIgnoreCase (sought)) o.push_back (i); return o;
    }
    static void take (Host& h, int i) { h.p.applyPreset (i); h.status = h.p.listName (i) + " is loaded."; h.audition(); h.remake(); }
    struct Book : Ctl, private juce::Timer
    {
        static constexpr int kRows = 10, kTypes = juce::numElementsInArray (kKind), kKeys = 8;
        explicit Book (Host& x) : Ctl (x), search (x, "Search by name, tag or maker", 13.0f)
        {
            setBounds (0, 0, Window::kW, x.root != nullptr ? x.root->getHeight() : Window::kH); setWantsKeyboardFocus (true); setTitle ("Presets"); setMouseCursor (juce::MouseCursor::NormalCursor);
            addAndMakeVisible (search); search.setBounds (key (-1).toNearestInt()); search.e.setText (sought, false);
            search.e.onTextChange = [this] { sought = search.e.getText().trim(); leaf = 0; repaint(); };
            search.e.onReturnKey = [this] { const auto l = found (h); if (! l.empty()) choose (l.front()); };
            search.e.onEscapeKey = [this] { closeSheet (h); };
            showCurrent(); startTimerHz (30);
        }
        Entry search; int overRow = -1; juce::Image from, to; double turnAt = 0; int turnWay = 0; std::array<float, 96> seal_ {}; int sealFor = -1; double heardAt = -1.0e9;
        float top() const { return (float) (getHeight() - Window::kH) * 0.5f; }
        R cover() const { return R (132, 104 + top(), 1016, 606); }
        R pages() const { return cover().reduced (16, 14); }
        R leftPage() const { return pages().withWidth (pages().getWidth() * 0.5f); }
        R rightPage() const { return pages().withTrimmedLeft (pages().getWidth() * 0.5f); }
        R ribbon (int i) const { const float w = 68; return R (pages().getX() + 14 + w * (float) i + (i >= kTypes / 2 ? 20.0f : 0.0f), cover().getY() - (shelf == i + 3 ? 40.0f : 32.0f), w - 6, (shelf == i + 3 ? 54.0f : 46.0f)); }
        R row (int i) const { const auto p = leftPage(); return R (p.getX() + 34, p.getY() + 118 + 39.0f * (float) i, p.getWidth() - 68, 34); }
        R back() const { const auto p = leftPage(); return R (p.getX() + 24, p.getBottom() - 42, 34, 26); }
        R ahead() const { const auto p = rightPage(); return R (p.getRight() - 58, p.getBottom() - 42, 34, 26); }
        R sealBox() const { const auto p = rightPage(); return R (220, 220).withCentre ({ p.getCentreX(), p.getY() + 322 }); }
        R key (int i) const      // the slim row under the book; -1 is the search field
        {
            const float y = cover().getBottom() + 18; if (i < 0) return R (cover().getX(), y, 250, 28);
            static const float x[kKeys + 1] = { 262, 318, 418, 508, 596, 690, 776, 900, 990 }; return R (cover().getX() + x[i], y, x[i + 1] - x[i] - 6, 28);
        }
        static const char* keyName (int i) { static const char* const n[kKeys] = { "All", "Favourites", "Yours", "Save...", "Similar", "Cross", "Variations", "Close" }; return n[i]; }
        std::vector<int> list() const { return found (h); }
        int leaves() const { return juce::jmax (1, ((int) list().size() + kRows - 1) / kRows); }
        void showCurrent() { const auto l = list(); const auto at = std::find (l.begin(), l.end(), h.p.getPresetIndex()); if (at != l.end()) leaf = (int) (at - l.begin()) / kRows; leaf = juce::jlimit (0, leaves() - 1, leaf); }
        void turn (int way, const std::function<void()>& change)
        {
            turnWay = 0; search.setVisible (false); from = createComponentSnapshot (pages().toNearestInt(), true, 1.5f); change(); leaf = juce::jlimit (0, leaves() - 1, leaf);
            to = createComponentSnapshot (pages().toNearestInt(), true, 1.5f); search.setVisible (true); turnWay = way; turnAt = Host::nowMs(); repaint();
        }
        void step (int way)      // the next page, and from a chapter's end into the next chapter
        {
            if (way > 0 && leaf + 1 < leaves()) turn (1, [] { ++leaf; }); else if (way < 0 && leaf > 0) turn (-1, [] { --leaf; });
            else if (sought.isEmpty() && shelf >= 3) turn (way, [this, way] { shelf = 3 + (shelf - 3 + way + kTypes) % kTypes; leaf = way > 0 ? 0 : leaves() - 1; });
        }
        void chapter (int s) { if (s == shelf && sought.isEmpty()) return; search.e.setText ({}, false); sought = {}; turn (s > shelf ? 1 : -1, [s] { shelf = s; leaf = 0; }); }
        void choose (int i) { take (h, i); showCurrent(); repaint(); }
        void tools (int which)      // Save, Similar, Cross and Variations are the Grimoire page's own
        {
            juce::Component::SafePointer<juce::Component> root (h.root); juce::MessageManager::callAsync ([root, which] { auto* w = dynamic_cast<Window*> (root.getComponent()); if (w == nullptr) return; w->picker.reset(); w->go (5);
                if (auto* q = dynamic_cast<Panel*> (w->page[5]->parts[which == 3 ? 1 : 2].get())) q->open (which == 0 ? 5 : which == 1 ? 2 : which == 2 ? 3 : 3); });
        }
        void timerCallback() override
        {
            const double now = Host::nowMs(); const int p = h.p.getPresetIndex(); if (p != sealFor) { sealFor = p; seal_ = {}; repaint(); }
            if (h.sounding && now - heardAt < 4000) { float v = 0; for (int l = 0; l < kLayers; ++l) v = juce::jmax (v, h.v.layerLevel[(size_t) l]); const int i = juce::jlimit (0, 95, (int) ((now - heardAt) / 4000 * 96)); const float u = v > 1.0e-4f ? juce::jlimit (0.0f, 1.0f, 1 + juce::Decibels::gainToDecibels (v, -48.0f) / 48) : 0.0f; if (u > seal_[(size_t) i]) { seal_[(size_t) i] = u; repaint (sealBox().toNearestInt()); } }
            if (turnWay != 0) { if (now - turnAt > 280) turnWay = 0; repaint (cover().expanded (4).toNearestInt()); }
        }
        void hear() { seal_ = {}; heardAt = Host::nowMs(); h.audition(); repaint(); }
        static Col ink (float a = 1) { return col (0x2b1e16, a); }
        static Col red() { return col (0x9c2f28); }
        void rule (G& g, float cx, float y, float half) { g.setColour (ink (0.4f)); g.fillRect (R (cx - half, y, half - 10, 1)); g.fillRect (R (cx + 10, y, half - 10, 1)); diamond (g, { cx, y + 0.5f }, 4.5f, red(), ink (0.6f)); }
        void leafPaper (G& g, R r)
        {
            g.setColour (col (0xe7d8ae)); g.fillRect (r); juce::Random rnd (5); for (int i = 0; i < 26; ++i) { const float x = r.getX() + rnd.nextFloat() * r.getWidth(), y = r.getY() + rnd.nextFloat() * r.getHeight(), d = 8 + rnd.nextFloat() * 36; g.setColour (col (0x8a6a34, 0.045f)); g.fillEllipse (R (d, d).withCentre ({ x, y })); }
            const R in = r.reduced (16); g.setColour (ink (0.35f)); g.drawRect (in, 1.0f); g.setColour (ink (0.15f)); g.drawRect (in.reduced (5), 1.0f); for (auto c : { in.getTopLeft(), in.getTopRight(), in.getBottomLeft(), in.getBottomRight() }) diamond (g, c, 4.5f, ink (0.55f), ink (0.55f));
        }
        void drawPages (G& g)
        {
            const auto lp = leftPage(), rp = rightPage(); leafPaper (g, lp); leafPaper (g, rp);
            { juce::ColourGradient fold (col (0x3a2410, 0.34f), lp.getRight(), 0, col (0x3a2410, 0.0f), lp.getRight() - 40, 0, false); g.setGradientFill (fold); g.fillRect (lp.withTrimmedLeft (lp.getWidth() - 40)); juce::ColourGradient fold2 (col (0x3a2410, 0.34f), rp.getX(), 0, col (0x3a2410, 0.0f), rp.getX() + 40, 0, false); g.setGradientFill (fold2); g.fillRect (rp.withWidth (40)); }
            const auto l = list(); const int now = h.p.getPresetIndex();
            const Str head = sought.isNotEmpty() ? Str ("Found") : shelf == 0 ? Str ("Every sound") : shelf == 1 ? Str ("Favourites") : shelf == 2 ? Str ("Yours") : Str (kKind[shelf - 3]);
            static const char* const roman[] = { "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X", "XI", "XII", "XIII", "XIV" };
            if (sought.isEmpty() && shelf >= 3) text (g, Str ("CHAPTER ") + roman[shelf - 3], R (lp.getX(), lp.getY() + 34, lp.getWidth(), 18), fell (14).withExtraKerningFactor (0.18f), red(), Just::centred);
            text (g, head, R (lp.getX(), lp.getY() + 52, lp.getWidth(), 40), fell (34), ink(), Just::centred); rule (g, lp.getCentreX(), lp.getY() + 100, 120);
            if (l.empty()) text (g, sought.isNotEmpty() ? "Nothing is called \"" + sought + "\"." : shelf == 1 ? Str ("Click the diamond beside a name to keep it here.") : Str ("This chapter is still blank."), R (lp.getX() + 30, lp.getY() + 140, lp.getWidth() - 60, 30), fellItalic (15), ink (0.7f), Just::centred);
            for (int i = 0; i < kRows && leaf * kRows + i < (int) l.size(); ++i)
            {
                const int q = l[(size_t) (leaf * kRows + i)]; const R r = row (i); const bool on = q == now, fav = prefs::isFavourite (favouriteKey (h, q));
                if (on) { g.setColour (ink()); g.fillPath (cut (r, 8)); } else if (i == overRow) { g.setColour (ink (0.10f)); g.fillPath (cut (r, 8)); }
                diamond (g, { r.getX() + 18, r.getCentreY() }, fav ? 6.0f : 3.6f, fav ? col (0xd9622e) : on ? col (0xe7d8ae) : ink (0.55f), fav ? red() : juce::Colours::transparentBlack);
                const auto tags = h.p.presetTags (q).upToFirstOccurrenceOf (",", false, false).trim(); const Str side = h.p.isUserPreset (q) ? Str ("yours") : tags;
                text (g, h.p.listName (q), R (r.getX() + 36, r.getY(), r.getWidth() - 130, r.getHeight()), fell (18.5f), on ? col (0xf3e8c8) : ink());
                text (g, side, R (r.getRight() - 96, r.getY(), 84, r.getHeight()), fellItalic (13.5f), on ? col (0xf3e8c8, 0.8f) : ink (0.65f), Just::centredRight);
            }
            text (g, Str ((int) l.size()) + (l.size() == 1 ? " sound" : " sounds") + ".  Page " + Str (leaf + 1) + " of " + Str (leaves()), R (lp.getX() + 60, lp.getBottom() - 40, lp.getWidth() - 120, 22), fellItalic (13), ink (0.7f), Just::centred);
            for (int s = 0; s < 2; ++s) { const R b = s == 0 ? back() : ahead(); const float d = s == 0 ? -1.0f : 1.0f; juce::Path a; a.startNewSubPath (b.getCentreX() - 4 * d, b.getCentreY() - 7); a.lineTo (b.getCentreX() + 4 * d, b.getCentreY()); a.lineTo (b.getCentreX() - 4 * d, b.getCentreY() + 7); g.setColour (ink (0.75f)); g.strokePath (a, juce::PathStrokeType (1.8f)); }
            if (now < 0 || now >= h.p.numPresets()) return;
            text (g, h.p.presetName (now), R (rp.getX() + 28, rp.getY() + 34, rp.getWidth() - 56, 46), fell (36), ink(), Just::centred); rule (g, rp.getCentreX(), rp.getY() + 90, 118);
            const auto f = fellItalic (15); const auto lines = wrapped (h.p.presetDescription (now), f, (int) rp.getWidth() - 90); for (int i = 0; i < juce::jmin (3, lines.size()); ++i) text (g, lines[i], R (rp.getX() + 30, rp.getY() + 104 + 24.0f * (float) i, rp.getWidth() - 60, 22), f, ink (0.85f), Just::centred);
            const auto c = sealBox().getCentre(); g.setColour (ink (0.45f)); g.drawEllipse (R (210, 210).withCentre (c), 1.2f); g.setColour (ink (0.2f)); g.drawEllipse (R (194, 194).withCentre (c), 0.8f);
            for (int i = 0; i < 96; ++i) { const float a = 6.2831853f * (float) i / 96, len = 5 + 42 * seal_[(size_t) i]; g.setColour (ink (0.9f)); g.drawLine ({ { c.x + 46 * std::sin (a), c.y - 46 * std::cos (a) }, { c.x + (46 + len) * std::sin (a), c.y - (46 + len) * std::cos (a) } }, 2.0f); }
            g.setColour (ink()); g.drawEllipse (R (80, 80).withCentre (c), 1.6f); juce::Path st; for (int i = 0; i <= 5; ++i) { const float a = 6.2831853f * (float) ((i * 2) % 5) / 5; const P2 v (c.x + 40 * std::sin (a), c.y - 40 * std::cos (a)); if (i == 0) st.startNewSubPath (v); else st.lineTo (v); } g.setColour (red()); g.strokePath (st, juce::PathStrokeType (2.0f));
            juce::StringArray tags; tags.addTokens (h.p.presetTags (now), ",", {}); tags.trim(); tags.removeEmptyStrings(); while (tags.size() > 4) tags.remove (tags.size() - 1);
            { const auto tf = fell (13.5f); float all = 0; for (auto& t : tags) all += wide (t, tf) + 30; float x = rp.getCentreX() - (all - 8) * 0.5f; for (auto& t : tags) { const R b (x, rp.getY() + 448, wide (t, tf) + 22, 28); g.setColour (ink (0.5f)); g.strokePath (cut (b, 6), juce::PathStrokeType (1)); text (g, t, b, tf, ink(), Just::centred); x = b.getRight() + 8; } }
            text (g, "Click the seal to hear it", R (rp.getX(), rp.getY() + 486, rp.getWidth(), 20), fellItalic (13), ink (0.65f), Just::centred);
        }
        void paint (G& g) override
        {
            g.fillAll (col (0x0c0a12, 0.86f));
            text (g, "CABAL GRIMOIRE", R (0, top() + 18, (float) getWidth(), 28), fell (22).withExtraKerningFactor (0.25f), col (0xbf9f5f), Just::centred);
            static const std::uint32_t silk[5] = { 0x9c2f28, 0x2f5a40, 0x4a3768, 0x2b4c68, 0x7a5a20 };
            for (int i = 0; i < kTypes; ++i)
            {
                const auto r = ribbon (i); juce::Path p; p.startNewSubPath (r.getTopLeft()); p.lineTo (r.getCentreX(), r.getY() + 7); p.lineTo (r.getTopRight()); p.lineTo (r.getBottomRight()); p.lineTo (r.getBottomLeft()); p.closeSubPath();
                const bool on = sought.isEmpty() && shelf == i + 3; g.setColour (col (silk[i % 5]).brighter (on ? 0.25f : 0.0f)); g.fillPath (p);
                g.setColour (col (0xf3e8c8, on ? 1.0f : 0.85f)); g.setFont (fell (11.5f)); g.drawFittedText (kKind[i], r.withTrimmedTop (7).withHeight (27).reduced (2, 0).toNearestInt(), juce::Justification::centred, 2, 0.85f);
            }
            const auto c = cover(); g.setColour (col (0x1b141d)); g.fillPath (cut (c, 18)); g.setColour (col (0xbf9f5f, 0.6f)); g.strokePath (cut (c, 18), juce::PathStrokeType (1.2f));
            for (int i = 3; i > 0; --i) { g.setColour (col (i % 2 == 0 ? 0xa89262 : 0xcbb684)); g.fillRect (pages().translated (0, 2.5f * (float) i).expanded (1.5f * (float) i, 0)); }
            const float t = turnWay == 0 ? 1.0f : juce::jlimit (0.0f, 1.0f, (float) (Host::nowMs() - turnAt) / 260);
            if (turnWay == 0 || from.isNull() || to.isNull()) drawPages (g);
            else
            {      // the old page folds to the spine, then the new one opens from it on the other side
                const auto pg = pages(); const float half = pg.getWidth() * 0.5f, mid = pg.getCentreX(); const bool fwd = turnWay > 0;
                auto piece = [&] (const juce::Image& img, bool right, R dest) { const int W = img.getWidth() / 2; g.drawImage (img, (int) dest.getX(), (int) dest.getY(), juce::jmax (1, (int) dest.getWidth()), (int) dest.getHeight(), right ? W : 0, 0, W, img.getHeight()); };
                piece (fwd ? from : to, false, pg.withWidth (half)); piece (fwd ? to : from, true, pg.withTrimmedLeft (half));
                if (t < 0.5f) { const float w = half * (1 - 2 * t); piece (from, fwd, fwd ? R (mid, pg.getY(), w, pg.getHeight()) : R (mid - w, pg.getY(), w, pg.getHeight())); g.setColour (col (0x000000, 0.18f * 2 * t)); g.fillRect (fwd ? R (mid, pg.getY(), w, pg.getHeight()) : R (mid - w, pg.getY(), w, pg.getHeight())); }
                else { const float w = half * (2 * t - 1); piece (to, ! fwd, fwd ? R (mid - w, pg.getY(), w, pg.getHeight()) : R (mid, pg.getY(), w, pg.getHeight())); g.setColour (col (0x000000, 0.18f * (2 - 2 * t))); g.fillRect (fwd ? R (mid - w, pg.getY(), w, pg.getHeight()) : R (mid, pg.getY(), w, pg.getHeight())); }
            }
            for (int i = 0; i < kKeys; ++i) { const auto b = key (i); const bool on = i < 3 && sought.isEmpty() && shelf == i; g.setColour (on ? col (0xe8dcbc) : col (0x21252d)); g.fillPath (cut (b, 6)); g.setColour (col (0xbf9f5f, 0.7f)); g.strokePath (cut (b, 6), juce::PathStrokeType (1)); text (g, keyName (i), b, fell (14), on ? col (0x171a21) : col (0xe8dcbc), Just::centred); }
            text (g, "Arrows choose and turn the page.  A ribbon jumps to its chapter.  The diamond keeps a favourite.  Escape shuts the book.", R (0, key (0).getBottom() + 8, (float) getWidth(), 18), fellItalic (13), col (0xa9a08c), Just::centred);
        }
        int rowAt (P2 q) const { const auto l = list(); for (int i = 0; i < kRows && leaf * kRows + i < (int) l.size(); ++i) if (row (i).contains (q)) return i; return -1; }
        void mouseMove (const juce::MouseEvent& e) override { const int i = rowAt (e.position); if (i != overRow) { overRow = i; repaint (leftPage().toNearestInt()); } }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { if (turnWay == 0 && w.deltaY != 0) step (w.deltaY > 0 ? -1 : 1); }
        void mouseDoubleClick (const juce::MouseEvent& e) override { const int i = rowAt (e.position); if (i >= 0 && e.position.x - row (i).getX() >= 30) closeSheet (h); }
        void mouseUp (const juce::MouseEvent& e) override
        {
            const P2 q = e.position; if (e.getNumberOfClicks() > 1) return; grabKeyboardFocus();
            if (const int i = rowAt (q); i >= 0) { const int p = list()[(size_t) (leaf * kRows + i)]; if (q.x - row (i).getX() < 30) { prefs::toggleFavourite (favouriteKey (h, p)); h.remake(); leaf = juce::jlimit (0, leaves() - 1, leaf); repaint(); } else { seal_ = {}; heardAt = Host::nowMs(); choose (p); } return; }
            for (int i = 0; i < kTypes; ++i) if (ribbon (i).contains (q)) { chapter (i + 3); return; }
            for (int i = 0; i < kKeys; ++i) if (key (i).contains (q)) { if (i < 3) chapter (i); else if (i < 7) tools (i - 3); else closeSheet (h); return; }
            if (back().expanded (6).contains (q)) step (-1); else if (ahead().expanded (6).contains (q)) step (1); else if (sealBox().contains (q)) hear(); else if (! cover().expanded (6).contains (q)) closeSheet (h);
        }
        bool keyPressed (const juce::KeyPress& k) override
        {
            using K = juce::KeyPress; if (k.isKeyCode (K::escapeKey) || k.isKeyCode (K::returnKey)) { closeSheet (h); return true; }
            if (k.isKeyCode (K::rightKey)) { step (1); return true; } if (k.isKeyCode (K::leftKey)) { step (-1); return true; }
            const int d = k.isKeyCode (K::downKey) ? 1 : k.isKeyCode (K::upKey) ? -1 : 0; const auto l = list(); if (d == 0 || l.empty()) return false;
            const auto was = std::find (l.begin(), l.end(), h.p.getPresetIndex()); const int n = was == l.end() ? leaf * kRows : juce::jlimit (0, (int) l.size() - 1, (int) (was - l.begin()) + d); seal_ = {}; heardAt = Host::nowMs(); choose (l[(size_t) n]); return true;
        }
    };
    void openBrowser (Host& h)
    {
        if (auto* w = dynamic_cast<Window*> (h.root)) { auto u = std::make_unique<Book> (h); auto* b = u.get(); w->picker = std::move (u); w->addAndMakeVisible (*b); b->grabKeyboardFocus(); }
    }

    struct Grimoire : Page                                                                  // in the Taller window the three columns grow and the foot bar moves down
    {
        using Page::Page;
        void make() override
        {
            const int tall = h.p.desk.tall ? Window::kTaller - 18 : 0;      // the foot row keeps its place under the page
            for (auto& c : parts) { if (c->getY() == 50) c->setSize (c->getWidth(), 622 + tall); else if (c->getY() >= 678) c->setTopLeftPosition (c->getX(), 678 + tall); }
            Page::make();
        }
    };
    std::unique_ptr<Page> makeGrimoire (Host& h)
    {
        auto u = std::make_unique<Grimoire> (h); auto& p = *u; const Col a = tinted (kPageTint[5]);
        p.panel (R (8, 50, 304, 622), { { "Type", a } }, [] (Panel& q, int) { Host& H = q.h; q.note (R (12, 8, 200, 20), "Type", col (T().text), 13, Just::centredLeft, 1); auto item = [&] (int i, const Str& n, int count) { auto& b = q.button (R (8, 36 + 36.0f * (float) i, 288, 32), n, [&H, i] { kindShown = i; H.remake(); }); b.on = [i] { return kindShown == i; }; b.fill = tinted (kPageTint[5]).withAlpha (0.2f); b.icon = [n, count, i] (G& g, R r, Col ink) { const bool on = kindShown == i; text (g, n, r.reduced (14, 0), plex (13, 1), on ? ink : col (T().text, count > 0 ? 1.0f : 0.75f)); text (g, Str (count), r.reduced (14, 0), plex (12.5f, 1), on ? ink : col (count > 0 ? T().value : T().muted), Just::centredRight); }; }; item (0, "All types", H.p.numPresets()); for (int i = 0; i < 14; ++i) { int n = 0; for (int k = 0; k < H.p.numPresets(); ++k) n += H.p.presetType (k) == i; item (i + 1, kKind[i], n); } });
        p.panel (R (318, 50, 544, 622), { { "All presets", a }, { "Factory", a }, { "Yours", a }, { "Variations", a, 0, [&h] { return h.p.shop().setCount > 0; } } }, [] (Panel& q, int t) { if (t == 3) { variations (q); return; } Host& H = q.h; group = t; auto& e = q.add<Entry> (R (8, 36, 380, 26), Str ("Find by name"), 12.5f); e.e.setText (find, false); q.note (R (396, 36, 138, 26), "", col (T().muted), 11.5f, Just::centredRight).live = [&H] { const int n = (int) listed (H).size(); return Str (n) + (n == 1 ? " preset" : " presets"); }; auto& l = q.add<Names> (R (8, 72, 528, (float) q.getHeight() - 82)); auto *ed = &e.e; auto* li = &l; e.e.onTextChange = [ed, li] { find = ed->getText().trim(); li->top = 0; li->repaint(); }; });
        auto& right = p.panel (R (868, 50, 404, 622), { { "Preset", a }, { "Ties", a }, { "Similar", a }, { "Cross", a }, { "Randomise", a, 0, [&h] { return h.st().lockGroups != 0; } }, { "Save", a } }, [] (Panel& q, int t)
        {
            Host& H = q.h; const Col m = col (T().muted); const int now = H.p.getPresetIndex(); const Str name = now >= 0 && now < H.p.numPresets() ? H.p.presetName (now) : Str ("Unsaved");
            if (t == 0)
            {
                auto& n = q.note (R (10, 34, 280, 26), name, col (T().text)); n.f = plex (18, 2); q.note (R (290, 34, 104, 26), "", m, 11.5f, Just::centredRight).live = [&H] { return H.p.presetIsEdited() ? Str ("changed") : Str(); };
                const Str about = now >= 0 && now < H.p.numPresets() ? H.p.presetDescription (now) : Str(); const auto lines = wrapped (about, plex (12.5f), 372); const float dy = 17.0f * (float) juce::jmin (3, lines.size()) + (lines.isEmpty() ? 0.0f : 6.0f); for (int i = 0; i < juce::jmin (3, lines.size()); ++i) q.note (R (10, 60 + 17.0f * (float) i, 384, 17), lines[i], col (T().text2), 12.5f);
                struct Waves { std::array<float, kLayers> peak {}; }; auto Wv = std::make_shared<Waves>(); static const auto rowOf = [] (R r, int l) { const float H_ = (r.getHeight() - 14) / kLayers; return R (r.getX() + 10, r.getY() + 7 + H_ * (float) l, r.getWidth() - 20, H_ - 3); };
                lightBox (q.display (R (8, 66 + dy, 388, 230 - dy), {}), [&H] { std::uint64_t k = 0; for (int l = 0; l < kLayers; ++l) k = k * 31 + (std::uint64_t) H.engineOf (l); return k; }, [&H] (G& g, R r) { for (int l = 0; l < kLayers; ++l) { const int e = H.engineOf (l); const R b = rowOf (r, l); text (g, Str (l + 1), b.withWidth (14), plex (12, 2), slotCol (l, e < kEngines ? 1.0f : 0.35f)); text (g, names::engine[e], R (b.getX() + 20, b.getY(), 90, b.getHeight()), e < kEngines ? plex (14, 2) : plex (11.5f), col (Scr().text, e < kEngines ? 1.0f : 0.45f)); } },
                [&H, Wv] (Light& L, R r)
                {
                    static const std::array<Tint, kLayers> tint = [] { std::array<Tint, kLayers> t; for (int l = 0; l < kLayers; ++l) t[(size_t) l] = Tint (slotCol (l)); return t; }();
                    for (int l = 0; l < kLayers; ++l)
                    {
                        if (H.engineOf (l) >= kEngines) continue; const R b = rowOf (r, l), z (b.getX() + 112, b.getY() + 1, 160, b.getHeight() - 2); const auto& t = tint[(size_t) l]; if (! H.sounding) { L.line ({ z.getX(), z.getCentreY() }, { z.getRight(), z.getCentreY() }, t.main, 0.35f, 0.35f, 1.2f); continue; }
                        const auto& y = H.v.layerWave[(size_t) l]; float pk = 0.02f; for (float x : y) pk = juce::jmax (pk, std::abs (x)); float& p0 = Wv->peak[(size_t) l]; p0 = juce::jmax (pk, p0 * 0.92f); P2 c[96]; glow (L, c, trace (c, y.data(), 96, z, -p0, p0), t, z.getCentreY(), 0.30f + 0.25f * juce::jlimit (0.0f, 1.0f, 1 + juce::Decibels::gainToDecibels (H.v.layerLevel[(size_t) l], -48.0f) / 48), 0.14f, 1.4f);
                    }
                }, [&H] (G& g, R r) { for (int l = 0; l < kLayers; ++l) if (H.engineOf (l) < kEngines) text (g, show (H.get (layerP (l, lLevel)), "dB", 1, false), rowOf (r, l), plex (11.5f), col (Scr().text2), Just::centredRight); }).grid = false;
                auto fact = [&] (float x, const Str& s, std::function<Str()> f) { q.note (R (x, 304, 97, 18), "", col (T().text), 13, Just::centred, 1).live = std::move (f); q.note (R (x, 322, 97, 15), s, m, 11.5f, Just::centred); }; fact (8, "Layers", [&H] { int n = 0; for (int l = 0; l < kLayers; ++l) n += H.engineOf (l) < kEngines; return Str (n); }); fact (105, "Ties", [&H] { return Str (tieCount (H)); }); fact (202, "Matrix rows", [&H] { int n = 0; for (auto& r : H.st().row) n += r.used(); return Str (n); }); fact (299, "CPU", [&H] { return Str (juce::roundToInt (H.v.cpu * 100)) + " %"; });
                q.note (R (12, 352, 200, 16), "Macros", col (T().text2), 12, Just::centredLeft, 1); for (int i = 0; i < 8; ++i) { const Str own (H.st().macroName[(size_t) i].data()); q.dial (pMacros + i, 56.5f + 97.0f * (float) (i % 4), 406 + 106.0f * (float) (i / 4), 24, own.isNotEmpty() ? own : Str (control (pMacros + i).name).fromFirstOccurrenceOf (" ", false, false).fromFirstOccurrenceOf (" ", false, false), col (T().value)); }
            }
            else if (t == 1) { tieList (q, 36, 34); }
            else if (t == 2) { q.note (R (12, 36, 246, 20), "Most like the sound you have now", m, 12); q.note (R (262, 36, 130, 20), "", m, 11.5f, Just::centredRight).live = [&H] { const float d = H.p.shop().likeDone; return d < 1 ? "listening, " + Str (juce::roundToInt (100 * d)) + " %" : Str(); }; q.add<LikeList> (R (8, 64, 388, 546)); }
            else if (t == 3) crossTab (q); else if (t == 4) randomise (q);
            else
            {
                const bool mine = H.p.isUserPreset (now); auto field = [&] (float y, const char* cap, const Str& hint, const Str& txt, int most) { q.note (R (12, y, 380, 18), cap, m, 11.5f); auto& e = q.add<Entry> (R (8, y + 19, 388, 28), hint, 13.0f); e.e.setInputRestrictions (most); e.e.setText (txt, false); return &e.e; }; auto words = [] (const auto& w) { return Str::fromUTF8 (text::getWords (w).c_str()); };
                auto* ed = field (40, "Name", "A name for this sound", mine || (now == 0 && name != "Plain") ? name : Str(), 80); q.note (R (12, 96, 380, 18), "Type", m, 11.5f); juce::StringArray kinds { "No type" }; for (auto* k : kKind) kinds.add (k); q.menu (R (8, 115, 388, 24), kinds, [&H] { return (int) H.st().presetType + 1; }, [&H] (int i) { H.edit ([i] (State& s) { s.presetType = (std::int8_t) (i - 1); }); });
                auto* tg = field (150, "Tags", "dark, metal, slow", words (H.st().tags), 90);
                {   static const char* const chip[7] = { "dark", "metal", "huge", "wet", "slow", "hit", "eerie" };
                    for (int i = 0; i < 7; ++i) { const Str w_ = chip[i]; auto& b = q.button (R (58 + 47.5f * (float) i, 149, 45, 17), w_, [tg, w_] { juce::StringArray have; have.addTokens (tg->getText(), ",", {}); have.trim(); have.removeEmptyStrings(); if (have.contains (w_, true)) have.removeString (w_, true); else have.add (w_); tg->setText (have.joinIntoString (", "), juce::sendNotification); }); b.px = 10.5f; b.tip = "Add or take off this tag."; } } auto* au = field (206, "Made by", "Your name", words (H.st().author), 45); auto armed = std::make_shared<Str>();
                auto keep = [&H, tg, au] { const auto t = tg->getText().trim().toStdString(), a = au->getText().trim().toStdString(); if (t != text::getWords (H.st().tags) || a != text::getWords (H.st().author)) H.edit ([&] (State& s) { text::setWords (s.tags, t); text::setWords (s.author, a); }); };
                auto& sv = q.button (R (216, 268, 180, 26), "Save", [&H, ed, keep, armed] { const Str n = ed->getText().trim(); if (n.isEmpty()) { H.status = "Give it a name first."; return; } if (H.p.userPresetExists (n) && *armed != n) { *armed = n; H.status = "There is already a preset called " + n + ". Click Save again to replace it."; return; } keep(); H.status = H.p.saveUserPreset (n) ? n + " is saved." : "This could not be saved."; H.remake(); }); sv.tip = "Keeps the dials, ties, curves, macro names and sounds.";
                auto& rn = q.button (R (112, 268, 98, 26), "Rename", [&H, ed] { const Str n = ed->getText().trim(); H.status = n.isNotEmpty() && H.p.renameUserPreset (H.p.getPresetIndex(), n) ? "It is now called " + n + "." : Str ("It could not be renamed."); H.remake(); }); rn.enabled = [&H] { return H.p.isUserPreset (H.p.getPresetIndex()); }; rn.tip = "Gives the loaded preset the name above.";
                auto sure = std::make_shared<bool> (false); auto& dl = q.button (R (8, 268, 98, 26), "Delete", [&H, sure] { const int i = H.p.getPresetIndex(); const Str n = H.p.presetName (i); if (! *sure) { *sure = true; H.status = "Click Delete again to remove " + n + " for good."; return; } H.status = H.p.deleteUserPreset (i) ? n + " is deleted." : "It could not be deleted."; H.remake(); }); dl.enabled = rn.enabled; dl.tip = "Deletes the loaded preset's file.";
            }
        }); right.make();
        footBar (p, R (8, 678, 1264, 120), 2, false); return u;
    }
}
