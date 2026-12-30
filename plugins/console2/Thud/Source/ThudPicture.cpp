#include "ThudEditor.h"
#include <algorithm>
#include <cmath>

// MAIN's picture of the next hit or whoosh, one colour a layer, and the card with each layer's dials (1.18.0). What it draws comes from ThudGraph.h, which uses
// the engine's own scaleOf and twoStage. Every drag starts from the settings at the press and adds the pointer's travel, as the thump's graph does.

using namespace thd;
using namespace sk::con;
namespace gr = thd::graph;

namespace
{
    const char* const kNames[gr::kLayers] = { "THUMP", "SLOW", "RUMBLE", "SHOCKS", "WIND", "PUSH" };
    juce::Colour ink (int layer)
    {
        switch (layer)
        {
            case gr::lSlow:   return juce::Colour (0xffd6be96);
            case gr::lRumble: return juce::Colour (0xffc85a40);
            case gr::lShocks: return juce::Colour (0xfff2ead8);
            case gr::lWind:   return juce::Colour (0xff9ab4c2);
            case gr::lPush:   return juce::Colour (0xff8d86c9);
            default:          return juce::Colour (0xffe89a62);
        }
    }
    int levelOf (int layer) { static const int p[gr::kLayers] = { pLevel, pSlowLv, pRumbleLv, pShockLv, pWindLv, pPushLv }; return p[layer]; }
    // a rough edge that stays where it is: one value a pixel, the same at every drawing
    float grain (int i, int layer) { uint32_t h = (uint32_t) (i * 374761393) ^ (uint32_t) (layer * 668265263); h = (h ^ (h >> 13)) * 1274126177u; return (float) ((h ^ (h >> 16)) & 1023u) / 1023.0f; }
}

big::Set ThudConsole::liveBig() const
{
    big::Set b; b.size = live (pSize) * 0.01; b.tail = live (pTail); b.over = live (pBigOver); b.slow = live (pSlowLv) * 0.01; b.speed = live (pSlowSpeed); b.tone = live (pSlowTone);
    b.late = live (pLate) * 0.001; b.wide = live (pWide) * 0.01; b.rumble = live (pRumbleLv) * 0.01; b.rumbleHz = live (pRumbleHz); b.uneven = live (pUneven) * 0.01;
    b.shocks = live (pShockLv) * 0.01; b.many = live (pShockMany) * 0.01; b.ring = live (pRingLv) * 0.01; b.wind = live (pWindLv) * 0.01; b.windLo = live (pWindLo); b.windHi = live (pWindHi);
    b.gust = live (pGust) * 0.01; b.fall = live (pWindFall) * 0.001; b.push = live (pPushLv) * 0.01; b.windup = live (pWindup) * 0.001;
    return b;
}

// the hit, or the whoosh: in Whoosh + Impact the open tab says which
bool ThudConsole::whooshPicture() const { const int m = juce::roundToInt (typed.getParam (pMode)); return m == 1 || (m == 2 && layerSel >= gr::lWind); }
// is this layer part of the mode on show?
bool ThudConsole::layerUsed (int layer) const
{
    const int m = juce::roundToInt (typed.getParam (pMode));
    if (layer == gr::lThump || layer == gr::lSlow) return true;
    return layer >= gr::lWind ? (m >= 1 || (layer == gr::lWind && typed.getParam (pWindup) > 0.0f)) : m != 1;
}

ThudConsole::PGeom ThudConsole::picGeom (juce::Rectangle<float> r) const
{
    PGeom p; p.q = gr::thump (liveSet()); p.ax = gr::kHitAxis;
    p.a = r.withTrimmedTop (24.0f).withTrimmedBottom (14.0f).reduced (10.0f, 0.0f);
    p.wave = p.a.withTrimmedTop (18.0f).withHeight (p.a.getHeight() * 0.60f);
    p.lane = p.a.withTop (p.wave.getBottom() + 8.0f).withTrimmedBottom (5.0f);
    return p;
}

