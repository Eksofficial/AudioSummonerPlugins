#include "HollowEditor.h"
#include "RoomFiles.h"
#include "SummonerKit/SkMetrics.h"

namespace
{
    constexpr int kW = HollowAudioProcessorEditor::designW;
    constexpr int kH = HollowAudioProcessorEditor::designH;

    // design system: 16 px inset, 32 px controls, a 48 px bar, 8 px between panels (SkMetrics.h)
    constexpr int kIn = sk::metrics::kInset, kCtl = sk::metrics::kControlH, kBar = sk::metrics::kHeaderH;
    const juce::Rectangle<int> edcRect    (16, 58, 540, 250);
    const juce::Rectangle<int> sketchRect (564, 58, 176, 164);
    const juce::Rectangle<int> rtRect     (748, 58, 176, 164);
    const juce::Rectangle<int> spkRect    (564, 230, 360, 78);
    const juce::Rectangle<float> roomPanel   (16.0f, 316.0f, 292.0f, 366.0f);
    const juce::Rectangle<float> couplePanel (316.0f, 316.0f, 608.0f, 140.0f);
    const juce::Rectangle<float> openPanel   (316.0f, 464.0f, 276.0f, 218.0f);
    const juce::Rectangle<float> anisoPanel  (600.0f, 464.0f, 196.0f, 218.0f);
    const juce::Rectangle<float> occPanel    (804.0f, 464.0f, 120.0f, 218.0f);
    const juce::Rectangle<float> stripRect   (16.0f, 690.0f, 908.0f, 140.0f);

    constexpr int kStripKnobs = 10;   // (Axis, Occupancy and Openness live in their panels only; Size is in the ROOM panel)
    constexpr float kKnobScale = 0.8f;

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
        g.drawText (t, r, juce::Justification::centredLeft, false);
    }

    juce::String secText (float s)
    {
        return juce::String (s, s < 10.0f ? 2 : 1) + " s";
    }

    juce::Colour mainColour()    { return fab::blue; }
    juce::Colour chamberColour() { return fab::amber; }
    juce::Colour outsideColour() { return fab::teal; }
}

//==============================================================================
// Energy decay curve
//==============================================================================
void EdcView::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    drawDisplay (g, b);
    caption (g, "ENERGY DECAY CURVE", { 16.0f, 8.0f, 200.0f, 16.0f });

    const auto plot = b.withTrimmedLeft (44.0f).withTrimmedRight (16.0f).withTrimmedTop (34.0f).withTrimmedBottom (28.0f);
    const float secs = view.edcSeconds;
    const auto yOfDb = [&] (float db) { return plot.getY() + juce::jlimit (0.0f, 60.0f, -db) / 60.0f * plot.getHeight(); };

    // dB grid
    g.setFont (fab::sans (9.0f));
    for (int db = 0; db >= -60; db -= 10)
    {
        const float y = yOfDb ((float) db);
        g.setColour (db == 0 || db == -60 ? fab::border : fab::faint);
        g.drawHorizontalLine ((int) std::round (y), plot.getX(), plot.getRight());
        g.setColour (fab::dim);
        g.drawText (db == 0 ? juce::String ("0 dB") : juce::String (db), juce::Rectangle<float> (plot.getX() - 42.0f, y - 7.0f, 36.0f, 14.0f), juce::Justification::centredRight, false);
    }

    if (! (secs > 0.01f) || ! std::isfinite (secs))
        return;

    // time grid: at most 8 divisions on a 1-2-5 step
    {
        const float steps[] = { 0.1f, 0.2f, 0.5f, 1.0f, 2.0f, 5.0f, 10.0f, 20.0f, 50.0f, 100.0f };
        float step = steps[9];
        for (float s : steps) if (secs / s <= 8.0f) { step = s; break; }
        for (int k = 0; (float) k * step < secs * 0.999f; ++k)
        {
            const float t = (float) k * step;
            const float x = plot.getX() + t / secs * plot.getWidth();
            if (k > 0)
            {
                g.setColour (fab::faint);
                g.drawVerticalLine ((int) std::round (x), plot.getY(), plot.getBottom());
            }
            g.setColour (fab::dim);
            g.drawText ((step < 1.0f ? juce::String (t, 1) : juce::String (juce::roundToInt (t))) + " s", juce::Rectangle<float> (x - 22.0f, plot.getBottom() + 6.0f, 44.0f, 14.0f),
                        juce::Justification::centred, false);
        }
    }

    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (plot.expanded (2.0f).toNearestInt());

        // straight-line decay of the mid-band main room and chamber (what the numbers say, from t = 0)
        auto refLine = [&] (float rt, juce::Colour c)
        {
            if (! (rt > 0.01f)) return;
            const juce::Line<float> ln (plot.getX(), yOfDb (0.0f), plot.getX() + rt / secs * plot.getWidth(), yOfDb (-60.0f));
            const float dash[] = { 4.0f, 4.0f };
            g.setColour (c.withAlpha (0.55f));
            g.drawDashedLine (ln, dash, 2, 1.0f);
        };
        refLine (view.rt60[0], fab::teal);     // 2026-12-14: the low and high bands too (the engine decays each of its 7 bands on its own)
        refLine (view.rt60[2], fab::violet);
        refLine (view.rt60[1], mainColour());
        refLine (view.rtChamber, chamberColour());

        // the curve, smoothed (Catmull-Rom through the 128 points)
        constexpr int n = hollow::kEdcPoints;
        juce::Point<float> pts[n];
        for (int i = 0; i < n; ++i)
        {
            const float db = std::isfinite (view.edc[i]) ? view.edc[i] : -60.0f;
            pts[i] = { plot.getX() + (float) i / (float) (n - 1) * plot.getWidth(), yOfDb (db) };
        }
        juce::Path line;
        line.startNewSubPath (pts[0]);
        for (int i = 0; i < n - 1; ++i)
        {
            const auto p0 = pts[std::max (i - 1, 0)];
            const auto p1 = pts[i];
            const auto p2 = pts[i + 1];
            const auto p3 = pts[std::min (i + 2, n - 1)];
            line.cubicTo (p1 + (p2 - p0) / 6.0f, p2 - (p3 - p1) / 6.0f, p2);
        }
        juce::Path fill (line);
        fill.lineTo (pts[n - 1].x, plot.getBottom());
        fill.lineTo (pts[0].x, plot.getBottom());
        fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (mainColour().withAlpha (0.30f), 0.0f, plot.getY(),
                                                 mainColour().withAlpha (0.02f), 0.0f, plot.getBottom(), false));
        g.fillPath (fill);
        g.setColour (mainColour());
        g.strokePath (line, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    {   // key to the dashed lines
        g.setFont (fab::sans (8.5f));
        const char* names[3] = { "LOW", "MID", "HIGH" };
        const juce::Colour cols[3] = { fab::teal, mainColour(), fab::violet };
        for (int i = 0; i < 3; ++i)
        {
            const float x = plot.getRight() - 150.0f + 48.0f * (float) i, y = plot.getBottom() - 14.0f;
            g.setColour (cols[i]); g.fillRect (x, y + 5.0f, 12.0f, 2.0f);
            g.setColour (fab::dim); g.drawText (names[i], juce::Rectangle<float> (x + 15.0f, y, 30.0f, 12.0f), juce::Justification::centredLeft, false);
        }
    }

    // RT labels
    g.setFont (fab::sans (10.0f, true));
    const juce::Rectangle<float> l1 (b.getRight() - 16.0f - 200.0f, 7.0f, 200.0f, 14.0f), l2 = l1.translated (0.0f, 13.0f);
    g.setColour (mainColour());
    g.drawText ("MAIN  RT60  " + secText (view.rt60[1]), l1, juce::Justification::centredRight, false);
    if (view.rtChamber > 0.0f)
    {
        g.setColour (chamberColour());
        g.drawText ("CHAMBER  RT60  " + secText (view.rtChamber), l2, juce::Justification::centredRight, false);
    }
    else
    {
        g.setColour (fab::dim);
        g.drawText ("no chamber", l2, juce::Justification::centredRight, false);
    }
}

