#include "OnoEditor.h"
#include <algorithm>
#include <cmath>
#include <cstring>

using namespace ono;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    void onoPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = grimoire::col::bg;   // the shared ground (docs/design-system); the rest of this palette stays unique
        P.panel = juce::Colour (0xff1d1411);
        P.line = juce::Colour (0xff463128);
        P.ink = juce::Colour (0xfff1e6d6);
        P.dim = juce::Colour (0xffa38e80);
        P.accent = juce::Colour (0xffe8662f);
        P.accent2 = juce::Colour (0xfff2e5d0);
        P.glow = juce::Colour (0xffff8a4a);
        sk::rite::applyLight();   // light mode (SkLight.h), if the person has it on
    }

    // the little watching eye beside the title
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        juce::Path p;
        p.startNewSubPath (r.getX(), r.getCentreY());
        p.quadraticTo (r.getCentreX(), r.getY() - r.getHeight() * 0.35f, r.getRight(), r.getCentreY());
        p.quadraticTo (r.getCentreX(), r.getBottom() + r.getHeight() * 0.35f, r.getX(), r.getCentreY());
        p.closeSubPath();
        g.setColour (c);
        g.fillPath (p);
        g.setColour (sk::rite::cardOrPal().bg);
        g.fillEllipse (r.getCentreX() - r.getWidth() * 0.13f, r.getCentreY() - r.getHeight() * 0.3f, r.getWidth() * 0.26f, r.getHeight() * 0.6f);
    }

    const char* const kAbout =
        "ONO makes creature voices for games: roars, grunts, snarls and breath. Choose who is speaking on the ring (Undead, Troll, Goblin, Orc, Ogre, "
        "Demon, Wraith, Beast, Dragon, Gargoyle) and what it does underneath (Spawn, Hit, Death, Attack Light, Attack Strong, Idle). "
        "A moment later you have a set of takes, each a different length and pitch. Click a take to hear it; drag the whole set out of the chip "
        "into your DAW or game project.\n\n"
        "AUTO VOICE: the plugin performs the sound itself. YOUR VOICE: grunt into the track (ARM INPUT, then play or speak) or drop a file on the "
        "circle, and the creature re-speaks your performance, keeping your timing.\n\n"
        "The dials set Size (bigger = longer throat, lower voice), Pitch, Pitch Spread (how far apart the takes are), Length, Rasp and Body. "
        "The settings drawer holds Breath, Variation and the number of Takes. SUMMON renders a fresh batch.\n\n"
        "Under the hood it analyses pitch and the spectral envelope, then re-speaks the voice through a new throat with glottal pulses, so a "
        "troll is a bigger throat rather than a slowed-down recording.";

    //--------------------------------------------------------------------------
    void drawEyeShape (juce::Graphics& g, juce::Point<float> c, float w, float open, juce::Colour col, float glowA)
    {
        const float h = w * 0.30f * juce::jlimit (0.06f, 1.0f, open);
        juce::Path e;
        e.startNewSubPath (c.x - w * 0.5f, c.y);
        e.quadraticTo (c.x, c.y - h * 1.7f, c.x + w * 0.5f, c.y);
        e.quadraticTo (c.x, c.y + h * 1.7f, c.x - w * 0.5f, c.y);
        e.closeSubPath();
        if (glowA > 0.01f) sk::rite::glow (g, c, w * 1.3f, col, glowA);
        g.setColour (col);
        g.fillPath (e);
        g.setColour (juce::Colour (0xff0a0607));
        const float pw = juce::jmax (1.2f, w * 0.13f * (0.6f + 0.4f * open)), ph = h * 1.5f;
        g.fillEllipse (c.x - pw * 0.5f, c.y - ph * 0.5f, pw, ph);
    }

    // The creature: head (and body if asked), drawn in a local frame whose head
    // centre is at (0, -52). Dark shapes, a rim light, and an eye that opens.
    void drawFigure (juce::Graphics& g, int cr, juce::Point<float> c, float s, bool withBody, float open, float glowA,
                     float level, float t, const std::vector<std::array<float, 4>>& hatch, float alpha)
    {
        static const float sx[kCreatures] = { 1.0f, 1.28f, 0.82f, 1.12f, 1.38f, 1.05f, 0.95f, 1.0f, 1.32f, 1.12f };
        static const float sy[kCreatures] = { 1.0f, 0.96f, 0.80f, 0.98f, 1.04f, 1.02f, 1.05f, 0.92f, 1.0f, 0.95f };
        const auto& P = sk::rite::cardOrPal();
        const auto dark = juce::Colour (0xff060304).withAlpha (alpha);
        const auto rim = P.accent.withAlpha (0.75f * alpha);
        const auto bone = P.accent2.withAlpha (0.9f * alpha);

        juce::Graphics::ScopedSaveState state (g);
        g.addTransform (juce::AffineTransform::scale (s * sx[cr], s * sy[cr]).translated (c.x, c.y));

        auto tri = [&] (float x1, float y1, float x2, float y2, float x3, float y3, juce::Colour fill, juce::Colour edge)
        {
            juce::Path p;
            p.startNewSubPath (x1, y1); p.lineTo (x2, y2); p.lineTo (x3, y3); p.closeSubPath();
            g.setColour (fill); g.fillPath (p);
            g.setColour (edge); g.strokePath (p, juce::PathStrokeType (1.1f));
        };
        auto shape = [&] (const juce::Path& p, juce::Colour fill)
        {
            g.setColour (fill); g.fillPath (p);
            g.setColour (rim); g.strokePath (p, juce::PathStrokeType (1.1f));
        };

        // ---- body, hatched like fur or cloth ----
        if (withBody)
        {
            juce::Path body;
            body.startNewSubPath (-17.0f, -30.0f);
            body.quadraticTo (-47.0f, 30.0f, -54.0f, 84.0f);
            body.lineTo (54.0f, 84.0f);
            body.quadraticTo (47.0f, 30.0f, 17.0f, -30.0f);
            body.closeSubPath();
            if (cr == 9)   // wings behind a gargoyle
            {
                for (int side = -1; side <= 1; side += 2)
                {
                    juce::Path w;
                    const float f = (float) side;
                    w.startNewSubPath (f * 18.0f, -20.0f);
                    w.quadraticTo (f * 80.0f, -70.0f, f * 96.0f, -6.0f + 3.0f * std::sin (t * 1.7f));
                    w.quadraticTo (f * 70.0f, 0.0f, f * 74.0f, 24.0f);
                    w.quadraticTo (f * 52.0f, 14.0f, f * 48.0f, 40.0f);
                    w.quadraticTo (f * 32.0f, 26.0f, f * 24.0f, 44.0f);
                    w.closeSubPath();
                    shape (w, dark);
                }
            }
            shape (body, dark.withAlpha (alpha * (cr == 6 ? 0.7f : 1.0f)));
            {
                juce::Graphics::ScopedSaveState clip (g);
                g.reduceClipRegion (body, juce::AffineTransform());
                for (const auto& h : hatch)
                {
                    const float j = std::sin (t * 2.4f + h[3]) * (0.4f + 2.2f * level);
                    const float len = h[2] * (0.55f + 0.9f * level + 0.25f * std::sin (t * 1.3f + h[3]));
                    g.setColour (P.accent.withAlpha ((0.28f + 0.5f * level) * alpha));
                    g.drawLine (h[0] + j, h[1], h[0] + j * 0.4f, h[1] + len, 1.0f);
                }
            }
            if (cr == 6)   // a wraith has no feet: its hem frays away
            {
                for (int i = 0; i < 9; ++i)
                {
                    const float x = -48.0f + 12.0f * (float) i;
                    g.setColour (P.accent.withAlpha (0.18f * alpha));
                    g.drawLine (x, 84.0f, x + 5.0f * std::sin (t * 2.0f + (float) i), 100.0f + 6.0f * (float) (i % 3), 1.0f);
                }
            }
        }

        // ---- what grows on the head, behind it ----
        switch (cr)
        {
            case 0:   // a pointed hood
            {
                juce::Path hood;
                hood.startNewSubPath (-33.0f, -26.0f);
                hood.quadraticTo (-30.0f, -62.0f, 0.0f, -108.0f);
                hood.quadraticTo (30.0f, -62.0f, 33.0f, -26.0f);
                hood.closeSubPath();
                shape (hood, dark);
                break;
            }
            case 2:   // long ears
                tri (-20.0f, -58.0f, -76.0f, -84.0f + 4.0f * std::sin (t * 2.2f), -22.0f, -76.0f, dark, rim);
                tri (20.0f, -58.0f, 76.0f, -84.0f + 4.0f * std::sin (t * 2.4f), 22.0f, -76.0f, dark, rim);
                break;
            case 4:   // one big horn
            {
                juce::Path horn;
                horn.startNewSubPath (-8.0f, -76.0f);
                horn.quadraticTo (-6.0f, -112.0f, 16.0f, -124.0f);
                horn.quadraticTo (5.0f, -98.0f, 9.0f, -76.0f);
                horn.closeSubPath();
                shape (horn, bone.withAlpha (0.8f * alpha));
                break;
            }
            case 5:   // two swept horns
                for (int side = -1; side <= 1; side += 2)
                {
                    const float f = (float) side;
                    juce::Path horn;
                    horn.startNewSubPath (f * 12.0f, -76.0f);
                    horn.quadraticTo (f * 46.0f, -96.0f, f * 36.0f, -130.0f);
                    horn.quadraticTo (f * 26.0f, -98.0f, f * 6.0f, -80.0f);
                    horn.closeSubPath();
                    shape (horn, dark);
                }
                break;
            case 6:   // a tattered hood
            {
                juce::Path hood;
                hood.startNewSubPath (-36.0f, -20.0f);
                hood.quadraticTo (-34.0f, -70.0f, 0.0f, -104.0f);
                hood.quadraticTo (34.0f, -70.0f, 36.0f, -20.0f);
                for (int i = 0; i < 6; ++i) hood.lineTo (30.0f - 12.0f * (float) i, -20.0f + ((i % 2) ? 8.0f : -2.0f) + 3.0f * std::sin (t * 2.0f + (float) i));
                hood.closeSubPath();
                shape (hood, dark.withAlpha (alpha * 0.85f));
                break;
            }
            case 7:   // pointed ears
                tri (-20.0f, -70.0f, -34.0f, -112.0f, -2.0f, -80.0f, dark, rim);
                tri (20.0f, -70.0f, 34.0f, -112.0f, 2.0f, -80.0f, dark, rim);
                break;
            case 8:   // a crest of spikes and two swept horns
                tri (-14.0f, -78.0f, -10.0f, -110.0f, -2.0f, -80.0f, dark, rim);
                tri (-3.0f, -80.0f, 2.0f, -122.0f, 9.0f, -80.0f, dark, rim);
                tri (8.0f, -79.0f, 16.0f, -108.0f, 18.0f, -76.0f, dark, rim);
                tri (-22.0f, -66.0f, -58.0f, -96.0f, -26.0f, -82.0f, bone.withAlpha (0.7f * alpha), rim);
                tri (22.0f, -66.0f, 58.0f, -96.0f, 26.0f, -82.0f, bone.withAlpha (0.7f * alpha), rim);
                break;
            case 9:   // short horns
                tri (-18.0f, -74.0f, -30.0f, -102.0f, -6.0f, -80.0f, dark, rim);
                tri (18.0f, -74.0f, 30.0f, -102.0f, 6.0f, -80.0f, dark, rim);
                break;
            default: break;
        }

        // ---- the head ----
        g.setColour (dark);
        g.fillEllipse (-25.0f, -82.0f, 50.0f, 58.0f);
        g.setColour (rim);
        g.drawEllipse (-25.0f, -82.0f, 50.0f, 58.0f, 1.1f);

        // ---- in front of the face ----
        switch (cr)
        {
            case 0:   // brim like a hat, the eye under it
            {
                g.setColour (dark); g.fillEllipse (-44.0f, -64.0f, 88.0f, 13.0f);
                g.setColour (rim); g.drawEllipse (-44.0f, -64.0f, 88.0f, 13.0f, 1.1f);
                break;
            }
            case 1:   // heavy brow and tusks
                g.setColour (dark); g.fillEllipse (-32.0f, -64.0f, 64.0f, 13.0f);
                g.setColour (rim); g.drawEllipse (-32.0f, -64.0f, 64.0f, 13.0f, 1.1f);
                tri (-12.0f, -36.0f, -18.0f, -50.0f, -6.0f, -46.0f, bone, rim);
                tri (12.0f, -36.0f, 18.0f, -50.0f, 6.0f, -46.0f, bone, rim);
                break;
            case 3:   // tusks and a stripe of hair
                tri (-13.0f, -32.0f, -21.0f, -56.0f, -5.0f, -46.0f, bone, rim);
                tri (13.0f, -32.0f, 21.0f, -56.0f, 5.0f, -46.0f, bone, rim);
                g.setColour (rim); g.fillRect (-3.0f, -86.0f, 6.0f, 14.0f);
                break;
            case 4:   // a flat brow
                g.setColour (rim); g.drawLine (-22.0f, -63.0f, 22.0f, -61.0f, 2.2f);
                break;
            case 7:   // muzzle and fangs
                g.setColour (dark); g.fillEllipse (-16.0f, -48.0f, 32.0f, 22.0f);
                g.setColour (rim); g.drawEllipse (-16.0f, -48.0f, 32.0f, 22.0f, 1.1f);
                tri (-8.0f, -32.0f, -5.0f, -22.0f, -2.0f, -32.0f, bone, rim);
                tri (8.0f, -32.0f, 5.0f, -22.0f, 2.0f, -32.0f, bone, rim);
                break;
            case 2:   // a sharp nose
                tri (-4.0f, -52.0f, 0.0f, -36.0f, 4.0f, -52.0f, dark, rim);
                break;
            default: break;
        }

        const float ew = (cr == 6 ? 34.0f : (cr == 2 ? 28.0f : 30.0f));
        drawEyeShape (g, { 0.0f, -57.0f }, ew, open, P.accent.withAlpha (alpha), glowA * alpha);
    }
}