// the names along the top, each near where its layer is loudest
juce::Rectangle<float> ThudConsole::nameBox (const PGeom& p, int layer) const
{
    static const double tHit[gr::kLayers] = { 0.012, 0.075, 1.3, 0.36, -0.5, -9.0 }, tWhoosh[gr::kLayers] = { 0.5, 1.2, -9.0, -9.0, 1.9, 2.6 };
    const double t = (whooshPicture() ? tWhoosh : tHit)[layer]; if (t < -5.0) return {};
    const float x = whooshPicture() ? p.a.getX() + p.a.getWidth() * (float) (t / gr::kSwing) : p.xOf (t);
    return juce::Rectangle<float> (56.0f, 14.0f).withCentre ({ x, p.a.getY() + 9.0f });
}

// how high a layer stands at this time, 0..1
float ThudConsole::layerHeight (int layer, double t, const big::Eff& e, const big::Set& s) const
{
    if (whooshPicture())
    {
        const double sp = gr::speedAt (t, s.fall);
        switch (layer)
        {
            case gr::lThump: return (float) gr::soft (0.36 * live (pHeldLv) * 0.01 * std::pow (sp, 1.5));
            case gr::lSlow:  return (float) gr::airAt (e, sp);
            case gr::lWind:  return (float) gr::windAt (e, sp);
            case gr::lPush:  return (float) gr::pushAt (e, sp);
            default:         return 0.0f;
        }
    }
    switch (layer)
    {
        case gr::lThump: { const auto q = gr::thump (liveSet()); return t < 0.0 ? 0.0f : (float) (std::min (1.0, t / std::max (1.0e-4, q.att)) * std::exp (-6.9 * std::max (0.0, t - q.att) / std::max (0.02, q.len))); }
        case gr::lSlow:   return (float) gr::slowAt (e, t);
        case gr::lRumble: return (float) gr::rumbleAt (e, t);
        case gr::lWind:   return (float) gr::windupAt (e, s, t);
        default:          return 0.0f;
    }
}

std::vector<ThudConsole::Dot> ThudConsole::pictureDots (juce::Rectangle<float> r) const
{
    std::vector<Dot> d; const auto p = picGeom (r); const auto s = liveBig(); const auto e = big::scaleOf (s);
    if (whooshPicture())
    {
        if (sizeOff()) return d;
        d.push_back ({ hFall, { p.a.getX() + p.a.getWidth() * (float) gr::fallX (s.fall), p.wave.getCentreY() } });
        d.push_back ({ hLow,  { p.a.getX() + 10.0f, p.lane.getBottom() - p.lane.getHeight() * (float) gr::windY (e.windLo) } });
        d.push_back ({ hHigh, { p.a.getX() + p.a.getWidth() * (float) (gr::kPeak / gr::kSwing), p.lane.getBottom() - p.lane.getHeight() * (float) gr::windY (e.windHi) } });
        return d;
    }
    if (! sizeOff())
    {
        d.push_back ({ hWindup, { p.xOf (-s.windup), p.wave.getCentreY() } });
        d.push_back ({ hTail, { p.xOf (e.tail), p.wave.getBottom() - 8.0f } });
    }
    for (int h = 3; h >= 0; --h) d.push_back ({ h, p.handle (h) });
    return d;
}