//==============================================================================
// Room sketch
//==============================================================================
juce::Point<float> SketchView::markPos (int which) const
{
    const float bw = std::max (0.1f, proc.apvts.getRawParameterValue ("roomW")->load());
    const float bd = std::max (0.1f, proc.apvts.getRawParameterValue ("roomD")->load());
    float x = proc.apvts.getRawParameterValue ("lisX")->load(), y = proc.apvts.getRawParameterValue ("lisY")->load(), z = 0.0f;
    if (which == 0) proc.sourcePosition (x, y, z);   // where it really is: a linked Masonry's Distance moves it
    return { roomRect.getX() + juce::jlimit (0.0f, 1.0f, x / bw) * roomRect.getWidth(),
             roomRect.getY() + juce::jlimit (0.0f, 1.0f, y / bd) * roomRect.getHeight() };
}

void SketchView::moveTo (int which, juce::Point<float> p)
{
    if (roomRect.isEmpty()) return;
    const float bw = proc.apvts.getRawParameterValue ("roomW")->load();
    const float bd = proc.apvts.getRawParameterValue ("roomD")->load();
    const float fx = juce::jlimit (0.0f, 1.0f, (p.x - roomRect.getX()) / roomRect.getWidth());
    const float fy = juce::jlimit (0.0f, 1.0f, (p.y - roomRect.getY()) / roomRect.getHeight());
    const char* ids[2] = { which == 0 ? "srcX" : "lisX", which == 0 ? "srcY" : "lisY" };
    const float vals[2] = { fx * bw, fy * bd };
    for (int i = 0; i < 2; ++i)
        if (auto* prm = proc.apvts.getParameter (ids[i]))
            prm->setValueNotifyingHost (prm->convertTo0to1 (std::round (vals[i] * 100.0f) / 100.0f));
}

void SketchView::mouseDown (const juce::MouseEvent& e)
{
    dragging = -1;
    const auto q = e.position;
    const float dl = q.getDistanceFrom (markPos (1)), ds = sourceDraggable ? q.getDistanceFrom (markPos (0)) : 1e9f;
    if (std::min (dl, ds) > 14.0f) return;
    dragging = ds <= dl ? 0 : 1;
    if (dragging == 0) proc.bakeDistance();
    for (const char* id : { dragging == 0 ? "srcX" : "lisX", dragging == 0 ? "srcY" : "lisY" })
        if (auto* prm = proc.apvts.getParameter (id)) prm->beginChangeGesture();
    moveTo (dragging, q);
}

void SketchView::mouseDrag (const juce::MouseEvent& e) { if (dragging >= 0) moveTo (dragging, e.position); }

void SketchView::mouseUp (const juce::MouseEvent&)
{
    if (dragging < 0) return;
    for (const char* id : { dragging == 0 ? "srcX" : "lisX", dragging == 0 ? "srcY" : "lisY" })
        if (auto* prm = proc.apvts.getParameter (id)) prm->endChangeGesture();
    dragging = -1;
}

