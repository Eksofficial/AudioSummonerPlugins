#include "VaultEditor.h"
#include "VaultAssets.h"
#include "SkOcclusionUI.h"
#include <algorithm>
#include <cmath>

using namespace vlt;
using namespace sk::con;

juce::AudioProcessorEditor* VaultTraits::createEditor (sk::SkProcessorBase& p)
{
    sk::con::crt = true;
    setColours (juce::Colour (0xff9fb8f0), juce::Colour (0xff6a7ee8), juce::Colour (0xff10121e), juce::Colour (0xffe6ecfc), juce::Colour (0xff8a98c0));
    skc::grimoireAccent() = { juce::Colour (0xff9fb8f0), juce::Colour (0xffd0dcff), juce::Colour (0xffd8d2c4), juce::Colour (0xff7f9cff) };
    auto content = std::make_unique<VaultConsole> (static_cast<VaultProcessor&> (p));
    return new sk::ui::ScaledEditor (p, std::move (content), VaultConsole::kW, VaultConsole::kH, 0.7f);
}

//==============================================================================
void VaultConsole::drawTop (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> THE DECAY MAP . HOW LONG EACH PART RINGS", r.withHeight (24.0f).withWidth (r.getWidth() * 0.55f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    g.drawText (">> THE ROOM . 16 LINES", r.withTrimmedLeft (r.getWidth() * 0.58f).withHeight (24.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    // the decay map: a log frequency axis, the four bands as steps, seconds up
    const bool sm = r.getHeight() < 140.0f;   // the small copy above the EXTRAS and GAME pages
    const float lowGap = sm ? 6.0f : 36.0f;
    const auto a = r.withWidth (r.getWidth() * 0.55f).withTrimmedTop (28.0f).withTrimmedBottom (lowGap).reduced (20.0f, 0.0f).withTrimmedRight (6.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRect (a);
    float mx = 1.0f; if (haveView) for (int b = 0; b < 4; ++b) mx = std::max (mx, view.rt[b]);
    mx = std::max (2.0f, std::ceil (mx));
    g.setColour (kTextDim.withAlpha (0.25f));
    for (int k = 0; k <= 4; ++k) g.drawHorizontalLine ((int) (a.getY() + a.getHeight() * (float) k / 4.0f), a.getX(), a.getRight());
    const float f0 = std::log (30.0f), f1 = std::log (18000.0f);
    auto fx = [&] (float f) { return a.getX() + a.getWidth() * (std::log (f) - f0) / (f1 - f0); };
    const float edges[5] = { 30.0f, 250.0f, 1000.0f, 4000.0f, 18000.0f };
    g.setFont (mono (8.0f));
    for (float f : { 100.0f, 1000.0f, 10000.0f }) { g.setColour (kTextDim.withAlpha (0.25f)); g.drawVerticalLine ((int) fx (f), a.getY(), a.getBottom()); g.setColour (kTextDim); g.drawText (f >= 1000.0f ? juce::String ((int) (f / 1000.0f)) + "K" : juce::String ((int) f), juce::Rectangle<float> (fx (f) - 18.0f, a.getBottom() - 10.0f, 36.0f, 10.0f), juce::Justification::centred, false); }
    g.setColour (kTextDim); g.drawText (juce::String (mx, 0) + " S", juce::Rectangle<float> (a.getX() + 2.0f, a.getY() + 1.0f, 50.0f, 10.0f), juce::Justification::left, false);
    if (haveView)
    {
        juce::Path p, fill;
        for (int b = 0; b < 4; ++b)
        {
            const float y = a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, view.rt[b] / mx);
            // the steps are smoothed a little between bands
            const float xa = fx (edges[b]) + (b > 0 ? 6.0f : 0.0f), xb = fx (edges[b + 1]) - (b < 3 ? 6.0f : 0.0f);
            if (b == 0) { p.startNewSubPath (fx (edges[0]), y); fill.startNewSubPath (fx (edges[0]), a.getBottom()); fill.lineTo (fx (edges[0]), y); }
            p.lineTo (xa, y); p.lineTo (xb, y); fill.lineTo (xa, y); fill.lineTo (xb, y);
            g.setColour (kText); g.setFont (mono (9.0f));
            g.drawText (juce::String (view.rt[b], view.rt[b] < 10.0f ? 2 : 1) + "s", juce::Rectangle<float> ((xa + xb) * 0.5f - 30.0f, y - 14.0f, 60.0f, 12.0f), juce::Justification::centred, false);
        }
        fill.lineTo (fx (edges[4]), a.getBottom()); fill.closeSubPath();
        g.setColour (kLit.withAlpha (0.18f)); g.fillPath (fill);
        g.setColour (kLit); g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved));
    }
    // the sixteen lines
    const auto l = r.withTrimmedLeft (r.getWidth() * 0.58f).withTrimmedTop (28.0f).withTrimmedBottom (lowGap).reduced (14.0f, 0.0f);
    const float bw = l.getWidth() / (float) Dsp::N;
    for (int i = 0; i < Dsp::N; ++i)
    {
        const float x = l.getX() + bw * (float) i + 2.0f, h = l.getHeight();
        g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRect (x, l.getY(), bw - 4.0f, h);
        const float e = haveView ? view.lineE[i] : 0.0f;
        g.setColour (kLit.withAlpha (0.35f + 0.6f * e)); g.fillRect (x, l.getBottom() - h * e, bw - 4.0f, h * e);
    }
}

