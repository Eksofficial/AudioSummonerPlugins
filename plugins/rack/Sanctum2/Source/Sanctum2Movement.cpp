#include "Sanctum2Movement.h"

namespace snc::ui
{
    namespace
    {
        float val (const Sanctum2Processor& p, int s, int k) { return p.getParam (moveParam (s, k)); }
        int kindAt (const Sanctum2Processor& p, int s) { return juce::roundToInt (val (p, s, mvKind)); }
        void stroke (juce::Graphics& g, const juce::Path& q, juce::Colour col, float w) { g.setColour (col); g.strokePath (q, { w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded }); }
        void text (juce::Graphics& g, const juce::String& t, juce::Font f, juce::Rectangle<float> r, juce::Colour col, juce::Justification j = juce::Justification::left)
        {
            const float w = juce::GlyphArrangement::getStringWidth (f, t);
            if (w > r.getWidth()) f.setHorizontalScale (juce::jmax (0.72f, r.getWidth() / w));
            g.setFont (f); g.setColour (col); g.drawText (t, r, j, false);
        }
    }

    juce::String moverName (const Sanctum2Processor& p, int slot)
    {
        const int k = kindAt (p, slot);
        int n = 0; for (int i = 0; i <= slot; ++i) if (kindAt (p, i) == k) ++n;
        return juce::String (kMoveKind[juce::jlimit (0, 3, k)]) + " " + juce::String (n);
    }
    juce::String knobName (int p) { return p < kNumDials ? juce::String (kDialName[p]) : juce::String (kParams[juce::jlimit (0, kNumParams - 1, p)].name); }
    int freeMover (const Sanctum2Processor& p) { for (int i = 0; i < kMovers; ++i) if (kindAt (p, i) == kNothing) return i; return -1; }
    void makeMover (Sanctum2Processor& p, int s, int kind)
    {
        if (kind == kNothing) for (int k = 1; k < kMoveN; ++k) if (std::abs (val (p, s, k) - kParams[moveParam (s, k)].def) > 1.0e-4f) p.setParamFromUi (moveParam (s, k), kParams[moveParam (s, k)].def);
        p.setParamFromUi (moveParam (s, mvKind), (float) kind);
    }
    bool isOn (const Sanctum2Processor& p, int s, int param) { for (int r = 0; r < kRoutes; ++r) if (juce::roundToInt (val (p, s, mvTo0 + r)) == param + 1) return true; return false; }
    bool connect (Sanctum2Processor& p, int s, int param)
    {
        if (! movable (param)) return false;
        if (isOn (p, s, param)) return true;
        for (int r = 0; r < kRoutes; ++r) if (juce::roundToInt (val (p, s, mvTo0 + r)) == 0)
        {
            p.setParamFromUi (moveParam (s, mvAmt0 + r), 40.0f);
            p.setParamFromUi (moveParam (s, mvTo0 + r), (float) (param + 1));
            return true;
        }
        return false;
    }
    void disconnect (Sanctum2Processor& p, int s, int param)
    {
        for (int r = 0; r < kRoutes; ++r) if (juce::roundToInt (val (p, s, mvTo0 + r)) == param + 1) { p.setParamFromUi (moveParam (s, mvTo0 + r), 0.0f); p.setParamFromUi (moveParam (s, mvAmt0 + r), 0.0f); }
    }

    void moverCurve (juce::Path& q, const float* set, int s, juce::Rectangle<float> r, const std::vector<float>& follow)
    {
        const int k = mv::kindOf (set, s), n = 160;
        if (k == kFollow) { const size_t m = follow.size(); for (size_t i = 0; i < m; ++i) { const float x = r.getX() + r.getWidth() * (float) i / (float) juce::jmax ((size_t) 1, m - 1), y = r.getBottom() - r.getHeight() * follow[i]; if (i == 0) q.startNewSubPath (x, y); else q.lineTo (x, y); } return; }
        const int shape = juce::roundToInt (set[moveParam (s, mvShape)]);
        for (int i = 0; i <= n; ++i)
        {
            const double at = (double) juce::jmin (i, n - 0) / n;
            // a Wave shows two rounds, a Random eight
            const double rounds = k == kDraw ? 1.0 : shape == shRandom ? 8.0 : 2.0, u = juce::jmin (at * rounds, rounds - 1.0e-6);
            const float v = k == kDraw ? mv::drawn (set, s, u) : 0.5f + 0.5f * mv::wave (shape, u - std::floor (u), (unsigned int) u, s);
            const float x = r.getX() + r.getWidth() * (float) at, y = r.getBottom() - r.getHeight() * v;
            if (i == 0) q.startNewSubPath (x, y); else q.lineTo (x, y);
        }
    }

