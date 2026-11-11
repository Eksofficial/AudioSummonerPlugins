#include "ChangelingEditor.h"
#include <algorithm>
#include <cmath>

using namespace chn;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    void changelingPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = grimoire::col::bg;   // the shared ground (docs/design-system); the rest of this palette stays unique
        P.panel = juce::Colour (0xff10201f);
        P.line = juce::Colour (0xff27403f);
        P.ink = juce::Colour (0xffe6f2ea);
        P.dim = juce::Colour (0xff86aaa2);
        P.accent = juce::Colour (0xff3fd0b5);
        P.accent2 = juce::Colour (0xffe9f3e6);
        P.glow = juce::Colour (0xff58f0d0);
    }

    // the little mark beside the title: two faces overlapping
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        g.drawEllipse (r.withWidth (r.getWidth() * 0.7f), 1.4f);
        g.drawEllipse (r.withWidth (r.getWidth() * 0.7f).translated (r.getWidth() * 0.3f, 0.0f), 1.4f);
    }

    const char* const kAbout =
        "Changeling stops repeated sounds from sounding like a machine gun. Put it on a track of footsteps, gunshots, UI clicks or impacts and every hit comes out a little different.\n\n"
        "It listens for hits. Each hit draws a roll: a new pitch, tone, level, tail length, stereo position, a hair of timing and a softer or harder attack, each within the range you set on the ring, all scaled by Amount (drag the disc). "
        "Each hit leaves a sigil on the disc where it landed: round for pitch, out for level, colour for tone.\n\n"
        "No-repeat makes every roll differ from the last two. Roll: a fresh roll each hit. Cycle: round-robin through a few pre-rolled variants. Drift: no jumps, a slow wander, for sustained sounds. "
        "Hit N always uses Seed + N, so a render repeats; the count restarts when playback starts or with RESET ROLLS. "
        "Look-ahead gives the roll time to land before the hit does and is reported as latency; Off has none. Amount 0 passes the sound through, only delayed.";
}

juce::AudioProcessorEditor* ChangelingTraits::createEditor (sk::SkProcessorBase& p)
{
    changelingPalette();
    return sk::rite::makeEditor<ChangelingEditor> (static_cast<ChangelingProcessor&> (p));
}

//==============================================================================
ChangelingStage::ChangelingStage (ChangelingProcessor& p) : Stage (p), typed (p) {}

void ChangelingStage::update (float dt)
{
    if (typed.copyView (view)) haveView = true;
    levelSm += (view.level - levelSm) * 0.35f;
    hitSm = juce::jmax (hitSm * 0.9f, view.hit);
    amtSm += (param (pAmount) * 0.01f - amtSm) * 0.2f;

    const float range = juce::jmax (1.0f, param (pPitch) * amtSm), lr = juce::jmax (0.5f, param (pLevel) * amtSm);
    auto place = [&] (float cents, float levelDb, float& x, float& y)
    {
        const float a = juce::jlimit (-1.0f, 1.0f, cents / range) * kPi * 0.75f;
        const float r = 74.0f + 46.0f * juce::jlimit (-1.0f, 1.0f, levelDb / lr);
        const auto p = sk::rite::onCircle (centre(), r, a);
        x = p.x; y = p.y;
    };

    if (! seqInit) { lastSeq = view.seq; seqInit = haveView; }
    else if (view.seq != lastSeq)
    {
        const int fresh = (int) juce::jmin<unsigned> (view.seq - lastSeq, (unsigned) view.count);
        for (int i = fresh - 1; i >= 0; --i)
        {
            const auto& h = view.dots[(size_t) i];
            Dot d {};
            place (h.cents, h.levelDb, d.x, d.y);
            d.size = 3.0f + 5.0f * juce::jlimit (0.0f, 1.0f, h.loud);
            d.warm = juce::jlimit (-1.0f, 1.0f, h.toneDb / juce::jmax (0.5f, param (pTone) * amtSm));
            d.age = 0.0f;
            dots.push_back (d);
        }
        lastSeq = view.seq;
        if (dots.size() > 40) dots.erase (dots.begin(), dots.begin() + (long) (dots.size() - 40));
    }
    for (auto& d : dots) d.age += dt;
    dots.erase (std::remove_if (dots.begin(), dots.end(), [] (const Dot& d) { return d.age > 9.0f; }), dots.end());

    // where the sound is being held right now
    float tx, ty;
    place (view.cents, view.levelDb, tx, ty);
    trailX += (tx - trailX) * 0.2f; trailY += (ty - trailY) * 0.2f;
}

void ChangelingStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = pal();
    const auto c = centre();
    const float t = (float) time;

    // the roll disc
    glow (g, c, 150.0f, P.glow, 0.05f + 0.22f * levelSm + 0.2f * hitSm);
    g.setColour (P.panel.withAlpha (0.8f));
    g.fillEllipse (c.x - 126.0f, c.y - 126.0f, 252.0f, 252.0f);
    for (float r : { 28.0f, 74.0f, 120.0f })
    {
        g.setColour (P.line.withAlpha (r == 74.0f ? 0.9f : 0.55f));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.0f);
    }
    for (int k = -3; k <= 3; ++k)
    {
        const float a = (float) k * kPi * 0.25f;
        g.setColour (P.line.withAlpha (k == 0 ? 0.9f : 0.4f));
        g.drawLine (juce::Line<float> (onCircle (c, 28.0f, a), onCircle (c, 126.0f, a)), 1.0f);
    }
    g.setColour (P.dim.withAlpha (0.8f));
    g.setFont (cinzel (9.0f).withExtraKerningFactor (0.2f));
    g.drawText ("LOWER", juce::Rectangle<float> (c.x - 126.0f, c.y + 100.0f, 70.0f, 12.0f), juce::Justification::centredLeft, false);
    g.drawText ("HIGHER", juce::Rectangle<float> (c.x + 56.0f, c.y + 100.0f, 70.0f, 12.0f), juce::Justification::centredRight, false);

    // the sigils, one per hit
    for (const auto& d : dots)
    {
        const float a = juce::jlimit (0.0f, 1.0f, 1.0f - d.age / 9.0f);
        const auto col = d.warm >= 0.0f ? P.accent.interpolatedWith (juce::Colour (0xfff2c07a), d.warm) : P.accent.interpolatedWith (juce::Colour (0xff6a8cff), -d.warm);
        const float grow = 1.0f + 1.4f * juce::jmax (0.0f, 1.0f - d.age * 4.0f);
        glow (g, { d.x, d.y }, d.size * 3.0f * grow, col, 0.35f * a);
        g.setColour (col.withAlpha (0.25f + 0.7f * a));
        g.drawEllipse (d.x - d.size, d.y - d.size, d.size * 2.0f, d.size * 2.0f, 1.3f);
        g.fillEllipse (d.x - 1.8f, d.y - 1.8f, 3.6f, 3.6f);
        g.drawLine (d.x - d.size * 1.5f, d.y, d.x + d.size * 1.5f, d.y, 0.8f);
    }

    // what is held on the sound right now
    if (view.mode == mDrift || hitSm > 0.02f || std::abs (view.cents) > 1.0f)
    {
        g.setColour (P.accent2.withAlpha (0.7f));
        g.fillEllipse (trailX - 3.0f, trailY - 3.0f, 6.0f, 6.0f);
        glow (g, { trailX, trailY }, 12.0f, P.glow, 0.6f);
    }

    // centre readout
    g.setColour (P.ink);
    g.setFont (cinzel (20.0f).withExtraKerningFactor (0.08f));
    g.drawText (juce::String (juce::roundToInt (param (pAmount))) + " %", juce::Rectangle<float> (c.x - 50.0f, c.y - 24.0f, 100.0f, 24.0f), juce::Justification::centred, false);
    g.setColour (P.accent);
    g.setFont (cinzel (10.5f).withExtraKerningFactor (0.3f));
    g.drawText ("AMOUNT", juce::Rectangle<float> (c.x - 50.0f, c.y, 100.0f, 14.0f), juce::Justification::centred, false);

    // a ring that ticks round once a second, a heartbeat that jumps at a hit
    g.setColour (P.accent.withAlpha (0.25f + 0.5f * hitSm));
    arc (g, c, 134.0f, -kPi * 0.75f, kPi * 0.75f, P.line.withAlpha (0.6f), 1.0f);
    const float a = std::fmod (t * 0.5f, 1.0f) * kTwoPi;
    glow (g, onCircle (c, kRing + 22.0f, a), 8.0f, P.glow, 0.3f + 0.5f * hitSm);
}