void SketchView::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    drawDisplay (g, b);
    caption (g, "ROOM  -  TOP VIEW", { 16.0f, 8.0f, 150.0f, 16.0f });

    const float rw = view.roomW > 0.1f ? view.roomW : 12.0f, rd = view.roomD > 0.1f ? view.roomD : 9.0f;
    const auto area = b.withTrimmedLeft (22.0f).withTrimmedRight (22.0f).withTrimmedTop (41.0f).withTrimmedBottom (41.0f);

    // the coupled room, drawn beside the main one (same proportions, joined by the doorway)
    const bool hasCh = view.rtChamber > 0.0f && view.chamberVolume > 0.0f;
    const float vol = std::max (1.0f, rw * rd * std::max (0.5f, view.roomH));
    const float kc = hasCh ? juce::jlimit (0.3f, 1.6f, std::cbrt (view.chamberVolume / vol)) : 0.0f;
    const float wallGapM = 0.7f;
    const float totalW = rw + (hasCh ? wallGapM + rw * kc : 0.0f), totalD = std::max (rd, hasCh ? rd * kc : 0.0f);
    const float s = std::min (area.getWidth() / totalW, area.getHeight() / totalD);
    const juce::Rectangle<float> r (rw * s, rd * s);
    juce::Rectangle<float> room = r.withCentre (area.getCentre());
    juce::Rectangle<float> chRoom;
    if (hasCh)
    {
        room = r.withPosition (area.getCentreX() - totalW * s * 0.5f, area.getCentreY() - rd * s * 0.5f);
        chRoom = juce::Rectangle<float> (rw * kc * s, rd * kc * s).withPosition (room.getRight() + wallGapM * s, room.getCentreY() - rd * kc * s * 0.5f);
        g.setColour (fab::body.withAlpha (0.45f));
        g.fillRect (chRoom);
    }

    g.setColour (fab::body.withAlpha (0.6f));
    g.fillRect (room);
    auto matOf = [this] (int w) { return juce::jlimit (0, 11, (int) std::lround (proc.apvts.getRawParameterValue (hp::ids[hp::MatW + w])->load())); };
    sk::matart::fill (g, room, matOf (4), 0.34f);   // the floor

    // axis weights: lobe + arrows from the centre (x east-west, y north-south), z as a ring
    const float wx = view.axisWeight[0], wy = view.axisWeight[1], wz = view.axisWeight[2];
    const float wm = std::max ({ wx, wy, wz, 1.0e-3f });
    const auto c = room.getCentre();
    const float lx = juce::jmax (4.0f, wx / wm * room.getWidth() * 0.5f * 0.82f);
    const float ly = juce::jmax (4.0f, wy / wm * room.getHeight() * 0.5f * 0.82f);
    const float lz = juce::jmax (3.0f, wz / wm * std::min (room.getWidth(), room.getHeight()) * 0.5f * 0.45f);
    g.setColour (fab::blue.withAlpha (0.16f));
    g.fillEllipse (c.x - lx, c.y - ly, 2.0f * lx, 2.0f * ly);
    g.setColour (fab::blue.withAlpha (0.55f));
    g.drawEllipse (c.x - lx, c.y - ly, 2.0f * lx, 2.0f * ly, 1.0f);
    g.setColour (fab::violet.withAlpha (0.22f));
    g.fillEllipse (c.x - lz, c.y - lz, 2.0f * lz, 2.0f * lz);
    g.setColour (fab::violet);
    g.drawEllipse (c.x - lz, c.y - lz, 2.0f * lz, 2.0f * lz, 1.2f);
    g.setColour (fab::blue);
    g.drawArrow (juce::Line<float> (c.x, c.y, c.x - lx, c.y), 1.8f, 7.0f, 7.0f);
    g.drawArrow (juce::Line<float> (c.x, c.y, c.x + lx, c.y), 1.8f, 7.0f, 7.0f);
    g.drawArrow (juce::Line<float> (c.x, c.y, c.x, c.y - ly), 1.8f, 7.0f, 7.0f);
    g.drawArrow (juce::Line<float> (c.x, c.y, c.x, c.y + ly), 1.8f, 7.0f, 7.0f);

    // walls in the surface colours; an open wall has a gap in the middle (with a small arrow going out)
    const float gap = juce::jlimit (0.0f, 0.3f, view.eff_open * 0.3f);
    const float doorFrac = hasCh ? juce::jlimit (0.12f, 0.6f, view.doorArea / std::max (1.0f, std::min (rd, rd * kc) * std::max (0.5f, view.roomH))) : 0.0f;
    auto wall = [&] (juce::Point<float> a, juce::Point<float> e, juce::Colour col, float gp, int m, juce::Point<float> centre)
    {
        const auto m0 = a + (e - a) * (0.5f - gp * 0.5f), m1 = a + (e - a) * (0.5f + gp * 0.5f);
        if (m != 7) { sk::matart::wall (g, a, m0, 8.0f, m); sk::matart::wall (g, m1, e, 8.0f, m); }   // the wall in its material
        // a thin line of the surface's colour along the inside; alone, and dashed, for open air
        const bool upright = std::abs (a.x - e.x) < 0.5f;
        const juce::Point<float> in = upright ? juce::Point<float> (centre.x > a.x ? 5.5f : -5.5f, 0.0f) : juce::Point<float> (0.0f, centre.y > a.y ? 5.5f : -5.5f);
        const auto along = (e - a) * (5.5f / std::max (6.0f, a.getDistanceFrom (e)));
        g.setColour (col);
        for (auto l : { juce::Line<float> (a + in + along, m0 + in), juce::Line<float> (m1 + in, e + in - along) })
        {
            if (m != 7) g.drawLine (l, 1.6f);
            else { const float dash[] = { 5.0f, 4.0f }; g.drawDashedLine (l, dash, 2, 2.0f); }
        }
    };
    const auto mc = room.getCentre();
    wall (room.getTopLeft(),    room.getBottomLeft(),  hollowSurfaceColour (0), gap, matOf (0), mc);   // west
    wall (room.getTopRight(),   room.getBottomRight(), hollowSurfaceColour (1), hasCh ? doorFrac : gap, matOf (1), mc);   // east (the doorway when a room is coupled)
    wall (room.getTopLeft(),    room.getTopRight(),    hollowSurfaceColour (2), gap, matOf (2), mc);   // north
    wall (room.getBottomLeft(), room.getBottomRight(), hollowSurfaceColour (3), gap, matOf (3), mc);   // south
    if (hasCh)
    {
        const auto col = fab::amber;
        const int chMat = juce::jlimit (0, 11, (int) std::lround (proc.apvts.getRawParameterValue (hp::ids[hp::ChamberMat])->load()));
        sk::matart::fill (g, chRoom, chMat, 0.18f);
        wall (chRoom.getTopLeft(),    chRoom.getBottomLeft(),  col, doorFrac, chMat, chRoom.getCentre());
        wall (chRoom.getTopRight(),   chRoom.getBottomRight(), col, 0.0f, chMat, chRoom.getCentre());
        wall (chRoom.getTopLeft(),    chRoom.getTopRight(),    col, 0.0f, chMat, chRoom.getCentre());
        wall (chRoom.getBottomLeft(), chRoom.getBottomRight(), col, 0.0f, chMat, chRoom.getCentre());
        // the doorway: a dashed link between the two gaps
        g.setColour (col.withAlpha (0.7f));
        const float dy = room.getCentreY();
        const float half = std::min (rd * s, rd * kc * s) * doorFrac * 0.5f;
        for (float yy : { dy - half, dy + half })
            g.drawLine (room.getRight(), yy, chRoom.getX(), yy, 1.0f);
        g.setFont (fab::caps (8.5f));
        g.drawText ("COUPLED", chRoom.withHeight (14.0f).translated (0.0f, 3.0f), juce::Justification::centred, false);
    }
    if (gap > 0.02f)
    {
        g.setColour (fab::teal.withAlpha (0.85f));
        const auto out = [&] (juce::Point<float> p, float dx, float dy)
        { g.drawArrow (juce::Line<float> (p.x, p.y, p.x + dx, p.y + dy), 1.4f, 5.0f, 5.0f); };
        out (room.getCentre().withX (room.getX()), -12.0f, 0.0f);
        out (room.getCentre().withY (room.getY()), 0.0f, -12.0f);
        out (room.getCentre().withY (room.getBottom()), 0.0f, 12.0f);
        if (! hasCh) out (room.getCentre().withX (room.getRight()), 12.0f, 0.0f);
    }

    // where the sound is made (S) and where you listen (L): the real Source and Listener parameters (drag them)
    roomRect = room;
    {
        const bool inCh = hasCh && proc.apvts.getRawParameterValue ("sourceRoom")->load() > 0.5f;
        sourceDraggable = ! inCh;
        const auto mark = [&] (juce::Point<float> p, const char* t, juce::Colour col)
        {
            g.setColour (col);
            g.fillEllipse (p.x - 6.0f, p.y - 6.0f, 12.0f, 12.0f);
            g.setColour (fab::bg);
            g.setFont (fab::sans (8.5f, true));
            g.drawText (t, juce::Rectangle<float> (p.x - 6.0f, p.y - 6.0f, 12.0f, 12.0f), juce::Justification::centred, false);
        };
        mark (inCh ? chRoom.getCentre() : markPos (0), "S", fab::amber);
        mark (markPos (1), "L", fab::text);
        if (! inCh)
        {
            // the straight line between them: the distance Natural Level works from
            g.setColour (fab::dim.withAlpha (0.6f));
            const auto a = markPos (0), l = markPos (1);
            g.drawLine (a.x, a.y, l.x, l.y, 1.0f);
            const float sc = std::max (0.1f, proc.apvts.getRawParameterValue ("sizeScale")->load());
            float sx, sy, sz; proc.sourcePosition (sx, sy, sz);
            const float dx = (sx - proc.apvts.getRawParameterValue ("lisX")->load()) * sc;
            const float dy = (sy - proc.apvts.getRawParameterValue ("lisY")->load()) * sc;
            const float dz = (sz - proc.apvts.getRawParameterValue ("lisZ")->load()) * sc;
            juce::String t = "DIST " + juce::String (std::sqrt (dx * dx + dy * dy + dz * dz), 1) + " m  CRIT " + juce::String (view.criticalDistance, 1) + " m";
            if (view.afterMasonryDb < -0.05f) t << "  IN " << juce::String (view.afterMasonryDb, 1);
            if (std::abs (view.naturalDb) > 0.05f) t << "  " << (view.naturalDb > 0 ? "+" : "") << juce::String (view.naturalDb, 1) << " dB";
            g.setColour (fab::dim);
            g.setFont (fab::sans (8.5f));
            g.drawText (t, juce::Rectangle<float> (8.0f, 22.0f, b.getWidth() - 16.0f, 12.0f), juce::Justification::centredLeft, false);
        }
    }

    // north marker
    g.setColour (fab::dim);
    g.setFont (fab::caps (9.0f));
    g.drawText ("N", juce::Rectangle<float> (b.getRight() - 30.0f, 8.0f, 16.0f, 16.0f), juce::Justification::centred, false);

    // weights, size and the floor / ceiling colours
    g.setFont (fab::sans (9.5f, true));
    g.setColour (fab::text);
    const auto pct = [] (float w) { return juce::String ((int) std::lround (w * 100.0f)) + "%"; };
    g.drawText ("X " + pct (wx) + "   Y " + pct (wy) + "   Z " + pct (wz),
                juce::Rectangle<float> (8.0f, b.getBottom() - 38.0f, b.getWidth() - 16.0f, 16.0f), juce::Justification::centred, false);
    g.setFont (fab::sans (9.0f));
    g.setColour (fab::dim);
    g.drawText (juce::String (view.roomW, 1) + " x " + juce::String (view.roomD, 1) + " x " + juce::String (view.roomH, 1) + " m",
                juce::Rectangle<float> (10.0f, b.getBottom() - 21.0f, 150.0f, 16.0f), juce::Justification::centredLeft, false);
    g.setColour (hollowSurfaceColour (4));
    g.fillRect (b.getRight() - 70.0f, b.getBottom() - 16.0f, 6.0f, 6.0f);
    g.setColour (hollowSurfaceColour (5));
    g.fillRect (b.getRight() - 36.0f, b.getBottom() - 16.0f, 6.0f, 6.0f);
    g.setColour (fab::dim);
    g.drawText ("fl", juce::Rectangle<float> (b.getRight() - 62.0f, b.getBottom() - 21.0f, 22.0f, 16.0f), juce::Justification::centredLeft, false);
    g.drawText ("ce", juce::Rectangle<float> (b.getRight() - 28.0f, b.getBottom() - 21.0f, 22.0f, 16.0f), juce::Justification::centredLeft, false);
}

