#include "DistanceEditor.h"
#include <algorithm>
#include <cmath>

using namespace dst;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    void distancePalette()
    {
        auto& P = sk::rite::pal();
        P.bg = grimoire::col::bg;   // the shared ground (docs/design-system); the rest of this palette stays unique
        P.panel = juce::Colour (0xff101c25);
        P.line = juce::Colour (0xff27414f);
        P.ink = juce::Colour (0xffe6f4fa);
        P.dim = juce::Colour (0xff86a9ba);
        P.accent = juce::Colour (0xff4fc3d9);
        P.accent2 = juce::Colour (0xffbdf1fb);
        P.glow = juce::Colour (0xff5ad0e6);
    }

    // the little mark beside the title: three arcs spreading from a point
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        const auto o = juce::Point<float> (r.getX() + 1.0f, r.getBottom() - 1.0f);
        g.setColour (c);
        for (int i = 1; i <= 3; ++i)
        {
            juce::Path p;
            p.addCentredArc (o.x, o.y, (float) i * r.getWidth() * 0.34f, (float) i * r.getWidth() * 0.34f, 0.0f, 0.15f * kPi, 0.5f * kPi - 0.15f * kPi, true);
            g.strokePath (p, juce::PathStrokeType (1.5f));
        }
        g.fillEllipse (o.x - 2.0f, o.y - 2.0f, 4.0f, 4.0f);
    }

    const char* const kAbout =
        "Distance shows how a sound behaves when it is far away, when it moves, and when something stands between it and you.\n\n"
        "The middle of the circle is you. The lamp is the sound: drag it nearer or farther (a log scale, so close changes matter as much as far ones) and round to place it left or right. "
        "As it moves away it gets quieter by the real inverse-distance law (Rolloff), duller as the air takes away the highs (Air), later (sound takes about 3 ms to cross a metre) "
        "while the room tail stays put, so a far sound is mostly room. Your stereo image narrows toward a single point as it goes.\n\n"
        "Motion moves it for you at a steady speed: Approach, Recede, or Pass By (past you at Closest, sweeping across the image and away). Press GO, or automate Go, "
        "to start it. Because the movement is steady and the delay is real, the Doppler pitch change is true to life; Doppler turns it down or off.\n\n"
        "Occlusion puts a barrier between you and the sound: a door, a wall, a thick wall, glass, water or a muffling cloth. It glides over Transition seconds, "
        "so automating it opens a door or steps round a corner without a jump. OPEN / CLOSE flips between open and fully blocked.\n\n"
        "Room is the reverb tail (it does not fall with distance the way the direct sound does) and Room Size is small to a big hall. "
        "Use the plugin on a single sound or a bus, and set Mix to 100% unless you want the unprocessed sound mixed back in.";
}

juce::AudioProcessorEditor* DistanceTraits::createEditor (sk::SkProcessorBase& p)
{
    distancePalette();
    return sk::rite::makeEditor<DistanceEditor> (static_cast<DistanceProcessor&> (p));
}

//==============================================================================
DistanceStage::DistanceStage (DistanceProcessor& p) : Stage (p), typed (p)
{
    for (auto& t : trail) t = centre();
}

// log scale: 1 m is just outside you, 300 m at the outer ring
juce::Point<float> DistanceStage::where (float dist, float az) const
{
    const float u = std::log (juce::jlimit (1.0f, 300.0f, dist)) / std::log (300.0f);
    return sk::rite::onCircle (centre(), 22.0f + u * 88.0f, az);
}

void DistanceStage::moveTo (juce::Point<float> p)
{
    const auto c = centre();
    const float dx = p.x - c.x, dy = p.y - c.y;
    const float r = std::sqrt (dx * dx + dy * dy);
    const float u = juce::jlimit (0.0f, 1.0f, (r - 22.0f) / 88.0f);
    setParam (pDistance, std::exp (u * std::log (300.0f)));
    const float a = std::atan2 (dx, -dy);           // 0 = straight ahead
    setParam (pPan, juce::jlimit (-100.0f, 100.0f, std::sin (a) * 100.0f));
}

