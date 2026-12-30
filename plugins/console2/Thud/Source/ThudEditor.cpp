#include "ThudEditor.h"
#include "ThudAssets.h"
#include <algorithm>
#include <cmath>

using namespace thd;
using namespace sk::con;

juce::AudioProcessorEditor* ThudTraits::createEditor (sk::SkProcessorBase& p)
{
    sk::con::crt = true;
    setColours (juce::Colour (0xffe89a62), juce::Colour (0xffd0643a), juce::Colour (0xff1c110d), juce::Colour (0xfffbe8da), juce::Colour (0xffb08a76));
    skc::grimoireAccent() = { juce::Colour (0xffe89a62), juce::Colour (0xffffd2b0), juce::Colour (0xffd8d2c4), juce::Colour (0xffff8a4a) };
    auto content = std::make_unique<ThudConsole> (static_cast<ThudProcessor&> (p));
    return new sk::ui::ScaledEditor (p, std::move (content), ThudConsole::kW, ThudConsole::kH, 0.7f);
}

//==============================================================================
// the scrolling detector: the fast band envelope over the slow one, the threshold, a mark where each hit fired, the thump level under it
void ThudConsole::drawScope (juce::Graphics& g, juce::Rectangle<float> r, bool big)
{
    using namespace sk::game;
    title (g, r, typed.getParam (pMode) > 0.5f ? "WHOOSH RANGE" : "DETECTOR . 8 S");
    const auto a = scopeArea (r); juce::ignoreUnused (big);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (a, 3.0f);
    grid (g, a, 8, 4);
    const float lo = -72.0f, hi = 0.0f;
    auto yOf = [&] (float db) { return a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, (db - lo) / (hi - lo)); };
    const int n = (int) hist.size();
    if (n > 2)
    {
        const float dx = a.getWidth() / 240.0f;
        juce::Path pf, ps, pt, pth;
        for (int i = 0; i < n; ++i)
        {
            const float x = a.getRight() - dx * (float) (n - 1 - i);
            const auto& s = hist[(size_t) i];
            auto add = [&] (juce::Path& p, float y) { if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y); };
            add (pf, yOf (s.fast)); add (ps, yOf (s.slow)); add (pth, yOf (s.thr));
            const float th = a.getHeight() * 0.35f * juce::jlimit (0.0f, 1.0f, std::max (s.thump, s.swell));
            if (i == 0) pt.startNewSubPath (x, a.getBottom()); pt.lineTo (x, a.getBottom() - th);
        }
        pt.lineTo (a.getRight(), a.getBottom()); pt.closeSubPath();
        g.setColour (kLit.withAlpha (0.22f)); g.fillPath (pt);
        g.setColour (kTextDim.withAlpha (0.8f)); g.strokePath (ps, juce::PathStrokeType (1.2f));
        g.setColour (kText.withAlpha (0.7f)); g.strokePath (pth, juce::PathStrokeType (1.0f, juce::PathStrokeType::curved));
        g.setColour (kLit); g.strokePath (pf, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved));
        for (int i = 0; i < n; ++i)
            if (hist[(size_t) i].hit)
            {
                const float x = a.getRight() - dx * (float) (n - 1 - i);
                g.setColour (kText); g.drawVerticalLine ((int) x, a.getY(), a.getBottom());
                g.fillEllipse (x - 3.5f, a.getY() + 2.0f, 7.0f, 7.0f);
            }
    }
    // the Gate (the quietest hit taken) and, in the whoosh modes, Whoosh Floor and Top: dashed lines, dragged on the overlay
    auto dashed = [&] (float db, juce::Colour c) { const float y = yOf (db); g.setColour (c); for (float x = a.getX(); x < a.getRight(); x += 7.0f) g.fillRect (x, y, 3.5f, 1.0f); };
    dashed (typed.getParam (pGate), kTextDim.withAlpha (0.7f));
    if (typed.getParam (pMode) > 0.5f) { dashed (typed.getParam (pSwFloor), kLit.withAlpha (0.55f)); dashed (typed.getParam (pSwTop), kLit.withAlpha (0.9f)); }
    g.setColour (kTextDim); g.setFont (mono (8.0f));
    g.drawText ("0 DB", a.withHeight (11.0f).translated (3.0f, 1.0f), juce::Justification::topLeft, false);
    g.drawText ("-72", a.withTrimmedTop (a.getHeight() - 11.0f).translated (3.0f, -1.0f), juce::Justification::bottomLeft, false);
    g.setColour (kLit); g.drawText ("BAND", a.withTrimmedLeft (30.0f).withHeight (11.0f), juce::Justification::topLeft, false);
    g.setColour (kText); g.drawText ("THRESH", a.withTrimmedLeft (56.0f).withHeight (11.0f), juce::Justification::topLeft, false);
    g.setColour (kTextDim); g.drawText ("SLOW", a.withTrimmedLeft (96.0f).withHeight (11.0f), juce::Justification::topLeft, false);
}

// the thump itself on a graph's time axis: its waveform, the attack and decay over it, and its pitch in the lane
void ThudConsole::thumpPaths (const PGeom& pg, juce::Path& wave, juce::Path& env, juce::Path& sweep) const
{
    const auto a = pg.a;
    const double f0 = pg.q.f0, len = std::max (0.02, pg.q.len), drop = pg.q.drop, att = pg.q.att;
    const int shape = juce::roundToInt (live (pShape));
    const float pw = live (pPWidth) * 0.01f, det = live (pDetune), spr = live (pSawSpread) * 0.01f;
    const double dropT = std::max (len / 5.0, drop < 0.0 ? att * 0.5 : 0.0);
    const float mid = pg.wave.getCentreY(), amp = pg.wave.getHeight() * 0.5f;
    double ph = 0.0, ph2[3] = { 0.0, 0.31, 0.67 }, t0 = 0.0;
    const float x0 = pg.xOf (0.0), W0 = a.getRight() - x0; const int W = (int) W0, sub = 8, steps = W * sub;
    for (int i = 0; i <= steps; ++i)
    {
        const double t = thd::graph::tOf (pg.ax.zero + (1.0 - pg.ax.zero) * (double) i / (double) steps, pg.ax), dt = t - t0; t0 = t;
        const double f = f0 * std::pow (2.0, drop * std::exp (-t / dropT) / 12.0);
        const float ramp = t < att ? (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::pi * t / std::max (1.0e-4, att))) : 1.0f;
        const float e = ramp * (float) std::exp (-6.9078 * std::max (0.0, t - att) / len);
        ph += f * dt; ph -= std::floor (ph);
        const float p = (float) ph;
        float s = 0.0f;
        switch (shape)
        {
            case 0: s = std::sin (juce::MathConstants<float>::twoPi * p); break;
            case 1: s = p < 0.25f ? 4.0f * p : (p < 0.75f ? 2.0f - 4.0f * p : 4.0f * p - 4.0f); break;
            case 2: s = std::tanh (3.0f * std::sin (juce::MathConstants<float>::twoPi * p)) * 0.8f; break;
            case 3: { const float w = juce::jlimit (0.05f, 0.95f, pw); s = (p < w ? 1.0f : -1.0f) * 0.55f; s = std::tanh (1.6f * s) * 0.9f; break; }
            default:
            {
                float sum = 0.0f;
                for (int k = 0; k < 3; ++k)
                {
                    const double d = (double) (k - 1) * det * 0.0006 * spr * 4.0; ph2[k] += f * (1.0 + d) * dt; ph2[k] -= std::floor (ph2[k]);
                    sum += 2.0f * (float) ph2[k] - 1.0f;
                }
                s = sum / 3.0f * 0.85f; break;
            }
        }
        const float x = x0 + W0 * (float) i / (float) steps, y = mid - amp * e * s;
        if (i == 0) wave.startNewSubPath (x, y); else if (e > 0.002f || t < att || i == steps) wave.lineTo (x, i == steps ? mid : y);
        if ((i % sub) == 0)
        {
            const float ye = mid - amp * e, fy = pg.yOfF (f);
            if (i == 0) { env.startNewSubPath (x, ye); sweep.startNewSubPath (x, fy); } else { env.lineTo (x, ye); sweep.lineTo (x, fy); }
        }
    }
}

