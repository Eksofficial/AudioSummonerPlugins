#include "MasonryEditor.h"
#include "SummonerKit/SkMetrics.h"

namespace
{
    constexpr int kW = 860;
    constexpr int kH = MasonryAudioProcessorEditor::designH;

    // design system: 16 px inset, 32 px controls, a 48 px bar, 8 px between panels (SkMetrics.h)
    constexpr int kIn = sk::metrics::kInset, kCtl = sk::metrics::kControlH, kBar = sk::metrics::kHeaderH;
    const juce::Rectangle<int> echoRect  (16, 58, 556, 268);
    const juce::Rectangle<int> planRect  (580, 58, 264, 268);
    const juce::Rectangle<float> panelA  (16.0f, 334.0f, 270.0f, 182.0f);
    const juce::Rectangle<float> panelB  (294.0f, 334.0f, 332.0f, 182.0f);
    const juce::Rectangle<float> panelC  (634.0f, 334.0f, 210.0f, 182.0f);
    const juce::Rectangle<float> stripRect (16.0f, 524.0f, 828.0f, 168.0f);

    const char* const surfaceNames[7] = { "West wall", "East wall", "North wall", "South wall", "Floor", "Ceiling", "2nd to 4th order" };
    const int meterEngineIdx[8] = { 0, 1, 2, 3, 6, 7, 4, 5 };   // processor order L R C LFE Lb Rb Ls Rs -> engine index

    void drawDisplay (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setGradientFill (juce::ColourGradient (fab::displayTop, 0.0f, r.getY(), fab::displayBot, 0.0f, r.getBottom(), false));
        grimoire::fillBox (g, r, 10.0f);
        g.setColour (fab::border);
        grimoire::drawBox (g, r.reduced (0.5f), 10.0f, 1.0f);
    }

