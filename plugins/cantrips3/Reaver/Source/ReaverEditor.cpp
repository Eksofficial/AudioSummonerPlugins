#include "ReaverEditor.h"
#include <algorithm>
#include <cmath>

using namespace rvr;
using sk::rite::kPi;

namespace
{
    void reaverPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = grimoire::col::bg;   // the shared ground (docs/design-system); the rest of this palette stays unique
        P.panel = juce::Colour (0xff1c1416);
        P.line = juce::Colour (0xff43292f);
        P.ink = juce::Colour (0xfff3e7e3);
        P.dim = juce::Colour (0xffb08c8c);
        P.accent = juce::Colour (0xffe0566a);
        P.accent2 = juce::Colour (0xfff7d9a8);
        P.glow = juce::Colour (0xffff7a8c);
    }

    // the mark beside the title: a blade's arc
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        juce::Path p;
        p.startNewSubPath (r.getX(), r.getBottom());
        p.quadraticTo (r.getCentreX(), r.getY() - r.getHeight() * 0.3f, r.getRight(), r.getBottom());
        g.strokePath (p, juce::PathStrokeType (1.6f));
    }

    const char* const kAbout =
        "Reaver throws your own sound past you. It makes no sound of its own: put it on a scrape, a cloth, a fire, a gust, a foley layer, and the sound flies a path round your head.\n\n"
        "The circle is the arena seen from above; you are the mark in the middle and up is ahead. Drag the four nodes to bend the path. The bright dot is where your sound is: it pans, gets louder as it comes close, bends in pitch like a real pass-by (Doppler), gains weight in the lows when it is near and opens its highs when it moves fast.\n\n"
        "Swing sets how it moves (a slow wind-up and a snap, a whip, a double pass, a spin, a rush toward the hit). Trigger chooses what starts it: Loop (with a rest, tempo sync optional), On Hit (your sound starts one swing when it gets loud), or Scrub (hold it at one place). Suction swells the last stretch before the swing ends, and Gap cuts a short hole there so a hit on another track lands clean.\n\n"
        "At 100 % Mix you hear only the swing, so between swings it is silent.";
}

juce::AudioProcessorEditor* ReaverTraits::createEditor (sk::SkProcessorBase& p)
{
    reaverPalette();
    return sk::rite::makeEditor<ReaverEditor> (static_cast<ReaverProcessor&> (p));
}

//==============================================================================
ReaverStage::ReaverStage (ReaverProcessor& p) : Stage (p), typed (p) {}

void ReaverStage::update (float)
{
    if (typed.copyView (view)) haveView = true;
    levelSm += (view.level - levelSm) * 0.3f;
    hitSm = juce::jmax (hitSm * 0.9f, view.hit);
    if (view.seq != lastSeq) { lastSeq = view.seq; trailN = 0; }
    if (view.active != 0 && trailN < (int) trail.size())
        trail[(size_t) trailN++] = toPx (view.x, view.y);
    else if (trailN > 0 && (view.active == 0 || trailN >= (int) trail.size()))
    {
        for (int i = 1; i < trailN; ++i) trail[(size_t) (i - 1)] = trail[(size_t) i];
        --trailN;
        if (view.active != 0 && trailN < (int) trail.size()) trail[(size_t) trailN++] = toPx (view.x, view.y);
    }
}

void ReaverStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = pal();
    const auto c = centre();

    glow (g, c, 140.0f, P.glow, 0.04f + 0.2f * levelSm + 0.15f * hitSm);
    g.setColour (P.panel.withAlpha (0.8f));
    g.fillEllipse (c.x - 126.0f, c.y - 126.0f, 252.0f, 252.0f);
    for (float m : { 1.0f, 2.0f, 3.0f, 4.0f })
    {
        g.setColour (P.line.withAlpha (m == 4.0f ? 0.7f : 0.4f));
        g.drawEllipse (c.x - m * kMetre, c.y - m * kMetre, m * kMetre * 2.0f, m * kMetre * 2.0f, 1.0f);
    }
    g.setColour (P.line.withAlpha (0.5f));
    g.drawLine (c.x - 126.0f, c.y, c.x + 126.0f, c.y, 1.0f);
    g.drawLine (c.x, c.y - 126.0f, c.x, c.y + 126.0f, 1.0f);

    // the path
    const int swing = juce::roundToInt (param (pSwing));
    juce::Path path;
    if (swing == sFlail)
    {
        const float rad = 0.7f + 0.25f * (std::hypot (param (pN1x), param (pN1y)) + std::hypot (param (pN2x), param (pN2y)));
        path.addEllipse (c.x - rad * kMetre, c.y - rad * kMetre, rad * 2.0f * kMetre, rad * 2.0f * kMetre);
    }
    else
    {
        float n[8];
        for (int i = 0; i < 8; ++i) n[i] = param (pN0x + i);
        for (int i = 0; i <= 48; ++i)
        {
            double x, y; Dsp::bezier (n, i / 48.0, x, y);
            const auto q = toPx ((float) x, (float) y);
            if (i == 0) path.startNewSubPath (q); else path.lineTo (q);
        }
    }
    g.setColour (P.accent.withAlpha (0.55f));
    g.strokePath (path, juce::PathStrokeType (2.0f));

    // the control polygon and the nodes
    if (swing != sFlail)
    {
        g.setColour (P.dim.withAlpha (0.35f));
        for (int i = 0; i < 3; ++i)
            g.drawLine (juce::Line<float> (toPx (param (pN0x + 2 * i), param (pN0y + 2 * i)), toPx (param (pN0x + 2 * i + 2), param (pN0y + 2 * i + 2))), 1.0f);
        const char* const names[4] = { "START", "", "", "HIT" };
        for (int i = 0; i < 4; ++i)
        {
            const auto q = toPx (param (pN0x + 2 * i), param (pN0y + 2 * i));
            const bool end = i == 0 || i == 3, hot = i == dragNode || i == hoverNode;
            glow (g, q, hot ? 16.0f : 9.0f, P.glow, (hot ? 0.5f : 0.2f) + (i == 0 ? 0.5f * hitSm : 0.0f));
            g.setColour (end ? P.accent2 : P.dim);
            g.drawEllipse (q.x - 5.5f, q.y - 5.5f, 11.0f, 11.0f, hot ? 2.2f : 1.5f);
            if (end) g.fillEllipse (q.x - 2.0f, q.y - 2.0f, 4.0f, 4.0f);
            if (*names[i])
            {
                g.setFont (cinzel (8.5f).withExtraKerningFactor (0.2f));
                g.setColour (P.dim.withAlpha (0.9f));
                g.drawText (names[i], juce::Rectangle<float> (q.x - 24.0f, q.y + 8.0f, 48.0f, 11.0f), juce::Justification::centred, false);
            }
        }
    }

    // you
    g.setColour (P.ink);
    juce::Path tri; tri.addTriangle (c.x, c.y - 7.0f, c.x - 5.0f, c.y + 5.0f, c.x + 5.0f, c.y + 5.0f);
    g.fillPath (tri);

    // the sound: a trail and a bright dot
    for (int i = 0; i < trailN; ++i)
    {
        const float a = (float) (i + 1) / (float) juce::jmax (1, trailN);
        g.setColour (P.accent2.withAlpha (0.45f * a * a));
        const float r = 1.5f + 2.0f * a;
        g.fillEllipse (trail[(size_t) i].x - r, trail[(size_t) i].y - r, r * 2.0f, r * 2.0f);
    }
    if (view.active != 0)
    {
        const auto q = toPx (view.x, view.y);
        glow (g, q, 14.0f + 8.0f * view.speed, P.glow, 0.5f + 0.4f * levelSm);
        g.setColour (P.accent2);
        g.fillEllipse (q.x - 4.0f, q.y - 4.0f, 8.0f, 8.0f);
    }
}

void ReaverStage::gesture (int n, bool begin)
{
    for (int k = 0; k < 2; ++k)
        if (auto* p = typed.state->getParameter (typed.info (pN0x + 2 * n + k).id))
        {
            if (begin) p->beginChangeGesture(); else p->endChangeGesture();
        }
}

void ReaverStage::setNode (int n, juce::Point<float> px)
{
    const float x = juce::jlimit (-4.0f, 4.0f, (px.x - centre().x) / kMetre), y = juce::jlimit (-4.0f, 4.0f, (centre().y - px.y) / kMetre);
    for (int k = 0; k < 2; ++k)
        if (auto* p = typed.state->getParameter (typed.info (pN0x + 2 * n + k).id))
            p->setValueNotifyingHost (p->convertTo0to1 (k == 0 ? x : y));
}