    //==============================================================================
    MoveBar::MoveBar (Sanctum2Processor& p) : proc (p)
    {
        for (auto& q : past) q.assign (100, 0.0f);
        setTooltip ("Movement\nClick an empty place for a Wave, a Follow or a Draw. Drag it onto any dial or knob and it moves that knob for you. Click it to change it.");
    }
    void MoveBar::tick (const Now& n)
    {
        now = &n;
        for (int i = 0; i < kMovers; ++i)
        {
            const int k = mv::kindOf (n.set.data(), i);
            if (k != kinds[i]) { kinds[i] = k; repaint(); }
            if (k != kNothing) repaint (box (i));
        }
        for (int i = 0; i < kMovers; ++i) if (mv::kindOf (n.set.data(), i) == kFollow) { auto& q = past[(size_t) i]; q.erase (q.begin()); q.push_back (n.view.move[i]); }
    }
    void MoveBar::paint (juce::Graphics& g)
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (c::side); g.fillRoundedRectangle (b, 7.0f); g.setColour (c::gold.withAlpha (0.33f)); g.drawRoundedRectangle (b.reduced (0.5f), 7.0f, 1.0f);
        text (g, "Movement", caps (15.0f), { 16, 9, 140, 22 }, c::ink);
        text (g, "drag onto any dial", ital (15.0f), { 16, 31, 146, 20 }, c::dim);
        const int first = freeMover (proc);
        for (int i = 0; i < kMovers; ++i)
        {
            const auto r = box (i).toFloat(); const int k = kindAt (proc, i);
            g.setColour (k != kNothing ? (hot == i || open == i ? c::key.brighter (0.12f) : c::key) : c::well.brighter (hot == i ? 0.06f : 0.02f)); g.fillRoundedRectangle (r, 5.0f);
            if (open == i || (held == i && pulling)) { g.setColour (c::ember); g.drawRoundedRectangle (r.reduced (0.75f), 5.0f, 1.5f); }
            if (k == kNothing) { if (i == first || hot == i) text (g, "+", plain (24.0f), r, hot == i ? c::ink : c::dim, juce::Justification::centred); continue; }
            text (g, moverName (proc, i), strong (13.5f), { r.getX() + 10, r.getY() + 3, 90, 18 }, c::ink);
            int n = 0; for (int q = 0; q < kRoutes; ++q) if (juce::roundToInt (val (proc, i, mvTo0 + q)) > 0) ++n;
            text (g, n == 0 ? "on nothing" : "on " + juce::String (n), plain (12.5f), { r.getX() + 62, r.getY() + 3, 71, 18 }, c::dim, juce::Justification::right);
            if (now == nullptr) continue;
            const auto cr = juce::Rectangle<float> (r.getX() + 11, r.getY() + 25, 120, 18);
            juce::Path q; moverCurve (q, now->set.data(), i, cr, past[(size_t) i]);
            stroke (g, q, c::warm, 1.8f);
            const float ph = now->view.phase[i], v = k == kWave ? 0.5f + 0.5f * now->view.move[i] : now->view.move[i];
            const float x = k == kFollow ? cr.getRight() : cr.getX() + cr.getWidth() * (k == kWave && juce::roundToInt (now->set[(size_t) moveParam (i, mvShape)]) != shRandom ? 0.5f * ph : k == kDraw ? ph : 0.5f);
            if (now->sound || k != kFollow) { g.setColour (c::ink); g.fillEllipse (juce::Rectangle<float> (6, 6).withCentre ({ x, cr.getBottom() - cr.getHeight() * juce::jlimit (0.0f, 1.0f, v) })); }
        }
    }
    void MoveBar::mouseMove (const juce::MouseEvent& e) { const int h = at (e.getPosition()); setMouseCursor (h < 0 ? juce::MouseCursor::NormalCursor : kindAt (proc, h) == kNothing ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::DraggingHandCursor); if (h != hot) { hot = h; repaint(); } }
    void MoveBar::mouseDown (const juce::MouseEvent& e) { held = at (e.getPosition()); pulling = false; }
    void MoveBar::mouseDrag (const juce::MouseEvent& e)
    {
        if (held < 0 || kindAt (proc, held) == kNothing || e.getDistanceFromDragStart() < 6) return;
        pulling = true;
        if (onCable) onCable (held, e.getPosition(), false);
    }
    void MoveBar::mouseUp (const juce::MouseEvent& e)
    {
        const int s = held; held = -1;
        if (s < 0) return;
        if (pulling) { pulling = false; if (onCable) onCable (s, e.getPosition(), true); return; }
        if (at (e.getPosition()) != s) return;
        const bool empty = kindAt (proc, s) == kNothing;
        if (! empty && ! e.mods.isPopupMenu()) { if (onOpen) onOpen (open == s ? -1 : s); return; }
        juce::PopupMenu m;
        if (empty) { m.addSectionHeader ("Move knobs with"); m.addItem (1, "Wave: a shape that repeats"); m.addItem (2, "Follow: how loud the sound is"); m.addItem (3, "Draw: a line you draw"); }
        else m.addItem (9, "Take " + moverName (proc, s) + " away");
        m.setLookAndFeel (&getLookAndFeel());
        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (box (s))), [safe = juce::Component::SafePointer<MoveBar> (this), s] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            makeMover (safe->proc, s, r == 9 ? 0 : r);
            if (safe->onOpen) safe->onOpen (r == 9 ? -1 : s);
        });
    }

    //==============================================================================
    MovePane::MovePane (Sanctum2Processor& p, const MoveBar& b) : proc (p), bar (b) {}
    void MovePane::show (int s) { slot = s; built = -1; setVisible (s >= 0); if (s >= 0) { build(); toFront (false); } }
    void MovePane::build()
    {
        built = kind(); knobs.clear();
        std::vector<int> v = built == kWave ? std::vector<int> { mvShape, mvSync, mvRate } : built == kFollow ? std::vector<int> { mvRise, mvFall } : std::vector<int> { mvSync, mvRate };
        const float w = 88.0f; float x = 396.0f + 0.5f * (280.0f - w * (float) v.size());
        for (int k : v)
        {
            static const char* const nm[] = { "", "Shape", "Rate", "In time", "Rise", "Fall" };
            auto q = std::make_unique<Knob> (proc, moveParam (slot, k), look (mEmpty), nm[k], 22.0f, true);
            q->setBounds (juce::roundToInt (x), 66, (int) w, 140); x += w;
            addAndMakeVisible (*q); knobs.push_back (std::move (q));
        }
        repaint();
    }
    void MovePane::tick (const Now& n)
    {
        now = &n;
        if (slot < 0) return;
        if (kind() == kNothing) { if (onClose) onClose(); return; }
        if (kind() != built) build();
        for (auto& k : knobs)
        {
            const auto p = (size_t) k->param(); k->show (n.set[p], n.set[p], false);
            if ((int) p == moveParam (slot, mvRate)) k->setAlpha (n.set[(size_t) moveParam (slot, mvSync)] > 0.5f ? 0.35f : 1.0f);   // in time with the project: the rate rests
        }
        repaint();
    }
    void MovePane::paint (juce::Graphics& g)
    {
        if (slot < 0 || now == nullptr) return;
        const auto b = getLocalBounds().toFloat();
        g.setColour (c::side.brighter (0.04f)); g.fillRoundedRectangle (b, 7.0f); g.setColour (c::ember.withAlpha (0.8f)); g.drawRoundedRectangle (b.reduced (0.75f), 7.0f, 1.5f);
        const int k = kind();
        for (int i = 1; i <= 3; ++i)
        {
            const auto r = kindR (i).toFloat(); const bool on = i == k;
            g.setColour (on ? c::lit : c::key); g.fillRoundedRectangle (r, 5); g.setColour (c::gold.withAlpha (0.4f)); g.drawRoundedRectangle (r.reduced (0.5f), 5, 1);
            text (g, kMoveKind[i], strong (15), r, on ? c::dark : c::ink, juce::Justification::centred);
        }
        const auto s = screen.toFloat();
        g.setColour (c::well); g.fillRoundedRectangle (s, 6); g.setColour (c::gold.withAlpha (0.5f)); g.drawRoundedRectangle (s.reduced (0.5f), 6, 1);
        const auto in = s.reduced (12, 14);
        for (int i = 1; i < 4; ++i) { g.setColour (c::gold.withAlpha (0.13f)); g.fillRect (in.getX() + in.getWidth() * (float) i / 4, in.getY(), 1.0f, in.getHeight()); }
        g.setColour (c::gold.withAlpha (0.22f)); g.fillRect (in.getX(), k == kWave ? in.getCentreY() : in.getBottom(), in.getWidth(), 1.0f);
        juce::Path q; moverCurve (q, now->set.data(), slot, in, bar.follow (slot)); stroke (g, q, c::warm, 2.4f);
        if (k == kDraw)
        {
            for (int i = 0; i < kPoints; ++i) { const float v = now->set[(size_t) moveParam (slot, mvPt0 + i)] * 0.01f; g.setColour (c::ink); g.fillEllipse (juce::Rectangle<float> (7, 7).withCentre ({ in.getX() + in.getWidth() * (float) i / kPoints, in.getBottom() - in.getHeight() * v })); }
            const float x = in.getX() + in.getWidth() * now->view.phase[slot]; g.setColour (c::ember.withAlpha (0.7f)); g.fillRect (x, in.getY(), 1.5f, in.getHeight());
            const auto r = clearR.toFloat(); const bool on = juce::roundToInt (now->set[(size_t) moveParam (slot, mvShape)]) == shSquare;
            g.setColour (on ? c::lit : c::key); g.fillRoundedRectangle (r, 5); g.setColour (c::gold.withAlpha (0.4f)); g.drawRoundedRectangle (r.reduced (0.5f), 5, 1); text (g, "Steps", strong (15), r, on ? c::dark : c::ink, juce::Justification::centred);
        }
        text (g, k == kDraw ? "draw across the screen" : k == kFollow ? "it goes with the sound coming in" : "", ital (15), { 396, 18, 280, 22 }, c::dim, juce::Justification::centred);
        // what it moves
        text (g, moverName (proc, slot) + " moves", caps (14), { 690, 16, 300, 24 }, c::ink);
        for (int r = 0; r < kRoutes; ++r)
        {
            const auto rr = routeR (r).toFloat(); const int to = juce::roundToInt (val (proc, slot, mvTo0 + r)) - 1;
            g.setColour (to >= 0 ? c::key : c::well); g.fillRoundedRectangle (rr, 5);
            if (to < 0) { text (g, "drag " + moverName (proc, slot) + " onto a dial or knob", ital (15), rr.reduced (12, 0), c::dim.withAlpha (0.8f)); continue; }
            text (g, knobName (to), strong (14.5f), rr.withTrimmedLeft (12).withWidth (158), c::ink);
            const auto sl = slideR (r).toFloat(); const float a = val (proc, slot, mvAmt0 + r), mid = sl.getCentreX(), x = mid + a * 0.01f * sl.getWidth() * 0.5f, y = sl.getCentreY();
            g.setColour (c::well); g.fillRoundedRectangle (sl.getX(), y - 3, sl.getWidth(), 6, 3); g.setColour (c::warm); g.fillRect (juce::jmin (mid, x), y - 3, std::abs (x - mid), 6.0f);
            g.setColour (c::gold); g.fillRect (mid - 0.75f, y - 7, 1.5f, 14.0f); g.setColour (c::ink); g.fillEllipse (x - 7, y - 7, 14, 14);
            text (g, (a > 0 ? "+" : "") + juce::String (juce::roundToInt (a)) + " %", plain (14.5f), { rr.getRight() - 80, rr.getY(), 46, rr.getHeight() }, c::ink, juce::Justification::right);
            const juce::Point<float> xc (rr.getRight() - 16, y); juce::Path cr; cr.startNewSubPath (xc.x - 5, xc.y - 5); cr.lineTo (xc.x + 5, xc.y + 5); cr.startNewSubPath (xc.x + 5, xc.y - 5); cr.lineTo (xc.x - 5, xc.y + 5); stroke (g, cr, c::dim, 2);
        }
        const auto xc = closeR.toFloat().getCentre(); juce::Path cr; cr.startNewSubPath (xc.x - 6, xc.y - 6); cr.lineTo (xc.x + 6, xc.y + 6); cr.startNewSubPath (xc.x + 6, xc.y - 6); cr.lineTo (xc.x - 6, xc.y + 6); stroke (g, cr, c::ink, 2.2f);
    }
    void MovePane::draw (juce::Point<float> p)
    {
        const auto in = screen.toFloat().reduced (12, 14);
        const int i = juce::jlimit (0, kPoints - 1, (int) ((p.x - in.getX()) / in.getWidth() * kPoints + (juce::roundToInt (val (proc, slot, mvShape)) == shSquare ? 0.0f : 0.5f)));
        const float v = 100.0f * juce::jlimit (0.0f, 1.0f, (in.getBottom() - p.y) / in.getHeight());
        const int from = lastPt < 0 ? i : lastPt; const float v0 = lastPt < 0 ? v : val (proc, slot, mvPt0 + lastPt);
        for (int k = juce::jmin (from, i); k <= juce::jmax (from, i); ++k)   // a quick hand skips points: they take the line between
        {
            auto* q = dynamic_cast<juce::RangedAudioParameter*> (proc.state->getParameter (kParams[moveParam (slot, mvPt0 + k)].id));
            if (q == nullptr) continue;
            if (std::find (touched.begin(), touched.end(), q) == touched.end()) { q->beginChangeGesture(); touched.push_back (q); }
            q->setValueNotifyingHost (q->convertTo0to1 (from == i ? v : v0 + (v - v0) * (float) (k - from) / (float) (i - from)));
        }
        lastPt = i;
    }
    void MovePane::mouseDown (const juce::MouseEvent& e)
    {
        const auto p = e.getPosition();
        dragRoute = -1; drawing = false; lastPt = -1;
        if (closeR.contains (p)) { if (onClose) onClose(); return; }
        for (int i = 1; i <= 3; ++i) if (kindR (i).contains (p)) { proc.setParamFromUi (moveParam (slot, mvKind), (float) i); return; }
        if (kind() == kDraw && clearR.contains (p)) { proc.setParamFromUi (moveParam (slot, mvShape), juce::roundToInt (val (proc, slot, mvShape)) == shSquare ? 0.0f : (float) shSquare); return; }
        if (kind() == kDraw && screen.contains (p)) { drawing = true; draw (e.position); return; }
        for (int r = 0; r < kRoutes; ++r)
        {
            const int to = juce::roundToInt (val (proc, slot, mvTo0 + r)) - 1;
            if (to < 0 || ! routeR (r).contains (p)) continue;
            if (p.x > routeR (r).getRight() - 34) { disconnect (proc, slot, to); return; }
            if (slideR (r).expanded (10, 0).contains (p)) { dragRoute = r; held = dynamic_cast<juce::RangedAudioParameter*> (proc.state->getParameter (kParams[moveParam (slot, mvAmt0 + r)].id)); if (held != nullptr) held->beginChangeGesture(); mouseDrag (e); }
        }
    }
    void MovePane::mouseDrag (const juce::MouseEvent& e)
    {
        if (drawing) { draw (e.position); return; }
        if (dragRoute < 0 || held == nullptr) return;
        const auto s = slideR (dragRoute).toFloat();
        float a = juce::jlimit (-100.0f, 100.0f, (e.position.x - s.getCentreX()) / s.getWidth() * 200.0f);
        held->setValueNotifyingHost (held->convertTo0to1 (std::abs (a) < 3.0f ? 0.0f : a));
    }
    void MovePane::mouseUp (const juce::MouseEvent&)
    {
        if (held != nullptr) held->endChangeGesture();
        for (auto* q : touched) q->endChangeGesture();
        touched.clear(); held = nullptr; dragRoute = -1; drawing = false;
    }
    void MovePane::mouseDoubleClick (const juce::MouseEvent&) {}
}
