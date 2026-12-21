#include "FarcallEditor.h"
#include <algorithm>
#include <cmath>

using namespace fcl;
using sk::rite::kPi;

namespace
{
    void farcallPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = grimoire::col::bg;
        P.panel = juce::Colour (0xff10202a);
        P.line = juce::Colour (0xff25405a);
        P.ink = juce::Colour (0xffe3f2f7);
        P.dim = juce::Colour (0xff86a5b5);
        P.accent = juce::Colour (0xff6fc0d8);
        P.accent2 = juce::Colour (0xffd9f1f7);
        P.glow = juce::Colour (0xff6ad7ff);
        sk::rite::applyLight();   // light mode (SkLight.h), if the person has it on
    }

    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        const auto cc = r.getCentre();
        for (int i = 1; i <= 3; ++i) g.drawEllipse (cc.x - r.getWidth() * 0.16f * (float) i, cc.y - r.getWidth() * 0.16f * (float) i, r.getWidth() * 0.32f * (float) i, r.getWidth() * 0.32f * (float) i, 1.4f);
        g.fillEllipse (cc.x - 2.5f, cc.y - 2.5f, 5.0f, 5.0f);
    }

    const char* const kAbout =
        "Farcall puts your sound somewhere else: far away, behind a wall, around a corner, under water, in a crypt. Live on the track, no files.\n\n"
        "The disc is the field seen from above. You stand in the middle; the rings are metres (the Range dial is the outer ring). Drag the puck out and the sound goes far away: the highs close, the level falls, the room grows.\n\n"
        "Pick a PLACE under the disc to set the space, the barrier and the haunting in one click, then tune with the dials: Distance, Range, Air, Room, Amount (how thick the wall, how tight the corner, how deep the water), Make-up (how much of the lost level comes back), Motion and Speed.\n\n"
        "Motion sends the sound on its way (GO): Approach, Recede or Pass By, from where the puck is, with a true Doppler. The gear has everything else: Space, Barrier, Material, Opening, Body, the haunting (Echoes, Whispers, Presence, Weather), Ground, Scatter, Jitter, Closest, Doppler.";

    struct Place { const char* name; std::vector<std::pair<int, float>> set; };
    const std::vector<Place>& places()
    {
        static const std::vector<Place> p =
        {
            { "OPEN AIR",    { { pSpace, 0 }, { pBarrier, 0 } } },
            { "FOREST",      { { pSpace, 1 }, { pBarrier, 0 }, { pScatter, 60 }, { pGround, 40 } } },
            { "CANYON",      { { pSpace, 2 }, { pBarrier, 0 }, { pRoom, 55 } } },
            { "WALL",        { { pBarrier, 1 }, { pAmount, 70 } } },
            { "CORNER",      { { pBarrier, 2 }, { pAmount, 70 } } },
            { "UNDERWATER",  { { pBarrier, 3 }, { pAmount, 80 }, { pRoom, 40 } } },
            { "CRYPT",       { { pSpace, 3 }, { pBarrier, 0 }, { pHaunt, 1 }, { pRoom, 60 }, { pHEchoes, 45 } } },
            { "CAVE",        { { pSpace, 4 }, { pBarrier, 0 }, { pHaunt, 3 }, { pRoom, 55 } } },
        };
        return p;
    }
    // a place resets what the others set, so the choice is clean
    const int kReset[] = { pSpace, pBarrier, pHaunt, pMaterial, pOpening, pJitter, pScatter, pGround };

    void setP (sk::SkProcessorBase& proc, int idx, float v)
    {
        if (auto* prm = proc.state->getParameter (proc.info (idx).id))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->convertTo0to1 (v));
            prm->endChangeGesture();
        }
    }
}

juce::AudioProcessorEditor* FarcallTraits::createEditor (sk::SkProcessorBase& p)
{
    farcallPalette();
    return sk::rite::makeEditor<FarcallEditor> (static_cast<FarcallProcessor&> (p));
}

//==============================================================================
FarcallStage::FarcallStage (FarcallProcessor& p) : Stage (p), typed (p) {}

juce::Rectangle<float> FarcallStage::placeRect (int i) const
{
    constexpr float w = 116.0f, h = 17.0f, gx = 6.0f, gy = 3.0f, x0 = 20.0f, y0 = 383.0f;   // under the ring's nodes (the bottom node is left out)
    return { x0 + (float) (i % 4) * (w + gx), y0 + (float) (i / 4) * (h + gy), w, h };
}

