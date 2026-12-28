#include "BellOfSilenceEditor.h"
#include <algorithm>
#include <cmath>

using namespace bos;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    // an old black card: cream text, verdigris for what is live, worn gold for the border
    const juce::Colour kGold (0xffb9a56b);

    void bellPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff0b0b09);
        P.panel = juce::Colour (0xff15160f);
        P.line = juce::Colour (0xff4b4730);
        P.ink = juce::Colour (0xfff0e3c4);
        P.dim = juce::Colour (0xffa39a7c);
        P.accent = juce::Colour (0xff77ad88);
        P.accent2 = juce::Colour (0xfff0e3c4);
        P.glow = juce::Colour (0xff8fd0a4);
        sk::rite::applyLight();   // light mode (SkLight.h), if the person has it on
    }

    // the little mark beside the title: a bell
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        juce::Path p;
        const float cx = r.getCentreX(), t = r.getY() + 1.0f, b = r.getBottom() - 4.0f;
        p.startNewSubPath (r.getX() + 0.5f, b);
        p.cubicTo (r.getX() + 1.5f, t + r.getHeight() * 0.45f, cx - 3.0f, t + 1.5f, cx, t + 1.5f);
        p.cubicTo (cx + 3.0f, t + 1.5f, r.getRight() - 1.5f, t + r.getHeight() * 0.45f, r.getRight() - 0.5f, b);
        p.closeSubPath();
        g.strokePath (p, juce::PathStrokeType (1.5f));
        g.fillEllipse (cx - 1.6f, b + 0.5f, 3.2f, 3.2f);
        g.fillEllipse (cx - 1.2f, t - 1.0f, 2.4f, 2.4f);
    }

    const char* const kAbout =
        "Bell of Silence swallows the sound of whoever wears it. It is an effect for foley, game audio and anything where something should move without being heard.\n\n"
        "The wearer: footsteps, buckles, cloth, steel: anything that comes in sharply is pulled down before it is heard (a 2 ms look-ahead), and held down for Absorb so its body goes too. "
        "Hush is how deep the silence is. Wearer is how readily a sound counts as sharp. Radius is how far down the spectrum it reaches: only the sharp highs, or the thuds under them too. "
        "Muffle leaves a dull felted remnant of what was taken, instead of dead air. Steady sound (pads, ambience, a held note) is not touched.\n\n"
        "The bell: SILENCE (or double-click the card, or automate it) rings the bell and closes the silence over everything, not only the sharp sounds, over Close Time. "
        "Switch it off and it opens again with a softer toll. Bell is the toll's level, Toll its pitch. Click the bell to do the same as Silence.\n\n"
        "On the card: rings of sound come in from the dark; the ones that are being swallowed are pulled into the bell and go dark.";
}

juce::AudioProcessorEditor* BellOfSilenceTraits::createEditor (sk::SkProcessorBase& p)
{
    bellPalette();
    return sk::rite::makeEditor<BellOfSilenceEditor> (static_cast<BellOfSilenceProcessor&> (p));
}

//==============================================================================
static constexpr float kArtX = 175.0f, kArtY = 82.0f;   // the hand and bell on the card (stage coordinates)
static constexpr float kCardW = 520.0f, kCardH = 420.0f;

BellOfSilenceStage::BellOfSilenceStage (BellOfSilenceProcessor& p) : Stage (p), typed (p) {}