juce::AudioProcessorEditor* OnoTraits::createEditor (sk::SkProcessorBase& p)
{
    onoPalette();
    return sk::rite::makeEditor<OnoEditor> (static_cast<OnoProcessor&> (p));
}

//==============================================================================
// the geometry the stage draws and the mouse tests share
namespace
{
    // the ten creatures stand on 300 degrees of the ring, leaving the bottom clear for the takes and the name
    juce::Point<float> sigilPos (int i) { return sk::rite::onCircle (sk::rite::Stage::centre(), 164.0f, kTwoPi * (210.0f + 300.0f * (float) i / (float) (kCreatures - 1)) / 360.0f); }
    juce::Rectangle<float> chipRect (int i) { return { 10.0f + 84.0f * (float) i, 394.0f, 80.0f, 24.0f }; }
    juce::Rectangle<float> cardRect (int i) { return { 196.0f + 32.0f * (float) (i % 4), 262.0f + 42.0f * (float) (i / 4), 28.0f, 28.0f }; }
    juce::Rectangle<float> pillRect (int i) { return { 12.0f + 80.0f * (float) i, 8.0f, 76.0f, 20.0f }; }
}

OnoStage::OnoStage (OnoProcessor& p, TakeSet& s) : Stage (p), typed (p), set (s)
{
    juce::Random rnd (2024);
    for (int i = 0; i < 160; ++i)
        hatch.push_back ({ (rnd.nextFloat() - 0.5f) * 112.0f, -30.0f + rnd.nextFloat() * 118.0f, 5.0f + rnd.nextFloat() * 11.0f, rnd.nextFloat() * kTwoPi });
    for (int i = 0; i < 84; ++i)
        runes.push_back ({ rnd.nextFloat() * kTwoPi, 112.0f + rnd.nextFloat() * 30.0f, 2.5f + rnd.nextFloat() * 6.0f, rnd.nextFloat() * kTwoPi, rnd.nextInt (3) });
}