// the next thump: its waveform with the attack ramp and the decay, and in the lane under it its pitch, falling (or rising) into Pitch. The time axis is fixed.
void ThudConsole::drawPreview (juce::Graphics& g, juce::Rectangle<float> r, const Grab* gr)
{
    using namespace sk::game;
    title (g, r, "THE NEXT THUMP");
    const auto pg = pgeom (r);
    const auto a = pg.a;
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (a, 3.0f);
    // the axis: a line and a label at each time
    g.setFont (mono (7.5f));
    static const struct { double t; const char* nm; } marks[7] = { { 0.02, "20" }, { 0.05, "50" }, { 0.1, "100" }, { 0.25, "250" }, { 0.5, "500" }, { 1.0, "1 S" }, { 2.0, "2 S" } };
    for (const auto& m : marks)
    {
        const float x = pg.xOf (m.t);
        g.setColour (kTextDim.withAlpha (0.16f)); g.fillRect (x, a.getY(), 1.0f, a.getHeight());
        g.setColour (kTextDim.withAlpha (0.85f)); g.drawText (m.nm, juce::Rectangle<float> (x - 15.0f, a.getBottom() + 1.0f, 30.0f, 11.0f), juce::Justification::centred, false);
    }
    g.setColour (kTextDim.withAlpha (0.85f)); g.drawText ("MS", juce::Rectangle<float> (a.getX() - 2.0f, a.getBottom() + 1.0f, 16.0f, 11.0f), juce::Justification::centredLeft, false);
    g.setColour (kTextDim.withAlpha (0.22f)); g.fillRect (a.getX(), pg.lane.getY() - 5.0f, a.getWidth(), 1.0f);

    const double f0 = pg.q.f0, len = std::max (0.02, pg.q.len), drop = pg.q.drop, att = pg.q.att;
    juce::Path wave, env, sweep; thumpPaths (pg, wave, env, sweep);
    g.setColour (kLit.withAlpha (0.4f)); g.strokePath (env, juce::PathStrokeType (1.0f));
    g.setColour (kLit); g.strokePath (wave, juce::PathStrokeType (1.3f));
    g.setColour (kText.withAlpha (0.85f)); g.strokePath (sweep, juce::PathStrokeType (1.6f));
    // the values, beside the title and clear of the graph: all of them, or the one the pointer is on; a lamp while a thump plays
    const int lit = gr == nullptr ? -1 : (gr->dragging ? gr->handle : (gr->inside ? gr->hover : -1));
    const juce::String vals[4] = { "LENGTH " + juce::String (juce::roundToInt (len * 1000.0)) + " MS", juce::String (f0, 1) + " HZ", "DROP " + juce::String (drop, 1) + " ST", "ATTACK " + juce::String (juce::roundToInt (att * 1000.0)) + " MS" };
    const auto line = r.withHeight (20.0f).withTrimmedRight (14.0f);
    g.setColour (lit >= 0 ? kText : kTextDim); g.setFont (mono (lit >= 0 ? 10.0f : 8.5f, lit >= 0));
    g.drawText (lit >= 0 ? (lit == 1 ? "PITCH " + vals[1] : vals[lit]) : vals[1] + " . " + juce::String (juce::roundToInt (len * 1000.0)) + " MS . " + vals[2], line, juce::Justification::centredRight, false);
    if (haveView && view.thump > 0.02f) { g.setColour (kLit); g.fillEllipse (r.getX() + 124.0f, r.getY() + 7.5f, 5.0f, 5.0f); }
}

// 4 BLEND: the level in, the thump, how far Make Room turns the sound's own lows down, the level out and what the limiter takes off
void ThudConsole::drawBlend (juce::Graphics& g, juce::Rectangle<float> r)
{
    sk::game::title (g, r, "LEVELS");
    const auto a = r.reduced (8.0f, 26.0f).withTrimmedBottom (2.0f);
    const char* nm[5] = { "IN", "THUMP", "ROOM", "OUT", "LIM" };
    const float val[5] = { haveView ? view.inLevel : 0.0f, haveView ? std::max (view.thump, view.swell) : 0.0f, haveView ? view.duck : 0.0f,
                           haveView ? view.outLevel : 0.0f, haveView ? juce::jlimit (0.0f, 1.0f, view.limGr / 6.0f) : 0.0f };
    const float w = a.getWidth() / 5.0f;
    for (int i = 0; i < 5; ++i)
    {
        const auto col = juce::Rectangle<float> (a.getX() + w * (float) i + 4.0f, a.getY() + 4.0f, w - 8.0f, a.getHeight() - 20.0f);
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRect (col);
        const float h = col.getHeight() * juce::jlimit (0.0f, 1.0f, val[i]);
        const bool down = i == 2 || i == 4;                              // Make Room and the limiter go down from the top
        g.setColour (down ? kTextDim : kLit);
        if (down) g.fillRect (col.withHeight (h)); else g.fillRect (col.withTrimmedTop (col.getHeight() - h));
        g.setColour (kTextDim); g.setFont (mono (7.5f)); g.drawText (nm[i], juce::Rectangle<float> (col.getX() - 6.0f, col.getBottom() + 3.0f, col.getWidth() + 12.0f, 12.0f), juce::Justification::centred, false);
    }
}

// the hit pad: the last eight hits as rings by strength (a hard hit draws a thicker, orange ring)
void ThudConsole::drawPad (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace sk::game;
    title (g, r, "HITS");
    const auto pad = r.reduced (10.0f, 28.0f).withTrimmedBottom (8.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (pad, 3.0f);
    const float t = now(), cx = pad.getCentreX(), cy = pad.getCentreY();
    for (const auto& q : rings)
    {
        const float age = t - q.t0; if (age > 2.0f) continue;
        const float k = age / 2.0f, rr = 8.0f + (pad.getHeight() * 0.48f) * k * (0.5f + q.strength);
        g.setColour (kLit.withAlpha ((1.0f - k) * (0.35f + 0.6f * q.strength))); g.drawEllipse (cx - rr, cy - rr, rr * 2.0f, rr * 2.0f, 1.0f + 2.5f * q.strength * (1.0f - k));
    }
    g.setColour (kLit.withAlpha (0.8f)); g.fillEllipse (cx - 4.0f, cy - 4.0f, 8.0f, 8.0f);
    g.setColour (kTextDim); g.setFont (mono (8.5f));
    g.drawText (juce::String ((int) (haveView ? view.hits : 0u)) + " HITS  LAST " + juce::String (haveView ? view.lastPitch : 0.0f, 0) + " HZ", pad.withTrimmedTop (pad.getHeight() - 14.0f), juce::Justification::centred, false);
}

// the Weight dial: what it does to the thump's pitch, length and drop (the same formulas as the engine: Pitch x 2^-w, Length x 2^(1.2 w), Drop + 4 w, w = -1 to +1)
void ThudConsole::drawWeight (juce::Graphics& g, juce::Rectangle<float> r)
{
    const float pitch = typed.getParam (pPitch), length = typed.getParam (pLength), drop = typed.getParam (pDrop), wNow = (typed.getParam (pWeight) - 50.0f) / 50.0f;
    auto pitchAt = [&] (float w) { return pitch * std::pow (2.0f, -w); };
    auto lenAt = [&] (float w) { return length * std::pow (2.0f, w * 1.2f); };
    auto dropAt = [&] (float w) { return drop + w * 4.0f; };
    struct Row { const char* nm; std::function<float (float)> f; const char* unit; const char* lo; const char* hi; int dec; };
    const Row rows[3] = { { "PITCH", pitchAt, " HZ", "LIGHT: HIGHER", "HEAVY: LOWER", 1 }, { "LENGTH", lenAt, " MS", "LIGHT: SHORTER", "HEAVY: LONGER", 0 }, { "DROP", dropAt, " ST", "LIGHT: LESS", "HEAVY: MORE", 1 } };
    auto fmt = [] (float v, int dec) { return dec == 0 ? juce::String (juce::roundToInt (v)) : juce::String (v, dec); };
    const float cw = r.getWidth() / 3.0f;
    for (int k = 0; k < 3; ++k)
    {
        const auto c = weightCol (r, k); (void) cw;
        g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRect (c);
        g.setColour (kTextDim.withAlpha (0.25f)); g.drawVerticalLine ((int) c.getCentreX(), c.getY(), c.getBottom());
        const float v0 = rows[k].f (-1.0f), v1 = rows[k].f (1.0f), lo = juce::jmin (v0, v1), hi = juce::jmax (v0, v1), span = juce::jmax (1.0e-3f, hi - lo);
        auto yOf = [&] (float v) { return c.getBottom() - 4.0f - (c.getHeight() - 8.0f) * (v - lo) / span; };
        juce::Path p;
        for (int i = 0; i <= 40; ++i) { const float w = -1.0f + 2.0f * (float) i / 40.0f, x = c.getX() + c.getWidth() * (w * 0.5f + 0.5f), y = yOf (rows[k].f (w)); if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y); }
        g.setColour (kLit); g.strokePath (p, juce::PathStrokeType (1.8f));
        const float xn = c.getX() + c.getWidth() * (wNow * 0.5f + 0.5f), yn = yOf (rows[k].f (wNow));
        g.setColour (kText); g.drawVerticalLine ((int) xn, c.getY(), c.getBottom()); g.fillEllipse (xn - 3.5f, yn - 3.5f, 7.0f, 7.0f);
        g.setFont (mono (9.0f)); g.drawText (rows[k].nm, juce::Rectangle<float> (c.getX(), c.getY() - 17.0f, c.getWidth(), 14.0f), juce::Justification::centredLeft, false);
        g.setColour (kLit); g.drawText (fmt (rows[k].f (wNow), rows[k].dec) + rows[k].unit, juce::Rectangle<float> (c.getX(), c.getY() - 17.0f, c.getWidth(), 14.0f), juce::Justification::centredRight, false);
        g.setColour (kTextDim); g.setFont (mono (7.0f));
        g.drawText ("0", juce::Rectangle<float> (c.getX(), c.getBottom() + 1.0f, 30.0f, 10.0f), juce::Justification::left, false);
        g.drawText ("50", juce::Rectangle<float> (c.getCentreX() - 15.0f, c.getBottom() + 1.0f, 30.0f, 10.0f), juce::Justification::centred, false);
        g.drawText ("100", juce::Rectangle<float> (c.getRight() - 30.0f, c.getBottom() + 1.0f, 30.0f, 10.0f), juce::Justification::right, false);
        if (r.getHeight() > 110.0f) g.drawText (fmt (rows[k].f (-1.0f), rows[k].dec) + " > " + fmt (rows[k].f (1.0f), rows[k].dec), juce::Rectangle<float> (c.getX(), c.getBottom() + 11.0f, c.getWidth(), 10.0f), juce::Justification::centred, false);
    }
}

