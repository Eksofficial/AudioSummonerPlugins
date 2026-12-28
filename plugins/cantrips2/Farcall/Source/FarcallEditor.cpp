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
        "Farcall moves one sound. For a whole scene with rooms, doors, several sounds and a listener who walks, use Atlas.\n\n"
        "The disc is the field seen from above. You stand in the middle and face up; the rings are metres (Range is the outer ring). Drag the puck to where the sound should be: farther out the highs close, the level falls and the room grows, and the side you drag it to is the side you hear it on.\n\n"
        "Shift-drag only turns it, Ctrl or Cmd-drag only moves it nearer or farther. A double-click puts it straight ahead. Click Angle to type a number; the arrow keys nudge it (left and right turn, up and down move; Shift for bigger steps). In stereo a sound behind you can only sound a little duller; surround and Headphones (in the gear) put it all round you.\n\n"
        "Pick a place along the top to set the space, the barrier and the haunting in one click, then tune.\n\n"
        "The Place is what the sound stands in: Space, the Ground it bounces off, Scatter (wind and heat) and Jitter (early reflections). The Barrier is what stands between: its shape, its Material, the Amount (how thick the wall, how tight the corner, how deep the water), an Opening in it and the Body it keeps. The Haunting adds a crypt, a cathedral or an abyss with echoes, whispers and a presence.\n\n"
        "The Motion sends the sound on its way when you press GO: Approach, Recede or Pass By, with a true Doppler; the disc draws the path and where it starts. A Pass By passes on the side the puck is on. Make-up puts back some of the level the distance takes off; MATCH holds the output at the loudness of what comes in, so only the tone and the space say how far it is.\n\n"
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

FarcallStage::Spot FarcallStage::dialled() const
{
    return { typed.getParam (pRange) * typed.getParam (pDistance) * 0.01f, juce::degreesToRadians (typed.getParam (pAngle)) };
}

FarcallStage::Spot FarcallStage::shown() const
{
    if (travelled && ! dragging && noted == std::pair (typed.getParam (pDistance), typed.getParam (pAngle))) return { view.metres, view.angle };
    return dialled();
}

void FarcallStage::follow (juce::Point<float> p, const juce::ModifierKeys& m)
{
    const auto d = p + grab - mid();
    const float r = std::sqrt (d.x * d.x + d.y * d.y);
    if (! m.isShiftDown()) dragSet (juce::jlimit (0.0f, 1.0f, (r - 16.0f) / 100.0f) * 100.0f);
    if (r < 16.0f || m.isCommandDown() || m.isCtrlDown()) return;   // (on top of you there is no side)
    float deg = juce::radiansToDegrees (std::atan2 (d.x, -d.y));
    if (! m.isShiftDown()) { const float q = 90.0f * std::round (deg / 90.0f); if (std::abs (deg - q) < 3.0f) deg = q; }   // it holds a little at front, sides and back
    if (deg <= -179.5f) deg = 180.0f;
    if (auto* a = typed.state->getParameter (typed.info (pAngle).id)) a->setValueNotifyingHost (a->convertTo0to1 (std::round (deg)));
}

void FarcallStage::stageDown (juce::Point<float> p, const juce::MouseEvent& e)
{
    if (p.getDistanceFrom (mid()) >= 132.0f) return;
    if (e.getNumberOfClicks() < 2) before = typed.getParam (pDistance);
    const auto puck = at (shown(), typed.getParam (pRange));
    const bool held = p.getDistanceFrom (puck) < 12.0f;
    grab = held ? puck - p : juce::Point<float>();
    dragging = true;
    dragBegin (pDistance);
    if (auto* a = typed.state->getParameter (typed.info (pAngle).id)) a->beginChangeGesture();
    if (! held) follow (p, e.mods);
}

void FarcallStage::stageDrag (juce::Point<float> p, const juce::MouseEvent& e)
{
    if (dragging && e.getDistanceFromDragStart() > 2) follow (p, e.mods);
}

