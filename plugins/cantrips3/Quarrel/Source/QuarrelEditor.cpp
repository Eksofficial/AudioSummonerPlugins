#include "QuarrelEditor.h"
#include "QuarrelRender.h"
#include <algorithm>
#include <cmath>

using namespace qrl;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    void quarrelPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = grimoire::col::bg;   // the shared ground (docs/design-system); the rest of this palette stays unique
        P.panel = juce::Colour (0xff1d1a14);
        P.line = juce::Colour (0xff463e30);
        P.ink = juce::Colour (0xfff6efe0);
        P.dim = juce::Colour (0xffb0a58c);
        P.accent = juce::Colour (0xffe0a24a);
        P.accent2 = juce::Colour (0xfffbe2a8);
        P.glow = juce::Colour (0xffe8a548);
    }

    // the little arrow beside the title
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        g.drawLine (r.getX(), r.getBottom(), r.getRight(), r.getY(), 1.8f);
        juce::Path head;
        head.startNewSubPath (r.getRight(), r.getY());
        head.lineTo (r.getRight() - 6.0f, r.getY() + 1.0f);
        head.lineTo (r.getRight() - 1.0f, r.getY() + 6.0f);
        head.closeSubPath();
        g.fillPath (head);
        g.drawLine (r.getX(), r.getBottom(), r.getX() - 3.0f, r.getBottom() - 1.0f, 1.2f);
    }

    const char* const kAbout =
        "Quarrel makes things fly past you and hit something: arrows, bolts, bullets, thrown axes, spears, spell bolts, fireballs and throwing stars.\n\n"
        "The map is seen from above, you in the middle and the way ahead up the page. Each shot flies a straight path at a steady speed, so the Doppler pitch change is true to the geometry. "
        "It gets louder as it nears and duller as it goes, pans along its path, and (in binaural) sits above or below you by Height. A bullet or bolt faster than sound has a crack as it goes by. "
        "When the path ends it hits a target and the impact reaches you after its own travel time.\n\n"
        "Speed, Range and Closest set the path (Closest is how near it comes). Size makes it bigger and lower, Spin makes it tumble, Crack is the snap of a fast pass. "
        "Impact Level and Ring set the hit and how long it rings or splashes. Variation makes every shot a little different (the same seed always makes the same sequence).\n\n"
        "Fire with the button or by clicking the map, with the Fire switch automated at a point in your song, from every hit on the track (Input Hits), or again and again (Repeat, while the song plays). "
        "Up to six shots fly at once. Projectile, Path and Impact are in the settings."
        "\n\nThe chip under the circle drags the sound out as files: Variations of them, Length seconds each, every one with its own seed (the same seed always makes the same file). They are rendered in the background a moment after you stop changing a setting.";
}

namespace
{
    using ExportSnap = sk::rite::ExportSet<QuarrelProcessor>::Snapshot;
    using ExportOut = sk::rite::ExportSet<QuarrelProcessor>::Out;

    // the render thread: every variation, with its own seed
    bool exportJob (const ExportSnap& snap, const std::atomic<bool>& cancel, ExportOut& out)
    {
        const int n = juce::jlimit (1, 10, (int) std::lround (snap.params[(size_t) pVariations]));
        const int seed = juce::jlimit (1, 9999, (int) std::lround (snap.params[(size_t) pSeed]));
        const juce::String what = juce::String (kProjectiles[juce::jlimit (0, kNumProjectiles - 1, (int) std::lround (snap.params[(size_t) pProjectile]))]) + " "
                           + kPaths[juce::jlimit (0, kNumPaths - 1, (int) std::lround (snap.params[(size_t) pPath]))];
        out.rate = snap.rate;
        for (int k = 0; k < n; ++k)
        {
            std::vector<float> L, R;
            if (! qrl::renderVariation (snap.params, snap.rate, k, cancel, L, R)) return false;
            out.L.push_back (std::move (L)); out.R.push_back (std::move (R));
            out.labels.push_back (what + " - seed " + juce::String (qrl::variationSeed (seed, k)));
        }
        return true;
    }
}

juce::AudioProcessorEditor* QuarrelTraits::createEditor (sk::SkProcessorBase& p)
{
    quarrelPalette();
    return sk::rite::makeEditor<QuarrelEditor> (static_cast<QuarrelProcessor&> (p));
}

//==============================================================================
QuarrelStage::QuarrelStage (QuarrelProcessor& p) : Stage (p), typed (p)
{
    impactAge.fill (-1.0f);
}

float QuarrelStage::scale() const
{
    // a square-root squash keeps near shots readable and far ones on the map
    return 118.0f / std::sqrt (juce::jmax (30.0f, param (pRange)));
}

juce::Point<float> QuarrelStage::toScreen (float x, float z, float sc) const
{
    const auto c = centre();
    auto sq = [] (float v) { return std::copysign (std::sqrt (std::abs (v)), v); };
    return { c.x + juce::jlimit (-135.0f, 135.0f, sq (x) * sc), c.y + 10.0f - juce::jlimit (-60.0f, 150.0f, sq (z) * sc) };
}