bool OnoStage::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
    return false;
}

void OnoStage::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f)) { if (onFile) onFile (juce::File (f)); return; }
}

int OnoStage::hitTest (juce::Point<float> p) const
{
    for (int i = 0; i < 2; ++i) if (pillRect (i).contains (p)) return 300 + i;
    for (int i = 0; i < kSounds; ++i) if (chipRect (i).contains (p)) return 100 + i;
    for (int i = 0; i < kMaxTakes; ++i) if (cardRect (i).contains (p)) return 200 + i;
    for (int i = 0; i < kCreatures; ++i) if (p.getDistanceFrom (sigilPos (i)) < 18.0f) return i;
    if (p.getDistanceFrom (centre()) < 96.0f) return 400;
    return -1;
}

void OnoStage::stageMove (juce::Point<float> p)
{
    const int h = hitTest (p);
    if (h != hover) { hover = h; setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); }
}

void OnoStage::stageDown (juce::Point<float> p, const juce::MouseEvent&)
{
    const int h = hitTest (p);
    if (h < 0) return;
    if (h < 100) setParam (pCreature, (float) h);
    else if (h < 200) setParam (pSound, (float) (h - 100));
    else if (h < 300)
    {
        lastTake = h - 200;
        if (onTake) onTake (lastTake);
    }
    else if (h < 400) setParam (pSource, (float) (h - 300));
    else if (onTake) onTake (lastTake);
}