void FarcallStage::stageUp (juce::Point<float>, const juce::MouseEvent&)
{
    if (! dragging) return;
    dragging = false;
    dragEnd();
    if (auto* a = typed.state->getParameter (typed.info (pAngle).id)) a->endChangeGesture();
}

void FarcallStage::stageDouble (juce::Point<float> p)   // straight ahead, as far as it was
{
    if (p.getDistanceFrom (mid()) >= 132.0f) return;
    sk::rite::wide::setOnce (typed, pDistance, before);
    sk::rite::wide::setOnce (typed, pAngle, 0.0f);
}

void FarcallStage::update (float dt)
{
    // while a move runs, and after it until you touch the puck, the puck shows where the sound is
    // (by what the settings were: a host that has stopped the audio leaves the last word of the engine standing)
    const bool was = travelled, ran = view.moving;
    travelled = typed.copyView (view) && (view.moving || view.motionU >= 1.0f);
    if (travelled && (! was || (view.moving && (! ran || ! dragging)))) noted = { typed.getParam (pDistance), typed.getParam (pAngle) };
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
    const float rangeM = typed.getParam (pRange);
    const auto spot = shown();
    const float metres = spot.metres, pr = radius (metres, rangeM);
    const auto puck = at (spot, rangeM);

    // the field and its rings (metres)
    glow (g, c, 150.0f, P.accent, 0.04f + 0.10f * levelSm);
    g.setColour (P.panel.withAlpha (0.9f)); g.fillEllipse (c.x - R, c.y - R, R * 2.0f, R * 2.0f);
    {   // the half behind you lies in the dark
        juce::Path back; back.addPieSegment (c.x - R, c.y - R, R * 2.0f, R * 2.0f, kPi * 0.5f, kPi * 1.5f, 0.0f);
        g.setColour (P.ink.interpolatedWith (juce::Colours::black, sk::lightmode::on() ? 0.0f : 1.0f).withAlpha (sk::lightmode::on() ? 0.07f : 0.30f)); g.fillPath (back);
    }
    g.setColour (P.line); g.drawEllipse (c.x - R, c.y - R, R * 2.0f, R * 2.0f, 1.0f);
    for (int i = 0; i < 24; ++i)
    {
        const float a = kPi * (float) i / 12.0f, sn = std::sin (a), cs = std::cos (a), len = i % 3 == 0 ? 6.0f : 3.0f;
        g.setColour (P.accent.withAlpha (i % 3 == 0 ? 0.6f : 0.25f));
        g.drawLine (c.x + sn * (R - len), c.y - cs * (R - len), c.x + sn * R, c.y - cs * R, 1.0f);
    }
    g.setColour (P.dim); g.setFont (cinzel (9.0f));
    const auto word = [&] (const char* t, float x, float y) { g.drawText (t, juce::Rectangle<float> (x - 30.0f, y - 6.0f, 60.0f, 12.0f), juce::Justification::centred, false); };
    word ("FRONT", c.x, c.y - R - 7.5f); word ("BEHIND", c.x, c.y + R + 8.0f); word ("L", c.x - R - 9.0f, c.y); word ("R", c.x + R + 9.0f, c.y);
    g.setFont (cinzel (8.5f));
    for (int i = 1; i <= 4; ++i)
    {
        const float rr = 16.0f + 25.0f * (float) i;
        g.setColour (P.line.withAlpha (0.7f));
        g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 0.8f);
        g.setColour (P.dim.withAlpha (0.8f));
        g.drawText (juce::String (juce::roundToInt (rangeM * (float) i * 0.25f)) + " m", juce::Rectangle<float> (c.x - rr * 0.788f - 22.0f, c.y + rr * 0.616f - 5.0f, 44.0f, 10.0f), juce::Justification::centred, false);
    }

    // what stands between, drawn on the line from you to the puck
    const auto dir = juce::Point<float> (std::sin (spot.angle), -std::cos (spot.angle));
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

    drawPath (g);

    // you, and the puck
    {   // (an arrowhead: you face up)
        juce::Path you; you.startNewSubPath (c.x, c.y - 11.0f); you.lineTo (c.x + 7.0f, c.y + 7.0f); you.lineTo (c.x, c.y + 3.0f); you.lineTo (c.x - 7.0f, c.y + 7.0f); you.closeSubPath();
        g.setColour (P.accent2); g.fillPath (you);
    }
    glow (g, puck, 22.0f, P.glow, 0.35f + 0.3f * levelSm);
    g.setColour (dragging ? P.accent2 : P.accent); g.fillEllipse (puck.x - 8.0f, puck.y - 8.0f, 16.0f, 16.0f);
    g.setColour (P.bg); g.fillEllipse (puck.x - 3.0f, puck.y - 3.0f, 6.0f, 6.0f);
    g.setColour (P.ink); g.setFont (cinzel (9.5f));
