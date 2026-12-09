#include "ThudEditor.h"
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
    title (g, r, "DETECTOR . 8 S");
    const auto a = r.reduced (14.0f, 28.0f).withTrimmedBottom (big ? 14.0f : 6.0f);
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
            const float th = a.getHeight() * 0.35f * juce::jlimit (0.0f, 1.0f, s.thump);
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
    g.setColour (kTextDim); g.setFont (mono (8.0f));
    g.drawText ("0 DB", a.withHeight (11.0f).translated (3.0f, 1.0f), juce::Justification::topLeft, false);
    g.drawText ("-72", a.withTrimmedTop (a.getHeight() - 11.0f).translated (3.0f, -1.0f), juce::Justification::bottomLeft, false);
    g.setColour (kLit); g.drawText ("BAND", a.withTrimmedLeft (40.0f).withHeight (11.0f), juce::Justification::topLeft, false);
    g.setColour (kText); g.drawText ("THRESH", a.withTrimmedLeft (74.0f).withHeight (11.0f), juce::Justification::topLeft, false);
    g.setColour (kTextDim); g.drawText ("SLOW", a.withTrimmedLeft (120.0f).withHeight (11.0f), juce::Justification::topLeft, false);
}

// the next thump: its waveform with the attack ramp, the pitch falling (or rising) into Pitch, and the decay; the curve under it is the pitch
void ThudConsole::drawPreview (juce::Graphics& g, juce::Rectangle<float> r, bool big)
{
    using namespace sk::game;
    title (g, r, "THE NEXT THUMP");
    const auto pg = pgeom (r, big);
    const auto a = pg.a;
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (a, 3.0f);
    grid (g, a, 8, 4);
    const float f0 = pg.f0, len = pg.len, drop = pg.drop, att = pg.att;
    const int shape = juce::roundToInt (typed.getParam (pShape));
    const float pw = typed.getParam (pPWidth) * 0.01f, det = typed.getParam (pDetune), spr = typed.getParam (pSawSpread) * 0.01f;
    const float dropT = std::max (len / 5.0f, drop < 0.0f ? att * 0.5f : 0.0f), span = pg.span;
    const int W = (int) a.getWidth();
    const float mid = a.getY() + a.getHeight() * 0.40f, amp = a.getHeight() * 0.34f;
    juce::Path wave, env, sweep;
    float ph = 0.0f, ph2[3] = { 0.0f, 0.31f, 0.67f };
    const int steps = W * 6;
    for (int i = 0; i <= steps; ++i)
    {
        const float t = span * (float) i / (float) steps, dt = span / (float) steps;
        const float semis = drop * std::exp (-t / dropT), f = f0 * std::pow (2.0f, semis / 12.0f);
        const float ramp = t < att ? 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * t / std::max (1.0e-4f, att)) : 1.0f;
        const float e = ramp * std::exp (-6.9078f * std::max (0.0f, t - att) / len);
        ph += f * dt; ph -= std::floor (ph);
        float s = 0.0f;
        switch (shape)
        {
            case 0: s = std::sin (juce::MathConstants<float>::twoPi * ph); break;
            case 1: s = 4.0f * std::abs (ph - 0.5f) - 1.0f; break;
            case 2: s = std::tanh (3.0f * std::sin (juce::MathConstants<float>::twoPi * ph)) * 0.8f; break;
            case 3: { const float w = juce::jlimit (0.05f, 0.95f, pw + 0.0f); s = (ph < w ? 1.0f : -1.0f) * 0.55f; s = std::tanh (1.6f * s) * 0.9f; break; }
            default:
            {
                float sum = 0.0f;
                for (int k = 0; k < 3; ++k)
                {
                    const float d = (float) (k - 1) * det * 0.0006f * spr * 4.0f; ph2[k] += f * (1.0f + d) * dt; ph2[k] -= std::floor (ph2[k]);
                    sum += 2.0f * ph2[k] - 1.0f;
                }
                s = sum / 3.0f * 0.85f; break;
            }
        }
        const float x = a.getX() + a.getWidth() * (float) i / (float) steps;
        const float y = mid - amp * e * s;
        if (i == 0) wave.startNewSubPath (x, y); else wave.lineTo (x, y);
        if ((i % 6) == 0)
        {
            const float ye = mid - amp * e; if (i == 0) env.startNewSubPath (x, ye); else env.lineTo (x, ye);
        }
        const float fy = a.getBottom() - 6.0f - (a.getHeight() * 0.18f) * juce::jlimit (0.0f, 1.0f, (f - 20.0f) / 180.0f);
        if ((i % 6) == 0) { if (i == 0) sweep.startNewSubPath (x, fy); else sweep.lineTo (x, fy); }
    }
    g.setColour (kLit.withAlpha (0.4f)); g.strokePath (env, juce::PathStrokeType (1.0f));
    g.setColour (kLit); g.strokePath (wave, juce::PathStrokeType (1.4f));
    g.setColour (kText.withAlpha (0.85f)); g.strokePath (sweep, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved));
    // a playhead when a thump is playing
    if (haveView && view.thump > 0.02f)
    {
        g.setColour (kText.withAlpha (0.6f)); g.fillEllipse (a.getX() + 6.0f, a.getY() + 6.0f, 6.0f, 6.0f);
    }
    g.setColour (kTextDim); g.setFont (mono (8.5f));
    g.drawText (juce::String (f0, 1) + " HZ  .  " + juce::String (juce::roundToInt (len * 1000.0f)) + " MS  .  DROP " + juce::String (drop, 1) + " ST",
                a.withHeight (12.0f).translated (4.0f, 2.0f), juce::Justification::topLeft, false);
    g.drawText (juce::String (kShapeNames[juce::jlimit (0, 4, shape)]).toUpperCase(), a.withHeight (12.0f).translated (-4.0f, 2.0f), juce::Justification::topRight, false);
}