void VaultConsole::drawState (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> WHAT THE TAIL IS DOING", r.withHeight (22.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    const char* nm[4] = { "BLOOM", "SHIMMER", "DUCK", "FREEZE" };
    const float val[4] = { haveView ? view.bloom : 0.0f, typed.getParam (pShim) * 0.01f, haveView ? view.duck : 0.0f, haveView ? view.freeze : 0.0f };
    for (int i = 0; i < 4; ++i)
    {
        const float y = r.getY() + 28.0f + 17.0f * (float) i, x = r.getX() + 14.0f;
        g.setColour (kTextDim); g.setFont (mono (9.0f)); g.drawText (nm[i], juce::Rectangle<float> (x, y, 80.0f, 14.0f), juce::Justification::centredLeft, false);
        const float bw = std::min (260.0f, r.getWidth() - 112.0f);
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRect (x + 84.0f, y + 2.0f, bw, 10.0f);
        g.setColour (kLit); g.fillRect (x + 84.0f, y + 2.0f, bw * juce::jlimit (0.0f, 1.0f, val[i]), 10.0f);
    }
    g.setColour (kTextDim); g.setFont (mono (8.5f));
    const auto note = r.getWidth() > 600.0f ? juce::Rectangle<int> ((int) r.getX() + 380, (int) r.getY() + 28, (int) r.getWidth() - 400, 70)
                                            : juce::Rectangle<int> ((int) r.getX() + 14, (int) r.getY() + 104, (int) r.getWidth() - 28, (int) r.getHeight() - 112);   // a narrow card: under the bars
    g.drawFittedText ("The room's delays are scaled by Size (x" + juce::String (haveView ? view.sizeMult : 1.0f, 2) + ") and set by the Room Seed. Another seed is another room.", note, juce::Justification::topLeft, 6);
}

//==============================================================================
// page 3: the two scenes, the decay of each, the curves
namespace
{
    const juce::Colour kSceneB (0xffe8a86a);
    struct SceneGeom { juce::Rectangle<float> a, rA, rB, door; float cA, cB; };
    SceneGeom sceneGeom (float w, float h, float sizeA, float sizeB)
    {
        SceneGeom s; s.a = juce::Rectangle<float> (10.0f, 26.0f, w - 20.0f, h - 32.0f);
        const float sc = juce::jmin (1.0f, (h - 32.0f) / 112.0f);
        auto box = [&] (float sz, bool left)
        {
            const float wsc = juce::jmin (1.0f, (w - 20.0f) / 524.0f);                       // a narrow screen draws the rooms narrower
            const float n = juce::jlimit (0.0f, 1.0f, (sz - 0.25f) / 2.75f), bw = (60.0f + 150.0f * n) * wsc, bh = (46.0f + 56.0f * n) * sc;
            const float cx = left ? s.a.getX() + 20.0f * wsc + bw * 0.5f : s.a.getRight() - 20.0f * wsc - bw * 0.5f;
            return juce::Rectangle<float> (bw, bh).withCentre ({ cx, s.a.getCentreY() });
        };
        s.rA = box (sizeA, true); s.rB = box (sizeB, false);
        s.door = juce::Rectangle<float> (s.rA.getRight() + 4.0f, s.a.getCentreY() - 22.0f, juce::jmax (8.0f, s.rB.getX() - s.rA.getRight() - 8.0f), 44.0f);
        s.cA = s.rA.getCentreX(); s.cB = s.rB.getCentreX(); return s;
    }
}

