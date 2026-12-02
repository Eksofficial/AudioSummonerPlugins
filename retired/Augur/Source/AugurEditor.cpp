#include "AugurEditor.h"
#include <algorithm>
#include <cmath>

using namespace aug;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    // a night card: deep blue-black, cream text, worn gold for the border and for what is live
    const juce::Colour kGold (0xffc9a85a);

    void augurPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff090b12);
        P.panel = juce::Colour (0xff10131d);
        P.line = juce::Colour (0xff3b3f57);
        P.ink = juce::Colour (0xffe9e2cf);
        P.dim = juce::Colour (0xff9a97a8);
        P.accent = juce::Colour (0xffd9b45a);
        P.accent2 = juce::Colour (0xffe9e2cf);
        P.glow = juce::Colour (0xffe8c870);
    }

    // the little mark beside the title: an eye inside a circle
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        g.drawEllipse (r.reduced (1.0f), 1.4f);
        juce::Path eye;
        const auto m = r.getCentre();
        eye.startNewSubPath (m.x - 8.0f, m.y);
        eye.quadraticTo (m.x, m.y - 7.0f, m.x + 8.0f, m.y);
        eye.quadraticTo (m.x, m.y + 7.0f, m.x - 8.0f, m.y);
        g.strokePath (eye, juce::PathStrokeType (1.2f));
        g.fillEllipse (m.x - 2.2f, m.y - 2.2f, 4.4f, 4.4f);
    }

    const char* const kAbout =
        "Augur fills the gaps that dialogue edits leave. When you cut between takes, the room under the voice stops and the track drops to silence for a moment. Augur learns the room's quiet sound once, then tops the floor back up wherever the track has less than that: full in a gap, nothing under a voice.\n\n"
        "Teach it a room: drop a few seconds of room tone on the card (a file, or LEARN and play it on the track, press LEARN again to stop), or switch on Auto Learn and let it pick the quiet moments out of the dialogue itself (it keeps the first 20 seconds). Longer is better; a steady stretch with no breaths or words in it is best.\n\n"
        "The tone is played at a normal room-tone level (Room Level in the settings, -58 dB by default) whatever level the recording had, and it is made new from the recording, with no loop point and no repeat: a hot capture does not come out hot, and a cough in it is not heard again and again. Natural Level off plays it as recorded. Level moves it up or down from there. Fill is how completely a gap is filled. Duck is how fast the tone steps aside when a sound arrives, and Look-ahead delays the track a little so it is already gone before the word starts. Return is how long it waits after a sound before coming back. Tilt makes the room darker or brighter. Width is how wide it is. Grain is how long one stretch of the recording plays before it moves to another place, so it never repeats. "
        "TONE ONLY (or a double-click on the card) plays just what is being added, so you can hear it.\n\n"
        "On the card: the nine spokes are the room from low to high. The pale mark is the floor it learned, the cream bar is what the track holds now, the gold light is the filling.";
}

juce::AudioProcessorEditor* AugurTraits::createEditor (sk::SkProcessorBase& p)
{
    augurPalette();
    return sk::rite::makeEditor<AugurEditor> (static_cast<AugurProcessor&> (p));
}

//==============================================================================
static constexpr float kCardW = 520.0f, kCardH = 420.0f;

namespace
{
    struct Xs
    {
        uint32_t s = 0x9e3779b9u;
        float uni() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) * (1.0f / 16777216.0f); }
    };
}

AugurStage::AugurStage (AugurProcessor& p) : Stage (p), typed (p) {}

void AugurStage::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f)) { if (onFile) onFile (juce::File (f)); return; }
}