// the status line: hits, voices, the pitch now and the last hit
void ThudConsole::drawState (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (kText); g.setFont (mono (9.5f));
    g.drawText ("HITS " + juce::String ((int) (haveView ? view.hits : 0u)) + "   .   VOICES " + juce::String (haveView ? view.voices : 0) + "   .   NOW "
                + juce::String (haveView ? view.pitchNow : 0.0f, 1) + " HZ   .   LAST HIT " + juce::String (haveView ? view.lastPitch : 0.0f, 1) + " HZ",
                r.reduced (10.0f, 0.0f), juce::Justification::centredLeft, false);
    g.setColour (kTextDim); g.setFont (mono (8.5f));
    g.drawText ("ALWAYS LOW END: THE THUMP STAYS BELOW LOCK x ITS NOTE", r.reduced (10.0f, 0.0f), juce::Justification::centredRight, false);
}

// 3 BLEND: how loud the thump is and how far Make Room turns the sound's own lows down
void ThudConsole::drawBlend (juce::Graphics& g, juce::Rectangle<float> r)
{
    sk::game::title (g, r, "THUMP VS SOUND");
    const auto a = r.reduced (10.0f, 26.0f).withTrimmedBottom (2.0f);
    const char* nm[3] = { "THUMP", "HARD", "ROOM" };
    const float val[3] = { haveView ? view.thump : 0.0f, haveView ? view.lastHard : 0.0f, haveView ? view.duck : 0.0f };
    const float w = a.getWidth() / 3.0f;
    for (int i = 0; i < 3; ++i)
    {
        const auto col = juce::Rectangle<float> (a.getX() + w * (float) i + 6.0f, a.getY() + 4.0f, w - 12.0f, a.getHeight() - 20.0f);
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRect (col);
        const float h = col.getHeight() * juce::jlimit (0.0f, 1.0f, val[i]);
        g.setColour (i == 2 ? kTextDim : kLit);
        if (i == 2) g.fillRect (col.withHeight (h));                 // Make Room goes down from the top: the sound's lows turned down
        else g.fillRect (col.withTrimmedTop (col.getHeight() - h));
        g.setColour (kTextDim); g.setFont (mono (8.0f)); g.drawText (nm[i], juce::Rectangle<float> (col.getX() - 4.0f, col.getBottom() + 3.0f, col.getWidth() + 8.0f, 12.0f), juce::Justification::centred, false);
    }
}

