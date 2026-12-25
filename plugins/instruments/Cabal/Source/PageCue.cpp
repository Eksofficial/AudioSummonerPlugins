// Cabal: CUE, the first page. The whole sound on one screen: the composer, Epic and Bass, the eight layers over time, the chosen layer's
// dials, takes and export. Everything here moves controls and state the other pages also show; nothing is only here.
#include "CabalEditor.h"
#include "CabalCompose.h"

namespace cnc::ui
{
    namespace
    {
        constexpr float kLeftW = 270, kTimeX = 286, kHeadW = 270, kTrackX = kTimeX + kHeadW + 4, kTrackW = 1264 - kTrackX, kTimeTop = 52, kRulerH = 32;
        int timeUnit = 0;                                                       // 0 seconds, 1 frames at 30, 2 frames at 60 (every window of this run)
        float fpsNow() { return timeUnit == 2 ? 60.0f : 30.0f; }
        Str atTime (float s) { return timeUnit == 0 ? Str (s, 2) + " s" : "frame " + Str (juce::roundToInt (s * fpsNow())) + ", " + Str (s, 2) + " s"; }

        // ---- where a layer lies in time, from its amp envelope and the length of the note Play holds
        struct Span
        {
            EnvSet e; float beat = 1, start = 0, end = 0, key = 2; bool used = false, silent = false, held = false, cut = false;   // held: it sustains; cut: the sound ends exactly at the key
        };
        Span spanOf (Host& h, int l)
        {
            Span s; const auto& g = h.st().gesture; s.used = h.engineOf (l) < kEngines; s.e = envOf (h, 0, l);
            s.beat = h.on (layerS (l, sAmpSync)) ? (float) (60.0 / (h.p.tempo() > 1 ? h.p.tempo() : 120.0)) : 1.0f;
            s.key = juce::jlimit (0.05f, 60.0f, g.seconds); s.start = s.e.delay; s.held = s.e.sustain > 0.001f || s.e.loop; s.cut = g.on && g.exact && g.ends == 0;
            const float body = s.e.attack + s.e.hold + s.e.decay;
            s.silent = s.start >= s.key - 1.0e-4f;                               // the key is let go before the layer begins: it never sounds
            if (s.silent) s.end = s.start + juce::jmax (0.05f, body);
            else s.end = ! s.held && s.start + body <= s.key ? s.start + body : s.key + s.e.release;
            if (s.cut && ! s.silent) s.end = juce::jmin (s.end, s.key);
            return s;
        }
        float niceUp (float v) { for (float n : { 0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 2.5f, 3.0f, 4.0f, 5.0f, 6.0f, 8.0f, 10.0f, 12.0f, 15.0f, 20.0f, 25.0f, 30.0f, 40.0f, 50.0f, 60.0f, 80.0f }) if (v <= n) return n; return 100.0f; }