//==============================================================================
// Reverb times
//==============================================================================
void RtView::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    drawDisplay (g, b);
    caption (g, "REVERB TIME", { 16.0f, 8.0f, 150.0f, 16.0f });

    float maxRt = 0.1f;
    for (float v : { view.rt60[0], view.rt60[1], view.rt60[2], view.rtAxis[0], view.rtAxis[1], view.rtAxis[2], view.rtChamber, view.rtExterior })
        if (std::isfinite (v)) maxRt = std::max (maxRt, v);

    float y = 24.0f;
    auto row = [&] (const char* label, float value, juce::Colour col, bool on = true)
    {
        g.setColour (fab::dim);
        g.setFont (fab::caps (8.5f));
        fab::fitText (g, label, juce::Rectangle<float> (12.0f, y, 70.0f, 13.0f), juce::Justification::centredLeft);
        if (on && value > 0.0f)
        {
            const juce::Rectangle<float> bar (88.0f, y + 4.0f, 40.0f, 5.0f);
            g.setColour (fab::barBg);
            g.fillRoundedRectangle (bar, 1.0f);
            g.setColour (col);
            g.fillRoundedRectangle (bar.withWidth (std::max (2.0f, bar.getWidth() * juce::jlimit (0.0f, 1.0f, value / maxRt))), 1.0f);
            g.setColour (fab::text);
            g.setFont (fab::sans (10.0f, true));
            fab::fitText (g, secText (value), juce::Rectangle<float> (b.getRight() - 52.0f, y, 42.0f, 13.0f), juce::Justification::centredRight);
        }
        else
        {
            g.setColour (fab::dim);
            g.setFont (fab::sans (10.0f));
            g.drawText ("-", juce::Rectangle<float> (b.getRight() - 52.0f, y, 42.0f, 13.0f), juce::Justification::centredRight, false);
        }
        y += 14.0f;
    };

    row ("LOW <350",  view.rt60[0], mainColour());
    row ("MID 1k",    view.rt60[1], mainColour());
    row ("HIGH >2.8k",  view.rt60[2], mainColour());
    y += 3.0f;
    row ("AXIS X",    view.rtAxis[0], fab::teal);
    row ("AXIS Y",    view.rtAxis[1], fab::teal);
    row ("AXIS Z",    view.rtAxis[2], fab::teal);
    y += 3.0f;
    row ("CHAMBER",   view.rtChamber, chamberColour(), view.rtChamber > 0.0f);
    row ("OUTSIDE",   view.rtExterior, outsideColour(), view.eff_open > 0.003f && view.exteriorDb > -100.0f);

    g.setColour (fab::dim);
    g.setFont (fab::sans (9.0f));
    g.drawText (juce::String (juce::roundToInt (view.volume)) + " m3,  free path " + juce::String (view.meanFreePath, 1) + " m",
                juce::Rectangle<float> (10.0f, b.getBottom() - 17.0f, b.getWidth() - 20.0f, 14.0f), juce::Justification::centredLeft, false);
}

//==============================================================================
// Speakers
//==============================================================================
void SpeakerView::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    drawDisplay (g, b);
    caption (g, "SPEAKERS  -  TAIL ONLY", { 16.0f, 6.0f, 200.0f, 14.0f });

    struct Spk { const char* name; int engineCh; };
    const Spk spks[7] = { { "L", hollow::OutL }, { "R", hollow::OutR }, { "C", hollow::OutC }, { "Ls", hollow::OutLs },
                          { "Rs", hollow::OutRs }, { "Lsr", hollow::OutLsr }, { "Rsr", hollow::OutRsr } };
    const float cell = (b.getWidth() - 24.0f) / 7.0f;
    // only the speakers the track really has show a level (1.12.0: on a stereo track all seven lit, though only two of them exist)
    const int nOut = proc.outputChannels();
    auto exists = [nOut] (int i) { return nOut >= 7 || (nOut >= 5 ? i != 5 && i != 6 : (nOut == 4 ? (i == 0 || i == 1 || i == 3 || i == 4) : (nOut == 2 ? i < 2 : i == 0))); };
    for (int i = 0; i < 7; ++i)
    {
        const float db = exists (i) ? view.outPeakDb[spks[i].engineCh] : -120.0f;
        const float f = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        const float cx = 12.0f + cell * ((float) i + 0.5f);
        const juce::Rectangle<float> bar (cx - 9.0f, 24.0f, 18.0f, 34.0f);
        g.setColour (fab::barBg);
        g.fillRoundedRectangle (bar, 1.0f);
        g.setColour (i < 3 ? fab::blue : (i < 5 ? fab::teal : fab::violet));
        if (exists (i)) g.fillRoundedRectangle (bar.withTop (bar.getBottom() - std::max (2.0f, bar.getHeight() * f)), 1.0f);
        g.setColour (exists (i) ? fab::dim : fab::dim.withAlpha (0.35f));
        g.setFont (fab::caps (8.5f));
        g.drawText (spks[i].name, juce::Rectangle<float> (cx - cell * 0.5f, 60.0f, cell, 14.0f), juce::Justification::centred, false);
    }
}