const auto far = juce::String (metres < 10.0f ? juce::String (metres, 1) : juce::String (juce::roundToInt (metres))) + " m";
    if (std::abs (puck.x - c.x) < 24.0f) g.drawText (far, juce::Rectangle<float> (puck.x + 13.0f, puck.y - 6.0f, 60.0f, 12.0f), juce::Justification::centredLeft, false);   // (clear of the line to you)
    else g.drawText (far, juce::Rectangle<float> (puck.x - 30.0f, puck.y + 10.0f, 60.0f, 12.0f), juce::Justification::centred, false);
}

// The way GO sends it, drawn as it will be heard, with a ring where it starts (the same path as Dsp::control).
void FarcallStage::drawPath (juce::Graphics& g) const
{
    const auto& P = sk::rite::pal();
    const int motion = juce::roundToInt (typed.getParam (pMotion));
    if (motion <= 0) return;
    const float range = typed.getParam (pRange), close = typed.getParam (pClosest);
    const auto from = dialled();
    const float far = std::max (close + 1.0f, from.metres), half = std::sqrt (std::max (0.0f, far * far - close * close));
    const auto where = [&] (float u) -> juce::Point<float>
    {
        if (motion == 1) return at ({ far + (close - far) * u, from.angle }, range);
        if (motion == 2) return at ({ close + (far - close) * u, from.angle }, range);
        const float turn = std::atan2 (half, close) * (2.0f * u - 1.0f);   // (even steps of the angle: smooth where it passes you)
        return at ({ close / std::max (1.0e-4f, std::cos (turn)), from.angle + turn }, range);
    };
    constexpr int N = 96;
    juce::Path way; way.startNewSubPath (where (0.0f));
    for (int i = 1; i <= N; ++i) way.lineTo (where ((float) i / (float) N));
    g.setColour (P.accent.withAlpha (0.6f)); g.strokePath (way, juce::PathStrokeType (1.3f));
    const auto end = where (1.0f), prev = where (motion == 3 ? 0.995f : 0.94f);
    if (end.getDistanceFrom (prev) > 0.5f)
    {
        const auto d = (end - prev) / end.getDistanceFrom (prev);
        juce::Path head; head.addTriangle (end + d * 5.0f, end - d * 4.0f + juce::Point<float> (-d.y, d.x) * 4.5f, end - d * 4.0f - juce::Point<float> (-d.y, d.x) * 4.5f);
        g.fillPath (head);
    }
    if (motion == 1) return;   // (it starts at the puck)
    const auto a = where (0.0f);
    g.setColour (P.accent); g.drawEllipse (a.x - 4.5f, a.y - 4.5f, 9.0f, 9.0f, 1.3f);
    g.setFont (sk::rite::cinzel (9.0f)); g.setColour (P.ink.withAlpha (0.8f));
    g.drawText ("GO", juce::Rectangle<float> (a.x - 15.0f, a.y - 17.0f, 30.0f, 11.0f), juce::Justification::centred, false);
}