void ThudConsole::drawPicture (juce::Graphics& g, juce::Rectangle<float> r, const Grab& grab)
{
    using namespace sk::game;
    const bool wh = whooshPicture(); const auto p = picGeom (r); const auto a = p.a; const auto s = liveBig(); const auto e = big::scaleOf (s);
    title (g, r, wh ? "THE NEXT WHOOSH" : "THE NEXT HIT");
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (a, 3.0f);
    const float mid = p.wave.getCentreY(), half = p.wave.getHeight() * 0.5f, W = a.getWidth();
    auto xAt = [&] (double t) { return wh ? a.getX() + W * (float) (t / gr::kSwing) : p.xOf (t); };
    auto tAt = [&] (float x) { const double u = (x - a.getX()) / W; return wh ? u * gr::kSwing : gr::tOf (u, p.ax); };
    // the time axis
    struct Mark { double t; const char* nm; };
    static const Mark hit[] = { { -0.5, "BEFORE" }, { 0.0, "HIT" }, { 0.05, "50 MS" }, { 0.1, "100" }, { 0.25, "250" }, { 0.5, "500" }, { 1.0, "1 S" }, { 2.0, "2 S" }, { 4.0, "4 S" }, { 8.0, "8 S" } };
    static const Mark swing[] = { { 0.5, "0.5 S" }, { 1.0, "1 S" }, { 1.5, "1.5" }, { 2.0, "2 S" }, { 2.5, "2.5" }, { 3.0, "3 S" }, { 3.5, "3.5" } };
    g.setFont (mono (7.5f));
    auto mark = [&] (const Mark& m)
    {
        const float x = xAt (m.t);
        if (m.t >= 0.0) { g.setColour (kTextDim.withAlpha (m.t == 0.0 ? 0.55f : 0.16f)); g.fillRect (x, a.getY() + 17.0f, 1.0f, a.getHeight() - 17.0f); }
        g.setColour (kTextDim.withAlpha (0.85f)); g.drawText (m.nm, juce::Rectangle<float> (x - 22.0f, a.getBottom() + 1.0f, 44.0f, 11.0f), juce::Justification::centred, false);
    };
    if (wh) for (const auto& m : swing) mark (m); else for (const auto& m : hit) mark (m);
    g.setColour (kTextDim.withAlpha (0.22f)); g.fillRect (a.getX(), p.lane.getY() - 4.0f, W, 1.0f);

    const int over = grab.dragging ? grab.handle : (grab.inside ? grab.hover : -1), overLayer = over >= hName ? over - hName : (over >= hLayer ? over - hLayer : -1);
    auto shown = [&] (int l, float base) { return juce::jlimit (0.0f, 1.0f, base + (l == overLayer ? 0.22f : 0.0f) + (l == layerSel ? 0.08f : 0.0f)); };
    // a layer as a body around the middle line, its edge as rough as it sounds
    auto body = [&] (int l, float rough, float alpha, float x0, float x1)
    {
        juce::Path top; std::vector<juce::Point<float>> under; bool any = false;
        const int n = (int) ((x1 - x0) / 1.5f);
        for (int i = 0; i <= n; ++i)
        {
            const float x = x0 + (x1 - x0) * (float) i / (float) n, v = layerHeight (l, tAt (x), e, s), h = half * v * (1.0f - rough * grain (i, l));
            any |= v > 0.004f; if (i == 0) top.startNewSubPath (x, mid - h); else top.lineTo (x, mid - h); under.push_back ({ x, mid + h });
        }
        if (! any) return;
        for (auto it = under.rbegin(); it != under.rend(); ++it) top.lineTo (*it);
        top.closeSubPath(); g.setColour (ink (l).withAlpha (shown (l, alpha))); g.fillPath (top);
    };
    juce::Path wave, env, sweep;
    if (wh)
    {
        body (gr::lWind, 0.25f + 0.55f * (float) s.gust, 0.42f, a.getX(), a.getRight()); body (gr::lSlow, 0.35f, 0.50f, a.getX(), a.getRight()); body (gr::lPush, 0.15f, 0.62f, a.getX(), a.getRight());
        // the note the whoosh holds: a line, not a body
        juce::Path n1, n2; for (int i = 0; i <= 200; ++i) { const float x = a.getX() + W * (float) i / 200.0f, h = half * layerHeight (gr::lThump, tAt (x), e, s); if (i == 0) { n1.startNewSubPath (x, mid - h); n2.startNewSubPath (x, mid + h); } else { n1.lineTo (x, mid - h); n2.lineTo (x, mid + h); } }
        g.setColour (ink (gr::lThump).withAlpha (shown (gr::lThump, 0.75f))); g.strokePath (n1, juce::PathStrokeType (1.4f)); g.strokePath (n2, juce::PathStrokeType (1.4f));
        // the lane: how bright the wind is as it speeds up
        if (e.wind > 0.0)
        {
            juce::Path c; for (int i = 0; i <= 200; ++i) { const float x = a.getX() + W * (float) i / 200.0f; const double hz = e.windLo * std::pow (e.windHi / e.windLo, gr::speedAt (tAt (x), s.fall)); const float y = p.lane.getBottom() - p.lane.getHeight() * (float) gr::windY (hz); if (i == 0) c.startNewSubPath (x, y); else c.lineTo (x, y); }
            g.setColour (ink (gr::lWind)); g.strokePath (c, juce::PathStrokeType (1.6f));
            g.setColour (kTextDim); g.setFont (mono (7.5f)); g.drawText ("THE WIND'S COLOUR", p.lane.reduced (6.0f, 0.0f).withHeight (11.0f), juce::Justification::topRight, false);
        }
    }
    else
    {
        body (gr::lWind, 0.25f + 0.55f * (float) s.gust, 0.45f, a.getX(), xAt (0.0));
        const float x0 = xAt (0.0);
        body (gr::lRumble, 0.15f + 0.6f * (float) s.uneven, 0.62f, x0, a.getRight()); body (gr::lSlow, 0.30f, 0.52f, x0, a.getRight());
        thumpPaths (p, wave, env, sweep);
        g.setColour (kLit.withAlpha (0.4f)); g.strokePath (env, juce::PathStrokeType (1.0f));
        if (e.ring > 0.0)                                                                    // Ring: the thump's note, hanging on
        {
            juce::Path rg; for (int i = 0; i <= 160; ++i) { const float x = x0 + (a.getRight() - x0) * (float) i / 160.0f, h = half * (float) gr::ringAt (e, tAt (x)); if (i == 0) rg.startNewSubPath (x, mid - h); else rg.lineTo (x, mid - h); }
            g.setColour (kLit.withAlpha (0.65f)); const float dash[2] = { 3.0f, 3.0f }; juce::Path d; juce::PathStrokeType (1.2f).createDashedStroke (d, rg, dash, 2); g.fillPath (d);
        }
        g.setColour (kLit.withAlpha (layerSel == gr::lThump || overLayer == gr::lThump ? 1.0f : 0.85f)); g.strokePath (wave, juce::PathStrokeType (1.4f));
        gr::Shock k[64]; const int n = gr::shocksOf (e, s, k, 64);
        g.setColour (ink (gr::lShocks).withAlpha (shown (gr::lShocks, 0.75f)));
        for (int i = 0; i < n; ++i) { const float x = xAt (k[i].t), h = half * (float) k[i].a; g.fillRect (x - 0.8f, mid - h, 1.6f, h * 2.0f); g.fillEllipse (x - 2.2f, mid - h - 2.2f, 4.4f, 4.4f); }
        if (! sizeOff()) { const float x = xAt (e.tail); g.setColour (kTextDim.withAlpha (0.6f)); g.fillRect (x - 0.5f, mid, 1.0f, half - 8.0f); g.setFont (mono (7.5f)); g.drawText ("TAIL", juce::Rectangle<float> (x - 44.0f, mid + half - 14.0f, 34.0f, 12.0f), juce::Justification::centredRight, false); }
        g.setColour (kText.withAlpha (0.85f)); g.strokePath (sweep, juce::PathStrokeType (1.6f));
        g.setColour (kTextDim); g.setFont (mono (7.5f)); g.drawText ("PITCH", p.lane.withRight (x0 - 4.0f), juce::Justification::centredRight, false);
        if (! rings.empty()) { const double age = (double) now() - rings.back().t0; if (age >= 0.0 && age < std::max (1.0, e.tail)) { g.setColour (kText.withAlpha (0.5f)); g.fillRect (xAt (age), a.getY() + 17.0f, 1.2f, a.getHeight() - 17.0f); } }   // where the last hit is now
    }
    // the names, each in its layer's colour; the open one is underlined
    for (int l = 0; l < gr::kLayers; ++l)
    {
        const auto b = nameBox (p, l); if (b.isEmpty() || (l != gr::lThump && sizeOff()) || (! wh && l == gr::lWind && s.windup <= 0.0)) continue;
        const bool lit = l == layerSel || l == overLayer; g.setColour (ink (l).withAlpha (lit ? 1.0f : 0.8f)); g.setFont (mono (8.0f, true));
        g.drawText (l == gr::lWind && ! wh ? "WIND-UP" : (l == gr::lThump && wh ? "NOTE" : kNames[l]), b, juce::Justification::centred, false);
        if (l == layerSel) g.fillRect (b.getX() + 10.0f, b.getBottom() - 1.0f, b.getWidth() - 20.0f, 1.2f);
    }
    // the title's line: what the pointer is on, else the hit in short
    juce::String t; bool lit = true;
    auto val = [this] (int prm) { return juce::String (typed.info (prm).name).toUpperCase() + " " + skc::formatValue (typed.info (prm), live (prm)).toUpperCase(); };
    if (over >= 0 && over != hLayer + gr::kLayers) { const int prm = picturePrm (over, r); if (prm >= 0) t = val (prm); }
    if (t.isEmpty()) { lit = false; t = sizeOff() ? juce::String ("TURN SIZE UP FOR THE BIG LAYERS") : wh ? val (pWindFall) : juce::String (p.q.f0, 1) + " HZ . TAIL " + juce::String (e.tail, 1) + " S"; }
    g.setColour (lit ? kText : kTextDim); g.setFont (mono (lit ? 10.0f : 8.5f, lit)); g.drawText (t, r.withHeight (20.0f).withTrimmedRight (10.0f), juce::Justification::centredRight, false);
    if (haveView && std::max (view.thump, view.swell) > 0.02f) { g.setColour (kLit); g.fillEllipse (r.getX() + (wh ? 134.0f : 112.0f), r.getY() + 7.5f, 5.0f, 5.0f); }
}

