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
        "Augur listens to a long ambience once (forest, city, wind, a room, the sea) and then makes a version that never loops. It finds the one-off events in it (a bird call, a knock, a drip, a distant shout), takes them out to leave the quiet bed, plays the bed without end, and places the events back by rules.\n\n"
        "Drop a sound on the card, or press ARM INPUT and play the ambience on the track (up to 45 seconds).\n\n"
        "Rate is how many events a minute. Regularity is how steady the timing is (0 random, 100 like a clock). Rarity favours the unusual events, so the rare one comes back more often than it did. Spread varies each event (pitch up to about two semitones, level, place). "
        "Distance makes them sound further away (duller and quieter). Sensitivity is how far above the bed a sound must rise to count as an event: lower finds more. Events and Bed are the two levels. In the gear: Width, Shuffle (how long the bed plays one stretch before moving to another), Dry.\n\n"
        "OMEN NOW places one event right away. NEW ORDER picks a different order and timing; Lock Randomness keeps it.\n\n"
        "On the card: your recording is the ring, read clockwise from the top. Each event found is a mark on it (further out when longer, paler when brighter, bigger and haloed when rare). When one is placed, a bird flies to its mark.";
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
    setParam (pRate, param (pRate) + w.deltaY * 12.0f);
}

void AugurStage::update (float dt)
{
    if (typed.copyView (view)) haveView = true;
    if (! haveView) return;
    bedSm += (view.bed - bedSm) * 0.25f;
    evSm += (view.events - evSm) * 0.25f;
    for (int i = 0; i < kMaxEv; ++i)
    {
        const float f = view.flash[(size_t) i];
        if (f > lastFlash[(size_t) i] + 0.2f) fly[(size_t) i] = 1.0f;   // a new placement
        lastFlash[(size_t) i] = f;
        fly[(size_t) i] = std::max (0.0f, fly[(size_t) i] - dt * 1.2f);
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

    // the mist: wavering lines under the sky, calmer and brighter with the bed
    for (int k = 0; k < 5; ++k)
    {
        juce::Path m;
        const float y0 = kCy + 150.0f + 7.0f * (float) k;
        for (float x = 40.0f; x <= kCardW - 40.0f; x += 6.0f)
        {
            const float y = y0 + (2.0f + 3.0f * bedSm) * std::sin (x * 0.03f + t * (0.4f + 0.1f * (float) k) + (float) k);
            if (x == 40.0f) m.startNewSubPath (x, y); else m.lineTo (x, y);
        }
        g.setColour (P.accent.withAlpha (0.08f + 0.22f * bedSm - 0.012f * (float) k));
        g.strokePath (m, juce::PathStrokeType (1.0f));
    }

    glow (g, c, 120.0f, P.glow, 0.03f + 0.10f * evSm);

    const int n = haveView ? view.nEvents : 0;
    if (haveView && view.hasSound)
    {
        for (int i = 0; i < n; ++i)
        {
            const float ang = kTwoPi * ((float) i + 0.5f) / (float) std::max (1, n);
            const float r = 70.0f + 56.0f * std::min (1.0f, view.len[(size_t) i] / 1.2f);
            const auto q = onCircle (c, r, ang);
            const float bright = view.bright[(size_t) i], rare = view.rarity[(size_t) i];
            const auto col = juce::Colour (0xff8a5a3c).interpolatedWith (juce::Colour (0xfff0e3b0), bright);
            const float sz = 2.2f + 3.6f * rare;
            const float fl = std::max (view.flash[(size_t) i], fly[(size_t) i]);
            if (rare > 0.6f) { g.setColour (col.withAlpha (0.35f)); g.drawEllipse (q.x - sz - 2.5f, q.y - sz - 2.5f, (sz + 2.5f) * 2.0f, (sz + 2.5f) * 2.0f, 0.8f); }
            glow (g, q, 10.0f + 14.0f * fl, P.glow, 0.05f + 0.7f * fl);
            g.setColour (col.withAlpha (0.55f + 0.45f * fl));
            g.fillEllipse (q.x - sz * 0.5f, q.y - sz * 0.5f, sz, sz);
            if (fly[(size_t) i] > 0.0f)   // the bird: a small chevron flying out from the eye
            {
                const float u = 1.0f - fly[(size_t) i];
                const juce::Point<float> b (c.x + (q.x - c.x) * u, c.y + (q.y - c.y) * u - 12.0f * std::sin (kPi * u));
                const float wing = 3.0f + 1.5f * std::sin (t * 30.0f);
                juce::Path bird; bird.startNewSubPath (b.x - 5.0f, b.y - wing); bird.lineTo (b.x, b.y); bird.lineTo (b.x + 5.0f, b.y - wing);
                g.setColour (P.accent2.withAlpha (std::sin (kPi * u)));
                g.strokePath (bird, juce::PathStrokeType (1.3f));
            }
        }
    }

    // the eye in the middle: opens with the sound it is watching
    const float open = haveView && view.hasSound ? 0.45f + 0.55f * std::min (1.0f, evSm * 2.0f + bedSm) : 0.25f;
    juce::Path eye;
    eye.startNewSubPath (c.x - 26.0f, c.y);
    eye.quadraticTo (c.x, c.y - 22.0f * open, c.x + 26.0f, c.y);
    eye.quadraticTo (c.x, c.y + 22.0f * open, c.x - 26.0f, c.y);
    g.setColour (P.bg.withAlpha (0.9f)); g.fillPath (eye);
    g.setColour (P.accent.withAlpha (0.9f)); g.strokePath (eye, juce::PathStrokeType (1.5f));
    glow (g, c, 12.0f, P.glow, 0.25f + 0.6f * evSm);
    g.setColour (P.accent2.withAlpha (0.8f)); g.fillEllipse (c.x - 4.0f, c.y - 4.0f, 8.0f, 8.0f);

    // recording: a gold arc fills round the sky
    if (haveView && view.recording)
    {
        juce::Path a; a.addCentredArc (c.x, c.y, 140.0f, 140.0f, 0.0f, 0.0f, kTwoPi * std::min (1.0f, view.recProgress), true);
        g.setColour (P.accent.withAlpha (0.8f)); g.strokePath (a, juce::PathStrokeType (2.0f));
    }

    if (haveView && ! view.hasSound)
    {
        g.setColour (P.dim.withAlpha (0.9f));
        g.setFont (cinzel (12.0f));
        g.drawFittedText (view.recording ? "Listening..." : (view.analysing ? "Reading the sky..." : (dropping ? "Let go to listen" : "Drop an ambience here, or press ARM INPUT")),
                          juce::Rectangle<int> ((int) c.x - 150, (int) c.y + 40, 300, 40), juce::Justification::centred, 2, 0.9f);
    }
    if (dropping) { g.setColour (P.accent.withAlpha (0.6f)); g.drawRect (juce::Rectangle<float> (18.0f, 18.0f, kCardW - 36.0f, kCardH - 36.0f), 1.5f); }
}

//==============================================================================
AugurEditor::AugurEditor (AugurProcessor& p)
    : Editor (p, { "Augur", kAbout, drawMark }), typed (p), stage (p), sound (p, kMaxSeconds)
{
    setStage (stage);

    static const struct { int param; const char* label; } dials[8] = {
        { pRate, "Rate" }, { pRegular, "Regularity" }, { pRarity, "Rarity" }, { pSpread, "Spread" },
        { pDistance, "Distance" }, { pSense, "Sensitivity" }, { pEvents, "Events" }, { pBed, "Bed" } };
    for (int i = 0; i < 8; ++i) nodes8[(size_t) i] = node (dials[i].param, dials[i].label, 45.0f * (float) i, i == 4 ? 152.0f : 164.0f);   // the bottom label stays off the frame

    armButton = button ("ARM INPUT", [this] { typed.sendCommand (cmdArm); });
    armButton->setTooltip ("Arm, then play the ambience on the track (up to 45 seconds): it is recorded and read. Click again to cancel.");
    button ("OMEN NOW", [this] { typed.sendCommand (cmdOmen); })->setTooltip ("Place one event right now (double-click the card does the same).");
    button ("NEW ORDER", [this] { typed.reroll(); })->setTooltip ("A different order and timing of the events. Lock Randomness keeps the ones you have.");

    stage.onFile = [this] (const juce::File& f)
    {
        juce::String err;
        if (sound.load (f, err)) msg = "Listening to: " + f.getFileNameWithoutExtension();
        else msg = err;
        msgTicks = 30;
    };

    setting (pWidth, "Width");
    setting (pShuffle, "Shuffle");
    setting (pDry, "Dry");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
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
        armButton->setToggleState (v.armed || v.recording, juce::dontSendNotification);
        armButton->setButtonText (v.recording ? "RECORDING" : (v.armed ? "ARMED..." : "ARM INPUT"));
        nodes8[0]->lit = v.events;
        nodes8[7]->lit = v.bed;
        nodes8[0]->repaint();
        nodes8[7]->repaint();
    }
    if (msgTicks > 0) --msgTicks;
}

void AugurEditor::status (juce::String& s)
{
    if (msgTicks > 0 && msg.isNotEmpty()) { s = msg; return; }
    const auto& v = stage.view;
    if (! stage.haveView) { s = "Drop an ambience on the card, or arm input"; return; }
    if (v.recording) { s = "Recording... play the ambience"; return; }
    if (v.armed) { s = "Armed: play the ambience on the track"; return; }
    if (v.analysing) { s = "Reading the sky..."; return; }
    if (! v.hasSound) { s = "Drop an ambience on the card (up to 45 s), or arm input"; return; }
    s = juce::String (v.nEvents) + (v.nEvents == 1 ? " event" : " events") + " found in " + juce::String (v.seconds, 1) + " s";
    if (v.nEvents == 0) s += ": lower Sensitivity to find more";
}