//==============================================================================
FarcallAngle::FarcallAngle (FarcallProcessor& p, std::function<void()> onTouch) : typed (p), touch (std::move (onTouch))
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    sk::help::setTipTitle (*this, "Angle");
    setTooltip (juce::String (fcl::help (pAngle)) + " Click to type a number, the wheel turns it.");
}

juce::String FarcallAngle::text (int d)
{
    const auto deg = juce::String (std::abs (d)) + juce::String::charToString ((juce::juce_wchar) 0xb0);
    return d == 0 || std::abs (d) == 180 ? deg : deg + (d > 0 ? " R" : " L");
}

void FarcallAngle::turn (FarcallProcessor& p, float d)
{
    float v = p.getParam (pAngle) + d;
    while (v > 180.0f) v -= 360.0f;
    while (v <= -180.0f) v += 360.0f;
    sk::rite::wide::setOnce (p, pAngle, v);
}

void FarcallAngle::paint (juce::Graphics& g)
{
    const auto& P = sk::rite::pal();
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (P.bg.withAlpha (0.75f)); g.fillRoundedRectangle (r, 4.0f);
    g.setColour (isMouseOver() ? P.accent : P.line); g.drawRoundedRectangle (r, 4.0f, 1.0f);
    g.setFont (sk::rite::cinzel (9.5f)); g.setColour (P.dim);
    g.drawText ("Angle", getLocalBounds().withTrimmedLeft (6), juce::Justification::centredLeft, false);
    g.setFont (sk::rite::mono (10.5f, 0.0f)); g.setColour (P.ink);
    g.drawText (text (value()), getLocalBounds().withTrimmedRight (5), juce::Justification::centredRight, false);
}

void FarcallAngle::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    rolled += (w.isReversed ? -1.0f : 1.0f) * (std::abs (w.deltaY) > std::abs (w.deltaX) ? w.deltaY : w.deltaX) * 20.0f;
    const float n = rolled > 0.0f ? std::floor (rolled) : std::ceil (rolled);
    if (n == 0.0f) return;
    rolled -= n;
    touch();
    turn (typed, n);
}

void FarcallAngle::mouseUp (const juce::MouseEvent& e)
{
    if (e.mouseWasDraggedSinceMouseDown() || ! getLocalBounds().contains (e.getPosition())) return;
    auto* w = new juce::AlertWindow ("Angle", "Type a number from -180 (behind) through 0 (straight ahead) to 180. Minus is left.", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("n", juce::String (value()));
    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<FarcallAngle> (this), w] (int res)
    {
        if (safe == nullptr || res != 1) return;
        const auto t = w->getTextEditorContents ("n").trim();
        if (t.isEmpty() || ! t.containsOnly ("-+.0123456789")) return;
        const float v = t.getFloatValue();
        if (std::abs (v) > 180.0f) return;
        safe->touch();
        sk::rite::wide::setOnce (safe->typed, pAngle, v);
    }), true);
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
FarcallEditor::FarcallEditor (FarcallProcessor& p) : Window (p, sk::rite::wide::spec ("Farcall", kAbout, drawMark)), typed (p), places (p), stage (p), angle (p, [this] { touched(); })
{
    enableLightMode (farcallPalette);   // the Light mode row, first in the settings
    at (places, { 20, 72, 840, 48 });
    setStage (stage);
    at (stage, { 20, 128, 288, 284 });
    at (angle, { 26, 385, 74, 21 });

    plateAt ({ 20, 420, 288, 144 }, "MOTION");
    choice (pMotion, { 30, 446, 268, 24 });
    const auto addTo = [this] (std::vector<juce::Component*>& v, int param, const char* label, juce::Rectangle<int> r) { v.push_back (level (param, label, r)); return v.back(); };
    addTo (moving, pSpeed, "Speed", { 30, 476, 184, 26 });
    addTo (moving, pClosest, "Closest", { 30, 504, 184, 26 });
    addTo (moving, pDoppler, "Doppler", { 30, 532, 184, 26 });
    moving.push_back (key ("GO", { 224, 478, 74, 78 }, [this] { typed.sendCommand (cmdGo); },
                           "Send the sound on its way: Approach, Recede or Pass By, along the line drawn on the disc, at the Speed you set, with the pitch bending as it moves. Automate Go to start it at a set point."));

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

    plateAt ({ 320, 460, 540, 104 }, {});
    static const struct { int param; const char* label; } d[6] = { { pDistance, "Distance" }, { pRange, "Range" }, { pAir, "Air" }, { pRoom, "Room" }, { pMakeup, "Make-up" }, { pOutput, "Output" } };
    for (int i = 0; i < 6; ++i) { auto* c = dial (d[i].param, d[i].label, 361 + 71 * i, 472, 70); if (d[i].param == pMakeup) makeup = c; }
    flip ("MATCH", pMatch, { 754, 496, 98, 30 });

    setting (pCeiling, "Ceiling");
    setting (p.headphonesParam(), "Headphones");
    outputSettings();
    finish();
}