//==============================================================================
// Editor
//==============================================================================
HollowAudioProcessorEditor::HollowAudioProcessorEditor (HollowAudioProcessor& p)
    : proc (p),
      edc (p, view), sketch (p, view), rt (p, view), spk (p, view),
      kSize   ("SIZE",       " x",  2, fab::blue),
      kPre    ("PRE-DELAY",  " ms", 1, fab::blue),
      kOnset  ("ONSET",      " ms", 0, fab::blue),
      kTail   ("TAIL",       " dB", 1, fab::teal),
      kDecay  ("DECAY",      " x",  2, fab::teal),
      kBright ("BRIGHTNESS", "",    0, fab::teal),
      kEndless("ENDLESS",    "",    2, fab::teal),
      kLow    ("LOW DECAY",  " x",  2, fab::teal),
      kHigh   ("HIGH DECAY", " x",  2, fab::teal),
      kMix    ("MIX",        " %",  0, fab::amber),
      kOut    ("OUTPUT",     " dB", 1, fab::amber),
      kOpen   ("OPENNESS",   "",    2, fab::violet),
      kAxis   ("AXIS AMOUNT", "",   2, fab::violet),
      kOcc    ("OCCUPANCY",  "",    2, fab::violet),
      mW      ("WIDTH",  " m", 1, fab::blue),
      mD      ("DEPTH",  " m", 1, fab::blue),
      mH      ("HEIGHT", " m", 1, fab::blue),
      mSize   ("SIZE",   " x", 2, fab::blue),
      mCSize  ("SIZE",    " x",  2, fab::amber),
      mCDecay ("DECAY",   " x",  2, fab::amber),
      mDoorway ("DOORWAY", "",   2, fab::amber),
      mCLevel ("LEVEL",   " dB", 1, fab::amber),
      mOpenSpeed ("OPEN SPEED", " s", 2, fab::teal),
      mOutLevel  ("OUTSIDE LEVEL", " dB", 1, fab::teal),
      mBass   ("BASS MODES", " %", 0, fab::blue),
      mChar   ("CHARACTER", " %", 0, fab::blue),
      sChamber ("CHAMBER ON", fab::amber),
      sSource ("SOUND IN CHAMBER", fab::amber),
      sNatural ("NATURAL LEVEL", fab::teal),
      sAuto ("AUTO TIMING", fab::teal),
      sAfter ("AFTER MASONRY", fab::teal),
      sPreview ("HEADPHONE PREVIEW", fab::teal),
      chamberMat  (p.apvts, "chamberMaterial", [] { juce::StringArray s; for (int i = 0; i < hollow::Engine::numMaterials(); ++i) s.add (hollow::Engine::materialName (i)); return s; }(), "CHAMBER MATERIAL", -1),
      outsideType (p.apvts, "outsideType", [] { juce::StringArray s; for (int i = 0; i < hollow::Engine::numOutsideTypes(); ++i) s.add (hollow::Engine::outsideTypeName (i)); return s; }(), "OUTSIDE", -1),
      undo (*this, p.editorState, p.undoParams()),
      lastFolder (roomfiles::defaultFolder())
{
    {
        juce::StringArray matNames;
        for (int i = 0; i < hollow::Engine::numMaterials(); ++i) matNames.add (hollow::Engine::materialName (i));
        const char* ids[6]  = { "matW", "matE", "matN", "matS", "matFloor", "matCeil" };
        const char* caps[6] = { "WEST", "EAST", "NORTH", "SOUTH", "FLOOR", "CEILING" };
        for (int i = 0; i < 6; ++i)
        {
            mats[i] = std::make_unique<HlChoice> (p.apvts, ids[i], matNames, caps[i], i);
            mats[i]->setTooltip (p.paramHelp (ids[i]));
            addAndMakeVisible (*mats[i]);
        }
    }

    undoButton.onClick = [this] { undo.step (true); };
    redoButton.onClick = [this] { undo.step (false); };
    undoButton.setTooltip ("Undo (Ctrl/Cmd + Z)");
    redoButton.setTooltip ("Redo (Ctrl/Cmd + Shift + Z)");
    undo.ignore (&undoButton); undo.ignore (&redoButton);
    addAndMakeVisible (undoButton);
    addAndMakeVisible (redoButton);
    licenseButton.onClick = [this]
    {
        sk::lic::showDialog (*this, "Hollow", [this] (const juce::String& k) { return proc.gate.activateKey (k); },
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
    for (int i = 0; i < HollowAudioProcessor::presetCount(); ++i)
        presetBar.names.add (HollowAudioProcessor::presetName (i));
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
    for (auto* s : { &sChamber, &sSource, &sNatural, &sAuto, &sAfter, &sPreview })
        s->setPill (72.0f, 26.0f, 10.5f);   // 32 px high controls (docs/design-system)
    setSize (kW, kH);

    for (auto* c : std::initializer_list<juce::Component*> { &edc, &sketch, &rt, &spk })
        addAndMakeVisible (*c);
    edc.setTooltip ("The energy decay curve of the whole tail: level in dB against time. A coupled chamber shows as two slopes: a fast one, then a slow one. The dashed lines are the straight-line decay of the main room and of the chamber.");
    sketch.setTooltip ("The room from above, north up. Walls are coloured like their selectors (floor and ceiling are in the key). Gaps in the walls are the open doors and windows. The blue lobe and arrows show which directions ring the most; the ring is the up-and-down share. Drag S (the source) and L (the listener) to place them; Natural Level and Auto Timing use the distance between them.");
    rt.setTooltip ("Reverb time (how long the tail takes to fall by 60 dB) in the low, mid and high bands, along each axis, in the chamber and outside.");
    spk.setTooltip ("The tail in the seven speakers, live. The dry sound is not shown.");

    for (auto* k : { &kPre, &kOnset, &kTail, &kDecay, &kBright, &kEndless, &kLow, &kHigh, &kMix, &kOut })
    {
        k->setScale (kKnobScale);
        addAndMakeVisible (*k);
    }
    for (auto* k : { &kOpen, &kAxis, &kOcc })
        addAndMakeVisible (*k);
    for (auto* c : std::initializer_list<juce::Component*> { &mW, &mD, &mH, &mSize, &mCSize, &mCDecay, &mDoorway, &mCLevel, &mOpenSpeed, &mOutLevel, &mBass, &mChar,
                                                            &sChamber, &sSource, &sNatural, &sAuto, &sAfter, &sPreview, &chamberMat, &outsideType,
                                                            &linkButton, &optionsButton, &allWallsButton })
        addAndMakeVisible (*c);

    allWallsButton.onClick = [this] { pickAllWalls(); };
    allWallsButton.setTooltip ("Sets all six surfaces (four walls, floor and ceiling) to one material in one go. You can still change any of them after.");
    linkButton.onClick = [this]
    {
        if (auto* l = proc.roomLink())
        {
            auto m = l->menu();
            m.setLookAndFeel (&fab::lnf());
            const juce::Component::SafePointer<HollowAudioProcessorEditor> safe (this);   // made outside the capture: MSVC takes "this" in a nested lambda's capture for the outer lambda
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&linkButton),
                             [safe] (int r)
                             {
                                 if (safe == nullptr || r <= 0) return;
                                 if (auto* side = safe->proc.roomLink()) side->pick (r);
                             });
        }
    };
    linkButton.setTooltip ("The room (size, walls, positions, seed, occupancy, openings) is shared live with every Masonry, Hollow and Atlas in the same linked room on this computer: change it in one and the others follow. Click for the menu: unlink this one, put it in another room (up to eight, for different places in one project), or keep its own source and listener positions.");
    optionsButton.onClick = [this] { showOptions(); };
    optionsButton.setTooltip ("Extra settings: what a stereo track gets, all channels, stereo input, LFE send, seed.");

    auto& s = proc.apvts;
    auto sl = [&] (const char* id, juce::Slider& c) { sliderAtts.push_back (std::make_unique<SliderAtt> (s, id, c)); };
    auto bt = [&] (const char* id, juce::Button& c) { buttonAtts.push_back (std::make_unique<ButtonAtt> (s, id, c)); };
    sl ("sizeScale", kSize); sl ("preDelayMs", kPre); sl ("onsetMs", kOnset); sl ("tailLevelDb", kTail);
    sl ("decayMult", kDecay); sl ("brightness", kBright); sl ("endless", kEndless);
    sl ("lowDecayMult", kLow); sl ("highDecayMult", kHigh); sl ("mix", kMix); sl ("trimDb", kOut);
    sl ("openness", kOpen); sl ("axisAmount", kAxis); sl ("occupancy", kOcc);
    sl ("roomW", mW); sl ("roomD", mD); sl ("roomH", mH); sl ("sizeScale", mSize);
    sl ("chamberSize", mCSize); sl ("chamberDecay", mCDecay); sl ("doorway", mDoorway); sl ("chamberLevelDb", mCLevel);
    sl ("openSpeed", mOpenSpeed); sl ("outsideLevelDb", mOutLevel); sl ("bassModes", mBass); sl ("character", mChar);
    bt ("chamberOn", sChamber); bt ("sourceRoom", sSource); bt ("natural", sNatural); bt ("autoTiming", sAuto); bt ("afterMasonry", sAfter); bt ("preview", sPreview);

    const std::pair<juce::Component*, const char*> helps[] = {
        { &kSize, "sizeScale" }, { &kPre, "preDelayMs" }, { &kOnset, "onsetMs" }, { &kTail, "tailLevelDb" },
        { &kDecay, "decayMult" }, { &kBright, "brightness" }, { &kEndless, "endless" },
        { &kLow, "lowDecayMult" }, { &kHigh, "highDecayMult" },
        { &kMix, "mix" }, { &kOut, "trimDb" },
        { &kOpen, "openness" }, { &kAxis, "axisAmount" }, { &kOcc, "occupancy" },
        { &mW, "roomW" }, { &mD, "roomD" }, { &mH, "roomH" }, { &mSize, "sizeScale" },
        { &mCSize, "chamberSize" }, { &mCDecay, "chamberDecay" }, { &mDoorway, "doorway" }, { &mCLevel, "chamberLevelDb" },
        { &mOpenSpeed, "openSpeed" }, { &mOutLevel, "outsideLevelDb" }, { &mBass, "bassModes" }, { &mChar, "character" },
        { &sChamber, "chamberOn" }, { &sSource, "sourceRoom" }, { &sNatural, "natural" }, { &sAuto, "autoTiming" }, { &sAfter, "afterMasonry" }, { &sPreview, "preview" }, { &chamberMat, "chamberMaterial" }, { &outsideType, "outsideType" } };
    for (auto& h : helps)
        if (auto* tc = dynamic_cast<juce::SettableTooltipClient*> (h.first)) tc->setTooltip (proc.paramHelp (h.second));

    // Double-click a knob to return it to its default
    const hollow::Params d;
    kSize.setDoubleClickReturnValue (true, d.sizeScale);   kPre.setDoubleClickReturnValue (true, d.preDelayMs);
    kOnset.setDoubleClickReturnValue (true, d.onsetMs);    kTail.setDoubleClickReturnValue (true, d.tailLevelDb);
    kDecay.setDoubleClickReturnValue (true, d.decayMult); kBright.setDoubleClickReturnValue (true, d.brightness); kEndless.setDoubleClickReturnValue (true, d.endless);
    kLow.setDoubleClickReturnValue (true, d.lowDecayMult); kHigh.setDoubleClickReturnValue (true, d.highDecayMult);
    kAxis.setDoubleClickReturnValue (true, d.axisAmount);
    kOcc.setDoubleClickReturnValue (true, d.occupancy);
    kOpen.setDoubleClickReturnValue (true, d.openness);
    kMix.setDoubleClickReturnValue (true, 35.0);           kOut.setDoubleClickReturnValue (true, 0.0);
    mSize.setDoubleClickReturnValue (true, d.sizeScale);
    mW.setDoubleClickReturnValue (true, d.roomW); mD.setDoubleClickReturnValue (true, d.roomD); mH.setDoubleClickReturnValue (true, d.roomH);
    mCSize.setDoubleClickReturnValue (true, d.chamberSize); mCDecay.setDoubleClickReturnValue (true, d.chamberDecay);
    mDoorway.setDoubleClickReturnValue (true, d.doorway);   mCLevel.setDoubleClickReturnValue (true, d.chamberLevelDb);
    mOpenSpeed.setDoubleClickReturnValue (true, d.openSpeed); mOutLevel.setDoubleClickReturnValue (true, d.outsideLevelDb);
    mBass.setDoubleClickReturnValue (true, 0.0); mChar.setDoubleClickReturnValue (true, 100.0);

    proc.getView (view);
    sk::motion::finishEditor (*this, ambient, "Hollow");   // ambient layer + shift = fine on every slider
    startTimerHz (30);
}

