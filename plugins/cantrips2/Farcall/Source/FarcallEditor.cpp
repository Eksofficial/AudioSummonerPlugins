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
        "The disc is the field seen from above. You stand in the middle; the rings are metres (Range is the outer ring). Drag the puck out and the sound goes far away: the highs close, the level falls, the room grows.\n\n"
        "Pick a place along the top to set the space, the barrier and the haunting in one click, then tune.\n\n"
        "The Place is what the sound stands in: Space, the Ground it bounces off, Scatter (wind and heat) and Jitter (early reflections). The Barrier is what stands between: its shape, its Material, the Amount (how thick the wall, how tight the corner, how deep the water), an Opening in it and the Body it keeps. The Haunting adds a crypt, a cathedral or an abyss with echoes, whispers, a presence and weather.\n\n"
        "The Motion sends the sound on its way when you press GO: Approach, Recede or Pass By, from where the puck is, with a true Doppler. Make-up puts back some of the level the distance takes off; MATCH holds the output at the loudness of what comes in, so only the tone and the space say how far it is.\n\n"
        "What does nothing right now is dimmed: the barrier's Amount with no barrier, the echoes with no haunting, Speed while Motion is Still.";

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

}

juce::AudioProcessorEditor* FarcallTraits::createEditor (sk::SkProcessorBase& p)
{
    farcallPalette();
    return sk::rite::makeEditor<FarcallEditor> (static_cast<FarcallProcessor&> (p));
}

//==============================================================================
FarcallStage::FarcallStage (FarcallProcessor& p) : Stage (p), typed (p) {}

void FarcallStage::setDistanceFrom (juce::Point<float> p)
{
    const auto c = mid();
    const float dx = p.x - c.x, dy = p.y - c.y, r = std::sqrt (dx * dx + dy * dy);
    angle = std::atan2 (dy, dx);
    dragSet (juce::jlimit (0.0f, 1.0f, (r - 16.0f) / 100.0f) * 100.0f);
}

void FarcallStage::stageDown (juce::Point<float> p, const juce::MouseEvent&)
{
    if (p.getDistanceFrom (mid()) < 132.0f) { dragging = true; dragBegin (pDistance); setDistanceFrom (p); }
}

void FarcallStage::stageDrag (juce::Point<float> p, const juce::MouseEvent&) { if (dragging) setDistanceFrom (p); }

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
    const auto& P = sk::rite::pal();
    const auto c = mid();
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
}

//==============================================================================
FarcallPlaces::FarcallPlaces (FarcallProcessor& p) : typed (p)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setTooltip ("A place sets the space, the barrier and the haunting in one click. Everything else stays as you set it.");
}

juce::Rectangle<float> FarcallPlaces::tile (int i) const
{
    const float n = (float) ::places().size(), w = ((float) getWidth() - 6.0f * (n - 1.0f)) / n;
    return juce::Rectangle<float> ((float) i * (w + 6.0f), 0.0f, w, (float) getHeight()).reduced (1.0f);
}

int FarcallPlaces::at (juce::Point<float> p) const
{
    for (int i = 0; i < (int) ::places().size(); ++i) if (tile (i).contains (p)) return i;
    return -1;
}

// the place the settings are (the last one that matches: the ones after say more), or -1
int FarcallPlaces::current() const
{
    int found = -1;
    for (int i = 0; i < (int) ::places().size(); ++i)
    {
        const auto& set = ::places()[(size_t) i].set;
        bool on = true;
        for (auto& kv : set) if (std::abs (typed.getParam (kv.first) - kv.second) > 0.5f) on = false;
        for (int k : kReset)   // what this place clears has to be clear
            if (std::none_of (set.begin(), set.end(), [k] (auto& kv) { return kv.first == k; }) && std::abs (typed.getParam (k) - typed.info (k).def) > 0.5f) on = false;
        if (on) found = i;
    }
    return found;
}

void FarcallPlaces::mouseDown (const juce::MouseEvent& e)
{
    const int pl = at (e.position);
    if (pl < 0) return;
    const auto& set = ::places()[(size_t) pl].set;
    for (int k : kReset)   // a place clears what the others set, so the choice is clean
        if (std::none_of (set.begin(), set.end(), [k] (auto& kv) { return kv.first == k; })) sk::rite::wide::setOnce (typed, k, typed.info (k).def);
    for (auto& kv : set) sk::rite::wide::setOnce (typed, kv.first, kv.second);
    follow();
}

