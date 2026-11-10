#include "UndercroftEditor.h"
#include <algorithm>
#include <cmath>

using namespace ucr;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    void undercroftPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff0b0a06);
        P.panel = juce::Colour (0xff1c1809);
        P.line = juce::Colour (0xff4a4022);
        P.ink = juce::Colour (0xfff3ecd0);
        P.dim = juce::Colour (0xffa99d74);
        P.accent = juce::Colour (0xffd9c24a);
        P.accent2 = juce::Colour (0xfff6efb0);
        P.glow = juce::Colour (0xffe3cf5a);
    }

    // the little mark beside the title: an arch with a candle in it
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        juce::Path p;
        p.startNewSubPath (r.getX(), r.getBottom());
        p.lineTo (r.getX(), r.getCentreY());
        p.addCentredArc (r.getCentreX(), r.getCentreY(), r.getWidth() * 0.5f, r.getHeight() * 0.5f, 0.0f, -0.5f * kPi, 0.5f * kPi, false);
        p.lineTo (r.getRight(), r.getBottom());
        g.strokePath (p, juce::PathStrokeType (1.6f));
        g.fillEllipse (r.getCentreX() - 1.5f, r.getCentreY() - 1.0f, 3.0f, 6.0f);
    }

    const char* const kAbout =
        "Undercroft is a place that should be empty, and is not. It is a cult's catacomb stretched out into something endless and dim, in three parts.\n\n"
        "The place: six chambers (Crypt, Nave, Cistern, Catacomb, Ossuary and the Between, a vast empty hum), each with its own hall, walls and cold drone. Hall is the reverb on your sound, Dim darkens the walls, "
        "Drone is the air of the place. Wrongness is how far it has gone off: the hall wobbles, the drone beats against itself a hair out of tune, and every so often the air goes missing.\n\n"
        "The presences: footsteps on stone, doors (a slow creak, then a thud), something dragged, chanting through the walls, always somewhere else in the dark. Presence is how loud, Activity how often, "
        "Footsteps, Doors, Dragging and Murmur how much of each. Nearness is how close: far is faint, dull and mostly echo, near is clear. Creep walks them slowly closer and lets them fall back, and they never quite arrive.\n\n"
        "The slip: SLIP (or double-click the circle, or automate Slip) dives the sound under a swelling pressure, muffled and ducked, pops, and comes up in the Slip To chamber. Switch it off to slip back. Slip Time is how long it takes.\n\n"
        "The same Seed and settings always make the same happenings. Use it on a bus under a scene, or on one sound to send it somewhere it should not be.";
}

juce::AudioProcessorEditor* UndercroftTraits::createEditor (sk::SkProcessorBase& p)
{
    undercroftPalette();
    return sk::rite::makeEditor<UndercroftEditor> (static_cast<UndercroftProcessor&> (p));
}

//==============================================================================
UndercroftStage::UndercroftStage (UndercroftProcessor& p) : Stage (p), typed (p) {}

void UndercroftStage::toggleSlip()
{
    setParam (pSlip, param (pSlip) < 0.5f ? 1.0f : 0.0f);
}

void UndercroftStage::stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w)
{
    setParam (pNear, param (pNear) + w.deltaY * 20.0f);
}

void UndercroftStage::update (float)
{
    if (typed.copyView (view)) haveView = true;
    levelSm += (view.level - levelSm) * 0.3f;
    nearSm += (view.nearEff - nearSm) * 0.2f;
    wrongSm += (view.wrong - wrongSm) * 0.1f;
}

void UndercroftStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = pal();
    const auto c = centre();
    const float t = (float) time;
    const float R1 = 112.0f, R0 = 34.0f;
    const float dim = param (pDim) * 0.01f, wrong = wrongSm;

    // the candles: a ring that gutters with Wrongness and darkens with Dim
    for (int i = 0; i < 12; ++i)
    {
        const float a = kTwoPi * (float) i / 12.0f;
        const float flick = 0.6f + 0.4f * std::sin (t * (2.0f + 0.37f * (float) i) + (float) i * 1.7f);
        const float gutter = wrong > 0.05f && std::fmod (t * 0.3f + (float) i * 0.173f, 1.0f) < wrong * 0.35f ? 0.15f : 1.0f;
        const auto q = onCircle (c, R1 + 22.0f, a);
        glow (g, q, 16.0f, P.glow, (0.25f + 0.2f * levelSm) * flick * gutter * (1.0f - 0.55f * dim));
        g.setColour (P.accent2.withAlpha (0.6f * gutter));
        g.fillEllipse (q.x - 1.8f, q.y - 1.8f, 3.6f, 3.6f);
    }

    // the rings (they drift out of true when it is wrong)
    for (int k = 0; k < 3; ++k)
    {
        const float r = R0 + (R1 - R0) * (float) k / 2.0f;
        const float off = wrong * 5.0f * std::sin (t * (0.5f + 0.3f * (float) k) + (float) k);
        g.setColour (P.line.withAlpha (0.8f));
        g.drawEllipse (c.x - r + off, c.y - r - off * 0.5f, r * 2.0f, r * 2.0f, 0.9f);
    }
    tickRing (g, c, R1 + 4.0f, 48, 3.0f, P.line.withAlpha (0.8f), t * 0.02f, 4, 1.0f);

    // how near they are now
    {
        const float rn = R1 - (R1 - R0 - 10.0f) * nearSm;
        juce::Path pp; pp.addEllipse (c.x - rn, c.y - rn, rn * 2.0f, rn * 2.0f);
        const float dash[2] = { 3.0f, 5.0f };
        juce::Path dashed;
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, pp, dash, 2);
        g.setColour (P.accent.withAlpha (0.35f + 0.3f * nearSm));
        g.fillPath (dashed);
    }

    // the sigil in the middle: an eye in a triangle in a circle
    {
        const float s = 20.0f;
        g.setColour (P.accent.withAlpha (0.55f));
        g.drawEllipse (c.x - s, c.y - s, s * 2.0f, s * 2.0f, 1.0f);
        juce::Path tri;
        tri.addTriangle (c.x, c.y - s * 0.95f, c.x - s * 0.85f, c.y + s * 0.55f, c.x + s * 0.85f, c.y + s * 0.55f);
        g.strokePath (tri, juce::PathStrokeType (1.0f));
        const float lid = 0.3f + 0.7f * (0.5f + 0.5f * std::sin (t * 0.4f)) * (haveView && view.slipU >= 0.0f ? 0.2f : 1.0f);
        glow (g, { c.x, c.y + 2.0f }, 14.0f, P.glow, 0.3f + 0.5f * levelSm);
        g.setColour (P.accent2);
        g.fillEllipse (c.x - 4.0f, c.y + 2.0f - 4.0f * lid, 8.0f, 8.0f * lid);
    }

    // the presences: shadows out in the dark, shaped like what they are
    if (haveView)
        for (int k = 0; k < Dsp::kEv; ++k)
        {
            const int kind = view.kind[(size_t) k];
            if (kind < 0) continue;
            const float u = view.u[(size_t) k], n = view.nearV[(size_t) k];
            const float r = R1 - (R1 - R0 - 10.0f) * n, a = view.az[(size_t) k];
            const auto q = onCircle (c, r, a);
            const float vis = std::sin (kPi * juce::jlimit (0.0f, 1.0f, u)) * (0.35f + 0.65f * n);
            g.setColour (P.ink.withAlpha (0.8f * vis));
            if (kind == kSteps)
            {
                for (int s = 0; s < 4; ++s)
                {
                    const auto qs = onCircle (c, r + 7.0f * (float) s, a + 0.05f * (float) (s % 2 ? 1 : -1));
                    g.fillEllipse (qs.x - 1.8f, qs.y - 1.8f, 3.6f, 3.6f);
                }
            }
            else if (kind == kDoors)
            {
                arc (g, c, r, a - 0.07f, a + 0.07f, P.ink.withAlpha (0.85f * vis), 5.0f);
            }
            else if (kind == kDrag)
            {
                arc (g, c, r, a - 0.22f * u, a + 0.05f, P.ink.withAlpha (0.6f * vis), 2.0f);
            }
            else
            {
                for (int s = 0; s < 3; ++s)
                {
                    const auto qs = onCircle (c, r, a + 0.07f * (float) (s - 1));
                    const float bob = std::abs (std::sin (t * (3.0f + (float) s) + (float) k));
                    g.fillEllipse (qs.x - 1.8f, qs.y - 3.0f * bob - 1.0f, 3.6f, 3.6f + 3.0f * bob);
                }
            }
            glow (g, q, 14.0f, P.dim, 0.18f * vis);
        }

    // a slip: the dark closes in like an iris, and opens again
    if (haveView && view.slipU >= 0.0f)
    {
        const float u = view.slipU;
        const float open = u < 0.5f ? 1.0f - u / 0.5f * 0.92f : (u - 0.5f) / 0.5f * 0.92f + 0.08f;
        const float rr = (R1 + 70.0f) * open;
        juce::Path p;
        p.addRectangle (0.0f, 0.0f, 520.0f, 420.0f);
        p.addEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f);
        p.setUsingNonZeroWinding (false);
        g.setColour (P.bg.withAlpha (0.92f));
        g.fillPath (p);
        g.setColour (P.accent.withAlpha (0.5f));
        g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 1.0f);
    }

    // where you are
    {
        const int ch = juce::jlimit (0, kNumChambers - 1, haveView ? view.chamber : juce::roundToInt (param (pChamber)));
        g.setColour (P.ink);
        g.setFont (cinzel (14.0f).withExtraKerningFactor (0.1f));
        g.drawText (juce::String (kChambers[ch]).toUpperCase(), juce::Rectangle<float> (c.x - 90.0f, c.y + 26.0f, 180.0f, 20.0f), juce::Justification::centred, false);
        g.setColour (P.dim);
        g.setFont (mono (9.0f));
        g.drawText (haveView && view.there ? "SOMEWHERE ELSE" : "HERE", juce::Rectangle<float> (c.x - 90.0f, c.y + 46.0f, 180.0f, 12.0f), juce::Justification::centred, false);
    }
}