void OnoStage::update (float dt)
{
    if (typed.copyView (view)) haveView = true;
    levelSm += (view.level - levelSm) * (view.level > levelSm ? 0.55f : 0.12f);
    for (size_t i = 0; i < scopeSm.size(); ++i) scopeSm[i] += (view.scope[i] - scopeSm[i]) * 0.5f;
    infos = set.infos();

    const int cr = juce::jlimit (0, kCreatures - 1, juce::roundToInt (param (pCreature)));
    if (cr != lastCreature) { lastCreature = cr; morph = 0.0f; }
    morph = juce::jmin (1.0f, morph + dt * 2.6f);
    const float eyeTarget = 0.28f + 0.72f * juce::jlimit (0.0f, 1.0f, levelSm * 1.6f) + (set.busy() ? 0.18f * (0.5f + 0.5f * std::sin ((float) time * 6.0f)) : 0.0f);
    eye += (eyeTarget - eye) * 0.3f;
    if (set.busy()) busyAngle += dt * 4.5f;

    static juce::Random rnd (91);
    const auto c = centre();
    if (levelSm > 0.04f && rnd.nextFloat() < 0.2f + 0.8f * levelSm)
    {
        const float a = rnd.nextFloat() * kTwoPi;
        const auto q = sk::rite::onCircle ({ c.x, c.y - 12.0f }, 14.0f + rnd.nextFloat() * 40.0f, a);
        embers.push_back ({ q.x, q.y, (rnd.nextFloat() - 0.5f) * 0.7f, -0.4f - rnd.nextFloat() * 0.9f, 1.0f });
    }
    for (auto& e : embers) { e.x += e.vx; e.y += e.vy; e.vx += (rnd.nextFloat() - 0.5f) * 0.08f; e.life -= dt * 0.9f; }
    embers.erase (std::remove_if (embers.begin(), embers.end(), [] (const Ember& e) { return e.life <= 0.0f; }), embers.end());
    if (embers.size() > 140) embers.erase (embers.begin(), embers.begin() + 30);
}

void OnoStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = sk::rite::cardOrPal();
    const auto c = centre();
    const float t = (float) time;
    const int cr = juce::jlimit (0, kCreatures - 1, juce::roundToInt (param (pCreature)));
    const int snd = juce::jlimit (0, kSounds - 1, juce::roundToInt (param (pSound)));
    const int src = juce::jlimit (0, 1, juce::roundToInt (param (pSource)));
    const float lv = juce::jlimit (0.0f, 1.0f, levelSm);

    // the sigil circle behind it all: a faint pentagram and an inner ring, lit by the sound
    {
        g.setColour (P.line.withAlpha (0.6f));
        g.drawEllipse (c.x - 108.0f, c.y - 108.0f, 216.0f, 216.0f, 1.0f);
        g.setColour (P.accent.withAlpha (0.08f + 0.25f * lv));
        for (int i = 0; i < 5; ++i)
        {
            const auto a = onCircle (c, 92.0f, t * 0.04f + kTwoPi * (float) i / 5.0f);
            const auto b = onCircle (c, 92.0f, t * 0.04f + kTwoPi * (float) ((i + 2) % 5) / 5.0f);
            g.drawLine (a.x, a.y, b.x, b.y, 1.0f);
        }
    }

    // runes: a burst of dashes that wakes up with the sound
    for (const auto& r : runes)
    {
        const float a = r.a + t * 0.03f * (r.kind == 1 ? -1.0f : 1.0f);
        const float len = r.len * (0.35f + 1.6f * lv) * (0.7f + 0.3f * std::sin (t * 1.5f + r.ph));
        const auto p0 = onCircle (c, r.r, a);
        const float ang = r.kind == 2 ? a + kPi * 0.5f : a;
        const auto p1 = juce::Point<float> (p0.x + std::sin (ang) * len, p0.y - std::cos (ang) * len);
        g.setColour (P.accent.withAlpha (0.10f + 0.42f * lv * (0.5f + 0.5f * std::sin (t * 2.0f + r.ph))));
        g.drawLine (p0.x, p0.y, p1.x, p1.y, 1.1f);
    }

    // the creature in the middle
    {
        const float k = 0.92f + 0.08f * morph;
        const float shake = (1.0f - morph) * 3.0f * std::sin (t * 40.0f);
        glow (g, { c.x, c.y - 24.0f }, 110.0f, P.glow, 0.10f + 0.22f * lv);
        drawFigure (g, cr, { c.x + shake, c.y + 14.0f }, 0.92f * k, true, eye, 0.35f + 0.7f * lv, lv, t,
                    [this]
                    {
                        static std::vector<std::array<float, 4>> v;
                        if (v.empty()) for (const auto& h : hatch) v.push_back ({ h.x, h.y, h.len, h.ph });
                        return v;
                    }(), morph);
    }

    // the live output: a wavy ring around it, like the logo
    {
        juce::Path ring;
        const int n = ono::Dsp::kScope;
        const float R = 108.0f;
        for (int i = 0; i <= n; ++i)
        {
            const int j = i % n;
            const float a = kTwoPi * (float) j / (float) n;
            const float idle = 1.2f * std::sin (a * 7.0f + t * 1.1f) + 0.8f * std::sin (a * 13.0f - t * 1.7f);
            const float w = scopeSm[(size_t) j] * 20.0f * std::cos ((float) j * 1.9f + t * 5.0f);
            const auto p = onCircle (c, R + idle * (0.4f + 0.2f * (1.0f - lv)) + w, a);
            if (i == 0) ring.startNewSubPath (p); else ring.lineTo (p);
        }
        ring.closeSubPath();
        g.setColour (P.accent.withAlpha (0.18f + 0.2f * lv));
        g.strokePath (ring, juce::PathStrokeType (5.0f));
        g.setColour (P.glow.withAlpha (0.85f));
        g.strokePath (ring, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved));
    }

    // playhead around the ring
    if (view.playing)
    {
        const auto tip = onCircle (c, 108.0f, kTwoPi * juce::jlimit (0.0f, 1.0f, view.pos));
        glow (g, tip, 14.0f, P.glow, 0.9f);
        g.setColour (P.accent2);
        g.fillEllipse (tip.x - 3.0f, tip.y - 3.0f, 6.0f, 6.0f);
    }
    if (set.busy())
    {
        arc (g, c, 118.0f, busyAngle, busyAngle + 1.3f, P.accent2.withAlpha (0.9f), 2.0f);
        arc (g, c, 118.0f, busyAngle + kPi, busyAngle + kPi + 0.5f, P.accent.withAlpha (0.8f), 2.0f);
    }

    // embers
    for (const auto& e : embers)
    {
        g.setColour (P.glow.withAlpha (0.8f * e.life));
        g.fillRect (e.x - 1.0f, e.y - 1.0f, 2.0f, 2.0f);
    }

    // the ten creatures on the ring
    for (int i = 0; i < kCreatures; ++i)
    {
        const auto p = sigilPos (i);
        const bool sel = i == cr, hov = hover == i;
        if (sel) glow (g, p, 26.0f, P.glow, 0.45f + 0.4f * lv);
        g.setColour (P.bg);
        g.fillEllipse (p.x - 16.0f, p.y - 16.0f, 32.0f, 32.0f);
        g.setColour (sel ? P.accent : (hov ? P.accent2.withAlpha (0.8f) : P.line));
        g.drawEllipse (p.x - 16.0f, p.y - 16.0f, 32.0f, 32.0f, sel ? 1.8f : 1.1f);
        {
            juce::Graphics::ScopedSaveState clip (g);
            juce::Path circ;
            circ.addEllipse (p.x - 15.0f, p.y - 15.0f, 30.0f, 30.0f);
            g.reduceClipRegion (circ, juce::AffineTransform());
            drawFigure (g, i, { p.x, p.y + 15.0f }, 0.27f, false, sel ? 0.4f + 0.6f * lv : 0.35f, sel ? 0.2f : 0.0f, 0.0f, t, {}, sel ? 1.0f : (hov ? 0.9f : 0.6f));
        }
    }

    const auto& Q = sk::rite::pal();   // the name, the sounds and the source stand on the window, not on the stage's dark disc
    // who and what
    g.setColour (Q.ink);
    g.setFont (cinzel (19.0f).withExtraKerningFactor (0.14f));
    const int shown = (hover >= 0 && hover < 100) ? hover : cr;
    g.drawText (juce::String (kCreatureNames[shown]).toUpperCase(), juce::Rectangle<float> (c.x - 120.0f, 348.0f, 240.0f, 22.0f), juce::Justification::centred, false);
    g.setColour (Q.bg.withAlpha (0.9f));
    grimoire::fillBox (g, c.x - 128.0f, 370.0f, 256.0f, 14.0f, 3.0f);
    g.setColour (Q.dim);
    g.setFont (mono (9.5f));
    g.drawText ((juce::String (kSoundNames[snd]) + "  -  " + kSoundBlurb[snd]).toUpperCase(), juce::Rectangle<float> (c.x - 130.0f, 370.0f, 260.0f, 14.0f), juce::Justification::centred, false);

    // the takes
    const int want = juce::jlimit (1, kMaxTakes, juce::roundToInt (param (pTakes)));
    for (int i = 0; i < kMaxTakes; ++i)
    {
        const auto r = cardRect (i);
        const bool have = i < (int) infos.size() && infos[(size_t) i].have;
        const bool active = view.playing && view.playSlot == i + 1;
        const bool hov = hover == 200 + i;
        g.setColour (P.bg.withAlpha (0.92f));
        grimoire::fillBox (g, r, 3.0f);
        if (have)
        {
            const auto& inf = infos[(size_t) i];
            if (active)
            {
                g.setColour (P.accent.withAlpha (0.28f));
                grimoire::fillBox (g, r.withWidth (r.getWidth() * juce::jlimit (0.02f, 1.0f, view.pos)), 3.0f);
            }
            g.setColour (active ? P.accent2 : P.accent.withAlpha (hov ? 1.0f : 0.8f));
            for (int k = 0; k < 14; ++k)
            {
                const float v = juce::jmax (inf.peaks[(size_t) (2 * k)], inf.peaks[(size_t) (2 * k + 1)]);
                const float h = 2.0f + v * (r.getHeight() - 6.0f);
                g.fillRect (r.getX() + 2.0f + 1.8f * (float) k, r.getCentreY() - h * 0.5f, 1.2f, h);
            }
            g.setColour (P.dim);
            g.setFont (mono (8.0f, 0.0f));
            g.drawText (juce::String (inf.seconds, 1) + "s", r.translated (-2.0f, 30.0f).withHeight (10.0f).withWidth (r.getWidth() + 4.0f), juce::Justification::centred, false);
        }
        else if (i < want)
        {
            g.setColour (P.line.withAlpha (0.5f + 0.4f * std::sin (t * 3.0f + (float) i * 0.6f)));
            g.fillRect (r.getX() + 6.0f, r.getCentreY() - 0.5f, r.getWidth() - 12.0f, 1.0f);
        }
        g.setColour (active ? P.accent2 : (hov ? P.accent : (i < want ? P.line.brighter (0.2f) : P.line.withAlpha (0.4f))));
        grimoire::drawBox (g, r, 3.0f, active ? 1.6f : 1.0f);
    }

    // the six sounds
    for (int i = 0; i < kSounds; ++i)
    {
        const auto r = chipRect (i);
        const bool sel = i == snd, hov = hover == 100 + i;
        if (sel)
        {
            glow (g, r.getCentre(), 40.0f, P.glow, 0.18f + 0.25f * lv);
            g.setColour (Q.accent.withAlpha (0.22f));
            grimoire::fillBox (g, r, 4.0f);
        }
        else { g.setColour (Q.bg.withAlpha (0.7f)); grimoire::fillBox (g, r, 4.0f); }
        g.setColour (sel ? Q.accent : (hov ? Q.accent2.withAlpha (0.7f) : Q.line));
        grimoire::drawBox (g, r, 4.0f, sel ? 1.6f : 1.0f);
        g.setColour (sel ? Q.ink : (hov ? Q.accent2 : Q.dim));
        g.setFont (cinzel (8.5f));
        g.drawFittedText (juce::String (kSoundNames[i]).toUpperCase(), r.reduced (3.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.75f);
    }

    // the source switch
    for (int i = 0; i < 2; ++i)
    {
        const auto r = pillRect (i);
        const bool sel = i == src, hov = hover == 300 + i;
        g.setColour (sel ? Q.accent.withAlpha (0.25f) : Q.bg.withAlpha (0.7f));
        grimoire::fillBox (g, r, 3.0f);
        g.setColour (sel ? Q.accent : (hov ? Q.accent2.withAlpha (0.7f) : Q.line));
        grimoire::drawBox (g, r, 3.0f, sel ? 1.5f : 1.0f);
        g.setColour (sel ? Q.ink : Q.dim);
        g.setFont (cinzel (8.5f).withExtraKerningFactor (0.08f));
        g.drawText (i == 0 ? "AUTO VOICE" : "YOUR VOICE", r, juce::Justification::centred, false);
    }
    if (src == 1 && ! set.hasSound())
    {
        g.setColour (Q.accent2.withAlpha (0.6f + 0.4f * std::sin (t * 3.0f)));
        g.setFont (mono (9.0f));
        g.drawText ("ARM INPUT OR DROP A SOUND", juce::Rectangle<float> (12.0f, 30.0f, 200.0f, 12.0f), juce::Justification::centredLeft, false);
    }

    if (view.recording)
        arc (g, c, 124.0f, 0.0f, kTwoPi * juce::jlimit (0.02f, 1.0f, view.recProgress), P.accent2, 2.5f);
    else if (view.armed)
    {
        g.setColour (P.accent.withAlpha (0.4f + 0.4f * std::sin (t * 4.0f)));
        g.drawEllipse (c.x - 124.0f, c.y - 124.0f, 248.0f, 248.0f, 1.6f);
    }
    if (dropping)
    {
        g.setColour (P.accent.withAlpha (0.16f));
        g.fillEllipse (c.x - 150.0f, c.y - 150.0f, 300.0f, 300.0f);
        g.setColour (P.accent2);
        g.setFont (cinzel (13.0f).withExtraKerningFactor (0.2f));
        g.drawText ("DROP A SOUND TO BE RE-SPOKEN", juce::Rectangle<float> (c.x - 150.0f, c.y - 10.0f, 300.0f, 20.0f), juce::Justification::centred, false);
    }
}