// 4 OUT: the level in and out and what the limiter takes off
void ThudConsole::drawOut (juce::Graphics& g, juce::Rectangle<float> r)
{
    sk::game::title (g, r, "LEVELS");
    const auto a = r.reduced (10.0f, 26.0f).withTrimmedBottom (2.0f);
    const char* nm[3] = { "IN", "OUT", "LIM" };
    const float val[3] = { haveView ? view.inLevel : 0.0f, haveView ? view.outLevel : 0.0f, haveView ? juce::jlimit (0.0f, 1.0f, view.limGr / 6.0f) : 0.0f };
    const float w = a.getWidth() / 3.0f;
    for (int i = 0; i < 3; ++i)
    {
        const auto col = juce::Rectangle<float> (a.getX() + w * (float) i + 5.0f, a.getY() + 4.0f, w - 10.0f, a.getHeight() - 20.0f);
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRect (col);
        const float h = col.getHeight() * juce::jlimit (0.0f, 1.0f, val[i]);
        g.setColour (i == 2 ? kTextDim : kLit);
        if (i == 2) g.fillRect (col.withHeight (h)); else g.fillRect (col.withTrimmedTop (col.getHeight() - h));
        g.setColour (kTextDim); g.setFont (mono (8.0f)); g.drawText (nm[i], juce::Rectangle<float> (col.getX() - 4.0f, col.getBottom() + 3.0f, col.getWidth() + 8.0f, 12.0f), juce::Justification::centred, false);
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
        g.setFont (mono (9.0f)); g.drawText (rows[k].nm, juce::Rectangle<float> (c.getX(), r.getY() + 3.0f, c.getWidth(), 14.0f), juce::Justification::centredLeft, false);
        g.setColour (kLit); g.drawText (fmt (rows[k].f (wNow), rows[k].dec) + rows[k].unit, juce::Rectangle<float> (c.getX(), r.getY() + 3.0f, c.getWidth(), 14.0f), juce::Justification::centredRight, false);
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
ThudConsole::PGeom ThudConsole::pgeom (juce::Rectangle<float> r, bool big) const
{
    PGeom q;
    q.a = r.reduced (14.0f, 28.0f).withTrimmedBottom (big ? 14.0f : 6.0f);
    q.f0 = haveView ? view.effPitch : typed.getParam (pPitch); q.len = haveView ? view.effLen : typed.getParam (pLength) * 0.001f;
    q.drop = haveView ? view.effDrop : typed.getParam (pDrop); q.att = haveView ? view.effAtt : typed.getParam (pAttack) * 0.001f;
    q.span = spanLock > 0.0f ? spanLock : std::max (0.12f, q.att + q.len * 1.15f);
    q.mid = q.a.getY() + q.a.getHeight() * 0.40f; q.amp = q.a.getHeight() * 0.34f;
    return q;
}
float ThudConsole::PGeom::xOf (float t) const { return a.getX() + a.getWidth() * t / span; }
float ThudConsole::PGeom::tOf (float x) const { return span * (x - a.getX()) / std::max (1.0f, a.getWidth()); }
float ThudConsole::PGeom::yOfF (float f) const { return a.getBottom() - 6.0f - (a.getHeight() * 0.18f) * juce::jlimit (0.0f, 1.0f, (f - 20.0f) / 180.0f); }
float ThudConsole::PGeom::fOfY (float y) const { return 20.0f + 180.0f * juce::jlimit (0.0f, 1.0f, (a.getBottom() - 6.0f - y) / (a.getHeight() * 0.18f)); }
juce::Point<float> ThudConsole::PGeom::handle (int h) const
{
    switch (h)
    {
        case 0: return { xOf (att + len * 0.2007f), mid - amp * 0.25f };      // Length: where the decay has fallen to a quarter
        case 1: return { a.getRight() - 10.0f, yOfF (f0) };                     // Pitch: where the sweep settles
        case 2: return { a.getX() + 8.0f, yOfF (f0 * std::pow (2.0f, drop / 12.0f)) };   // Drop: where the sweep starts
        default: return { xOf (att), mid - amp };                               // Attack: the top of the ramp
    }
}
juce::Rectangle<float> ThudConsole::weightCol (juce::Rectangle<float> r, int k) const
{
    const float cw = r.getWidth() / 3.0f;
    return { r.getX() + cw * (float) k + 8.0f, r.getY() + 20.0f, cw - 16.0f, r.getHeight() - 44.0f };
}
juce::Rectangle<float> ThudConsole::scopeArea (juce::Rectangle<float> r) const { return r.reduced (14.0f, 28.0f).withTrimmedBottom (6.0f); }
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
    openG.clear(); spanLock = 0.0f;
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
            if (! haveView || view.slowDb < -90.0f) return -1;
            const float y = a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, (view.thrDb + 72.0f) / 72.0f);
            if (std::abs (p.y - y) < 14.0f && a.expanded (4.0f).contains (p)) { cur = juce::MouseCursor::UpDownResizeCursor; return 0; }
            return -1;
        }
        case kPreview:
        {
            const auto q = pgeom (r, false); int best = -1; float bd = 20.0f;
            for (int h = 0; h < 4; ++h) { const float d = p.getDistanceFrom (q.handle (h)); if (d < bd) { bd = d; best = h; } }
            if (best >= 0) cur = (best == 1 || best == 2) ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::LeftRightResizeCursor;
            return best;
        }
        case kWeight:
        {
            for (int k = 0; k < 3; ++k) if (weightCol (r, k).expanded (6.0f, 0.0f).contains (p)) { cur = juce::MouseCursor::LeftRightResizeCursor; return k; }
            return -1;
        }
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
    if (gr.kind == kPreview) spanLock = pgeom (r, false).span;               // the time axis stays put while a handle is held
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
    switch (gr.kind)
    {
        case kScope:
        {
            const auto a = scopeArea (r); if (! haveView) return;
            const float db = -72.0f + 72.0f * juce::jlimit (0.0f, 1.0f, (a.getBottom() - p.y) / a.getHeight());
            gset (pSens, (18.0f + view.slowDb - db) / 0.15f);               // the engine's threshold: slow level + 18 dB - 0.15 per Sensitivity %
            break;
        }
        case kPreview:
        {
            const auto q = pgeom (r, false);
            switch (gr.handle)
            {
                case 0: { const float eff = std::max (0.02f, (q.tOf (p.x) - q.att) / 0.2007f); gset (pLength, typed.getParam (pLength) * eff / std::max (0.02f, q.len)); break; }
                case 1: { const float eff = q.fOfY (p.y); gset (pPitch, typed.getParam (pPitch) * eff / std::max (1.0f, q.f0)); break; }
                case 2: { const float fs = q.fOfY (p.y), effDrop = 12.0f * std::log2 (std::max (1.0f, fs) / std::max (1.0f, q.f0)); gset (pDrop, typed.getParam (pDrop) + (effDrop - q.drop)); break; }
                default: gset (pAttack, q.tOf (p.x) * 1000.0f); break;
            }
            break;
        }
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
        case kScope: bumpClamped (pSens, 30.0f); break;                                         // anywhere on the scope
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
        case kScope: reset (pSens); break;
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
            const auto a = scopeArea (r); if (! haveView || view.slowDb < -90.0f) return;
            const float y = a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, (view.thrDb + 72.0f) / 72.0f);
            handleDot ({ a.getRight() - 9.0f, y }, held || (gr.inside && gr.hover >= 0));
            if (gr.inside || held) readout ("THRESHOLD " + juce::String (view.thrDb, 0) + " DB . SENS " + juce::String (juce::roundToInt (typed.getParam (pSens))) + " %", a);
            break;
        }
        case kPreview:
        {
            const auto q = pgeom (r, false); const char* nm[4] = { "LENGTH", "PITCH", "DROP", "ATTACK" };
            const int lit = held ? gr.handle : (gr.inside ? gr.hover : -1);
            for (int h = 0; h < 4; ++h) handleDot (q.handle (h), h == lit);
            if (lit >= 0)
            {
                const juce::String v = lit == 0 ? juce::String (juce::roundToInt (q.len * 1000.0f)) + " MS" : lit == 1 ? juce::String (q.f0, 1) + " HZ" : lit == 2 ? juce::String (q.drop, 1) + " ST" : juce::String (juce::roundToInt (q.att * 1000.0f)) + " MS";
                readout (juce::String (nm[lit]) + " " + v, q.a);
            }
            break;
        }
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
        hist.push_back ({ view.fastDb, view.slowDb, view.thrDb, hit, view.thump });
        // Auto Sensitivity: show the countdown; when an answer comes, set the dial (a window opened later skips an old answer)
        if (! autoSeen) { autoSeen = true; lastAuto = view.autoDone; }
        if (autoKey != nullptr)
        {
            juce::String t = autoKey->text;
            if (view.autoDone != lastAuto)
            {
                lastAuto = view.autoDone; autoShow = 90;
                if (view.autoSens >= 0.0f) { typed.setParamFromUi (pSens, (float) juce::roundToInt (view.autoSens)); t = "SENS " + juce::String (juce::roundToInt (view.autoSens)) + " %"; }
                else t = "NO HITS HEARD";
            }
            else if (view.autoProgress >= 0.0f) t = "LISTENING " + juce::String (juce::roundToInt (8.0f * (1.0f - view.autoProgress))) + " S";
            else if (autoShow > 0) { if (--autoShow == 0) t = "AUTO SENS"; }
            else t = "AUTO SENS";
            if (t != autoKey->text) { autoKey->text = t; autoKey->repaint(); }
        }
        while (hist.size() > 240) hist.pop_front();
    }
    { float m8[8]; const int mk = typed.copyMeters (m8); float w8[8]; typed.copyWetMeters (w8); meters.update (m8, mk, w8); }
    if (swellOff != nullptr) swellOff->setVisible (getPage() == 0 && typed.getParam (pMode) > 0.5f);
    if (weightScreen != nullptr && weightScreen->isShowing()) weightScreen->repaint();
    for (auto& gr : grabs) if (gr->inside && gr->isShowing()) gr->repaintUnder();
    for (auto& c : cycles)
    {
        const auto& pi = typed.info (c.second); const int i = juce::roundToInt (typed.getParam (c.second));
        const juce::String t = juce::isPositiveAndBelow (i, pi.numChoices) ? juce::String (pi.choices[i]).toUpperCase() : juce::String();
        if (c.first->text != t) { c.first->text = t; c.first->repaint(); }
    }
}