void AugurStage::build()
{
    built = true;
    const auto& P = sk::rite::pal();
    card = juce::Image (juce::Image::ARGB, (int) kCardW * 2, (int) kCardH * 2, true);
    juce::Graphics g (card);
    g.addTransform (juce::AffineTransform::scale (2.0f));
    g.fillAll (P.bg);
    Xs rng; rng.s = 77773u;
    for (int i = 0; i < 40; ++i)   // soft smudges
    {
        g.setColour (juce::Colour (0xffc8c8e8).withAlpha (0.008f + 0.012f * rng.uni()));
        const float rr = 30.0f + 70.0f * rng.uni();
        g.fillEllipse (rng.uni() * kCardW - rr, rng.uni() * kCardH - rr, rr * 2.0f, rr * 1.4f);
    }
    for (int i = 0; i < 9000; ++i)   // grain
    {
        const bool star = rng.uni() < 0.2f;
        g.setColour ((star ? juce::Colour (0xffd9c78a) : juce::Colour (0xffc8c8e8)).withAlpha (0.03f + 0.10f * rng.uni()));
        const float s = 0.5f + 0.7f * rng.uni();
        g.fillRect (rng.uni() * kCardW, rng.uni() * kCardH, s, s);
    }
    for (int i = 0; i < 70; ++i)   // a few stars
    {
        const float x = 18.0f + rng.uni() * (kCardW - 36.0f), y = 18.0f + rng.uni() * (kCardH - 36.0f), a = 0.15f + 0.5f * rng.uni();
        g.setColour (juce::Colour (0xfff0e3b0).withAlpha (a));
        const float d = 0.8f + 1.2f * rng.uni();
        g.fillEllipse (x, y, d, d);
    }

    auto wobbly = [&] (float inset, float amp)
    {
        juce::Path p;
        const float x0 = inset, y0 = inset, x1 = kCardW - inset, y1 = kCardH - inset;
        auto pt = [&] (float x, float y) { return juce::Point<float> (x + amp * (rng.uni() - 0.5f) * 2.0f, y + amp * (rng.uni() - 0.5f) * 2.0f); };
        bool first = true;
        auto add = [&] (float x, float y) { const auto q = pt (x, y); if (first) { p.startNewSubPath (q); first = false; } else p.lineTo (q); };
        for (float x = x0; x < x1; x += 5.0f) add (x, y0);
        for (float y = y0; y < y1; y += 5.0f) add (x1, y);
        for (float x = x1; x > x0; x -= 5.0f) add (x, y1);
        for (float y = y1; y > y0; y -= 5.0f) add (x0, y);
        p.closeSubPath();
        return p;
    };
    g.setColour (kGold.withAlpha (0.85f));
    g.strokePath (wobbly (5.0f, 0.7f), juce::PathStrokeType (1.7f, juce::PathStrokeType::curved));
    g.setColour (kGold.withAlpha (0.55f));
    g.strokePath (wobbly (11.0f, 0.5f), juce::PathStrokeType (0.9f, juce::PathStrokeType::curved));
    g.setColour (kGold.withAlpha (0.4f));   // beads between the two lines
    for (float x = 20.0f; x < kCardW - 18.0f; x += 11.0f)
    {
        g.fillEllipse (x - 0.8f, 8.0f - 0.8f, 1.6f, 1.6f);
        g.fillEllipse (x - 0.8f, kCardH - 8.0f - 0.8f, 1.6f, 1.6f);
    }
    for (float y = 20.0f; y < kCardH - 18.0f; y += 11.0f)
    {
        g.fillEllipse (8.0f - 0.8f, y - 0.8f, 1.6f, 1.6f);
        g.fillEllipse (kCardW - 8.0f - 0.8f, y - 0.8f, 1.6f, 1.6f);
    }
    for (int c = 0; c < 4; ++c)   // corner curls
    {
        const float sx = (c & 1) ? -1.0f : 1.0f, sy = (c & 2) ? -1.0f : 1.0f;
        const float ox = (c & 1) ? kCardW - 12.0f : 12.0f, oy = (c & 2) ? kCardH - 12.0f : 12.0f;
        juce::Path sp;
        for (float a = 0.0f; a < 3.4f * kPi; a += 0.2f)
        {
            const float r = 1.5f + 1.9f * a;
            const juce::Point<float> q (ox + sx * (14.0f + std::cos (a) * r * 0.9f), oy + sy * (14.0f + std::sin (a) * r * 0.9f));
            if (a == 0.0f) sp.startNewSubPath (q); else sp.lineTo (q);
        }
        g.setColour (kGold.withAlpha (0.7f));
        g.strokePath (sp, juce::PathStrokeType (1.1f));
        g.fillEllipse (ox + sx * 2.0f - 1.5f, oy + sy * 2.0f - 1.5f, 3.0f, 3.0f);
    }
    // the sky: a ring with the four quarters the augurs drew
    const float cx = Stage::kCx, cy = Stage::kCy;
    g.setColour (kGold.withAlpha (0.35f));
    g.drawEllipse (cx - 132.0f, cy - 132.0f, 264.0f, 264.0f, 1.0f);
    g.setColour (kGold.withAlpha (0.18f));
    g.drawEllipse (cx - 64.0f, cy - 64.0f, 128.0f, 128.0f, 0.8f);
    g.drawLine (cx - 132.0f, cy, cx + 132.0f, cy, 0.7f);
    g.drawLine (cx, cy - 132.0f, cx, cy + 132.0f, 0.7f);
}

void AugurStage::stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w)
{
    setParam (pLevel, param (pLevel) + w.deltaY * 6.0f);
}