// the last 8 seconds of hit strength and thump level, with the hits a second
void ThudConsole::drawCombo (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace sk::game;
    int perSec = 0; const float t = now(); for (float h : hitTimes) if (t - h <= 1.0f) ++perSec;
    title (g, r, "THE COMBO . " + juce::String (perSec) + " HITS A SECOND");
    const auto a = r.reduced (14.0f, 26.0f).withTrimmedBottom (6.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (a, 3.0f);
    grid (g, a, 8, 2);
    const int n = (int) hist.size(); if (n < 2) return;
    const float dx = a.getWidth() / 240.0f; juce::Path p;
    for (int i = 0; i < n; ++i)
    {
        const float x = a.getRight() - dx * (float) (n - 1 - i), y = a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, hist[(size_t) i].thump);
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    g.setColour (kLit); g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved));
}


//==============================================================================
// DRAGGING THE GRAPHS. Every graph has a transparent Grab over it (a Touch with a hover): the helpers below give the geometry the drawing and the mouse share.
// a setting as it sounds: with what Puppeteer adds to it now
float ThudConsole::live (int idx) const
{
    const float v = typed.getParam (idx), o = typed.linkOffset (idx);
    if (o != 0.0f) if (auto* prm = typed.state->getParameter (typed.info (idx).id)) return prm->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, prm->convertTo0to1 (v) + o));
    return v;
}
thd::graph::Set ThudConsole::liveSet() const
{
    return { live (pPitch), live (pLength), live (pDrop), live (pAttack), live (pWeight), live (pDistance), live (pSnap), live (pFine), juce::roundToInt (live (pRoot)), juce::jlimit (0, 4, juce::roundToInt (live (pScale))) };
}
ThudConsole::PGeom ThudConsole::pgeom (juce::Rectangle<float> r) const
{
    PGeom p; p.q = thd::graph::thump (liveSet());
    p.a = r.withTrimmedTop (24.0f).withTrimmedBottom (14.0f).reduced (14.0f, 0.0f);
    p.wave = p.a.withTrimmedTop (8.0f).withHeight (p.a.getHeight() * 0.52f);
    p.lane = p.a.withTop (p.wave.getBottom() + 14.0f).withTrimmedBottom (7.0f);
    return p;
}
juce::Point<float> ThudConsole::PGeom::handle (int h) const
{
    switch (h)
    {
        case 0: return { xOf (q.att + q.len), wave.getCentreY() };                       // Length: where the thump has died away
        case 1: return { a.getRight() - 8.0f, yOfF (q.f0) };                             // Pitch: where the sweep settles
        case 2: return { xOf (0.0) + 8.0f, yOfF (q.f0 * std::pow (2.0, q.drop / 12.0)) };  // Drop: where the sweep starts
        default: return { xOf (q.att), wave.getY() };                                    // Attack: the top of the ramp
    }
}
juce::Rectangle<float> ThudConsole::weightCol (juce::Rectangle<float> r, int k) const
{
    const float cw = r.getWidth() / 3.0f;
    return { r.getX() + cw * (float) k + 8.0f, r.getY() + 46.0f, cw - 16.0f, r.getHeight() - 70.0f };   // under the title; the drawing and the mouse share it
}
juce::Rectangle<float> ThudConsole::scopeArea (juce::Rectangle<float> r) const { return r.reduced (r.getWidth() < 240.0f ? 7.0f : 14.0f, 28.0f).withTrimmedBottom (-16.0f); }
// the scope's draggable lines: 0 the threshold (Sensitivity), 1 Gate, 2 Whoosh Floor, 3 Whoosh Top (2 and 3 only in the whoosh modes)
bool ThudConsole::scopeLine (juce::Rectangle<float> a, int h, float& y) const
{
    float db = 0.0f;
    if (h == 0) { if (! haveView || view.slowDb < -90.0f || juce::roundToInt (typed.getParam (pMode)) == 1) return false; db = view.thrDb; }
    else if (h == 1) { if (juce::roundToInt (typed.getParam (pMode)) == 1) return false; db = typed.getParam (pGate); }
    else { if (typed.getParam (pMode) < 0.5f) return false; db = typed.getParam (h == 2 ? pSwFloor : pSwTop); }
    y = a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, (db + 72.0f) / 72.0f);
    return true;
}
juce::Rectangle<float> ThudConsole::comboArea (juce::Rectangle<float> r) const { return r.reduced (14.0f, 26.0f).withTrimmedBottom (6.0f); }

void ThudConsole::gset (int idx, float v)
{
    const auto& pi = typed.info (idx);
    if (pi.step > 0.0f) v = std::round (v / pi.step) * pi.step;
    v = juce::jlimit (pi.lo, pi.hi, v);
    if (auto* prm = typed.state->getParameter (pi.id))
    {
        if (openG.insert (idx).second) prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
    }
}
void ThudConsole::gend()
{
    for (int idx : openG) if (auto* prm = typed.state->getParameter (typed.info (idx).id)) prm->endChangeGesture();
    openG.clear();
}

// sets a parameter so that it sounds as v: what Puppeteer adds is taken off first
void ThudConsole::gsetLive (int idx, float v)
{
    const float o = typed.linkOffset (idx);
    if (o != 0.0f) if (auto* prm = typed.state->getParameter (typed.info (idx).id)) { const auto& pi = typed.info (idx); v = prm->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, prm->convertTo0to1 (juce::jlimit (pi.lo, pi.hi, v)) - o)); }
    gset (idx, v);
}

// the weight dial's own values at w (-1 to 1), as drawWeight draws them
float ThudConsole::weightVal (int k, float w) const
{
    if (k == 0) return typed.getParam (pPitch) * std::pow (2.0f, -w);
    if (k == 1) return typed.getParam (pLength) * std::pow (2.0f, w * 1.2f);
    return typed.getParam (pDrop) + w * 4.0f;
}