        // ---- the eight lanes against the ruler
        struct Timeline : Ctl
        {
            explicit Timeline (Host& x) : Ctl (x) { setTitle ("The layers over time"); setWantsKeyboardFocus (true); }
            enum What { none, move, stretch, flag };
            What what = none; int lane = -1; float range = 4, grab = 0, start0 = 0, sustain0 = 100; bool began = false; Span at0; std::uint64_t key = 0; float head = -1;
            std::array<std::vector<float>, kLayers> shape {}; std::array<Span, kLayers> span {};
            float laneH() const { return ((float) getHeight() - kRulerH) / kLayers; }
            float xOf (float s) const { return s / range * (float) getWidth(); }
            float tOf (float x) const { return x / (float) getWidth() * range; }
            R laneBox (int l) const { return { 0, kRulerH + laneH() * (float) l + 1, (float) getWidth(), laneH() - 3 }; }
            float snap (float s, bool fine) const { if (fine) return s; const float step = timeUnit == 0 ? 0.01f : 1.0f / fpsNow(); return std::round (s / step) * step; }
            bool heard (int l) const
            {
                bool solo = false; for (int k = 0; k < kLayers; ++k) solo = solo || (h.on (layerP (k, lSolo)) && h.engineOf (k) < kEngines);
                return ! h.on (layerP (l, lMute)) && (! solo || h.on (layerP (l, lSolo)));
            }
            std::uint64_t now() const
            {
                std::uint64_t k = 1469598103934665603ull; const auto& g = h.st().gesture;
                k = stir (k, g.seconds); k = stir (k, (float) (g.on + 2 * g.exact + 4 * g.ends)); k = stir (k, (float) h.layer); k = stir (k, (float) timeUnit); k = stir (k, (float) (getWidth() + 3000 * getHeight()));
                for (int l = 0; l < kLayers; ++l)
                {
                    const auto s = spanOf (h, l); k = stir (k, (float) h.engineOf (l)); k = stir (k, heard (l) ? 1.0f : 0.0f);
                    for (float v : { s.e.delay, s.e.attack, s.e.hold, s.e.decay, s.e.sustain, s.e.release, s.e.curve, s.e.loop ? 1.0f : 0.0f }) k = stir (k, v);
                    if (s.e.drawn != nullptr) for (int i = 0; i < s.e.drawn->n; ++i) { k = stir (k, s.e.drawn->p[(size_t) i].x); k = stir (k, s.e.drawn->p[(size_t) i].y); k = stir (k, s.e.drawn->p[(size_t) i].bend); }
                }
                return k;
            }
            void measure()
            {
                float most = juce::jlimit (0.05f, 60.0f, h.st().gesture.seconds);
                for (int l = 0; l < kLayers; ++l) { span[(size_t) l] = spanOf (h, l); if (span[(size_t) l].used) most = juce::jmax (most, span[(size_t) l].end); }
                if (what == none) range = niceUp (most * 1.04f);                  // the scale stands still while something is dragged
                for (int l = 0; l < kLayers; ++l)
                {
                    auto& y = shape[(size_t) l]; y.clear(); const auto& s = span[(size_t) l]; if (! s.used || s.silent) continue;
                    const float x0 = xOf (s.start), x1 = xOf (s.end); const int n = juce::jlimit (2, 1600, (int) (x1 - x0) + 1); y.resize ((size_t) n);
                    Env env; env.prepare (4000); EnvSet e = s.e; e.delay = 0; env.set (e); env.start (1.0f, false);
                    const float per = tOf ((x1 - x0) / (float) (n - 1)); float t = 0; double owed = 0; bool let = false;
                    for (int i = 0; i < n; ++i)
                    {
                        y[(size_t) i] = juce::jlimit (0.0f, 1.0f, env.value());
                        if (! let && s.start + t + per >= s.key) { env.release(); let = true; }
                        owed += (double) per * 4000.0; const int m = (int) owed; owed -= m; if (m > 0) env.advance (m); t += per;
                    }
                }
            }
            void tick() override
            {
                const auto k = now(); if (k != key) { key = k; measure(); repaint(); }
                const float p = h.p.gestureProgress(); if (p != head) { head = p; repaint(); }
            }
            void paint (G& g) override
            {
                if (key == 0) { key = now(); measure(); }
                const float W = (float) getWidth(), H = (float) getHeight();
                // the ruler
                {
                    float step; if (timeUnit == 0) { step = 0.1f; for (float v : { 0.1f, 0.2f, 0.25f, 0.5f, 1.0f, 2.0f, 5.0f, 10.0f, 20.0f }) { step = v; if (xOf (v) >= 58) break; } }
                    else { step = 1; for (float v : { 1.0f, 2.0f, 5.0f, 10.0f, 15.0f, 30.0f, 60.0f, 150.0f, 300.0f, 600.0f }) { step = v / fpsNow(); if (xOf (step) >= 46) break; } }
                    for (int i = 0; (float) i * step <= range + 1.0e-4f; ++i)
                    {
                        const float t = (float) i * step, x = xOf (t); g.setColour (col (T().line2)); g.fillRect (R (juce::jmin (x, W - 1), 2, 1, 8));
                        const Str s = timeUnit == 0 ? Str (t, step < 0.2f || std::abs (step - 0.25f) < 0.01f ? 2 : step < 1 ? 1 : 0) + " s" : Str (juce::roundToInt (t * fpsNow()));
                        if (x + 40 <= W) text (g, s, R (x + 3, 0, 46, 13), mono (9.5f), col (T().muted));
                    }
                }
                const float keyAt = juce::jlimit (0.05f, 60.0f, h.st().gesture.seconds);
                for (int l = 0; l < kLayers; ++l)
                {
                    const R b = laneBox (l); const auto& s = span[(size_t) l]; const bool sel = h.layer == l && ! h.onInput;
                    g.setColour (col (T().inset)); g.fillPath (tile (b, 4));
                    if (sel) { g.setColour (col (T().accent, 0.85f)); g.strokePath (tile (b.reduced (0.5f), 4), juce::PathStrokeType (1.2f)); }
                    if (! s.used) { text (g, "Empty. Click to add a layer.", b.withTrimmedLeft (10), plex (11.5f), col (kDark.muted)); continue; }
                    const Col k = slotCol (l); const float a = heard (l) ? 1.0f : 0.35f; const float x0 = xOf (s.start), x1 = juce::jmax (x0 + 3, xOf (s.end));
                    const R c (x0, b.getY() + 2, x1 - x0, b.getHeight() - 4);
                    if (s.silent)
                    {
                        g.setColour (k.withAlpha (0.55f)); juce::Path p = tile (c, 3), d; const float q[] = { 4, 3 }; juce::PathStrokeType (1).createDashedStroke (d, p, q, 2); g.fillPath (d);
                        const Str why ("starts after the key is let go: not heard"); const float tw = wide (why, plex (10.5f)) + 8; text (g, why, R (juce::jlimit (4.0f, W - tw - 4, x0 + 6), c.getY(), tw, c.getHeight()), plex (10.5f), col (kDark.value)); continue;
                    }
                    g.setColour (k.withAlpha (0.10f * a)); g.fillPath (tile (c, 3));
                    const auto& y = shape[(size_t) l]; if (y.size() > 1)
                    {
                        juce::Path top, fill; const float base = c.getBottom(), tall = c.getHeight() - 2;
                        for (size_t i = 0; i < y.size(); ++i) { const P2 q (x0 + (x1 - x0) * (float) i / (float) (y.size() - 1), base - tall * y[i]); if (i == 0) { top.startNewSubPath (q); fill.startNewSubPath (x0, base); fill.lineTo (q); } else { top.lineTo (q); fill.lineTo (q); } }
                        fill.lineTo (x1, base); fill.closeSubPath(); g.setColour (k.withAlpha (0.42f * a)); g.fillPath (fill); g.setColour (k.withAlpha (0.95f * a)); g.strokePath (top, juce::PathStrokeType (1.3f));
                    }
                    g.setColour (k.withAlpha (0.55f * a)); g.strokePath (tile (c.reduced (0.5f), 3), juce::PathStrokeType (1));
                    g.setColour (k.withAlpha (a)); g.fillRect (R (x1 - 4, c.getY() + 2, 3, c.getHeight() - 4)); g.fillRect (R (x0, c.getY(), 2, c.getHeight()));
                }
                // where the key is let go (and, for an exact gesture, where the sound ends)
                {
                    const float x = juce::jmin (xOf (keyAt), W - 1); g.setColour (col (T().accent, 0.8f));
                    for (float y = 24; y < H - 2; y += 7) g.fillRect (R (x - 0.6f, y, 1.2f, 4));
                    const Str s = h.st().gesture.on && h.st().gesture.exact ? "end" : "key up"; const float tw = wide (s, plex (10.5f, 1)) + 12; const R f (juce::jlimit (0.0f, W - tw, x - tw / 2), 14, tw, 15);
                    g.fillPath (tile (f, 3)); text (g, s, f, plex (10.5f, 1), inkOn (col (T().accent)), Just::centred);
                }
                if (head >= 0) { const float x = juce::jmin (xOf (head * keyAt), W - 1); g.setColour (col (kDark.value, 0.9f)); g.fillRect (R (x - 0.7f, kRulerH, 1.4f, H - kRulerH)); }
            }
            int laneAt (float y) const { const int l = (int) ((y - kRulerH) / laneH()); return y < kRulerH ? -1 : juce::jlimit (0, kLayers - 1, l); }
            What hit (P2 p, int& l) const
            {
                l = laneAt (p.y); if (l < 0) return std::abs (p.x - xOf (juce::jlimit (0.05f, 60.0f, h.st().gesture.seconds))) < 40 ? flag : none;
                const auto& s = span[(size_t) l]; if (! s.used) return none; const float x0 = xOf (s.start), x1 = juce::jmax (x0 + 3, xOf (s.end));
                if (! s.silent && p.x >= juce::jmax (x1 - 9, x0 + (x1 - x0) * 0.5f) && p.x <= x1 + 7) return stretch;
                return p.x >= x0 - 4 && p.x <= x1 + 4 ? move : none;
            }
            Str say (int l) const
            {
                const auto& s = span[(size_t) l]; return h.nodeName (l) + (s.silent ? " starts at " + atTime (s.start) + ", after the key is let go: it is not heard." : ": starts at " + atTime (s.start) + ", ends at " + atTime (s.end) + ". Drag the block to move it, its right edge for length.");
            }
            void mouseMove (const juce::MouseEvent& e) override
            {
                int l = -1; const auto w = hit (e.position, l); setMouseCursor (w == stretch || w == flag ? juce::MouseCursor::LeftRightResizeCursor : w == move ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
                if (w == flag) h.status = "Drag to set how long Play holds the key: " + atTime (juce::jlimit (0.05f, 60.0f, h.st().gesture.seconds)) + ".";
                else if (l >= 0 && span[(size_t) l].used) h.status = say (l);
            }
            void mouseDown (const juce::MouseEvent& e) override
            {
                what = none; began = false; int l = -1; const auto w = hit (e.position, l);
                if (l >= 0) h.look (l, h.tie);
                if (e.mods.isPopupMenu()) { if (l >= 0) layerMenu (l); return; }
                if (w == none) { if (l >= 0 && ! span[(size_t) l].used) openEnginePicker (h, *this, l); return; }
                what = w; lane = l; grab = tOf (e.position.x);
                if (w == flag) { grab = juce::jlimit (0.05f, 60.0f, h.st().gesture.seconds) - grab; return; }
                at0 = span[(size_t) l]; start0 = at0.start; sustain0 = h.get (layerP (l, lS));
            }
            std::vector<int> open;                                              // controls begun in this drag
            void set (int c, float v) { if (std::find (open.begin(), open.end(), c) == open.end()) { h.p.begin (c); open.push_back (c); } h.p.setValue (c, v); }
            void mouseDrag (const juce::MouseEvent& e) override
            {
                if (what == none || e.mods.isPopupMenu() || (! began && std::abs (e.getDistanceFromDragStartX()) < 3)) return; began = true; const bool fine = e.mods.isShiftDown();
                if (what == flag) { const float v = juce::jlimit (0.05f, 60.0f, snap (tOf (e.position.x) + grab, fine)); h.edit ([v] (State& s) { s.gesture.seconds = v; }); h.status = "Play holds the key for " + atTime (v) + "."; }
                else if (what == move)
                {
                    const float v = juce::jlimit (0.0f, 10.0f * at0.beat, snap (start0 + tOf (e.position.x) - grab, fine));
                    set (layerS (lane, sDelay), v / at0.beat); if (! h.on (layerS (lane, sFromDelay))) set (layerS (lane, sFromDelay), 1.0f);      // the engine begins there too, not only the volume
                    h.status = h.nodeName (lane) + " starts at " + atTime (v) + ".";
                }
                else
                {
                    const float body0 = at0.start + at0.e.attack + at0.e.hold;
                    float to = juce::jmax (body0 + 0.001f, snap (tOf (e.position.x), fine)); if (at0.cut) to = juce::jmin (to, at0.key);
                    if (to <= at0.key + 1.0e-4f)
                    {                                                            // it ends while the key is down: a one-shot, its decay sets the end
                        set (layerP (lane, lS), 0.0f); set (layerP (lane, lD), juce::jlimit (0.001f, 30.0f, (to - body0) / at0.beat));
                    }
                    else
                    {                                                            // past the key: the release sets the end
                        set (layerP (lane, lS), sustain0); if (sustain0 <= 0.1f) set (layerP (lane, lD), juce::jlimit (0.001f, 30.0f, (to - body0) / at0.beat));
                        set (layerP (lane, lR), juce::jlimit (0.001f, 30.0f, (to - at0.key) / at0.beat));
                    }
                    h.status = h.nodeName (lane) + " ends at " + atTime (to) + (to <= at0.key && sustain0 > 0.1f ? ". It now fades out by itself (Sustain 0, Decay)." : ".");
                }
                measure(); key = now(); repaint();
            }
            void mouseUp (const juce::MouseEvent&) override
            {
                const What w = std::exchange (what, none); if (! began || (w != move && w != stretch)) { if (began) { key = 0; repaint(); } return; }
                // a sound without a gesture: the key Play holds grows so that every layer is still heard
                const auto& g = h.st().gesture;
                if (! g.on)
                {
                    float need = 0, last = 0;
                    for (int l = 0; l < kLayers; ++l) { const auto s = spanOf (h, l); if (! s.used) continue; need = juce::jmax (need, s.start + s.e.attack + s.e.hold + (s.held ? 0.25f : s.e.decay)); last = juce::jmax (last, s.end); }
                    const bool longer = need > g.seconds + 1.0e-3f;
                    if (longer || (g.exact && last > g.seconds + 1.0e-3f))
                    {
                        const float v = longer ? juce::jlimit (0.05f, 60.0f, std::ceil (need * 10.0f) / 10.0f) : g.seconds;
                        h.edit ([v] (State& s) { s.gesture.seconds = v; s.gesture.exact = false; });
                        if (longer) h.status = "The key is now held for " + atTime (v) + ", so that every layer is heard.";
                    }
                }
                for (int c : open) h.p.end (c); open.clear(); key = 0; repaint();
            }
            void layerMenu (int l)
            {
                juce::PopupMenu m; const bool has = h.engineOf (l) < kEngines; auto* H = &h; m.addSectionHeader ("Layer " + Str (l + 1));
                m.addItem ("Choose its engine", [this, l] { openEnginePicker (h, *this, l); });
                m.addItem ("Mute", has, h.on (layerP (l, lMute)), [H, l] { H->change (layerP (l, lMute), H->on (layerP (l, lMute)) ? 0.0f : 1.0f); });
                m.addItem ("Hear it alone", has, h.on (layerP (l, lSolo)), [H, l] { H->change (layerP (l, lSolo), H->on (layerP (l, lSolo)) ? 0.0f : 1.0f); });
                m.addItem ("Empty it", has, false, [H, l] { H->setEngine (l, eEmpty); });
                m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withDeletionCheck (*this).withParentComponent (h.root).withMousePosition());
            }
            void mouseDoubleClick (const juce::MouseEvent& e) override { const int l = laneAt (e.position.y); if (l >= 0 && ! span[(size_t) l].used) openEnginePicker (h, *this, l); }
            bool keyPressed (const juce::KeyPress& k) override
            {
                using K = juce::KeyPress; if (k.isKeyCode (K::upKey) || k.isKeyCode (K::downKey)) { h.look (juce::jlimit (0, kLayers - 1, h.layer + (k.isKeyCode (K::upKey) ? -1 : 1)), h.tie); return true; }
                const int d = k.isKeyCode (K::rightKey) ? 1 : k.isKeyCode (K::leftKey) ? -1 : 0; if (d == 0 || h.engineOf (h.layer) >= kEngines) return false;
                const int c = layerS (h.layer, sDelay); h.change (c, juce::jlimit (0.0f, 10.0f, h.get (c) + (float) d * (timeUnit == 0 ? 0.01f : 1.0f / fpsNow()))); return true;
            }
        };