    void caption (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r)
    {
        g.setColour (fab::dim);
        g.setFont (fab::caps (9.0f));
        g.drawFittedText (t, r.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    }

    juce::String msText (float ms)
    {
        return ms >= 1000.0f ? juce::String (ms / 1000.0f, 2) + " s" : (ms < 10.0f ? juce::String (ms, 1) : juce::String (juce::roundToInt (ms))) + " ms";
    }

    juce::String angleText (float a)
    {
        const float m = std::abs (a);
        if (m < 4.0f) return "front";
        if (m > 176.0f) return "behind";
        return juce::String ((int) std::lround (m)) + " deg " + (a > 0.0f ? "right" : "left") + (m > 90.0f ? " (behind)" : "");
    }

    float niceStep (float x)
    {
        static const float s[] = { 1, 2, 5, 10, 20, 25, 50, 100, 200, 250, 500, 1000, 2000, 5000 };
        for (float v : s) if (v >= x) return v;
        return 5000.0f;
    }

    void setP (MasonryAudioProcessor& proc, int idx, float v)
    {
        if (auto* p = proc.param (idx)) p->setValueNotifyingHost (p->convertTo0to1 (v));
    }
}

//==============================================================================
// EchogramView
//==============================================================================
float EchogramView::rangeMs() const
{
    const float r = slapMode() ? slapRange : roomRange;
    if (r > 0.0f) return r;
    float mx = 0.0f;
    for (int i = 0; i < view.numTaps; ++i) mx = std::max (mx, view.taps[i].delayMs);
    static const float nice[] = { 25, 50, 100, 200, 400, 800, 1600, 3200, 6400, 12800 };
    for (float n : nice) if (n >= mx * 1.05f) return n;
    return 12800.0f;
}

float EchogramView::xOf (float ms) const { const auto p = plot(); return p.getX() + ms / rangeMs() * p.getWidth(); }
float EchogramView::yOf (float db) const { const auto p = plot(); return p.getY() + (-juce::jlimit (-48.0f, 0.0f, db)) / 48.0f * p.getHeight(); }

int EchogramView::tapAt (juce::Point<float> pt) const
{
    const auto p = plot();
    int best = -1;
    float bd = 7.0f;
    for (int i = 0; i < view.numTaps; ++i)
    {
        const auto& t = view.taps[i];
        const float x = xOf (t.delayMs), y = yOf (t.levelDb);
        if (x > p.getRight() + 1.0f || pt.y < y - 6.0f || pt.y > p.getBottom() + 6.0f) continue;
        const float d = std::abs (pt.x - x);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

int EchogramView::dragKind (const masonry::Tap& t) const
{
    if (! slapMode())
        return (t.surface >= 0 && t.surface <= 5) ? 1 : 0;
    if (t.surface != -1 || t.order != 1) return 0;
    const float pre = proc.raw (mp::PreDelay);
    if (std::abs (t.delayMs - (pre + view.slapMs)) < 0.05f)
        return proc.raw (mp::SlapSync) < 0.5f ? 2 : 0;
    return proc.raw (mp::Slap2On) > 0.5f ? 3 : 0;
}

void EchogramView::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    drawDisplay (g, b);
    const auto p = plot();
    const bool slap = slapMode();
    const float range = rangeMs();

    caption (g, slap ? "ECHOES  -  DELAY AGAINST LEVEL" : "REFLECTIONS  -  DELAY AGAINST LEVEL", { 16.0f, 3.0f, 260.0f, 14.0f });

    // grid
    g.setFont (fab::sans (9.0f));
    for (int db = 0; db >= -48; db -= 12)
    {
        const float y = yOf ((float) db);
        g.setColour (fab::faint);
        g.drawHorizontalLine ((int) y, p.getX(), p.getRight());
        g.setColour (fab::dim);
        g.drawText (juce::String (db), juce::Rectangle<float> (0.0f, y - 7.0f, p.getX() - 6.0f, 14.0f), juce::Justification::centredRight, false);
    }
    const float step = niceStep (range / 5.0f);
    for (float t = 0.0f; t <= range + 0.01f; t += step)
    {
        const float x = xOf (t);
        g.setColour (fab::faint);
        g.drawVerticalLine ((int) x, p.getY(), p.getBottom());
        g.setColour (fab::dim);
        g.drawText (msText (t), juce::Rectangle<float> (x - 30.0f, p.getBottom() + 4.0f, 60.0f, 14.0f), juce::Justification::centred, false);
    }

    // direct marker
    g.setColour (fab::text);
    g.fillRect (xOf (0.0f) - 1.0f, p.getY(), 2.0f, p.getHeight());
    g.setFont (fab::caps (8.0f));
    g.drawFittedText ("DIRECT", juce::Rectangle<float> (xOf (0.0f) + 4.0f, p.getY() - 12.0f, 50.0f, 12.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);

    // stems (a hovered / selected wall lights its stems and quiets the other walls')
    const int fw = (! slap && focus != nullptr) ? focus->shown() : -1;
    for (int i = 0; i < view.numTaps; ++i)
    {
        const auto& t = view.taps[i];
        if (t.delayMs > range) continue;
        juce::Colour c = slap ? (dragKind (t) == 3 || (t.surface == -1 && std::abs (t.delayMs - (proc.raw (mp::PreDelay) + t.order * view.slapMs)) > 0.05f)
                                    ? fab::teal : fab::amber)
                              : masonrySurfaceColour (t.surface >= 0 ? t.surface : 6);
        const float x = xOf (t.delayMs), y = yOf (t.levelDb);
        const bool lit = fw >= 0 && t.surface == fw;
        const bool hot = i == hover || (i == dragTapIdx) || lit;
        float alpha = t.surface == 6 ? 0.55f : 0.9f;
        if (fw >= 0 && ! lit) alpha *= 0.4f;
        g.setColour (c.withAlpha (alpha));
        g.fillRect (x - (hot ? 2.0f : 1.25f), y, hot ? 4.0f : 2.5f, p.getBottom() - y);
        g.fillEllipse (x - (hot ? 5.0f : 3.5f), y - (hot ? 5.0f : 3.5f), hot ? 10.0f : 7.0f, hot ? 10.0f : 7.0f);
    }

    // legend / hover readout
    if (hover >= 0 && hover < view.numTaps)
    {
        const auto& t = view.taps[hover];
        juce::String s = t.surface >= 0 ? juce::String (surfaceNames[t.surface]) : "Echo " + juce::String (t.order);
        if (t.surface >= 0 && t.surface <= 5 && materialOf) s << " - " << materialOf (t.surface);
        if (t.surface >= 0) s << " (order " << t.order << ")";
        s << "   " << msText (t.delayMs) << "   " << juce::String (t.levelDb, 1) << " dB   from " << angleText (t.angleDeg);
        g.setColour (fab::text);
        g.setFont (fab::sans (10.5f, true));
        g.drawText (s, juce::Rectangle<float> (16.0f, 20.0f, (float) getWidth() - 32.0f, 14.0f), juce::Justification::centredLeft, false);
    }
    else if (! slap)
    {
        float x = 96.0f;   // right of the DIRECT label, which sits at the same height
        const char* nm[7] = { "W", "E", "N", "S", "FLOOR", "CEIL", "2ND-4TH" };
        g.setFont (fab::caps (8.0f));
        for (int s = 0; s < 7; ++s)
        {
            g.setColour (masonrySurfaceColour (s));
            g.fillEllipse (x, 24.0f, 7.0f, 7.0f);
            const float w = 10.0f + 6.5f * sk::kTextScale * (float) juce::String (nm[s]).length();
            if (s == fw)
            {
                g.setColour (masonrySurfaceColour (s).withAlpha (0.25f));
                grimoire::fillBox (g, x - 4.0f, 19.0f, w + 12.0f, 17.0f, 4.0f);
                g.setColour (masonrySurfaceColour (s));
                grimoire::drawBox (g, x - 4.0f, 19.0f, w + 12.0f, 17.0f, 4.0f, 1.2f);
            }
            g.setColour (s == fw ? fab::text : fab::dim);
            g.drawText (nm[s], juce::Rectangle<float> (x + 10.0f, 21.0f, w, 13.0f), juce::Justification::centredLeft, false);
            x += w + 14.0f;
        }
    }

    // range chooser
    {
        const auto r = rangeButton();
        const juce::Colour acc = grimoire::on() ? grimoire::col::ember : fab::blue;
        g.setColour (acc.withAlpha (0.6f));
        grimoire::drawBox (g, r.reduced (0.5f), 4.0f, 1.0f);
        g.setColour (fab::text);
        g.setFont (fab::caps (8.5f));
        const float cur = slap ? slapRange : roomRange;
        g.drawFittedText ("RANGE  " + (cur <= 0.0f ? juce::String ("AUTO (") + msText (range) + ")" : msText (cur)) + "  v", r.reduced (3.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
    }

    if (! slap && proc.raw (mp::Move) > 0.5f)
    {
        g.setColour (fab::dim);
        g.setFont (fab::sans (9.0f));
        g.drawText ("the source is moving: stems follow it", juce::Rectangle<float> (p.getRight() - 230.0f, p.getBottom() - 16.0f, 226.0f, 12.0f), juce::Justification::centredRight, false);
    }
}

void EchogramView::mouseMove (const juce::MouseEvent& e)
{
    if (dragTapIdx >= 0) return;
    const int h = rangeButton().contains (e.position) ? -1 : tapAt (e.position);
    if (h != hover) { hover = h; repaint(); }
    if (focus != nullptr)
        focus->hover = (h >= 0 && ! slapMode() && view.taps[h].surface >= 0 && view.taps[h].surface <= 5) ? view.taps[h].surface : -1;
    const bool canDrag = h >= 0 && dragKind (view.taps[h]) != 0;
    setMouseCursor (rangeButton().contains (e.position) ? juce::MouseCursor::PointingHandCursor
                    : canDrag ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}

void EchogramView::mouseDown (const juce::MouseEvent& e)
{
    if (rangeButton().contains (e.position))
    {
        const bool slap = slapMode();
        juce::PopupMenu m;
        static const float vals[] = { 0, 25, 50, 100, 200, 400, 800, 1600, 3200 };
        const float cur = slap ? slapRange : roomRange;
        for (int i = 0; i < 9; ++i)
            m.addItem (i + 1, vals[i] <= 0 ? juce::String ("Auto") : msText (vals[i]), true, vals[i] == cur);
        m.setLookAndFeel (&fab::lnf());   // the menu takes the window's look (a menu has none of its own)
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                         [safe = juce::Component::SafePointer<EchogramView> (this), slap] (int r)
                         {
                             if (safe == nullptr || r <= 0) return;
                             (slap ? safe->slapRange : safe->roomRange) = vals[r - 1];
                             safe->repaint();
                         });
        return;
    }

    const int i = tapAt (e.position);
    if (i < 0) return;
    kind = dragKind (view.taps[i]);
    if (kind == 0) return;
    dragTapIdx = i;
    surf = view.taps[i].surface;
    v0 = view;
    for (int k = 0; k < mp::Count; ++k) start[k] = proc.raw (k);

    touched.clear();
    auto add = [this] (int idx) { if (auto* p = proc.param (idx)) { p->beginChangeGesture(); touched.push_back (p); } };
    if (kind == 1)
    {
        const int a = surf / 2;
        add (mp::RoomW + a); add (mp::SrcX + a); add (mp::LisX + a);
        if (a == 0) { add (mp::LineAx); add (mp::LineBx); }
        if (a == 1) { add (mp::LineAy); add (mp::LineBy); }
    }
    else add (kind == 2 ? mp::SlapDist : mp::Slap2Dist);
}

// DRAG MAPPING (Room): the dragged stem's delay is the excess path over the direct sound plus pre-delay,
//   delay = pre + (L - direct) / c, so the new reflected path length is L' = direct + (delay' - pre) * c.
// For a wall on axis a (x: W/E, y: N/S, z: floor/ceiling) with source s and listener l on that axis (scene
// metres at drag start, i.e. after Size and Distance) and the other two axes contributing perp^2:
//   along-axis path R = sqrt(L'^2 - perp^2).
//   High wall (E, S, ceiling): wall position = (R + s + l) / 2, which is the room dimension itself.
//   Low wall (W, N, floor): the engine keeps that wall at 0, so the wall moves by t = (s + l - R) / 2 and the
//     whole scene shifts with it: dimension -= t, source / listener / Line A and B along that axis -= t
//     (clamped inside the room).
// Scene metres are divided by Size to get parameter metres. Out-of-range moves are clamped.
// Slapback: first echo of wall 1 sets slapDistM = (delay' - pre) / 1000 * c / 2 (wall 2: slap2DistM).
void EchogramView::applyDrag (float delayMs)
{
    if (kind >= 2)
    {
        const float pre = start[mp::PreDelay];
        const float d = juce::jlimit (2.0f, 170.0f, std::max (0.0f, delayMs - pre) * 0.001f * masonry::kSpeedOfSound * 0.5f);
        setP (proc, kind == 2 ? mp::SlapDist : mp::Slap2Dist, d);
        return;
    }

    const float S = start[mp::Size];
    const float vs[3] = { v0.srcX, v0.srcY, v0.srcZ }, vl[3] = { v0.lisX, v0.lisY, v0.lisZ };
    const int a = surf / 2;
    const bool high = (surf % 2) == 1;
    float perp2 = 0.0f;
    for (int k = 0; k < 3; ++k) if (k != a) perp2 += (vs[k] - vl[k]) * (vs[k] - vl[k]);
    const float direct = std::sqrt (perp2 + (vs[a] - vl[a]) * (vs[a] - vl[a]));
    const float ex = std::max (0.05f, delayMs - start[mp::PreDelay]);
    const float Lp = direct + ex * (masonry::kSpeedOfSound * 0.001f);
    const float R = std::sqrt (std::max (Lp * Lp - perp2, 0.01f));

    const int dimI = mp::RoomW + a, srcI = mp::SrcX + a, lisI = mp::LisX + a;
    const int lineI[2] = { a == 0 ? (int) mp::LineAx : (int) mp::LineAy, a == 0 ? (int) mp::LineBx : (int) mp::LineBy };
    const bool hasLine = a < 2;
    const auto rg = proc.param (dimI)->getNormalisableRange();
    const float dim0 = start[dimI], sp = start[srcI], lp = start[lisI];

    if (! high)
    {
        float shift = (vs[a] + vl[a] - R) * 0.5f / S;
        shift = std::min (shift, std::min (sp, lp) - 0.05f);
        const float newDim = juce::jlimit (rg.start, rg.end, dim0 - shift);
        shift = dim0 - newDim;
        setP (proc, dimI, newDim);
        setP (proc, srcI, juce::jlimit (0.0f, newDim, sp - shift));
        setP (proc, lisI, juce::jlimit (0.0f, newDim, lp - shift));
        if (hasLine) for (int i : lineI) setP (proc, i, juce::jlimit (0.0f, newDim, start[i] - shift));
    }
    else
    {
        float lower = std::max (sp, lp) + 0.05f;
        if (hasLine) for (int i : lineI) lower = std::max (lower, start[i] + 0.05f);
        const float newDim = juce::jlimit (std::max (rg.start, lower), rg.end, (R + vs[a] + vl[a]) * 0.5f / S);
        setP (proc, dimI, newDim);
    }
}

void EchogramView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragTapIdx < 0 || kind == 0) return;
    const auto p = plot();
    const float ms = juce::jlimit (0.0f, rangeMs(), (e.position.x - p.getX()) / p.getWidth() * rangeMs());
    applyDrag (ms);
}

void EchogramView::endGestures()
{
    for (auto* p : touched) p->endChangeGesture();
    touched.clear();
}

void EchogramView::mouseUp (const juce::MouseEvent&)
{
    endGestures();
    dragTapIdx = -1;
    kind = 0;
}

//==============================================================================
// PlanView
//==============================================================================
PlanView::Xf PlanView::xf() const
{
    const auto a = area();
    const float W = std::max (1.0f, view.roomW), D = std::max (1.0f, view.roomD);
    const float s = std::min (a.getWidth() / W, a.getHeight() / D);
    return { a.getX() + (a.getWidth() - W * s) * 0.5f, a.getY() + (a.getHeight() - D * s) * 0.5f, s };
}

// scene point -> where the source really ends up (Distance scales the offset from the listener)
juce::Point<float> PlanView::distMap (float x, float y) const
{
    const float d = proc.raw (mp::Dist);
    return { juce::jlimit (0.0f, view.roomW, view.lisX + (x - view.lisX) * d), juce::jlimit (0.0f, view.roomD, view.lisY + (y - view.lisY) * d) };
}

float PlanView::slapY (float dist) const
{
    const auto a = area();
    const float ly = a.getBottom() - 6.0f;
    return ly - std::sqrt (juce::jlimit (0.0f, 1.0f, dist / 170.0f)) * (ly - a.getY() - 6.0f);
}

float PlanView::slapDistAt (float y) const
{
    const auto a = area();
    const float ly = a.getBottom() - 6.0f;
    const float f = juce::jlimit (0.0f, 1.0f, (ly - y) / (ly - a.getY() - 6.0f));
    return juce::jlimit (2.0f, 170.0f, 170.0f * f * f);
}

void PlanView::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    drawDisplay (g, b);
    const bool slap = slapMode();
    const juce::Colour acc = grimoire::on() ? grimoire::col::ember : fab::blue;

    if (slap)
    {
        caption (g, "ECHO GEOMETRY", { 16.0f, 8.0f, 200.0f, 16.0f });
        const auto a = area();
        const float lx = a.getCentreX(), ly = a.getBottom() - 6.0f;
        const float d1 = view.slapMs * 0.001f * masonry::kSpeedOfSound * 0.5f;
        const bool two = proc.raw (mp::Slap2On) > 0.5f;
        const float d2 = proc.raw (mp::Slap2Dist);
        const bool sync = proc.raw (mp::SlapSync) > 0.5f;

        auto wall = [&] (float dist, juce::Colour c, float xo, const juce::String& txt)
        {
            const float y = slapY (dist);
            g.setColour (c);
            g.fillRoundedRectangle (a.getX(), y - 2.0f, a.getWidth(), 4.0f, 1.0f);
            g.setColour (c.withAlpha (0.7f));
            g.drawLine (lx + xo - 5.0f, ly - 12.0f, lx + xo - 5.0f, y + 4.0f, 1.5f);   // out
            g.drawLine (lx + xo + 5.0f, y + 4.0f, lx + xo + 5.0f, ly - 12.0f, 1.5f);   // and back
            g.setColour (fab::text);
            g.setFont (fab::sans (10.0f, true));
            g.drawText (txt, juce::Rectangle<float> (a.getX(), y - 18.0f, a.getWidth(), 14.0f), juce::Justification::centredRight, false);
        };
        if (two) wall (d2, fab::teal, 18.0f, juce::String (d2, 1) + " m  " + msText (2.0f * d2 / masonry::kSpeedOfSound * 1000.0f));
        wall (d1, fab::amber, -18.0f, juce::String (d1, 1) + " m  " + msText (view.slapMs) + (sync ? "  (synced)" : ""));

        g.setColour (fab::listenerFill);
        g.fillEllipse (lx - 9.0f, ly - 9.0f, 18.0f, 18.0f);
        g.setColour (fab::listenerLine);
        g.drawEllipse (lx - 9.0f, ly - 9.0f, 18.0f, 18.0f, 1.0f);
        juce::Path nose;
        nose.addTriangle (lx, ly - 15.0f, lx - 4.0f, ly - 10.0f, lx + 4.0f, ly - 10.0f);
        g.fillPath (nose);
        g.setColour (fab::dim);
        g.setFont (fab::sans (9.0f));
        g.drawText (sync ? "walls are drawn to scale; the first one follows the tempo" : "drag a wall up or down to set its distance",
                    juce::Rectangle<float> (12.0f, b.getBottom() - 18.0f, b.getWidth() - 24.0f, 12.0f), juce::Justification::centred, false);
        return;
    }

    caption (g, "ROOM PLAN", { 16.0f, 8.0f, 120.0f, 16.0f });
    g.setColour (fab::dim);
    g.setFont (fab::caps (8.0f));
    g.drawText ("N  (you face north)", juce::Rectangle<float> (b.getWidth() - 140.0f, 8.0f, 126.0f, 14.0f), juce::Justification::centredRight, false);

    const auto t = xf();
    const float W = view.roomW, D = view.roomD;
    const auto tl = toPx (t, 0.0f, 0.0f), br = toPx (t, W, D);
    const juce::Rectangle<float> room (tl, br);
    g.setColour (grimoire::lightOn() ? grimoire::col::glow.withAlpha (0.85f) : fab::body.withAlpha (0.45f));   // (light: a parchment plan, not a grey block)
    g.fillRect (room);
    auto matOf = [this] (int w) { return juce::jlimit (0, 11, (int) std::lround (proc.raw (mp::MatW + w))); };
    sk::matart::fill (g, room, matOf (4), grimoire::lightOn() ? 0.30f : 0.26f);   // the floor

    const int fw = focus != nullptr ? focus->shown() : -1;   // hovered / selected surface

    // first-order rays: source -> wall -> listener
    {
        const float sx = view.srcX, sy = view.srcY, lx = view.lisX, ly = view.lisY;
        auto ray = [&] (int surfIdx, float ix, float iy, bool vertical, float wallPos)
        {
            // intersect the line image -> listener with the wall (vertical: x = wallPos, else y = wallPos)
            float u;
            if (vertical) u = (wallPos - ix) / (lx - ix + 1e-6f); else u = (wallPos - iy) / (ly - iy + 1e-6f);
            const float px = ix + (lx - ix) * u, py = iy + (ly - iy) * u;
            if (px < -0.01f || px > W + 0.01f || py < -0.01f || py > D + 0.01f) return;
            const auto s0 = toPx (t, sx, sy), p0 = toPx (t, px, py), l0 = toPx (t, lx, ly);
            const bool on = surfIdx == fw;
            g.setColour (masonrySurfaceColour (surfIdx).withAlpha (on ? 1.0f : (fw >= 0 ? 0.25f : 0.55f)));
            g.drawLine (s0.x, s0.y, p0.x, p0.y, on ? 2.0f : 1.0f);
            g.drawLine (p0.x, p0.y, l0.x, l0.y, on ? 2.0f : 1.0f);
            if (on) g.fillEllipse (p0.x - 3.5f, p0.y - 3.5f, 7.0f, 7.0f);   // the reflection point, like the stem's dot
        };
        ray (0, -sx, sy, true, 0.0f);
        ray (1, 2.0f * W - sx, sy, true, W);
        ray (2, sx, -sy, false, 0.0f);
        ray (3, sx, 2.0f * D - sy, false, D);
        const auto s0 = toPx (t, sx, sy), l0 = toPx (t, lx, ly);
        g.setColour (fab::text.withAlpha (0.35f));
        g.drawLine (s0.x, s0.y, l0.x, l0.y, 1.0f);
    }

    // movement path
    const int mm = (int) std::lround (proc.raw (mp::Move));
    const float S = proc.raw (mp::Size);
    if (mm > 0)
    {
        juce::Path path;
        auto pt = [&] (float x, float y) { const auto m = distMap (x, y); return toPx (t, m.x, m.y); };
        const float cx = proc.raw (mp::SrcX) * S, cy = proc.raw (mp::SrcY) * S, r = proc.raw (mp::Orbit) * S;
        if (mm == masonry::MoveLine)
        {
            path.startNewSubPath (pt (proc.raw (mp::LineAx) * S, proc.raw (mp::LineAy) * S));
            path.lineTo (pt (proc.raw (mp::LineBx) * S, proc.raw (mp::LineBy) * S));
        }
        else
            for (int i = 0; i <= 120; ++i)
            {
                const float th = juce::MathConstants<float>::twoPi * (float) i / 120.0f;
                float x = 0.0f, y = 0.0f;
                if (mm == masonry::MoveOrbit)         { x = cx + r * std::sin (th); y = cy - r * std::cos (th); }
                else if (mm == masonry::MoveFigure8)  { x = cx + r * std::sin (th); y = cy - r * std::sin (th) * std::cos (th); }
                else   // Path: the engine's fixed closed curve about the room centre
                {
                    const float ps = proc.raw (mp::PathScale);
                    const float ax = ps * 0.45f * W, ay = ps * 0.45f * D;
                    x = 0.5f * W + ax * (0.75f * std::sin (th) + 0.25f * std::sin (2.0f * th));
                    y = 0.5f * D - ay * (0.7f * std::cos (th) + 0.3f * std::sin (3.0f * th));
                }
                const auto q = pt (x, y);
                if (i == 0) path.startNewSubPath (q); else path.lineTo (q);
            }
        const float dashes[] = { 4.0f, 3.0f };
        juce::Path dashed;
        juce::PathStrokeType (1.2f).createDashedStroke (dashed, path, dashes, 2);
        g.setColour (acc.withAlpha (0.8f));
        g.fillPath (dashed);
    }

    // walls
    {
        auto wallBar = [&] (int w, juce::Rectangle<float> r)
        {
            const bool on = w == fw, upright = r.getWidth() < r.getHeight();
            const auto band = r.expanded (upright ? 4.0f : 3.0f, upright ? 3.0f : 4.0f);   // as thick as a wall, in its material
            if (on) { g.setColour (masonrySurfaceColour (w).withAlpha (0.35f)); grimoire::fillBox (g, band.expanded (4.0f), 4.0f); }
            if (matOf (w) != 7) { sk::matart::fill (g, band, matOf (w), 1.0f, 0.45f); g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawRect (band, 1.0f); }
            // a thin line of the surface's colour along the inside (the one its rays and echoes are drawn in); alone, and dashed, for open air
            const auto c = room.getCentre();
            const juce::Line<float> in = upright ? juce::Line<float> (r.getCentreX() + (r.getCentreX() < c.x ? 6.5f : -6.5f), r.getY() + 6.0f, r.getCentreX() + (r.getCentreX() < c.x ? 6.5f : -6.5f), r.getBottom() - 6.0f)
                                                 : juce::Line<float> (r.getX() + 6.0f, r.getCentreY() + (r.getCentreY() < c.y ? 6.5f : -6.5f), r.getRight() - 6.0f, r.getCentreY() + (r.getCentreY() < c.y ? 6.5f : -6.5f));
            g.setColour (on ? masonrySurfaceColour (w).brighter (0.3f) : masonrySurfaceColour (w));
            if (matOf (w) == 7) { const float dash[] = { 5.0f, 4.0f }; g.drawDashedLine (in, dash, 2, 2.0f); } else g.drawLine (in, on ? 2.6f : 1.6f);
        };
        wallBar (0, { tl.x - 2.0f, tl.y, 4.0f, br.y - tl.y });
        wallBar (1, { br.x - 2.0f, tl.y, 4.0f, br.y - tl.y });
        wallBar (2, { tl.x, tl.y - 2.0f, br.x - tl.x, 4.0f });
        wallBar (3, { tl.x, br.y - 2.0f, br.x - tl.x, 4.0f });
    }

    // floor / ceiling chips (the plan is a top view, so these two live under it)
    {
        const char* nm[2] = { "FLOOR", "CEILING" };
        for (int w = 4; w <= 5; ++w)
        {
            const auto r = chipRect (w);
            const bool on = w == fw;
            sk::matart::fill (g, r, matOf (w), on ? 0.85f : 0.55f, 0.5f);
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            grimoire::fillBox (g, r, 4.0f);
            g.setColour (masonrySurfaceColour (w).withAlpha (on ? 1.0f : 0.7f));
            grimoire::drawBox (g, r.reduced (0.5f), 4.0f, on ? 1.6f : 1.0f);
            g.setColour (juce::Colours::white.withAlpha (on ? 1.0f : 0.9f));
            g.setFont (fab::caps (8.0f));
            g.drawFittedText (nm[w - 4], r.toNearestInt(), juce::Justification::centred, 1, 0.7f);
        }
        g.setColour (fab::dim);
        g.setFont (fab::sans (9.0f));
        g.drawText ("H " + juce::String (proc.raw (mp::RoomH) * proc.raw (mp::Size), 1) + " m",
                    juce::Rectangle<float> (152.0f, chipRect (4).getY(), 70.0f, 14.0f), juce::Justification::centredLeft, false);
    }

    // handles: Line ends A and B, or the source centre
    auto ring = [&] (juce::Point<float> p, const char* txt)
    {
        g.setColour (acc);
        g.drawEllipse (p.x - 7.0f, p.y - 7.0f, 14.0f, 14.0f, 1.5f);
        if (*txt)
        {
            g.setFont (fab::caps (8.0f));
            g.drawText (txt, juce::Rectangle<float> (p.x - 7.0f, p.y - 7.0f, 14.0f, 14.0f), juce::Justification::centred, false);
        }
    };
    if (mm == masonry::MoveLine)
    {
        const auto a = distMap (proc.raw (mp::LineAx) * S, proc.raw (mp::LineAy) * S);
        const auto bb = distMap (proc.raw (mp::LineBx) * S, proc.raw (mp::LineBy) * S);
        ring (toPx (t, a.x, a.y), "A");
        ring (toPx (t, bb.x, bb.y), "B");
    }
    else if (mm != masonry::MovePath && mm != masonry::MoveStill)
    {
        const auto c = distMap (proc.raw (mp::SrcX) * S, proc.raw (mp::SrcY) * S);
        ring (toPx (t, c.x, c.y), "");
    }

    // listener
    {
        const auto l = toPx (t, view.lisX, view.lisY);
        g.setColour (fab::listenerFill);
        g.fillEllipse (l.x - 8.0f, l.y - 8.0f, 16.0f, 16.0f);
        g.setColour (fab::listenerLine);
        g.drawEllipse (l.x - 8.0f, l.y - 8.0f, 16.0f, 16.0f, 1.0f);
        juce::Path nose;
        nose.addTriangle (l.x, l.y - 14.0f, l.x - 4.0f, l.y - 9.0f, l.x + 4.0f, l.y - 9.0f);
        g.setColour (fab::text);
        g.fillPath (nose);
    }
    // live source
    {
        const auto s = toPx (t, view.srcX, view.srcY);
        g.setColour (fab::amber.withAlpha (0.25f));
        g.fillEllipse (s.x - 10.0f, s.y - 10.0f, 20.0f, 20.0f);
        g.setColour (fab::amber);
        g.fillEllipse (s.x - 5.0f, s.y - 5.0f, 10.0f, 10.0f);
    }

    {
        const bool busy = fw >= 0 || wallDrag >= 0;
        g.setFont (fab::sans (9.0f));
        g.setColour (busy ? fab::text : fab::dim);
        const juce::String l1 = fw >= 0 ? juce::String (surfaceNames[fw]) + (materialOf ? ": " + materialOf (fw) : juce::String())
                                        : "drag the listener, the source" + juce::String (mm == masonry::MoveLine ? " ends A and B" : " dot");
        g.drawText (l1, juce::Rectangle<float> (12.0f, b.getBottom() - 30.0f, b.getWidth() - 24.0f, 12.0f), juce::Justification::centred, false);
        g.setColour (busy ? acc : fab::dim);
        g.drawText (busy ? dimsText() : juce::String ("or a wall (click it for its material)"),
                    juce::Rectangle<float> (12.0f, b.getBottom() - 18.0f, b.getWidth() - 24.0f, 12.0f), juce::Justification::centred, false);
    }
}

juce::String PlanView::dimsText() const
{
    const float S = proc.raw (mp::Size);
    return juce::String (proc.raw (mp::RoomW) * S, 1) + " x " + juce::String (proc.raw (mp::RoomD) * S, 1) + " x "
         + juce::String (proc.raw (mp::RoomH) * S, 1) + " m  (W x D x H)";
}

// Which surface is under p: a plan wall (0..3), or the Floor (4) / Ceiling (5) chip. Not in Slapback mode.
int PlanView::hitWall (juce::Point<float> p) const
{
    if (slapMode()) return -1;
    for (int w = 4; w <= 5; ++w)
        if (chipRect (w).expanded (1.0f).contains (p)) return w;
    const auto t = xf();
    const auto tl = toPx (t, 0.0f, 0.0f), br = toPx (t, view.roomW, view.roomD);
    constexpr float tol = 6.0f;
    int best = -1;
    float bd = tol + 0.01f;
    auto test = [&] (int w, float d, float along, float lo, float hi)
    {
        if (along < lo - tol || along > hi + tol) return;
        d = std::abs (d);
        if (d < bd) { bd = d; best = w; }
    };
    test (0, p.x - tl.x, p.y, tl.y, br.y);
    test (1, p.x - br.x, p.y, tl.y, br.y);
    test (2, p.y - tl.y, p.x, tl.x, br.x);
    test (3, p.y - br.y, p.x, tl.x, br.x);
    return best;
}

void PlanView::setFocusHover (int w)
{
    if (focus != nullptr && focus->hover != w) { focus->hover = w; repaint(); }
}

int PlanView::hitRoom (juce::Point<float> p) const
{
    const auto t = xf();
    const int mm = (int) std::lround (proc.raw (mp::Move));
    const float S = proc.raw (mp::Size);
    if (p.getDistanceFrom (toPx (t, view.lisX, view.lisY)) < 11.0f) return 0;
    if (mm == masonry::MoveLine)
    {
        const auto a = distMap (proc.raw (mp::LineAx) * S, proc.raw (mp::LineAy) * S);
        const auto b = distMap (proc.raw (mp::LineBx) * S, proc.raw (mp::LineBy) * S);
        if (p.getDistanceFrom (toPx (t, a.x, a.y)) < 11.0f) return 1;
        if (p.getDistanceFrom (toPx (t, b.x, b.y)) < 11.0f) return 2;
    }
    else if (mm != masonry::MovePath)
    {
        juce::Point<float> c = mm == masonry::MoveStill ? juce::Point<float> (view.srcX, view.srcY)
                                                         : distMap (proc.raw (mp::SrcX) * S, proc.raw (mp::SrcY) * S);
        if (p.getDistanceFrom (toPx (t, c.x, c.y)) < 11.0f) return 3;
    }
    return -1;
}

int PlanView::hitSlap (juce::Point<float> p) const
{
    const auto a = area();
    if (p.x < a.getX() - 4.0f || p.x > a.getRight() + 4.0f) return -1;
    const float d1 = view.slapMs * 0.001f * masonry::kSpeedOfSound * 0.5f;
    if (proc.raw (mp::SlapSync) < 0.5f && std::abs (p.y - slapY (d1)) < 7.0f) return 1;
    if (proc.raw (mp::Slap2On) > 0.5f && std::abs (p.y - slapY (proc.raw (mp::Slap2Dist))) < 7.0f) return 2;
    return -1;
}

void PlanView::mouseMove (const juce::MouseEvent& e)
{
    if (slapMode())
        setMouseCursor (hitSlap (e.position) > 0 ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
    else if (hitRoom (e.position) >= 0)
    {
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        setFocusHover (-1);
    }
    else
    {
        const int w = hitWall (e.position);
        setMouseCursor (w < 0 ? juce::MouseCursor::NormalCursor
                        : w == 0 || w == 1 ? juce::MouseCursor::LeftRightResizeCursor
                        : w == 2 || w == 3 ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::PointingHandCursor);
        setFocusHover (w);
    }
}

void PlanView::mouseExit (const juce::MouseEvent&)
{
    if (wallDrag < 0) setFocusHover (-1);
}

void PlanView::beginGesture (std::initializer_list<int> idx)
{
    touched.clear();
    for (int i : idx)
        if (auto* p = proc.param (i)) { p->beginChangeGesture(); touched.push_back (p); }
}

void PlanView::endGestures()
{
    for (auto* p : touched) p->endChangeGesture();
    touched.clear();
}

void PlanView::setParam (int idx, float v) { setP (proc, idx, v); }

void PlanView::mouseDown (const juce::MouseEvent& e)
{
    if (slapMode())
    {
        drag = hitSlap (e.position);
        if (drag == 1) beginGesture ({ mp::SlapDist });
        else if (drag == 2) beginGesture ({ mp::Slap2Dist });
        return;
    }
    drag = hitRoom (e.position);
    if (drag == 0) beginGesture ({ mp::LisX, mp::LisY });
    else if (drag == 1) beginGesture ({ mp::LineAx, mp::LineAy });
    else if (drag == 2) beginGesture ({ mp::LineBx, mp::LineBy });
    else if (drag == 3) beginGesture ({ mp::SrcX, mp::SrcY });
    if (drag >= 0) return;

    const int w = hitWall (e.position);
    if (focus != nullptr) focus->selected = w;   // a click on nothing deselects
    if (w < 0) { repaint(); return; }
    if (e.mods.isPopupMenu())                     // right-click: the material menu straight away
    {
        if (onWallMenu) onWallMenu (w, juce::Rectangle<int> (localPointToGlobal (e.position.toInt()), localPointToGlobal (e.position.toInt())).expanded (1));
        repaint();
        return;
    }
    wallDrag = w; wallMoved = false; downPos = e.position; dragScale = xf().s;
    for (int k = 0; k < mp::Count; ++k) startVal[k] = proc.raw (k);
    setFocusHover (w);
    repaint();
}

// Wall drag: the wall follows the pointer by changing the room-size parameter of its axis (W / E: Width, N / S: Depth,
// Ceiling / Floor chips: Height, 0.08 m per pixel), within the parameter's own range. Metres per pixel use the scale
// frozen at mouse-down (the plan re-fits as the room changes) divided by Size. The West, North and Floor walls sit at 0
// in the engine, so dragging them also shifts the listener, source and Line ends along that axis (the room "grows
// round them"); every position is clamped inside the new room and always computed from its value at mouse-down, so
// dragging back restores it.
void PlanView::applyWallDrag (const juce::MouseEvent& e)
{
    const int a = wallDrag / 2;
    const bool high = (wallDrag % 2) == 1;
    const float S = std::max (0.25f, startVal[mp::Size]);
    float grow;   // parameter metres
    if (a == 0)      grow = (e.position.x - downPos.x) * (high ? 1.0f : -1.0f) / std::max (1.0f, dragScale) / S;
    else if (a == 1) grow = (e.position.y - downPos.y) * (high ? 1.0f : -1.0f) / std::max (1.0f, dragScale) / S;
    else             grow = (e.position.y - downPos.y) * (high ? -0.08f : 0.08f);

    const int dimI = mp::RoomW + a;
    const auto rg = proc.param (dimI)->getNormalisableRange();
    const float dim0 = startVal[dimI];
    const float newDim = juce::jlimit (rg.start, rg.end, dim0 + grow);
    const float shift = high ? 0.0f : newDim - dim0;
    setParam (dimI, newDim);
    std::vector<int> pos;
    if (a == 0) pos = { mp::SrcX, mp::LisX, mp::LineAx, mp::LineBx };
    else if (a == 1) pos = { mp::SrcY, mp::LisY, mp::LineAy, mp::LineBy };
    else pos = { mp::SrcZ, mp::LisZ };
    for (int i : pos) setParam (i, juce::jlimit (0.0f, newDim, startVal[i] + shift));
}

// Plan drag mapping (pixels -> scene metres -> parameter metres):
//   scene = (pixel - origin) / pixelsPerMetre; parameter = scene / Size, clamped inside the room.
//   Listener: parameter = scene / Size.
//   Source / Line A / Line B: the engine moves the point to listener + (point - listener) * Distance, so
//   the dragged position is mapped back with scene = listener + (target - listener) / Distance.
void PlanView::mouseDrag (const juce::MouseEvent& e)
{
    if (wallDrag >= 0)
    {
        if (! wallMoved)
        {
            if (e.position.getDistanceFrom (downPos) < 3.0f) return;   // still a click
            wallMoved = true;
            const int a = wallDrag / 2;
            if (a == 0) beginGesture ({ mp::RoomW, mp::SrcX, mp::LisX, mp::LineAx, mp::LineBx });
            else if (a == 1) beginGesture ({ mp::RoomD, mp::SrcY, mp::LisY, mp::LineAy, mp::LineBy });
            else beginGesture ({ mp::RoomH, mp::SrcZ, mp::LisZ });
        }
        applyWallDrag (e);
        repaint();
        return;
    }
    if (drag < 0) return;
    if (slapMode())
    {
        setParam (drag == 1 ? mp::SlapDist : mp::Slap2Dist, slapDistAt (e.position.y));
        return;
    }
    const auto t = xf();
    const float S = proc.raw (mp::Size), D = std::max (0.25f, proc.raw (mp::Dist));
    float sx = (e.position.x - t.ox) / t.s, sy = (e.position.y - t.oy) / t.s;   // scene metres
    sx = juce::jlimit (0.0f, view.roomW, sx); sy = juce::jlimit (0.0f, view.roomD, sy);
    const float roomWp = proc.raw (mp::RoomW), roomDp = proc.raw (mp::RoomD);
    if (drag == 0)
    {
        setParam (mp::LisX, juce::jlimit (0.0f, roomWp, sx / S));
        setParam (mp::LisY, juce::jlimit (0.0f, roomDp, sy / S));
        return;
    }
    const float px = (view.lisX + (sx - view.lisX) / D) / S, py = (view.lisY + (sy - view.lisY) / D) / S;
    const float cx = juce::jlimit (0.0f, roomWp, px), cy = juce::jlimit (0.0f, roomDp, py);
    if (drag == 1) { setParam (mp::LineAx, cx); setParam (mp::LineAy, cy); }
    else if (drag == 2) { setParam (mp::LineBx, cx); setParam (mp::LineBy, cy); }
    else if (drag == 3) { setParam (mp::SrcX, cx); setParam (mp::SrcY, cy); }
}

void PlanView::mouseUp (const juce::MouseEvent& e)
{
    if (wallDrag >= 0)
    {
        const int w = wallDrag;
        const bool moved = wallMoved;
        wallDrag = -1; wallMoved = false;
        endGestures();
        if (! moved && onWallMenu)   // a plain click: select the wall and open its material menu right there
        {
            const auto g = localPointToGlobal (e.position.toInt());
            onWallMenu (w, juce::Rectangle<int> (g.x, g.y, 1, 1).expanded (1));
        }
        repaint();
        return;
    }
    endGestures();
    drag = -1;
}

//==============================================================================
// Editor
//==============================================================================
MasonryAudioProcessorEditor::MasonryAudioProcessorEditor (MasonryAudioProcessor& p)
    : proc (p),
      echo (p, view), plan (p, view),
      kSize    ("SIZE",      " x",  2, fab::blue),
      kDist    ("DISTANCE",  " x",  2, fab::blue),
      kPre     ("PRE-DELAY", " ms", 1, fab::teal),
      kFade    ("FADE-OUT",  " ms", 0, fab::teal),
      kReflect ("REFLECT",   " %",  0, fab::teal),
      kExag    ("EXAGGERATE", "",   2, fab::teal),
      kBright  ("BRIGHTNESS", "",   0, fab::teal),
      kGiant   ("GIANT",     " x",  2, fab::teal),
      kDiffuse ("DIFFUSE",   "",    2, fab::violet),
      kSeed    ("SEED",      "",    0, fab::violet),
      kMix     ("MIX",       " %",  0, fab::amber),
      kOut     ("OUTPUT",    " dB", 1, fab::amber),
      kSDist   ("DISTANCE",  " m",  1, fab::blue),
      kSLevel  ("LEVEL",     " dB", 1, fab::blue),
      kSRep    ("REPEATS",   "",    1, fab::blue),
      kSTone   ("TONE",      " Hz", 0, fab::teal),
      kSWidth  ("WIDTH",     "",    2, fab::teal),
      modeSwitch (p.apvts, "mode", "ROOM", "SLAPBACK"),
      moveSwitch (p.apvts, "moveMode", { "STILL", "LINE", "ORBIT", "FIG-8", "PATH" }),
      sLoop    ("LOOP", fab::teal),
      sDoppler ("DOPPLER", fab::teal),
      sSync    ("SYNC TO TEMPO", fab::blue),
      sSlap2   ("2ND WALL", fab::teal),
      sPreview ("HEADPHONE PREVIEW", fab::teal),
      mSpeed   ("SPEED", " m/s", 1, fab::blue),
      mRadius  ("RADIUS", " m",  1, fab::blue),
      mS2Dist  ("WALL 2 DISTANCE", " m", 1, fab::teal),
      mS2Level ("WALL 2 LEVEL", " dB", 1, fab::teal),
      mBass    ("BASS MODES", " %", 0, fab::violet),
      mChar   ("CHARACTER", " %", 0, fab::violet),
      noteButton (p.apvts, "slapNote", [] { juce::StringArray s; for (int i = 0; i < masonry::Engine::numSlapNotes(); ++i) s.add (masonry::Engine::slapNoteName (i)); return s; }(), "ECHO NOTE", -1),
      undo (*this, p.editorState, p.undoParams())
{
    {
        juce::StringArray matNames;
        for (int i = 0; i < masonry::Engine::numMaterials(); ++i) matNames.add (masonry::Engine::materialName (i));
        const char* ids[6]  = { "matW", "matE", "matN", "matS", "matFloor", "matCeil" };
        const char* caps[6] = { "WEST", "EAST", "NORTH", "SOUTH", "FLOOR", "CEILING" };
        for (int i = 0; i < 6; ++i)
        {
            mats[i] = std::make_unique<ChoiceButton> (p.apvts, ids[i], matNames, caps[i], i);
            mats[i]->setTooltip (p.paramHelp (ids[i]));
            mats[i]->focus = &wallFocus;
            addAndMakeVisible (*mats[i]);
        }
    }
    echo.focus = plan.focus = &wallFocus;
    echo.materialOf = plan.materialOf = [this] (int w) { return mats[(size_t) juce::jlimit (0, 5, w)]->materialName(); };
    plan.onWallMenu = [this] (int w, juce::Rectangle<int> screenArea)
    {
        wallFocus.selected = w;
        mats[(size_t) w]->showMenu (&screenArea);
    };

    undoButton.onClick = [this] { undo.step (true); };
    redoButton.onClick = [this] { undo.step (false); };
    undoButton.setTooltip ("Undo (Ctrl/Cmd + Z)");
    redoButton.setTooltip ("Redo (Ctrl/Cmd + Shift + Z)");
    undo.ignore (&undoButton); undo.ignore (&redoButton);
    addAndMakeVisible (undoButton);
    addAndMakeVisible (redoButton);
    licenseButton.onClick = [this]
    {
        sk::lic::showDialog (*this, "Masonry", [this] (const juce::String& k) { return proc.gate.activateKey (k); },
                             [this] { licenseButton.setVisible (false); });
    };
    licenseButton.setTooltip ("This copy isn't activated: every 50 seconds the sound goes silent for 5 seconds. Click to enter your key.");
    proc.gate.recheck();
    licenseButton.setVisible (! proc.gate.isOk());
    licenseButton.setLookAndFeel (&fab::lnf());
    addChildComponent (licenseButton);
    addChildComponent (storeLink);
    setWantsKeyboardFocus (true);
    fab::applyStyle();
    addAndMakeVisible (styleSwitch);
    addAndMakeVisible (presetBar);
    helpButton.accent = [] { return fab::blue; };
    helpButton.ink    = [] { return fab::text; };
    helpButton.edge   = [] { return fab::border; };
    helpButton.fill   = [] { return fab::bar; };
    addAndMakeVisible (helpButton);
    for (int i = 0; i < MasonryAudioProcessor::presetCount(); ++i)
        presetBar.names.add (MasonryAudioProcessor::presetName (i));
    presetBar.onSelect = [this] (int i) { proc.applyPreset (i); presetBar.setState (i, false); };
    presetBar.addExtraItems = [this] (juce::PopupMenu& m) { sk::extra::addUserPresetItems (m, proc.userPresets, proc.editorState.userPreset, 1000); };
    presetBar.onExtra = [this] (int r)
    {
        sk::extra::handleMenu (r, 1000, *this, proc.userPresets, proc.presetParams(), proc.editorState.userPreset,
                               [this] { presetBar.overrideName = proc.editorState.userPreset; presetBar.repaint(); });
    };
    presetBar.overrideName = proc.editorState.userPreset;
    presetBar.setState (proc.getPresetIndex(), proc.presetIsEdited());
    presetBar.setTooltip ("Click for the list (and your own presets); the arrows step through.");
    for (auto* s : { &sLoop, &sDoppler, &sSync, &sSlap2, &sPreview })
        s->setPill (72.0f, 26.0f, 10.5f);   // 32 px high controls (docs/design-system)
    setSize (kW, kH);

    addAndMakeVisible (echo);
    addAndMakeVisible (plan);
    echo.setTooltip ("Every reflection as a stem: delay across, level up. Hover for details. Drag a wall's stem sideways to move that wall (Room), or the first echo to change the wall distance (Slapback).");
    plan.setTooltip ("Top-down plan of the room, north up. Walls are coloured like their stems. Drag the listener and the source. Hover a wall to light it up (and its tile and stems); click it, or right-click, for its material; drag it to resize the room.");

    for (auto* k : { &kSize, &kDist, &kPre, &kFade, &kReflect, &kExag, &kBright, &kGiant, &kDiffuse, &kSeed, &kMix, &kOut, &kSDist, &kSLevel, &kSRep, &kSTone, &kSWidth })
        addChildComponent (*k);
    for (auto* c : std::initializer_list<juce::Component*> { &modeSwitch, &moveSwitch, &sLoop, &sDoppler, &sSync, &sSlap2, &sPreview,
                                                            &mSpeed, &mRadius, &mS2Dist, &mS2Level, &mBass, &mChar, &noteButton, &optionsButton })
        addChildComponent (*c);
    sPreview.setVisible (true);
    modeSwitch.setVisible (true);
    modeSwitch.setFitNames (false);   // (SLAPBACK nearly touched its pill)
    optionsButton.onClick = [this] { showOptions(); };
    optionsButton.setTooltip ("Extra settings: centre speaker, stereo sources, what a stereo track gets, all channels, number of bounces, LFE send.");

    for (auto* b : { &linkButton, &allWallsButton })
        addChildComponent (*b);
    allWallsButton.onClick = [this] { pickAllWalls(); };
    allWallsButton.setTooltip ("Sets all six surfaces (four walls, floor and ceiling) to one material in one go. You can still change any of them after.");
    linkButton.onClick = [this]
    {
        if (auto* l = proc.roomLink())
        {
            auto m = l->menu();
            m.setLookAndFeel (&fab::lnf());
            const juce::Component::SafePointer<MasonryAudioProcessorEditor> safe (this);   // made outside the capture: MSVC takes "this" in a nested lambda's capture for the outer lambda
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&linkButton),
                             [safe] (int r)
                             {
                                 if (safe == nullptr || r <= 0) return;
                                 if (auto* side = safe->proc.roomLink()) side->pick (r);
                             });
        }
    };
    linkButton.setTooltip ("The room (size, walls, positions, distance, seed) is shared live with every Masonry, Hollow and Atlas in the same linked room on this computer: change it in one and the others follow. Click for the menu: unlink this one, put it in another room (up to eight, for different places in one project), or keep its own source and listener positions.");

    auto& s = proc.apvts;
    auto sl = [&] (const char* id, juce::Slider& c) { sliderAtts.push_back (std::make_unique<SliderAtt> (s, id, c)); };
    auto bt = [&] (const char* id, juce::Button& c) { buttonAtts.push_back (std::make_unique<ButtonAtt> (s, id, c)); };
    sl ("sizeScale", kSize); sl ("distScale", kDist); sl ("preDelayMs", kPre); sl ("fadeOutMs", kFade); sl ("reflectPct", kReflect); sl ("exaggerate", kExag); sl ("brightness", kBright); sl ("giant", kGiant);
    sl ("diffuse", kDiffuse); sl ("seed", kSeed); sl ("mix", kMix); sl ("trimDb", kOut);
    sl ("slapDistM", kSDist); sl ("slapLevelDb", kSLevel); sl ("slapRepeats", kSRep); sl ("slapToneHz", kSTone); sl ("slapWidth", kSWidth);
    sl ("moveSpeed", mSpeed); sl ("orbitRadius", mRadius); sl ("slap2DistM", mS2Dist); sl ("slap2LevelDb", mS2Level); sl ("bassModes", mBass); sl ("character", mChar);
    bt ("moveLoop", sLoop); bt ("doppler", sDoppler); bt ("slapSync", sSync); bt ("slap2On", sSlap2); bt ("preview", sPreview);

    const std::pair<juce::Component*, const char*> helps[] = {
        { &kSize, "sizeScale" }, { &kDist, "distScale" }, { &kPre, "preDelayMs" }, { &kFade, "fadeOutMs" }, { &kReflect, "reflectPct" }, { &kExag, "exaggerate" }, { &kBright, "brightness" }, { &kGiant, "giant" },
        { &kDiffuse, "diffuse" }, { &kSeed, "seed" }, { &kMix, "mix" }, { &kOut, "trimDb" },
        { &kSDist, "slapDistM" }, { &kSLevel, "slapLevelDb" }, { &kSRep, "slapRepeats" }, { &kSTone, "slapToneHz" }, { &kSWidth, "slapWidth" },
        { &modeSwitch, "mode" }, { &moveSwitch, "moveMode" }, { &sLoop, "moveLoop" }, { &sDoppler, "doppler" }, { &sSync, "slapSync" },
        { &sSlap2, "slap2On" }, { &sPreview, "preview" }, { &mSpeed, "moveSpeed" }, { &mRadius, "orbitRadius" },
        { &mS2Dist, "slap2DistM" }, { &mS2Level, "slap2LevelDb" }, { &mBass, "bassModes" }, { &mChar, "character" }, { &noteButton, "slapNote" } };
    for (auto& h : helps)
        if (auto* tc = dynamic_cast<juce::SettableTooltipClient*> (h.first)) tc->setTooltip (proc.paramHelp (h.second));

    // Double-click a knob to return it to its default
    const masonry::Params d;
    kSize.setDoubleClickReturnValue (true, 1.0);   kDist.setDoubleClickReturnValue (true, 1.0);
    kPre.setDoubleClickReturnValue (true, 0.0);    kFade.setDoubleClickReturnValue (true, d.fadeOutMs);
    kReflect.setDoubleClickReturnValue (true, 100.0); kDiffuse.setDoubleClickReturnValue (true, d.diffuse);
    kExag.setDoubleClickReturnValue (true, d.exaggerate); kBright.setDoubleClickReturnValue (true, d.brightness); kGiant.setDoubleClickReturnValue (true, d.giant);
    kSeed.setDoubleClickReturnValue (true, 1.0);   kMix.setDoubleClickReturnValue (true, 50.0);
    kOut.setDoubleClickReturnValue (true, 0.0);
    kSDist.setDoubleClickReturnValue (true, d.slapDistM); kSLevel.setDoubleClickReturnValue (true, d.slapLevelDb);
    kSRep.setDoubleClickReturnValue (true, d.slapRepeats); kSTone.setDoubleClickReturnValue (true, d.slapToneHz);
    kSWidth.setDoubleClickReturnValue (true, d.slapWidth);
    mSpeed.setDoubleClickReturnValue (true, d.moveSpeed); mRadius.setDoubleClickReturnValue (true, d.orbitRadius);
    mS2Dist.setDoubleClickReturnValue (true, d.slap2DistM); mS2Level.setDoubleClickReturnValue (true, d.slap2LevelDb);
    mBass.setDoubleClickReturnValue (true, 0.0); mChar.setDoubleClickReturnValue (true, 100.0);

    shownSlap = proc.raw (mp::Mode) > 0.5f;
    proc.getView (view);
    applyModeLayout();
    sk::motion::finishEditor (*this, ambient, "Masonry");   // ambient layer + shift = fine on every slider
    startTimerHz (30);
}

MasonryAudioProcessorEditor::~MasonryAudioProcessorEditor() { stopTimer(); }

void MasonryAudioProcessorEditor::setParamGesture (int idx, float v)
{
    if (auto* p = proc.param (idx))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (v));
        p->endChangeGesture();
    }
}