void VaultConsole::drawScene (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace sk::game;
    title (g, r, "ROOM A . ROOM B . WHERE YOU ARE");
    const float sA = haveView ? view.sizeA : 1.0f, sB = haveView ? view.sizeB : 1.0f, m = haveView ? view.morph : 0.0f, t = now();
    auto s = sceneGeom (r.getWidth(), r.getHeight(), sA, sB);                          // the geometry is the screen's own: move it to where r is
    { const auto o = r.getTopLeft(); s.a += o; s.rA += o; s.rB += o; s.door += o; s.cA += o.x; s.cB += o.x; }
    const float door = typed.getParam (pDoor) * 0.01f;
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (s.a, 3.0f);
    // the rooms
    auto room = [&] (juce::Rectangle<float> b, juce::Colour c, const char* n, float act)
    {
        g.setColour (c.withAlpha (0.10f + 0.18f * act)); g.fillRoundedRectangle (b, 4.0f);
        g.setColour (c.withAlpha (0.55f + 0.4f * act)); g.drawRoundedRectangle (b, 4.0f, 1.6f);
        g.setColour (c); g.setFont (mono (11.0f)); g.drawText (n, b.withHeight (16.0f).translated (6.0f, 3.0f), juce::Justification::centredLeft, false);
    };
    room (s.rA, kLit, "A", 1.0f - m); room (s.rB, kSceneB, "B", m);
    // the door: a slab that closes as the Door Muffle rises, and shows when you are between
    const float dk = haveView ? view.doorK : 0.0f;
    g.setColour (kTextDim.withAlpha (0.6f)); g.drawHorizontalLine ((int) s.a.getCentreY(), s.rA.getRight(), s.rB.getX());
    if (door > 0.0f)
    {
        const float open = 1.0f - 0.85f * door * (0.35f + 0.65f * (4.0f * m * (1.0f - m)));
        const float h = s.door.getHeight() * (0.15f + 0.85f * (1.0f - open + 0.15f));
        g.setColour (kText.withAlpha (0.35f + 0.6f * dk)); g.fillRoundedRectangle (s.door.getCentreX() - 3.0f, s.a.getCentreY() - h * 0.5f, 6.0f, h, 2.0f);
        g.setFont (mono (8.5f)); g.setColour (kTextDim); g.drawText ("DOOR", s.door.withY (s.a.getBottom() - 14.0f).withHeight (12.0f), juce::Justification::centred, false);
    }
    // you: a dot that travels, with rings of sound
    const float x = s.cA + (s.cB - s.cA) * m, y = s.a.getCentreY();
    const juce::Colour c = kLit.interpolatedWith (kSceneB, m);
    for (int k = 0; k < 3; ++k)
    {
        const float ph = std::fmod (t * 0.6f + (float) k / 3.0f, 1.0f);
        g.setColour (c.withAlpha ((1.0f - ph) * 0.55f)); const float rr = (6.0f + 40.0f * ph) * juce::jmin (1.0f, r.getHeight() / 144.0f); g.drawEllipse (x - rr, y - rr * 0.7f, rr * 2.0f, rr * 1.4f, 1.2f);
    }
    g.setColour (c); g.fillEllipse (x - 5.0f, y - 5.0f, 10.0f, 10.0f); g.setColour (kText); g.drawEllipse (x - 6.5f, y - 6.5f, 13.0f, 13.0f, 1.0f);
    g.setColour (kTextDim); g.setFont (mono (8.5f));
    g.drawText ("MORPH " + juce::String (juce::roundToInt (m * 100.0f)) + "%  DRAG THE DOT", s.a.withTrimmedTop (s.a.getHeight() - 14.0f), juce::Justification::centredLeft, false);
}