void QuarrelStage::stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w)
{
    setParam (pSpeed, param (pSpeed) * std::exp (w.deltaY * 0.4f));
}

void QuarrelStage::update (float dt)
{
    if (typed.copyView (view)) haveView = true;
    levelSm += (view.level - levelSm) * 0.3f;
    if (! haveView) return;
    const float sc = scale();
    for (int k = 0; k < qrl::Dsp::kProj; ++k)
    {
        auto& tr = trails[(size_t) k];
        if (view.act[(size_t) k] > 0.5f)
        {
            tr.pts[(size_t) tr.at] = toScreen (view.x[(size_t) k], view.z[(size_t) k], sc);
            tr.at = (tr.at + 1) % kTrail;
            tr.alive = 1.0f;
        }
        else tr.alive = juce::jmax (0.0f, tr.alive - dt * 2.5f);
    }
    for (int k = 0; k < qrl::Dsp::kImp; ++k)
    {
        const float a = view.iage[(size_t) k];
        if (a >= 0.0f && a < 0.02f) { impactAge[(size_t) k] = 0.0f; impactAt[(size_t) k] = toScreen (view.ix[(size_t) k], view.iz[(size_t) k], sc); }
        else if (impactAge[(size_t) k] >= 0.0f) { impactAge[(size_t) k] += dt; if (impactAge[(size_t) k] > 0.9f) impactAge[(size_t) k] = -1.0f; }
    }
}

void QuarrelStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = pal();
    const auto c = centre();
    const float sc = scale();
    const int path = juce::roundToInt (param (pPath));

    // you, and the way ahead
    glow (g, c + juce::Point<float> (0.0f, 10.0f), 30.0f, P.glow, 0.08f + 0.2f * levelSm);
    g.setColour (P.line.withAlpha (0.7f));
    g.drawLine (c.x, c.y + 10.0f, c.x, c.y - 140.0f, 0.8f);
    for (float m : { 10.0f, 30.0f, 100.0f })
    {
        const float r = std::sqrt (m) * sc;
        if (r > 140.0f) continue;
        g.setColour (P.line.withAlpha (0.6f));
        g.drawEllipse (c.x - r, c.y + 10.0f - r, r * 2.0f, r * 2.0f, 0.7f);
        g.setColour (P.dim.withAlpha (0.7f));
        g.setFont (mono (8.5f));
        g.drawText (juce::String ((int) m) + "m", juce::Rectangle<float> (c.x + 3.0f, c.y + 10.0f - r - 1.0f, 34.0f, 11.0f), juce::Justification::centredLeft, false);
    }
    g.setColour (P.ink);
    juce::Path me;
    me.addTriangle (c.x, c.y + 3.0f, c.x - 6.0f, c.y + 16.0f, c.x + 6.0f, c.y + 16.0f);
    g.fillPath (me);

    // the next shot's path, faint
    {
        const float range = param (pRange), closest = param (pClosest);
        juce::Point<float> a, b;
        if (path == hLeftRight) { a = toScreen (-0.5f * range, closest, sc); b = toScreen (0.5f * range, closest, sc); }
        else if (path == hRightLeft) { a = toScreen (0.5f * range, closest, sc); b = toScreen (-0.5f * range, closest, sc); }
        else if (path == hToward) { a = toScreen (0.0f, range, sc); b = toScreen (0.0f, closest, sc); }
        else { a = toScreen (0.0f, closest, sc); b = toScreen (0.0f, range, sc); }
        juce::Path pp; pp.startNewSubPath (a); pp.lineTo (b);
        const float dash[2] = { 5.0f, 5.0f };
        juce::Path dashed;
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, pp, dash, 2);
        g.setColour (P.accent.withAlpha (0.35f));
        g.fillPath (dashed);
        g.setColour (P.accent.withAlpha (0.5f));
        g.fillEllipse (b.x - 3.0f, b.y - 3.0f, 6.0f, 6.0f);     // the target
        g.drawEllipse (b.x - 7.0f, b.y - 7.0f, 14.0f, 14.0f, 0.8f);
    }

    // impacts
    for (int k = 0; k < qrl::Dsp::kImp; ++k)
    {
        const float a = impactAge[(size_t) k];
        if (a < 0.0f) continue;
        const float u = a / 0.9f;
        const auto q = impactAt[(size_t) k];
        glow (g, q, 24.0f * (1.0f - u) + 8.0f, P.accent2, 0.6f * (1.0f - u));
        g.setColour (P.accent.withAlpha (0.7f * (1.0f - u)));
        const float rr = 5.0f + 26.0f * u;
        g.drawEllipse (q.x - rr, q.y - rr, rr * 2.0f, rr * 2.0f, 1.2f);
    }

    // the shots and their trails
    if (haveView)
        for (int k = 0; k < qrl::Dsp::kProj; ++k)
        {
            auto& tr = trails[(size_t) k];
            if (tr.alive <= 0.0f) continue;
            for (int i = 0; i < kTrail; ++i)
            {
                const auto q = tr.pts[(size_t) ((tr.at + i) % kTrail)];
                const float f = (float) i / (float) kTrail;
                g.setColour (P.accent.withAlpha (tr.alive * (0.04f + 0.5f * f * f)));
                g.fillEllipse (q.x - 1.5f, q.y - 1.5f, 3.0f, 3.0f);
            }
            const auto head = tr.pts[(size_t) ((tr.at + kTrail - 1) % kTrail)];
            glow (g, head, 16.0f, P.glow, 0.6f * tr.alive);
            g.setColour (P.accent2.withAlpha (tr.alive));
            g.fillEllipse (head.x - 3.5f, head.y - 3.5f, 7.0f, 7.0f);
        }

    // what flies
    {
        const int pj = juce::jlimit (0, kNumProjectiles - 1, juce::roundToInt (param (pProjectile)));
        g.setColour (P.ink);
        g.setFont (cinzel (15.0f).withExtraKerningFactor (0.08f));
        g.drawText (juce::String (kProjectiles[pj]).toUpperCase(), juce::Rectangle<float> (c.x - 90.0f, c.y + 62.0f, 180.0f, 20.0f), juce::Justification::centred, false);
        g.setColour (P.dim);
        g.setFont (mono (9.0f));
        const float sp = param (pSpeed);
        g.drawText (juce::String (juce::roundToInt (sp)) + " m/s" + (sp > 343.0f ? "   SUPERSONIC" : ""),
                    juce::Rectangle<float> (c.x - 110.0f, c.y + 84.0f, 220.0f, 12.0f), juce::Justification::centred, false);
    }
}