        // ---- the left of a lane: number and colour; a click chooses the layer
        struct LaneHead : Ctl
        {
            LaneHead (Host& x, int n) : Ctl (x), l (n) { tip = "Click to choose the layer. Its engine's name changes the engine."; } int l, was = -1;
            void tick() override { const int n = (h.layer == l) + 2 * h.engineOf (l); if (n != was) { was = n; repaint(); } }
            void paint (G& g) override
            {
                const auto r = getLocalBounds().toFloat(); const bool sel = h.layer == l && ! h.onInput, used = h.engineOf (l) < kEngines;
                face (g, r, Face::key, 5, col (sel ? T().panel : T().card));
                if (sel) { g.setColour (col (T().accent)); g.strokePath (tile (r.reduced (0.7f), 4.5f), juce::PathStrokeType (1.4f)); }
                g.setColour (used ? slotPage (l) : col (T().line2)); g.fillEllipse (R (9, 9).withCentre ({ 12, r.getCentreY() }));
                text (g, Str (l + 1), R (20, 0, 14, r.getHeight()), plex (12.5f, 2), col (used ? T().text : T().muted), Just::centred);
            }
            void mouseDown (const juce::MouseEvent&) override { h.look (l, h.tie); }
        };

        struct LaneLevel : ValueCtl
        {
            using ValueCtl::ValueCtl;
            void paint (G& g) override
            {
                const auto r = getLocalBounds().toFloat(); g.setColour (col (&T() == &kLight ? T().tabClosed : T().inset)); g.fillPath (tile (r, 3)); ring (g, r);
                if (box == nullptr) text (g, Str (h.get (c), 1), r, mono (10.5f), col (h.touched == c ? T().accentText : T().text), Just::centred);
            }
        };