//==============================================================================
// the mouse: a dot, a name, or the layer whose edge is nearest
int ThudConsole::pictureHit (juce::Point<float> p, juce::Rectangle<float> r, juce::MouseCursor::StandardCursorType& cur) const
{
    int best = -1; float bd = 14.0f;
    for (const auto& d : pictureDots (r)) { const float q = p.getDistanceFrom (d.at); if (q <= bd) { bd = q; best = d.h; } }
    if (best >= 0) { cur = best == 1 || best == 2 || best == hLow || best == hHigh ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::LeftRightResizeCursor; return best; }
    const auto pg = picGeom (r); const auto s = liveBig(); const auto e = big::scaleOf (s); const bool wh = whooshPicture();
    for (int l = 0; l < gr::kLayers; ++l) if (nameBox (pg, l).contains (p) && (l == gr::lThump || ! sizeOff()) && (wh || l != gr::lWind || s.windup > 0.0)) { cur = juce::MouseCursor::PointingHandCursor; return hName + l; }
    if (! pg.wave.expanded (0.0f, 4.0f).contains (p)) return -1;
    const float half = pg.wave.getHeight() * 0.5f, dy = std::abs (p.y - pg.wave.getCentreY()); const double u = (p.x - pg.a.getX()) / pg.a.getWidth(), t = wh ? u * gr::kSwing : gr::tOf (u, pg.ax);
    if (! wh) { gr::Shock k[64]; const int n = gr::shocksOf (e, s, k, 64); for (int i = 0; i < n; ++i) if (std::abs (pg.xOf (k[i].t) - p.x) < 4.0f && dy <= half * (float) k[i].a + 4.0f) { cur = juce::MouseCursor::UpDownResizeCursor; return hLayer + gr::lShocks; } }
    bd = 1.0e9f;
    for (int l = 0; l < gr::kLayers; ++l)
    {
        const float h = half * layerHeight (l, t, e, s); if (h < 2.0f || dy > h + 6.0f) continue;
        if (h - dy < bd) { bd = std::abs (h - dy); best = hLayer + l; }
    }
    if (best >= 0) cur = juce::MouseCursor::UpDownResizeCursor;
    return best;
}