void MasonryAudioProcessorEditor::showOptions()
{
    juce::PopupMenu m;
    m.addItem (1, "Centre speaker", true, proc.raw (mp::UseCentre) > 0.5f);
    m.addItem (2, "Stereo sources (L and R one metre apart)", true, proc.raw (mp::Stereo) > 0.5f);
    m.addItem (3, "Physical surfaces (shared absorption table)", true, proc.raw (mp::Physical) > 0.5f);
    m.addItem (4, "Hear all channels (centre and surrounds make reflections too)", true, proc.raw (mp::FeedAll) > 0.5f);
    m.addSeparator();
    m.addSectionHeader ("ON A STEREO TRACK");
    const char* const wet[3] = { "Headphones, dry too (as before 1.23)", "Headphones (the dry sound stays as it is)", "Speakers (the dry sound stays as it is)" };
    for (int i : { 1, 2, 0 }) m.addItem (40 + i, wet[i], true, (int) std::lround (proc.raw (mp::StereoWet)) == i);
    m.addSeparator();
    m.addSectionHeader ("ROOM LEVEL");
    m.addItem (31, "Normal", true, proc.raw (mp::Level) > 0.5f);
    m.addItem (30, "As before 1.28 (10 dB louder, for older projects)", true, proc.raw (mp::Level) < 0.5f);
    m.addSeparator();
    m.addSectionHeader ("BOUNCES");
    for (int i = 1; i <= 4; ++i) m.addItem (10 + i, "Up to " + juce::String (i), true, (int) std::lround (proc.raw (mp::MaxOrder)) == i);
    m.addSeparator();
    m.addSectionHeader ("LFE SEND");
    const float lfe[4] = { 0.0f, 0.25f, 0.5f, 1.0f };
    for (int i = 0; i < 4; ++i) m.addItem (20 + i, juce::String ((int) (lfe[i] * 100)) + " %", true, std::abs (proc.raw (mp::LfeSend) - lfe[i]) < 0.01f);
    m.setLookAndFeel (&fab::lnf());   // the menu takes the window's look (a menu has none of its own)
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&optionsButton),
                     [safe = juce::Component::SafePointer<MasonryAudioProcessorEditor> (this), lfe] (int r)
                     {
                         if (safe == nullptr || r <= 0) return;
                         auto& e = *safe;
                         if (r == 1) e.setParamGesture (mp::UseCentre, e.proc.raw (mp::UseCentre) > 0.5f ? 0.0f : 1.0f);
                         else if (r == 2) e.setParamGesture (mp::Stereo, e.proc.raw (mp::Stereo) > 0.5f ? 0.0f : 1.0f);
                         else if (r == 3) e.setParamGesture (mp::Physical, e.proc.raw (mp::Physical) > 0.5f ? 0.0f : 1.0f);
                         else if (r == 4) e.setParamGesture (mp::FeedAll, e.proc.raw (mp::FeedAll) > 0.5f ? 0.0f : 1.0f);
                         else if (r == 30 || r == 31) e.setParamGesture (mp::Level, (float) (r - 30));
                         else if (r >= 40 && r <= 42) e.setParamGesture (mp::StereoWet, (float) (r - 40));
                         else if (r >= 11 && r <= 14) e.setParamGesture (mp::MaxOrder, (float) (r - 10));
                         else if (r >= 20 && r <= 23) e.setParamGesture (mp::LfeSend, lfe[r - 20]);
                     });
}