void DistanceStage::stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w)
{
    setParam (pDistance, param (pDistance) * std::exp (-w.deltaY * 0.35f));
}

void DistanceStage::update (float)
{
    if (typed.copyView (view)) haveView = true;
    levelSm += (view.level - levelSm) * 0.3f;
    occSm += (view.occ - occSm) * 0.3f;
    if (haveView)
    {
        trail[(size_t) trailAt] = where (view.dist, view.az);
        trailAt = (trailAt + 1) % kTrail;
    }
}

void DistanceStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = pal();
    const auto c = centre();
    const float dist = haveView ? view.dist : param (pDistance);
    const float az = haveView ? view.az : std::asin (juce::jlimit (-1.0f, 1.0f, param (pPan) * 0.01f));
    const float t = (float) time;

    // distance rings with their metres
    for (float m : { 3.0f, 10.0f, 30.0f, 100.0f, 300.0f })
    {
        const float r = 22.0f + std::log (m) / std::log (300.0f) * 88.0f;
        g.setColour (P.line.withAlpha (0.75f));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 0.8f);
        g.setColour (P.dim.withAlpha (0.8f));
        g.setFont (mono (8.5f));
        g.drawText (juce::String ((int) m) + "m", juce::Rectangle<float> (c.x + 3.0f, c.y - r - 1.0f, 36.0f, 11.0f), juce::Justification::centredLeft, false);
    }

    // you
    glow (g, c, 26.0f, P.glow, 0.10f + 0.25f * levelSm);
    g.setColour (P.ink);
    g.fillEllipse (c.x - 4.0f, c.y - 4.0f, 8.0f, 8.0f);
    g.setColour (P.ink.withAlpha (0.6f));
    g.drawLine (c.x, c.y - 4.0f, c.x, c.y - 12.0f, 1.2f);      // the way you face

    // the line to the sound, and a barrier across it
    const auto pt = where (dist, az);
    g.setColour (P.accent.withAlpha (0.25f));
    g.drawLine (c.x, c.y, pt.x, pt.y, 1.0f);
    if (occSm > 0.02f)
    {
        const float ru = 22.0f + std::log (juce::jlimit (1.0f, 300.0f, dist)) / std::log (300.0f) * 88.0f;
        const float rb = juce::jmax (30.0f, ru * 0.55f + 10.0f);
        const float half = 0.2f + 0.12f * occSm;
        arc (g, c, juce::jmin (rb, ru - 8.0f), az - half, az + half, P.accent2.withAlpha (0.25f + 0.65f * occSm), 2.0f + 5.0f * occSm);
    }

    // the trail
    for (int i = 0; i < kTrail; ++i)
    {
        const auto q = trail[(size_t) ((trailAt + i) % kTrail)];
        const float a = (float) i / (float) kTrail;
        g.setColour (P.accent.withAlpha (0.05f + 0.35f * a * a));
        g.fillEllipse (q.x - 1.5f, q.y - 1.5f, 3.0f, 3.0f);
    }

    // the sound: a lamp that dims and softens with distance
    const float near01 = 1.0f - std::log (juce::jlimit (1.0f, 300.0f, dist)) / std::log (300.0f);
    glow (g, pt, 14.0f + 22.0f * near01 + 6.0f * levelSm, P.glow, 0.25f + 0.5f * near01);
    g.setColour (P.accent2.withAlpha (0.55f + 0.45f * near01));
    g.fillEllipse (pt.x - 5.0f, pt.y - 5.0f, 10.0f, 10.0f);
    if (haveView && view.running)
    {
        g.setColour (P.accent.withAlpha (0.5f));
        const float rr = 9.0f + 4.0f * std::sin (t * 7.0f);
        g.drawEllipse (pt.x - rr, pt.y - rr, rr * 2.0f, rr * 2.0f, 1.0f);
    }

    // the numbers
    {
        const juce::String big = dist < 10.0f ? juce::String (dist, 1) + " m" : juce::String (juce::roundToInt (dist)) + " m";
        g.setColour (P.ink);
        g.setFont (cinzel (15.0f).withExtraKerningFactor (0.08f));
        g.drawText (big, juce::Rectangle<float> (c.x - 60.0f, c.y + 66.0f, 120.0f, 20.0f), juce::Justification::centred, false);
        if (haveView)
        {
            const float dbv = 20.0f * std::log10 (juce::jmax (1.0e-4f, std::pow (1.0f / juce::jmax (1.0f, dist), param (pRolloff) * 0.01f)));
            g.setColour (P.dim);
            g.setFont (mono (9.0f));
            juce::String s = juce::String (dbv, 1) + " dB   AIR " + juce::String (view.airHz / 1000.0f, 1) + " kHz";
            if (view.running) s += "   " + juce::String (juce::roundToInt (view.speed)) + " m/s";
            g.drawText (s, juce::Rectangle<float> (c.x - 130.0f, c.y + 88.0f, 260.0f, 12.0f), juce::Justification::centred, false);
        }
    }
}