//==============================================================================
QuarrelEditor::QuarrelEditor (QuarrelProcessor& p)
    : Editor (p, { "Quarrel", kAbout, drawMark }), typed (p), stage (p), exportSet (p, "Quarrel", exportJob)
{
    setStage (stage);

    static const struct { int param; const char* label; } dials[9] = {
        { pSpeed, "Speed" }, { pRange, "Range" }, { pClosest, "Closest" }, { pSize, "Size" }, { pSpin, "Spin" },
        { pCrack, "Crack" }, { pImpactAmt, "Impact" }, { pRing, "Ring" }, { pVary, "Variation" } };
    for (int i = 0; i < 9; ++i) nodes9[(size_t) i] = node (dials[i].param, dials[i].label, 40.0f * (float) i);

    button ("FIRE", [this] { typed.sendCommand (cmdFire); })->setTooltip ("Fire a shot (click the map too).");
    button ("NEXT PROJECTILE", [this] { nextProjectile(); })->setTooltip ("Change what flies: arrow, bolt, bullet, axe, spear, spell, fireball, star.");

    setting (pProjectile, "Projectile");
    setting (pPath, "Path");
    setting (pImpact, "Impact");
    setting (pTrigger, "Trigger");
    setting (pRate, "Repeat every");
    setting (pSensitivity, "Sensitivity");
    setting (pSeed, "Seed");
    setting (pVariations, "Variations");
    setting (pLength, "Length");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    settingsPage();
    setting (pHeight, "Height");
    setting (pDoppler, "Doppler");
    setting (pDry, "Dry");
    outputSettings();

    dragChip.readyText = "DRAG VARIATIONS";
    dragChip.busyText = "RENDERING...";
    dragChip.files = [this] { return exportSet.files(); };
    dragChip.busy = [this] { return exportSet.busy(); };
    dragChip.onDragged = [this] (const std::vector<juce::File>& f) { exportSet.keep (f); };
    dragChip.setTooltip ("Drag every variation (a WAV of Length seconds each, every one with its own seed) into your DAW or game project. Right-click to save copies.");
    setDragSet (dragChip);
}

void QuarrelEditor::nextProjectile()
{
    if (auto* prm = typed.state->getParameter (typed.info (pProjectile).id))
    {
        const int n = (juce::roundToInt (typed.getParam (pProjectile)) + 1) % kNumProjectiles;
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) n));
        prm->endChangeGesture();
    }
}

void QuarrelEditor::tick()
{
    exportSet.poll();
    if (stage.haveView)
    {
        nodes9[0]->lit = juce::jlimit (0.0f, 1.0f, typed.getParam (pSpeed) / 400.0f);
        nodes9[5]->lit = typed.getParam (pSpeed) > 343.0f ? typed.getParam (pCrack) * 0.01f : 0.0f;
        for (auto* n : { nodes9[0], nodes9[5] }) n->repaint();
    }
}

void QuarrelEditor::status (juce::String& s)
{
    if (! stage.haveView) { s = "Press FIRE, or put it on a track and play"; return; }
    const int t = juce::roundToInt (typed.getParam (pTrigger));
    if (t == tHits) s = "Every hit on the track fires a shot";
    else if (t == tRepeat) s = "Repeating every " + juce::String (typed.getParam (pRate), 1) + " s while the song plays";
    else s = juce::String (stage.view.shots) + " shots fired";
}