// which handle is under p (-1: none); cur is the cursor to show
int ThudConsole::hitTest (int kind, juce::Point<float> p, juce::Rectangle<float> r, juce::MouseCursor::StandardCursorType& cur) const
{
    cur = juce::MouseCursor::NormalCursor;
    switch (kind)
    {
        case kScope:
        {
            const auto a = scopeArea (r);
            if (! a.expanded (4.0f).contains (p)) return -1;
            int best = -1; float bd = 10.0f;
            for (int h = 0; h < 4; ++h) { float y; if (! scopeLine (a, h, y)) continue; const float d = std::abs (p.y - y); if (d < bd) { bd = d; best = h; } }
            if (best >= 0) cur = juce::MouseCursor::UpDownResizeCursor;
            return best;
        }
        case kPreview:
        {
            const auto q = pgeom (r); int best = -1; float bd = 16.0f;
            for (int h = 0; h < 4; ++h) { const float d = p.getDistanceFrom (q.handle (h)); if (d < bd) { bd = d; best = h; } }
            if (best >= 0) cur = (best == 1 || best == 2) ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::LeftRightResizeCursor;
            return best;
        }
        case kWeight:
        {
            for (int k = 0; k < 3; ++k) if (weightCol (r, k).expanded (6.0f, 0.0f).contains (p)) { cur = juce::MouseCursor::LeftRightResizeCursor; return k; }
            return -1;
        }
        case kPicture: return pictureHit (p, r, cur);
        case kPad: cur = juce::MouseCursor::PointingHandCursor; return 0;
        default:
        {
            const auto a = comboArea (r);
            if (a.expanded (4.0f).contains (p)) { cur = juce::MouseCursor::UpDownResizeCursor; return 0; }
            return -1;
        }
    }
}

void ThudConsole::grabDown (Grab& gr, juce::Point<float> p)
{
    const auto r = gr.getLocalBounds().toFloat().reduced (1.5f);
    juce::MouseCursor::StandardCursorType cur;
    gr.handle = hitTest (gr.kind, p, r, cur);
    if (gr.handle < 0) return;
    if (gr.kind == kPad) { typed.sendCommand (juce::ModifierKeys::currentModifiers.isShiftDown() ? thd::Dsp::cmdFireHard : thd::Dsp::cmdFire); return; }
    if (gr.kind == kPicture) { pictureDown (gr, p); return; }
    if (gr.kind == kPreview || gr.kind == kScope)                             // these two move by the pointer's travel from the press: a press alone changes nothing
    {
        gr.last = p; gr.travel = {}; gr.at = liveSet();
        if (gr.kind == kScope) gr.v0 = typed.getParam (gr.handle == 0 ? pSens : (gr.handle == 1 ? pGate : (gr.handle == 2 ? pSwFloor : pSwTop)));
        return;
    }
    if (gr.kind == kWeight)
    {
        gr.y0 = p.y; const float w = (typed.getParam (pWeight) - 50.0f) / 50.0f;
        gr.v0 = weightVal (gr.handle, w); const float a = weightVal (gr.handle, -1.0f), b = weightVal (gr.handle, 1.0f); gr.span0 = std::max (1.0e-3f, std::abs (b - a));
    }
    grabDrag (gr, p);
}

void ThudConsole::grabDrag (Grab& gr, juce::Point<float> p)
{
    if (gr.handle < 0) return;
    const auto r = gr.getLocalBounds().toFloat().reduced (1.5f);
    gr.travel += (p - gr.last) * (juce::ModifierKeys::currentModifiers.isShiftDown() ? 0.125f : 1.0f); gr.last = p;
    switch (gr.kind)
    {
        case kScope:
        {
            const float db = -gr.travel.y * 72.0f / juce::jmax (1.0f, scopeArea (r).getHeight());
            if (gr.handle == 0) gset (pSens, gr.v0 - db / 0.15f);                  // the engine's threshold: slow level + 18 dB - 0.15 per Sensitivity %
            else gset (gr.handle == 1 ? pGate : (gr.handle == 2 ? pSwFloor : pSwTop), gr.v0 + db);
            break;
        }
        case kPreview:
        {
            static const int prm[4] = { pLength, pPitch, pDrop, pAttack };
            const auto q = pgeom (r);
            gsetLive (prm[gr.handle], (float) thd::graph::dragged (gr.handle, gr.at, gr.travel.x / juce::jmax (1.0f, q.a.getWidth()), -gr.travel.y / juce::jmax (1.0f, q.lane.getHeight())));
            break;
        }
        case kPicture: pictureDrag (gr, r); break;
        case kWeight:
        {
            const auto c = weightCol (r, gr.handle);
            if (juce::ModifierKeys::currentModifiers.isShiftDown())            // the curve's own base: Pitch, Length or Drop, so the value at this Weight follows the pointer
            {
                const float eff = gr.v0 - (p.y - gr.y0) / std::max (1.0f, c.getHeight() - 8.0f) * gr.span0, w = (typed.getParam (pWeight) - 50.0f) / 50.0f;
                if (gr.handle == 0) gset (pPitch, eff * std::pow (2.0f, w));
                else if (gr.handle == 1) gset (pLength, eff / std::pow (2.0f, w * 1.2f));
                else gset (pDrop, eff - 4.0f * w);
            }
            else gset (pWeight, 100.0f * (p.x - c.getX()) / std::max (1.0f, c.getWidth()));
            break;
        }
        case kCombo:
        {
            const auto a = comboArea (r);
            gset (pLevel, -24.0f + 30.0f * juce::jlimit (0.0f, 1.0f, (a.getBottom() - p.y) / a.getHeight()));
            break;
        }
        default: break;
    }
}

void ThudConsole::grabWheel (Grab& gr, juce::Point<float> p, float dy)
{
    const auto r = gr.getLocalBounds().toFloat().reduced (1.5f);
    juce::MouseCursor::StandardCursorType cur;
    const int h = hitTest (gr.kind, p, r, cur);
    auto bump = [this, dy] (int idx, float perUnit) { typed.setParamFromUi (idx, typed.getParam (idx) + dy * perUnit); };
    auto bumpClamped = [this, dy] (int idx, float perUnit)
    {
        const auto& pi = typed.info (idx); float v = typed.getParam (idx) + dy * perUnit;
        if (pi.step > 0.0f) v = std::round (v / pi.step) * pi.step;
        typed.setParamFromUi (idx, juce::jlimit (pi.lo, pi.hi, v));
    };
    juce::ignoreUnused (bump);
    switch (gr.kind)
    {
        case kScope: bumpClamped (h == 1 ? pGate : (h == 2 ? pSwFloor : (h == 3 ? pSwTop : pSens)), h >= 1 ? 6.0f : 30.0f); break;   // a line under the pointer, else Sensitivity
        case kPicture: { const int prm = picturePrm (h, r); if (prm >= 0) { const auto& pi = typed.info (prm); typed.setParamFromUi (prm, juce::jlimit (pi.lo, pi.hi, pi.skewCentre > 0.0f ? typed.getParam (prm) * std::pow (2.0f, dy) : typed.getParam (prm) + dy * 0.25f * (pi.hi - pi.lo))); } break; }
        case kPreview:
            if (h == 0) bumpClamped (pLength, typed.getParam (pLength) * 1.2f);
            else if (h == 1) bumpClamped (pPitch, 10.0f);
            else if (h == 2) bumpClamped (pDrop, 8.0f);
            else if (h == 3) bumpClamped (pAttack, juce::jmax (1.0f, typed.getParam (pAttack)) * 1.2f);
            break;
        case kWeight: if (h >= 0) bumpClamped (juce::ModifierKeys::currentModifiers.isShiftDown() ? (h == 0 ? pPitch : (h == 1 ? pLength : pDrop)) : pWeight, juce::ModifierKeys::currentModifiers.isShiftDown() ? (h == 0 ? 8.0f : (h == 1 ? typed.getParam (pLength) * 1.0f : 6.0f)) : 30.0f); break;
        case kCombo: bumpClamped (pLevel, 10.0f); break;
        default: break;
    }
}

void ThudConsole::grabDouble (Grab& gr, juce::Point<float> p)
{
    const auto r = gr.getLocalBounds().toFloat().reduced (1.5f);
    juce::MouseCursor::StandardCursorType cur;
    const int h = hitTest (gr.kind, p, r, cur);
    auto reset = [this] (int idx) { typed.setParamFromUi (idx, typed.info (idx).def); };
    switch (gr.kind)
    {
        case kScope: reset (h == 1 ? pGate : (h == 2 ? pSwFloor : (h == 3 ? pSwTop : pSens))); break;
        case kPicture: { const int prm = picturePrm (h, r); if (prm >= 0) reset (prm); break; }
        case kPreview: if (h == 0) reset (pLength); else if (h == 1) reset (pPitch); else if (h == 2) reset (pDrop); else if (h == 3) reset (pAttack); break;
        case kWeight: if (h >= 0) reset (juce::ModifierKeys::currentModifiers.isShiftDown() ? (h == 0 ? pPitch : (h == 1 ? pLength : pDrop)) : pWeight); break;
        case kCombo: reset (pLevel); break;
        default: break;
    }
}

