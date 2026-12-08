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
    const char* nm[4] = { "THUMP", "SWELL", "MAKE ROOM", "LIMITER" };
    const float val[4] = { haveView ? view.thump : 0.0f, haveView ? view.swell : 0.0f, haveView ? view.duck : 0.0f, haveView ? juce::jlimit (0.0f, 1.0f, view.limGr / 6.0f) : 0.0f };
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

// the hit pad: the last eight hits as rings by strength, and the Weight ladder
void ThudConsole::drawPad (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace sk::game;
    title (g, r, "HITS . THE WEIGHT LADDER");
    const auto a = r.reduced (10.0f, 28.0f).withTrimmedBottom (8.0f);
    const auto pad = a.withTrimmedRight (92.0f), lad = a.withTrimmedLeft (a.getWidth() - 84.0f);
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
    // the ladder
    static const char* rung[8] = { "COLOSSAL", "BOSS", "SLAM", "BOOT", "PUNCH", "DOOR", "FOOTSTEP", "MOUSE" };
    const float w = typed.getParam (pWeight) * 0.01f;      // 0 = light, 1 = heavy
    const float rh = lad.getHeight() / 8.0f;
    for (int i = 0; i < 8; ++i)
    {
        const float lvl = 1.0f - (float) i / 7.0f;          // rung 0 is the heaviest
        const auto rr = juce::Rectangle<float> (lad.getX(), lad.getY() + rh * (float) i + 1.0f, lad.getWidth(), rh - 2.0f);
        const bool on = w + 0.07f >= lvl;
        g.setColour (on ? kLit.withAlpha (0.25f + 0.55f * (w >= lvl - 0.07f ? 1.0f : 0.0f)) : juce::Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (rr, 2.0f);
        g.setColour (on ? kText : kTextDim); g.setFont (mono (7.5f)); g.drawText (rung[i], rr, juce::Justification::centred, false);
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
    auto* topA = screen ({ 28, 72, 416, 154 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawScope (g, r, false); });
    auto* topB = screen ({ 456, 72, 416, 154 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawPreview (g, r, false); });
    panel ({ 20, 242, 860, 280 }); panel ({ 20, 530, 860, 112 });

    label ("DETECT AND TUNE", { 34, 247, 300, 14 });
    dial (pSens, "Sensitivity", { 26, 270, 98, 118 }); dial (pRetrig, "Retrigger", { 126, 270, 98, 118 }); dial (pPitch, "Pitch", { 226, 270, 98, 118 });
    dial (pDrop, "Drop", { 326, 270, 98, 118 }); dial (pAttack, "Attack", { 426, 270, 98, 118 }); dial (pLength, "Length", { 526, 270, 98, 118 }); dial (pWeight, "Weight", { 626, 270, 98, 118 });
    cycleKey (pMode, { 734, 284, 138, 34 }); cycleKey (pShape, { 734, 326, 138, 34 }); cycleKey (pVelocity, { 734, 368, 138, 34 });
    dial (pLevel, "Level", { 26, 394, 98, 118 }); dial (pRoom, "Make Room", { 126, 394, 98, 118 }); dial (pMix, "Mix", { 226, 394, 98, 118 });
    dial (pOutput, "Output", { 326, 394, 98, 118 }); dial (pCeiling, "Ceiling", { 426, 394, 98, 118 });
    key ("FIRE", { 540, 420, 90, 40 }, 11.0f, [] { return false; }, [this] { typed.sendCommand (thd::Dsp::cmdFire); }, "Fire one thump now at Level, with no sound going in.");
    key ("FIRE HARD", { 636, 420, 120, 40 }, 11.0f, [] { return false; }, [this] { typed.sendCommand (thd::Dsp::cmdFireStrong); }, "Fire one at full strength.");
    screen ({ 28, 536, 844, 100 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawState (g, r); });

    //==========================================================================
    thirdPageKey ("GAME", "The GAME page: the controls a game can drive, with their graphs and the 7.1 meters.");
    beginPage (1);
    panel ({ 20, 64, 860, 132 }); panel ({ 20, 204, 860, 132 }); panel ({ 20, 344, 860, 132 });
    label ("DETECTOR, TIMING AND KEY", { 34, 69, 400, 14 }); label ("THE SHAPES", { 34, 209, 300, 14 }); label ("COLOUR AND ROUTING", { 34, 349, 300, 14 });
    dial (pHpf, "Det High-pass", { 28, 88, 100, 104 }); dial (pLpf, "Det Low-pass", { 128, 88, 100, 104 }); dial (pLook, "Look-ahead", { 228, 88, 100, 104 });
    dial (pPreroll, "Pre-roll", { 328, 88, 100, 104 }); dial (pLock, "Low-End Lock", { 428, 88, 100, 104 }); dial (pSnap, "Snap to Key", { 528, 88, 100, 104 }); dial (pFine, "Fine", { 628, 88, 92, 104 });
    cycleKey (pRoot, { 734, 100, 138, 34 }); cycleKey (pScale, { 734, 146, 138, 34 });
    dial (pPWidth, "Pulse Width", { 28, 228, 100, 104 }); dial (pPwmRate, "PWM Rate", { 128, 228, 100, 104 }); dial (pPwmDepth, "PWM Depth", { 228, 228, 100, 104 });
    dial (pDetune, "Detune", { 328, 228, 100, 104 }); dial (pSawSpread, "Saw Spread", { 428, 228, 100, 104 }); dial (pSmall, "Small Speaker", { 528, 228, 100, 104 }); dial (pClick, "Click", { 628, 228, 92, 104 });
    dial (pAir, "Air", { 28, 368, 100, 104 }); dial (pHuman, "Humanize", { 128, 368, 100, 104 }); dial (pSeed, "Seed", { 228, 368, 100, 104 }); dial (pLfeSend, "LFE Send", { 328, 368, 100, 104 });
    toggleKey (pAlign, "PHASE ALIGN", { 450, 372, 200, 34 }, 10.5f);
    cycleKey (pRoute, { 450, 420, 200, 34 }); cycleKey (pListen, { 664, 420, 208, 34 });
    screen ({ 664, 364, 208, 48 }, [] (juce::Graphics& g, juce::Rectangle<float> r)
    { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText ("Listen: Thump Only plays just the made tone; Detector clicks each hit.", r.reduced (6.0f, 3.0f).toNearestInt(), juce::Justification::topLeft, 4); });
    screen ({ 28, 482, 844, 52 }, [] (juce::Graphics& g, juce::Rectangle<float> r)
    { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText ("Low-End Lock keeps every shape below that many times its pitch. Click and Air are the only things above the low end, and both start off. Phase Align nudges the thump so it adds to the sound's own low note instead of cancelling it. Route LFE Only sends the thump to the LFE alone on a 5.1 / 7.1 track.", r.reduced (6.0f, 4.0f).toNearestInt(), juce::Justification::topLeft, 5); });
    key ("GAME >", { 20, 544, 860, 40 }, 13.0f, [] { return false; }, [this] { setPage (2); }, "Distance, Swell, test hits and a whoosh, the hit pad, the Weight ladder and the 7.1 meters, for a game to drive.");

    //==========================================================================
    // PAGE 3: GAME
    beginPage (2);
    panel ({ 20, 64, 560, 276 }); panel ({ 588, 64, 292, 276 }); panel ({ 20, 348, 560, 284 }); panel ({ 588, 348, 292, 284 });
    label ("DISTANCE", { 34, 69, 200, 14 }); label ("HITS", { 602, 69, 200, 14 }); label ("COMBO", { 34, 353, 300, 14 }); label ("OUTPUT", { 602, 353, 200, 14 });
    dial (pDistance, "Distance", { 60, 130, 140, 140 }); dial (pSwell, "Swell", { 230, 130, 140, 140 });
    key ("FIRE", { 400, 120, 164, 30 }, 11.0f, [] { return false; }, [this] { typed.sendCommand (thd::Dsp::cmdFire); }, "Fire one thump now at Level.");
    key ("FIRE HARD", { 400, 170, 164, 30 }, 11.0f, [] { return false; }, [this] { typed.sendCommand (thd::Dsp::cmdFireStrong); }, "Fire one at full strength.");
    key ("WHOOSH TEST", { 400, 220, 164, 30 }, 10.0f, [] { return false; }, [this] { typed.sendCommand (thd::Dsp::cmdWhoosh); }, "Play a built-in rising whoosh through the detector: watch Swell follow it. In Hit mode it also tests the impact at its end.");
    screen ({ 596, 88, 276, 244 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawPad (g, r); });
    screen ({ 28, 372, 544, 252 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawCombo (g, r); });
    screen ({ 596, 372, 276, 208 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::title (g, r, "EVERY SPEAKER"); sk::game::drawMeters (g, r.withTrimmedTop (22.0f).reduced (6.0f, 4.0f), meters); });
    key ("< EXTRAS", { 596, 588, 276, 36 }, 11.0f, [] { return false; }, [this] { setPage (1); }, "Back to the extras page.");
    beginPage (0);

    // ---- the path strip above every page; the detector and the thump preview are the shared graph
    PathSetup ps;
    ps.splitY = 235; ps.stretch = { topA, topB };
    ps.topDraw = [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawScope (g, r.withWidth (r.getWidth() * 0.5f - 4.0f), false); drawPreview (g, r.withTrimmedLeft (r.getWidth() * 0.5f + 4.0f), false); };
    ps.inLevel = [this] { return haveView ? view.inLevel : 0.0f; };
    ps.blocks = [this] { return pathBlocks(); };
    pathStrip (std::move (ps));
}

// one line a block: name, two short values, on / off, the pages its controls are on (the table the path strip reads)
std::vector<sk::path::Block> ThudConsole::pathBlocks() const
{
    using namespace sk::path;
    auto P = [this] (int i) { return typed.getParam (i); };
    auto pct = [] (float v) { return juce::String (juce::roundToInt (v)) + "%"; };
    const int mode = juce::roundToInt (P (pMode)), shape = juce::roundToInt (P (pShape)), route = juce::roundToInt (P (pRoute));
    return {
        { "IN", "", "", true, 0, true },
        { "DETECT", "SENS " + pct (P (pSens)), "RT " + juce::String (juce::roundToInt (P (pRetrig))) + "MS", mode != 1, pageMain | pageExtras },
        { "THUMP", juce::String (P (pPitch), 0) + " HZ", "DROP " + juce::String (P (pDrop), 0) + " ST", true, pageMain | pageGame },
        { "SHAPE", juce::String (kShapeNames[juce::jlimit (0, 4, shape)]).toUpperCase().upToFirstOccurrenceOf (" ", false, false), "ATT " + juce::String (juce::roundToInt (P (pAttack))) + "MS", true, pageMain | pageExtras },
        { "SWELL", juce::String (kModeNames[juce::jlimit (0, 2, mode)]).toUpperCase().upToFirstOccurrenceOf (" ", false, false), P (pSwell) > 0.5f ? pct (P (pSwell)) : juce::String(), mode >= 1, pageMain | pageGame },
        { "ROOM", P (pRoom) > 0.1f ? juce::String (P (pRoom), 1) + " DB" : juce::String ("OFF"), "", P (pRoom) > 0.1f, pageMain },
        { "COLOUR", "CLK " + pct (P (pClick)), "AIR " + pct (P (pAir)), P (pClick) > 0.5f || P (pAir) > 0.5f || P (pSmall) > 0.5f, pageExtras },
        { "ROUTE", juce::String (kRouteNames[juce::jlimit (0, 3, route)]).toUpperCase(), "LFE " + juce::String (P (pLfeSend), 0), true, pageExtras },
        { "DIST", pct (P (pDistance)), "", P (pDistance) > 0.5f, pageGame },
        { "MIX", pct (P (pMix)), juce::String (P (pOutput), 1) + " DB", true, pageMain },
    };
}

