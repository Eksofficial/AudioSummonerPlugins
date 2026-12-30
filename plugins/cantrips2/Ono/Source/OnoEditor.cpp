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
        "Demon, Wraith, Beast, Dragon, Gargoyle, Elf, Dwarf, Critter) and what it does underneath (Spawn, Hit, Death, Attack Light, Attack Strong, Idle, Talk). "
        "A moment later you have a set of takes, each a different length and pitch. Click a take to hear it; drag the whole set out of the chip "
        "into your DAW or game project.\n\n"
        "YOUR VOICE sounds the most real. Press ARM INPUT and grunt, shout or growl up to eight times, or drop files on the circle. Pause for "
        "a moment and the creature answers. Every take is built from one of your grunts, so eight different grunts give eight different takes. "
        "Record close and dry: a room or a noise becomes part of the creature. Right-click one of the eight marks to remove that grunt.\n\n"
        "AUTO VOICE needs no recording: a simulated throat performs the sound. RETRO is the voice of the first Ono, for low-poly and retro games; "
        "older sessions open with it on.\n\n"
        "TALK makes it speak a language that never was: its own, or another one with the arrows under its name. With YOUR VOICE, press ARM INPUT and say "
        "one line: every take shuffles your syllables, gives them the language's vowels and hisses and speaks them with the creature's throat, so nobody hears "
        "your words. AUTO VOICE makes up a line by itself. RETRO is the voice of Tongues. Lilt is how much of the melody is kept, Mumble slurs the syllables, and Chirp turns "
        "each one into a short blip, like the babble of a cosy game. Your line and your grunts are kept side by side.\n\n"
        "The dials set Size (bigger = longer throat, lower voice), Pitch, Pitch Spread (how far apart the takes are), Length, Rasp (the growl) and Body. "
        "The settings drawer holds Breath, Variation and the number of Takes. SUMMON renders a fresh batch.\n\n"
        "Under the hood your grunt stays your recording: it is played through a longer throat, lowered cycle by cycle and gated by a second pair of "
        "folds, while a simulated throat follows it underneath and carries on where it ends.";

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
        static const float sx[kCreatures] = { 1.0f, 1.28f, 0.82f, 1.12f, 1.38f, 1.05f, 0.95f, 1.0f, 1.32f, 1.12f, 0.88f, 1.10f, 0.95f };
        static const float sy[kCreatures] = { 1.0f, 0.96f, 0.80f, 0.98f, 1.04f, 1.02f, 1.05f, 0.92f, 1.0f, 0.95f, 1.0f, 0.88f, 0.85f };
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
            case 10:   // an elf: long hair, slim ears that point up
            {
                juce::Path hair;
                hair.startNewSubPath (-24.0f, -64.0f);
                hair.quadraticTo (0.0f, -104.0f, 24.0f, -64.0f);
                hair.quadraticTo (34.0f, -30.0f, 27.0f, -4.0f);
                hair.lineTo (-27.0f, -4.0f);
                hair.quadraticTo (-34.0f, -30.0f, -24.0f, -64.0f);
                hair.closeSubPath();
                shape (hair, dark);
                tri (-21.0f, -48.0f, -47.0f, -92.0f, -23.0f, -66.0f, dark, rim);
                tri (21.0f, -48.0f, 47.0f, -92.0f, 23.0f, -66.0f, dark, rim);
                break;
            }
            case 12:   // a critter: big round ears
                for (int side = -1; side <= 1; side += 2)
                {
                    const float x = (float) side * 25.0f, y = -88.0f + 2.0f * std::sin (t * 2.6f + (float) side);
                    g.setColour (dark); g.fillEllipse (x - 17.0f, y - 17.0f, 34.0f, 34.0f);
                    g.setColour (rim); g.drawEllipse (x - 17.0f, y - 17.0f, 34.0f, 34.0f, 1.1f);
                    g.drawEllipse (x - 9.0f, y - 9.0f, 18.0f, 18.0f, 0.8f);
                }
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
            case 10:   // a circlet
                g.setColour (bone); g.drawLine (-19.0f, -71.0f, 0.0f, -67.0f, 1.4f); g.drawLine (19.0f, -71.0f, 0.0f, -67.0f, 1.4f);
                tri (0.0f, -63.0f, -3.0f, -68.0f, 3.0f, -68.0f, bone, rim);
                break;
            case 11:   // a dwarf: helmet and a plaited beard
            {
                juce::Path beard;
                beard.startNewSubPath (-25.0f, -48.0f);
                beard.quadraticTo (-34.0f, -14.0f, -12.0f, 4.0f); beard.lineTo (-6.0f, -6.0f); beard.lineTo (0.0f, 14.0f); beard.lineTo (6.0f, -6.0f); beard.lineTo (12.0f, 4.0f);
                beard.quadraticTo (34.0f, -14.0f, 25.0f, -48.0f);
                beard.quadraticTo (0.0f, -34.0f, -25.0f, -48.0f);
                beard.closeSubPath();
                shape (beard, juce::Colour (0xff2a120a).withAlpha (alpha));
                for (int q = -2; q <= 2; ++q) g.drawLine ((float) q * 8.0f, -38.0f, (float) q * 4.5f, -10.0f, 0.9f);
                juce::Path helm;
                helm.startNewSubPath (-28.0f, -62.0f); helm.quadraticTo (-24.0f, -94.0f, 0.0f, -96.0f); helm.quadraticTo (24.0f, -94.0f, 28.0f, -62.0f); helm.closeSubPath();
                shape (helm, dark);
                g.setColour (bone); g.fillRect (-29.0f, -66.0f, 58.0f, 3.6f); g.fillRect (-2.0f, -96.0f, 4.0f, 32.0f);
                break;
            }
            case 12:   // a button nose and whiskers
                g.setColour (bone); g.fillEllipse (-3.5f, -45.0f, 7.0f, 5.0f);
                for (int side = -1; side <= 1; side += 2) for (int q = 0; q < 2; ++q) g.drawLine ((float) side * 9.0f, -42.0f + 3.0f * (float) q, (float) side * 24.0f, -45.0f + 8.0f * (float) q, 0.8f);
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
    juce::Point<float> sigilPos (int who) { static const int at[kCreatures] = { 0, 1, 2, 5, 6, 7, 8, 9, 11, 12, 3, 4, 10 }; const int i = at[who]; return sk::rite::onCircle (sk::rite::Stage::centre(), 164.0f, kTwoPi * (210.0f + 300.0f * (float) i / (float) (kCreatures - 1)) / 360.0f); }
    juce::Rectangle<float> chipRect (int i)
    {
        static const float w[kDoes] = { 58.0f, 48.0f, 58.0f, 84.0f, 94.0f, 50.0f, 84.0f };
        float x = 11.0f; for (int q = 0; q < i; ++q) x += w[q] + 4.0f;
        return { x, 394.0f, w[i], 24.0f };
    }
    juce::Rectangle<float> tongueRect (int i) { return i == 0 ? juce::Rectangle<float> (124.0f, 368.0f, 22.0f, 19.0f) : juce::Rectangle<float> (358.0f, 368.0f, 22.0f, 19.0f); }
    juce::Rectangle<float> cardRect (int i) { return { 196.0f + 32.0f * (float) (i % 4), 262.0f + 42.0f * (float) (i / 4), 28.0f, 28.0f }; }
    juce::Rectangle<float> pillRect (int i) { return i < 2 ? juce::Rectangle<float> (12.0f + 80.0f * (float) i, 8.0f, 76.0f, 20.0f) : juce::Rectangle<float> (172.0f, 8.0f, 42.0f, 20.0f); }
    // one mark per grunt, under the switch
    juce::Point<float> markPos (int i) { return { 18.0f + 10.0f * (float) i, 37.0f }; }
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
        if (sk::render::isAudioFile (f)) { if (onFiles) onFiles (files); return; }
}