int ThudConsole::picturePrm (int h, juce::Rectangle<float>) const
{
    static const int own[9] = { pLength, pPitch, pDrop, pAttack, pWindup, pTail, pWindFall, pWindLo, pWindHi };
    if (h < 0) return -1;
    if (h < 9) return own[h];
    const int l = h >= hName ? h - hName : h - hLayer; if (l < 0 || l >= gr::kLayers) return -1;
    return l == gr::lThump && whooshPicture() ? (int) pHeldLv : levelOf (l);
}

void ThudConsole::pictureDown (Grab& g, juce::Point<float> p)
{
    const int h = g.handle; g.last = p; g.travel = {}; g.at = liveSet(); g.atBig = liveBig();
    const int prm = picturePrm (h, {}); g.v0 = prm >= 0 ? live (prm) : 0.0f;
    int l = h >= hName ? h - hName : (h >= hLayer ? h - hLayer : (h <= 3 ? (int) gr::lThump : (h >= hFall ? (int) gr::lWind : (h == hTail ? (layerSel >= gr::lSlow && layerSel <= gr::lShocks ? layerSel : (int) gr::lSlow) : -1))));
    if (l == gr::lWind && ! whooshPicture()) l = -1;                                        // the Wind-up's own strip: opening Wind here would swap the picture under the hand
    if (l >= 0) pickLayer (l);
}