HollowAudioProcessorEditor::~HollowAudioProcessorEditor() { stopTimer(); }

void HollowAudioProcessorEditor::setParamGesture (int idx, float v)
{
    if (auto* p = proc.param (idx))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (v));
        p->endChangeGesture();
    }
}

void HollowAudioProcessorEditor::showOptions()
{
    juce::PopupMenu m;
    m.addItem (1, "Stereo input (left and right feed different parts of the tail)", true, proc.raw (hp::StereoIn) > 0.5f);
    m.addItem (2, "Natural level (the tail follows the Source-Listener distance)", true, proc.raw (hp::Natural) > 0.5f);
    m.addItem (3, "Auto timing (pre-delay and onset follow the room; the dials scale them)", true, proc.raw (hp::AutoTiming) > 0.5f);
    m.addItem (4, "Hear all channels (centre and surrounds feed the tail too)", true, proc.raw (hp::FeedAll) > 0.5f);
    m.addSeparator();
    m.addSectionHeader ("ON A STEREO TRACK");
    const char* const wet[3] = { "Headphones, dry too (as before 1.22)", "Headphones (the dry sound stays as it is)", "Speakers (the dry sound stays as it is)" };
    for (int i : { 1, 2, 0 }) m.addItem (40 + i, wet[i], true, (int) std::lround (proc.raw (hp::StereoWet)) == i);
    m.addSeparator();
    m.addSectionHeader ("LFE SEND");
    const float lfe[4] = { 0.0f, 0.25f, 0.5f, 1.0f };
    for (int i = 0; i < 4; ++i) m.addItem (20 + i, juce::String ((int) (lfe[i] * 100)) + " %", true, std::abs (proc.raw (hp::LfeSend) - lfe[i]) < 0.01f);
    m.addSeparator();
    m.addSectionHeader ("SEED");
    m.addItem (30, "Seed " + juce::String ((int) std::lround (proc.raw (hp::Seed))) + ": pick another at random");
    m.setLookAndFeel (&fab::lnf());   // the menu takes the window's look (a menu has none of its own)
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&optionsButton),
                     [safe = juce::Component::SafePointer<HollowAudioProcessorEditor> (this), lfe] (int r)
                     {
                         if (safe == nullptr || r <= 0) return;
                         auto& e = *safe;
                         if (r == 1) e.setParamGesture (hp::StereoIn, e.proc.raw (hp::StereoIn) > 0.5f ? 0.0f : 1.0f);
                         else if (r == 2) e.setParamGesture (hp::Natural, e.proc.raw (hp::Natural) > 0.5f ? 0.0f : 1.0f);
                         else if (r == 3) e.setParamGesture (hp::AutoTiming, e.proc.raw (hp::AutoTiming) > 0.5f ? 0.0f : 1.0f);
                         else if (r == 4) e.setParamGesture (hp::FeedAll, e.proc.raw (hp::FeedAll) > 0.5f ? 0.0f : 1.0f);
                         else if (r >= 40 && r <= 42) e.setParamGesture (hp::StereoWet, (float) (r - 40));
                         else if (r >= 20 && r <= 23) e.setParamGesture (hp::LfeSend, lfe[r - 20]);
                         else if (r == 30) e.setParamGesture (hp::Seed, (float) juce::Random::getSystemRandom().nextInt (1000));
                     });
}

