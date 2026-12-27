// Cabal: FORCES, the modulation matrix. The list of rows, the grid, one row in full, and the hands: MIDI learn, MPE, voices, tuning, quality.
#include "CabalEditor.h"
#include "CabalModPresets.h"
#include <algorithm>
#include <deque>

namespace cnc::ui
{
    enum Group { gAll, gLayers, gFilters, gTies, gFx, gMods };
    static int groupOf (int d) { if (d >= sSends || d < pFilters || (d >= sLayers && d < sFilters)) return gLayers; if (d <= pFilterBalance || (d >= sFilters && d < sEnvs)) return gFilters; if ((d >= pTies && d < pRows) || (d >= sTies && d < sFx)) return gTies; if ((d >= pFx && d < pEnvs) || (d >= pFxMore && d < kNumParams) || (d >= sFx && d < sGlobal)) return gFx; return gMods; }
    static std::vector<int> rowsIn (Host& h, int g) { std::vector<int> r; for (int i = 0; i < kRows; ++i) if (h.st().row[(size_t) i].used() && (g == gAll || groupOf (h.st().row[(size_t) i].dest) == g)) r.push_back (i); return r; }
    static juce::StringArray sources (const char* none) { juce::StringArray s { none }; for (int i = 1; i < kSources; ++i) s.add (srcName (i)); return s; }