void ChangelingStage::stageDown (juce::Point<float> p, const juce::MouseEvent&)
{
    const auto c = centre();
    if (std::hypot (p.x - c.x, p.y - c.y) < 135.0f)
    {
        dragging = true;
        startY = p.y;
        dragBegin (pAmount);
    }
}

void ChangelingStage::stageDrag (juce::Point<float> p, const juce::MouseEvent&)
{
    if (dragging) dragSet (dragStartValue - (p.y - startY) / 2.6f);
}

void ChangelingStage::stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w)
{
    setParam (pAmount, param (pAmount) + w.deltaY * 25.0f);
}

//==============================================================================
ChangelingEditor::ChangelingEditor (ChangelingProcessor& p)
    : Editor (p, { "Changeling", kAbout, drawMark }), typed (p), stage (p)
{
    setStage (stage);

    // the ranges stand on the ring, 45 degrees apart
    node (pPitch,  "Pitch",  0.0f);
    node (pTone,   "Tone",   45.0f);
    node (pLevel,  "Level",  90.0f);
    node (pDecay,  "Decay",  135.0f);
    node (pStereo, "Stereo", 180.0f);
    node (pTiming, "Timing", 225.0f);
    node (pAttack, "Attack", 270.0f);
    nodeSens = node (pSens, "Sensitivity", 315.0f);

    modeButton = button ("MODE: ROLL", [this]
    {
        auto* prm = proc.state->getParameter (proc.info (pMode).id);
        if (prm == nullptr) return;
        const int next = (juce::roundToInt (proc.getParam (pMode)) + 1) % 3;
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) next));
        prm->endChangeGesture();
    });
    modeButton->setTooltip ("Roll: a new roll per hit. Cycle: round-robin through pre-rolled variants. Drift: a slow wander for sustained sounds.");
    button ("RESET ROLLS", [this] { typed.sendCommand (cmdReset); })->setTooltip ("Start the hit count again from Seed + 0, as it does when playback starts.");

    setting (pMode, "Mode");
    setting (pAmount, "Amount");
    setting (pNoRepeat, "No-repeat");
    setting (pCycle, "Cycle length");
    setting (pDrift, "Drift speed");
    setting (pHold, "Holdoff");
    setting (pFloor, "Floor");
    setting (pLook, "Look-ahead");
    setting (pMix, "Mix");
    setting (pOutput, "Output");
    setting (pSeed, "Seed");
    setting (pDelta, "Delta Solo");
}

void ChangelingEditor::tick()
{
    const int m = juce::roundToInt (proc.getParam (pMode));
    if (m != lastMode && modeButton != nullptr)
    {
        lastMode = m;
        modeButton->setButtonText (juce::String ("MODE: ") + kModeNames[juce::jlimit (0, 2, m)]);
        modeButton->repaint();
    }
    if (stage.haveView && nodeSens != nullptr)
    {
        nodeSens->lit = juce::jlimit (0.0f, 1.0f, stage.view.hit);
        nodeSens->repaint();
    }
}

void ChangelingEditor::status (juce::String& s)
{
    const auto& v = stage.view;
    s = juce::String (v.seq) + " hits   .   latency " + juce::String ((double) v.latencyMs10 * 0.1, 1) + " ms   .   hit N uses seed + N";
}
