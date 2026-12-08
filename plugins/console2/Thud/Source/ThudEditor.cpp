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
    title (g, r, "THE DETECTOR . LAST 8 SECONDS");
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
    g.setColour (kLit); g.drawText ("BAND", a.withTrimmedLeft (60.0f).withHeight (11.0f), juce::Justification::topLeft, false);
    g.setColour (kText); g.drawText ("THRESHOLD", a.withTrimmedLeft (100.0f).withHeight (11.0f), juce::Justification::topLeft, false);
    g.setColour (kTextDim); g.drawText ("SLOW", a.withTrimmedLeft (190.0f).withHeight (11.0f), juce::Justification::topLeft, false);
}

// the next thump: its waveform with the attack ramp, the pitch falling (or rising) into Pitch, and the decay; the curve under it is the pitch
void ThudConsole::drawPreview (juce::Graphics& g, juce::Rectangle<float> r, bool big)
{
    using namespace sk::game;
    title (g, r, "THE NEXT THUMP . SHAPE, SWEEP, LENGTH");
    const auto a = r.reduced (14.0f, 28.0f).withTrimmedBottom (big ? 14.0f : 6.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (a, 3.0f);
    grid (g, a, 8, 4);
    const float f0 = haveView ? view.effPitch : typed.getParam (pPitch), len = haveView ? view.effLen : typed.getParam (pLength) * 0.001f;
    const float drop = haveView ? view.effDrop : typed.getParam (pDrop), att = haveView ? view.effAtt : typed.getParam (pAttack) * 0.001f;
    const int shape = juce::roundToInt (typed.getParam (pShape));
    const float pw = typed.getParam (pPWidth) * 0.01f, det = typed.getParam (pDetune), spr = typed.getParam (pSawSpread) * 0.01f;
    const float dropT = std::max (len / 5.0f, drop < 0.0f ? att * 0.5f : 0.0f), span = std::max (0.12f, att + len * 1.15f);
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

void ThudConsole::drawState (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> WHAT THE THUMP IS DOING", r.withHeight (22.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    const char* nm[4] = { "THUMP", "HARD HIT", "MAKE ROOM", "LIMITER" };
    const float val[4] = { haveView ? view.thump : 0.0f, haveView ? view.lastHard : 0.0f, haveView ? view.duck : 0.0f, haveView ? juce::jlimit (0.0f, 1.0f, view.limGr / 6.0f) : 0.0f };
    for (int i = 0; i < 4; ++i)
    {
        const float y = r.getY() + 28.0f + 17.0f * (float) i, x = r.getX() + 14.0f;
        g.setColour (kTextDim); g.setFont (mono (9.0f)); g.drawText (nm[i], juce::Rectangle<float> (x, y, 80.0f, 14.0f), juce::Justification::centredLeft, false);
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRect (x + 84.0f, y + 2.0f, 260.0f, 10.0f);
        g.setColour (kLit); g.fillRect (x + 84.0f, y + 2.0f, 260.0f * val[i], 10.0f);
    }
    g.setColour (kTextDim); g.setFont (mono (8.5f));
    g.drawFittedText ("HITS " + juce::String ((int) (haveView ? view.hits : 0u)) + "   VOICES " + juce::String (haveView ? view.voices : 0) + "   NOW "
                      + juce::String (haveView ? view.pitchNow : 0.0f, 1) + " HZ\nThe thump is a made tone, always below Lock times its pitch: it never turns into a click or a hiss. "
                      "Make Room turns the sound's own lows down while it plays, so the two do not pile up.",
                      juce::Rectangle<int> ((int) r.getX() + 380, (int) r.getY() + 28, (int) r.getWidth() - 400, 70), juce::Justification::topLeft, 6);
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
        const auto c = juce::Rectangle<float> (r.getX() + cw * (float) k + 8.0f, r.getY() + 20.0f, cw - 16.0f, r.getHeight() - 44.0f);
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
sk::con::Key* ThudConsole::cycleKey (int param, juce::Rectangle<int> b)
{
    auto* k = key ({}, b, 9.5f, [] { return false; }, [this, param] { sk::slate::pickChoice (typed, param, cycles); }, typed.paramHelp (param) + (typed.info (param).numChoices > 2 ? " Click to choose." : " Click to change."));
    cycles.push_back ({ k, param }); return k;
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
        while (hist.size() > 240) hist.pop_front();
    }
    { float m8[8]; const int mk = typed.copyMeters (m8); meters.update (m8, mk); }
    if (swellOff != nullptr) swellOff->setVisible (getPage() == 0 && typed.getParam (pMode) > 0.5f);
    if (weightScreen != nullptr && weightScreen->isShowing()) weightScreen->repaint();
    for (auto& c : cycles)
    {
        const auto& pi = typed.info (c.second); const int i = juce::roundToInt (typed.getParam (c.second));
        const juce::String t = juce::isPositiveAndBelow (i, pi.numChoices) ? juce::String (pi.choices[i]).toUpperCase() : juce::String();
        if (c.first->text != t) { c.first->text = t; c.first->repaint(); }
    }
}

ThudConsole::ThudConsole (ThudProcessor& p) : Console (p, "Thud", "Low-end designer . tuned thump", kW, kH), typed (p)
{
    panel ({ 20, 64, 860, 170 });
    screen ({ 28, 72, 416, 154 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawScope (g, r, false); });
    screen ({ 456, 72, 416, 154 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawPreview (g, r, false); });
    panel ({ 20, 242, 860, 280 }); panel ({ 20, 530, 860, 112 });

    label ("DETECT AND TUNE", { 34, 247, 300, 14 });
    dial (pSens, "Sensitivity", { 26, 270, 98, 118 }); dial (pRetrig, "Retrigger", { 126, 270, 98, 118 }); dial (pPitch, "Pitch", { 226, 270, 98, 118 });
    dial (pDrop, "Drop", { 326, 270, 98, 118 }); dial (pAttack, "Attack", { 426, 270, 98, 118 }); dial (pLength, "Length", { 526, 270, 98, 118 }); dial (pWeight, "Weight", { 626, 270, 98, 118 });
    dial (pLevel, "Level", { 26, 394, 98, 118 }); dial (pRoom, "Make Room", { 126, 394, 98, 118 }); dial (pMix, "Mix", { 226, 394, 98, 118 });
    dial (pOutput, "Output", { 326, 394, 98, 118 }); dial (pCeiling, "Ceiling", { 426, 394, 98, 118 });

    // what used to be page 2 (EXTRAS) is popovers on this page
    auto addScreen = [this] (int id, juce::Rectangle<int> b, std::function<void (juce::Graphics&, juce::Rectangle<float>)> draw)
    {
        auto sc = std::make_unique<sk::con::Screen>(); sc->draw = std::move (draw); sc->setBounds (b); popPanels[(size_t) id]->addAndMakeVisible (*sc);
        popScreens.push_back (std::move (sc)); return popScreens.back().get();
    };
    const int pdet = popPanel ("DETECTOR", "The detector listens to the sound between the high-pass and the low-pass. Look-ahead is how far ahead it sees (the sound is held back so the thump lands on the front of the hit; this is latency). Pre-roll holds the sound back more for a Swell.", 420, 204, { 160, 190 });
    popDial (pdet, pHpf, "Det High-pass", { 12, 32, 98, 118 }); popDial (pdet, pLpf, "Det Low-pass", { 108, 32, 98, 118 }); popDial (pdet, pLook, "Look-ahead", { 204, 32, 98, 118 }); popDial (pdet, pPreroll, "Pre-roll", { 300, 32, 98, 118 });
    const int ptun = popPanel ("TUNING", "Snap to Key pulls the thump's note to the nearest note of the Scale (0 leaves it free, 100 is in key). Fine detunes it in cents.", 420, 204, { 360, 190 });
    popDial (ptun, pSnap, "Snap to Key", { 12, 32, 98, 118 }); popDial (ptun, pFine, "Fine", { 108, 32, 98, 118 }); popCycle (ptun, pRoot, { 222, 44, 176, 30 }); popCycle (ptun, pScale, { 222, 88, 176, 30 });
    const int pshp = popPanel ("SHAPE", "The shapes' own dials. Pulse Width and PWM move the Pulse; Detune and Saw Spread are for the Super Saw. Low-End Lock keeps every shape thick and low: the tone is low-passed at this multiple of its note.", 640, 204, { 130, 200 });
    popDial (pshp, pPWidth, "Pulse Width", { 12, 32, 98, 118 }); popDial (pshp, pPwmRate, "PWM Rate", { 108, 32, 98, 118 }); popDial (pshp, pPwmDepth, "PWM Depth", { 204, 32, 98, 118 });
    popDial (pshp, pDetune, "Detune", { 300, 32, 98, 118 }); popDial (pshp, pSawSpread, "Saw Spread", { 396, 32, 98, 118 }); popDial (pshp, pLock, "Low-End Lock", { 492, 32, 98, 118 });
    const int pcol = popPanel ("COLOUR", "Small Speaker adds the octave above so a laptop can hear the thump. Click and Air are the only things above the low end. Humanize varies every thump a little (the Seed picks which way).", 540, 204, { 180, 200 });
    popDial (pcol, pSmall, "Small Speaker", { 12, 32, 98, 118 }); popDial (pcol, pClick, "Click", { 108, 32, 98, 118 }); popDial (pcol, pAir, "Air", { 204, 32, 98, 118 });
    popDial (pcol, pHuman, "Humanize", { 300, 32, 98, 118 }); popDial (pcol, pSeed, "Seed", { 396, 32, 98, 118 });
    const int prou = popPanel ("OUTPUT AND ROUTING", "Route is where the thump goes on a surround track; LFE Send is how much goes to the LFE. Phase Align matches the thump to the first low half-wave of the hit. Listen: Thump Only mutes the sound; Detector plays what the detector hears.", 460, 204, { 240, 230 });
    popDial (prou, pLfeSend, "LFE Send", { 12, 32, 98, 118 }); popCycle (prou, pRoute, { 124, 36, 322, 28 }); popCycle (prou, pListen, { 124, 72, 322, 28 }); popToggle (prou, pAlign, "PHASE ALIGN", { 124, 108, 322, 28 }, 10.0f);
    const int pwt = popPanel ("WEIGHT", "There is no ladder: Weight is one dial for size. 50 leaves Pitch, Length and Drop as set; lower makes the thump lighter, higher heavier. The graphs show what it does to each. Hard Hits makes loud hits deeper and rougher.", 600, 278, { 150, 150 });
    popDial (pwt, pWeight, "Weight", { 380, 32, 98, 118 }); popDial (pwt, pHardHit, "Hard Hits", { 484, 32, 98, 118 });
    weightScreen = addScreen (pwt, { 12, 30, 360, 190 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawWeight (g, r); });
    {
        auto* sc = addScreen (pwt, { 380, 156, 208, 64 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
        {
            g.setColour (kTextDim); g.setFont (mono (8.0f));
            g.drawFittedText ("Pitch x 2^-w, Length x 2^(1.2 w), Drop + 4 w, where w is Weight from -1 (0 %) to +1 (100 %).", r.reduced (6.0f, 4.0f).toNearestInt(), juce::Justification::topLeft, 5);
        });
        (void) sc;
    }

    // the right-hand column
    {
        auto* k = key ({}, { 734, 270, 108, 30 }, 9.5f, [] { return false; }, [this] { sk::slate::pickChoice (typed, pShape, cycles); }, typed.paramHelp (pShape) + " Click to choose.");
        cycles.push_back ({ k, pShape });
        key ("...", { 846, 270, 26, 30 }, 11.0f, [] { return false; }, [this, pshp] { openPop (pshp); }, "The shapes' own dials: Pulse Width, PWM, Detune, Saw Spread, Low-End Lock.");
    }
    cycleKey (pVelocity, { 734, 306, 138, 30 });
    key ("WEIGHT...", { 734, 342, 138, 30 }, 10.0f, [] { return false; }, [this, pwt] { openPop (pwt); }, "What Weight does to Pitch, Length and Drop (a graph), and Hard Hits.");
    swellOff = key ("SWELL MODE: OFF", { 734, 378, 138, 30 }, 9.0f, [] { return true; }, [this] { typed.setParamFromUi (pMode, 0.0f); }, "This session was saved with Swell mode on (it is no longer on the window). Click to go back to Hit.");
    swellOff->setVisible (false);
    key ("FIRE", { 540, 396, 90, 36 }, 11.0f, [] { return false; }, [this] { typed.sendCommand (thd::Dsp::cmdFire); }, "Fire one typical thump now at Level, with no sound going in.");
    key ("FIRE HARD", { 636, 396, 120, 36 }, 11.0f, [] { return false; }, [this] { typed.sendCommand (thd::Dsp::cmdFireHard); }, "Fire the hardest hit: full strength, lower, dropping further and with a saturated edge (the top case of Hard Hits).");
    toggleKey (pWetOnly, "WET ONLY", { 762, 396, 110, 36 }, 10.5f);
    key ("DETECTOR...", { 540, 442, 130, 30 }, 10.0f, [] { return false; }, [this, pdet] { openPop (pdet); }, "The detector's band, Look-ahead and Pre-roll.");
    key ("TUNING...", { 676, 442, 80, 30 }, 10.0f, [] { return false; }, [this, ptun] { openPop (ptun); }, "Snap to Key, Fine, Root and Scale.");
    key ("COLOUR...", { 540, 478, 130, 30 }, 10.0f, [] { return false; }, [this, pcol] { openPop (pcol); }, "Small Speaker, Click, Air, Humanize and Seed.");
    key ("ROUTING...", { 676, 478, 196, 30 }, 10.0f, [] { return false; }, [this, prou] { openPop (prou); }, "Route, LFE Send, Phase Align and Listen.");
    screen ({ 28, 536, 844, 100 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawState (g, r); });

    //==========================================================================
    // PAGE 2 (EXTRAS) and PAGE 3 (GAME): the detector and the next thump stay visible above the settings
    thirdPageKey ("GAME", "The GAME page: the controls a game can drive, with their graphs and the 7.1 meters.");
    auto topGraph = [this]
    {
        panel ({ 20, 64, 860, 126 });
        screen ({ 28, 72, 416, 110 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawScope (g, r, false); });
        screen ({ 456, 72, 416, 110 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawPreview (g, r, false); });
    };
    pageKey2.setVisible (false);                                              // no EXTRAS page: its settings are popovers on MAIN (the page numbers stay: 2 is GAME)

    //==========================================================================
    // PAGE 3: GAME
    beginPage (2);
    topGraph();
    panel ({ 20, 198, 560, 140 }); panel ({ 588, 198, 292, 226 }); panel ({ 20, 346, 560, 296 }); panel ({ 588, 432, 292, 210 });
    label ("WEIGHT", { 34, 203, 260, 14 }); label ("HITS", { 602, 203, 200, 14 }); label ("COMBO", { 34, 351, 300, 14 }); label ("OUTPUT", { 602, 437, 200, 14 });
    screen ({ 28, 220, 544, 112 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawWeight (g, r); });
    screen ({ 596, 220, 276, 198 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawPad (g, r); });
    screen ({ 28, 372, 544, 262 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawCombo (g, r); });
    screen ({ 596, 456, 276, 180 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::title (g, r, "EVERY SPEAKER"); sk::game::drawMeters (g, r.withTrimmedTop (22.0f).reduced (6.0f, 4.0f), meters); });
    beginPage (0);
}