void ThudConsole::pictureDrag (Grab& g, juce::Rectangle<float> r)
{
    const auto p = picGeom (r); const double dx = g.travel.x / std::max (1.0f, p.a.getWidth()), dy = -g.travel.y / std::max (1.0f, p.lane.getHeight());
    const int h = g.handle, prm = picturePrm (h, r); if (prm < 0) return;
    if (h <= 3) { gsetLive (prm, (float) gr::dragged (h, g.at, dx, dy, p.ax)); return; }
    switch (h)
    {
        case hWindup: gsetLive (prm, (float) (1000.0 * std::max (0.0, g.atBig.windup - dx / p.ax.zero * gr::kBefore))); return;
        case hTail:
        {   // the dot stands where the tail ends at this Size: take the Size out again
            const double z = std::max (0.05, g.atBig.size), t = gr::tOf (gr::xOf (big::scaleOf (g.atBig).tail, p.ax) + dx, p.ax), q = std::max (0.05, t);
            gsetLive (prm, (float) (q <= 0.6 ? q : 0.6 * std::pow (q / 0.6, 1.0 / z))); return;
        }
        case hFall: gsetLive (prm, (float) (1000.0 * gr::fallOf (gr::fallX (g.atBig.fall) + dx))); return;
        case hLow: case hHigh: gsetLive (prm, g.v0 * (float) std::pow (gr::kWindHigh / gr::kWindLow, dy)); return;
        default: break;
    }
    if (h >= hName) return;                                                                  // a name only opens its dials
    const auto& pi = typed.info (prm);
    gsetLive (prm, g.v0 - g.travel.y / std::max (1.0f, p.wave.getHeight() * 0.5f) * (pi.hi - pi.lo));
}

//==============================================================================
// THE LAYERS: a tab for each, a bar under it for its level, and the open one's dials with a line on what it is
void ThudConsole::pickLayer (int layer)
{
    layerSel = juce::jlimit (0, gr::kLayers - 1, layer);
    for (int i = 0; i < gr::kLayers; ++i) layerTabs[(size_t) i].setVisible (i == layerSel);
    for (auto* k : layerKeys) if (k != nullptr) k->repaint();
    layerPane.repaint(); if (mPrev != nullptr) mPrev->repaintUnder();
}