int FarcallStage::placeAt (juce::Point<float> p) const
{
    for (int i = 0; i < (int) places().size(); ++i) if (placeRect (i).contains (p)) return i;
    return -1;
}

void FarcallStage::setDistanceFrom (juce::Point<float> p)
{
    const auto c = centre();
    const float dx = p.x - c.x, dy = p.y - c.y, r = std::sqrt (dx * dx + dy * dy);
    angle = std::atan2 (dy, dx);
    const float u = juce::jlimit (0.0f, 1.0f, (r - 16.0f) / 100.0f);
    setP (typed, pDistance, u * 100.0f);
}

void FarcallStage::stageDown (juce::Point<float> p, const juce::MouseEvent&)
{
    const int pl = placeAt (p);
    if (pl >= 0)
    {
        for (int k : kReset) setP (typed, k, typed.info (k).def);
        for (auto& kv : places()[(size_t) pl].set) setP (typed, kv.first, kv.second);
        return;
    }
    const auto c = centre();
    if (p.getDistanceFrom (c) < 132.0f) { dragging = true; setDistanceFrom (p); }
}

void FarcallStage::stageDrag (juce::Point<float> p, const juce::MouseEvent&) { if (dragging) setDistanceFrom (p); }
void FarcallStage::stageMove (juce::Point<float> p) { hover = placeAt (p); }

void FarcallStage::update (float dt)
{
    if (typed.copyView (view)) haveView = true;
    levelSm += (view.level - levelSm) * 0.3f;
    waveT += dt;
    const float period = 0.55f;
    if (waveT > period) { waveT = 0.0f; waves.push_back (0.0f); }
    for (auto& w : waves) w += dt * 0.9f;
    waves.erase (std::remove_if (waves.begin(), waves.end(), [] (float w) { return w > 1.0f; }), waves.end());
}

void FarcallStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = sk::rite::cardOrPal();
    const auto c = centre();
    const float R = 124.0f;
    const float rangeM = typed.getParam (pRange), distPct = typed.getParam (pDistance);
    const float metres = haveView && view.metres > 0.0f ? view.metres : rangeM * distPct * 0.01f;
    const float u = juce::jlimit (0.0f, 1.0f, rangeM > 0.0f ? metres / rangeM : 0.0f);
    const float pr = 16.0f + u * 100.0f;
    const juce::Point<float> puck { c.x + std::cos (angle) * pr, c.y + std::sin (angle) * pr };

    // the field and its rings (metres)
    glow (g, c, 150.0f, P.accent, 0.04f + 0.10f * levelSm);
    g.setColour (P.panel.withAlpha (0.9f)); g.fillEllipse (c.x - R, c.y - R, R * 2.0f, R * 2.0f);
    g.setColour (P.line); g.drawEllipse (c.x - R, c.y - R, R * 2.0f, R * 2.0f, 1.0f);
    g.setFont (cinzel (8.5f));
    for (int i = 1; i <= 4; ++i)
    {
        const float rr = 16.0f + 25.0f * (float) i;
        g.setColour (P.line.withAlpha (0.7f));
        g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 0.8f);
        g.setColour (P.dim.withAlpha (0.8f));
        g.drawText (juce::String (juce::roundToInt (rangeM * (float) i * 0.25f)) + " m", juce::Rectangle<float> (c.x - 22.0f, c.y - rr - 1.0f, 44.0f, 10.0f), juce::Justification::centred, false);
    }

    // what stands between, drawn on the line from you to the puck
    const auto dir = juce::Point<float> (std::cos (angle), std::sin (angle));
    const juce::Point<float> nrm (-dir.y, dir.x);
    const int barrier = juce::roundToInt (typed.getParam (pBarrier));
    const float amount = typed.getParam (pAmount) * 0.01f;
    const float bpos = 14.0f + std::max (8.0f, (pr - 14.0f) * 0.5f);
    const juce::Point<float> bc { c.x + dir.x * bpos, c.y + dir.y * bpos };
    if (barrier == 1)
    {
        g.setColour (P.ink.withAlpha (0.35f + 0.5f * amount)); g.drawLine (bc.x - nrm.x * 34.0f, bc.y - nrm.y * 34.0f, bc.x + nrm.x * 34.0f, bc.y + nrm.y * 34.0f, 2.0f + 6.0f * amount);
    }
    else if (barrier == 2)
    {
        juce::Path pth; pth.startNewSubPath (bc.x - nrm.x * 30.0f, bc.y - nrm.y * 30.0f); pth.lineTo (bc); pth.lineTo (bc.x + nrm.x * 18.0f - dir.x * 28.0f, bc.y + nrm.y * 18.0f - dir.y * 28.0f);
        g.setColour (P.ink.withAlpha (0.35f + 0.5f * amount)); g.strokePath (pth, juce::PathStrokeType (2.0f + 5.0f * amount));
    }
    else if (barrier == 3)
    {
        for (int i = 0; i < 5; ++i)
        {
            juce::Path w; const float y0 = -34.0f + 17.0f * (float) i;
            for (int k = 0; k <= 16; ++k) { const float s = -34.0f + 68.0f * (float) k / 16.0f; const float o = std::sin (s * 0.22f + waveT * 6.0f + (float) i) * 2.5f; const juce::Point<float> q (bc.x + dir.x * (y0 * 0.5f + o) + nrm.x * s, bc.y + dir.y * (y0 * 0.5f + o) + nrm.y * s); if (k == 0) w.startNewSubPath (q); else w.lineTo (q); }
            g.setColour (P.glow.withAlpha (0.15f + 0.3f * amount)); g.strokePath (w, juce::PathStrokeType (1.3f));
        }
    }
    else if (barrier == 4)
    {
        g.setColour (P.accent2.withAlpha (0.55f)); g.drawLine (bc.x - nrm.x * 34.0f, bc.y - nrm.y * 34.0f, bc.x + nrm.x * 34.0f, bc.y + nrm.y * 34.0f, 1.2f);
        g.setColour (P.accent2.withAlpha (0.2f)); g.drawLine (bc.x - nrm.x * 34.0f + dir.x * 4.0f, bc.y - nrm.y * 34.0f + dir.y * 4.0f, bc.x + nrm.x * 34.0f + dir.x * 4.0f, bc.y + nrm.y * 34.0f + dir.y * 4.0f, 1.2f);
    }
    else if (barrier == 5)
    {
        g.setColour (P.ink.withAlpha (0.45f));
        for (int s : { -1, 1 }) g.drawLine (c.x + nrm.x * 7.0f * (float) s, c.y + nrm.y * 7.0f * (float) s, puck.x + nrm.x * 7.0f * (float) s, puck.y + nrm.y * 7.0f * (float) s, 1.6f);
    }

    // rings travelling from the puck to you (louder when more of it gets through)
    for (float w : waves)
    {
        const juce::Point<float> p = puck + (c - puck) * w;
        g.setColour (P.glow.withAlpha ((1.0f - w) * (0.15f + 0.45f * levelSm)));
        g.drawEllipse (p.x - 5.0f - 14.0f * w, p.y - 5.0f - 14.0f * w, 10.0f + 28.0f * w, 10.0f + 28.0f * w, 1.0f);
    }

    // motion: an arrow along the line (in, out) or a chord across (pass by); it moves while it plays
    const int motion = juce::roundToInt (typed.getParam (pMotion));
    if (motion > 0)
    {
        g.setColour (P.accent.withAlpha (0.55f));
        if (motion == 3) g.drawArrow ({ puck.x - nrm.x * 40.0f, puck.y - nrm.y * 40.0f, puck.x + nrm.x * 40.0f, puck.y + nrm.y * 40.0f }, 1.2f, 7.0f, 7.0f);
        else
        {
            const float s = motion == 1 ? -1.0f : 1.0f;   // approach points in, recede out
            g.drawArrow ({ puck.x, puck.y, puck.x + dir.x * 34.0f * s, puck.y + dir.y * 34.0f * s }, 1.2f, 7.0f, 7.0f);
        }
    }

    // you, and the puck
    g.setColour (P.accent2); g.fillEllipse (c.x - 5.0f, c.y - 5.0f, 10.0f, 10.0f);
    g.setColour (P.accent2.withAlpha (0.4f)); g.drawEllipse (c.x - 9.0f, c.y - 9.0f, 18.0f, 18.0f, 1.0f);
    glow (g, puck, 22.0f, P.glow, 0.35f + 0.3f * levelSm);
    g.setColour (dragging ? P.accent2 : P.accent); g.fillEllipse (puck.x - 8.0f, puck.y - 8.0f, 16.0f, 16.0f);
    g.setColour (P.bg); g.fillEllipse (puck.x - 3.0f, puck.y - 3.0f, 6.0f, 6.0f);
    g.setColour (P.ink); g.setFont (cinzel (9.5f));
    g.drawText (juce::String (metres < 10.0f ? juce::String (metres, 1) : juce::String (juce::roundToInt (metres))) + " m", juce::Rectangle<float> (puck.x - 30.0f, puck.y + 10.0f, 60.0f, 12.0f), juce::Justification::centred, false);

    // the places
    g.setFont (cinzel (8.5f).withExtraKerningFactor (0.1f));
    for (int i = 0; i < (int) places().size(); ++i)
    {
        const auto r = placeRect (i);
        bool on = true;
        for (auto& kv : places()[(size_t) i].set) if (std::abs (typed.getParam (kv.first) - kv.second) > 0.5f) { on = false; break; }
        if (on) for (int k : { (int) pMaterial, (int) pOpening }) if (typed.getParam (k) > 0.5f) on = false;
        g.setColour (on ? P.accent.withAlpha (0.28f) : (hover == i ? P.line.withAlpha (0.8f) : P.panel));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (on ? P.accent : P.line); g.drawRoundedRectangle (r, 6.0f, 1.0f);
        g.setColour (on ? P.accent2 : P.dim);
        g.drawText (places()[(size_t) i].name, r, juce::Justification::centred, false);
    }
}