void FarcallEditor::follow()
{
    using sk::rite::wide::setEnabledLook;
    places.follow();
    angle.follow();
    const bool barrier = pick (pBarrier) > 0;
    setEnabledLook (*amount, barrier || pick (pMaterial) > 0 || typed.getParam (pOpening) > 0.0f);
    setEnabledLook (*body, barrier);
    for (auto* c : haunting) setEnabledLook (*c, pick (pHaunt) > 0);
    setEnabledLook (*makeup, ! on (pMatch));   // (the match makes up for all of it)
    for (auto* c : moving) setEnabledLook (*c, pick (pMotion) > 0);
}

bool FarcallEditor::keyPressed (const juce::KeyPress& k)
{
    const auto m = k.getModifiers();
    const int c = k.getKeyCode();
    const bool turn = c == juce::KeyPress::leftKey || c == juce::KeyPress::rightKey, move = c == juce::KeyPress::upKey || c == juce::KeyPress::downKey;
    if ((turn || move) && ! m.isCommandDown() && ! m.isCtrlDown() && ! m.isAltDown())
    {
        touched();
        const float by = (c == juce::KeyPress::leftKey || c == juce::KeyPress::downKey ? -1.0f : 1.0f);
        if (turn) FarcallAngle::turn (typed, by * (m.isShiftDown() ? 15.0f : 1.0f));
        else sk::rite::wide::setOnce (typed, pDistance, juce::jlimit (0.0f, 100.0f, typed.getParam (pDistance) + by * (m.isShiftDown() ? 10.0f : 1.0f)));
        return true;
    }
    return Window::keyPressed (k);
}

void FarcallEditor::status (juce::String& s)
{
    static const char* const bars[] = { "in the open", "behind a wall", "around a corner", "under water", "behind glass", "down a pipe" };
    static const char* const space[] = { "an open field", "a forest", "a canyon", "a hall", "a cave" };
    const float rangeM = typed.getParam (pRange) * typed.getParam (pDistance) * 0.01f;
    const int bar = juce::jlimit (0, 5, pick (pBarrier)), mat = juce::jlimit (0, 6, pick (pMaterial));
    juce::String between = bars[bar];
    if (mat > 0) between = (bar > 0 ? between + ", " : juce::String ("behind ")) + juce::String (kMaterials[mat]).toLowerCase();
    const int a = juce::roundToInt (typed.getParam (pAngle)), aa = std::abs (a);
    const juce::String side = a > 0 ? "right" : "left";
    const juce::String way = aa == 0 ? "straight ahead" : aa == 180 ? "right behind you" : aa <= 90 ? juce::String (aa) + juce::String::charToString ((juce::juce_wchar) 0xb0) + " to the " + side : "behind you to the " + side;
    s = juce::String (juce::roundToInt (rangeM)) + " m away, " + way + ", " + between + ", in "
        + space[juce::jlimit (0, 4, juce::roundToInt (typed.getParam (pSpace)))] + ".";
}