//==============================================================================
TakeSet::TakeSet (OnoProcessor& p) : proc (p)
{
    batch = (int) proc.state->state.getProperty ("batch", 0);
    refresh();
}

TakeSet::~TakeSet()
{
    renderer.stop();
    const juce::ScopedLock sl (session->lock);
    for (auto& path : session->written)
        if (! session->kept.contains (path)) juce::File (path).deleteFile();
}

void TakeSet::refresh()
{
    std::vector<float> a, m;
    proc.readMemory (a, m);
    hasOwn = m.size() >= 5 && m[2] > 0.0f;
    secs = hasOwn && m[0] > 0.0f ? m[2] / m[0] : 0.0;
    // a cheap fingerprint of your performance, so our own writes of the takes never look like a change
    juce::uint64 h = 1469598103934665603ull;
    if (hasOwn)
    {
        const int len = (int) m[2];
        auto mixIn = [&h] (juce::uint64 v) { h ^= v; h *= 1099511628211ull; };
        mixIn ((juce::uint64) len);
        const int step = juce::jmax (1, len / 256);
        for (int i = 0; i < len && (size_t) i < a.size(); i += step) { float f = a[(size_t) i]; juce::uint32 u; std::memcpy (&u, &f, 4); mixIn (u); }
    }
    srcStamp = h;
}

juce::String TakeSet::soundName() const
{
    const auto n = proc.state->state.getProperty ("soundName", "").toString();
    return hasOwn ? (n.isNotEmpty() ? n : juce::String ("Your performance")) : juce::String();
}

void TakeSet::captured()
{
    proc.state->state.setProperty ("soundName", "Recorded from input", nullptr);
    refresh();
    dirty = true;
    pendingPlay = true;
}

bool TakeSet::load (const juce::File& f, juce::String& error)
{
    if (! sk::render::loadFileToSlot (proc, f, 0, ono::Dsp::kMaxSeconds, error, true)) return false;
    proc.state->state.setProperty ("soundName", f.getFileNameWithoutExtension(), nullptr);
    refresh();
    dirty = true;
    pendingPlay = true;
    return true;
}

void TakeSet::forget()
{
    sk::render::setMemorySlot (proc, 0, {}, proc.engineSampleRate(), 0.0f);
    proc.state->state.setProperty ("soundName", "", nullptr);
    refresh();
    dirty = true;
}

void TakeSet::browse (std::function<void (const juce::String&)> done)
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a sound", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this, done] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f == juce::File()) return;
            juce::String err;
            load (f, err);
            if (done) done (err);
        });
}

void TakeSet::summon()
{
    ++batch;
    proc.state->state.setProperty ("batch", batch, nullptr);
    dirty = true;
    quiet = 99;
    pendingPlay = true;
}

std::vector<juce::File> TakeSet::files() const
{
    const juce::ScopedLock sl (session->lock);
    return session->latest;
}

std::vector<TakeInfo> TakeSet::infos() const
{
    const juce::ScopedLock sl (session->lock);
    return session->infos;
}

void TakeSet::keep (const std::vector<juce::File>& f)
{
    const juce::ScopedLock sl (session->lock);
    for (auto& x : f) session->kept.addIfNotAlreadyThere (x.getFullPathName());
}

