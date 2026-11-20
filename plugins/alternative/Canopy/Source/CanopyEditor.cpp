#include "CanopyEditor.h"
#include <algorithm>
#include <cmath>

using namespace cny;

namespace
{
    // an old black card: pale leaf-green for text, a matte moss green for what is live and for the border
    const juce::Colour kMoss (0xff7b9a4a);

    void canopyPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff050704);
        P.panel = juce::Colour (0xff0d140b);
        P.line = juce::Colour (0xff3d5129);
        P.ink = juce::Colour (0xffe2ecd2);
        P.dim = juce::Colour (0xff8b9c76);
        P.accent = juce::Colour (0xff93b552);
        P.accent2 = juce::Colour (0xffe2ecd2);
        P.glow = juce::Colour (0xffb4d870);
    }

    // the little mark beside the title: a leaf
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        const float cx = r.getCentreX(), cy = r.getCentreY();
        juce::Path p;
        p.startNewSubPath (cx - 7.0f, cy + 6.0f);
        p.quadraticTo (cx - 6.0f, cy - 7.0f, cx + 7.0f, cy - 6.0f);
        p.quadraticTo (cx + 6.0f, cy + 7.0f, cx - 7.0f, cy + 6.0f);
        p.closeSubPath();
        g.strokePath (p, juce::PathStrokeType (1.5f));
        g.drawLine (cx - 7.0f, cy + 6.0f, cx + 3.0f, cy - 3.0f, 1.2f);
    }

    const char* const kAbout =
        "Canopy turns a stereo or quad file into a 5.1 or 7.1 mix, live, for film and games. Put it on a 5.1 or 7.1 track with the file on it.\n\n"
        "It listens to the sound band by band. What both front speakers share (a voice, a centred lead) goes to the centre. What is wide and not in one place (a room, a pad, reverb) goes behind you, later, darker and different from the front. "
        "A hard-panned instrument is neither, so it stays where it was. Hits and steps stay in the front: Punch ducks the send for a moment on every attack. A room is built for the surrounds so there is always air behind you. The LFE is the low end of the front pair.\n\n"
        "The dials: Centre, Front, Surround (how much goes behind), Depth (how far back, and how dark), Room, Punch, Bass (the LFE) and Level. In the gear: the source (Auto notices a quad file), the bass crossover, a low-cut for the surrounds, how dark the rears are, the room's size and decay, Decorrelation, a slow Movement and Take From Front. The front left and right are the input exactly (no change in level or tone) unless you raise Take From Front, which also removes the centre and the ambience from them.\n\n"
        "The card is a tree with eight lights round it where the speakers are. Each brightens with what its channel plays. Leaves come loose when the surround send is busy.\n\n"
        "It reads the layout of the track: 7.1 has side and rear surrounds, 5.1 folds them into one pair, and a stereo track passes through untouched. With Take From Front at 0 the centre and surrounds are only added, so a fold-down is louder than the input; raise Take From Front (100 keeps the fold-down near the original).";

    constexpr float kCardW = 520.0f, kCardH = 420.0f;
    constexpr float kArtX = 175.0f, kArtY = 70.0f;   // the tree on the card (stage coordinates), 170 x 170 units

    // the eight lights, in the kit's slot order (L R C LFE Ls Rs Lsr Rsr): stage coordinates, clear of the dials
    struct Lamp { float x, y; const char* name; };
    constexpr Lamp kLamps[8] = {
        { 64.0f, 70.0f, "L" }, { 456.0f, 70.0f, "R" }, { 260.0f, 30.0f, "C" }, { 260.0f, 382.0f, "LFE" },
        { 52.0f, 202.0f, "Ls" }, { 468.0f, 202.0f, "Rs" }, { 84.0f, 334.0f, "Lsr" }, { 436.0f, 334.0f, "Rsr" } };
}

