#include "VaultEditor.h"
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
    const auto a = r.withWidth (r.getWidth() * 0.55f).reduced (20.0f, 28.0f).withTrimmedBottom (8.0f).withTrimmedRight (6.0f);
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
    const auto l = r.withTrimmedLeft (r.getWidth() * 0.58f).reduced (14.0f, 28.0f).withTrimmedBottom (8.0f);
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
    const char* nm[4] = { "BLOOM", "CUT GATE", "DUCK", "FREEZE" };
    const float val[4] = { haveView ? view.bloom : 0.0f, haveView ? view.gate : 1.0f, haveView ? view.duck : 0.0f, haveView ? view.freeze : 0.0f };
    for (int i = 0; i < 4; ++i)
    {
        const float y = r.getY() + 28.0f + 17.0f * (float) i, x = r.getX() + 14.0f;
        g.setColour (kTextDim); g.setFont (mono (9.0f)); g.drawText (nm[i], juce::Rectangle<float> (x, y, 80.0f, 14.0f), juce::Justification::centredLeft, false);
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRect (x + 84.0f, y + 2.0f, 260.0f, 10.0f);
        g.setColour (kLit); g.fillRect (x + 84.0f, y + 2.0f, 260.0f * juce::jlimit (0.0f, 1.0f, val[i]), 10.0f);
    }
    g.setColour (kTextDim); g.setFont (mono (8.5f));
    g.drawFittedText ("The room's delays are scaled by Size (x" + juce::String (haveView ? view.sizeMult : 1.0f, 2) + ") and set by the Room Seed (page 2). Another seed is another room.",
                      juce::Rectangle<int> ((int) r.getX() + 380, (int) r.getY() + 28, (int) r.getWidth() - 400, 70), juce::Justification::topLeft, 5);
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
        auto box = [&] (float sz, bool left)
        {
            const float n = juce::jlimit (0.0f, 1.0f, (sz - 0.25f) / 2.75f), bw = 60.0f + 150.0f * n, bh = 46.0f + 56.0f * n;
            const float cx = left ? s.a.getX() + 20.0f + bw * 0.5f : s.a.getRight() - 20.0f - bw * 0.5f;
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
    const auto s = sceneGeom (r.getWidth(), r.getHeight(), sA, sB);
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
        g.setColour (c.withAlpha ((1.0f - ph) * 0.55f)); const float rr = 6.0f + 40.0f * ph; g.drawEllipse (x - rr, y - rr * 0.7f, rr * 2.0f, rr * 1.4f, 1.2f);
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
    const auto a = r.reduced (14.0f, 30.0f).withTrimmedBottom (16.0f);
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
    cycles.push_back ({ k, param }); return k;
}

void VaultConsole::tick()
{
    if (typed.copyView (view)) haveView = true;
    { float m8[8]; const int mk = typed.copyMeters (m8); meters.update (m8, mk); }
    for (auto& c : cycles)
    {
        const auto& pi = typed.info (c.second); const int i = juce::roundToInt (typed.getParam (c.second));
        const juce::String t = juce::isPositiveAndBelow (i, pi.numChoices) ? juce::String (pi.choices[i]).toUpperCase() : juce::String();
        if (c.first->text != t) { c.first->text = t; c.first->repaint(); }
    }
}

