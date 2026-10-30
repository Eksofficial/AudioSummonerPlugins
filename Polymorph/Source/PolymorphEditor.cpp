#include "PolymorphEditor.h"

using namespace poly;
using sk::cantrip::rgb;

namespace
{
    void polyPalette()
    {
        auto& P = sk::cantrip::pal();
        P.panel = juce::Colour (0xff140d1b); P.edge = juce::Colour (0xff45275a); P.gold = juce::Colour (0xffd941a4);
        P.ink = juce::Colour (0xfff3ccf3); P.dim = juce::Colour (0xffa87a97); P.well = juce::Colour (0xff0b070f);
        P.btn = juce::Colour (0xffb82c8b); P.btnInk = juce::Colour (0xfffff3dc);
    }
}

juce::AudioProcessorEditor* PolymorphTraits::createEditor (sk::SkProcessorBase& p)
{
    polyPalette();
    return sk::cantrip::makeEditor<PolymorphEditor> (static_cast<PolymorphProcessor&> (p));
}

//==============================================================================
PolymorphPasture::PolymorphPasture (PolymorphProcessor& p) : Scene (p), typed (p)
{
    wizardSpr = sk::cantrip::makeSprite ({
        "...wwwww...", "..wwwwwww..", ".wwseseeww.", "wwssesesww.", "wwwwwwwww..", "wwswwwwsw..", ".wwwwwww...", "..kk...kk.."
    }, { { 'w', rgb (0x7e22ce) }, { 's', rgb (0xfed7aa) }, { 'e', rgb (0x3b0764) }, { 'k', rgb (0x1e1b4b) } });

    critterSpr[0] = sk::cantrip::makeSprite ({ // Sheep
        ".WWWW.", "WWWWWW", "W.ee.W", ".WWWW.", "kk..kk"
    }, { { 'W', rgb (0xf3f4f6) }, { 'e', rgb (0x1f2937) }, { 'k', rgb (0x374151) } });

    critterSpr[1] = sk::cantrip::makeSprite ({ // Frog
        "G.ee.G", "GGGGGG", "GGGGGG", "G....G"
    }, { { 'G', rgb (0x22c55e) }, { 'e', rgb (0x052e16) } });

    critterSpr[2] = sk::cantrip::makeSprite ({ // Chicken
        ".R....", "YYYY..", "Y.ee..", ".YYYY.", "..kk.."
    }, { { 'R', rgb (0xef4444) }, { 'Y', rgb (0xfbbf24) }, { 'e', rgb (0x78350f) }, { 'k', rgb (0xd97706) } });

    critterSpr[3] = sk::cantrip::makeSprite ({ // Snail
        "..BBB.", ".BBBBB", ".B.ee.", "yyyyyy"
    }, { { 'B', rgb (0x78350f) }, { 'e', rgb (0x451a03) }, { 'y', rgb (0xfef08a) } });

    critterSpr[4] = sk::cantrip::makeSprite ({ // Pig
        ".p..p.", "pppppp", "p.ee.p", "ppoppp", ".k..k."
    }, { { 'p', rgb (0xf472b6) }, { 'o', rgb (0xdb2777) }, { 'e', rgb (0x9d174d) }, { 'k', rgb (0xbe185d) } });

    critterSpr[5] = sk::cantrip::makeSprite ({ // Drake
        "..P..P", ".PPPPP", "P.ee.P", ".PPPP.", "..kk.."
    }, { { 'P', rgb (0xc084fc) }, { 'e', rgb (0x581c87) }, { 'k', rgb (0x7e22ce) } });

    wandBeamSpr = sk::cantrip::makeSprite ({ ".....", "..X..", ".XXX.", "..X..", "....." }, { { 'X', rgb (0xffd9f9) } });
    puffSpr = sk::cantrip::makeSprite ({ ".XXX.", "XXXXX", "XXXXX", ".XXX." }, { { 'X', rgb (0xd941a4) } });

    background.assign ((size_t) (W * H), 0u);
    juce::Random r (42);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            float v = r.nextFloat();
            background[(size_t) (y * W + x)] = rgb (v < 0.1f ? 0x1e1b4b : v < 0.8f ? 0x0f172a : 0x1e293b);
        }
    for (int i = 0; i < 60; ++i) // flowers
    {
        int x = r.nextInt (W), y = 20 + r.nextInt (H - 20);
        uint32_t c = rgb (r.nextBool() ? 0xd941a4 : 0x7e22ce);
        if (x < W - 1 && y < H - 1) { background[(size_t) (y * W + x)] = c; background[(size_t) ((y + 1) * W + x)] = rgb (0x166534); }
    }
}