void VaultConsole::drawBands (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace sk::game;
    title (g, r, "HOW LONG EACH PART RINGS");
    const auto a = r.reduced (14.0f, 30.0f).withTrimmedBottom (20.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (a, 3.0f);
    float mx = 1.0f; if (haveView) for (int b = 0; b < 4; ++b) mx = std::max ({ mx, view.rtA[b], view.rtB[b] });
    mx = std::ceil (mx);
    grid (g, a, 4, 4);
    const char* nm[4] = { "<250", "250-1K", "1-4K", ">4K" };
    const float gw = a.getWidth() / 4.0f;
    for (int b = 0; b < 4; ++b)
    {
        const float x = a.getX() + gw * (float) b + 5.0f, bw = (gw - 10.0f) / 3.0f;
        const float v[3] = { haveView ? view.rtA[b] : 0.0f, haveView ? view.rtB[b] : 0.0f, haveView ? view.rt[b] : 0.0f };
        const juce::Colour col[3] = { kLit, kSceneB, kText };
        for (int k = 0; k < 3; ++k)
        {
            const float h = a.getHeight() * juce::jlimit (0.0f, 1.0f, v[k] / mx);
            g.setColour (col[k].withAlpha (k == 2 ? 0.95f : 0.55f)); g.fillRect (x + bw * (float) k, a.getBottom() - h, bw - 1.5f, h);
        }
        g.setColour (kTextDim); g.setFont (mono (8.0f)); g.drawText (nm[b], juce::Rectangle<float> (x - 4.0f, a.getBottom() + 3.0f, gw, 11.0f), juce::Justification::centred, false);
    }
    g.setColour (kTextDim); g.setFont (mono (8.0f)); g.drawText (juce::String ((int) mx) + " S", a.withHeight (11.0f).translated (3.0f, 1.0f), juce::Justification::topLeft, false);
    g.setColour (kLit); g.drawText ("A", r.withTrimmedTop (r.getHeight() - 12.0f).withTrimmedLeft (14.0f), juce::Justification::bottomLeft, false);
    g.setColour (kSceneB); g.drawText ("B", r.withTrimmedTop (r.getHeight() - 12.0f).withTrimmedLeft (30.0f), juce::Justification::bottomLeft, false);
    g.setColour (kText); g.drawText ("NOW", r.withTrimmedTop (r.getHeight() - 12.0f).withTrimmedLeft (46.0f), juce::Justification::bottomLeft, false);
}

void VaultConsole::drawCurves (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace sk::game;
    title (g, r, "THE TAIL FALLING AWAY . 60 DB");
    const auto a = r.reduced (14.0f, r.getHeight() < 120.0f ? 24.0f : 30.0f).withTrimmedBottom (r.getHeight() < 120.0f ? 6.0f : 16.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (a, 3.0f);
    grid (g, a, 8, 6);
    float tmax = 1.0f; if (haveView) for (int b = 1; b < 3; ++b) tmax = std::max ({ tmax, view.rtA[b], view.rtB[b], view.rt[b] });
    tmax = std::min (30.0f, std::ceil (tmax));
    auto line = [&] (float rt, juce::Colour c, float th, float al)
    {
        g.setColour (c.withAlpha (al)); g.drawLine (a.getX(), a.getY(), a.getX() + a.getWidth() * juce::jlimit (0.0f, 1.0f, 1.0f / rt * tmax), a.getBottom(), th);
    };
    (void) line;
    auto curve = [&] (float rt, juce::Colour c, float th, float al)
    {
        const float x1 = a.getWidth() * juce::jlimit (0.0f, 1.0f, rt / tmax);
        g.setColour (c.withAlpha (al)); g.drawLine (a.getX(), a.getY(), a.getX() + x1, a.getBottom(), th);
        if (x1 < a.getWidth()) g.drawLine (a.getX() + x1, a.getBottom(), a.getRight(), a.getBottom(), th);
    };
    if (haveView)
    {
        curve (view.rtA[1], kLit, 1.4f, 0.6f); curve (view.rtB[1], kSceneB, 1.4f, 0.6f);
        for (int b = 0; b < 4; ++b) curve (view.rt[b], kText, b == 1 ? 2.2f : 1.0f, b == 1 ? 0.95f : 0.35f);
        // a dot runs down the middle curve
        const float ph = std::fmod (now() * 0.35f, 1.0f), rt = std::max (0.05f, view.rt[1]);
        const float x = a.getX() + a.getWidth() * juce::jlimit (0.0f, 1.0f, ph * rt / tmax) , y = a.getY() + a.getHeight() * ph;
        g.setColour (kText); g.fillEllipse (x - 3.0f, y - 3.0f, 6.0f, 6.0f);
    }
    g.setColour (kTextDim); g.setFont (mono (8.0f));
    g.drawText ("0", a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f), juce::Justification::centredLeft, false);
    g.drawText (juce::String ((int) tmax) + " S", a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f), juce::Justification::centredRight, false);
    g.drawText ("-60 DB", a.withTrimmedTop (a.getHeight() - 11.0f).withHeight (11.0f).translated (3.0f, -1.0f), juce::Justification::centredLeft, false);
}