// what is drawn over a graph: its handles, the one being held lit, and a readout of what the pointer is setting
void ThudConsole::drawOverlay (juce::Graphics& g, juce::Rectangle<float> r, const Grab& gr)
{
    auto handleDot = [&] (juce::Point<float> c, bool lit)
    {
        g.setColour (juce::Colours::black.withAlpha (0.6f)); g.fillEllipse (c.x - 6.0f, c.y - 6.0f, 12.0f, 12.0f);
        g.setColour (lit ? kText : kLit); g.drawEllipse (c.x - 6.0f, c.y - 6.0f, 12.0f, 12.0f, lit ? 2.2f : 1.4f);
        if (lit) { g.setColour (kLit); g.fillEllipse (c.x - 2.5f, c.y - 2.5f, 5.0f, 5.0f); }
    };
    auto readout = [&] (const juce::String& t, juce::Rectangle<float> area)
    {
        g.setFont (mono (9.0f)); const float w = (float) t.length() * 6.0f + 12.0f;
        const auto box = juce::Rectangle<float> (area.getRight() - w - 4.0f, area.getBottom() - 17.0f, w, 14.0f);
        g.setColour (juce::Colours::black.withAlpha (0.7f)); g.fillRoundedRectangle (box, 3.0f); g.setColour (kText); g.drawText (t, box, juce::Justification::centred, false);
    };
    const bool held = gr.dragging;
    switch (gr.kind)
    {
        case kScope:
        {
            const auto a = scopeArea (r);
            const int lit = held ? gr.handle : (gr.inside ? gr.hover : -1);
            const float xs[4] = { a.getRight() - 9.0f, a.getX() + 30.0f, a.getX() + 60.0f, a.getX() + 90.0f };
            for (int h = 0; h < 4; ++h) { float y; if (scopeLine (a, h, y)) handleDot ({ xs[h], y }, h == lit); }
            if (lit == 0 && haveView) readout ("SENS " + juce::String (juce::roundToInt (typed.getParam (pSens))) + " %", a);
            else if (lit == 1) readout ("GATE " + juce::String (typed.getParam (pGate), 1) + " DB", a);
            else if (lit == 2) readout ("FLOOR " + juce::String (typed.getParam (pSwFloor), 1) + " DB", a);
            else if (lit == 3) readout ("TOP " + juce::String (typed.getParam (pSwTop), 1) + " DB", a);
            break;
        }
        case kPreview:
        {
            const auto q = pgeom (r);
            const int lit = held ? gr.handle : (gr.inside ? gr.hover : -1);
            for (int h = 0; h < 4; ++h) handleDot (q.handle (h), h == lit);         // the value is on the title's line (drawPreview)
            break;
        }
        case kPicture: for (const auto& d : pictureDots (r)) handleDot (d.at, d.h == (held ? gr.handle : (gr.inside ? gr.hover : -1))); break;
        case kWeight:
        {
            const float wNow = (typed.getParam (pWeight) - 50.0f) / 50.0f;
            for (int k = 0; k < 3; ++k)
            {
                const auto c = weightCol (r, k);
                const float v0 = weightVal (k, -1.0f), v1 = weightVal (k, 1.0f), lo = juce::jmin (v0, v1), span = juce::jmax (1.0e-3f, std::abs (v1 - v0));
                const juce::Point<float> d (c.getX() + c.getWidth() * (wNow * 0.5f + 0.5f), c.getBottom() - 4.0f - (c.getHeight() - 8.0f) * (weightVal (k, wNow) - lo) / span);
                handleDot (d, (held || gr.inside) && (held ? gr.handle : gr.hover) == k);
            }
            if (gr.inside || held)
            {
                const int k = held ? gr.handle : gr.hover;
                if (k >= 0) readout ("WEIGHT " + juce::String (juce::roundToInt (typed.getParam (pWeight))) + " %   SHIFT: " + juce::String (k == 0 ? "PITCH" : (k == 1 ? "LENGTH" : "DROP")), r.withTrimmedTop (r.getHeight() - 20.0f).withTrimmedLeft (r.getWidth() * 0.35f).translated (0.0f, 8.0f));
            }
            break;
        }
        case kPad:
            if (r.getWidth() < 220.0f) break;                                  // too narrow beside its title (the tooltip says it)
            g.setColour (kTextDim); g.setFont (mono (8.0f)); g.drawText ("CLICK: FIRE . SHIFT: HARD", r.withHeight (12.0f).translated (0.0f, 14.0f).reduced (14.0f, 0.0f), juce::Justification::topRight, false);
            break;
        default:
        {
            const auto a = comboArea (r);
            const float y = a.getBottom() - a.getHeight() * (typed.getParam (pLevel) + 24.0f) / 30.0f;
            g.setColour (kText.withAlpha (0.55f));
            for (float x = a.getX(); x < a.getRight(); x += 8.0f) g.fillRect (x, y, 4.0f, 1.0f);
            handleDot ({ a.getRight() - 9.0f, y }, held || (gr.inside && gr.hover >= 0));
            g.setColour (kTextDim); g.setFont (mono (8.0f));
            g.drawText ("LEVEL " + juce::String (typed.getParam (pLevel), 1) + " DB (DRAG THE LINE)", a.withHeight (12.0f).translated (6.0f, 14.0f), juce::Justification::topLeft, false);
            break;
        }
    }
}

// a Grab over a screen: drags, the wheel, a double click (reset) and a cursor that follows what is under the pointer
void ThudConsole::attach (juce::Component& parent, sk::con::Screen* s, int kind, bool onPage, const juce::String& tip)
{
    auto gp = std::make_unique<Grab>(); Grab* gr = gp.get();
    gr->kind = kind; gr->setBounds (s->getBounds()); gr->setTooltip (tip);
    gr->onDown = [this, gr] (juce::Point<float> p) { gr->dragging = true; grabDown (*gr, p); gr->repaintUnder(); };
    gr->onDrag = [this, gr] (juce::Point<float> p) { grabDrag (*gr, p); gr->repaintUnder(); };
    gr->onUp = [this, gr] { gend(); gr->dragging = false; gr->handle = -1; gr->repaintUnder(); };
    gr->onWheel = [this, gr] (juce::Point<float> p, float dy) { grabWheel (*gr, p, dy); gr->repaintUnder(); };
    gr->onDouble = [this, gr] (juce::Point<float> p) { grabDouble (*gr, p); gr->repaintUnder(); };
    gr->onMove = [this, gr] (juce::Point<float> p)
    {
        juce::MouseCursor::StandardCursorType cur;
        gr->hover = hitTest (gr->kind, p, gr->getLocalBounds().toFloat().reduced (1.5f), cur);
        gr->setMouseCursor (cur); gr->repaintUnder();
    };
    gr->under = s;
    auto base = s->draw;
    s->draw = [this, gr, base] (juce::Graphics& g, juce::Rectangle<float> r) { if (base) base (g, r); drawOverlay (g, r, *gr); };
    parent.addChildComponent (*gr); gr->setVisible (true); gr->toFront (false);
    if (onPage) reg (*gr);
    grabs.push_back (std::move (gp));
}

//==============================================================================
sk::con::Key* ThudConsole::cycleKey (int param, juce::Rectangle<int> b)
{
    auto* k = key ({}, b, 9.5f, [] { return false; }, [this, param] { sk::slate::pickChoice (typed, param, cycles); }, typed.paramHelp (param) + (typed.info (param).numChoices > 2 ? " Click to choose." : " Click to change."));
    cycles.push_back ({ k, param }); markChoice (k, param); return k;
}