ThudConsole::ThudConsole (ThudProcessor& p) : Console (p, "Thud", "Low-end designer . tuned thump", kW, kH), typed (p)
{
    const juce::String tipScope = "Drag the threshold line (the dot at its right end) up or down: that is Sensitivity. Wheel: Sensitivity. Double-click: reset it.";
    const juce::String tipW = "Drag a dot across: Weight. Shift-drag up or down: that graph's own Pitch, Length or Drop. Wheel: fine change. Double-click: reset (Shift: the curve's own setting).";
    const juce::String tipPrev = "Drag a dot: Length (along the decay), Pitch (where the sweep settles), Drop (where it starts) and Attack (the top of the ramp). Wheel over a dot: fine change. Double-click a dot: reset it.";

    // MAIN: four columns in the order of the signal. 1 LISTEN (the detector finds the hits) > 2 THE THUMP (the tone each hit fires)
    // > 3 BLEND (the thump against the sound) > 4 OUT; each column has its graph on top and its own controls and keys under it.
    const int y0 = 64, y1 = 606;
    panel ({ 20, y0, 228, y1 - y0 }); panel ({ 256, y0, 300, y1 - y0 }); panel ({ 564, y0, 170, y1 - y0 }); panel ({ 742, y0, 138, y1 - y0 });
    label ("1  LISTEN", { 34, 69, 160, 14 }); label (">>", { 228, 69, 18, 14 });
    label ("2  THE THUMP", { 270, 69, 200, 14 }); label (">>", { 536, 69, 18, 14 });
    label ("3  BLEND", { 578, 69, 120, 14 }); label (">>", { 714, 69, 18, 14 });
    label ("4  OUT", { 756, 69, 100, 14 });

    auto addScreen = [this] (int id, juce::Rectangle<int> b, std::function<void (juce::Graphics&, juce::Rectangle<float>)> draw)
    {
        auto sc = std::make_unique<sk::con::Screen>(); sc->draw = std::move (draw); sc->setBounds (b); popPanels[(size_t) id]->addAndMakeVisible (*sc);
        popScreens.push_back (std::move (sc)); return popScreens.back().get();
    };
    const int ptun = popPanel ("TUNING", "Snap to Key pulls the thump's note to the nearest note of the Scale (0 leaves it free, 100 is in key). Fine detunes it in cents.", 420, 204, { 300, 300 });
    popDial (ptun, pSnap, "Snap to Key", { 12, 32, 98, 118 }); popDial (ptun, pFine, "Fine", { 108, 32, 98, 118 }); popCycle (ptun, pRoot, { 222, 44, 176, 30 }); popCycle (ptun, pScale, { 222, 88, 176, 30 });
    const int pshp = popPanel ("SHAPE", "The shapes' own dials. Pulse Width and PWM move the Pulse; Detune and Saw Spread are for the Super Saw. Low-End Lock keeps every shape thick and low: the tone is low-passed at this multiple of its note.", 640, 204, { 130, 300 });
    popDial (pshp, pPWidth, "Pulse Width", { 12, 32, 98, 118 }); popDial (pshp, pPwmRate, "PWM Rate", { 108, 32, 98, 118 }); popDial (pshp, pPwmDepth, "PWM Depth", { 204, 32, 98, 118 });
    popDial (pshp, pDetune, "Detune", { 300, 32, 98, 118 }); popDial (pshp, pSawSpread, "Saw Spread", { 396, 32, 98, 118 }); popDial (pshp, pLock, "Low-End Lock", { 492, 32, 98, 118 });
    const int pcol = popPanel ("COLOUR", "Small Speaker adds the octave above so a laptop can hear the thump. Click and Air are the only things above the low end. Humanize varies every thump a little (the Seed picks which way).", 540, 204, { 180, 300 });
    popDial (pcol, pSmall, "Small Speaker", { 12, 32, 98, 118 }); popDial (pcol, pClick, "Click", { 108, 32, 98, 118 }); popDial (pcol, pAir, "Air", { 204, 32, 98, 118 });
    popDial (pcol, pHuman, "Humanize", { 300, 32, 98, 118 }); popDial (pcol, pSeed, "Seed", { 396, 32, 98, 118 });
    const int pwt = popPanel ("WEIGHT", "There is no ladder: Weight is one dial for size. 50 leaves Pitch, Length and Drop as set; lower makes the thump lighter, higher heavier. The graphs show what it does to each. Hard Hits makes loud hits deeper and rougher.", 600, 278, { 150, 150 });
    popDial (pwt, pWeight, "Weight", { 380, 32, 98, 118 }); popDial (pwt, pHardHit, "Hard Hits", { 484, 32, 98, 118 });
    weightScreen = addScreen (pwt, { 12, 30, 360, 190 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawWeight (g, r); });
    attach (*popPanels[(size_t) pwt], weightScreen, kWeight, false, tipW);
    {
        auto* sc = addScreen (pwt, { 380, 156, 208, 64 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
        {
            g.setColour (kTextDim); g.setFont (mono (8.0f));
            g.drawFittedText ("Pitch x 2^-w, Length x 2^(1.2 w), Drop + 4 w, where w is Weight from -1 (0 %) to +1 (100 %).", r.reduced (6.0f, 4.0f).toNearestInt(), juce::Justification::topLeft, 5);
        });
        (void) sc;
    }


    // 1 LISTEN: the detector
    attach (*this, screen ({ 28, 86, 212, 128 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawScope (g, r, false); }), kScope, true, tipScope);
    dial (pSens, "Sensitivity", { 26, 222, 116, 136 });
    autoKey = key ("AUTO SENS", { 148, 236, 92, 28 }, 9.5f, [this] { return haveView && view.autoProgress >= 0.0f; },
                   [this] { typed.sendCommand (haveView && view.autoProgress >= 0.0f ? thd::Dsp::cmdAutoStop : thd::Dsp::cmdAutoSens); },
                   "Auto Sensitivity: play the sound and click. Thud listens for up to 8 s (click again to stop sooner) and sets Sensitivity so the hits clear the threshold and the sound between them does not.");
    label ("LISTEN TO", { 150, 280, 90, 12 });
    cycleKey (pListen, { 148, 294, 92, 28 });
    dial (pRetrig, "Retrigger", { 26, 366, 72, 100 }); dial (pLook, "Look-ahead", { 98, 366, 72, 100 }); dial (pPreroll, "Pre-roll", { 170, 366, 72, 100 });
    dial (pHpf, "Det High-pass", { 26, 476, 72, 100 }); dial (pLpf, "Det Low-pass", { 98, 476, 72, 100 });
    {
        auto* sc = screen ({ 172, 480, 68, 92 }, [] (juce::Graphics& g, juce::Rectangle<float> r)
        { g.setColour (kTextDim); g.setFont (mono (7.5f)); g.drawFittedText ("THE BAND THE DETECTOR HEARS", r.reduced (5.0f).toNearestInt(), juce::Justification::centred, 4); });
        (void) sc;
    }

    // 2 THE THUMP: the tone each hit fires
    attach (*this, screen ({ 264, 86, 284, 128 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawPreview (g, r, false); }), kPreview, true, tipPrev);
    label ("SHAPE", { 266, 220, 120, 12 }); label ("VELOCITY", { 462, 220, 86, 12 });
    {
        auto* k = key ({}, { 264, 234, 118, 26 }, 9.5f, [] { return false; }, [this] { sk::slate::pickChoice (typed, pShape, cycles); }, typed.paramHelp (pShape) + " Click to choose.");
        cycles.push_back ({ k, pShape });
        key ("SHAPE...", { 386, 234, 72, 26 }, 9.5f, [] { return false; }, [this, pshp] { openPop (pshp); }, "The shapes' own dials: Pulse Width, PWM, Detune, Saw Spread, Low-End Lock.");
    }
    cycleKey (pVelocity, { 462, 234, 86, 26 });
    dial (pPitch, "Pitch", { 262, 268, 72, 100 }); dial (pDrop, "Drop", { 334, 268, 72, 100 }); dial (pAttack, "Attack", { 406, 268, 72, 100 }); dial (pLength, "Length", { 478, 268, 72, 100 });
    dial (pWeight, "Weight", { 262, 376, 116, 136 }); dial (pHardHit, "Hard Hits", { 380, 392, 80, 104 });
    key ("WEIGHT...", { 466, 384, 82, 26 }, 9.5f, [] { return false; }, [this, pwt] { openPop (pwt); }, "What Weight does to Pitch, Length and Drop (a graph), and Hard Hits.");
    key ("TUNING...", { 466, 418, 82, 26 }, 9.5f, [] { return false; }, [this, ptun] { openPop (ptun); }, "Snap to Key, Fine, Root and Scale.");
    key ("COLOUR...", { 466, 452, 82, 26 }, 9.5f, [] { return false; }, [this, pcol] { openPop (pcol); }, "Small Speaker, Click, Air, Humanize and Seed.");
    key ("FIRE", { 264, 528, 138, 34 }, 11.0f, [] { return false; }, [this] { typed.sendCommand (thd::Dsp::cmdFire); }, "Fire one typical thump now at Level, with no sound going in.");
    key ("FIRE HARD", { 410, 528, 138, 34 }, 11.0f, [] { return false; }, [this] { typed.sendCommand (thd::Dsp::cmdFireHard); }, "Fire the hardest hit: full strength, lower, dropping further and with a saturated edge (the top case of Hard Hits).");
    swellOff = key ("SWELL MODE: OFF", { 264, 570, 284, 26 }, 9.0f, [] { return true; }, [this] { typed.setParamFromUi (pMode, 0.0f); }, "This session was saved with Swell mode on (it is no longer on the window). Click to go back to Hit.");
    swellOff->setVisible (false);

    // 3 BLEND: the thump against the sound
    screen ({ 572, 86, 154, 128 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawBlend (g, r); });
    dial (pRoom, "Make Room", { 570, 222, 79, 104 }); dial (pLevel, "Level", { 649, 222, 79, 104 });
    dial (pMix, "Mix", { 570, 334, 79, 104 }); dial (pLfeSend, "LFE Send", { 649, 334, 79, 104 });
    label ("ROUTE", { 574, 448, 140, 12 });
    cycleKey (pRoute, { 572, 462, 154, 26 });
    toggleKey (pAlign, "PHASE ALIGN", { 572, 496, 154, 26 }, 10.0f);
    screen ({ 572, 532, 154, 64 }, [] (juce::Graphics& g, juce::Rectangle<float> r)
    { g.setColour (kTextDim); g.setFont (mono (8.0f)); g.drawFittedText ("Make Room turns the sound's own lows down while the thump plays, so the two do not pile up.", r.reduced (7.0f, 5.0f).toNearestInt(), juce::Justification::topLeft, 5); });

    // 4 OUT
    screen ({ 750, 86, 122, 128 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawOut (g, r); });
    dial (pCeiling, "Ceiling", { 750, 222, 122, 120 }); dial (pOutput, "Output", { 750, 350, 122, 120 });
    toggleKey (pWetOnly, "WET ONLY", { 750, 482, 122, 28 }, 10.5f);
    screen ({ 750, 518, 122, 78 }, [] (juce::Graphics& g, juce::Rectangle<float> r)
    { g.setColour (kTextDim); g.setFont (mono (8.0f)); g.drawFittedText ("A bass-safe limiter keeps the sound and the thump under the Ceiling. Wet Only: the thump alone.", r.reduced (7.0f, 5.0f).toNearestInt(), juce::Justification::topLeft, 6); });

    // one line along the bottom: what the thump is doing
    panel ({ 20, 612, 860, 32 });
    screen ({ 26, 616, 848, 24 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawState (g, r); });

    //==========================================================================
    // PAGE 2 (EXTRAS) and PAGE 3 (GAME): the detector and the next thump stay visible above the settings
    thirdPageKey ("GAME", "The GAME page: the controls a game can drive, with their graphs and the 7.1 meters.");
    auto topGraph = [this, tipScope, tipPrev]
    {
        panel ({ 20, 64, 860, 126 });
        attach (*this, screen ({ 28, 72, 416, 110 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawScope (g, r, false); }), kScope, true, tipScope);
        attach (*this, screen ({ 456, 72, 416, 110 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawPreview (g, r, false); }), kPreview, true, tipPrev);
    };
    pageKey2.setVisible (false);                                              // no EXTRAS page: its settings are popovers on MAIN (the page numbers stay: 2 is GAME)

    //==========================================================================
    // PAGE 3: GAME
    beginPage (2);
    gameBand (pWeight, "Weight");                                              // the game dial, THE GAME SENDS, Distance (SkGameBand.h)
    panel ({ 20, 198, 560, 140 }); panel ({ 588, 198, 292, 226 }); panel ({ 20, 346, 560, 296 }); panel ({ 588, 432, 292, 210 });
    label ("WEIGHT", { 34, 203, 260, 14 }); label ("HITS", { 602, 203, 200, 14 }); label ("COMBO", { 34, 351, 300, 14 }); label ("OUTPUT", { 602, 437, 200, 14 });
    attach (*this, screen ({ 28, 220, 544, 112 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawWeight (g, r); }), kWeight, true, tipW);
    attach (*this, screen ({ 596, 220, 276, 198 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawPad (g, r); }), kPad, true, "Click: fire a thump (the FIRE key). Shift-click: the hardest hit. The rings are the last eight hits.");
    attach (*this, screen ({ 28, 372, 544, 262 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawCombo (g, r); }), kCombo, true, "Drag the dashed line up or down: Level. Wheel: Level. Double-click: reset it. The trace is the thump level of the last 8 seconds.");
    screen ({ 596, 456, 276, 180 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::title (g, r, "EVERY SPEAKER"); sk::game::drawMeters (g, r.withTrimmedTop (22.0f).reduced (6.0f, 4.0f), meters); });
    beginPage (0);
}