        // ---- EPIC and BASS
        struct BigDial : Knob
        {
            BigDial (Host& x, int control_, const Str& t, Col k) : Knob (x, control_, "", k), title (t) { rad = 36; setTitle (t); }
            Str title;
            void paint (G& g) override
            {
                Knob::paint (g); const P2 m = mid();
                if (box == nullptr) text (g, Str (juce::roundToInt (h.get (c))) + "%", R (2 * rad, 26).withCentre (m), serif (20), col (h.touched == c ? T().accentText : T().text), Just::centred);
                text (g, title, R (0, m.y + rad + 7, (float) getWidth(), 24), fell (21), col (T().text), Just::centred);
            }
        };

        // ---- HIT: one note, as a key struck. Held as long as the button is, and at least a second
        struct Hit : Ctl
        {
            explicit Hit (Host& x) : Ctl (x) { setWantsKeyboardFocus (true); setTitle ("Hit"); tip = "Strikes the sound once, like a key. Hold it to sustain."; }
            ~Hit() override { release(); }
            int down = -1; bool let = true; juce::uint32 since = 0;
            void strike() { release(); down = juce::jlimit (0, 127, (int) h.st().gesture.note); since = juce::Time::getMillisecondCounter(); let = false; h.p.keys.noteOn (1, down, 100.0f / 127.0f); repaint(); }
            void release() { if (down >= 0) { h.p.keys.noteOff (1, down, 0); down = -1; } }
            void later()
            {
                const auto held = juce::Time::getMillisecondCounter() - since; if (held >= 1000) { release(); repaint(); return; }
                juce::Component::SafePointer<Hit> s (this); juce::Timer::callAfterDelay ((int) (1000 - held) + 5, [s] { if (s != nullptr && s->let && s->down >= 0) s->later(); });
            }
            void mouseDown (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) strike(); }
            void mouseUp (const juce::MouseEvent&) override { if (down >= 0) { let = true; later(); } }
            bool keyPressed (const juce::KeyPress& k) override { if (! k.isKeyCode (juce::KeyPress::returnKey)) return false; strike(); let = true; later(); return true; }
            void paint (G& g) override
            {
                const auto r = getLocalBounds().toFloat(); face (g, r, down >= 0 ? Face::down : Face::key, 6, col (T().card)); g.setColour (col (T().accent, down >= 0 ? 1.0f : 0.7f)); g.strokePath (tile (r.reduced (0.7f), 5.5f), juce::PathStrokeType (1.3f)); ring (g, r, 6);
                text (g, "HIT", r, plex (13, 2), col (T().text), Just::centred);
            }
        };