void AugurStage::update (float)
{
    if (typed.copyView (view)) haveView = true;
    if (! haveView) return;
    fillSm += (view.fill - fillSm) * 0.25f;
    for (int b = 0; b < kBands; ++b)
    {
        inSm[(size_t) b] += (view.in[(size_t) b] - inSm[(size_t) b]) * 0.3f;
        gSm[(size_t) b] += (view.gain[(size_t) b] - gSm[(size_t) b]) * 0.3f;
    }
}

void AugurStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    if (! built) build();
    const auto& P = pal();
    const float t = (float) time;
    const juce::Point<float> c (kCx, kCy);

    g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));

    // the mist: wavering lines under the sky, brighter while tone is being added
    for (int k = 0; k < 5; ++k)
    {
        juce::Path m;
        const float y0 = kCy + 150.0f + 7.0f * (float) k;
        for (float x = 40.0f; x <= kCardW - 40.0f; x += 6.0f)
        {
            const float y = y0 + (2.0f + 3.0f * fillSm) * std::sin (x * 0.03f + t * (0.4f + 0.1f * (float) k) + (float) k);
            if (x == 40.0f) m.startNewSubPath (x, y); else m.lineTo (x, y);
        }
        g.setColour (P.accent.withAlpha (0.05f + 0.35f * fillSm - 0.012f * (float) k));
        g.strokePath (m, juce::PathStrokeType (1.0f));
    }

    const bool sound = haveView && view.hasSound;
    float top = -200.0f;
    if (sound) for (int b = 0; b < kBands; ++b) top = std::max (top, view.tone[(size_t) b]);
    auto len = [&] (float db) { return std::clamp ((db - (top - 36.0f)) / 36.0f, 0.0f, 1.0f); };   // 36 dB of the room, from the quietest

    // nine spokes: the room from low (the top, clockwise) to high
    for (int b = 0; b < kBands; ++b)
    {
        const float ang = kTwoPi * ((float) b + 0.5f) / (float) kBands;
        const float r0 = 66.0f, span = 62.0f;
        const auto a0 = onCircle (c, r0, ang);
        g.setColour (P.line.withAlpha (0.7f));
        g.drawLine (a0.x, a0.y, onCircle (c, r0 + span, ang).x, onCircle (c, r0 + span, ang).y, 0.8f);
        if (! sound) continue;
        const auto floorP = onCircle (c, r0 + span * len (view.tone[(size_t) b]), ang);
        const auto inP = onCircle (c, r0 + span * len (inSm[(size_t) b]), ang);
        g.setColour (P.accent.withAlpha (0.55f));                          // the learned floor: a pale mark
        g.drawEllipse (floorP.x - 3.5f, floorP.y - 3.5f, 7.0f, 7.0f, 1.2f);
        g.setColour (P.accent2.withAlpha (0.85f));                         // what the track holds now
        g.drawLine (a0.x, a0.y, inP.x, inP.y, 3.0f);
        const float gain = gSm[(size_t) b];
        glow (g, floorP, 6.0f + 14.0f * gain, P.glow, 0.05f + 0.8f * gain);   // the filling
        g.setColour (P.glow.withAlpha (0.25f + 0.75f * gain));
        g.fillEllipse (floorP.x - 2.2f, floorP.y - 2.2f, 4.4f, 4.4f);
    }

    // the eye in the middle: opens as the room is filled
    const float open = sound ? 0.3f + 0.7f * std::min (1.0f, fillSm * 2.0f) : 0.18f;
    juce::Path eye;
    eye.startNewSubPath (c.x - 26.0f, c.y);
    eye.quadraticTo (c.x, c.y - 22.0f * open, c.x + 26.0f, c.y);
    eye.quadraticTo (c.x, c.y + 22.0f * open, c.x - 26.0f, c.y);
    g.setColour (P.bg.withAlpha (0.9f)); g.fillPath (eye);
    g.setColour (P.accent.withAlpha (0.9f)); g.strokePath (eye, juce::PathStrokeType (1.5f));
    glow (g, c, 12.0f, P.glow, 0.1f + 0.7f * fillSm);
    g.setColour (P.accent2.withAlpha (0.8f)); g.fillEllipse (c.x - 4.0f, c.y - 4.0f, 8.0f, 8.0f);

    // learning: a gold arc fills round the sky
    if (haveView && view.learning)
    {
        juce::Path a; a.addCentredArc (c.x, c.y, 140.0f, 140.0f, 0.0f, 0.0f, kTwoPi * std::min (1.0f, view.recProgress), true);
        g.setColour (P.accent.withAlpha (0.8f)); g.strokePath (a, juce::PathStrokeType (2.0f));
    }

    if (haveView && ! sound)
    {
        g.setColour (P.dim.withAlpha (0.9f));
        g.setFont (cinzel (12.0f));
        g.drawFittedText (view.learning ? "Listening to the room... press LEARN again to stop"
                                        : (view.analysing ? "Measuring the room..." : (dropping ? "Let go to learn this room"
                                        : (view.autoOn ? "Listening for the quiet moments..." : "Drop a room tone here, or press LEARN and play a few seconds of it"))),
                          juce::Rectangle<int> ((int) c.x - 150, (int) c.y + 40, 300, 40), juce::Justification::centred, 2, 0.9f);
    }
    if (dropping) { g.setColour (P.accent.withAlpha (0.6f)); g.drawRect (juce::Rectangle<float> (18.0f, 18.0f, kCardW - 36.0f, kCardH - 36.0f), 1.5f); }
}

