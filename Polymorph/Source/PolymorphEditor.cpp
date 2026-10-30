#include "PolymorphEditor.h"

using namespace poly;
using sk::cantrip::rgb;

namespace
{
    void polymorphPalette()
    {
        auto& P = sk::cantrip::pal();
        P.panel = juce::Colour (0xff19121a);
        P.edge = juce::Colour (0xff5a2745);
        P.gold = juce::Colour (0xffe879f9);
        P.ink = juce::Colour (0xfff5e6fa);
        P.dim = juce::Colour (0xffa87aa0);
        P.well = juce::Colour (0xff0f070e);
        P.btn = juce::Colour (0xff9333ea);
        P.btnInk = juce::Colour (0xffffffff);
    }
}

juce::AudioProcessorEditor* PolymorphTraits::createEditor (sk::SkProcessorBase& p)
{
    polymorphPalette();
    return sk::cantrip::makeEditor<PolymorphEditor> (static_cast<PolymorphProcessor&> (p));
}

PolymorphPasture::PolymorphPasture (PolymorphProcessor& p) : Scene (p), typed (p)
{
    // Wizard sprite
    wizardSpr = sk::cantrip::makeSprite ({
        "....PPP....",
        "...PPPPP...",
        "....sss....",
        "...PPPPP...",
        "..PPssPPP..",
        "..PPssPPP..",
        ".PPPPPPPPP.",
        "....k.k...."
    }, { { 'P', rgb (0x7e22ce) }, { 's', rgb (0xfed7aa) }, { 'k', rgb (0x3b0764) } });

    // Animal sprites
    critterSpr[0] = sk::cantrip::makeSprite ({ // Sheep
        ".WWWW.", "WWWWWW", "WWWWWW", ".k..k."
    }, { { 'W', rgb (0xf3f4f6) }, { 'k', rgb (0x1f2937) } });

    critterSpr[1] = sk::cantrip::makeSprite ({ // Frog
        ".G..G.", "GGGGGG", "GGGGGG", "G....G"
    }, { { 'G', rgb (0x22c55e) } });

    critterSpr[2] = sk::cantrip::makeSprite ({ // Chicken
        ".R....", "YYYY..", "YYYYY.", "..k..."
    }, { { 'R', rgb (0xef4444) }, { 'Y', rgb (0xfbbf24) }, { 'k', rgb (0xd97706) } });

    critterSpr[3] = sk::cantrip::makeSprite ({ // Snail
        "..BBB.", ".BBBBB", "yyyyy."
    }, { { 'B', rgb (0x78350f) }, { 'y', rgb (0xfef08a) } });

    critterSpr[4] = sk::cantrip::makeSprite ({ // Pig
        ".p..p.", "pppppp", "ppoppp", ".k..k."
    }, { { 'p', rgb (0xf472b6) }, { 'o', rgb (0xdb2777) }, { 'k', rgb (0x9d174d) } });

    critterSpr[5] = sk::cantrip::makeSprite ({ // Drake
        ".P..P.", "PPPPPP", ".PPPP.", "..k..."
    }, { { 'P', rgb (0xc084fc) }, { 'k', rgb (0x7e22ce) } });

    for (int i = 0; i < 12; ++i)
    {
        critters.push_back ({ (float) (40 + rnd.nextInt (160)), (float) (35 + rnd.nextInt (70)),
                              rnd.nextFloat() * 0.4f - 0.2f, rnd.nextFloat() * 0.2f - 0.1f,
                              rnd.nextFloat() * 10.0f, i % 6, 0 });
    }
}

void PolymorphPasture::update (float dt)
{
    juce::ignoreUnused (dt);
    typed.copyView (view);

    while ((int) critters.size() < view.menagerie)
        critters.push_back ({ (float) (40 + rnd.nextInt (160)), (float) (35 + rnd.nextInt (70)),
                              rnd.nextFloat() * 0.4f - 0.2f, rnd.nextFloat() * 0.2f - 0.1f,
                              rnd.nextFloat() * 10.0f, rnd.nextInt (6), 0 });
    while ((int) critters.size() > view.menagerie)
        critters.pop_back();

    for (auto& c : critters)
    {
        c.x += c.vx;
        c.y += c.vy;
        c.bob += 0.1f;
        if (c.x < 35 || c.x > 210) c.vx = -c.vx;
        if (c.y < 35 || c.y > 115) c.vy = -c.vy;
        if (c.poof > 0) c.poof -= 0.1f;
    }
}

void PolymorphPasture::render (sk::cantrip::Pix& px)
{
    // Pasture grass
    px.fill (rgb (0x172818));
    // Fence line
    for (int x = 0; x < 224; x += 28)
        px.rect (x, 26, 3, 10, rgb (0x452b1f));
    px.rect (0, 30, 224, 2, rgb (0x5c3a2a));

    // Wizard at left
    px.sprite (wizardSpr, 12, 60);

    // Wand glow
    px.rect (24, 62, 3, 3, rgb (0xe879f9));

    // Critters
    for (const auto& c : critters)
    {
        int yOff = (int) (std::sin (c.bob) * 1.5f);
        if (c.type >= 0 && c.type < 6)
            px.sprite (critterSpr[(size_t) c.type], (int) c.x, (int) c.y + yOff);
    }
}

void PolymorphPasture::sceneDown (juce::Point<float> p, const juce::MouseEvent& e)
{
    juce::ignoreUnused (e);
    // Find clicked critter and polymorph it
    for (size_t i = 0; i < critters.size(); ++i)
    {
        if (std::hypot (critters[i].x - p.x, critters[i].y - p.y) < 18.0f)
        {
            critters[i].type = (critters[i].type + 1 + rnd.nextInt (5)) % 6;
            critters[i].poof = 1.0f;
            typed.postEvent (evZap, (float) i);
            break;
        }
    }
}

//==============================================================================
PolymorphEditor::PolymorphEditor (PolymorphProcessor& p)
    : Editor (p, sk::cantrip::Spec { "POLYMORPH", sk::ui::Emblem::hat, "A magical zoo where your track turns into animals." }),
      typed (p), pasture (p)
{
    setScene (pasture);
}

void PolymorphEditor::footer (juce::String& left, juce::String& right)
{
    Editor::footer (left, right);
    poly::Dsp::View v;
    if (typed.copyView (v))
    {
        left = "Menagerie: " + juce::String (v.menagerie) + " animals";
        right = "Zaps: " + juce::String (v.zaps) + " | Backfires: " + juce::String (v.backfires);
    }
}