// What a render depends on. 'look' covers the things that change the character (creature, sound, source):
// a change there plays the first take when it is ready.
juce::uint64 TakeSet::hash (juce::uint64& look) const
{
    juce::uint64 h = 1469598103934665603ull;
    auto mixIn = [&h] (const void* data, size_t n)
    {
        auto* b = static_cast<const unsigned char*> (data);
        for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ull; }
    };
    for (int i = 0; i < proc.numParams(); ++i)
    {
        if (i == pOutput || i == pCeiling) continue;   // level only: no new render
        const float v = proc.getParam (i);
        mixIn (&v, sizeof v);
    }
    const unsigned int sd = proc.currentSeed();
    mixIn (&sd, sizeof sd);
    mixIn (&batch, sizeof batch);
    const double r = proc.engineSampleRate();
    mixIn (&r, sizeof r);
    if (proc.getParam (pSource) > 0.5f) mixIn (&srcStamp, sizeof srcStamp);
    juce::uint64 l = 1469598103934665603ull;
    for (int i : { (int) pCreature, (int) pSound, (int) pSource })
    {
        const float v = proc.getParam (i);
        l = (l ^ (juce::uint64) (v + 0.5f)) * 1099511628211ull;
    }
    look = l;
    return h;
}

Params TakeSet::currentParams (OnoProcessor& p)
{
    Params q;
    q.creature = juce::roundToInt (p.getParam (pCreature));
    q.sound = juce::roundToInt (p.getParam (pSound));
    q.source = juce::roundToInt (p.getParam (pSource));
    q.takes = juce::roundToInt (p.getParam (pTakes));
    q.size = p.getParam (pSize);
    q.pitch = p.getParam (pPitch);
    q.spread = p.getParam (pSpread);
    q.length = p.getParam (pLength);
    q.rasp = p.getParam (pRasp);
    q.breath = p.getParam (pBreath);
    q.body = p.getParam (pBody);
    q.variation = p.getParam (pVariation);
    return q;
}

void TakeSet::poll (int memVersion)
{
    if (memVersion != lastMem)
    {
        lastMem = memVersion;
        const auto before = srcStamp;
        refresh();
        if (srcStamp != before) dirty = true;
    }
    juce::uint64 look = 0;
    const auto h = hash (look);
    if (h != lastHash)
    {
        if (lastHash != 0 && look != lookHash) pendingPlay = true;
        lastHash = h; lookHash = look;
        dirty = true; quiet = 0;
    }
    else ++quiet;
    if (dirty && quiet > 3)   // a moment after the last change
    {
        dirty = false;
        request();
    }
}

namespace
{
    bool writeMono (const juce::File& f, const std::vector<float>& x, double sr)
    {
        f.getParentDirectory().createDirectory();
        f.deleteFile();
        std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
        if (os == nullptr) return false;
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), sr, 1, 24, {}, 0));
        if (w == nullptr) return false;
        os.release();   // the writer owns the stream now
        const float* chans[1] = { x.data() };
        return w->writeFromFloatArrays (chans, 1, (int) x.size());
    }
}

void TakeSet::request()
{
    std::vector<float> a, m;
    proc.readMemory (a, m);
    const Params prm = currentParams (proc);
    const bool haveSrc = m.size() >= 5 && m[2] > 0.0f;
    std::vector<float> srcAudio;
    float srcPeak = 0.0f, srcFlag = 0.0f;
    if (haveSrc)
    {
        const size_t len = juce::jmin ((size_t) m[2], a.size());
        srcAudio.assign (a.begin(), a.begin() + (long) len);
        srcPeak = m[3]; srcFlag = m[4];
    }
    if (prm.source == 1 && srcAudio.empty()) return;   // nothing to re-speak yet
    const unsigned int sd = proc.currentSeed() ^ ((unsigned int) batch * 2654435761u);
    const double rate = proc.engineSampleRate() > 1000.0 ? proc.engineSampleRate() : 48000.0;
    const auto folder = sk::render::renderFolder ("ONO");
    const auto base = juce::File::createLegalFileName ("ONO - " + juce::String (kCreatureNames[juce::jlimit (0, kCreatures - 1, prm.creature)])
                                                       + " " + kSoundNames[juce::jlimit (0, kSounds - 1, prm.sound)]
                                                       + " - " + juce::Time::getCurrentTime().formatted ("%H%M%S") + "-" + juce::String (++renderCount));
    auto sess = session;
    auto* procPtr = &proc;
    renderer.request ([prm, srcAudio, srcPeak, srcFlag, sd, rate, folder, base, sess, procPtr] (juce::File& out, const std::atomic<bool>& cancel)
    {
        std::vector<Take> takes;
        if (! renderTakes (prm, srcAudio.empty() ? nullptr : srcAudio.data(), (int) srcAudio.size(), rate, sd, takes, &cancel)) return false;

        std::vector<juce::File> files;
        std::vector<TakeInfo> infos;
        for (size_t i = 0; i < takes.size(); ++i)
        {
            TakeInfo inf;
            inf.have = true;
            inf.seconds = takes[i].seconds;
            inf.f0 = takes[i].f0;
            const size_t n = takes[i].audio.size();
            for (size_t b = 0; b < inf.peaks.size(); ++b)
            {
                float pk = 0.0f;
                const size_t s0 = n * b / inf.peaks.size(), s1 = juce::jmax (s0 + 1, n * (b + 1) / inf.peaks.size());
                for (size_t k = s0; k < s1 && k < n; ++k) pk = juce::jmax (pk, std::abs (takes[i].audio[k]));
                inf.peaks[b] = pk;
            }
            infos.push_back (inf);
            files.push_back (folder.getChildFile (base + " - take " + juce::String ((int) i + 1) + " - " + juce::String (takes[i].seconds, 1) + "s.wav"));
            if (! writeMono (files.back(), takes[i].audio, rate)) return false;
        }

        // into the engine's memory: your performance (slot 0) and the takes, so they can be auditioned and saved
        {
            std::vector<float> na = srcAudio, nm { (float) rate, (float) ono::Dsp::SLOTS };
            nm.push_back ((float) srcAudio.size()); nm.push_back (srcAudio.empty() ? 0.0f : srcPeak); nm.push_back (srcAudio.empty() ? 0.0f : srcFlag);
            for (int s = 0; s < kMaxTakes; ++s)
            {
                if ((size_t) s < takes.size())
                {
                    float pk = 0.0f;
                    for (float v : takes[(size_t) s].audio) pk = juce::jmax (pk, std::abs (v));
                    nm.push_back ((float) takes[(size_t) s].audio.size()); nm.push_back (pk); nm.push_back (1.0f);
                    na.insert (na.end(), takes[(size_t) s].audio.begin(), takes[(size_t) s].audio.end());
                }
                else { nm.push_back (0.0f); nm.push_back (0.0f); nm.push_back (0.0f); }
            }
            procPtr->loadMemory (std::move (na), std::move (nm));
        }

        out = files.empty() ? juce::File() : files[0];
        const juce::ScopedLock sl (sess->lock);
        for (auto& f : files) sess->written.add (f.getFullPathName());
        sess->latest = files;
        sess->infos = infos;
        // while open, keep only the newest few sets that never went to the DAW
        while (sess->written.size() > kMaxTakes * 3)
        {
            const auto old = sess->written[0];
            if (! sess->kept.contains (old)) juce::File (old).deleteFile();
            sess->written.remove (0);
        }
        return true;
    });
}