//==============================================================================
// Room link
void HollowAudioProcessorEditor::setStatus (const juce::String& text, bool ok)
{
    statusText = text;
    statusOk = ok;
    statusUntil = juce::Time::getMillisecondCounter() + 5000u;
    repaint (roomPanel.toNearestInt());
}

//==============================================================================
void HollowAudioProcessorEditor::timerCallback()
{
    proc.getView (view);
    presetBar.setState (proc.getPresetIndex(), proc.presetIsEdited());
    if (presetBar.overrideName != proc.editorState.userPreset) { presetBar.overrideName = proc.editorState.userPreset; presetBar.repaint(); }
    undo.tick();
    if (auto* l = proc.roomLink()) { const juce::String t = "ROOM LINK: " + l->label(); if (linkButton.getButtonText() != t) linkButton.setButtonText (t); }
    undoButton.setEnabled (undo.canUndo());
    redoButton.setEnabled (undo.canRedo());
    const bool stereoOut = proc.outputChannels() == 2;
    sPreview.setEnabled (! stereoOut);
    sPreview.setAlpha (stereoOut ? 0.5f : 1.0f);

    // the chamber controls are inactive while the chamber is off: dimmed to 42 % with the reason in the value slot
    const bool ch = proc.raw (hp::ChamberOn) > 0.5f;
    const juce::String why = ch ? juce::String() : "CHAMBER ON is Off";
    for (auto* s : { &mCSize, &mCDecay, &mDoorway, &mCLevel })
        s->setReason (why, ! ch);
    chamberMat.setReason (why, ! ch);
    sSource.setReason (why, ! ch);
    chamberMat.setEnabled (ch);
    const bool open = proc.raw (hp::Openness) > 0.0f;
    mOutLevel.setReason (open ? juce::String() : "OPENNESS is 0", ! open);

    if (statusText.isNotEmpty() && juce::Time::getMillisecondCounter() > statusUntil)
    {
        statusText.clear();
        repaint (roomPanel.toNearestInt());
    }

    // repaint only what changed: the graphs depend on the parameters and the model (the View), and the speaker view also on the meters
    std::array<float, hp::Count> now {};
    for (int i = 0; i < hp::Count; ++i) now[(size_t) i] = proc.raw (i);
    hollow::View key = view;
    std::fill (std::begin (key.outPeakDb), std::end (key.outPeakDb), 0.0f);
    const bool modelChanged = ! haveShown || now != shownParams || std::memcmp (&key, &shownKey, sizeof key) != 0;
    const bool peaksChanged = ! haveShown || std::memcmp (view.outPeakDb, shownPeaks, sizeof shownPeaks) != 0;
    haveShown = true;
    shownParams = now; shownKey = key; std::memcpy (shownPeaks, view.outPeakDb, sizeof shownPeaks);
    if (modelChanged)
    {
        edc.repaint();
        sketch.repaint();
        rt.repaint();
        repaint (openPanel.toNearestInt());    // live open-area readout
        repaint (anisoPanel.toNearestInt());   // live axis shares
    }
    if (modelChanged || peaksChanged) spk.repaint();
}

void HollowAudioProcessorEditor::styleChanged()
{
    fab::applyStyle();
    repaint();
    for (auto* c : getChildren())
        c->repaint();
}

void HollowAudioProcessorEditor::pickAllWalls()
{
    juce::PopupMenu m;
    for (int i = 0; i < hollow::Engine::numMaterials(); ++i) m.addItem (i + 1, hollow::Engine::materialName (i));
    m.setLookAndFeel (&fab::lnf());   // the menu takes the window's look (a menu has none of its own)
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&allWallsButton),
                     [safe = juce::Component::SafePointer<HollowAudioProcessorEditor> (this)] (int r)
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

void HollowAudioProcessorEditor::resized()
{
    ambient.setBounds (getLocalBounds());
    // bottom strip
    {
        const float cell = stripRect.getWidth() / (float) kStripKnobs;
        FabKnob* knobs[kStripKnobs] = { &kPre, &kOnset, &kTail, &kDecay, &kBright, &kEndless, &kLow, &kHigh, &kMix, &kOut };
        for (int i = 0; i < kStripKnobs; ++i)
            knobs[i]->setBounds ((int) std::round (stripRect.getX() + cell * (float) i), (int) stripRect.getY() + 34,
                                 (int) std::round (cell) - 1, (int) std::round (120.0f * kKnobScale));
    }

    edc.setBounds (edcRect);
    sketch.setBounds (sketchRect);
    rt.setBounds (rtRect);
    spk.setBounds (spkRect);

    // header (a 48 px bar of 32 px controls)
    presetBar.setBounds (160, 8, 250, kCtl);
    helpButton.setBounds (418, 8, kCtl, kCtl);
    undoButton.setBounds (458, 8, 38, kCtl);
    redoButton.setBounds (500, 8, 38, kCtl);
    optionsButton.setBounds (550, 8, 90, kCtl);
    licenseButton.setBounds (648, 8, 100, kCtl);   // (was on top of OPTIONS)
    styleSwitch.setBounds (kW - kIn - 150, 8, 150, kCtl);

    // room panel
    {
        const int x = (int) roomPanel.getX() + 12, y = (int) roomPanel.getY();
        mW.setBounds (x, y + 26, 128, kCtl);       mD.setBounds (x + 140, y + 26, 128, kCtl);
        mH.setBounds (x, y + 62, 128, kCtl);       mSize.setBounds (x + 140, y + 62, 128, kCtl);
        allWallsButton.setBounds (x + 92, y + 98, 176, kCtl);
        for (int i = 0; i < 6; ++i)
            mats[i]->setBounds (x + (i % 3) * 92, y + 134 + (i / 3) * 40, 88, 36);
        linkButton.setBounds (x, y + 214, 268, kCtl);
        sNatural.setBounds (x, y + 250, 268, kCtl);
        sAuto.setBounds (x, y + 286, 268, kCtl);
        sAfter.setBounds (x, y + 322, 268, kCtl);
    }

    // coupled room
    {
        const int x = (int) couplePanel.getX(), y = (int) couplePanel.getY();
        sChamber.setBounds (x + 12, y + 26, 186, kCtl);
        sSource.setBounds (x + 12, y + 62, 186, kCtl);
        chamberMat.setBounds (x + 12, y + 98, 186, kCtl);
        mCSize.setBounds (x + 214, y + 26, 184, kCtl);   mCDecay.setBounds (x + 410, y + 26, 184, kCtl);
        mDoorway.setBounds (x + 214, y + 66, 184, kCtl); mCLevel.setBounds (x + 410, y + 66, 184, kCtl);
    }

    // openings
    {
        const int x = (int) openPanel.getX(), y = (int) openPanel.getY();
        kOpen.setBounds (x + 6, y + 30, 104, 120);
        outsideType.setBounds (x + 118, y + 30, 150, kCtl);
        mOpenSpeed.setBounds (x + 118, y + 72, 150, kCtl);
        mOutLevel.setBounds (x + 118, y + 108, 150, kCtl);
        mChar.setBounds (x + 8, y + 178, 260, kCtl);
    }

    kAxis.setBounds ((int) anisoPanel.getX() + 6, (int) anisoPanel.getY() + 30, 104, 120);
    mBass.setBounds ((int) anisoPanel.getX() + 8, (int) anisoPanel.getY() + 176, 180, kCtl);
    kOcc.setBounds ((int) occPanel.getX() + 8, (int) occPanel.getY() + 30, 104, 120);

    storeLink.setBounds (kIn, kH - kIn - kCtl, 240, kCtl);
    sPreview.setBounds (kW - kIn - 260, kH - kIn - kCtl, 260, kCtl);
}