//==============================================================================
FarcallEditor::FarcallEditor (FarcallProcessor& p)
    : Editor (p, { "Farcall", kAbout, drawMark }), typed (p), stage (p)
{
    setStage (stage);
    sk::rite::dialsOnCard() = true;
    enableLightMode (farcallPalette);   // the Light mode row, first in the settings

    node (pDistance, "Distance",  0.0f);
    node (pRange,    "Range",    45.0f);
    node (pAir,      "Air",      90.0f);
    node (pRoom,     "Room",    135.0f);
    node (pAmount,   "Amount",  225.0f);
    node (pSpeed,    "Speed",   270.0f);
    node (pMotion,   "Motion",  315.0f);

    goButton = button ("GO", [this] { typed.sendCommand (cmdGo); });
    goButton->setTooltip ("Send the sound on its way: Approach, Recede or Pass By (the Motion dial), from where the puck is, at the Speed you set, with the pitch bending as it moves.");

    setting (pMakeup, "Make-up");
    setting (pSpace, "Space");
    setting (pBarrier, "Barrier");
    setting (pMaterial, "Material");
    setting (pOpening, "Opening");
    setting (pBody, "Barrier body");
    setting (pHaunt, "Haunting");
    setting (pHEchoes, "Echoes");
    setting (pHWhispers, "Whispers");
    setting (pHPresence, "Presence");
    setting (pHWeather, "Weather");
    setting (pGround, "Ground");
    setting (pScatter, "Scatter");
    setting (pJitter, "Jitter");
    setting (pClosest, "Closest");
    setting (pDoppler, "Doppler");
    setting (pMatch, "Match levels");
    setting (pOutput, "Output");
    settingsPage();
    setting (pCeiling, "Ceiling");
    outputSettings();
}

void FarcallEditor::tick() {}

void FarcallEditor::status (juce::String& s)
{
    static const char* const bar[] = { "in the open", "behind a wall", "around a corner", "under water", "behind glass", "down a pipe" };
    static const char* const space[] = { "an open field", "a forest", "a canyon", "a hall", "a cave" };
    const float rangeM = typed.getParam (pRange) * typed.getParam (pDistance) * 0.01f;
    s = juce::String (juce::roundToInt (rangeM)) + " m away, " + bar[juce::jlimit (0, 5, juce::roundToInt (typed.getParam (pBarrier)))] + ", in "
        + space[juce::jlimit (0, 4, juce::roundToInt (typed.getParam (pSpace)))] + ".  Drag the puck, or pick a place.";
}