        // ---- this very sound as a file: rendered on a click, then dragged out
        struct OneFile
        {
            std::string of;                                                     // the sound the render in the shop was made from
            static Shop::Order order (Host& h)
            {
                Shop::Order o; const auto& g = h.st().gesture; o.kind = g.on ? Shop::gesture : Shop::note; o.keys = { (int) g.note }; o.hold = juce::jlimit (0.05f, 60.0f, g.seconds); o.tail = 12; return o;
            }
        };

        struct Cue : Page
        {
            Timeline* time = nullptr; Panel* layerPanel = nullptr; Panel* foot = nullptr;
            struct Lane { Ctl* head; Button *name, *m, *s, *tie; LaneLevel* level; }; std::array<Lane, kLayers> lanes {};
            std::vector<std::function<void (float)>> placers;                    // what moves when the foot grows: given the foot of the upper part
            float mainFoot = 0; int tieSeen = -1; std::shared_ptr<OneFile> one = std::make_shared<OneFile>(); std::vector<Note*> captions;

            void placed (juce::Component& c, std::function<R (float)> at) { auto* p = &c; placers.push_back ([p, at] (float y) { p->setBounds (at (y).toNearestInt()); }); }
            Note& caption (const Str& s, std::function<R (float)> at, float px = 11.5f, Col k = col (T().muted), Just j = Just::centredLeft, int w = 0) { auto& n = add<Note> (R(), s, px, k, j, w); placed (n, std::move (at)); return n; }
            Button& key (const Str& s, std::function<void()> go, std::function<R (float)> at) { auto& b = add<Button> (R(), s, std::move (go)); placed (b, std::move (at)); return b; }

            explicit Cue (Host& x) : Page (x)
            {
                composer(); epicBass(); timeline(); layerDials(); takes();
                foot = &footBar (*this, R (8, 754, 1264, 44), 0, true); foot->onTab = [this] (int) { layout(); layerPanel->make(); };
                back = [this] (G& g)
                {
                    const float y = mainFoot; auto plate_ = [&g] (R r) { face (g, r, Face::plate, 8, col (T().panel)); };
                    plate_ (R (8, kTimeTop, kLeftW, 138)); plate_ (R (8, kTimeTop + 144, kLeftW, y - kTimeTop - 144)); plate_ (R (kTimeX - 4, kTimeTop, 1272 - kTimeX + 4, y - kTimeTop)); plate_ (R (8, y + 132, 1264, 100));
                    g.setColour (col (T().line)); g.fillRect (R (8 + kLeftW / 2, kTimeTop + 156, 1, y - kTimeTop - 168));
                };
                layout();
            }
            void layout()
            {
                const int hf = foot->cur == 0 ? 44 : 104, yf = 798 - hf; foot->setBounds (8, yf, 1264, hf);
                mainFoot = (float) (yf - 8 - 100 - 6 - 126); for (auto& p : placers) p (mainFoot); repaint();
            }

            // ---- Compose
            void composer()
            {
                caption ("Compose", [] (float) { return R (18, kTimeTop + 4, 120, 22); }, 17, col (T().text), Just::centredLeft, 0).f = fell (19);
                auto pick = [this] (int row, const char* cap, juce::StringArray items, int CabalProcessor::* what, const char* tip)
                {
                    const float y = kTimeTop + 29 + 25.0f * (float) row; auto* H = &h;
                    caption (cap, [y] (float) { return R (18, y, 60, 21); });
                    auto& m = add<Menu> (R(), std::move (items), [H, what] { return H->p.*what; }, [H, what] (int v) { H->p.*what = v; }); m.tip = tip; placed (m, [y] (float) { return R (80, y, kLeftW - 82, 21); });
                };
                pick (0, "Action", list (cnc::compose::kAction), &CabalProcessor::composeAction, "What happens. Compose writes a new sound from these three.");
                pick (1, "Material", list (cnc::compose::kMaterial), &CabalProcessor::composeMaterial, "What it is made of.");
                pick (2, "Size", list (cnc::compose::kSize), &CabalProcessor::composeSize, "How big it is.");
                auto& go = key ("Compose", [this] { compose (false); }, [] (float) { return R (18, kTimeTop + 106, 158, 25); }); go.on = [] { return true; }; go.px = 13; go.tip = "Writes the sound from Action, Material and Size. Every layer can then be edited; Undo brings back what you had.";
                key ("Again", [this] { compose (true); }, [] (float) { return R (182, kTimeTop + 106, 86, 25); }).tip = "The same three choices, another sound.";
            }
            void compose (bool again)
            {
                if (again) h.p.composeSeed = (std::uint32_t) (juce::Random::getSystemRandom().nextInt (899999) + 100000);
                if (! h.p.applyComposed()) return;
                for (int l = 0; l < kLayers; ++l) if (h.engineOf (l) < kEngines) { h.look (l, 0); break; }
                h.status = h.p.presetName (h.p.getPresetIndex()) + " is composed."; h.remake();
                juce::Component::SafePointer<juce::Component> root (h.root); auto* p = &h.p; juce::Timer::callAfterDelay (150, [root, p] { if (root != nullptr && p->gestureReady()) p->playGesture (true); });      // heard at once, after the change has faded in
            }