//==============================================================================
UndercroftEditor::UndercroftEditor (UndercroftProcessor& p)
    : Editor (p, { "Undercroft", kAbout, drawMark }), typed (p), stage (p)
{
    setStage (stage);

    static const struct { int param; const char* label; } dials[9] = {
        { pHall, "Hall" }, { pDim, "Dim" }, { pDrone, "Drone" }, { pWrong, "Wrongness" }, { pPresence, "Presence" },
        { pNear, "Nearness" }, { pCreep, "Creep" }, { pActivity, "Activity" }, { pDry, "Dry" } };
    for (int i = 0; i < 9; ++i) nodes9[(size_t) i] = node (dials[i].param, dials[i].label, 40.0f * (float) i);

    slipButton = button ("SLIP", [this] { toggleSlip(); });
    slipButton->setTooltip ("Slip through the floor into the Slip To chamber, and press again to slip back (double-click the circle too).");
    button ("NEXT CHAMBER", [this] { nextChamber(); })->setTooltip ("Change the chamber you are in.");

    setting (pChamber, "Chamber");
    setting (pSlipTo, "Slip to");
    setting (pSlipTime, "Slip time");
    setting (pSteps, "Footsteps");
    setting (pDoors, "Doors");
    setting (pDrag, "Dragging");
    setting (pMurmur, "Murmur");
    setting (pWidth, "Width");
    setting (pSeed, "Seed");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    outputSettings();
}

void UndercroftEditor::toggleSlip()
{
    if (auto* prm = typed.state->getParameter (typed.info (pSlip).id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (typed.getParam (pSlip) < 0.5f ? 1.0f : 0.0f);
        prm->endChangeGesture();
    }
}

void UndercroftEditor::nextChamber()
{
    if (auto* prm = typed.state->getParameter (typed.info (pChamber).id))
    {
        const int n = (juce::roundToInt (typed.getParam (pChamber)) + 1) % kNumChambers;
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) n));
        prm->endChangeGesture();
    }
}

void UndercroftEditor::tick()
{
    if (slipButton != nullptr)
        slipButton->setToggleState (typed.getParam (pSlip) > 0.5f, juce::dontSendNotification);
    if (stage.haveView)
    {
        nodes9[3]->lit = stage.view.wrong;
        nodes9[5]->lit = stage.view.nearEff;
        nodes9[2]->lit = juce::jlimit (0.0f, 1.0f, stage.view.hum * 0.6f);
        for (auto* n : { nodes9[2], nodes9[3], nodes9[5] }) n->repaint();
    }
}

void UndercroftEditor::status (juce::String& s)
{
    if (! stage.haveView) { s = "Put it on a track and play something, or just listen"; return; }
    const auto& v = stage.view;
    if (v.slipU >= 0.0f) { s = v.slipU < 0.5f ? "Slipping down..." : "Coming up somewhere else..."; return; }
    if (typed.getParam (pPresence) < 1.0f) { s = "An empty place"; return; }
    static const char* kinds[] = { "footsteps", "a door", "something dragged", "chanting" };
    if (v.lastKind >= 0 && v.lastAge < 4.0f) s = juce::String ("Somewhere: ") + kinds[juce::jlimit (0, 3, v.lastKind)];
    else s = juce::String (v.happenings) + " happenings so far";
}