void ReaverStage::stageDown (juce::Point<float> p, const juce::MouseEvent&)
{
    dragNode = -1;
    float best = 14.0f;
    for (int i = 0; i < 4; ++i)
    {
        const float d = p.getDistanceFrom (toPx (param (pN0x + 2 * i), param (pN0y + 2 * i)));
        if (d < best) { best = d; dragNode = i; }
    }
    if (dragNode >= 0) gesture (dragNode, true);
}

void ReaverStage::stageDrag (juce::Point<float> p, const juce::MouseEvent&)
{
    if (dragNode >= 0) setNode (dragNode, p);
}

void ReaverStage::stageUp (juce::Point<float>, const juce::MouseEvent&)
{
    if (dragNode >= 0) gesture (dragNode, false);
    dragNode = -1;
}

void ReaverStage::stageDouble (juce::Point<float> p)
{
    for (int i = 0; i < 4; ++i)
        if (p.getDistanceFrom (toPx (param (pN0x + 2 * i), param (pN0y + 2 * i))) < 14.0f)
        {
            resetParam (pN0x + 2 * i); resetParam (pN0y + 2 * i);
            return;
        }
}

//==============================================================================
ReaverEditor::ReaverEditor (ReaverProcessor& p)
    : Editor (p, { "Reaver", kAbout, drawMark }), typed (p), stage (p)
{
    setStage (stage);

    node (pTime,    "Time",     0.0f);
    node (pDoppler, "Doppler",  45.0f);
    nodeKin = node (pKinetic, "Kinetic", 90.0f);
    node (pWeight,  "Weight",   135.0f);
    node (pEdge,    "Edge",     180.0f);
    node (pWhip,    "Whip",     225.0f);
    node (pSweep,   "Sweep",    270.0f);
    node (pSuck,    "Suction",  315.0f);

    swingButton = button ("SWING: CLEAVER", [this] { cycle (pSwing, 5); });
    swingButton->setTooltip ("Cleaver, Rapier, Polearm, Flail, Riser: how the swing moves along its path.");
    trigButton = button ("TRIGGER: LOOP", [this] { cycle (pTrigger, 3); });
    trigButton->setTooltip ("Loop, On Hit (your sound starts a swing) or Scrub (hold at Position).");
    button ("SWING NOW", [this] { typed.sendCommand (cmdFire); })->setTooltip ("Start one swing now (in On Hit mode).");

    setting (pSwing, "Swing");
    setting (pTrigger, "Trigger");
    setting (pPos, "Position (Scrub)");
    setting (pSync, "Tempo sync");
    setting (pDiv, "Note length");
    setting (pRest, "Rest");
    setting (pSens, "Sensitivity");
    setting (pHold, "Holdoff");
    setting (pGap, "Gap");
    setting (pDepth, "Gap depth");
    setting (pMix, "Mix");
    setting (pOutput, "Output");
}

void ReaverEditor::cycle (int index, int count)
{
    auto* prm = proc.state->getParameter (proc.info (index).id);
    if (prm == nullptr) return;
    const int next = (juce::roundToInt (proc.getParam (index)) + 1) % count;
    prm->beginChangeGesture();
    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) next));
    prm->endChangeGesture();
}

void ReaverEditor::tick()
{
    const int s = juce::roundToInt (proc.getParam (pSwing)), t = juce::roundToInt (proc.getParam (pTrigger));
    if (s != lastSwing && swingButton != nullptr)
    {
        lastSwing = s;
        swingButton->setButtonText (juce::String ("SWING: ") + juce::String (kSwingNames[juce::jlimit (0, 4, s)]).toUpperCase());
        swingButton->repaint();
    }
    if (t != lastTrig && trigButton != nullptr)
    {
        lastTrig = t;
        trigButton->setButtonText (juce::String ("TRIGGER: ") + juce::String (kTriggerNames[juce::jlimit (0, 2, t)]).toUpperCase());
        trigButton->repaint();
    }
    if (stage.haveView && nodeKin != nullptr)
    {
        nodeKin->lit = juce::jlimit (0.0f, 1.0f, stage.view.speed);
        nodeKin->repaint();
    }
}

void ReaverEditor::status (juce::String& s)
{
    const auto& v = stage.view;
    s = juce::String (v.seq) + " swings   .   " + (v.active != 0 ? "swinging" : "waiting") + "   .   drag the nodes to bend the path";
}