juce::AudioProcessorEditor* CanopyTraits::createEditor (sk::SkProcessorBase& p)
{
    canopyPalette();
    return sk::rite::makeEditor<CanopyEditor> (static_cast<CanopyProcessor&> (p));
}

//==============================================================================
CanopyStage::CanopyStage (CanopyProcessor& p) : Stage (p), typed (p) {}

void CanopyStage::build()
{
    built = true;
    const auto& P = sk::rite::pal();
    card = sk::card::makeCard ((int) kCardW, (int) kCardH, P.bg, kMoss, 4417u);
    tree = sk::card::stipple ((int) art::W, (int) art::H, art::makeDots(), juce::Colour (0xff1f3012), juce::Colour (0xffb4d670));
    leafPts = art::makeLeafPoints (24);
    for (auto& l : leaves) l.life = 0.0f;
}

void CanopyStage::stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w)
{
    setParam (pSurround, param (pSurround) + w.deltaY * 40.0f);
}

void CanopyStage::update (float dt)
{
    if (! built) build();
    if (typed.copyView (view)) haveView = true;

    for (int i = 0; i < 8; ++i)
    {
        const float target = haveView ? juce::jlimit (0.0f, 1.0f, std::sqrt (view.ch[i]) * 1.1f) : 0.0f;
        lamp[(size_t) i] += (target - lamp[(size_t) i]) * (target > lamp[(size_t) i] ? 0.5f : 0.12f);
    }
    const float amb = haveView ? juce::jlimit (0.0f, 1.0f, view.ambient * 2.0f * (0.3f + param (pSurround) * 0.01f)) : 0.0f;
    ambSm += (amb - ambSm) * 0.05f;
    centreSm += ((haveView ? view.centre : 0.0f) - centreSm) * 0.05f;

    // leaves come loose
    for (auto& l : leaves)
    {
        if (l.life <= 0.0f) continue;
        l.life -= dt * 0.22f;
        l.x += (l.vx + 6.0f * std::sin ((float) time * 1.3f + l.a * 9.0f)) * dt;
        l.y += l.vy * dt;
        l.a += dt * 1.2f;
    }
    nextLeaf -= dt;
    if (nextLeaf <= 0.0f && ! leafPts.empty() && ambSm > 0.04f)
    {
        for (auto& l : leaves)
            if (l.life <= 0.0f)
            {
                const auto& p = leafPts[(size_t) (leafAt++ % (int) leafPts.size())];
                l = { kArtX + p.first, kArtY + p.second, 2.0f + 5.0f * (float) std::fmod (time * 3.1, 1.0), 16.0f + 14.0f * (float) std::fmod (time * 1.7, 1.0), 0.0f, 1.0f };
                break;
            }
        nextLeaf = 0.5f / (0.3f + ambSm * 4.0f);
    }
}

void CanopyStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    if (! built) build();
    const auto& P = pal();

    g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));

    // a green breath behind the tree: it rises with the surround send
    glow (g, { kArtX + 85.0f, kArtY + 70.0f }, 150.0f, P.glow, 0.04f + 0.16f * ambSm + 0.06f * centreSm);

    // the crown sways about the foot of the trunk
    const float sway = 0.014f * std::sin ((float) time * 0.45f) + 0.006f * std::sin ((float) time * 1.1f);
    const auto xf = juce::AffineTransform::translation (-85.0f, -170.0f)
                        .followedBy (juce::AffineTransform::shear (sway, 0.0f))
                        .followedBy (juce::AffineTransform::translation (kArtX + 85.0f, kArtY + 170.0f));
    g.drawImageTransformed (tree, juce::AffineTransform::scale (0.5f).followedBy (xf));

    // leaves
    for (const auto& l : leaves)
    {
        if (l.life <= 0.0f) continue;
        const float a = juce::jlimit (0.0f, 1.0f, l.life) * 0.9f;
        g.setColour (juce::Colour (0xffa9cc62).withAlpha (a));
        g.saveState();
        g.addTransform (juce::AffineTransform::rotation (l.a, l.x, l.y));
        g.fillEllipse (l.x - 2.6f, l.y - 1.4f, 5.2f, 2.8f);
        g.restoreState();
    }

    // the eight lights
    const bool bus = haveView && view.surroundBus;
    for (int i = 0; i < 8; ++i)
    {
        const auto& L = kLamps[i];
        const bool here = i < 2 || (bus && (i < 6 || view.rears));
        const juce::Point<float> c (L.x, L.y);
        const float v = lamp[(size_t) i];
        if (! here)
        {
            g.setColour (P.line.withAlpha (0.8f));
            g.fillEllipse (c.x - 2.0f, c.y - 2.0f, 4.0f, 4.0f);
        }
        else
        {
            glow (g, c, 10.0f + 26.0f * v, P.glow, 0.10f + 0.60f * v);
            g.setColour (juce::Colour (0xff4f6a2e).interpolatedWith (juce::Colour (0xffe2f4b4), v));
            const float r = 3.2f + 2.4f * v;
            g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        }
        g.setColour (P.dim.withAlpha (here ? 0.9f : 0.45f));
        g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 8.5f * sk::kTextScale, juce::Font::plain)));
        g.drawText (L.name, juce::Rectangle<float> (c.x - 18.0f, c.y + 8.0f, 36.0f, 11.0f), juce::Justification::centred);
    }

    // the title and the line, in a pixel-ish mono face, as on Slumber's card
    g.setColour (juce::Colour (0xff93b552));
    g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 24.0f * sk::kTextScale, juce::Font::bold)));
    g.drawText ("Canopy", juce::Rectangle<float> (kCardW * 0.5f - 90.0f, 238.0f, 180.0f, 30.0f), juce::Justification::centred);
    g.setColour (juce::Colour (0xff6f8a42));
    g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 10.0f * sk::kTextScale, juce::Font::plain)));
    g.drawText ("Two speakers in.", juce::Rectangle<float> (kCardW * 0.5f - 90.0f, 270.0f, 180.0f, 14.0f), juce::Justification::centred);
    g.drawText ("The whole forest out.", juce::Rectangle<float> (kCardW * 0.5f - 90.0f, 285.0f, 180.0f, 14.0f), juce::Justification::centred);
}

//==============================================================================
CanopyEditor::CanopyEditor (CanopyProcessor& p)
    : Editor (p, { "Canopy", kAbout, drawMark }), typed (p), stage (p)
{
    setStage (stage);

    static const struct { int param; const char* label; } dials[8] = {
        { pCentre, "Centre" }, { pFront, "Front" }, { pSurround, "Surround" }, { pDepth, "Depth" },
        { pRoom, "Room" }, { pPunch, "Punch" }, { pBass, "Bass" }, { pLevel, "Level" } };
    // clockwise from just right of the top, as on Slumber's card
    for (int i = 0; i < 8; ++i) node (dials[i].param, dials[i].label, 22.5f + 45.0f * (float) i);

    // the gear: two pages
    setting (pSource, "Source");
    setting (pCross, "Bass crossover");
    setting (pSurHp, "Surround low-cut");
    setting (pRearDark, "Rear darkness");
    settingsPage();
    setting (pRoomSize, "Room size");
    setting (pRoomDecay, "Room decay");
    setting (pDecorr, "Decorrelation");
    setting (pMovement, "Movement");
    setting (pFrontTake, "Take from front");
    outputSettings();
}

void CanopyEditor::tick() {}

void CanopyEditor::status (juce::String& s)
{
    if (! stage.haveView) { s = "Put it on a 5.1 or 7.1 track with a stereo or quad file"; return; }
    const auto& v = stage.view;
    if (! v.surroundBus) { s = "This track is not 5.1 or 7.1: nothing to upmix into"; return; }
    const char* from = v.source == 1 ? "Quad" : (v.source == 2 ? "Mono" : "Stereo");
    s = juce::String (from) + (v.rears ? " to 7.1" : " to 5.1");
}