//==============================================================================
AugurEditor::AugurEditor (AugurProcessor& p)
    : Editor (p, { "Augur", kAbout, drawMark }), typed (p), stage (p), sound (p, kMaxSeconds)
{
    setStage (stage);

    static const struct { int param; const char* label; } dials[7] = {
        { pLevel, "Level" }, { pFill, "Fill" }, { pDuck, "Duck" }, { pReturn, "Return" },
        { pTilt, "Tilt" }, { pWidth, "Width" }, { pGrain, "Grain" } };
    for (int i = 0; i < 7; ++i) nodes7[(size_t) i] = node (dials[i].param, dials[i].label, 360.0f * (float) i / 7.0f, (i == 3 || i == 4) ? 152.0f : 164.0f);   // the bottom labels stay off the frame

    armButton = button ("LEARN", [this] { typed.sendCommand (cmdLearn); });
    armButton->setTooltip ("Press, play a few seconds of the room's quiet sound on the track, press again to stop (up to 30 seconds). Longer and steadier is better.");
    button ("FORGET", [this] { typed.sendCommand (cmdForget); })->setTooltip ("Forget the room that was learned.");
    button ("TONE ONLY", [this] { typed.setParamFromUi (pSolo, typed.getParam (pSolo) > 0.5f ? 0.0f : 1.0f); })->setTooltip ("Hear only the room tone being added (a double-click on the card does the same).");

    stage.onFile = [this] (const juce::File& f)
    {
        juce::String err;
        if (sound.load (f, err)) msg = "Learning the room from: " + f.getFileNameWithoutExtension();
        else msg = err;
        msgTicks = 30;
    };

    setting (pLook, "Look-ahead");
    setting (pAuto, "Auto Learn");
    setting (pNatural, "Natural level");
    setting (pRoom, "Room level");
    outputSettings();
    settingButton ("LOAD FILE", [this] { sound.browse ([this] (const juce::String& e) { if (e.isNotEmpty()) { msg = e; msgTicks = 30; } }); });
    settingButton ("FORGET SOUND", [this] { sound.forget(); });
}

void AugurEditor::tick()
{
    if (stage.haveView)
    {
        const auto& v = stage.view;
        sound.poll (v.memVersion);
        if (lastCaptures >= 0 && v.captures != lastCaptures) sound.captured();
        lastCaptures = v.captures;
        armButton->setToggleState (v.learning, juce::dontSendNotification);
        armButton->setButtonText (v.learning ? "STOP" : "LEARN");
        nodes7[1]->lit = v.fill;
        nodes7[1]->repaint();
    }
    if (msgTicks > 0) --msgTicks;
}

void AugurEditor::status (juce::String& s)
{
    if (msgTicks > 0 && msg.isNotEmpty()) { s = msg; return; }
    const auto& v = stage.view;
    if (! stage.haveView) { s = "Drop a room tone on the card, or press LEARN"; return; }
    if (v.learning) { s = "Listening to the room... press STOP when you have enough"; return; }
    if (v.analysing) { s = "Measuring the room..."; return; }
    if (v.autoOn && ! v.hasSound) { s = "Auto Learn: listening for the quiet moments"; return; }
    if (! v.hasSound) { s = "Drop a room tone on the card (up to 30 s), press LEARN, or switch on Auto Learn"; return; }
    s = "Room learned: " + juce::String (v.seconds, 1) + " s" + (v.autoOn ? " so far (Auto Learn)" : "");
    if (v.steady < 0.5f) s += ". It is not steady: a word or a bump is in it. Try a quieter stretch";
    else if (v.seconds < 2.0f) s += ". Short: a longer stretch will sound less repeated";
}