void HollowAudioProcessorEditor::paint (juce::Graphics& g)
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
        grimoire::title (g, "Hol", "low", juce::Rectangle<float> (20.0f, 4.0f, 160.0f, 40.0f), 22.0f);
    }
    else
    {
        juce::AttributedString title;
        title.setJustification (juce::Justification::centredLeft);
        title.append ("HOL", fab::sans (15.0f, true), fab::text);
        title.append ("LOW", fab::sans (15.0f, true), fab::blue);
        title.draw (g, juce::Rectangle<float> (20.0f, 0.0f, 120.0f, 48.0f));
    }

    // ---------- Panels ----------
    auto panel = [&g] (juce::Rectangle<float> r, const char* name, juce::Colour col)
    {
        g.setColour (fab::strip);
        grimoire::fillBox (g, r, 10.0f);
        g.setColour (fab::border);
        grimoire::drawBox (g, r.reduced (0.5f), 10.0f, 1.0f);
        g.setColour (col.interpolatedWith (fab::dim, 0.35f));
        g.setFont (fab::caps (10.0f));
        g.drawText (name, juce::Rectangle<float> (r.getX() + 12.0f, r.getY() + 6.0f, r.getWidth() - 24.0f, 16.0f),
                    juce::Justification::centredLeft, false);
    };
    panel (roomPanel, "ROOM", fab::blue);
    panel (couplePanel, "COUPLED ROOM", fab::amber);
    panel (openPanel, "OPENINGS", fab::teal);
    panel (anisoPanel, "ANISOTROPY", fab::violet);
    panel (occPanel, "OCCUPANCY", fab::violet);

    g.setFont (fab::sans (10.0f));
    g.setColour (fab::dim);
    fab::fitText (g, "WALL MATERIALS", juce::Rectangle<float> (roomPanel.getX() + 12.0f, roomPanel.getY() + 104.0f, 84.0f, 14.0f),
                juce::Justification::centredLeft, 0.65f);

    if (statusText.isNotEmpty())
    {
        g.setColour (statusOk ? fab::teal : fab::amber);
        g.setFont (fab::sans (10.5f, true));
        g.drawText (statusText, juce::Rectangle<float> (roomPanel.getX() + 12.0f, roomPanel.getY() + 6.0f, roomPanel.getWidth() - 24.0f, 16.0f),
                    juce::Justification::centredRight, false);
    }
    g.setColour (fab::dim);
    g.setFont (fab::sans (10.0f));
    g.drawText ("a second room joined through a doorway: two decay slopes",
                juce::Rectangle<float> (couplePanel.getX() + 200.0f, couplePanel.getY() + 6.0f, 404.0f, 16.0f), juce::Justification::centredRight, false);

    // openings readout
    {
        const float x = openPanel.getX() + 118.0f, y = openPanel.getY() + 150.0f;
        g.setColour (fab::text);
        g.setFont (fab::sans (10.0f, true));
        fab::fitText (g, "open " + juce::String (view.openArea, 1) + " m2  (" + juce::String ((int) std::lround (view.eff_open * 100.0f)) + "% now)",
                    juce::Rectangle<float> (x, y, 152.0f, 14.0f), juce::Justification::centredLeft);
    }

    // anisotropy readout
    {
        const float x = anisoPanel.getX() + 114.0f, y = anisoPanel.getY() + 38.0f;
        g.setColour (fab::dim);
        g.setFont (fab::sans (9.0f));
        fab::fitText (g, "share of the tail", juce::Rectangle<float> (x, y, 78.0f, 12.0f), juce::Justification::centredLeft);
        const char* names[3] = { "X  W-E", "Y  N-S", "Z  up", };
        for (int i = 0; i < 3; ++i)
        {
            g.setColour (fab::text);
            g.setFont (fab::sans (10.0f, true));
            fab::fitText (g, juce::String (names[i]) + "  " + juce::String ((int) std::lround (view.axisWeight[i] * 100.0f)) + "%",
                        juce::Rectangle<float> (x, y + 18.0f + 15.0f * (float) i, 80.0f, 14.0f), juce::Justification::centredLeft);
        }
        g.setColour (fab::dim);
        g.setFont (fab::sans (9.0f));
        g.drawFittedText ("0 = even room. More: each axis rings alone.",
                          juce::Rectangle<float> (x, y + 64.0f, 78.0f, 46.0f).toNearestInt(), juce::Justification::topLeft, 4, 0.9f);
    }

    // ---------- Bottom strip ----------
    g.setColour (fab::strip);
    grimoire::fillBox (g, stripRect, 10.0f);
    g.setColour (fab::border);
    grimoire::drawBox (g, stripRect.reduced (0.5f), 10.0f, 1.0f);

    struct Section { const char* name; int start; int count; juce::Colour col; };
    const Section sections[] = { { "TIMING", 0, 2, fab::blue }, { "TAIL", 2, 2, fab::teal }, { "DECAY SHAPE", 4, 4, fab::violet }, { "OUTPUT", 8, 2, fab::amber } };
    const float cell = stripRect.getWidth() / (float) kStripKnobs;
    for (const auto& s : sections)
    {
        const float x0 = stripRect.getX() + cell * (float) s.start + 8.0f;
        const float x1 = stripRect.getX() + cell * (float) (s.start + s.count) - 8.0f;
        g.setColour (s.col.interpolatedWith (fab::dim, 0.35f));
        g.setFont (fab::caps (9.0f));
        juce::String title = s.name;
        if (s.start == 0 && proc.raw (hp::AutoTiming) > 0.5f)   // 2026-12-14: under Auto Timing the two dials are multipliers, so say the real times
            title = "TIMING  AUTO " + juce::String (juce::roundToInt (view.preDelayMsEff)) + " / " + juce::String (juce::roundToInt (view.onsetMsEff)) + " MS";
        g.drawText (title, juce::Rectangle<float> (x0, stripRect.getY() + 8.0f, x1 - x0, 16.0f), juce::Justification::centred, false);
        g.setColour (s.col.interpolatedWith (fab::strip, 0.62f));
        g.fillRect (x0, stripRect.getY() + 26.0f, x1 - x0, 1.0f);
    }

    grimoire::credit (g, juce::Rectangle<float> (280.0f, stripRect.getBottom() + 18.0f, (float) kW - 560.0f, 16.0f),
                      fab::dim.withAlpha (0.8f), juce::Justification::centred);
}