void BellOfSilenceStage::build()
{
    built = true;
    const auto& P = sk::rite::cardOrPal();
    namespace art = bos::art;

    // the stipple: dark moss to pale verdigris
    handImg = juce::Image (juce::Image::ARGB, (int) art::W * 2, (int) art::H * 2, true);
    bellImg = juce::Image (juce::Image::ARGB, (int) art::W * 2, (int) art::H * 2, true);
    {
        juce::Graphics gh (handImg), gb (bellImg);
        gh.addTransform (juce::AffineTransform::scale (2.0f));
        gb.addTransform (juce::AffineTransform::scale (2.0f));
        const juce::Colour dark (0xff2e5140), light (0xffb4d6bd);
        for (const auto& d : art::makeDots())
        {
            auto& gg = d.bell ? gb : gh;
            gg.setColour (dark.interpolatedWith (light, d.tone).withAlpha (0.5f + 0.45f * d.tone));
            gg.fillEllipse (d.x - d.r, d.y - d.r, d.r * 2.0f, d.r * 2.0f);
        }
    }

    // the card: black ground with grain, then a hand-inked border in worn gold
    card = juce::Image (juce::Image::ARGB, (int) kCardW * 2, (int) kCardH * 2, true);
    {
        juce::Graphics g (card);
        g.addTransform (juce::AffineTransform::scale (2.0f));
        g.fillAll (P.bg);
        art::R rng; rng.s = 99991u;
        for (int i = 0; i < 40; ++i)   // soft smudges
        {
            g.setColour (juce::Colour (0xffe8dcc0).withAlpha (0.010f + 0.012f * rng.uni()));
            const float rr = 30.0f + 70.0f * rng.uni();
            g.fillEllipse (rng.uni() * kCardW - rr, rng.uni() * kCardH - rr, rr * 2.0f, rr * 1.4f);
        }
        for (int i = 0; i < 9000; ++i)   // grain
        {
            const bool moss = rng.uni() < 0.3f;
            g.setColour ((moss ? juce::Colour (0xff6c8d76) : juce::Colour (0xffe8dcc0)).withAlpha (0.03f + 0.10f * rng.uni()));
            const float s = 0.5f + 0.7f * rng.uni();
            g.fillRect (rng.uni() * kCardW, rng.uni() * kCardH, s, s);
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
        // beads between the two lines
        g.setColour (kGold.withAlpha (0.4f));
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
        // corner curls
        for (int c = 0; c < 4; ++c)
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
            g.fillEllipse (ox + sx * 34.0f - 1.1f, oy - 1.1f, 2.2f, 2.2f);
            g.fillEllipse (ox - 1.1f, oy + sy * 34.0f - 1.1f, 2.2f, 2.2f);
        }
        // a diamond at the middle of each side
        auto diamond = [&] (float x, float y)
        {
            juce::Path d; d.addQuadrilateral (x, y - 4.0f, x + 3.0f, y, x, y + 4.0f, x - 3.0f, y);
            g.setColour (kGold.withAlpha (0.75f)); g.fillPath (d);
        };
        diamond (kCardW * 0.5f, 8.0f); diamond (kCardW * 0.5f, kCardH - 8.0f);
        diamond (8.0f, kCardH * 0.5f); diamond (kCardW - 8.0f, kCardH * 0.5f);
    }
}

void BellOfSilenceStage::stageDown (juce::Point<float> p, const juce::MouseEvent&)
{
    // the bell itself: click it to ring it, which is the same as the Silence button
    if (p.x > kArtX + 20.0f && p.x < kArtX + 150.0f && p.y > kArtY + 110.0f && p.y < kArtY + 252.0f)
        setParam (pSilence, param (pSilence) < 0.5f ? 1.0f : 0.0f);
}

void BellOfSilenceStage::stageDouble (juce::Point<float> p)
{
    if (p.x > kArtX + 20.0f && p.x < kArtX + 150.0f && p.y > kArtY + 110.0f && p.y < kArtY + 252.0f) return;   // that was two rings of the bell
    setParam (pSilence, param (pSilence) < 0.5f ? 1.0f : 0.0f);
}

void BellOfSilenceStage::stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w)
{
    setParam (pHush, param (pHush) + w.deltaY * 20.0f);
}

void BellOfSilenceStage::update (float dt)
{
    if (typed.copyView (view)) haveView = true;
    if (! haveView) return;

    silenceSm += (view.silence - silenceSm) * 0.2f;
    sharpSm += (view.sharp - sharpSm) * 0.4f;
    bellSm += (view.bell - bellSm) * 0.3f;
    swallowSm += (juce::jlimit (0.0f, 1.0f, view.swallowed / 14.0f) - swallowSm) * 0.3f;

    // the bell swings when it tolls
    if (lastTolls < 0) lastTolls = view.tolls;
    if (view.tolls != lastTolls)
    {
        lastTolls = view.tolls;
        swingAmp = view.tollKind == 1 ? 0.16f : 0.30f;
    }
    swingAmp *= std::exp (-dt * 0.8f);
    swingPhase += dt * kTwoPi * 1.3f;
    swing = swingAmp * std::sin (swingPhase) + 0.008f * std::sin ((float) time * 0.9f);

    // rings of sound: out from the bell when it is let through, in toward it when it is swallowed
    const float lvl = juce::jlimit (0.0f, 1.0f, (view.inDb + 54.0f) / 54.0f);
    cooldown -= dt;
    if (lvl - lvlSlow > 0.12f && cooldown <= 0.0f)
    {
        auto& r = rings[(size_t) nextRing];
        nextRing = (nextRing + 1) % (int) rings.size();
        r.u = 0.0f; r.amp = 0.4f + 0.6f * lvl; r.eaten = view.sharp > 0.2f || view.silence > 0.4f;
        cooldown = 0.12f;
    }
    lvlSlow += (lvl - lvlSlow) * (lvl > lvlSlow ? 0.5f : 0.08f);
    for (auto& r : rings)
        if (r.u < 1.0f) r.u = std::min (1.0f, r.u + dt / (r.eaten ? 0.9f : 1.5f));
}

void BellOfSilenceStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    if (! built) build();
    const auto& P = sk::rite::cardOrPal();
    const float sil = silenceSm;
    const juce::Point<float> bellC (kArtX + art::pivotX, kArtY + 190.0f);

    g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));

    // a faint green breath behind the bell; it brightens when it tolls and dims with Silence
    glow (g, bellC, 150.0f, P.glow, (0.06f + 0.22f * bellSm) * (1.0f - 0.7f * sil));

    // rings of sound
    for (const auto& r : rings)
    {
        if (r.u >= 1.0f) continue;
        const float rad = r.eaten ? 150.0f - 125.0f * r.u : 40.0f + 115.0f * r.u;
        const float a = r.amp * (r.eaten ? 0.45f * (1.0f - r.u) : 0.55f * (1.0f - r.u));
        g.setColour ((r.eaten ? juce::Colour (0xff3b5f4b) : P.accent).withAlpha (a));
        g.drawEllipse (bellC.x - rad, bellC.y - rad * 0.8f, rad * 2.0f, rad * 1.6f, r.eaten ? 1.4f : 1.0f);
    }

    // the hand, then the bell swinging on its loop
    g.setOpacity (1.0f - 0.45f * sil);
    g.drawImageTransformed (handImg, juce::AffineTransform::scale (0.5f).translated (kArtX, kArtY));
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.setOpacity (1.0f - 0.55f * sil);
        g.drawImageTransformed (bellImg, juce::AffineTransform::scale (0.5f).translated (kArtX, kArtY)
                                             .followedBy (juce::AffineTransform::rotation (swing, kArtX + art::pivotX, kArtY + art::pivotY)));
    }
    g.setOpacity (1.0f);

    // a swallow: the bell's lip darkens for a moment, a ring of ash
    if (swallowSm > 0.03f)
    {
        glow (g, { bellC.x, kArtY + 236.0f }, 60.0f, juce::Colour (0xff050806), 0.5f * swallowSm);
    }

    // silence: the dark closes in
    if (sil > 0.01f)
    {
        const float rr = 420.0f - 330.0f * sil;
        juce::ColourGradient cg (P.bg.withAlpha (0.0f), bellC.x, bellC.y, P.bg.withAlpha (0.94f * sil), bellC.x + rr, bellC.y, true);
        cg.addColour (0.35, P.bg.withAlpha (0.0f));
        g.setGradientFill (cg);
        g.fillRect (0.0f, 0.0f, kCardW, kCardH);
    }
}

//==============================================================================
BellOfSilenceEditor::BellOfSilenceEditor (BellOfSilenceProcessor& p)
    : Editor (p, { "Bell of Silence", kAbout, drawMark }), typed (p), stage (p)
{
    setStage (stage);
    sk::rite::dialsOnCard() = true;
    enableLightMode (bellPalette);   // the Light mode row, first in the settings

    static const struct { int param; const char* label; } dials[8] = {
        { pHush, "Hush" }, { pWearer, "Wearer" }, { pRadius, "Radius" }, { pMuffle, "Muffle" },
        { pAbsorb, "Absorb" }, { pClose, "Close Time" }, { pBell, "Bell" }, { pToll, "Toll" } };
    for (int i = 0; i < 8; ++i) nodes8[(size_t) i] = node (dials[i].param, dials[i].label, 45.0f * (float) i, i == 4 ? 152.0f : 164.0f);   // the bottom label stays off the frame

    silenceButton = button ("SILENCE", [this] { toggleSilence(); });
    silenceButton->setTooltip ("Ring the bell: the silence closes over everything, and press again to open it (click the bell or double-click the card too).");

    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    outputSettings();
}

void BellOfSilenceEditor::toggleSilence()
{
    if (auto* prm = typed.state->getParameter (typed.info (pSilence).id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (typed.getParam (pSilence) < 0.5f ? 1.0f : 0.0f);
        prm->endChangeGesture();
    }
}

void BellOfSilenceEditor::tick()
{
    if (silenceButton != nullptr)
        silenceButton->setToggleState (typed.getParam (pSilence) > 0.5f, juce::dontSendNotification);
    if (stage.haveView)
    {
        nodes8[0]->lit = juce::jlimit (0.0f, 1.0f, stage.view.swallowed / 14.0f);   // Hush glows with what it is swallowing
        nodes8[6]->lit = stage.view.bell;                                          // Bell glows while it rings
        nodes8[0]->repaint();
        nodes8[6]->repaint();
    }
}

void BellOfSilenceEditor::status (juce::String& s)
{
    if (! stage.haveView) { s = "Put it on a track and play something, or just listen"; return; }
    const auto& v = stage.view;
    if (v.silence > 0.02f && v.silence < 0.98f) { s = typed.getParam (pSilence) > 0.5f ? "The silence is closing..." : "The silence is lifting..."; return; }
    if (v.silence >= 0.98f) { s = "Silence"; return; }
    if (v.swallowed > 1.0f) { s = "Swallowing " + juce::String (juce::roundToInt (v.swallowed)) + " dB"; return; }
    s = "Listening";
}