    // every control a row may move, in a menu by place
    void pickDest (Host& h, juce::Component& by, std::function<void (int)> pick, bool any)   // any: also what only a controller may move
    {
        juce::PopupMenu m; if (h.touched >= 0 && (any || routable (h.touched))) { m.addSectionHeader ("Used last"); m.addItem (h.destName (h.touched), [pick, c = h.touched] { pick (c); }); m.addSectionHeader ("All controls"); } auto it = [&pick, any] (juce::PopupMenu& q, const Str& s, int c) { if (any || routable (c)) q.addItem (s, [pick, c] { pick (c); }); };
        for (int l = 0; l < kLayers; ++l) { const int e = h.engineOf (l); if (e >= kEngines) continue; juce::PopupMenu q; for (int d = 0; d < kDials; ++d) it (q, dialInfo (e, d, h.mode (l)).name, layerP (l, d)); q.addSeparator(); static const struct { int p; const char* n; } o[] = { { lLevel, "Level" }, { lPan, "Pan" }, { lBalance, "F1 / F2" }, { lDrive, "Drive" }, { lFine, "Fine" }, { lSemi, "Semitone" }, { lA, "Attack" }, { lD, "Decay" }, { lS, "Sustain" }, { lR, "Release" }, { lUniDetune, "Detune" }, { lUniBlend, "Blend" }, { lUniWidth, "Unison width" } }; for (auto& x : o) it (q, x.n, layerP (l, x.p)); q.addSeparator(); it (q, "Angle", layerS (l, sAzimuth)); it (q, "Distance", layerS (l, sDistance)); it (q, "Width", layerS (l, sWidth)); m.addSubMenu (Str (l + 1) + " " + h.layerName (l), q); }
        for (int f = 0; f < 2; ++f) { juce::PopupMenu q; for (int i = 0; i < kFilterP; ++i) it (q, Str (control (filterP (f, i)).name).fromFirstOccurrenceOf ("Filter " + Str (f + 1) + " ", false, false), filterP (f, i)); it (q, "Spread", spreadP (f)); m.addSubMenu ("Filter " + Str (f + 1), q); }
        { juce::PopupMenu q; for (int t = 0; t < kTies; ++t) if (h.st().tie[(size_t) t].used()) { juce::PopupMenu z; it (z, "Amount", tieP (t, yAmount)); it (z, "Tone", tieP (t, yTone)); it (z, "Dial 3", tieP (t, yThresh)); q.addSubMenu ("Tie " + Str (t + 1), z); } m.addSubMenu ("Ties", q); } { juce::PopupMenu q; for (int c = pPadX; c <= pPadDepth; ++c) it (q, control (c).name, c); it (q, control (pFilterBalance).name, pFilterBalance); m.addSubMenu ("Mix pad", q); }
        { juce::PopupMenu q; for (int f = 0; f < kFx; ++f) { juce::PopupMenu z; for (int d = 0; d < kFxDials[f]; ++d) it (z, control (fxP (f, d)).name, fxP (f, d)); for (int d = 0; d < kFxMore[f]; ++d) if (control (fxM (f, d)).step < 1) it (z, control (fxM (f, d)).name, fxM (f, d)); q.addSubMenu (Str (control (fxOn (f)).name).upToLastOccurrenceOf (" on", false, false), z); } for (int c = pSendA; c <= pFxOut; ++c) it (q, control (c).name, c); m.addSubMenu ("Effects", q); } { juce::PopupMenu q; for (int c = pEnvs; c < pMain; ++c) it (q, control (c).name, c); for (int c = pMacros; c < pMacros + 8; ++c) it (q, control (c).name, c); it (q, "Main", pMain); m.addSubMenu ("Modulators and macros", q); }
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&by).withDeletionCheck (by).withParentComponent (h.root).withMousePosition());
    }
    void pickSource (Host& h, juce::Component& by, const char* none, std::function<void (int)> pick) { juce::PopupMenu m; const auto s = sources (none); static const std::pair<int, const char*> hd[] = { { mVel, "Played" }, { mEnv1, "Envelopes" }, { mLfo1, "LFOs" }, { mRnd1, "Random and steps" }, { mLayer1, "Layers" }, { mMacro1, "Macros" }, { mGest1, "Gesture" }, { mFlyAngle, "Flight" }, { mPlant1, "Plant" } }; for (int i = none[0] ? 0 : 1; i < s.size(); ++i) { for (auto& x : hd) if (x.first == i) { if (i == mLayer1) m.addColumnBreak(); m.addSectionHeader (x.second); } m.addItem (s[i], [pick, i] { pick (i); }); } m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&by).withDeletionCheck (by).withParentComponent (h.root).withMousePosition()); }

    struct Rows : Ctl
    {
        Rows (Host& x, int g, int only_ = -1) : Ctl (x), group (g), only (only_) { tip = only_ < 0 ? "One heading for each modulator: click it to fold its rows away. Drag the amount, click a target to change it, right-click for its source." : "What this modulator moves. Drag the amount, click a target to change it."; }
        int group, only; static constexpr float kTrack = 116, kTrackW = 168; static inline int top = 0; int grab = -1; float a0 = 0; float kH = 33; static constexpr float kGroup = 21;
        static inline std::uint64_t folded = 0;                                       // bits by source: the headings that are closed
        struct Item { int row, source; };                                             // row -1: a heading
        std::vector<Item> items() const
        {
            std::vector<Item> o;
            if (only >= 0) { for (const int i : rowsIn (h, gAll)) if (h.st().row[(size_t) i].source == only) o.push_back ({ i, only }); return o; }
            auto l = rowsIn (h, group); std::stable_sort (l.begin(), l.end(), [this] (int a, int b) { return h.st().row[(size_t) a].source < h.st().row[(size_t) b].source; });
            int last = -1; for (const int i : l) { const int s = h.st().row[(size_t) i].source; if (s != last) { o.push_back ({ -1, s }); last = s; } if ((folded >> s & 1) == 0) o.push_back ({ i, s }); }
            return o;
        }
        float tallOf (const Item& it) const { return it.row < 0 ? kGroup : kH; }
        int lastTop (const std::vector<Item>& l) const { float y = 0; int i = (int) l.size(); while (i > 0 && y + tallOf (l[(size_t) (i - 1)]) <= (float) getHeight() + 0.5f) y += tallOf (l[(size_t) --i]); return juce::jmin (i, juce::jmax (0, (int) l.size() - 1)); }
        int itemAt (const std::vector<Item>& l, float y, float& itemTop) const { float at_ = 0; for (int i = top; i < (int) l.size(); ++i) { const float t = tallOf (l[(size_t) i]); if (y >= at_ && y < at_ + t && at_ + t <= (float) getHeight() + 0.5f) { itemTop = at_; return i; } at_ += t; } return -1; }
        double sig = -1; void tick() override { double q = h.row + 1.0e-3 * (double) (folded % 1000003ull); for (int i = 0; i < kRows; ++i) if (const auto& r = h.st().row[(size_t) i]; r.used()) q += (i + 1.37) * (h.get (pRows + i) + 211 * r.dest + 17 * r.source + 7 * r.via + (r.on ? 3 : 0)); for (int m = 0; m < 8; ++m) q += (m + 1.7) * h.get (pMacros + m); const bool s = h.sounding || isMouseButtonDown(); if (s || q != sig) repaint(); sig = s ? -1 : q; }
        void paint (G& g) override
        {
            const auto l = items(); top = juce::jlimit (0, lastTop (l), top); if (l.empty()) { cnc::ui::text (g, only < 0 ? "Nothing here yet. Drag a modulator below onto a dial, or press Add row." : "It moves nothing yet. Press Add target, or drag it onto a dial.", getLocalBounds().toFloat(), plex (12), col (T().muted), Just::centred); return; }
            float y = 0; int shownItems = 0;
            for (int at_ = top; at_ < (int) l.size() && y + tallOf (l[(size_t) at_]) <= (float) getHeight() + 0.5f; y += tallOf (l[(size_t) at_]), ++at_, ++shownItems)
            {
                const auto& it = l[(size_t) at_]; if (it.row < 0) { heading (g, it.source, y); continue; }
                const int n = it.row; const auto& r = h.st().row[(size_t) n]; const R b (0, y, (float) getWidth() - 10, kH - 3); const Col k = srcCol (r.source); const bool sel = n == h.row; g.setColour (col (&T() == &kLight ? T().tabClosed : T().inset, sel ? 1.0f : 0.75f)); g.fillRect (b); if (sel) { g.setColour (tinted (kPageTint[3]).withAlpha (0.14f)); g.fillRect (b); g.setColour (tinted (kPageTint[3])); g.drawRect (b, 1.2f); } g.setColour (k); g.fillRect (b.withWidth (2.4f)); const float al = r.on ? 1.0f : 0.45f, cy = b.getCentreY(); const P2 lp (13, cy); if (r.on) { halo (g, lp, 8, k, 0.6f); g.setColour (k); g.fillEllipse (R (8, 8).withCentre (lp)); } else { g.setColour (col (T().line2)); g.drawEllipse (R (8, 8).withCentre (lp), 1); }
                text (g, Str (n + 1), R (18, b.getY(), 19, b.getHeight()), plex (11.5f), col (T().muted), Just::centredRight); if (r.via > 0) text (g, srcName (r.via), R (44, b.getY(), 64, b.getHeight()), plex (11.5f), col (T().text2, al)); else text (g, "+", R (44, b.getY(), 24, b.getHeight()), plex (12), col (T().faint, al));
                const float am = h.get (pRows + n) * 0.01f, x0 = kTrack, w = kTrackW; g.setColour (col (T().line2)); g.fillRect (R (x0, cy - 2.0f, w, 4.0f)); const float mid = x0 + w / 2, x = mid + am * w / 2; g.setColour (col (T().muted)); g.fillRect (R (mid - 0.8f, cy - 6, 1.6f, 12)); g.setColour ((groupOf (r.dest) == gLayers ? slotPage (r.dest < pFilters ? r.dest / kLayerP : (r.dest - sLayers) / kLayerS) : col (T().accent)).withMultipliedAlpha (al)); g.fillRect (R (juce::jmin (mid, x), cy - 2.0f, std::abs (x - mid), 4.0f)); juce::Path d; d.addQuadrilateral (x, cy - 5.4f, x + 5.4f, cy, x, cy + 5.4f, x - 5.4f, cy); g.setColour (col (T().panel)); g.fillPath (d); g.setColour (col (T().value, al)); g.strokePath (d, juce::PathStrokeType (1.4f)); if (box == nullptr || n != h.row) text (g, show (am * 100, "%", 0, true), R (290, b.getY(), 46, b.getHeight()), plex (11.5f, 1), col (T().text, al), Just::centredRight);
                const int gr = groupOf (r.dest); const Col dk = gr == gLayers ? slotPage (r.dest < pFilters ? r.dest / kLayerP : (r.dest - sLayers) / kLayerS) : col (T().value); g.setColour (dk); g.fillRect (R (342, b.getY() + 7, 2.4f, b.getHeight() - 14)); const bool lives = md::rowLives (r, h.st()); text (g, h.destName (r.dest) + (lives ? "" : " (other engine)"), R (349, b.getY(), 130, b.getHeight()), plex (11.5f, 1), col (lives ? T().text : T().faint, al)); const float out = h.sounding ? h.v.rowOut[(size_t) n] : 0; g.setColour (col (T().line2)); g.fillRect (R (484, cy - 1.7f, 30, 3.4f)); g.setColour (k); g.fillRect (R (499 + juce::jmin (0.0f, juce::jlimit (-1.0f, 1.0f, out) * 15), cy - 1.7f, juce::jmin (15.0f, std::abs (out) * 15), 3.4f));
            }
            if (const int most = lastTop (l); most > 0) { const float H = (float) getHeight(), s = H * (float) juce::jmax (1, shownItems) / (float) l.size(); g.setColour (col (T().line)); g.fillRect (R ((float) getWidth() - 5, 0, 4, H)); g.setColour (col (T().line2)); g.fillRect (R ((float) getWidth() - 5, (H - s) * (float) top / (float) most, 4, s)); }
        }
        void heading (G& g, int source, float y)
        {
            const R b (0, y + 1, (float) getWidth() - 10, kGroup - 3); const Col k = srcCol (source); const bool shut = (folded >> source & 1) != 0; g.setColour (col (&T() == &kLight ? T().tabClosed : T().inset, 0.55f)); g.fillRect (b); g.setColour (k); g.fillRect (b.withWidth (2.4f));
            juce::Path t; const float cx = 13, cy = b.getCentreY(); if (shut) t.addTriangle (cx - 2.5f, cy - 4, cx - 2.5f, cy + 4, cx + 3.5f, cy); else t.addTriangle (cx - 4, cy - 2.5f, cx + 4, cy - 2.5f, cx, cy + 3.5f); g.setColour (col (T().text2)); g.fillPath (t);
            { const R q (26, b.getY() + 1, 30, b.getHeight() - 2); g.setColour (col (T().inset)); g.fillRect (q); drawSource (g, q.reduced (3, 2), h, source, srcCol (source, false), true); }
            cnc::ui::text (g, srcName (source), R (64, b.getY(), 90, b.getHeight()), plex (12, 1), col (T().text));
            juce::StringArray to; for (const int i : rowsIn (h, group)) if (h.st().row[(size_t) i].source == source) to.add (h.destName (h.st().row[(size_t) i].dest));
            cnc::ui::text (g, shut ? to.joinIntoString (", ") : Str (to.size()) + (to.size() == 1 ? " target" : " targets"), R (158, b.getY(), b.getRight() - 166, b.getHeight()), plex (11), col (T().muted), shut ? Just::centredLeft : Just::centredRight);
        }
        int at (float y) const { const auto l = items(); float t = 0; const int i = itemAt (l, y, t); return i >= 0 ? l[(size_t) i].row : -1; }
        float topOf (float y) const { const auto l = items(); float t = 0; itemAt (l, y, t); return t; }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { top = juce::jmax (0, top + (w.deltaY > 0 ? -1 : 1)); repaint(); }
        void mouseDown (const juce::MouseEvent& e) override
        {
            { const auto l = items(); float t = 0; const int i = itemAt (l, e.position.y, t); if (i >= 0 && l[(size_t) i].row < 0) { folded ^= std::uint64_t (1) << l[(size_t) i].source; h.remake(); repaint(); return; } } const int n = at (e.position.y); if (n < 0) return; if (n != h.row) { h.row = n; h.remake(); repaint(); } if (e.mods.isPopupMenu()) { juce::PopupMenu m; Host& H = h; const float y = topOf (e.position.y); m.addSectionHeader ("Row " + Str (n + 1)); m.addItem ("Type an amount", [this, n, y] { typeAmount (n, y); }); m.addItem ("Another source...", [this, &H, n] { pickSource (H, *this, "", [&H, n] (int v) { H.edit ([=] (State& s) { s.row[(size_t) n].source = (std::int16_t) v; s.row[(size_t) n].both = md::twoSided (v, s); }); H.remake(); }); }); m.addItem ("The other way round", [&H, n] { H.change (pRows + n, -H.get (pRows + n)); }); m.addItem ("On", true, h.st().row[(size_t) n].on, [&H, n] { H.edit ([n] (State& s) { s.row[(size_t) n].on = ! s.row[(size_t) n].on; }); H.remake(); }); m.addItem ("Remove", [&H, n] { H.edit ([n] (State& s) { s.row[(size_t) n] = Row {}; }); H.change (pRows + n, 0); H.remake(); }); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withDeletionCheck (*this).withParentComponent (h.root).withMousePosition()); return; }
            moved = false; if (e.x > 110 && e.x < 336) { grab = n; a0 = h.get (pRows + n); h.p.begin (pRows + n); } }
        void mouseDrag (const juce::MouseEvent& e) override { if (grab < 0 || (! moved && e.getDistanceFromDragStart() < 3)) return; moved = true; h.p.setValue (pRows + grab, juce::jlimit (-100.0f, 100.0f, a0 + (float) e.getDistanceFromDragStartX() / (kTrackW / 200) * (e.mods.isShiftDown() ? 0.1f : 1.0f))); h.status = srcName (h.st().row[(size_t) grab].source) + " moves " + h.destName (h.st().row[(size_t) grab].dest) + " by " + show (h.get (pRows + grab), "%", 0, true) + "."; }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu()) return; if (grab >= 0) { const int was = grab; h.p.end (pRows + grab); grab = -1; if (! moved && e.x > 290 && e.getNumberOfClicks() == 1) typeAmount (was, topOf (e.position.y)); return; } const int n = at (e.position.y); if (n < 0) return; Host& H = h; if (e.x < 22) h.edit ([n] (State& s) { s.row[(size_t) n].on = ! s.row[(size_t) n].on; }); else if (e.x > 40 && e.x < 110) pickSource (h, *this, "Nothing", [&H, n] (int v) { H.edit ([=] (State& s) { s.row[(size_t) n].via = (std::int16_t) v; }); H.remake(); }); else if (e.x > 340 && e.x < 482) pickDest (h, *this, [&H, n] (int c) { H.edit ([&] (State& s) { auto& r = s.row[(size_t) n]; r.dest = (std::int16_t) c; r.engine = -1; if (c < pFilters && c % kLayerP < kDials) r.engine = (std::int8_t) s.get (layerS (c / kLayerP, sEngine)); }); H.remake(); });
        }
        bool moved = false; void typeAmount (int n, float y) { typeIn (R (288, y + kH / 2 - 11, 52, 19), show (h.get (pRows + n), "%", 0, true), [this, n] (const Str& s) -> Str { float v = 0; if (! readValue (s, "%", v) || std::abs (v) > 100) return "An amount goes from -100 to +100 %."; h.change (pRows + n, v); return {}; }); }
        void mouseDoubleClick (const juce::MouseEvent& e) override { const int n = at (e.position.y); if (n >= 0 && ! e.mods.isPopupMenu() && e.x > 110 && e.x < 290) h.change (pRows + n, 0); }
    };

    // the matrix as cables: what moves things on the left, what is moved on the right, one line each, as thick as it is strong
    struct CableView : Ctl
    {
        CableView (Host& x) : Ctl (x) { setTitle ("Cables"); tip = "Each line is one row: click it to shape it on the right, wheel to change how far it moves, double-click to take it off."; }
        std::vector<int> from, to; int over = -1; double sig = -1;
        void gather() { from.clear(); to.clear(); for (const auto& r : h.st().row) if (r.used()) { if (std::find (from.begin(), from.end(), r.source) == from.end()) from.push_back (r.source); if (std::find (to.begin(), to.end(), r.dest) == to.end()) to.push_back (r.dest); } std::sort (from.begin(), from.end()); std::sort (to.begin(), to.end()); }
        float yOf (const std::vector<int>& v, int x) const { const int i = (int) (std::find (v.begin(), v.end(), x) - v.begin()); const float step = juce::jmin (44.0f, (float) (getHeight() - 16) / (float) juce::jmax (1, (int) v.size())); return 8 + step * ((float) i + 0.5f) + (float) juce::jmax (0.0f, (float) (getHeight() - 16) - step * (float) v.size()) * 0.5f; }
        juce::Path cable (const Row& r) const { const float x0 = 128, x1 = (float) getWidth() - 168, y0 = yOf (from, r.source), y1 = yOf (to, r.dest), k = (x1 - x0) * 0.5f; juce::Path p; p.startNewSubPath (x0, y0); p.cubicTo (x0 + k, y0, x1 - k, y1, x1, y1); return p; }
        int at (P2 m) const { int best = -1; float d = 7; for (int i = 0; i < kRows; ++i) if (const auto& r = h.st().row[(size_t) i]; r.used()) { P2 q; const auto p = cable (r); p.getNearestPoint (m, q); if (const float n = q.getDistanceFrom (m); n < d) { d = n; best = i; } } return best; }
        void tick() override { double q = h.row * 1000.0 + over; for (int i = 0; i < kRows; ++i) if (const auto& r = h.st().row[(size_t) i]; r.used()) q += (i + 1) * (r.source * 7.0 + r.dest) + h.get (pRows + i) * 0.01 + (r.on ? 0.5 : 0); if (q != sig) { sig = q; repaint(); } }
        void paint (G& g) override
        {
            gather(); if (from.empty()) { text (g, "Nothing is connected yet.", getLocalBounds().toFloat(), plex (13), col (T().muted), Just::centred); return; }
            const bool light = &T() == &kLight;
            for (int pass = 0; pass < 2; ++pass) for (int i = 0; i < kRows; ++i) if (const auto& r = h.st().row[(size_t) i]; r.used())
            {
                const bool lit = i == over || i == h.row; if (lit != (pass == 1)) continue; const float a = std::abs (h.get (pRows + i)) * 0.01f; const Col k = srcCol (r.source); const auto p = cable (r);
                g.setColour (k.withAlpha (r.on ? (lit ? 1.0f : 0.55f) : 0.2f)); juce::Path line_; juce::PathStrokeType st (1.0f + 4.0f * a, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
                if (h.get (pRows + i) < 0) { const float dash[2] = { 7, 4 }; st.createDashedStroke (line_, p, dash, 2); g.fillPath (line_); } else g.strokePath (p, st);
                if (lit) { const P2 m = p.getPointAlongPath (p.getLength() * 0.5f); const Str w = (h.get (pRows + i) > 0 ? "+" : "") + Str (juce::roundToInt (h.get (pRows + i))) + " %"; const R b = R (58, 18).withCentre (m); g.setColour (col (T().panel)); g.fillRoundedRectangle (b, 6); g.setColour (k); g.drawRoundedRectangle (b, 6, 1); text (g, w, b, mono (11), col (light ? T().text : T().value), Just::centred); }
            }
            for (int s : from) { const float y = yOf (from, s); const Col k = srcCol (s); g.setColour (k); g.fillEllipse (R (8, 8).withCentre ({ 128, y })); text (g, srcName (s), R (4, y - 9, 116, 18), plex (12, 1), col (T().text), Just::centredRight); }
            for (int c : to) { const float y = yOf (to, c), x = (float) getWidth() - 168; g.setColour (col (T().text2)); g.fillEllipse (R (8, 8).withCentre ({ x, y })); text (g, h.destName (c), R (x + 10, y - 9, 156, 18), plex (11.5f), col (T().text2)); }
        }
        void mouseMove (const juce::MouseEvent& e) override { const int n = at (e.position); if (n != over) { over = n; setMouseCursor (n >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); repaint(); } }
        void mouseExit (const juce::MouseEvent& e) override { over = -1; Ctl::mouseExit (e); repaint(); }
        void mouseDown (const juce::MouseEvent& e) override { const int n = at (e.position); if (n >= 0 && n != h.row) { h.row = n; h.remake(); repaint(); } }
        void mouseDoubleClick (const juce::MouseEvent& e) override { const int n = at (e.position); if (n < 0) return; h.edit ([n] (State& s) { s.row[(size_t) n] = Row {}; }); h.status = "Taken off."; over = -1; h.remake(); }
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { const int n = at (e.position); if (n < 0 || w.deltaY == 0) return; h.change (pRows + n, juce::jlimit (-100.0f, 100.0f, std::round (h.get (pRows + n)) + (w.deltaY > 0 ? 5.0f : -5.0f))); h.status = srcName (h.st().row[(size_t) n].source) + " moves " + h.destName (h.st().row[(size_t) n].dest) + " by " + Str (juce::roundToInt (h.get (pRows + n))) + " %."; repaint(); }
    };

    static void left (Panel& p, int tab)
    {
        Host& h = p.h; const Col m = col (T().muted); const float W = (float) p.getWidth(), H = (float) p.getHeight();
        if (tab == 7) { p.add<CableView> (R (8, 35, W - 16, H - 60)); auto& n = p.note (R (14, H - 24, W - 28, 20), "", m, 11.5f); n.live = [&h] { return Str ((int) rowsIn (h, gAll).size()) + " of 64 rows in use. Dashed lines move the other way."; }; return; }
        if (tab == 6)
        {
            auto d = std::make_shared<std::pair<std::vector<int>, std::vector<int>>>(); for (const auto& r : h.st().row) if (r.used()) { if (std::find (d->first.begin(), d->first.end(), r.source) == d->first.end()) d->first.push_back (r.source); if (std::find (d->second.begin(), d->second.end(), r.dest) == d->second.end()) d->second.push_back (r.dest); } std::sort (d->first.begin(), d->first.end()); std::sort (d->second.begin(), d->second.end());
            p.display (R (8, 35, W - 16, H - 43), [&h, d] (G& g, R r) { if (d->first.empty()) { text (g, "The grid fills as you connect modulators.", r, plex (12.5f), col (Scr().muted), Just::centred); return; } const float x0 = r.getX() + 90, y0 = r.getY() + 118, w = juce::jmin (52.0f, (r.getWidth() - 160) / (float) d->second.size()), hh = juce::jmin (34.0f, (r.getHeight() - 128) / (float) d->first.size()); for (size_t c = 0; c < d->second.size(); ++c) { juce::Graphics::ScopedSaveState ss (g); const float x = x0 + w * ((float) c + 0.5f); g.addTransform (juce::AffineTransform::rotation (-1.0f, x, y0 - 8)); text (g, h.destName (d->second[c]), R (x, y0 - 16, 150, 16), plex (11, 1), col (Scr().text2)); } for (size_t a = 0; a < d->first.size(); ++a) { const int s = d->first[a]; const float y = y0 + hh * (float) a; text (g, srcName (s), R (r.getX() + 1, y, 85, hh), plex (12, 1), srcCol (s, false), Just::centredRight); for (size_t c = 0; c < d->second.size(); ++c) { const R q = R (x0 + w * (float) c, y, w, hh).reduced (1.5f); g.setColour (col (Scr().panel, 0.6f)); g.fillRect (q); for (int i = 0; i < kRows; ++i) { const auto& e = h.st().row[(size_t) i]; if (! e.used() || e.source != s || e.dest != d->second[c]) continue; const float am = h.get (pRows + i) * 0.01f, o = h.sounding ? juce::jlimit (0.0f, 1.0f, std::abs (h.v.rowOut[(size_t) i])) : 0; g.setColour (srcCol (s, false).withAlpha (0.18f + 0.5f * std::abs (am) + 0.3f * o)); g.fillRect (q); if (q.getWidth() >= 24) text (g, show (am * 100, "", 0, true), q, plex (11.5f, 1), col (Scr().text), Just::centred); if (i == h.row) { g.setColour (col (Scr().text)); g.drawRect (q, 1.4f); } } } } }).grid = false; return;
        }
        auto& n = p.note (R (14, H - 24, 260, 20), "", m, 11.5f); n.live = [&h] { return Str ((int) rowsIn (h, gAll).size()) + " of 64 rows in use"; }; auto& add = p.button (R (W - 90, 35, 82, 23), "+ Add row", [&h, &p] { pickSource (h, p, "", [&h, &p] (int s) { juce::Component::SafePointer<Panel> q (&p); juce::MessageManager::callAsync ([&h, q, s] { if (q) pickDest (h, *q, [&h, s] (int c) { h.connect (s, c); }); }); }); }); add.on = [] { return true; };
        for (auto [t, x] : { std::pair<const char*, float> { "Via", 52 }, { "Amount", 188 }, { "Moves", 357 }, { "Now", 490 } }) p.note (R (x, 66, 60, 16), t, m, 11); p.note (R (14, 38, W - 110, 18), "Drag an amount; click a target to change it.", m, 11); const int count = (int) rowsIn (h, tab).size(); std::uint64_t from = 0; int heads = 0; float open_ = 0; for (const int i : rowsIn (h, tab)) { const int src = h.st().row[(size_t) i].source; if ((from >> src & 1) == 0) { from |= std::uint64_t (1) << src; ++heads; } if ((Rows::folded >> src & 1) == 0) open_ += 1; } const bool few = count <= 6 && open_ * 30 + (float) heads * Rows::kGroup <= 220; const float tall = 30.0f, below = 84 + (count == 0 ? 50.0f : tall * open_ + Rows::kGroup * (float) heads); auto& rows = p.add<Rows> (R (8, 84, W - 16, few ? below - 84 : H - 116), tab); rows.kH = tall;
        if (few)                                                                             // room below: the sources that move nothing yet, ready to use
        {
            const float y = below + 8; const Str to = h.touched >= 0 && routable (h.touched) ? h.destName (h.touched) : Str(); p.note (R (14, y, W - 28, 16), to.isEmpty() ? Str ("Not used yet: click one, or drag it onto a dial.") : "Not used yet: click one and it moves " + to + ".", col (T().text2), 11.5f);
            const int best[] = { mEnv1 + 1, mLfo1, mVel, mWheel, mRnd1, mSeq1, mLfo1 + 1, mEnv1 + 2, mPress, mKey, mMacro1, mLayer1, mGest1, mSlide, mRnd1 + 1, mSeq1 + 1 }; const int lines = juce::jmax (0, (int) ((H - 34 - (y + 20)) / 40)); int i = 0;
            for (int s : best) { if (h.rowsFrom (s) > 0 || i >= 4 * juce::jmin (2, lines)) continue; auto& b = p.button (R (8 + 132.0f * (float) (i % 4), y + 20 + 40.0f * (float) (i / 4), 128, 36), srcName (s), [&h, &p, s] { h.lastSrc = s; if (h.touched >= 0 && routable (h.touched)) h.connect (s, h.touched); else pickDest (h, p, [&h, s] (int c) { h.connect (s, c); }); }); b.source = s; b.tip = srcName (s) + ": click, or drag it onto a dial."; b.icon = [&h, s] (G& g, R r, Col ink) { const R q (r.getX() + 5, r.getY() + 6, 40, r.getHeight() - 12); g.setColour (col (T().inset)); g.fillRect (q); drawSource (g, q.reduced (3, 3), h, s, srcCol (s, false), true); text (g, srcName (s), r.withTrimmedLeft (50), plex (11.5f, 1), ink); }; ++i; }
        }
        auto has = [&h] { return h.st().row[(size_t) h.row].used(); }; p.button (R (W - 154, H - 27, 66, 23), "Copy", [&h] { int f = -1; for (int i = kRows; --i >= 0;) if (! h.st().row[(size_t) i].used()) f = i; if (f < 0) { h.status = "All 64 matrix rows are in use."; return; } const float a = h.get (pRows + h.row); h.edit ([&] (State& s) { s.row[(size_t) f] = s.row[(size_t) h.row]; }); h.change (pRows + f, a); h.row = f; h.remake(); }).enabled = has; p.button (R (W - 84, H - 27, 76, 23), "Remove", [&h] { h.edit ([&h] (State& s) { s.row[(size_t) h.row] = Row {}; }); h.change (pRows + h.row, 0); h.remake(); }).enabled = has;
    }

    static void oneRow (Panel& p, int tab)
    {
        Host& h = p.h; const Col m = col (T().muted); if (! h.st().row[(size_t) h.row].used()) { const auto l = rowsIn (h, gAll); if (l.empty()) { p.note (R (8, 120, 442, 24), "Choose a row on the left to see it here.", m, 12.5f, Just::centred); return; } h.row = l[0]; } const int n = h.row; const auto r0 = h.st().row[(size_t) n]; const Col k = srcCol (r0.source), kd = srcCol (r0.source, false); auto R_ = [&h, n] () -> const Row& { return h.st().row[(size_t) n]; }; auto dial = [&] (float cx, float cy, float r, const char* t, float Row::* f, float lo, float hi, const char* u, int d) { auto& q = p.add<Ring> (R (cx - 40, cy - r - 8, 80, 2 * r + 46), Str (t), [&h, f] { return h.st().row[(size_t) h.row].*f; }, [&h, f] (float v) { h.edit ([&] (State& s) { s.row[(size_t) h.row].*f = v; }); }, lo, hi, u, d, Row().*f); q.rad = r; q.colour = [k] { return k; }; };
        p.lamp (17, 46, [R_] { return R_().on; }, [&h, n] (bool o) { h.edit ([=] (State& s) { s.row[(size_t) n].on = o; }); }, k); p.note (R (30, 38, 250, 16), "Row " + Str (n + 1) + ": " + srcName (r0.source) + " to " + h.destName (r0.dest), col (T().text), 12, Just::centredLeft, 1); const R box (8, 65, 442, 192);
        auto curveOf = [&] (R q, Curve<16> Row::* f, bool via) -> CurveBox& { auto& c = p.add<CurveBox> (q, 16, [R_, f] { return widen (R_().*f); }, [&h, n, f, via] (const CurveBox::C& x) { h.edit ([&] (State& s) { narrow (x, s.row[(size_t) n].*f); if (! via) s.row[(size_t) n].drawn = true; }); }, kd); auto* cb = &c; c.drawn = [R_, f, via] { return (R_().*f).n > 1 && (via || R_().drawn); }; c.first = [] { CurveBox::C o; o.n = 3; o.p[0] = { 0, 0, 0 }; o.p[1] = { 0.5f, 0.5f, 0 }; o.p[2] = { 1, 1, 0 }; return o; }; c.clear = [&h, n, f, via] { h.edit ([&] (State& s) { (s.row[(size_t) n].*f).n = 0; if (! via) s.row[(size_t) n].drawn = false; }); }; juce::ignoreUnused (cb); auto shape = [R_, via] (float x) { const auto& q = R_(); const auto& u = via ? q.viaCurve : q.curve; return u.n > 1 && (via || q.drawn) ? md::curveAt (u, x) : via ? x : md::bend (x, q.bend); };
            c.path = [shape] (R r) { juce::Path q; for (int i = 0; i <= 100; ++i) { const float x = (float) i / 100; const P2 a (r.getX() + x * r.getWidth(), r.getBottom() - shape (x) * r.getHeight()); if (i == 0) q.startNewSubPath (a); else q.lineTo (a); } return q; }; c.glim.sways = true;
            c.points = [&h, R_, via, shape] (R r, P2* at) { const int s = via ? R_().via : R_().source; if (s <= 0) return 0; float v = h.v.mod[(size_t) s]; if (md::twoSided (s, h.st())) v = 0.5f * (v + 1); v = juce::jlimit (0.0f, 1.0f, v); at[0] = { r.getX() + v * r.getWidth(), r.getBottom() - shape (v) * r.getHeight() }; return 1; };
            c.over = [] (G& g, R r) { text (g, "source in, 0 to 100 %", r, plex (10), col (Scr().muted), Just::centredBottom); }; return c; };
        switch (tab)
        {
            case 0: { curveOf (box, &Row::curve, false); auto& a = p.dial (pRows + n, 52.2f, 293, 22, "Amount", k); juce::ignoreUnused (a); dial (140.6f, 293, 22, "Bend", &Row::bend, -1, 1, "", 2); dial (229, 293, 22, "Low", &Row::low, 0, 100, "%", 0); dial (317.4f, 293, 22, "High", &Row::high, 0, 100, "%", 0); dial (405.8f, 293, 22, "Offset", &Row::offset, -100, 100, "%", 0); p.note (R (8, 364, 56, 21), "Moves it", m, 11.5f); p.seg (R (66, 364, 176, 21), { "One way", "Both ways" }, [R_] { return R_().both ? 1 : 0; }, [&h, n] (int v) { h.edit ([=] (State& s) { s.row[(size_t) n].both = v == 1; }); }).fill = k; p.button (R (330, 364, 120, 21), "Straight line", [&h, n] { h.edit ([n] (State& s) { auto& q = s.row[(size_t) n]; q.curve.n = 0; q.drawn = false; q.bend = 0; }); }); break; }
            case 1: curveOf (box, &Row::viaCurve, true); p.menu (R (318, 35, 132, 21), sources ("Nothing"), [R_] { return juce::jmax (0, (int) R_().via); }, [&h, n] (int v) { h.edit ([=] (State& s) { s.row[(size_t) n].via = (std::int16_t) v; }); }).arrows = false; dial (62, 293, 24, "Depth", &Row::viaDepth, 0, 100, "%", 0); p.note (R (130, 276, 316, 18), "A via scales the amount. At 100 % the row", m, 11.5f); p.note (R (130, 293, 316, 18), "does nothing while its via is at zero.", m, 11.5f); break;
            case 2: { auto a = std::make_shared<std::deque<float>>(); lightBox (p.display (box, {}), {}, [] (G& g, R r) { g.setColour (col (Scr().line2)); g.fillRect (R (r.getX(), r.getCentreY(), r.getWidth(), 0.8f)); }, [&h, n, a, t = Tint (kd)] (Light& L, R r)
            {
                if (h.sounding) { a->push_back (h.v.rowOut[(size_t) n]); while (a->size() > 120) a->pop_front(); } if (a->size() < 2) return; float y[120], pk = 0.05f; int m = 0; for (float x : *a) { y[m++] = x; pk = juce::jmax (pk, std::abs (x)); } const auto q = r.reduced (6, 16).withTrimmedTop (8); P2 c[120]; trace (c, y, m, q, -pk, pk); glow (L, c, m, t, q.getCentreY(), 0.44f, 0.12f, 1.7f); if (h.sounding) spark (L, c[m - 1], t);
            }, [] (G& g, R r) { text (g, "what the row adds, the last four seconds", r.reduced (8, 5), plex (11), col (Scr().muted), Just::topRight); }); } dial (62, 293, 24, "Rise", &Row::rise, 0, 5, "s", 2); dial (162, 293, 24, "Fall", &Row::fall, 0, 5, "s", 2); p.menu (R (262, 290, 188, 21), { "Each note by itself", "One for all notes" }, [R_] { return R_().shared ? 1 : 0; }, [&h, n] (int v) { h.edit ([=] (State& s) { s.row[(size_t) n].shared = v == 1; }); }); break;
            default: for (int i = 0; i < 3; ++i)
            {
                static const char* const nm[] = { "The source now", "What the row adds now", "The target now, with every row" }; static const auto bar = [] (R r) { return R (r.getX() + 12, r.getCentreY() + 2, r.getWidth() - 24, 14); };
                lightBox (p.display (R (8, 65 + 109.0f * (float) i, 442, 103), {}), [&h, i, R_] { return i == 2 ? stir (1, h.get (R_().dest)) : 0; }, [&h, i, R_] (G& g, R r) { const R b = bar (r); g.setColour (col (Scr().line)); g.fillRect (R (b.getX(), b.getCentreY() - 0.5f, b.getWidth(), 1)); text (g, nm[i], r.reduced (10, 6), plex (11), col (Scr().muted), Just::topLeft); if (i != 2) return; g.setColour (col (Scr().trace)); g.fillRect (R (b.getX() + b.getWidth() * normOf (control (R_().dest), h.get (R_().dest)) - 1, b.getY() - 4, 2, 22)); text (g, "the upright line: where the dial is set", r.reduced (10, 6), plex (11), col (Scr().muted), Just::bottomLeft); },
                [&h, n, i, R_, t = Tint (kd)] (Light& L, R r)
                {
                    const auto& q = R_(); float v = 0, z = 0; if (i == 0) { v = h.sounding ? h.v.mod[(size_t) q.source] : 0; if (md::twoSided (q.source, h.st())) { v = 0.5f * (v + 1); z = 0.5f; } } else if (i == 1) { z = 0.5f; v = 0.5f + 0.5f * (h.sounding ? h.v.rowOut[(size_t) n] : 0); } else { z = normOf (control (q.dest), h.get (q.dest)); v = z + (h.sounding ? h.v.live[(size_t) q.dest] : 0); } v = juce::jlimit (0.0f, 1.0f, v);
                    const R b = bar (r); const float x = b.getX() + b.getWidth() * v, x0 = b.getX() + b.getWidth() * z; P2 a[2] { { juce::jmin (x, x0), b.getY() }, { juce::jmax (x, x0), b.getY() } }, o[2] { { a[0].x, b.getBottom() }, { a[1].x, b.getBottom() } }; if (a[1].x - a[0].x > 1) L.ribbon (a, o, 2, t.main, 0.26f, 0.26f); L.streak (x, b.getY(), b.getBottom(), t.main, 0.9f, 0.9f, 2.4f); L.streak (x, b.getY(), b.getBottom(), t.hot, 0.8f, 0.8f, 1.2f);
                }, {}, 0.5f, 0.5f).grid = false;
            } break;
        }
    }
    static void hands (Panel& p, int tab)
    {
        Host& h = p.h; const Col m = col (T().muted), v = col (T().value); auto cap = [&] (float y, const char* s, float w = 116) { p.note (R (12, y, w, 21), s, m, 11.5f); };
        switch (tab)
        {
            case 0: { p.note (R (12, 36, 430, 18), "Hardware controllers that move a control directly.", m, 11.5f); auto used = [&h] { std::vector<int> u; for (int i = 0; i < 32; ++i) if (h.st().learn[(size_t) i].dest >= 0) u.push_back (i); return u; }(); static int from = 0; if (from >= (int) used.size()) from = 0; int i = 0; for (size_t at = (size_t) from; at < used.size(); ++at) { const int n = used[at]; if (i >= 6) break; const float y = 62 + 28.0f * (float) i++; auto& cc = p.menu (R (8, y, 92, 21), [] { juce::StringArray s { "Waiting" }; for (int c = 0; c < 120; ++c) s.add ("CC " + Str (c)); return s; }(), [&h, n] { return h.st().learn[(size_t) n].cc + 1; }, [&h, n] (int c) { h.edit ([=] (State& s) { s.learn[(size_t) n].cc = (std::int16_t) (c - 1); }); }); cc.arrows = false; p.note (R (110, y, 240, 21), h.destName (h.st().learn[(size_t) n].dest), col (T().text), 12); p.button (R (384, y, 66, 21), "Remove", [&h, n] { h.edit ([n] (State& s) { s.learn[(size_t) n] = State::Learn {}; }); h.remake(); }); } if (i == 0) p.note (R (12, 90, 430, 18), "None yet.", m, 12); auto& b = p.button (R (8, 232, 180, 23), "Learn a controller", [&h, &p] { pickDest (h, p, [&h] (int c) { h.learn (c); }, true); }); b.tip = "Choose a control, then move a knob on your keyboard. Every control also has this in its right-click menu."; juce::ignoreUnused (b); if (used.size() > 6) { const int n = (int) used.size(); p.button (R (196, 232, 90, 23), "Next six", [&h, n] { from = from + 6 < n ? from + 6 : 0; h.remake(); }).tip = "Six controllers are listed at a time."; p.note (R (294, 232, 156, 23), Str (from + 1) + " to " + Str (juce::jmin (n, from + 6)) + " of " + Str (n), m, 11.5f, Just::centredRight); } break; }
            case 1: { cap (35, "Zone"); p.seg (R (132, 35, 318, 21), glob (uMpe), list (names::mpe)); const char* n[] = { "Bend", "Slide", "Pressure" }; for (int i = 0; i < 3; ++i) { auto& c = p.add<CurveBox> (R (8 + 149.3f * (float) i, 65, 143, 112), 4, [&h, i] { return widen (h.st().mpeCurve[(size_t) i]); }, [&h, i] (const CurveBox::C& x) { h.edit ([&] (State& s) { narrow (x, s.mpeCurve[(size_t) i]); }); }, col (Scr().fam[famPlayed])); auto* cb = &c; c.drawn = [&h, i] { return h.st().mpeCurve[(size_t) i].n > 1; }; c.path = [] (R r) { juce::Path q; q.startNewSubPath (r.getX(), r.getBottom()); q.lineTo (r.getRight(), r.getY()); return q; }; juce::ignoreUnused (cb); c.clear = [&h, i] { h.edit ([i] (State& s) { s.mpeCurve[(size_t) i].n = 0; }); }; p.note (R (8 + 149.3f * (float) i, 180, 143, 15), n[i], col (T().text2), 11.5f, Just::centred); } p.quiet (R (8, 212, 442, 34), { { glob (uMpeChannels), "Note channels" }, { glob (uMpeBend), "Note bend" }, { glob (uBendUp), "Wheel bend" } }, v); break; }
            case 2: cap (40, "Play"); p.seg (R (92, 40, 358, 21), glob (uPoly), list (names::poly)); cap (70, "When full"); p.seg (R (92, 70, 358, 21), glob (uSteal), list (names::steal)); cap (100, "Same note"); p.seg (R (92, 100, 358, 21), glob (uSameNote), list (names::same)); p.dial (glob (uVoices), 52, 164, 22, "Voices", v); p.dial (glob (uGlide), 140, 164, 22, "Glide", v); p.dial (glob (uDrift), 228, 164, 22, "Drift", v); p.dial (glob (uAnalog), 316, 164, 22, "Analog", v); p.dial (glob (uVelCurve), 404, 164, 22, "Velocity", v); break;
            case 3: { p.display (R (8, 40, 442, 140), [&h] (G& g, R r) { const float w = (r.getWidth() - 20) / 12; for (int i = 0; i < 12; ++i) { const float c = h.st().tuned ? (float) h.st().tuning[(size_t) (60 + i)] : 0.0f, x = r.getX() + 10 + w * (float) i; g.setColour (col (Scr().line)); g.fillRect (R (x + w / 2 - 0.5f, r.getY() + 12, 1, r.getHeight() - 36)); const float y = r.getY() + 12 + (r.getHeight() - 36) * (0.5f - juce::jlimit (-0.5f, 0.5f, c / 100)); const P2 q (x + w / 2, y); halo (g, q, 13, col (kPageTint[3]), 0.6f); g.setColour (col (Scr().accent, 0.5f)); g.fillRect (R (q.x - 0.8f, juce::jmin (y, r.getY() + 12 + (r.getHeight() - 36) * 0.5f), 1.6f, std::abs (y - (r.getY() + 12 + (r.getHeight() - 36) * 0.5f)))); g.setColour (col (Scr().accentText)); g.fillEllipse (R (6, 6).withCentre (q)); text (g, names::key[i], R (x, r.getBottom() - 20, w, 14), plex (11), col (Scr().muted), Just::centred); } text (g, h.st().tuned ? "cents from twelve equal steps" : "twelve equal steps", r.reduced (8, 4), plex (11), col (Scr().muted), Just::topRight); }, false).grid = false; p.quiet (R (8, 206, 442, 34), { { glob (uA4), "A above middle C" }, { glob (uSpread), "Voice spread" } }, v); break; }
            default: cap (38, "While playing"); p.seg (R (128, 38, 322, 21), glob (uLive), list (names::over)); cap (68, "Rendering"); p.seg (R (128, 68, 322, 21), glob (uRender), list (names::overRender)); cap (98, "Filters"); p.seg (R (128, 98, 322, 21), glob (uFiltQuality), list (names::over)); cap (128, "Modulation"); p.seg (R (128, 128, 322, 21), glob (uModFine), { "Normal", "Fine" }); p.quiet (R (8, 164, 442, 34), { { glob (uPartials), "Most partials" }, { glob (uCpuLimit), "CPU limit" } }, v); dynamic_cast<ValueCtl*> ((p.kids.end() - 2)->get())->fmt = [] (float x) { return Str (juce::roundToInt (x)); }; p.toggle (R (8, 220, 218, 23), "Stop silent layers", glob (uStopSilent)); p.toggle (R (232, 220, 218, 23), "Same random each play", glob (uSameRandom)); break;
        }
    }
    static int forceTab = 0, forceGroup = 0, shapeTab = 0, handTab = 0, forceSource = mLfo1;
    void forcesShowSource (Host& h, int s) { forceTab = 5; forceSource = s; Rows::top = 0; h.remake(); }
    // one modulator: its own picture and dials, and what it moves
    static void sourceView (Panel& p, float more)
    {
        Host& h = p.h; const int s = juce::jlimit (1, kSources - 1, forceSource); const Col m = col (T().muted);
        auto& which = p.button (R (12, 38, 130, 23), srcName (s) + "  ...", [&h, &p] { pickSource (h, p, "", [&h] (int v) { forcesShowSource (h, v); }); }); which.tip = "Choose the modulator. A click on one in the strip below does the same.";
        auto& add = p.button (R (456, 38, 96, 23), "+ Add target", [&h, &p, s] { pickDest (h, p, [&h, s] (int c) { h.connect (s, c); }); }); add.on = [] { return true; };
        const bool own = (s >= mVel && s <= mWheel) || (s >= mEnv1 && s < mMacro1) || s >= mPlant1;
        if (own) popPart (p, R (4, 32, 660, 176), [s] (Panel& q) { modulatorEditor (q, s); }, 0.835f);
        else
        {
            p.note (R (14, 96, 530, 18), s >= mMacro1 && s < mGest1 ? "A macro is a knob of its own: turn it under Macros on the main screen." : "This one is drawn in Rites.", m, 12, Just::centred);
            if (s >= mGest1) p.button (R (225, 124, 110, 23), "Open Rites", [&h] { if (h.goTo) h.goTo (4); });
        }
        for (auto [t, x] : { std::pair<const char*, float> { "Via", 52 }, { "Amount", 188 }, { "Moves", 357 }, { "Now", 490 } }) p.note (R (x, 184, 60, 16), t, m, 11);
        p.add<Rows> (R (8, 201, 544, 228 + more), gAll, s).kH = 30;
    }
    static bool stripOpen = false;                            // More: every source, three lines
    static constexpr int kPerLine = 13;
    static std::vector<int> stripShown (Host& h)
    {
        std::vector<int> o, rest; for (const int s : stripSources()) (h.rowsFrom (s) > 0 ? o : rest).push_back (s);
        if (stripOpen) { o.insert (o.end(), rest.begin(), rest.end()); return o; }
        for (const int s : { (int) mVel, (int) mWheel, (int) mEnv1 + 1, (int) mLfo1, (int) mRnd1, (int) mSeq1 }) if (o.size() < 6 && h.rowsFrom (s) == 0) o.push_back (s);      // something to drag, always
        return o;
    }
    static int stripLines (Host& h) { return juce::jlimit (1, 3, ((int) stripShown (h).size() + kPerLine - 1) / kPerLine); }
    static void forcesStrip (Panel& p)
    {
        Host& h = p.h; const auto all = stripShown (h); const float one = juce::jmin (50.0f, 506.0f / (float) juce::jlimit (1, kPerLine, (int) all.size())), y = 439 + 20.0f * (float) (3 - stripLines (h));
        for (size_t i = 0; i < all.size(); ++i) { auto c = sourceCell (h, all[i], true); c->setBounds (R (5 + one * (float) (i % kPerLine), y + 20.0f * (float) (i / kPerLine), one - 2, 18).toNearestInt()); p.addAndMakeVisible (*c); p.kids.push_back (std::move (c)); }
        auto& more = p.button (R (513, y + 20.0f * (float) (stripLines (h) - 1), 42, 18), stripOpen ? "Less" : "More", [&h] { stripOpen = ! stripOpen; h.remake(); }); more.tip = stripOpen ? "Show only the modulators in use." : "Show every modulator.";
    }
    static void forcesView (Panel& p)
    {
        Host& h = p.h; popTabs (p, 4, { "ROWS", "GRID", "CABLES", "SHAPE", "HANDS", "SOURCE" }, forceTab); const float more = 20.0f * (float) (3 - stripLines (h)); p.add<PopFrame> (R (4, 34, 552, 400 + more));
        if (forceTab == 0)
        {
            popPart (p, R (0, 29, 560, 402 + more), [] (Panel& q) { left (q, forceGroup); });
            juce::StringArray g; const char* n[] = { "All", "Layers", "Filters", "Ties", "Effects", "Mods" }; for (int i = 0; i < 6; ++i) g.add (Str (n[i]) + " " + Str ((int) rowsIn (h, i).size())); p.seg (R (8, 38, 544, 21), g, [] { return forceGroup; }, [&h] (int v) { forceGroup = v; h.remake(); });
            if (h.st().row[(size_t) h.row].used()) p.button (R (190, 404 + more, 170, 22), "Shape row " + Str (h.row + 1), [&h] { forceTab = 3; h.remake(); }).tip = "Its curve, via, smoothing and what goes in and out.";
        }
        else if (forceTab == 1) popPart (p, R (0, 3, 560, 431 + more), [] (Panel& q) { left (q, 6); });
        else if (forceTab == 2) popPart (p, R (0, 3, 560, 431 + more), [] (Panel& q) { left (q, 7); });
        else if (forceTab == 3) { popPart (p, R (51, 30, 458, 400), [] (Panel& q) { oneRow (q, shapeTab); }); p.seg (R (100, 38, 360, 21), { "Curve", "Via", "Smooth", "In and out" }, [] { return shapeTab; }, [&h] (int v) { shapeTab = v; h.remake(); }); }
        else if (forceTab == 5) sourceView (p, more);
        else { popPart (p, R (51, 34, 458, 264), [] (Panel& q) { hands (q, handTab); }); p.seg (R (51, 38, 458, 21), { "MIDI learn", "MPE zone", "Voices", "Tuning", "Quality" }, [] { return handTab; }, [&h] (int v) { handTab = v; h.remake(); }); }
        forcesStrip (p);
    }
    // ---- the modulation presets, apart from the sound's: "< name >" in the title bar
    static Str modShown (Host& h) { const auto& d = h.p.desk; return d.modPreset.isNotEmpty() && d.modAt == h.p.presetsPicked() ? d.modPreset : Str ("Modulation presets"); }
    static juce::StringArray modNames() { juce::StringArray o; for (const auto& m : modpresets::kFactory) o.add (m.name); for (const auto& f : CabalProcessor::modPresetFiles()) o.add (f.getFileNameWithoutExtension()); return o; }
    static void loadMod (Host& h, int index)      // -1: none
    {
        const auto all = modNames(); if (index >= all.size()) return;
        h.p.applyModPreset (index); h.p.desk.modPreset = index < 0 ? Str ("No modulation") : all[index]; h.p.desk.modAt = h.p.presetsPicked(); h.row = 0; Rows::top = 0;
        h.status = index < 0 ? Str ("Modulation cleared. Macro, gesture and flight rows stay.") : index < modpresets::kFactoryCount ? all[index] + ". " + Str (modpresets::kFactory[index].about) + "." : all[index] + "."; h.audition(); h.remake();
    }
    static Str modNameWrong (const Str& name)      // why one of the player's own may not be called this, or nothing
    {
        if (name.isEmpty()) return "Type a name.";
        for (const auto& m : modpresets::kFactory) if (name.equalsIgnoreCase (m.name)) return "A built-in preset has that name.";
        if (name.equalsIgnoreCase ("No modulation") || name.equalsIgnoreCase ("Modulation presets") || CabalProcessor::modPresetFile (name) == juce::File()) return "Choose another name.";
        return {};
    }
    struct ModName : Ctl      // the name of a modulation preset to be saved, or the new name of one
    {
        ModName (Host& x) : Ctl (x) { setTitle ("Name"); setWantsKeyboardFocus (true); } Str name, why, warned; juce::File from; bool asked = false;
        void tick() override { if (! asked && isShowing()) { asked = true; edit(); } }
        void paint (G& g) override { const auto r = getLocalBounds().toFloat(); g.setColour (col (T().inset)); g.fillRoundedRectangle (r, 7); ring (g, r, 7); if (box == nullptr) cnc::ui::text (g, name.isEmpty() ? Str ("Click to type a name") : name, r.reduced (9, 0), plex (12), col (Scr().text)); }
        void mouseUp (const juce::MouseEvent&) override { edit(); }
        void edit() { typeIn (getLocalBounds().toFloat(), name, [this] (const Str& s) -> Str { name = s.trim(); return save(); }); if (box != nullptr) { box->setTextToShowWhenEmpty ("Type a name", col (Scr().muted)); box->onTextChange = [this] { if (box != nullptr) name = box->getText().trim(); }; } }
        Str save()
        {
            why = modNameWrong (name); if (why.isNotEmpty()) return why; const auto to = CabalProcessor::modPresetFile (name), was = from;
            if (was == juce::File())
            {
                if (to.existsAsFile() && warned != name) { warned = name; return why = "You already have " + name + ". Save again to replace it."; }
                if (! h.p.saveModPreset (name)) return why = "This could not be saved.";
                h.p.desk.modPreset = name; h.p.desk.modAt = h.p.presetsPicked(); h.status = name + " is saved.";
            }
            else
            {
                if (to != was && to.existsAsFile()) return why = "You already have " + name + ".";
                if (! CabalProcessor::renameModPreset (was, name)) return why = "This could not be renamed.";
                if (h.p.desk.modPreset == was.getFileNameWithoutExtension()) h.p.desk.modPreset = to.getFileNameWithoutExtension();
                h.status = "Renamed to " + name + ".";
            }
            h.remake(); closeSheet (h); return {};
        }
    };
    static void nameModSheet (Host& h, juce::File from)      // none: save the modulation as it is; else rename that one
    {
        sheet (h, R (390, 200, 500, 108), { { from == juce::File() ? "Save as preset" : "Rename", col (T().accent) } }, [from] (Panel& p, int)
        {
            Host& H = p.h; const bool saving = from == juce::File(); sheetHead (p, saving ? "Save" : "Rename", saving ? Str ("The modulation as it is now, under a name of your own.") : "A new name for " + from.getFileNameWithoutExtension() + ".");
            auto* n = &p.add<ModName> (R (12, 46, 380, 28)); n->from = from; if (! saving) n->name = from.getFileNameWithoutExtension();
            auto& b = p.button (R (400, 46, 88, 28), saving ? "Save" : "Rename", [n, &H] { if (const Str why = n->save(); why.isNotEmpty()) { H.status = why; n->edit(); } }); b.primary = true;
            p.note (R (14, 80, 474, 18), "", col (T().text2), 11.5f).live = [n] { return n->why; };
        }, 0);
    }
    static void deleteModSheet (Host& h, juce::File file)
    {
        sheet (h, R (390, 200, 500, 88), { { "Delete", col (T().accent) } }, [file] (Panel& p, int)
        {
            Host& H = p.h; const Str name = file.getFileNameWithoutExtension(); sheetHead (p, "Delete", name + " goes to your computer's bin.");
            auto& b = p.button (R (400, 46, 88, 28), "Delete", [&H, file, name]
            {
                if (! CabalProcessor::deleteModPreset (file)) { H.status = name + " could not be moved to the bin."; return; }
                if (H.p.desk.modPreset == name) H.p.desk.modPreset = {};
                H.status = name + " is in the bin."; H.remake(); closeSheet (H);
            }); b.primary = true;
            p.button (R (304, 46, 88, 28), "Keep it", [&H] { closeSheet (H); });
        }, 0);
    }
    static void modMenu (Host& h, juce::Component& at)
    {
        juce::PopupMenu m; Host* H = &h; juce::Component::SafePointer<juce::Component> root (h.root); const auto all = modNames(); const Str now = modShown (h);
        m.addItem ("No modulation", [H, root] { if (root != nullptr) loadMod (*H, -1); });
        juce::PopupMenu sub; Str group;
        auto close_ = [&m, &sub, &group] { if (group.isNotEmpty()) m.addSubMenu (group, sub); sub = {}; };
        for (int i = 0; i < all.size(); ++i) { const Str g = i < modpresets::kFactoryCount ? Str (modpresets::kFactory[i].group) : Str ("Your own"); if (g != group) { close_(); group = g; } sub.addItem (all[i], true, now == all[i], [H, root, i] { if (root != nullptr) loadMod (*H, i); }); }
        close_(); m.addSeparator(); m.addItem ("Save as preset...", [H, root] { if (root != nullptr) nameModSheet (*H, {}); });
        if (const auto files = CabalProcessor::modPresetFiles(); ! files.isEmpty())
        {
            juce::PopupMenu own;
            for (const auto& f : files) { juce::PopupMenu one; one.addItem ("Rename...", [H, root, f] { if (root != nullptr) nameModSheet (*H, f); }); one.addItem ("Delete...", [H, root, f] { if (root != nullptr) deleteModSheet (*H, f); }); own.addSubMenu (f.getFileNameWithoutExtension(), one); }
            m.addSubMenu ("Rename or delete yours", own);
        }
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&at).withParentComponent (h.root));
    }
    struct ModPill : Ctl
    {
        ModPill (Host& x) : Ctl (x) { setWantsKeyboardFocus (true); setTitle ("Modulation preset"); tip = "Presets of the modulation alone: the sound stays. The arrows step through them."; } Str was;
        void tick() override { const auto n = modShown (h); if (n != was) { was = n; repaint(); } }
        void paint (G& g) override
        {
            const auto r = getLocalBounds().toFloat(); flatKey (g, r.reduced (1), hot); if (key) ring (g, r, kBtn);
            for (int side = 0; side < 2; ++side) { const float x = side == 0 ? 11.0f : r.getWidth() - 11, d = side == 0 ? -3.0f : 3.0f, y = r.getCentreY(); juce::Path p; p.startNewSubPath (x - d * 0.5f, y - 4); p.lineTo (x + d * 0.6f, y); p.lineTo (x - d * 0.5f, y + 4); g.setColour (col (hot ? T().text : T().muted)); g.strokePath (p, juce::PathStrokeType (1.4f)); }
            cnc::ui::text (g, modShown (h), r.reduced (20, 0), plex (11.5f, 1), col (T().text), Just::centred);
        }
        void step (int by) { const auto all = modNames(); int at = all.indexOf (modShown (h)); at = at < 0 ? (by > 0 ? 0 : all.size() - 1) : (at + by + all.size()) % all.size(); loadMod (h, at); }
        void mouseUp (const juce::MouseEvent& e) override { if (! getLocalBounds().contains (e.getPosition())) return; if (e.x < 22) step (-1); else if (e.x > getWidth() - 22) step (1); else modMenu (h, *this); }
        bool keyPressed (const juce::KeyPress& k) override
        {
            if (k.isKeyCode (juce::KeyPress::leftKey) || k.isKeyCode (juce::KeyPress::rightKey)) { step (k.isKeyCode (juce::KeyPress::leftKey) ? -1 : 1); return true; }
            if (k.isKeyCode (juce::KeyPress::returnKey)) { modMenu (h, *this); return true; }
            return false;
        }
    };
    std::unique_ptr<Page> makeForces (Host& h)
    {
        auto u = std::make_unique<Page> (h); u->panel (R (0, 50, kPopW, popH (3)), { { "", col (T().accent) } }, [] (Panel& q, int) { forcesView (q); }); u->add<ModPill> (R (306, 26, 214, 24)); auto& a = u->add<Slim> (R (194, 26, 106, 24), pModAmount, "Amount", col (T().accent)); a.fmt = [] (float v) { return v < 0.5f ? Str ("none") : Str (juce::roundToInt (v)) + " %"; }; a.tip = "How much the modulators move things, all at once. Macro, gesture and flight rows stay as they are. Double-click for 100 %."; return u;
    }
}