void ThudConsole::tick()
{
    if (typed.copyView (view))
    {
        haveView = true;
        const float t = sk::game::now();
        const bool hit = view.hits != lastHits;
        if (hit) { if (lastHits != 0 || view.hits > 0) { rings.push_back ({ t, juce::jlimit (0.0f, 1.0f, view.lastStrength) }); hitTimes.push_back (t); } lastHits = view.hits; }
        while (rings.size() > 8) rings.pop_front();
        while (! hitTimes.empty() && t - hitTimes.front() > 8.0f) hitTimes.pop_front();
        hist.push_back ({ view.fastDb, view.slowDb, view.thrDb, hit, view.thump, view.swellLvl });
        // Auto Sensitivity: show the countdown; when an answer comes, set the dial (a window opened later skips an old answer)
        if (! autoSeen) { autoSeen = true; lastAuto = view.autoDone; }
        if (view.autoDone != lastAuto)
        {
            lastAuto = view.autoDone; autoShow = 90;
            if (view.autoSens >= 0.0f) { typed.setParamFromUi (pSens, (float) juce::roundToInt (view.autoSens)); autoText = "SET " + juce::String (juce::roundToInt (view.autoSens)) + " %"; }
            else autoText = "NO HITS";
        }
        else if (autoShow > 0) --autoShow;
        while (hist.size() > 240) hist.pop_front();
    }
    layerTick();
    { float m8[8]; const int mk = typed.copyMeters (m8); float w8[8]; typed.copyWetMeters (w8); meters.update (m8, mk, w8); }
    for (auto& gr : grabs) if (gr->inside && gr->isShowing()) gr->repaintUnder();
    for (auto& c : cycles)
    {
        const auto& pi = typed.info (c.second); const int i = juce::roundToInt (typed.getParam (c.second));
        const juce::String t = juce::isPositiveAndBelow (i, pi.numChoices) ? juce::String (pi.choices[i]).toUpperCase() : juce::String();
        if (c.first->text != t) { c.first->text = t; c.first->repaint(); }
    }
}


//==============================================================================
// THE PATH PAD (1.8.0). The graphs on the glass are drawn by its pad; a Grab over each area takes the mouse, as attach() does for a screen of its own.
Grab* ThudConsole::attachArea (juce::Rectangle<int> area, sk::con::Screen* under, int kind, const juce::String& tip)
{
    auto gp = std::make_unique<Grab>(); Grab* gr = gp.get();
    gr->kind = kind; gr->setBounds (area); gr->setTooltip (tip);
    gr->onDown = [this, gr] (juce::Point<float> p) { gr->dragging = true; grabDown (*gr, p); gr->repaintUnder(); };
    gr->onDrag = [this, gr] (juce::Point<float> p) { grabDrag (*gr, p); gr->repaintUnder(); };
    gr->onUp = [this, gr] { gend(); gr->dragging = false; gr->handle = -1; gr->repaintUnder(); };
    gr->onWheel = [this, gr] (juce::Point<float> p, float dy) { grabWheel (*gr, p, dy); gr->repaintUnder(); };
    gr->onDouble = [this, gr] (juce::Point<float> p) { grabDouble (*gr, p); gr->repaintUnder(); };
    gr->onMove = [this, gr] (juce::Point<float> p)
    {
        juce::MouseCursor::StandardCursorType cur;
        gr->hover = hitTest (gr->kind, p, gr->getLocalBounds().toFloat().reduced (1.5f), cur);
        gr->setMouseCursor (cur); gr->repaintUnder();
    };
    gr->under = under;
    addChildComponent (*gr); gr->setVisible (true); gr->toFront (false);
    reg (*gr);
    grabs.push_back (std::move (gp));
    return gr;
}

// draws a graph at its Grab's place on the glass (glass-local), then the Grab's handles over it
void ThudConsole::drawOn (juce::Graphics& g, const Grab* gr, juce::Rectangle<int> glassAt, std::function<void (juce::Graphics&, juce::Rectangle<float>)> fn)
{
    if (gr == nullptr) return;
    const auto r = (gr->getBounds() - glassAt.getPosition()).toFloat().reduced (1.5f);
    fn (g, r);
    drawOverlay (g, r, *gr);
}

// a key drawn on the glass (the mode bar and the fire keys): a GlassHit takes the click
void ThudConsole::glassKey (int pg, juce::Rectangle<int> r, const juce::String& text, std::function<bool()> on, std::function<void()> click, const juce::String& tip)
{
    gkeys.push_back ({ r, text, std::move (on), pg });
    auto* h = glassHit (r);
    h->setTooltip (tip);
    h->onUp = [h, click] (const juce::MouseEvent& e) { if (h->getLocalBounds().contains (e.getPosition()) && click) click(); };
}

void ThudConsole::drawGlassKeys (juce::Graphics& g, int pg, juce::Point<int> glassPos)
{
    const auto lit = sk::con::dark ? sk::slate::emberHi : kLit;
    for (const auto& k : gkeys)
    {
        if (k.page != pg) continue;
        const auto r = (k.r - glassPos).toFloat().reduced (0.5f);
        const bool on = k.on && k.on();
        if (on) sk::slate::halo (g, r.getCentre(), 18.0f, lit, 0.18f);
        g.setColour (on ? lit.withAlpha (0.18f) : juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r, 3.0f);
        g.setColour (on ? lit : kTextDim.withAlpha (0.45f)); g.drawRoundedRectangle (r, 3.0f, on ? 1.4f : 1.0f);
        g.setColour (on ? lit : kText); g.setFont (mono (9.0f, on));
        g.drawText (k.text, r, juce::Justification::centred, false);
    }
}