void ThudConsole::layerCard (juce::Rectangle<int> r)
{
    panel (r.toFloat());                                                                   // the tabs are its heading
    static const char* const tips[gr::kLayers] = {
        "Thump: the tuned low note under every hit. In Whoosh it is the note the whoosh holds.",
        "Slow: your own sound again, at a fraction of its speed. It is what makes a hit read as big.",
        "Rumble: uneven ground noise that rolls on after the hit.",
        "Shocks: the hit again and again, slower and duller by chance, thinning out: debris and aftershocks.",
        "Wind: torn air that brightens and grows as your sound speeds up. With Wind-up it also rises into a hit.",
        "Push: the shove of air under a whoosh, and the note the whoosh holds." };
    const int kw = 46, x0 = r.getX() + 9;
    for (int i = 0; i < gr::kLayers; ++i)
        layerKeys[(size_t) i] = key (kNames[i], { x0 + i * (kw + 1), r.getY() + 8, kw, 22 }, 8.5f, [this, i] { return layerSel == i; }, [this, i] { pickLayer (i); }, tips[i]);

    const juce::Rectangle<int> pr (r.getX() + 4, r.getY() + 31, r.getWidth() - 8, r.getHeight() - 34);
    layerPane.setBounds (pr); addAndMakeVisible (layerPane); reg (layerPane);
    layerPane.draw = [this, x0, kw, pr] (juce::Graphics& g)
    {
        for (int i = 0; i < gr::kLayers; ++i)                                              // the levels, each in its layer's colour
        {
            const auto b = juce::Rectangle<float> ((float) (x0 - pr.getX() + i * (kw + 1)) + 3.0f, 1.0f, (float) kw - 6.0f, 3.0f);
            const int prm = i == gr::lThump && impactOff_() ? (int) pHeldLv : levelOf (i); const auto& pi = typed.info (prm);
            g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (b, 1.5f);
            if (! layerUsed (i) || (i != gr::lThump && sizeOff())) continue;
            g.setColour (ink (i)); g.fillRoundedRectangle (b.withWidth (b.getWidth() * juce::jlimit (0.0f, 1.0f, (live (prm) - pi.lo) / (pi.hi - pi.lo))), 1.5f);
        }
        if (layerSaid.isNotEmpty())
        {
            const auto t = juce::Rectangle<float> (12.0f, 96.0f, (float) pr.getWidth() - 24.0f, 50.0f);
            g.setColour (sk::con::dark ? sk::slate::dim : kInk.withAlpha (0.85f)); g.setFont (sk::slate::bookItalic (12.5f));
            g.drawFittedText (layerSaid, t.toNearestInt(), juce::Justification::topLeft, 3, 1.0f);
        }
    };
    for (auto& t : layerTabs) { t.setBounds (0, 6, pr.getWidth(), pr.getHeight() - 6); layerPane.addChildComponent (t); }

    const int dw = 57, dh = 73;                                                                // Thump has two rows, the others one of larger dials and a line of words
    auto put = [&] (int tab, int row, int col, int prm, const char* nm, std::function<bool()> grey)
    {
        auto* x = dial (prm, nm, tab == gr::lThump ? juce::Rectangle<int> (1 + col * dw, row * (dh + 1), dw, dh) : tab == gr::lSlow ? juce::Rectangle<int> (3 + col * 47, 2, 47, 82) : juce::Rectangle<int> (1 + col * dw, 2, dw, 82)); if (grey) x->greyOn = std::move (grey);
        layerTabs[(size_t) tab].addAndMakeVisible (*x); return x;                          // in the tab's own pane, so it comes and goes with it
    };
    auto noHit = [this] { return impactOff_(); }; auto small = [this] { return sizeOff(); }; auto smallOrNoHit = [this] { return sizeOff() || impactOff_(); };
    auto smallOrNoSwing = [this] { return sizeOff() || juce::roundToInt (typed.getParam (pMode)) == 0; };
    auto noWind = [this] { return sizeOff() || (juce::roundToInt (typed.getParam (pMode)) == 0 && typed.getParam (pWindup) <= 0.0f); };
    put (gr::lThump, 0, 0, pPitch, "Pitch", {}); put (gr::lThump, 0, 1, pFine, "Fine", {}); put (gr::lThump, 0, 2, pSnap, "Snap", {}); put (gr::lThump, 0, 3, pWeight, "Weight", {}); put (gr::lThump, 0, 4, pHardHit, "Hard Hits", noHit);
    put (gr::lThump, 1, 0, pPunch, "Punch", noHit); put (gr::lThump, 1, 1, pDrop, "Drop", {}); put (gr::lThump, 1, 2, pAttack, "Attack", {}); put (gr::lThump, 1, 3, pLength, "Length", {});
    { auto* x = put (gr::lThump, 1, 4, pRingLv, "Ring", [this] { return ! impactOff_() && sizeOff(); }); x->altIndex = pHeldLv; x->altLabel = "Held Note"; x->altOn = noHit; }
    put (gr::lSlow, 0, 0, pSlowLv, "Level", small); put (gr::lSlow, 0, 1, pSlowSpeed, "Speed", small); put (gr::lSlow, 0, 2, pSlowTone, "Tone", smallOrNoHit); put (gr::lSlow, 0, 3, pTail, "Tail", smallOrNoHit); put (gr::lSlow, 0, 4, pWide, "Wide", small); put (gr::lSlow, 0, 5, pLate, "Late", smallOrNoHit);
    put (gr::lRumble, 0, 0, pRumbleLv, "Level", smallOrNoHit); put (gr::lRumble, 0, 1, pRumbleHz, "Pitch", smallOrNoHit); put (gr::lRumble, 0, 2, pUneven, "Uneven", smallOrNoHit); put (gr::lRumble, 0, 3, pTail, "Tail", smallOrNoHit);
    put (gr::lShocks, 0, 0, pShockLv, "Level", smallOrNoHit); put (gr::lShocks, 0, 1, pShockMany, "How Many", smallOrNoHit); put (gr::lShocks, 0, 2, pWide, "Wide", smallOrNoHit); put (gr::lShocks, 0, 3, pTail, "Tail", smallOrNoHit);
    put (gr::lWind, 0, 0, pWindLv, "Level", noWind); put (gr::lWind, 0, 1, pWindLo, "Low", noWind); put (gr::lWind, 0, 2, pWindHi, "High", noWind); put (gr::lWind, 0, 3, pGust, "Gusts", noWind); put (gr::lWind, 0, 4, pWindFall, "Fall", smallOrNoSwing);
    put (gr::lPush, 0, 0, pPushLv, "Level", smallOrNoSwing); put (gr::lPush, 0, 1, pHeldLv, "Held Note", [this] { return juce::roundToInt (typed.getParam (pMode)) == 0; });
    pickLayer (layerSel);
}