//==============================================================================
OnoEditor::OnoEditor (OnoProcessor& p)
    : Editor (p, []
      {
          sk::rite::Spec s { "ONO", kAbout, drawMark };
          s.sub = "creature voices for games";
          return s;
      }()), typed (p), set (p), stage (p, set)
{
    setStage (stage);
    sk::rite::dialsOnCard() = true;
    enableLightMode (onoPalette);   // the Light mode row, first in the settings

    // six dials in the corners: left Size, Pitch, Spread; right Length, Rasp, Body
    node (pSize, "Size", 305.0f, 226.0f);
    node (pPitch, "Pitch", 270.0f, 236.0f);
    node (pSpread, "Spread", 235.0f, 226.0f);
    node (pLength, "Length", 55.0f, 226.0f);
    node (pRasp, "Rasp", 90.0f, 236.0f);
    node (pBody, "Body", 125.0f, 226.0f);

    summonButton = button ("SUMMON", [this] { set.summon(); });
    summonButton->setTooltip ("Render a fresh batch of takes for this creature and sound, and play the first.");
    armButton = button ("ARM INPUT", [this] { typed.sendCommand (cmdArm); });
    armButton->setTooltip ("Arm, then grunt or play something on the track: it is recorded as your performance and the creature re-speaks it. Click again to cancel.");

    chip.readyText = "DRAG THE TAKES";
    chip.busyText = "SUMMONING...";
    chip.files = [this] { return set.files(); };
    chip.busy = [this] { return set.busy(); };
    chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    chip.setTooltip ("Drag every take as a mono 24-bit WAV into your DAW or game project. Right-click to save copies.");
    setDragSet (chip);

    stage.onTake = [this] (int i) { typed.sendCommand (cmdTake0 + i); };
    stage.onFile = [this] (const juce::File& f)
    {
        juce::String err;
        if (set.load (f, err)) { setChoice (pSource, 1); msg = "Re-speaking: " + f.getFileNameWithoutExtension(); }
        else msg = err;
        msgTicks = 30;
    };

    setting (pTakes, "Takes");
    setting (pBreath, "Breath");
    setting (pVariation, "Variation");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    outputSettings();
    settingButton ("LOAD FILE", [this]
    {
        set.browse ([this] (const juce::String& e)
        {
            if (e.isNotEmpty()) { msg = e; msgTicks = 30; }
            else setChoice (pSource, 1);
        });
    });
    settingButton ("FORGET VOICE", [this] { set.forget(); });
}

void OnoEditor::setChoice (int param, int v)
{
    const auto& in = typed.info (param);
    if (auto* ptr = typed.state->getParameter (in.id))
    {
        ptr->beginChangeGesture();
        ptr->setValueNotifyingHost (ptr->convertTo0to1 ((float) v));
        ptr->endChangeGesture();
    }
}

void OnoEditor::tick()
{
    const auto& v = stage.view;
    if (stage.haveView)
    {
        set.poll (v.memVersion);
        if (lastCaptures >= 0 && v.captures != lastCaptures)
        {
            set.captured();
            setChoice (pSource, 1);
            msg = "Performance recorded";
            msgTicks = 30;
        }
        lastCaptures = v.captures;
        armButton->setToggleState (v.armed || v.recording, juce::dontSendNotification);
        armButton->setButtonText (v.recording ? "RECORDING" : (v.armed ? "ARMED..." : "ARM INPUT"));
        summonButton->busy = set.busy();
        const int done = set.doneCount();
        if (done != lastDone)
        {
            lastDone = done;
            if (set.wantsPlay()) typed.sendCommand (cmdTake0);
        }
    }
    if (msgTicks > 0) --msgTicks;
}

void OnoEditor::status (juce::String& s)
{
    if (msgTicks > 0 && msg.isNotEmpty()) { s = msg; return; }
    const bool user = juce::roundToInt (typed.getParam (pSource)) == 1;
    if (user && ! set.hasSound())
    {
        s = stage.view.recording ? juce::String ("Recording...") : (stage.view.armed ? juce::String ("Armed: grunt, or play something on the track") : juce::String ("Your voice: arm input, or drop a sound on the circle"));
        return;
    }
    const auto infos = set.infos();
    const juce::String who = juce::String (kCreatureNames[juce::jlimit (0, kCreatures - 1, juce::roundToInt (typed.getParam (pCreature)))]) + " "
                           + kSoundNames[juce::jlimit (0, kSounds - 1, juce::roundToInt (typed.getParam (pSound)))];
    if (set.busy()) { s = "Summoning " + who + "..."; return; }
    s = who + (user ? "  from " + set.soundName() : juce::String ("  (auto voice)")) + "   .   " + juce::String ((int) infos.size()) + " takes ready: click one to hear it";
}