juce::String ThudConsole::noteName (float hz, int* cents) const
{
    const float midi = 69.0f + 12.0f * std::log2 (std::max (1.0f, hz) / 440.0f);
    const int n = juce::roundToInt (midi);
    if (cents != nullptr) *cents = juce::roundToInt ((midi - (float) n) * 100.0f);
    static const char* nm[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return juce::String (nm[((n % 12) + 12) % 12]) + juce::String (n / 12 - 1);
}

ThudConsole::ThudConsole (ThudProcessor& p) : Console (p, "Thud", "Bass impact and whoosh designer", kW, kH), typed (p)
{
    const juce::String tipScope = "Drag a line up or down: the threshold (Sensitivity, the dot on the right), Gate (the quietest hit taken) and, in the whoosh modes, Whoosh Floor and Top (where the swell starts and where it is full). Shift-drag: fine. Wheel: the line under the pointer, else Sensitivity. Double-click: reset it.";
    const juce::String tipW = "Drag a dot across: Weight. Shift-drag up or down: that graph's own Pitch, Length or Drop. Wheel: fine change. Double-click: reset (Shift: the curve's own setting).";
    const juce::String tipPrev = "Drag a dot: Attack (the top of the ramp), Length (where the thump has died away), and in the lane below Drop (where the pitch starts) and Pitch (where it settles). Shift-drag or the wheel: fine. Double-click a dot: reset it.";
    const juce::String tipPad = "Click: fire a thump (the FIRE key). Shift-click: the hardest hit. The rings are the last eight hits.";
    auto isMode = [this] (int m) { return [this, m] { return juce::roundToInt (typed.getParam (pMode)) == m; }; };
    auto impactOff = [this] { return juce::roundToInt (typed.getParam (pMode)) == 1; };      // Whoosh alone: the hit controls are not used
    auto whooshOff = [this] { return juce::roundToInt (typed.getParam (pMode)) == 0; };      // Impact alone: the whoosh controls are not used
    auto d = [this] (int prm, const char* nm, juce::Rectangle<int> b, std::function<bool()> grey) { auto* x = dial (prm, nm, b); if (grey) x->greyOn = grey; return x; };
    auto listening = [this] { return haveView && view.autoProgress >= 0.0f; };

    // the strip at the foot of every page: Mix, Wet Only, Output
    footFaders (pMix, pOutput, 548, 80);

    //==========================================================================
    // MAIN. The glass: Listen, Auto Sens, Velocity | Shape, Key, Note; in the pad the detector (left) and the next thump (right), the mode and fire keys on top.
    {
        const juce::Rectangle<int> G (30, 72, 840, 264);
        const int split = 300, top = 104;
        panel ({ 20, 64, 860, 280 });
        glass (G, [this, G, split] (juce::Graphics& g, juce::Rectangle<float> pad)
        {
            g.setColour (kTextDim.withAlpha (0.28f)); g.fillRect ((float) (split - G.getX()), pad.getY() + 32.0f, 1.0f, pad.getHeight() - 40.0f);
            drawOn (g, mScope, G, [this] (juce::Graphics& gg, juce::Rectangle<float> r) { drawScope (gg, r, false); });
            drawOn (g, mPrev, G, [this] (juce::Graphics& gg, juce::Rectangle<float> r) { drawPicture (gg, r, *mPrev); });
            drawGlassKeys (g, 0, G.getPosition());
        });
        choiceCell (cellRect (G, false, 0), "LISTEN", pListen);
        actionCell (cellRect (G, false, 1), "AUTO SENS",
                    [this] { if (haveView && view.autoProgress >= 0.0f) return juce::String (juce::roundToInt (8.0f * (1.0f - view.autoProgress))) + " S";
                             if (autoShow > 0) return autoText;
                             return juce::String (juce::roundToInt (typed.getParam (pSens))) + " %"; },
                    [this] { return juce::String (haveView && view.autoProgress >= 0.0f ? "LISTENING: CLICK" : "CLICK TO LISTEN"); }, listening,
                    [this] { typed.sendCommand (haveView && view.autoProgress >= 0.0f ? thd::Dsp::cmdAutoStop : thd::Dsp::cmdAutoSens); },
                    "Auto Sensitivity: play the sound and click. Thud listens for up to 8 s (click again to stop sooner) and sets Sensitivity so the hits clear the threshold and the sound between them does not.");
        choiceCell (cellRect (G, false, 2), "VELOCITY", pVelocity);
        choiceCell (cellRect (G, true, 0), "SHAPE", pShape);
        {
            GlassCell c; c.r = cellRect (G, true, 1); c.top = [] { return juce::String ("KEY"); };
            c.big = [this] { return choiceText (pRoot) + " " + choiceText (pScale); };
            c.bot = [] { return juce::String ("CLICK TO CHOOSE"); }; c.lit = [] { return true; };
            auto* h = addCell (std::move (c));
            h->param = [] { return (int) pRoot; };
            h->setTooltip ("The key Snap to Key pulls the thump's note into: its root and its scale. Click to choose.");
            h->onUp = [this, h] (const juce::MouseEvent& e)
            {
                if (! h->getLocalBounds().contains (e.getPosition())) return;
                juce::PopupMenu m, mr, ms;
                const auto& ri = typed.info (pRoot); const auto& si = typed.info (pScale);
                const int r0 = juce::roundToInt (typed.getParam (pRoot)), s0 = juce::roundToInt (typed.getParam (pScale));
                for (int i = 0; i < ri.numChoices; ++i) mr.addItem (1 + i, juce::String (ri.choices[i]), true, i == r0);
                for (int i = 0; i < si.numChoices; ++i) ms.addItem (101 + i, juce::String (si.choices[i]), true, i == s0);
                m.addSubMenu ("Root", mr); m.addSubMenu ("Scale", ms);
                m.setLookAndFeel (&getLookAndFeel());
                m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (h), [this] (int res)
                {
                    if (res >= 101) typed.setParamFromUi (pScale, (float) (res - 101));
                    else if (res >= 1) typed.setParamFromUi (pRoot, (float) (res - 1));
                });
            };
        }
        {
            GlassCell c; c.r = cellRect (G, true, 2); c.top = [] { return juce::String ("NOTE"); };
            c.big = [this] { return noteName ((float) thd::graph::thump (liveSet()).f0); };
            c.bot = [this] { const float hz = (float) thd::graph::thump (liveSet()).f0; return juce::String (hz, 1) + " HZ"; };
            auto* h = addCell (std::move (c));
            makeValue (h, [] { return (int) pPitch; });
            h->setTooltip ("The thump's note after Weight and Snap. Drag up and down: Pitch; double-click resets; right-click locks it from RND.");
        }
        // the mode bar and the fire keys, on the glass above the two graphs
        const int ky = 79;
        glassKey (0, { 140, ky, 68, 20 }, "IMPACT", isMode (0), [this] { typed.setParamFromUi (pMode, 0.0f); }, "Impact: a tuned bass thump under every hit the detector finds (kicks, footsteps, punches, explosions).");
        glassKey (0, { 212, ky, 68, 20 }, "WHOOSH", isMode (1), [this] { typed.setParamFromUi (pMode, 1.0f); }, "Whoosh: the bass follows the sound's own level and rises in pitch as it gets louder (pass-bys, risers, swings, roars). Set where it starts and where it is full with Whoosh Floor and Top.");
        glassKey (0, { 284, ky, 112, 20 }, "WHOOSH + IMPACT", isMode (2), [this] { typed.setParamFromUi (pMode, 2.0f); }, "Both: the bass swells with the whoosh and every hit in it gets its thump, so the end of a whoosh lands.");
        glassKey (0, { 556, ky, 52, 20 }, "FIRE", [] { return false; }, [this] { typed.sendCommand (thd::Dsp::cmdFire); }, "Fire one thump now, as a -6 dB hit would, with no sound going in.");
        glassKey (0, { 612, ky, 72, 20 }, "FIRE HARD", [] { return false; }, [this] { typed.sendCommand (thd::Dsp::cmdFireHard); }, "Fire the hardest hit: full strength, lower, dropping further and with a saturated edge (the top case of Hard Hits).");
        glassKey (0, { 688, ky, 74, 20 }, "WHOOSH TEST", [this] { return haveView && view.whoosh > 0.0f; }, [this] { typed.sendCommand (thd::Dsp::cmdWhoosh); }, "Plays a 2 s rising whoosh of noise into Thud (you hear it too) to try the whoosh modes and the Floor / Top lines.");
        auto* gs = const_cast<sk::con::Screen*> (currentGlass);
        mScope = attachArea ({ 134, top, split - 136, G.getBottom() - 2 - top }, gs, kScope, tipScope);
        mPrev = attachArea ({ split + 2, top, G.getRight() - 104 - split - 2, G.getBottom() - 2 - top }, gs, kPicture, "The next hit or whoosh, every layer in its own colour. Drag a layer up or down: its level. Drag a dot: Wind-up, Attack, Length, Tail, and in the lane below Drop and Pitch (or the wind's Low and High). A click on a layer or its name opens its dials below. Shift-drag or the wheel: fine. Double-click: reset.");
    }

    // the cards: TRIGGER, THE LAYERS, SIZE
    card ({ 20, 352, 296, 188 }, "TRIGGER", "WHEN IT FIRES");
    const int dw = 56, dh = 82, r1 = 372, r2 = 456;
    auto at = [dw, dh] (int x0, int i, int y) { return juce::Rectangle<int> (x0 + i * dw, y, dw, dh); };
    d (pSens, "Sens", at (28, 0, r1), impactOff); d (pGate, "Gate", at (28, 1, r1), impactOff); d (pRetrig, "Retrigger", at (28, 2, r1), impactOff);
    d (pLook, "Look-ahead", at (28, 3, r1), {}); d (pHpf, "Det HP", at (28, 4, r1), {});
    d (pLpf, "Det LP", at (28, 0, r2), {}); d (pSwFloor, "Floor", at (28, 1, r2), whooshOff); d (pSwTop, "Top", at (28, 2, r2), whooshOff); d (pPreroll, "Pre-roll", at (28, 3, r2), whooshOff);

    d (pBigOver, "Big Over", at (28, 4, r2), [this] { return impactOff_() || sizeOff(); });
    layerCard ({ 324, 352, 296, 188 });

    card ({ 628, 352, 252, 188 }, "SIZE", "KICK TO COLOSSAL");
    dial (pSize, "Size", { 634, 376, 122, 150 });
    dial (pLevel, "Level", { 758, r1, 58, dh }); dial (pRoom, "Make Room", { 816, r1, 58, dh });
    { auto* w = d (pWindup, "Wind-up", { 758, r2, 58, dh }, [this] { return impactOff_() || sizeOff(); }); w->rnd = false; }
    dial (pCeiling, "Ceiling", { 816, r2, 58, dh });
    toggleKey (pWetOnly, "WET ONLY", { 404, 554, 92, 28 }, 9.0f);

    //==========================================================================
    // PAGE 2: SOUND. The glass: Route, Phase Align, LFE Send | Shape, Humanize, Seed; the Weight graphs (left) and the next thump (right).
    pageKey2.text = "SOUND"; pageKey2.setTooltip ("The SOUND page: the shapes' own dials, Click, Air, Small Speaker, Humanize, the route to a surround track, and the Weight graphs.");
    thirdPageKey ("GAME", "The GAME page: the controls a game can drive, with their graphs and the 7.1 meters.");
    beginPage (1);
    {
        const juce::Rectangle<int> G (30, 72, 840, 264);
        const int split = 450, top = 78;
        panel ({ 20, 64, 860, 280 });
        glass (G, [this, G, split] (juce::Graphics& g, juce::Rectangle<float> pad)
        {
            g.setColour (kTextDim.withAlpha (0.28f)); g.fillRect ((float) (split - G.getX()), pad.getY() + 8.0f, 1.0f, pad.getHeight() - 16.0f);
            drawOn (g, sWeight, G, [this] (juce::Graphics& gg, juce::Rectangle<float> r)
            {
                sk::game::title (gg, r, "WEIGHT . LIGHT TO HEAVY");
                drawWeight (gg, r);
            });
            drawOn (g, sPrev, G, [this] (juce::Graphics& gg, juce::Rectangle<float> r) { drawPreview (gg, r, sPrev); });
        });
        choiceCell (cellRect (G, false, 0), "ROUTE", pRoute);
        toggleCell (cellRect (G, false, 1), "PHASE ALIGN", pAlign);
        valueCell (cellRect (G, false, 2), "LFE SEND", pLfeSend);
        choiceCell (cellRect (G, true, 0), "SHAPE", pShape);
        valueCell (cellRect (G, true, 1), "HUMANIZE", pHuman);
        valueCell (cellRect (G, true, 2), "SEED", pSeed);
        auto* gs = currentGlass;
        sWeight = attachArea ({ 134, top, split - 136, G.getBottom() - 2 - top }, const_cast<sk::con::Screen*> (gs), kWeight, tipW);
        sPrev = attachArea ({ split + 2, top, G.getRight() - 104 - split - 2, G.getBottom() - 2 - top }, const_cast<sk::con::Screen*> (gs), kPreview, tipPrev);
    }
    auto shapeIs = [this] (std::initializer_list<int> s) { std::vector<int> v (s); return [this, v] { const int k = juce::roundToInt (typed.getParam (pShape)); return std::find (v.begin(), v.end(), k) == v.end(); }; };
    // BASS (1.13.0): Sub 1, Sub 2, and the finishing stages; Solo Added plays only what they add
    auto subOff = [this] (int on) { return [this, on] { return typed.getParam (on) < 0.5f; }; };
    card ({ 20, 352, 290, 188 }, "SUB 1", "A HELD TONE UNDER THE LOWS");
    toggleKey (pS1On, "ON", { 30, 376, 44, 22 }, 9.0f);
    choiceKeys (pS1Mode, { "Fixed", "Follow Note" }, { 80, 376, 64, 22 }, 68, 0, 9.0f);
    d (pS1Gain, "Gain", { 30, 408, 66, 100 }, subOff (pS1On)); d (pS1Freq, "Freq", { 98, 408, 66, 100 }, [this] { return typed.getParam (pS1On) < 0.5f || typed.getParam (pS1Mode) > 0.5f; });
    d (pS1Att, "Attack", { 166, 408, 66, 100 }, subOff (pS1On)); d (pS1Dec, "Decay", { 234, 408, 66, 100 }, subOff (pS1On));
    card ({ 318, 352, 290, 188 }, "SUB 2", "AN OCTAVE UNDER WHAT IT HEARS");
    toggleKey (pS2On, "ON", { 328, 376, 44, 22 }, 9.0f); toggleKey (pS2Inv, "INVERT", { 378, 376, 64, 22 }, 9.0f);
    d (pS2Gain, "Gain", { 328, 408, 66, 100 }, subOff (pS2On)); d (pS2Freq, "Freq", { 396, 408, 66, 100 }, subOff (pS2On));
    d (pS2Width, "Width", { 464, 408, 66, 100 }, subOff (pS2On)); d (pS2Smooth, "Smooth", { 532, 408, 66, 100 }, subOff (pS2On));
    card ({ 616, 352, 264, 188 }, "FINISH", "TONE, STABILISE, SWAP, SOLO");
    dial (pToneAmt, "Tone", { 624, 374, 62, 82 }); dial (pStabAmt, "Stabilise", { 686, 374, 62, 82 });
    dial (pSwapAmt, "Swap", { 748, 374, 62, 82 }); d (pSwapFreq, "Swap Below", { 810, 374, 62, 82 }, [this] { return typed.getParam (pSwapAmt) < 0.5f; });
    choiceKeys (pToneType, { "Tube", "Tape" }, { 624, 462, 62, 20 }, 64, 0, 9.0f);
    {
        const char* nm[6] = { "OFF", "SUB 1", "SUB 2", "TONE", "STABILISE", "ALL ADDED" };
        for (int i = 0; i < 6; ++i)
            markChoice (key (nm[i], { 624 + (i % 3) * 84, 486 + (i / 3) * 24, 80, 20 }, 8.0f, [this, i] { return juce::roundToInt (typed.getParam (pBassSolo)) == i; },
                             [this, i] { typed.setParamFromUi (pBassSolo, (float) i); }, typed.paramHelp (pBassSolo)), pBassSolo);
    }
    toggleKey (pWetOnly, "WET ONLY", { 404, 554, 92, 28 }, 9.0f);

    //==========================================================================
    // PAGE 3: GAME. The band, then the combo and the hits on the glass, then WEIGHT and EVERY SPEAKER.
    beginPage (2);
    gameBand (pWeight, "Weight");                                              // the game dial, THE GAME SENDS, Distance (SkGameBand.h)
    {
        const juce::Rectangle<int> G (30, 206, 840, 190);
        const int split = 470, split2 = 672;
        panel ({ 20, 198, 860, 206 });
        glass (G, [this, G, split, split2] (juce::Graphics& g, juce::Rectangle<float> pad)
        {
            g.setColour (kTextDim.withAlpha (0.28f)); g.fillRect ((float) (split - G.getX()), pad.getY() + 8.0f, 1.0f, pad.getHeight() - 16.0f);
            drawOn (g, gCombo, G, [this] (juce::Graphics& gg, juce::Rectangle<float> r) { drawCombo (gg, r); });
            g.fillRect ((float) (split2 - G.getX()), pad.getY() + 8.0f, 1.0f, pad.getHeight() - 16.0f);
            drawOn (g, gHits, G, [this] (juce::Graphics& gg, juce::Rectangle<float> r) { drawPad (gg, r); });
            drawBlend (g, juce::Rectangle<int> (split2 + 2, 210, G.getRight() - 4 - split2 - 2, G.getBottom() - 4 - 210).translated (-G.getX(), -G.getY()).toFloat());
        }, false, false);
        auto* gs = const_cast<sk::con::Screen*> (currentGlass);
        gCombo = attachArea ({ 34, 210, split - 36, G.getBottom() - 4 - 210 }, gs, kCombo, "Drag the dashed line up or down: Level. Wheel: Level. Double-click: reset it. The trace is the thump level of the last 8 seconds.");
        gHits = attachArea ({ split + 2, 210, split2 - split - 4, G.getBottom() - 4 - 210 }, gs, kPad, tipPad);
    }
    card ({ 20, 412, 560, 128 }, "SHAPE AND COLOUR", "THE SHAPES' OWN DIALS, ABOVE THE LOW END");
    {
        const int w9 = 60;
        auto a9 = [w9] (int i) { return juce::Rectangle<int> (28 + i * w9, 436, w9, 98); };
        d (pPWidth, "Pulse Width", a9 (0), shapeIs ({ 3 })); d (pPwmRate, "PWM Rate", a9 (1), shapeIs ({ 3 })); d (pPwmDepth, "PWM Depth", a9 (2), shapeIs ({ 3 }));
        d (pDetune, "Detune", a9 (3), shapeIs ({ 4 })); d (pSawSpread, "Saw Spread", a9 (4), shapeIs ({ 4 })); dial (pLock, "Lock", a9 (5));
        dial (pSmall, "Small Spkr", a9 (6)); dial (pClick, "Click", a9 (7)); dial (pAir, "Air", a9 (8));
    }
    card ({ 588, 412, 292, 128 }, "EVERY SPEAKER");
    screen ({ 596, 430, 276, 104 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::drawMeters (g, r.reduced (6.0f, 4.0f), meters); });
    toggleKey (pWetOnly, "WET ONLY", { 404, 554, 92, 28 }, 9.0f);
    beginPage (0);
    layerTick(); if (typed.getParam (pSize) > 0.0f && layerSel == thd::graph::lThump) pickLayer (thd::graph::lSlow);
    enable3D (ThudAssets::getNamedResource, "Thud");                       // the 3D look (a test, off by default): plates for every page in Assets/
}