//==============================================================================
DistanceEditor::DistanceEditor (DistanceProcessor& p)
    : Editor (p, { "Distance", kAbout, drawMark }), typed (p), stage (p)
{
    setStage (stage);

    static const struct { int param; const char* label; } dials[9] = {
        { pDistance, "Distance" }, { pPan, "Pan" }, { pAir, "Air" }, { pRolloff, "Rolloff" }, { pRoom, "Room" },
        { pSize, "Room Size" }, { pOccAmt, "Occlusion" }, { pOccTime, "Transition" }, { pMix, "Mix" } };
    for (int i = 0; i < 9; ++i) nodes9[(size_t) i] = node (dials[i].param, dials[i].label, 40.0f * (float) i);

    button ("GO", [this] { typed.sendCommand (cmdGo); })->setTooltip ("Start the Motion (Approach, Recede or Pass By).");
    barrierButton = button ("CLOSE", [this] { toggleBarrier(); });
    barrierButton->setTooltip ("Put the barrier between you and the sound, or take it away. It glides over Transition seconds.");

    setting (pMotion, "Motion");
    setting (pClosest, "Closest");
    setting (pTravel, "Travel time");
    setting (pLoop, "Loop the move");
    setting (pOccType, "Barrier");
    setting (pDoppler, "Doppler");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    outputSettings();
}

void DistanceEditor::toggleBarrier()
{
    if (auto* prm = typed.state->getParameter (typed.info (pOccAmt).id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (typed.getParam (pOccAmt) < 50.0f ? 1.0f : 0.0f);
        prm->endChangeGesture();
    }
}

void DistanceEditor::tick()
{
    if (barrierButton != nullptr)
        barrierButton->setButtonText (typed.getParam (pOccAmt) < 50.0f ? "CLOSE" : "OPEN");
    if (stage.haveView)
    {
        nodes9[0]->lit = 1.0f - std::log (juce::jlimit (1.0f, 300.0f, stage.view.dist)) / std::log (300.0f);
        nodes9[6]->lit = stage.view.occ;
        for (auto* n : { nodes9[0], nodes9[6] }) n->repaint();
    }
}

void DistanceEditor::status (juce::String& s)
{
    if (! stage.haveView) { s = "Put it on a track and play something"; return; }
    const auto& v = stage.view;
    static const char* occ[] = { "a door", "a wall", "a thick wall", "glass", "water", "a muffling cloth" };
    if (v.occ > 0.05f) s = juce::String (juce::roundToInt (v.occ * 100.0f)) + "% blocked by " + occ[juce::jlimit (0, 5, v.occType)];
    else if (v.running) s = "Moving at " + juce::String (juce::roundToInt (v.speed)) + " m/s";
    else s = "Drag the lamp, or press GO to move it";
}