void PolymorphPasture::update (float dt)
{
    typed.copyView (view);
    while ((int) critters.size() < Dsp::kMaxAnimals)
        critters.push_back ({ (float) (40 + rnd.nextInt (160)), (float) (40 + rnd.nextInt (60)), rnd.nextFloat() * 0.4f - 0.2f, rnd.nextFloat() * 0.2f - 0.1f, rnd.nextFloat() * 10.0f, 0, rnd.nextBool(), 0 });

    for (int i = 0; i < Dsp::kMaxAnimals; ++i)
    {
        auto& c = critters[(size_t) i];
        c.type = view.species[(size_t) i];
        c.bob = view.activity[(size_t) i];
        c.x += c.vx; c.y += c.vy;
        if (c.x < 35 || c.x > 210) { c.vx = -c.vx; c.flip = c.vx < 0; }
        if (c.y < 35 || c.y > 115) c.vy = -c.vy;
        if (c.poof > 0) c.poof -= dt * 2.0f;
    }

    for (auto& p : parts) { p.x += p.vx; p.y += p.vy; p.vy += 0.05f; p.life -= dt; }
    parts.erase (std::remove_if (parts.begin(), parts.end(), [](const Particle& p) { return p.life <= 0; }), parts.end());
    
    if (rnd.nextFloat() < 0.1f) // floating motes
        parts.push_back ({ (float) rnd.nextInt (W), (float) H, rnd.nextFloat() * 0.2f - 0.1f, -rnd.nextFloat() * 0.5f - 0.2f, 2.0f + rnd.nextFloat() * 2.0f, rgb (0xffd9f9) });
}

void PolymorphPasture::render (sk::cantrip::Pix& px)
{
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            px.set (x, y, background[(size_t) (y * W + x)]);
    
    // Magical circle under wizard
    for (int i = 0; i < 360; i += 30)
    {
        float a = i * (sk::pi / 180.0f) + (float) time * 0.5f;
        px.set (18 + (int) (std::cos (a) * 12), 75 + (int) (std::sin (a) * 6), rgb (0xd941a4));
    }

    px.sprite (wizardSpr, 10, 60);
    
    for (int i = 0; i < view.menagerie; ++i)
    {
        const auto& c = critters[(size_t) i];
        int y = (int) c.y - (int) (c.bob * 6.0f);
        px.sprite (critterSpr[(size_t) c.type], (int) c.x, y, c.flip);
        if (c.poof > 0) px.spriteScaled (puffSpr, (int) c.x, y, 2);
    }

    for (const auto& p : parts) px.set ((int) p.x, (int) p.y, p.c);
}

void PolymorphPasture::sceneDown (juce::Point<float> p, const juce::MouseEvent& e)
{
    juce::ignoreUnused (e);
    for (int i = 0; i < view.menagerie; ++i)
    {
        if (std::hypot (critters[(size_t) i].x - p.x, critters[(size_t) i].y - p.y) < 15.0f)
        {
            critters[(size_t) i].poof = 1.0f;
            for (int k = 0; k < 10; ++k)
                parts.push_back ({ critters[(size_t) i].x, critters[(size_t) i].y, rnd.nextFloat() * 2.0f - 1.0f, rnd.nextFloat() * -2.0f, 0.5f + rnd.nextFloat() * 0.5f, rgb (0xd941a4) });
            typed.postEvent (evZap, (float) i);
            break;
        }
    }
}

//==============================================================================
PolymorphEditor::PolymorphEditor (PolymorphProcessor& p)
    : Editor (p, { "POLYMORPH", sk::ui::Emblem::hat, "One flick of the wand, and your track gets shaped by the vocal formants and tape-sludges of the creatures currently grazing in the paddock. Click an animal to ZAP it into a new species." }),
      typed (p), pasture (p)
{
    setScene (pasture);
    bar (pMenagerie, "MENAGERIE");
    bar (pVocalize, "VOCALIZE");
    bar (pMutate, "MUTATE");
    
    button ("WAND BACKFIRE", [this] { typed.sendCommand (cmdBackfire); });
    
    setting (pDry, "Dry mix");
    setting (pSqueakMode, "Rubber Squeak");
    outputSettings();
}

void PolymorphEditor::footer (juce::String& left, juce::String& right)
{
    poly::Dsp::View v;
    if (typed.copyView (v))
    {
        left = "Pasture: " + juce::String (v.menagerie) + " species";
        right = "Zaps: " + juce::String (v.zaps) + " | Backfires: " + juce::String (v.backfires);
    }
}