//==============================================================================
sk::con::Key* VaultConsole::cycleKey (int param, juce::Rectangle<int> b)
{
    auto* k = key ({}, b, 9.5f, [] { return false; }, [this, param] { sk::slate::pickChoice (typed, param, cycles); }, typed.paramHelp (param) + (typed.info (param).numChoices > 2 ? " Click to choose." : " Click to change."));
    cycles.push_back ({ k, param }); markChoice (k, param); return k;
}

void VaultConsole::tick()
{
    if (typed.copyView (view)) haveView = true;
    { float m8[8]; const int mk = typed.copyMeters (m8); float w8[8]; typed.copyWetMeters (w8); meters.update (m8, mk, w8); }
    for (auto& c : cycles)
    {
        const auto& pi = typed.info (c.second); const int i = juce::roundToInt (typed.getParam (c.second));
        const juce::String t = juce::isPositiveAndBelow (i, pi.numChoices) ? juce::String (pi.choices[i]).toUpperCase() : juce::String();
        if (c.first->text != t) { c.first->text = t; c.first->repaint(); }
    }
}

VaultConsole::VaultConsole (VaultProcessor& p) : Console (p, "Vault", "Reverb . bloom . freeze", kW, kH), typed (p)
{
    footFaders (pMix, pOutput);                                                     // Mix and Output, long faders at the foot of every page

    //==========================================================================
    // MAIN. The glass: the decay map and the sixteen lines, with Algorithm, Size, Decay | Pre-delay, Damping, Bass Decay as cells.
    // Under it the rest of the room, the tail (Shimmer and its voices, Bloom, Duck, Freeze) and what the tail is doing.
    {
        const juce::Rectangle<int> G (30, 72, 840, 264);
        panel ({ 20, 64, 860, 280 });
        glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad) { drawTop (g, pad); });
        choiceCell (cellRect (G, false, 0), "ALGORITHM", pAlgo);
        valueCell (cellRect (G, false, 1), "SIZE", pSize);
        valueCell (cellRect (G, false, 2), "DECAY", pDecay);
        valueCell (cellRect (G, true, 0), "PRE-DELAY", pPre);
        valueCell (cellRect (G, true, 1), "DAMPING", pDamp);
        valueCell (cellRect (G, true, 2), "BASS DECAY", pBass);
    }
    card ({ 20, 352, 300, 188 }, "THE ROOM");
    dial (pDiff, "Diffusion", { 28, 372, 96, 82 }); dial (pMod, "Modulation", { 124, 372, 96, 82 }); dial (pEarly, "Early", { 220, 372, 96, 82 });
    dial (pPlace, "Place", { 28, 456, 96, 82 }); dial (pWidth, "Width", { 124, 456, 96, 82 }); dial (pSeed, "Room Seed", { 220, 456, 96, 82 });
    card ({ 328, 352, 300, 188 }, "THE TAIL . SHIMMER AND ITS VOICES");
    dial (pShim, "Shimmer", { 336, 372, 88, 82 });
    {
        const int ps[4] = { pVoiceUp12, pVoiceUp7, pVoiceDn12, pVoiceDn7 }; const char* nm[4] = { "+12", "+7", "-12", "-7" };
        for (int k = 0; k < 4; ++k) { auto* d = dial (ps[k], nm[k], { 430 + 46 * k, 370, 46, 86 }); d->fader = true; }
    }
    dial (pBloom, "Bloom", { 336, 456, 88, 82 }); dial (pDuck, "Duck", { 426, 456, 88, 82 });
    toggleKey (pFreeze, "FREEZE", { 520, 470, 100, 40 }, 11.0f);
    screen ({ 636, 352, 244, 188 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawState (g, r); });

    //==========================================================================
    // PAGE 2 (EXTRAS). The glass: the decay map again, with Mod Rate, Low Cut, High Cut | the ducker's Attack and Release, the Room Seed.
    // Cards: the algorithm and what it does, the ducker now, the room and surround keys.
    thirdPageKey ("GAME", "The GAME page: the controls a game can drive, with their graphs and the 7.1 meters.");
    beginPage (1);
    {
        const juce::Rectangle<int> G (30, 72, 840, 264);
        panel ({ 20, 64, 860, 280 });
        glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad) { drawTop (g, pad); });
        valueCell (cellRect (G, false, 0), "MOD RATE", pModRate);
        valueCell (cellRect (G, false, 1), "LOW CUT", pLowCut);
        valueCell (cellRect (G, false, 2), "HIGH CUT", pHighCut);
        valueCell (cellRect (G, true, 0), "DUCK ATTACK", pDuckAtk);
        valueCell (cellRect (G, true, 1), "DUCK RELEASE", pDuckRel);
        valueCell (cellRect (G, true, 2), "ROOM SEED", pSeed);
    }
    card ({ 20, 352, 420, 188 }, "THE ALGORITHM");
    choiceKeys (pAlgo, { "HALL", "PLATE", "CHAMBER" }, { 28, 376, 120, 30 }, 0, 36, 10.0f);
    screen ({ 156, 374, 276, 158 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const int a = juce::jlimit (0, 2, juce::roundToInt (typed.getParam (pAlgo)));
        const char* txt[3] = { "HALL: sixteen long lines (18 to 80 ms): the tail builds slowly and smoothly, with early reflections in front of it. The sound of Vault 1.8 and before.",
                               "PLATE: short lines (5 to 27 ms) and full diffusion: dense from the first moment, bright and even, with no early reflections, like a metal plate.",
                               "CHAMBER: lines in between (9 to 39 ms): a quick build and strong early reflections, like a small room with hard walls." };
        g.setColour (kText); g.setFont (mono (9.5f));
        g.drawFittedText (txt[a], r.reduced (10.0f, 8.0f).withTrimmedBottom (20.0f).toNearestInt(), juce::Justification::topLeft, 8);
        g.setColour (kTextDim); g.setFont (mono (8.0f));
        g.drawFittedText ("SIZE AND DECAY ACT THE SAME IN EVERY ALGORITHM; DAMPING IS GENTLER IN PLATE", r.reduced (10.0f, 4.0f).withTrimmedTop (r.getHeight() - 28.0f).toNearestInt(), juce::Justification::bottomLeft, 2);
    });
    card ({ 448, 352, 212, 188 }, "THE DUCKER");
    screen ({ 456, 374, 196, 158 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (kText); g.setFont (mono (9.0f)); g.drawText ("DUCK NOW", r.reduced (8.0f, 4.0f).withHeight (12.0f), juce::Justification::centredLeft, false);
        const auto bar = r.reduced (10.0f).withTrimmedTop (18.0f).withHeight (14.0f);
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRect (bar);
        g.setColour (kLit); g.fillRect (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, haveView ? view.duck : 0.0f)));
        g.setColour (kTextDim); g.setFont (mono (8.5f));
        g.drawFittedText ("The Duck dial on the main page sets how far the reverb goes down under the sound; Attack and Release set how fast it goes down and comes back.", r.reduced (8.0f, 6.0f).withTrimmedTop (40.0f).toNearestInt(), juce::Justification::topLeft, 8);
    });
    card ({ 668, 352, 212, 188 }, "ROOM AND SURROUND");
    toggleKey (pWetOnly, "WET ONLY", { 676, 374, 196, 30 }, 10.0f); toggleKey (pLfe, "REVERB THE LFE TOO", { 676, 408, 196, 30 }, 9.5f);
    screen ({ 676, 444, 196, 88 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (kTextDim); g.setFont (mono (8.5f));
        g.drawFittedText ("Low Cut and High Cut act on the reverb only. Every speaker gets its own tail, made from the same sixteen lines mixed a different way.", r.reduced (8.0f, 6.0f).toNearestInt(), juce::Justification::topLeft, 7);
    });

    //==========================================================================
    // PAGE 3 (GAME). The band on top; the glass: room A and room B (drag the dot), the tail falling away, the wall, with Morph, Door Muffle,
    // Occlusion | the wall's Side, Width and Leak as cells. Cards: room B, the walk (Travel and the keys), the meters.
    beginPage (2);
    gameBand (pMorph, "Morph");                                              // the game dial, THE GAME SENDS, Distance (SkGameBand.h)
    {
        const juce::Rectangle<int> G (30, 206, 840, 190);
        const auto P = padRect (G);
        const float sw = 264.0f, cw = 200.0f;
        panel ({ 20, 198, 860, 206 });
        glass (G, [this, sw, cw] (juce::Graphics& g, juce::Rectangle<float> pad)
        {
            drawScene (g, pad.withWidth (sw));
            g.setColour (kTextDim.withAlpha (0.28f));
            g.fillRect (pad.getX() + sw, pad.getY() + 8.0f, 1.0f, pad.getHeight() - 16.0f); g.fillRect (pad.getX() + sw + cw, pad.getY() + 8.0f, 1.0f, pad.getHeight() - 16.0f);
            drawCurves (g, pad.withTrimmedLeft (sw + 1.0f).withWidth (cw - 1.0f));
            const auto w = pad.withTrimmedLeft (sw + cw + 1.0f);
            sk::game::title (g, w, "BEHIND THE WALL");
            sk::occ::drawRoom (g, w.withTrimmedTop (22.0f).reduced (4.0f, 4.0f), sk::occ::slotsFor (typed.getTotalNumOutputChannels()), typed.getParam (pOcc) * 0.01f,
                               typed.getParam (pOccSide), typed.getParam (pOccWidth), juce::Colour (0xffff8a6a), kLit, kTextDim);
        });
        valueCell (cellRect (G, false, 0), "MORPH", pMorph);
        valueCell (cellRect (G, false, 1), "DOOR MUFFLE", pDoor);
        valueCell (cellRect (G, false, 2), "OCCLUSION", pOcc);
        valueCell (cellRect (G, true, 0), "WALL SIDE", pOccSide);
        valueCell (cellRect (G, true, 1), "WALL WIDTH", pOccWidth);
        valueCell (cellRect (G, true, 2), "LEAK", pOccLeak);
        sceneTouch.setBounds (P.withWidth ((int) sw));
        auto setM = [this] (juce::Point<float> pt)
        {
            const auto s = sceneGeom ((float) sceneTouch.getWidth(), (float) sceneTouch.getHeight(), haveView ? view.sizeA : 1.0f, haveView ? view.sizeB : 1.0f);
            typed.setParamFromUi (pMorph, juce::jlimit (0.0f, 100.0f, std::round (1000.0f * (pt.x - s.cA) / std::max (1.0f, s.cB - s.cA)) * 0.1f));
        };
        sceneTouch.onDown = setM; sceneTouch.onDrag = setM;
        sceneTouch.setTooltip ("Drag: walk from room A to room B. The sound follows at the Travel Time.");
        addAndMakeVisible (sceneTouch); reg (sceneTouch);
    }
    card ({ 20, 412, 488, 128 }, "ROOM B");
    {
        const int ps[8] = { pBSize, pBDecay, pBPre, pBDamp, pBBass, pBEarly, pBDiff, pBPlace };
        const char* nm[8] = { "Size", "Decay", "Pre-dly", "Damping", "Bass", "Early", "Diffuse", "Place" };
        for (int i = 0; i < 8; ++i) dial (ps[i], nm[i], { 26 + 60 * i, 432, 60, 100 });
    }
    card ({ 516, 412, 140, 128 }, "THE WALK");
    dial (pTravel, "Travel", { 520, 432, 62, 100 });
    key ("TO A", { 586, 436, 62, 26 }, 9.5f, [] { return false; }, [this] { typed.setParamFromUi (pMorph, 0.0f); }, "Walk to room A (at the Travel Time).");
    key ("TO B", { 586, 468, 62, 26 }, 9.5f, [] { return false; }, [this] { typed.setParamFromUi (pMorph, 100.0f); }, "Walk to room B (at the Travel Time).");
    key ("A > B", { 586, 500, 62, 26 }, 9.0f, [] { return false; }, [this]
    {
        const int from[8] = { pSize, pDecay, pPre, pDamp, pBass, pEarly, pDiff, pPlace }, to[8] = { pBSize, pBDecay, pBPre, pBDamp, pBBass, pBEarly, pBDiff, pBPlace };
        for (int i = 0; i < 8; ++i) typed.setParamFromUi (to[i], typed.getParam (from[i]));
    }, "Copy room A into room B: make room B the same as room A, to start a morph from where you are.");
    screen ({ 664, 412, 216, 128 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::title (g, r, "EVERY SPEAKER"); sk::game::drawMeters (g, r.withTrimmedTop (22.0f).reduced (6.0f, 4.0f), meters); });
    beginPage (0);
    enable3D (VaultAssets::getNamedResource, "Vault");                       // the 3D look (a test, off by default): plates for every page in Assets/
}