            // ---- EPIC and BASS
            void epicBass()
            {
                auto col_ = [this] (float x, const char* title, int c, std::vector<std::pair<int, const char*>> more, const char* tip)
                {
                    auto& d = add<BigDial> (R(), c, title, col (T().value)); d.tip = tip; placed (d, [x] (float) { return R (x, kTimeTop + 141, 132, 114); });
                    const int n = (int) more.size(); int i = 0;
                    for (const auto& q : more)
                    {
                        auto& s = add<Slim> (R(), glob (q.first), q.second, col (T().value)); s.dragPx = 200; const int k = i++;
                        placed (s, [x, k, n] (float y) { const float top = kTimeTop + 262, step = juce::jmin (33.0f, (y - 4 - top) / 5.0f); juce::ignoreUnused (n); return R (x + 4, top + step * (float) k, 124, juce::jmin (29.0f, step - 2)); });
                    }
                };
                col_ (10, "EPIC", glob (uEpic), { { uTail, "Tail" }, { uTailTime, "Length" }, { uClip, "Clip" }, { uWidth, "Width" } }, "How big the whole sound is: scales Tail and Clip.");
                col_ (144, "BASS", glob (uBass), { { uSub, "Sub" }, { uSubTune, "Tune" }, { uSubDrop, "Drop" }, { uSubDecay, "Decay" }, { uPunch, "Punch" } }, "How much low end: scales Sub and Punch.");
            }

            // ---- the lanes
            void timeline()
            {
                time = &add<Timeline> (R()); placed (*time, [] (float y) { return R (kTrackX, kTimeTop + 2, kTrackW, y - kTimeTop - 6); });
                auto& play = key ("Play", [this]
                {
                    if (! h.p.gestureReady()) { h.status = "The gesture engine is still being built."; return; }
                    h.p.playGesture (! h.p.gestureRunning());
                }, [] (float) { return R (kTimeX + 4, kTimeTop + 4, 70, 26); });
                auto* H = &h; play.on = [H] { return H->p.gestureRunning(); }; play.tip = "Plays the sound, holding the key up to the flag on the ruler. Click again to stop.";
                play.icon = [H] (G& g, R r, Col k)
                {
                    const bool on = H->p.gestureRunning(); const float x = r.getX() + 14, y = r.getCentreY(); g.setColour (k);
                    if (on) g.fillRect (R (x - 4, y - 5, 10, 10)); else { juce::Path q; q.addTriangle (x - 4, y - 6, x - 4, y + 6, x + 7, y); g.fillPath (q); }
                    text (g, on ? "Stop" : "Play", r.withTrimmedLeft (24), plex (13, 2), k, Just::centredLeft);
                };
                auto& hit = add<Hit> (R()); placed (hit, [] (float) { return R (kTimeX + 80, kTimeTop + 4, 56, 26); });
                auto& unit = add<Seg> (R(), juce::StringArray { "s", "30 fps", "60 fps" }, [] { return timeUnit; }, [] (int v) { timeUnit = v; }); unit.tip = "The ruler in seconds or in frames."; placed (unit, [] (float) { return R (kTimeX + 148, kTimeTop + 7, 118, 20); });

                for (int l = 0; l < kLayers; ++l)
                {
                    auto row = [l] (float y) { const float H_ = (y - kTimeTop - 6 - kRulerH) / kLayers; return R (kTimeX, kTimeTop + 2 + kRulerH + H_ * (float) l + 1, kHeadW, H_ - 3); };
                    auto at = [row] (float x, float w, float hh) { return std::function<R (float)> ([row, x, w, hh] (float y) { const R r = row (y); return R (r.getX() + x, r.getCentreY() - hh / 2, w, juce::jmin (hh, r.getHeight())); }); };
                    auto& head = add<LaneHead> (R(), l); placed (head, row);
                    auto& name = key ("", [this, l] { h.look (l, h.tie); openEnginePicker (h, *this, l); }, at (36, 92, 26)); name.flat = true; name.setTitle ("Engine of layer " + Str (l + 1)); name.tip = "Click to choose this layer's engine.";
                    name.icon = [H, l] (G& g, R r, Col)
                    {
                        const int e = H->engineOf (l); const bool used = e < kEngines; const Str s = used ? Str (names::engine[e]) : Str ("+ Add");
                        text (g, s, r.withTrimmedLeft (4), plex (13, used ? 2 : 1), col (! used ? T().muted : H->layer == l ? T().accentText : T().text));
                        if (used) { juce::Path t; const P2 d (juce::jmin (r.getRight() - 6, r.getX() + 12 + wide (s, plex (13, 2))), r.getCentreY()); t.addTriangle (d.x - 3, d.y - 1.6f, d.x + 3, d.y - 1.6f, d.x, d.y + 2.2f); g.setColour (col (T().muted)); g.fillPath (t); }
                    };
                    auto& level = add<LaneLevel> (R(), layerP (l, lLevel), "Level", slotPage (l)); level.tip = "Layer " + Str (l + 1) + " level in dB: drag, or click to type."; level.dragPx = 200; placed (level, at (130, 46, 22));
                    auto& m = key ("M", [this, l] { h.change (layerP (l, lMute), h.on (layerP (l, lMute)) ? 0.0f : 1.0f); }, at (180, 22, 21)); m.on = [H, l] { return H->on (layerP (l, lMute)); }; m.fill = col (T().mute); m.tip = "Mute layer " + Str (l + 1);
                    auto& s = key ("S", [this, l] { h.change (layerP (l, lSolo), h.on (layerP (l, lSolo)) ? 0.0f : 1.0f); }, at (204, 22, 21)); s.on = [H, l] { return H->on (layerP (l, lSolo)); }; s.fill = col (T().solo); s.tip = "Hear layer " + Str (l + 1) + " alone"; m.px = s.px = 11;
                    auto& tie = key ("", [this, l] { for (int t = 0; t < kTies; ++t) if (h.st().tie[(size_t) t].used() && h.st().tie[(size_t) t].to == l) { h.look (l, t); if (h.goTo) h.goTo (1); return; } }, at (232, 34, 19)); tie.setTitle ("Ties into layer " + Str (l + 1));
                    tie.icon = [H, l] (G& g, R r, Col)
                    {
                        for (const auto& t : H->st().tie) if (t.used() && t.to == l && ! Host::isInput (t.from))
                        {
                            const Col k = slotPage (t.from); g.setColour (k); g.strokePath (tile (r.reduced (1), 7), juce::PathStrokeType (1));
                            juce::Path a; const float x = r.getX() + 11, y = r.getCentreY(); a.addTriangle (x - 5, y - 3.5f, x - 5, y + 3.5f, x + 1, y); g.fillPath (a);
                            text (g, Str (t.from + 1), r.withTrimmedLeft (14), plex (11, 2), col (T().text), Just::centred); return;
                        }
                    };
                    lanes[(size_t) l] = { &head, &name, &m, &s, &tie, &level };
                }
            }