// follows the mode: a tab the new mode does not use gives way to one it does, and the line under the dials says what matters now
void ThudConsole::layerTick()
{
    const int m = juce::roundToInt (typed.getParam (pMode));
    if (m != layerMode)
    {
        const bool first = layerMode < 0; layerMode = m;
        if (m == 1 && (layerSel == gr::lRumble || layerSel == gr::lShocks || (! sizeOff() && ! first && layerSel == gr::lThump))) pickLayer (gr::lWind);
        else if (m == 1 && first && ! sizeOff()) pickLayer (gr::lWind);
        else if (m == 0 && layerSel >= gr::lWind) pickLayer (sizeOff() ? gr::lThump : gr::lSlow);
        layerPane.repaint();
    }
    const float speed = live (pSlowSpeed); juce::String t;
    if (layerSel != gr::lThump && sizeOff()) t = "Size is at 0, so this layer is silent. Turn Size up to hear it.";
    else if (! layerUsed (layerSel) && ! (layerSel == gr::lWind && m == 0)) t = m == 1 ? "A hit's layer: it plays in Impact and in Whoosh + Impact." : "A whoosh's layer: it plays in Whoosh and in Whoosh + Impact.";
    else switch (layerSel)
    {
        case gr::lSlow:   t = m == 1 ? juce::String ("Your whoosh's own air, played lower under it.") : "Your own hit, played at " + juce::String (juce::roundToInt (speed * 100.0f)) + " % of its speed: the big body."; break;
        case gr::lRumble: t = "Ground noise that rolls on for the length of Tail. Uneven makes it break and swell."; break;
        case gr::lShocks: t = "The hit again, slower and duller by chance, thinning out. They come in from Size 30 up."; break;
        case gr::lWind:   t = m == 0 && ! layerUsed (gr::lWind) ? "In Impact the wind plays only as a Wind-up: turn that dial up, and it rises into each hit." : m == 0 ? "The Wind-up is this wind, rising into each hit." : "Torn air made for your sound: it brightens from Low to High as yours speeds up."; break;
        case gr::lPush:   t = "The shove of air under the swing. Held Note is the steady tone Thud always had: at 0 only air is left."; break;
        default: break;
    }
    if (t != layerSaid) { layerSaid = t; layerPane.repaint(); }
    for (int i = 0; i < gr::kLayers; ++i)
    {
        auto* k = layerKeys[(size_t) i]; if (k == nullptr) continue;
        const float al = layerUsed (i) && (i == gr::lThump || ! sizeOff()) ? 1.0f : 0.5f; if (k->getAlpha() != al) k->setAlpha (al);
        const juce::String nm = i == gr::lThump && m == 1 ? "NOTE" : kNames[i]; if (k->text != nm) { k->text = nm; k->repaint(); }
    }
    if (++layerBeat % 6 == 0 && layerPane.isShowing()) layerPane.repaint (0, 0, layerPane.getWidth(), 6);   // the level bars
}