//==============================================================================
// Room link
void MasonryAudioProcessorEditor::setStatus (const juce::String& text, bool ok)
{
    statusText = text;
    statusOk = ok;
    statusUntil = juce::Time::getMillisecondCounter() + 5000u;
    repaint (panelA.toNearestInt());
}

void MasonryAudioProcessorEditor::timerCallback()
{
    proc.getView (view);
    presetBar.setState (proc.getPresetIndex(), proc.presetIsEdited());
    if (presetBar.overrideName != proc.editorState.userPreset) { presetBar.overrideName = proc.editorState.userPreset; presetBar.repaint(); }
    undo.tick();
    if (auto* l = proc.roomLink()) { const juce::String t = "ROOM LINK: " + l->label(); if (linkButton.getButtonText() != t) linkButton.setButtonText (t); }
    const bool slap = proc.raw (mp::Mode) > 0.5f;
    if (slap != shownSlap) { shownSlap = slap; applyModeLayout(); }
    undoButton.setEnabled (undo.canUndo());
    redoButton.setEnabled (undo.canRedo());
    const bool stereoOut = proc.outputChannels() == 2;
    sPreview.setEnabled (! stereoOut);
    sPreview.setAlpha (stereoOut ? 0.5f : 1.0f);

    // controls that do not apply are dimmed to 42 % and say why in the value slot (docs/design-system)
    const int mm = (int) std::lround (proc.raw (mp::Move));
    const juce::String still = mm == 0 ? "SOURCE is Still" : juce::String();
    mSpeed.setReason (still, mm == 0);
    sLoop.setReason (still, mm == 0);
    sDoppler.setReason (still, mm == 0);
    const bool turns = mm == masonry::MoveOrbit || mm == masonry::MoveFigure8;
    mRadius.setReason (turns ? juce::String() : "Orbit or Fig-8 only", ! turns);
    const bool sync = proc.raw (mp::SlapSync) > 0.5f;
    kSDist.setAlpha (sync ? 0.42f : 1.0f);
    noteButton.setEnabled (sync);
    noteButton.setAlpha (sync ? 1.0f : 0.42f);
    const bool two = proc.raw (mp::Slap2On) > 0.5f;
    const juce::String noTwo = two ? juce::String() : "SECOND WALL is Off";
    mS2Dist.setReason (noTwo, ! two);
    mS2Level.setReason (noTwo, ! two);

    if (statusText.isNotEmpty() && juce::Time::getMillisecondCounter() > statusUntil)
    {
        statusText.clear();
        repaint (panelA.toNearestInt());
    }

    const int focusKey = wallFocus.hover * 8 + wallFocus.selected;
    if (focusKey != lastFocusKey)
    {
        lastFocusKey = focusKey;
        for (auto& m : mats) m->repaint();
    }
    // repaint only what changed: the echogram and the plan depend on the parameters and the model (the View); the readout panel
    // also draws the output meters, so it follows them too (it is small).
    std::array<float, mp::Count> now {};
    for (int i = 0; i < mp::Count; ++i) now[(size_t) i] = proc.raw (i);
    masonry::View key = view;
    std::fill (std::begin (key.outPeakDb), std::end (key.outPeakDb), 0.0f);
    const bool changed = ! haveShown || now != shownParams || std::memcmp (&key, &shownKey, sizeof key) != 0;
    const bool peaksChanged = ! haveShown || std::memcmp (view.outPeakDb, shownPeaks, sizeof shownPeaks) != 0;
    haveShown = true;
    shownParams = now; shownKey = key; std::memcpy (shownPeaks, view.outPeakDb, sizeof shownPeaks);
    if (changed)
    {
        echo.repaint();
        plan.repaint();
    }
    if (changed || peaksChanged) repaint (panelC.toNearestInt());
}