            // ---- the chosen layer
            void layerDials()
            {
                layerPanel = &panel (R (8, 520, 1264, 126), { { "Layer", col (T().accent) } }, [] (Panel& p, int)
                {
                    Host& h = p.h; const int l = h.layer, e = h.engineOf (l); const Col k = slotPage (l);
                    if (e >= kEngines)
                    {
                        p.note (R (16, 8, 300, 22), "Layer " + Str (l + 1) + " is empty.", col (T().text), 14, Just::centredLeft, 1);
                        auto& b = p.button (R (532, 46, 200, 36), "+ Choose an engine", [&h, &p, l] { openEnginePicker (h, p, l); }); b.dashed = true; b.px = 13; return;
                    }
                    auto& name = p.button (R (8, 6, 168, 26), "", [&h, &p, l] { openEnginePicker (h, p, l); }); name.tip = "Click to choose another engine.";
                    name.icon = [l, e, k] (G& g, R r, Col)
                    {
                        g.setColour (k); g.fillEllipse (R (9, 9).withCentre ({ r.getX() + 12, r.getCentreY() })); text (g, Str (l + 1) + " " + names::engine[e], r.withTrimmedLeft (22), plex (13.5f, 2), col (T().text));
                        juce::Path t; const P2 d (r.getRight() - 11, r.getCentreY()); t.addTriangle (d.x - 3.4f, d.y - 2, d.x + 3.4f, d.y - 2, d.x, d.y + 2.4f); g.setColour (col (T().muted)); g.fillPath (t);
                    };
                    engineChoice (p, l, R (184, 8, 900, 22));
                    auto& all = p.button (R (1120, 8, 136, 22), "All its settings >", [&h] { if (h.goTo) h.goTo (0); }); all.tip = "Opens Spirits: every dial of this layer, its envelope, unison, mix and notes.";
                    const float w = 1248.0f / 12.0f, cy = 62, rad = 19; int at = 0; auto x = [w, &at] { return 8 + w * ((float) at++ + 0.5f); };
                    for (int d = 0; d < 6; ++d) { const auto& i = dialInfo (e, d, h.mode (l)); p.dial (layerP (l, d), x(), cy, rad, i.name, k, &i); }
                    p.dial (layerP (l, lLevel), x(), cy, rad, "Level", col (T().value)); p.dial (layerP (l, lPan), x(), cy, rad, "Pan", col (T().value)); p.dial (layerP (l, lOct), x(), cy, rad, "Octave", col (T().value));
                    p.dial (layerP (l, lA), x(), cy, rad, "Attack", col (T().value)); p.dial (layerP (l, lD), x(), cy, rad, "Decay", col (T().value)); p.dial (layerP (l, lR), x(), cy, rad, "Release", col (T().value));
                });
                placed (*layerPanel, [] (float y) { return R (8, y + 6, 1264, 120); });
            }