void FarcallPlaces::paint (juce::Graphics& g)
{
    const auto& P = sk::rite::pal();
    const int cur = current();
    for (int i = 0; i < (int) ::places().size(); ++i)
    {
        const auto r = tile (i);
        const bool on = i == cur, over = i == hover;
        g.setColour (on ? P.accent.withAlpha (0.26f) : P.panel); g.fillRoundedRectangle (r, 5.0f);
        g.setColour (on || over ? P.accent : P.line); g.drawRoundedRectangle (r, 5.0f, on ? 1.8f : 1.0f);

        // a small picture: you (a dot), what stands between, and the sound
        const auto c = r.getCentre().translated (0.0f, -7.0f);
        const float x0 = c.x - 20.0f, x1 = c.x + 20.0f;
        const auto ink = on || over ? P.accent2 : P.dim;
        g.setColour (ink);
        g.fillEllipse (x0 - 2.5f, c.y - 2.5f, 5.0f, 5.0f); g.drawEllipse (x1 - 3.0f, c.y - 3.0f, 6.0f, 6.0f, 1.2f);
        const auto line = [&] (float ax, float ay, float bx, float by, float t) { g.drawLine (c.x + ax, c.y + ay, c.x + bx, c.y + by, t); };
        switch (i)
        {
            case 0: line (-12, 0, 12, 0, 1.0f); break;
            case 1: for (int k = -1; k <= 1; ++k) { const float x = (float) k * 9.0f; line (x, 7, x, 1, 1.2f); juce::Path t; t.addTriangle (c.x + x - 4.0f, c.y + 2.0f, c.x + x + 4.0f, c.y + 2.0f, c.x + x, c.y - 8.0f); g.fillPath (t); } break;
            case 2: line (-12, -8, -7, 7, 1.4f); line (12, -8, 7, 7, 1.4f); line (-7, 7, 7, 7, 1.4f); break;
            case 3: line (0, -8, 0, 8, 4.0f); break;
            case 4: line (-3, -8, -3, 4, 2.2f); line (-3, 4, 9, 4, 2.2f); break;
            case 5: for (int k = -1; k <= 1; ++k) { juce::Path w; for (int q = 0; q <= 12; ++q) { const float x = c.x - 12.0f + 2.0f * (float) q, y = c.y + (float) k * 5.0f + std::sin ((float) q * 1.05f) * 1.6f; if (q == 0) w.startNewSubPath (x, y); else w.lineTo (x, y); } g.strokePath (w, juce::PathStrokeType (1.2f)); } break;
            case 6: { juce::Path a; a.startNewSubPath (c.x - 9.0f, c.y + 8.0f); a.lineTo (c.x - 9.0f, c.y - 1.0f); a.quadraticTo (c.x - 7.0f, c.y - 7.0f, c.x, c.y - 9.0f); a.quadraticTo (c.x + 7.0f, c.y - 7.0f, c.x + 9.0f, c.y - 1.0f); a.lineTo (c.x + 9.0f, c.y + 8.0f); g.strokePath (a, juce::PathStrokeType (1.5f)); break; }
            default: { juce::Path a; a.startNewSubPath (c.x - 13.0f, c.y + 8.0f); a.quadraticTo (c.x - 11.0f, c.y - 9.0f, c.x, c.y - 8.0f); a.quadraticTo (c.x + 12.0f, c.y - 7.0f, c.x + 13.0f, c.y + 8.0f); g.strokePath (a, juce::PathStrokeType (1.5f)); for (float x : { -5.0f, 0.0f, 5.0f }) line (x, -7, x, -3, 1.2f); break; }
        }
        g.setColour (on || over ? P.ink : P.dim); g.setFont (sk::rite::cinzel (10.5f).withExtraKerningFactor (0.05f));
        g.drawFittedText (::places()[(size_t) i].name, r.withTrimmedTop (r.getHeight() - 18.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
    }
}

//==============================================================================
FarcallEditor::FarcallEditor (FarcallProcessor& p) : Window (p, sk::rite::wide::spec ("Farcall", kAbout, drawMark)), typed (p), places (p), stage (p)
{
    enableLightMode (farcallPalette);   // the Light mode row, first in the settings
    at (places, { 20, 72, 840, 48 });
    setStage (stage);
    at (stage, { 20, 128, 288, 284 });

    plateAt ({ 20, 420, 288, 144 }, "MOTION");
    choice (pMotion, { 30, 446, 268, 24 });
    const auto addTo = [this] (std::vector<juce::Component*>& v, int param, const char* label, juce::Rectangle<int> r) { v.push_back (level (param, label, r)); return v.back(); };
    addTo (moving, pSpeed, "Speed", { 30, 476, 184, 26 });
    addTo (moving, pClosest, "Closest", { 30, 504, 184, 26 });
    addTo (moving, pDoppler, "Doppler", { 30, 532, 184, 26 });
    moving.push_back (key ("GO", { 224, 478, 74, 78 }, [this] { typed.sendCommand (cmdGo); },
                           "Send the sound on its way: Approach, Recede or Pass By, from where the puck is, at the Speed you set, with the pitch bending as it moves. Automate Go to start it at a set point."));

    constexpr int X = 330, W2 = 254, X2 = X + W2 + 12;
    plateAt ({ 320, 128, 540, 92 }, "PLACE");
    choice (pSpace, { 450, 132, 400, 24 });
    level (pGround, "Ground", { X, 163, W2, 24 });
    level (pScatter, "Scatter", { X2, 163, W2, 24 });
    level (pJitter, "Jitter", { X, 189, W2, 24 });

    plateAt ({ 320, 228, 540, 124 }, "BARRIER");
    choice (pBarrier, { 450, 232, 400, 24 });
    at (materialName, { X, 262, 78, 24 });
    choice (pMaterial, { X + 78, 262, 442, 24 });
    amount = level (pAmount, "Amount", { X, 293, W2, 24 });
    level (pOpening, "Opening", { X2, 293, W2, 24 });
    body = level (pBody, "Body", { X, 319, W2, 24 });

    plateAt ({ 320, 360, 540, 92 }, "HAUNTING");
    choice (pHaunt, { 450, 364, 400, 24 })->names = { "OFF", "CRYPT", "CATHEDRAL", "CAVE", "TUNNEL", "CATACOMBS", "ABYSS" };
    addTo (haunting, pHEchoes, "Echoes", { X, 395, W2, 24 });
    addTo (haunting, pHWhispers, "Whispers", { X2, 395, W2, 24 });
    addTo (haunting, pHPresence, "Presence", { X, 421, W2, 24 });
    addTo (haunting, pHWeather, "Weather", { X2, 421, W2, 24 });

    plateAt ({ 320, 460, 540, 104 }, {});
    static const struct { int param; const char* label; } d[6] = { { pDistance, "Distance" }, { pRange, "Range" }, { pAir, "Air" }, { pRoom, "Room" }, { pMakeup, "Make-up" }, { pOutput, "Output" } };
    for (int i = 0; i < 6; ++i) { auto* c = dial (d[i].param, d[i].label, 361 + 71 * i, 472, 70); if (d[i].param == pMakeup) makeup = c; }
    flip ("MATCH", pMatch, { 754, 496, 98, 30 });

    setting (pCeiling, "Ceiling");
    outputSettings();
    finish();
}

void FarcallEditor::follow()
{
    using sk::rite::wide::setEnabledLook;
    places.follow();
    const bool barrier = pick (pBarrier) > 0;
    setEnabledLook (*amount, barrier || pick (pMaterial) > 0 || typed.getParam (pOpening) > 0.0f);
    setEnabledLook (*body, barrier);
    for (auto* c : haunting) setEnabledLook (*c, pick (pHaunt) > 0);
    setEnabledLook (*makeup, ! on (pMatch));   // (the match makes up for all of it)
    for (auto* c : moving) setEnabledLook (*c, pick (pMotion) > 0);
}

void FarcallEditor::status (juce::String& s)
{
    static const char* const bars[] = { "in the open", "behind a wall", "around a corner", "under water", "behind glass", "down a pipe" };
    static const char* const space[] = { "an open field", "a forest", "a canyon", "a hall", "a cave" };
    const float rangeM = typed.getParam (pRange) * typed.getParam (pDistance) * 0.01f;
    const int bar = juce::jlimit (0, 5, pick (pBarrier)), mat = juce::jlimit (0, 6, pick (pMaterial));
    juce::String between = bars[bar];
    if (mat > 0) between = (bar > 0 ? between + ", " : juce::String ("behind ")) + juce::String (kMaterials[mat]).toLowerCase();
    s = juce::String (juce::roundToInt (rangeM)) + " m away, " + between + ", in "
        + space[juce::jlimit (0, 4, juce::roundToInt (typed.getParam (pSpace)))] + ".";
}