VaultConsole::VaultConsole (VaultProcessor& p) : Console (p, "Vault", "Reverb . bloom . freeze", kW, kH), typed (p)
{
    panel ({ 20, 64, 860, 170 });
    auto* topA = screen ({ 28, 72, 844, 154 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawTop (g, r); });
    panel ({ 20, 242, 500, 280 }); panel ({ 528, 242, 212, 280 }); panel ({ 748, 242, 132, 280 });
    panel ({ 20, 530, 860, 112 });

    label ("ROOM", { 34, 247, 200, 14 });
    dial (pSize, "Size", { 26, 270, 98, 118 }); dial (pDecay, "Decay", { 126, 270, 98, 118 }); dial (pPre, "Pre-delay", { 226, 270, 98, 118 }); dial (pDiff, "Diffusion", { 326, 270, 98, 118 }); dial (pDamp, "Damping", { 426, 270, 92, 118 });
    dial (pBass, "Bass Decay", { 26, 394, 98, 118 }); dial (pMod, "Modulation", { 126, 394, 98, 118 }); dial (pEarly, "Early", { 226, 394, 98, 118 }); dial (pPlace, "Place", { 326, 394, 98, 118 }); dial (pWidth, "Width", { 426, 394, 92, 118 });
    label ("TAIL", { 542, 247, 200, 14 });
    dial (pShim, "Shimmer", { 534, 270, 100, 118 }); dial (pBloom, "Bloom", { 634, 270, 100, 118 });
    dial (pDuck, "Duck", { 534, 394, 100, 118 }); toggleKey (pFreeze, "FREEZE", { 640, 420, 94, 40 }, 11.0f);
    label ("OUT", { 762, 247, 100, 14 });
    dial (pMix, "Mix", { 756, 270, 116, 118 }); dial (pOutput, "Output", { 756, 394, 116, 118 });
    screen ({ 28, 536, 844, 100 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawState (g, r); });

    //==========================================================================
    thirdPageKey ("GAME", "The GAME page: the controls a game can drive, with their graphs and the 7.1 meters.");
    beginPage (1);
    panel ({ 20, 64, 860, 200 }); panel ({ 20, 272, 860, 200 });
    label ("THE TAIL", { 34, 69, 300, 14 }); label ("ROOM AND SURROUND", { 34, 277, 300, 14 });
    dial (pModRate, "Mod Rate", { 28, 90, 100, 100 }); dial (pLowCut, "Low Cut", { 132, 90, 100, 100 }); dial (pHighCut, "High Cut", { 236, 90, 100, 100 }); dial (pGateLen, "Cut Length", { 340, 90, 100, 100 });
    cycleKey (pShimPitch, { 460, 110, 200, 34 });
    {
        auto* n = screen ({ 28, 196, 844, 60 }, [] (juce::Graphics& g, juce::Rectangle<float> r)
        { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText ("Low Cut and High Cut act on the reverb only. Cut Length gates the tail that many milliseconds after the sound stops (0 is off). Shimmer Pitch is the interval fed back by Shimmer.", r.reduced (6.0f, 4.0f).toNearestInt(), juce::Justification::topLeft, 5); });
        (void) n;
    }
    dial (pSeed, "Room Seed", { 28, 296, 100, 100 });
    toggleKey (pWetOnly, "WET ONLY", { 140, 300, 220, 34 }, 10.5f); toggleKey (pLfe, "REVERB THE LFE TOO", { 140, 342, 220, 34 }, 10.5f);
    {
        auto* n = screen ({ 372, 296, 500, 168 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
        {
            const int sl = haveView ? view.slots : 2;
            g.setColour (kTextDim); g.setFont (mono (9.0f));
            g.drawText (sl >= 6 ? "SURROUND TRACK:" : "STEREO TRACK:", r.reduced (10.0f, 6.0f).withHeight (14.0f), juce::Justification::centredLeft, false);
            g.setColour (kText); g.setFont (mono (9.5f));
            g.drawFittedText ("Every speaker gets its own tail, made from the same sixteen lines mixed a different way, so the channels do not sound the same. The early reflections are spread round the speakers. Width works on each left / right pair. The LFE passes dry unless you switch it on. Wet Only mutes the dry sound for a bus or a send.",
                              r.reduced (10.0f, 6.0f).withTrimmedTop (22.0f).toNearestInt(), juce::Justification::topLeft, 10);
        });
        (void) n;
    }
    key ("GAME >", { 20, 482, 860, 40 }, 13.0f, [] { return false; }, [this] { setPage (2); }, "Two rooms, A and B, and a Morph between them for a game to drive, with a door that muffles the tail on the way.");

    //==========================================================================
    // PAGE 3: GAME. Scene A / B morph, Door Muffle
    beginPage (2);
    panel ({ 20, 64, 560, 276 }); panel ({ 588, 64, 292, 276 }); panel ({ 20, 348, 560, 284 }); panel ({ 588, 348, 292, 284 });
    label ("SCENES", { 34, 69, 200, 14 }); label ("DECAY", { 602, 69, 200, 14 }); label ("ROOM B", { 34, 353, 300, 14 }); label ("OUTPUT", { 602, 353, 200, 14 });
    screen ({ 28, 88, 544, 144 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawScene (g, r); });
    {
        sceneTouch.setBounds (28, 88, 544, 144);
        auto setM = [this] (juce::Point<float> p)
        {
            const auto s = sceneGeom (544.0f, 144.0f, haveView ? view.sizeA : 1.0f, haveView ? view.sizeB : 1.0f);
            typed.setParamFromUi (pMorph, juce::jlimit (0.0f, 100.0f, std::round (1000.0f * (p.x - s.cA) / std::max (1.0f, s.cB - s.cA)) * 0.1f));
        };
        sceneTouch.onDown = setM; sceneTouch.onDrag = setM;
        sceneTouch.setTooltip ("Drag: walk from room A to room B. The sound follows at the Travel Time.");
        addAndMakeVisible (sceneTouch); reg (sceneTouch);
    }
    dial (pMorph, "Morph", { 28, 238, 104, 96 }); dial (pTravel, "Travel", { 136, 238, 104, 96 }); dial (pDoor, "Door Muffle", { 244, 238, 104, 96 });
    key ("GO TO A", { 360, 244, 204, 26 }, 11.0f, [] { return false; }, [this] { typed.setParamFromUi (pMorph, 0.0f); }, "Walk to room A (at the Travel Time).");
    key ("GO TO B", { 360, 274, 204, 26 }, 11.0f, [] { return false; }, [this] { typed.setParamFromUi (pMorph, 100.0f); }, "Walk to room B (at the Travel Time).");
    key ("COPY A TO B", { 360, 304, 204, 26 }, 10.0f, [] { return false; }, [this]
    {
        const int from[8] = { pSize, pDecay, pPre, pDamp, pBass, pEarly, pDiff, pPlace }, to[8] = { pBSize, pBDecay, pBPre, pBDamp, pBBass, pBEarly, pBDiff, pBPlace };
        for (int i = 0; i < 8; ++i) typed.setParamFromUi (to[i], typed.getParam (from[i]));
    }, "Make room B the same as room A, to start a morph from where you are.");
    screen ({ 596, 88, 276, 244 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawBands (g, r); });
    screen ({ 28, 372, 544, 150 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawCurves (g, r); });
    {
        const int ps[8] = { pBSize, pBDecay, pBPre, pBDamp, pBBass, pBEarly, pBDiff, pBPlace };
        const char* nm[8] = { "Size", "Decay", "Pre-delay", "Damping", "Bass", "Early", "Diffusion", "Place" };
        for (int i = 0; i < 8; ++i) dial (ps[i], nm[i], { 26 + 68 * i, 528, 68, 98 });
    }
    screen ({ 596, 372, 276, 208 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::title (g, r, "EVERY SPEAKER"); sk::game::drawMeters (g, r.withTrimmedTop (22.0f).reduced (6.0f, 4.0f), meters); });
    key ("< EXTRAS", { 596, 588, 276, 36 }, 11.0f, [] { return false; }, [this] { setPage (1); }, "Back to the extras page.");
    beginPage (0);

    // ---- the path strip above every page; the decay map and the sixteen lines are the shared graph
    PathSetup ps;
    ps.splitY = 235; ps.stretch = { topA };
    ps.topDraw = [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawTop (g, r); };
    ps.inLevel = [this] { return haveView ? view.inLevel : 0.0f; };
    ps.blocks = [this] { return pathBlocks(); };
    pathStrip (std::move (ps));
}

// one line a block: name, two short values, on / off, the pages its controls are on (the table the path strip reads)
std::vector<sk::path::Block> VaultConsole::pathBlocks() const
{
    using namespace sk::path;
    auto P = [this] (int i) { return typed.getParam (i); };
    auto pct = [] (float v) { return juce::String (juce::roundToInt (v)) + "%"; };
    const int sp = juce::jlimit (0, typed.info (pShimPitch).numChoices - 1, juce::roundToInt (P (pShimPitch)));
    return {
        { "IN", "", "", true, 0, true },
        { "PRE", juce::String (P (pPre), 0) + "MS", "ER " + pct (P (pEarly)), true, pageMain | pageGame },
        { "ROOM", "SIZE " + pct (P (pSize)), juce::String (P (pDecay), 1) + " S", true, pageMain | pageExtras | pageGame },
        { "DAMP", "DAMP " + pct (P (pDamp)), "BASS " + pct (P (pBass)), true, pageMain | pageGame },
        { "MOD", pct (P (pMod)), juce::String (P (pModRate), 2) + " HZ", P (pMod) > 0.5f, pageMain | pageExtras },
        { "SHIMMER", pct (P (pShim)), P (pShim) > 0.5f ? juce::String (typed.info (pShimPitch).choices[sp]).toUpperCase() : juce::String(), P (pShim) > 0.5f, pageMain | pageExtras },
        { "BLOOM", pct (P (pBloom)), P (pFreeze) > 0.5f ? "FROZEN" : "", P (pBloom) > 0.5f || P (pFreeze) > 0.5f, pageMain },
        { "FILTER", "LC " + juce::String (juce::roundToInt (P (pLowCut))), "HC " + juce::String (juce::roundToInt (P (pHighCut))), P (pLowCut) > 21.0f || P (pHighCut) < 19990.0f, pageExtras },
        { "CUT", P (pGateLen) > 0.5f ? juce::String (juce::roundToInt (P (pGateLen))) + "MS" : juce::String ("OFF"), "DUCK " + pct (P (pDuck)), P (pGateLen) > 0.5f || P (pDuck) > 0.5f, pageMain | pageExtras },
        { "SCENE", "MORPH " + juce::String (juce::roundToInt (P (pMorph))), "DOOR " + pct (P (pDoor)), P (pMorph) > 0.5f || P (pDoor) > 0.5f, pageGame },
        { "MIX", pct (P (pMix)), juce::String (P (pOutput), 1) + " DB", true, pageMain | pageExtras },
    };
}