void MasonryAudioProcessorEditor::styleChanged()
{
    fab::applyStyle();
    repaint();
    for (auto* c : getChildren())
        c->repaint();
}

void MasonryAudioProcessorEditor::applyModeLayout()
{
    for (auto* k : { &kSize, &kDist, &kFade, &kReflect, &kExag, &kBright, &kGiant, &kDiffuse, &kSeed })
        k->setVisible (! shownSlap);
    for (auto* k : { &kSDist, &kSLevel, &kSRep, &kSTone, &kSWidth })
        k->setVisible (shownSlap);
    for (auto& m : mats) m->setVisible (! shownSlap);
    for (auto* b : { &linkButton, &allWallsButton }) b->setVisible (! shownSlap);
    mChar.setVisible (! shownSlap);
    for (auto* c : std::initializer_list<juce::Component*> { &moveSwitch, &sLoop, &sDoppler, &mSpeed, &mRadius, &mBass })
        c->setVisible (! shownSlap);
    for (auto* c : std::initializer_list<juce::Component*> { &sSync, &sSlap2, &mS2Dist, &mS2Level, &noteButton })
        c->setVisible (shownSlap);
    kPre.setVisible (true); kMix.setVisible (true); kOut.setVisible (true);
    optionsButton.setVisible (true);
    resized();
    repaint();
}