            // ---- takes and files
            void takes()
            {
                auto* H = &h; auto* w = &h.p.shop();
                caption ("Takes", [] (float y) { return R (18, y + 134, 70, 22); }, 17, col (T().text)).f = fell (19);
                auto& n = add<Field> (R(), Str ("Count"), [H] { return (float) H->st().vary.count; }, [H] (float v) { H->edit ([v] (State& s) { s.vary.count = (std::int16_t) juce::roundToInt (v); }); }, 1.0f, 64.0f, false); n.fmt = [] (float v) { return Str (juce::roundToInt (v)); }; n.read = [] (const Str& s, float& v) { return readValue (s, "", v); }; n.tip = "How many takes."; placed (n, [] (float y) { return R (82, y + 136, 88, 21); });
                auto& far = add<Field> (R(), Str ("Far"), [H] { return H->st().vary.reach; }, [H] (float v) { H->edit ([v] (State& s) { s.vary.reach = std::round (v); }); }, 0.0f, 100.0f, false); far.fmt = [] (float v) { return Str (juce::roundToInt (v)) + " %"; }; far.read = [] (const Str& s, float& v) { return readValue (s, "%", v); }; far.tip = "How far the takes move from the sound."; placed (far, [] (float y) { return R (176, y + 136, 92, 21); });
                auto& make = key ("", [this, w] { if (w->setLeft > 0) w->stopSet(); else w->makeSet(); h.remake(); }, [] (float y) { return R (18, y + 163, 152, 28); }); make.on = [] { return true; }; make.setTitle ("Make the takes");
                make.icon = [H, w] (G& g, R r, Col k) { text (g, w->setLeft > 0 ? "Stop, " + Str (w->setLeft) + " left" : "Make " + Str ((int) H->st().vary.count) + " takes", r, plex (13, 2), k, Just::centred); };
                auto& seed = key ("New seed", [this, w] { h.edit ([] (State& s) { s.vary.seed = (std::uint32_t) (juce::Random::getSystemRandom().nextInt (899999) + 100000); s.vary.turn.fill (0); }); w->makeSet(); h.remake(); }, [] (float y) { return R (176, y + 163, 92, 28); }); seed.tip = "Another set of takes.";
                caption ("", [] (float y) { return R (18, y + 197, 250, 28); }, 10.5f).live = [w] { if (w->setLeft > 0) return Str (w->setCount - w->setLeft) + " of " + Str (w->setCount) + " are done."; if (w->setCount == 0) return Str ("Click a take to hear it."); if (w->setIsOld()) return Str ("The sound has changed since."); return Str ("Click to hear, drag out."); };

                auto& grid = addTakeStrip (*this, R (286, 700, 724, 84)); placed (grid, [] (float y) { return R (286, y + 140, 724, 84); });

                auto& all = add<Tile> (R(), Str ("Drag the takes out"), [w, H] { Str why; auto fm = Format {}; fm.normalise = false; fm.channels = w->format.channels; const auto f = writeFiles (w->setFiles (true), w->format.place(), fm, nullptr, why); H->status = why; return f; });
                all.ready = [w] { for (const auto& s : w->slot) if (s.state == 2) return true; return false; }; all.none = "Make the takes first.";
                all.live = [w] { int c = 0, k = 0; for (const auto& s : w->slot) { c += s.chosen; k += s.state == 2; } return c == 1 ? Str ("Drag the chosen take out") : c > 0 ? "Drag the " + Str (c) + " chosen out" : k > 0 ? "Drag all " + Str (k) + " takes out" : Str ("Drag the takes out"); }; all.tip = "24 bit WAV files, to the DAW or a folder. Shift-click takes to choose some.";
                placed (all, [] (float y) { return R (1018, y + 139, 246, 27); });

                auto same = one; auto isNow = [H, same] { return same->of == H->p.soundText (false); };
                auto start = [H, w, same] { same->of = H->p.soundText (false); w->render (OneFile::order (*H)); H->status = "Rendering the sound as it is now."; };
                auto& file = add<Tile> (R(), Str ("Drag this sound out"), [H, w, isNow, start]
                {
                    if (! isNow() || w->bounce.files.empty()) { if (! w->bounce.working || ! isNow()) start(); H->status = "It is being made. Drag again when it is ready."; return juce::StringArray(); }
                    Str why; const auto f = writeFiles (w->bounce.files, w->format.place(), w->format, nullptr, why); H->status = why; return f;
                });
                file.go = [w, isNow, start] { if (! w->bounce.working && ! w->bounce.files.empty() && isNow()) { const auto& c = w->bounce.files[0].clip; if (w->isPlaying (c.get())) w->silence(); else w->play (c); } else start(); };
                file.live = [w, same] { return same->of.empty() ? Str ("Drag this sound out") : w->bounce.working ? "Rendering, " + Str (juce::roundToInt (100 * w->bounce.progress->load())) + " %" : Str ("Drag this sound out"); };
                file.tip = "One file of the sound as it is. The first drag or click renders it; then drag it to the DAW or a folder."; placed (file, [] (float y) { return R (1018, y + 170, 246, 27); });

                auto& save = key ("Save takes to...", [H, w] { juce::Component::SafePointer<juce::Component> root (H->root); chooseFolder (*H, [w, H, root] (juce::File to) { auto fm = Format {}; fm.normalise = false; fm.channels = w->format.channels; w->saveFiles (w->setFiles (true), to, fm, [H, root, to] (juce::StringArray f, Str why) { if (root != nullptr) H->status = f.isEmpty() ? why : Str (f.size()) + " files are in " + to.getFullPathName() + "."; }); }); }, [] (float y) { return R (1018, y + 201, 122, 25); }); save.enabled = all.ready;
                key ("Render, format...", [H] { openRender (*H); }, [] (float y) { return R (1144, y + 201, 120, 25); }).tip = "Format, rate, channels and folder; loops, stems and chords.";
            }

            void tick() override
            {
                const int t = tieCount (h);
                for (int l = 0; l < kLayers; ++l)
                {
                    const auto& q = lanes[(size_t) l]; const bool used = h.engineOf (l) < kEngines; bool tied = false; for (const auto& x : h.st().tie) tied = tied || (x.used() && x.to == l && ! Host::isInput (x.from));
                    q.m->setVisible (used); q.s->setVisible (used); q.level->setVisible (used); q.tie->setVisible (used && tied);
                }
                if (t != tieSeen) { tieSeen = t; for (const auto& q : lanes) q.tie->repaint(); }
                Page::tick();
            }
        };
    }

    std::unique_ptr<Page> makeCue (Host& h) { return std::make_unique<Cue> (h); }
    int cueLaneAt (Page& page, int x, int y)
    {
        auto* c = dynamic_cast<Cue*> (&page); if (c == nullptr || c->time == nullptr) return -1; const auto b = c->time->getBounds();
        if (x < (int) kTimeX || x > b.getRight() || y < b.getY() + (int) kRulerH || y >= b.getBottom()) return -1; return c->time->laneAt ((float) (y - b.getY()));
    }
}