int OnoStage::hitTest (juce::Point<float> p) const
{
    for (int i = 0; i < 3; ++i) if (pillRect (i).contains (p)) return 300 + i;
    if (set.grunts() > 0 && param (pSource) > 0.5f && param (pRetro) < 0.5f && ! set.talking())
        for (int i = 0; i < kMaxGrunts; ++i) if (p.getDistanceFrom (markPos (i)) < 5.0f) return 500 + i;
    for (int i = 0; i < kDoes; ++i) if (chipRect (i).contains (p)) return 100 + i;
    if (juce::roundToInt (param (pSound)) == kTalk) for (int i = 0; i < 2; ++i) if (tongueRect (i).contains (p)) return 600 + i;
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

void OnoStage::stageDown (juce::Point<float> p, const juce::MouseEvent& e)
{
    const int h = hitTest (p);
    if (h < 0) return;
    if (h >= 600)
    {
        const int n = kTongues + 1;
        setParam (pTongue, (float) ((juce::roundToInt (param (pTongue)) + (h == 600 ? n - 1 : 1)) % n));
        return;
    }
    if (h >= 500)
    {
        if (e.mods.isPopupMenu() && onForget && h - 500 < set.grunts()) onForget (h - 500);
        return;
    }
    if (h < 100) setParam (pCreature, (float) h);
    else if (h < 200) setParam (pSound, (float) (h - 100));
    else if (h < 300)
    {
        lastTake = h - 200;
        if (onTake) onTake (lastTake);
    }
    else if (h == 302) setParam (pRetro, param (pRetro) > 0.5f ? 0.0f : 1.0f);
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

bool OnoStage::runeShows (juce::Point<float> p) const
{
    return juce::roundToInt (param (pSound)) != kTalk || p.y < 350.0f || std::abs (p.x - kCx) > 136.0f;
}

void OnoStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = sk::rite::cardOrPal();
    const auto c = centre();
    const float t = (float) time;
    const int cr = juce::jlimit (0, kCreatures - 1, juce::roundToInt (param (pCreature)));
    const int snd = juce::jlimit (0, kDoes - 1, juce::roundToInt (param (pSound)));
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
    const bool talk = snd == kTalk;
    if (! talk)
    {
        grimoire::fillBox (g, c.x - 128.0f, 370.0f, 256.0f, 14.0f, 3.0f);
        g.setColour (Q.dim);
        g.setFont (mono (9.5f));
        g.drawText ((juce::String (kSoundNames[snd]) + "  -  " + kSoundBlurb[snd]).toUpperCase(), juce::Rectangle<float> (c.x - 130.0f, 370.0f, 260.0f, 14.0f), juce::Justification::centred, false);
    }
    else   // which tongue: the creature's own, or another
    {
        static const char* const blurb[kTongues] = { "soft, open, flowing", "low, round, guttural", "harsh, flat, barked", "high, nasal, quick", "slow, vast, hissing", "whispered, hollow", "tiny, bright, bubbly" };
        const int pick = juce::jlimit (0, kTongues, juce::roundToInt (param (pTongue))), tg = pick == 0 ? kOwnTongue[cr] : pick - 1;
        const juce::Rectangle<float> bar (c.x - 128.0f, 368.0f, 256.0f, 19.0f);
        grimoire::fillBox (g, bar, 3.0f);
        g.setColour (Q.line); grimoire::drawBox (g, bar, 3.0f, 1.0f);
        for (int i = 0; i < 2; ++i)
        {
            const auto r = tongueRect (i); const float x = r.getCentreX(), y = r.getCentreY(), d = i == 0 ? -2.6f : 2.6f;
            juce::Path a; a.startNewSubPath (x - d, y - 4.0f); a.lineTo (x + d, y); a.lineTo (x - d, y + 4.0f);
            g.setColour (hover == 600 + i ? Q.accent2 : Q.ink); g.strokePath (a, juce::PathStrokeType (1.3f));
        }
        juce::AttributedString s; s.setJustification (juce::Justification::centred); s.setWordWrap (juce::AttributedString::none);
        s.append (("Speaks " + juce::String (kTongueNames[tg + 1])).toUpperCase(), cinzel (10.0f).withExtraKerningFactor (0.06f), Q.ink);
        s.append (juce::String ("   ") + (pick == 0 ? "its own tongue" : blurb[tg]), mono (9.0f), Q.dim);
        s.draw (g, bar.reduced (22.0f, 0.0f));
    }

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
            if (inf.grunt >= 0)   // which grunt it was built from
            {
                g.setColour (P.bg.withAlpha (0.85f));
                g.fillRect (r.getX() + 1.5f, r.getY() + 1.5f, 7.0f, 8.5f);
                g.setColour (active ? P.accent2 : P.ink.withAlpha (0.85f));
                g.drawText (juce::String (inf.grunt + 1), juce::Rectangle<float> (r.getX() + 1.5f, r.getY() + 1.0f, 7.0f, 9.0f), juce::Justification::centred, false);
                g.setColour (P.dim);
            }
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

    // the six sounds, and TALK
    for (int i = 0; i < kDoes; ++i)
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
    const bool retro = param (pRetro) > 0.5f;
    for (int i = 0; i < 3; ++i)
    {
        const auto r = pillRect (i);
        const bool sel = i == 2 ? retro : i == src, hov = hover == 300 + i;
        g.setColour (sel ? Q.accent.withAlpha (0.25f) : Q.bg.withAlpha (0.7f));
        grimoire::fillBox (g, r, 3.0f);
        g.setColour (sel ? Q.accent : (hov ? Q.accent2.withAlpha (0.7f) : Q.line));
        grimoire::drawBox (g, r, 3.0f, sel ? 1.5f : 1.0f);
        g.setColour (sel ? Q.ink : Q.dim);
        g.setFont (cinzel (i == 2 ? 7.8f : 8.5f).withExtraKerningFactor (i == 2 ? 0.04f : 0.08f));
        g.drawText (i == 0 ? "AUTO VOICE" : (i == 1 ? "YOUR VOICE" : "RETRO"), r, juce::Justification::centred, false);
    }
    if (src == 1 && ! (talk ? set.hasLine() : set.hasSound()))
    {
        g.setColour (Q.accent2.withAlpha (0.6f + 0.4f * std::sin (t * 3.0f)));
        g.setFont (mono (9.0f));
        g.drawText (talk ? "ARM INPUT AND SPEAK" : "ARM INPUT OR DROP A SOUND", juce::Rectangle<float> (12.0f, 30.0f, 200.0f, 12.0f), juce::Justification::centredLeft, false);
    }
    else if (src == 1 && talk)   // your line
    {
        g.setColour (Q.accent);
        const auto& pk = set.linePeaks();
        for (size_t i = 0; i < pk.size(); ++i) { const float h = 0.8f + 5.7f * std::sqrt (pk[i]); g.fillRect (14.0f + 2.4f * (float) i, 37.0f - h, 1.3f, 2.0f * h); }
        g.setColour (Q.dim); g.setFont (mono (8.5f));
        g.drawText (juce::String (view.lineSeconds, 1) + " s", juce::Rectangle<float> (134.0f, 31.0f, 100.0f, 12.0f), juce::Justification::centredLeft, false);
    }
    else if (src == 1 && ! retro)   // the grunts you have, and the room left
    {
        const int have = set.grunts();
        for (int i = 0; i < kMaxGrunts; ++i)
        {
            const auto c0 = markPos (i);
            const float q = hover == 500 + i && i < have ? 4.4f : 3.4f;
            juce::Path d;
            d.startNewSubPath (c0.x, c0.y - q); d.lineTo (c0.x + q, c0.y); d.lineTo (c0.x, c0.y + q); d.lineTo (c0.x - q, c0.y); d.closeSubPath();
            if (i < have) { g.setColour (hover == 500 + i ? Q.accent2 : Q.accent); g.fillPath (d); }
            g.setColour (i < have ? Q.accent : Q.dim.withAlpha (i == have && view.more ? 0.5f + 0.5f * std::sin (t * 5.0f) : 0.55f));
            g.strokePath (d, juce::PathStrokeType (0.9f));
        }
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
        g.drawText ((talk ? "DROP YOUR LINE" : "DROP YOUR GRUNTS"), juce::Rectangle<float> (c.x - 150.0f, c.y - 10.0f, 300.0f, 20.0f), juce::Justification::centred, false);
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

std::pair<size_t, size_t> TakeSet::slotOf (const std::vector<float>& a, const std::vector<float>& m, int slot)
{
    if (m.size() < 2 || slot >= (int) m[1] || m.size() < 2 + (size_t) (slot + 1) * 3) return { 0, 0 };   // (a session from before Talk has no such slot)
    size_t from = 0;
    for (int s = 0; s < slot; ++s) from += (size_t) juce::jmax (0.0f, m[(size_t) (2 + s * 3)]);
    const size_t n = (size_t) juce::jmax (0.0f, m[(size_t) (2 + slot * 3)]);
    return from + n <= a.size() ? std::pair<size_t, size_t> { from, n } : std::pair<size_t, size_t> { 0, 0 };
}

void TakeSet::refresh()
{
    std::vector<float> a, m;
    proc.readLatestMemory (a, m);
    const double rate = ! m.empty() ? (double) m[0] : 0.0;
    // a cheap fingerprint of a recording, so our own writes of the takes never look like a change
    auto stamp = [&a] (std::pair<size_t, size_t> r)
    {
        juce::uint64 h = 1469598103934665603ull;
        if (r.second == 0) return h;
        auto mixIn = [&h] (juce::uint64 v) { h ^= v; h *= 1099511628211ull; };
        mixIn ((juce::uint64) r.second);
        for (size_t i = 0; i < r.second; i += juce::jmax ((size_t) 1, r.second / 256)) { juce::uint32 u; std::memcpy (&u, &a[r.first + i], 4); mixIn (u); }
        return h;
    };
    const auto mine = slotOf (a, m, 0), line = slotOf (a, m, ono::Dsp::LINE);
    hasOwn = mine.second > 0;
    secs = hasOwn && rate > 0.0 ? (double) mine.second / rate : 0.0;
    gruntCount = 0;
    if (hasOwn && rate > 1000.0)
    {
        Grunt g[kMaxGrunts];
        gruntCount = splitGrunts (a.data(), (int) mine.second, rate, g);
    }
    srcStamp = stamp (mine);
    ownLine = line.second > 0;
    if (const auto now = stamp (line); now != lineStamp || linePk.empty())
    {
        lineStamp = now;
        linePk.assign (48, 0.0f);
        float top = 1.0e-6f;
        for (size_t b = 0; b < linePk.size() && ownLine; ++b)
        {
            for (size_t i = line.second * b / linePk.size(); i < line.second * (b + 1) / linePk.size(); ++i) linePk[b] = juce::jmax (linePk[b], std::abs (a[line.first + i]));
            top = juce::jmax (top, linePk[b]);
        }
        for (float& v : linePk) v /= top;
    }
}

juce::String TakeSet::soundName() const
{
    if (talking())
    {
        const auto n = proc.state->state.getProperty ("lineName", "").toString();
        return ownLine ? (n.isNotEmpty() ? n : juce::String ("your line")) : juce::String();
    }
    const auto n = proc.state->state.getProperty ("soundName", "").toString();
    return hasOwn ? (n.isNotEmpty() ? n : juce::String ("Your performance")) : juce::String();
}

void TakeSet::captured()
{
    if (talking()) proc.state->state.setProperty ("lineName", "your line", nullptr);
    else proc.state->state.setProperty ("soundName", "Recorded from input", nullptr);
    refresh();
    dirty = true;
    pendingPlay = true;
}

int TakeSet::load (const juce::StringArray& files, juce::String& error)
{
    if (talking())   // one line: the first file that can be read
    {
        for (const auto& path : files)
        {
            const juce::File f (path);
            if (! sk::render::isAudioFile (path) || ! sk::render::loadFileToSlot (proc, f, ono::Dsp::LINE, ono::Dsp::kMaxSeconds, error, true)) continue;
            error.clear();
            proc.state->state.setProperty ("lineName", f.getFileNameWithoutExtension(), nullptr);
            refresh();
            dirty = true;
            pendingPlay = true;
            return 1;
        }
        if (error.isEmpty()) error = "That file isn't an audio format I can read.";
        return 0;
    }
    const bool retro = proc.getParam (pRetro) > 0.5f;
    const double rate = proc.engineSampleRate() > 1000.0 ? proc.engineSampleRate() : 48000.0;
    const size_t cap = (size_t) (ono::Dsp::kMaxSeconds * rate), gap = (size_t) (0.3 * rate);

    // the grunts that are here already, then the new ones (Retro: only the first file, in place of what was there)
    std::vector<std::vector<float>> all;
    if (! retro)
    {
        std::vector<float> a, m;
        proc.readLatestMemory (a, m);
        if (m.size() >= 5 && m[2] > 0.0f)
        {
            Grunt g[kMaxGrunts];
            const int c = splitGrunts (a.data(), (int) juce::jmin ((size_t) m[2], a.size()), (double) m[0], g);
            for (int i = 0; i < c; ++i) all.emplace_back (a.begin() + g[i].start, a.begin() + g[i].end);
        }
    }
    int kept = 0;
    juce::String last;
    for (const auto& path : files)
    {
        const juce::File f (path);
        if (! sk::render::isAudioFile (path)) continue;
        if (retro)
        {
            if (! sk::render::loadFileToSlot (proc, f, 0, ono::Dsp::kMaxSeconds, error, true)) return 0;
            last = f.getFileNameWithoutExtension(); kept = 1;
            break;
        }
        std::vector<float> fa, fm;
        if (! sk::render::loadPacked (f, ono::Dsp::kMaxSeconds, fa, fm, error, true)) continue;
        const double ratio = (double) fm[0] / rate;
        std::vector<float> x ((size_t) ((double) fa.size() / ratio));
        sk::resampleSinc (fa.data(), (int) fa.size(), ratio, x.data(), (int) x.size());
        Grunt g[kMaxGrunts];
        const int c = splitGrunts (x.data(), (int) x.size(), rate, g);
        if (c == 0) { error = "Nothing in that file is long enough to be a grunt."; continue; }
        for (int i = 0; i < c; ++i)
        {
            std::vector<float> one (x.begin() + g[i].start, x.begin() + g[i].end);
            float pk = 1.0e-5f;
            for (float v : one) pk = juce::jmax (pk, std::abs (v));
            for (float& v : one) v *= 0.8f / pk;
            all.push_back (std::move (one));
            ++kept;
        }
        last = f.getFileNameWithoutExtension();
    }
    if (kept == 0) { if (error.isEmpty()) error = "That file isn't an audio format I can read."; return 0; }
    if (! retro)
    {
        // full: the oldest make room
        auto total = [&] { size_t n = 0; for (const auto& x : all) n += x.size() + gap; return n; };
        while (all.size() > (size_t) kMaxGrunts || (all.size() > 1 && total() > cap)) all.erase (all.begin());
        kept = juce::jmin (kept, (int) all.size());
        store (all, rate);
    }
    error.clear();
    proc.state->state.setProperty ("soundName", kept > 1 ? juce::String() : last, nullptr);
    refresh();
    dirty = true;
    pendingPlay = true;
    return kept;
}

// Puts the grunts into the engine's memory, with silence between them.
void TakeSet::store (const std::vector<std::vector<float>>& all, double rate)
{
    std::vector<float> x;
    float pk = 0.0f;
    for (const auto& one : all)
    {
        if (! x.empty()) x.insert (x.end(), (size_t) (0.3 * rate), 0.0f);
        x.insert (x.end(), one.begin(), one.end());
    }
    for (float v : x) pk = juce::jmax (pk, std::abs (v));
    sk::render::setMemorySlot (proc, 0, x, rate, pk);
}

void TakeSet::removeGrunt (int i)
{
    std::vector<float> a, m;
    proc.readLatestMemory (a, m);
    if (m.size() < 5 || m[2] <= 0.0f) return;
    Grunt g[kMaxGrunts];
    const int c = splitGrunts (a.data(), (int) juce::jmin ((size_t) m[2], a.size()), (double) m[0], g);
    if (i < 0 || i >= c) return;
    if (c == 1) { forget(); return; }
    std::vector<std::vector<float>> all;
    for (int k = 0; k < c; ++k) if (k != i) all.emplace_back (a.begin() + g[k].start, a.begin() + g[k].end);
    store (all, (double) m[0]);
    refresh();
    dirty = true;
}

void TakeSet::forget()
{
    const bool line = talking();
    sk::render::setMemorySlot (proc, line ? (int) ono::Dsp::LINE : 0, {}, proc.engineSampleRate(), 0.0f);
    proc.state->state.setProperty (line ? "lineName" : "soundName", "", nullptr);
    refresh();
    dirty = true;
}

void TakeSet::browse (std::function<void (const juce::String&)> done)
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a sound", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
        [this, done] (const juce::FileChooser& fc)
        {
            juce::StringArray picked;
            for (const auto& f : fc.getResults()) picked.add (f.getFullPathName());
            if (picked.isEmpty()) return;
            juce::String err;
            load (picked, err);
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
    const bool speaks = talking();
    for (int i = 0; i < proc.numParams(); ++i)
    {
        if (i == pOutput || i == pCeiling) continue;   // level only: no new render
        if (speaks ? (i == pSpread || i == pLength) : (i == pTongue || i == pLilt || i == pMumble || i == pChirp)) continue;   // not heard in this sound
        const float v = proc.getParam (i);
        mixIn (&v, sizeof v);
    }
    const unsigned int sd = proc.currentSeed();
    mixIn (&sd, sizeof sd);
    mixIn (&batch, sizeof batch);
    const double r = proc.engineSampleRate();
    mixIn (&r, sizeof r);
    if (proc.getParam (pSource) > 0.5f) mixIn (speaks ? &lineStamp : &srcStamp, sizeof srcStamp);
    juce::uint64 l = 1469598103934665603ull;
    for (int i : { (int) pCreature, (int) pSound, (int) pSource, (int) pRetro })
    {
        const float v = proc.getParam (i);
        l = (l ^ (juce::uint64) (v + 0.5f)) * 1099511628211ull;
    }
    if (speaks) l = (l ^ (juce::uint64) (proc.getParam (pTongue) + 0.5f)) * 1099511628211ull;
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

void TakeSet::poll (int memVersion, bool wait)
{
    if (memVersion != lastMem)
    {
        lastMem = memVersion;
        const auto before = srcStamp, lineBefore = lineStamp;
        refresh();
        if (talking() ? lineStamp != lineBefore : srcStamp != before) dirty = true;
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
    if (dirty && quiet > 3 && ! wait)   // a moment after the last change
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
    proc.readLatestMemory (a, m);
    const Params prm = currentParams (proc);
    const bool speaks = talking(), retro = proc.getParam (pRetro) > 0.5f;
    std::vector<float> srcAudio;
    if (const auto r = slotOf (a, m, speaks ? (int) ono::Dsp::LINE : 0); r.second > 0)
        srcAudio.assign (a.begin() + (long) r.first, a.begin() + (long) (r.first + r.second));
    if (prm.source == 1 && (srcAudio.empty() || (! speaks && ! retro && gruntCount == 0))) return;   // nothing to re-speak yet
    talk::Params tk;
    {
        const int own = kOwnTongue[juce::jlimit (0, kCreatures - 1, prm.creature)], pick = juce::roundToInt (proc.getParam (pTongue));
        tk.creature = prm.creature; tk.tongue = pick == 0 ? own : pick - 1; tk.source = prm.source; tk.takes = prm.takes; tk.retro = retro;
        tk.size = prm.size; tk.pitch = prm.pitch; tk.rasp = prm.rasp; tk.breath = prm.breath; tk.body = prm.body; tk.variation = prm.variation;
        tk.lilt = proc.getParam (pLilt); tk.mumble = proc.getParam (pMumble); tk.chirp = proc.getParam (pChirp);
    }
    if (! speaks && retro && gruntCount > 1)   // Ono 1 re-speaks one performance: the newest
    {
        Grunt g[kMaxGrunts];
        if (const int c = splitGrunts (srcAudio.data(), (int) srcAudio.size(), (double) m[0], g); c > 1)
            srcAudio = std::vector<float> (srcAudio.begin() + g[c - 1].start, srcAudio.begin() + g[c - 1].end);
    }
    const unsigned int sd = proc.currentSeed() ^ ((unsigned int) batch * 2654435761u);
    const double rate = proc.engineSampleRate() > 1000.0 ? proc.engineSampleRate() : 48000.0;
    const auto folder = sk::render::renderFolder ("ONO");
    const auto base = juce::File::createLegalFileName ("ONO - " + juce::String (kCreatureNames[juce::jlimit (0, kCreatures - 1, prm.creature)])
                                                       + " " + kSoundNames[juce::jlimit (0, kDoes - 1, prm.sound)] + (speaks ? " " + juce::String (kTongueNames[tk.tongue + 1]) : juce::String())
                                                       + " - " + juce::Time::getCurrentTime().formatted ("%H%M%S") + "-" + juce::String (++renderCount));
    auto sess = session;
    auto* procPtr = &proc;
    renderer.request ([prm, tk, speaks, srcAudio, retro, sd, rate, folder, base, sess, procPtr] (juce::File& out, const std::atomic<bool>& cancel)
    {
        std::vector<NewTake> takes;
        if (speaks)
        {
            if (! talk::renderTalk (tk, srcAudio.empty() ? nullptr : srcAudio.data(), (int) srcAudio.size(), rate, sd, takes, &cancel)) return false;
        }
        else if (retro)
        {
            std::vector<Take> old;
            if (! renderTakes (prm, srcAudio.empty() ? nullptr : srcAudio.data(), (int) srcAudio.size(), rate, sd, old, &cancel)) return false;
            for (auto& t : old) { NewTake n; static_cast<Take&> (n) = std::move (t); takes.push_back (std::move (n)); }
        }
        else if (! renderNewTakes (prm, srcAudio.empty() ? nullptr : srcAudio.data(), (int) srcAudio.size(), rate, sd, takes, &cancel)) return false;

        std::vector<juce::File> files;
        std::vector<TakeInfo> infos;
        for (size_t i = 0; i < takes.size(); ++i)
        {
            TakeInfo inf;
            inf.have = true;
            inf.seconds = takes[i].seconds;
            inf.f0 = takes[i].f0;
            inf.grunt = takes[i].grunt;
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
            // (your performance as it is now: you may have added a grunt while this was rendering)
            std::vector<float> la, lm, na, nm { (float) rate, (float) ono::Dsp::SLOTS };
            procPtr->readLatestMemory (la, lm);
            auto carry = [&] (int slot)   // your grunts and your line, as they are
            {
                const auto r = slotOf (la, lm, slot);
                na.insert (na.end(), la.begin() + (long) r.first, la.begin() + (long) (r.first + r.second));
                nm.push_back ((float) r.second);
                for (int q = 0; q < 2; ++q) nm.push_back (r.second > 0 ? lm[(size_t) (3 + slot * 3 + q)] : 0.0f);
            };
            if ((slotOf (la, lm, 0).second > 0 || slotOf (la, lm, ono::Dsp::LINE).second > 0) && std::abs ((double) lm[0] - rate) >= 1.0) return false;   // the session's rate changed under it: a new render is on its way
            carry (0);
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
            carry (ono::Dsp::LINE);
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
    nodeMap[pSize] = node (pSize, "Size", 305.0f, 226.0f);
    nodeMap[pPitch] = node (pPitch, "Pitch", 270.0f, 236.0f);
    nodeMap[pSpread] = node (pSpread, "Spread", 235.0f, 226.0f);
    nodeMap[pLength] = node (pLength, "Length", 55.0f, 226.0f);
    nodeMap[pRasp] = node (pRasp, "Rasp", 90.0f, 236.0f);
    nodeMap[pBody] = node (pBody, "Body", 125.0f, 226.0f);
    nodeMap[pLilt] = node (pLilt, "Lilt", 235.0f, 226.0f);
    nodeMap[pMumble] = node (pMumble, "Mumble", 55.0f, 226.0f);
    nodeMap[pChirp] = node (pChirp, "Chirp", 125.0f, 226.0f);

    summonButton = button ("SUMMON", [this] { set.summon(); });
    summonButton->setTooltip ("Render a fresh batch of takes for this creature and sound, and play the first.");
    armButton = button ("ARM INPUT", [this] { typed.sendCommand (cmdArm); });
    armButton->setTooltip ("Arm, then grunt up to eight times into the track, with a short pause between them. Stay quiet for a moment (or click again) and the creature answers. More grunts are added to the ones you have; a ninth takes the place of the oldest. With Talk chosen, say one line instead.");

    chip.readyText = "DRAG THE TAKES";
    chip.busyText = "SUMMONING...";
    chip.files = [this] { return set.files(); };
    chip.busy = [this] { return set.busy(); };
    chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    chip.setTooltip ("Drag every take as a mono 24-bit WAV into your DAW or game project. Right-click to save copies.");
    setDragSet (chip);

    stage.onTake = [this] (int i) { typed.sendCommand (cmdTake0 + i); };
    stage.onFiles = [this] (const juce::StringArray& f)
    {
        juce::String err;
        if (const int n = set.load (f, err); n > 0) { setChoice (pSource, 1); msg = set.talking() ? juce::String ("Your line is kept") : n == 1 ? juce::String ("1 grunt added") : juce::String (n) + " grunts added"; }
        else msg = err;
        msgTicks = 30;
    };
    stage.onForget = [this] (int i) { set.removeGrunt (i); msg = "Grunt " + juce::String (i + 1) + " removed"; msgTicks = 30; };

    setting (pTakes, "Takes");
    setting (pBreath, "Breath");
    setting (pVariation, "Variation");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    outputSettings();
    settingButton ("LOAD FILES", [this]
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
    {   // talking has three dials of its own, in the places of Spread, Length and Body
        const bool tk = juce::roundToInt (typed.getParam (pSound)) == kTalk;
        for (int q : { (int) pSpread, (int) pLength, (int) pBody }) nodeOf (q)->setVisible (! tk);
        for (int q : { (int) pLilt, (int) pMumble, (int) pChirp }) nodeOf (q)->setVisible (tk);
    }
    if (stage.haveView)
    {
        set.poll (v.memVersion, v.recording || v.more);
        if (lastCaptures >= 0 && v.captures != lastCaptures)
        {
            set.captured();
            setChoice (pSource, 1);
            msg = set.talking() ? juce::String ("Your line is kept") : v.grunts > 1 ? juce::String (v.grunts) + " grunts kept" : juce::String ("Performance recorded");
            msgTicks = 30;
        }
        lastCaptures = v.captures;
        armButton->setToggleState (v.armed || v.recording, juce::dontSendNotification);
        armButton->setButtonText (v.recording ? "RECORDING" : (v.more ? "GRUNT AGAIN..." : (v.armed ? "ARMED..." : "ARM INPUT")));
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
    if (set.talking())
    {
        const int cr = juce::jlimit (0, kCreatures - 1, juce::roundToInt (typed.getParam (pCreature))), pick = juce::roundToInt (typed.getParam (pTongue));
        const juce::String who = juce::String (kCreatureNames[cr]) + " in " + kTongueNames[pick == 0 ? kOwnTongue[cr] + 1 : juce::jlimit (1, kTongues, pick)];
        if (stage.view.recording) s = "Recording your line...";
        else if (user && ! set.hasLine()) s = stage.view.armed ? "Armed: say a line, or play one on the track" : "Your voice: arm input and say a line, or drop one on the circle";
        else if (set.busy()) s = who + " is finding the words...";
        else
        {
            const int n = (int) set.infos().size();
            s = who + (user ? " from " + set.soundName() : juce::String (" (auto voice)")) + "  " + juce::String::charToString (0x00b7) + "  " + juce::String (n) + (n == 1 ? " take ready" : " takes ready: click one to hear it");
        }
        return;
    }
    if (user && ! set.hasSound())
    {
        s = stage.view.recording ? juce::String ("Recording...") : (stage.view.armed ? juce::String ("Armed: grunt, or play something on the track") : juce::String ("Your voice: arm input, or drop a sound on the circle"));
        return;
    }
    const bool retro = typed.getParam (pRetro) > 0.5f;
    if (user && ! retro && set.grunts() == 0) { s = "Too short or too quiet to be a grunt: try again"; return; }
    if (user && ! retro && stage.view.more) { s = juce::String (set.grunts()) + (set.grunts() == 1 ? " grunt" : " grunts") + " kept. Another, or stay quiet and it answers"; return; }
    if (const int h = stage.hoveredGrunt(); h >= 0) { s = "Grunt " + juce::String (h + 1) + ": right-click to remove it"; return; }
    const auto infos = set.infos();
    const juce::String who = juce::String (kCreatureNames[juce::jlimit (0, kCreatures - 1, juce::roundToInt (typed.getParam (pCreature)))]) + " "
                           + kSoundNames[juce::jlimit (0, kDoes - 1, juce::roundToInt (typed.getParam (pSound)))];
    if (set.busy()) { s = "Summoning " + who + "..."; return; }
    s = who + (user ? (! retro && set.grunts() > 1 ? "  from " + juce::String (set.grunts()) + " grunts" : "  from " + set.soundName()) : juce::String ("  (auto voice)"))
      + (retro ? ", retro" : "") + "   .   " + juce::String ((int) infos.size()) + " takes ready: click one to hear it";
}