void MasonryAudioProcessorEditor::pickAllWalls()
{
    juce::PopupMenu m;
    for (int i = 0; i < masonry::Engine::numMaterials(); ++i) m.addItem (i + 1, masonry::Engine::materialName (i));
    m.setLookAndFeel (&fab::lnf());   // the menu takes the window's look (a menu has none of its own)
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&allWallsButton),
                     [safe = juce::Component::SafePointer<MasonryAudioProcessorEditor> (this)] (int r)
                     {
                         if (safe == nullptr || r <= 0) return;
                         for (const char* id : { "matW", "matE", "matN", "matS", "matFloor", "matCeil" })
                             if (auto* prm = safe->proc.apvts.getParameter (id))
                             {
                                 prm->beginChangeGesture();
                                 prm->setValueNotifyingHost (prm->convertTo0to1 ((float) (r - 1)));
                                 prm->endChangeGesture();
                             }
                     });
}

void MasonryAudioProcessorEditor::resized()
{
    ambient.setBounds (getLocalBounds());
    const int y = (int) stripRect.getY() + 40, h = 120;
    if (shownSlap)
    {
        FabKnob* knobs[8] = { &kSDist, &kSLevel, &kSRep, &kSTone, &kSWidth, &kPre, &kMix, &kOut };
        for (int i = 0; i < 8; ++i) { knobs[i]->setScale (1.0f); knobs[i]->setBounds (kIn + (int) std::round (103.5 * i), y, 103, h); }
    }
    else
    {
        FabKnob* knobs[12] = { &kSize, &kDist, &kPre, &kFade, &kReflect, &kExag, &kBright, &kGiant, &kDiffuse, &kSeed, &kMix, &kOut };
        for (int i = 0; i < 12; ++i) { knobs[i]->labelMinScale = 0.6f; knobs[i]->setScale (0.9f); knobs[i]->setBounds (16 + 69 * i, y, 69, h); }   // (0.9: a knob is 76 px wide, its cell 69: the arcs were cut flat at the left)
   // (1.7: twelve knobs in the strip)
    }

    echo.setBounds (echoRect);
    plan.setBounds (planRect);

    // header
    // (the preset bar is 54 px narrower so the licence button has a place of its own; it used to stand under the mode switch)
    presetBar.setBounds (160, 8, 190, kCtl);
    helpButton.setBounds (356, 8, kCtl, kCtl);
    undoButton.setBounds (394, 8, 36, kCtl);
    redoButton.setBounds (434, 8, 36, kCtl);
    licenseButton.setBounds (478, 8, 96, kCtl);
    modeSwitch.setBounds (582, 8, 150, kCtl);
    styleSwitch.setBounds (kW - kIn - 110, 8, 110, kCtl);

    // panel A / B (Room: surfaces + moving source; Slapback: echo timing + second wall)
    allWallsButton.setBounds ((int) panelA.getX() + 12, (int) panelA.getY() + 22, 246, 28);
    for (int i = 0; i < 6; ++i)
        mats[i]->setBounds ((int) panelA.getX() + 12 + (i % 3) * 83, (int) panelA.getY() + 52 + (i / 3) * 38, 80, 36);
    linkButton.setBounds ((int) panelA.getX() + 12, (int) panelA.getY() + 128, 246, 25);
    mChar.setBounds ((int) panelA.getX() + 12, (int) panelA.getY() + 155, 246, 25);
    sSync.setBounds ((int) panelA.getX() + 12, (int) panelA.getY() + 26, 246, kCtl);
    noteButton.setBounds ((int) panelA.getX() + 12, (int) panelA.getY() + 64, 120, kCtl);

    const int bx = (int) panelB.getX() + 12, by = (int) panelB.getY();
    moveSwitch.setBounds (bx, by + 26, 308, kCtl);
    mSpeed.setBounds (bx, by + 66, 148, kCtl);
    mRadius.setBounds (bx + 160, by + 66, 148, kCtl);
    sLoop.setBounds (bx, by + 106, 148, kCtl);
    sDoppler.setBounds (bx + 160, by + 106, 148, kCtl);
    mBass.setBounds (bx, by + 144, 308, kCtl);
    sSlap2.setBounds (bx, by + 26, 150, kCtl);
    mS2Dist.setBounds (bx, by + 66, 148, kCtl);
    mS2Level.setBounds (bx + 160, by + 66, 148, kCtl);

    optionsButton.setBounds ((int) panelC.getX() + 12, (int) panelC.getY() + 142, 100, kCtl);

    storeLink.setBounds (kIn, kH - kIn - kCtl, 240, kCtl);
    sPreview.setBounds (kW - kIn - 260, kH - kIn - kCtl, 260, kCtl);
}

void MasonryAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (fab::bg);
    grimoire::backdropWash (g, getLocalBounds().toFloat());   // (Slate: the accent deepens toward the foot)

    // ---------- Top bar ----------
    g.setColour (fab::bar);
    g.fillRect (0, 0, kW, kBar);
    g.setColour (fab::border);
    g.fillRect (0, kBar, kW, 1);

    if (grimoire::on())
    {
        grimoire::background (g, getLocalBounds().toFloat());
        g.setColour (fab::bar.withAlpha (0.6f));
        g.fillRect (0, 0, kW, kBar);
        g.setColour (fab::border);
        g.fillRect (0, kBar, kW, 1);
        grimoire::title (g, "Mason", "ry", juce::Rectangle<float> (20.0f, 4.0f, 160.0f, 40.0f), 22.0f);
    }
    else
    {
        juce::AttributedString title;
        title.setJustification (juce::Justification::centredLeft);
        title.append ("MASON", fab::sans (15.0f, true), fab::text);
        title.append ("RY",    fab::sans (15.0f, true), fab::blue);
        title.draw (g, juce::Rectangle<float> (20.0f, 0.0f, 120.0f, 48.0f));
    }

    // ---------- Panels ----------
    auto panel = [&g] (juce::Rectangle<float> r, const char* name)
    {
        g.setColour (fab::strip);
        grimoire::fillBox (g, r, 10.0f);
        g.setColour (fab::border);
        grimoire::drawBox (g, r.reduced (0.5f), 10.0f, 1.0f);
        caption (g, name, { r.getX() + 12.0f, r.getY() + 6.0f, r.getWidth() - 24.0f, 16.0f });
    };
    panel (panelA, shownSlap ? "ECHO TIMING" : "SURFACES");
    panel (panelB, shownSlap ? "SECOND WALL" : "MOVING SOURCE");
    panel (panelC, "READOUT");

    if (! shownSlap && statusText.isNotEmpty())
    {
        g.setColour (statusOk ? fab::teal : fab::amber);
        g.setFont (fab::sans (9.5f, true));
        g.drawFittedText (statusText, juce::Rectangle<float> (panelA.getX() + 100.0f, panelA.getY() + 5.0f, 160.0f, 16.0f).toNearestInt(),
                          juce::Justification::centredRight, 1, 0.8f);
    }

    g.setColour (fab::dim);
    g.setFont (fab::sans (10.0f));
    if (shownSlap)
    {
        g.drawFittedText (proc.raw (mp::SlapSync) > 0.5f ? "tempo " + juce::String (proc.hostBpm(), 1) + " bpm" : "set by the wall distance",
                    juce::Rectangle<float> (panelA.getX() + 144.0f, panelA.getY() + 64.0f, 116.0f, 32.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
        g.drawText ("the second wall adds its own echoes, drawn in gold",
                    juce::Rectangle<float> (panelB.getX() + 12.0f, panelB.getY() + 110.0f, 308.0f, 16.0f), juce::Justification::centredLeft, false);
    }

    // readouts
    {
        g.setColour (fab::text);
        g.setFont (fab::sans (10.0f));
        const float x = panelC.getX() + 12.0f, y = panelC.getY() + 28.0f;
        juce::StringArray lines;
        if (shownSlap)
        {
            const float d1 = view.slapMs * 0.001f * masonry::kSpeedOfSound * 0.5f;
            lines.add ("echo " + msText (view.slapMs));
            lines.add ("wall " + juce::String (d1, 1) + " m");
            lines.add ("echoes " + juce::String (view.numTaps));
            lines.add ("pre-delay " + msText (proc.raw (mp::PreDelay)));
        }
        else
        {
            lines.add (juce::String (view.roomW, 1) + " x " + juce::String (view.roomD, 1) + " x " + juce::String (view.roomH, 1) + " m");
            lines.add ("1st refl. " + msText (view.firstReflectionMs));
            lines.add ("direct " + msText (view.directMs) + ", " + juce::String (view.directMs * 0.001f * masonry::kSpeedOfSound, 1) + " m");
            lines.add ("taps " + juce::String (view.numTaps) + ", order " + juce::String ((int) std::lround (proc.raw (mp::MaxOrder))) + (proc.raw (mp::Physical) > 0.5f ? ", physical" : ", classic"));
        }
        for (int i = 0; i < lines.size(); ++i)
            g.drawFittedText (lines[i], juce::Rectangle<float> (x, y + 19.0f * (float) i, juce::jmin (112.0f, panelC.getRight() - 96.0f - x), 18.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.62f)   /* (stops short of the meters) */;

        // output meters (the 8 speakers, wet only)
        const int nOut = proc.outputChannels();   // 1.13.0: only the speakers the track has show a level
        auto exists = [nOut] (int i) { return nOut >= 8 || (nOut >= 6 ? i <= 5 : (nOut == 5 ? (i <= 2 || i == 4 || i == 5) : (nOut == 4 ? (i <= 1 || i == 4 || i == 5) : (nOut == 2 ? i < 2 : i == 0)))); };
        for (int i = 0; i < 8; ++i)
        {
            const float db = exists (i) ? view.outPeakDb[meterEngineIdx[i]] : -120.0f;
            const float f = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
            const juce::Rectangle<float> r (panelC.getRight() - 12.0f - 8.0f * 10.0f + 10.0f * (float) i, panelC.getY() + 28.0f, 8.0f, 90.0f);
            g.setColour (fab::barBg);
            g.fillRoundedRectangle (r, 1.0f);
            const juce::Colour c = i <= 2 ? fab::blue : (i == 3 ? fab::violet : fab::teal);
            g.setColour (c);
            if (exists (i)) g.fillRoundedRectangle (r.withTop (r.getBottom() - std::max (2.0f, r.getHeight() * f)), 1.0f);
            static const char* names[8] = { "L", "R", "C", "LF", "Lb", "Rb", "Ls", "Rs" };   // 2026-12-14: the meters were unlabeled
            g.setColour (fab::dim.withAlpha (exists (i) ? 1.0f : 0.5f));
            g.setFont (fab::sans (7.5f));
            g.drawText (names[i], juce::Rectangle<float> (r.getX() - 1.0f, r.getBottom() + 2.0f, 10.0f, 10.0f), juce::Justification::centred, false);
        }
    }

    // ---------- Bottom strip ----------
    g.setColour (fab::strip);
    grimoire::fillBox (g, stripRect, 10.0f);
    g.setColour (fab::border);
    grimoire::drawBox (g, stripRect.reduced (0.5f), 10.0f, 1.0f);

    struct Section { const char* name; int start; int count; juce::Colour col; };
    // 12 knobs of 69 px (Size Dist | Pre Fade Reflect | Exaggerate Brightness Giant Diffuse | Seed Mix Output); the headers were laid out for 9 knobs of 92 px
    const Section roomSections[] = { { "ROOM", 0, 2, fab::blue }, { "TIMING", 2, 3, fab::teal }, { "CHARACTER", 5, 4, fab::violet }, { "SEED / OUTPUT", 9, 3, fab::amber } };
    const Section slapSections[] = { { "ECHO", 0, 3, fab::blue }, { "TONE AND TIME", 3, 3, fab::teal }, { "OUTPUT", 6, 2, fab::amber } };
    const float cell = shownSlap ? 103.5f : 69.0f;
    const float xs = 16.0f;
    const Section* secs = shownSlap ? slapSections : roomSections;
    for (int si = 0; si < (shownSlap ? 3 : 4); ++si)
    {
        const auto& s = secs[si];
        const float x0 = xs + cell * (float) s.start + 8.0f;
        const float x1 = xs + cell * (float) (s.start + s.count) - 8.0f;
        g.setColour (s.col.interpolatedWith (fab::dim, 0.35f));
        g.setFont (fab::caps (9.0f));
        g.drawFittedText (s.name, juce::Rectangle<float> (x0, stripRect.getY() + 12.0f, x1 - x0, 16.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
        g.setColour (s.col.interpolatedWith (fab::strip, 0.62f));
        g.fillRect (x0, stripRect.getY() + 32.0f, x1 - x0, 1.0f);
    }

    grimoire::credit (g, juce::Rectangle<float> (280.0f, stripRect.getBottom() + 18.0f, (float) kW - 560.0f, 16.0f),   // clear of the Headphone Preview switch
                      fab::dim.withAlpha (0.8f));
}
