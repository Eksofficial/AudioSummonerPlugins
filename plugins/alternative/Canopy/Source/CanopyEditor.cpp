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
        skc::grimoireAccent() = { juce::Colour (0xff93b552), juce::Colour (0xffe2ecd2), juce::Colour (0xff8b9c76), juce::Colour (0xffb4d870) };   // accent, accent hi, second, glow
    }

    juce::Font captionFont() { return (grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.1f); }

    class Caption : public juce::Component
    {
    public:
        explicit Caption (const juce::String& t) : text (t) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override { g.setColour (skc::brass); g.setFont (captionFont()); g.drawText (text, getLocalBounds(), juce::Justification::centredLeft, false); }
    private:
        juce::String text;
    };

    constexpr float kCardW = 420.0f, kCardH = 332.0f;
    constexpr float kArtX = 125.0f, kArtY = 56.0f;   // the tree on the card, 170 x 170 units

    // the eight lights, in the kit's slot order (L R C LFE Ls Rs Lsr Rsr): stage coordinates, clear of the dials
    struct Lamp { float x, y; const char* name; };
    constexpr Lamp kLamps[8] = {
        { 46.0f, 52.0f, "L" }, { 374.0f, 52.0f, "R" }, { 210.0f, 24.0f, "C" }, { 210.0f, 300.0f, "LFE" },
        { 36.0f, 160.0f, "Ls" }, { 384.0f, 160.0f, "Rs" }, { 70.0f, 252.0f, "Lsr" }, { 350.0f, 252.0f, "Rsr" } };
}

juce::AudioProcessorEditor* CanopyTraits::createEditor (sk::SkProcessorBase& p)
{
    canopyPalette();
    skc::useSoftSkin();   // the soft skin (SkUI.h)
    return sk::ui::makeEditor<CanopyEditor> (static_cast<CanopyProcessor&> (p));
}

//==============================================================================
CanopyMap::CanopyMap (CanopyProcessor& p) : MapBase (p), typed (p) {}

void CanopyMap::build()
{
    built = true;
    card = sk::card::makeCard ((int) kCardW, (int) kCardH, juce::Colour (0xff050704), kMoss, 4417u);
    tree = sk::card::stipple ((int) art::W, (int) art::H, art::makeDots(), juce::Colour (0xff1f3012), juce::Colour (0xffb4d670));
    leafPts = art::makeLeafPoints (24);
    for (auto& l : leaves) l.life = 0.0f;
}

void CanopyMap::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    typed.setParamFromUi (pSurround, juce::jlimit (0.0f, 200.0f, param (pSurround) + w.deltaY * 40.0f));
}

void CanopyMap::tick()
{
    constexpr float dt = 1.0f / 30.0f;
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

void CanopyMap::paint (juce::Graphics& g)
{
    if (! built) build();
    beginClip (g);
    // 1.4: the scene card (420 x 332) is drawn scaled into the middle of the wide Hand's plate (860 x 212)
    const float sc = (float) getHeight() / kCardH;
    {
    juce::Graphics::ScopedSaveState sceneState (g);
    g.addTransform (juce::AffineTransform::scale (sc).translated (((float) getWidth() - kCardW * sc) * 0.5f, 0.0f));

    if (! skc::softPlate) g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));   // (the soft skin's plate is a textured screen, SkUI.h)

    // a green breath behind the tree: it rises with the surround send
    glow (g, { kArtX + 85.0f, kArtY + 70.0f }, 150.0f, juce::Colour (0xffb4d870), 0.04f + 0.16f * ambSm + 0.06f * centreSm);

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
            g.setColour (juce::Colour (0xff3d5129).withAlpha (0.8f));
            g.fillEllipse (c.x - 2.0f, c.y - 2.0f, 4.0f, 4.0f);
        }
        else
        {
            glow (g, c, 10.0f + 26.0f * v, juce::Colour (0xffb4d870), 0.10f + 0.60f * v);
            g.setColour (juce::Colour (0xff4f6a2e).interpolatedWith (juce::Colour (0xffe2f4b4), v));
            const float r = 3.2f + 2.4f * v;
            g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        }
        g.setColour (juce::Colour (0xff8b9c76).withAlpha (here ? 0.9f : 0.45f));
        g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 8.5f * sk::kTextScale, juce::Font::plain)));
        g.drawText (L.name, juce::Rectangle<float> (c.x - 18.0f, c.y + 8.0f, 36.0f, 11.0f), juce::Justification::centred);
    }

    // the title and the line, in a pixel-ish mono face, as on Slumber's card
    g.setColour (juce::Colour (0xff93b552));
    g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 24.0f * sk::kTextScale, juce::Font::bold)));
    g.drawText ("Canopy", juce::Rectangle<float> (kCardW * 0.5f - 90.0f, 234.0f, 180.0f, 30.0f), juce::Justification::centred);
    g.setColour (juce::Colour (0xff6f8a42));
    g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 10.0f * sk::kTextScale, juce::Font::plain)));
    g.drawText ("Two speakers in.", juce::Rectangle<float> (kCardW * 0.5f - 90.0f, 264.0f, 180.0f, 14.0f), juce::Justification::centred);
    g.drawText ("The whole forest out.", juce::Rectangle<float> (kCardW * 0.5f - 90.0f, 279.0f, 180.0f, 14.0f), juce::Justification::centred);
    }
    endClip (g);
}

//==============================================================================
CanopyEditor::CanopyEditor (CanopyProcessor& p)
    : Editor (p, { "Can", "opy", "two speakers in, the whole forest out",
                   "CANOPY", "LIVE UPMIXER", { "UPMIX" }, sk::ui::Emblem::leaf, 3, "BOOK III", 3, 3 }),
      typed (p), map (p)
{
    setMap (map);   // the scene in the middle of the plate (860 x 212)
    setTightRows();

    // ---- the plate: the source on the left, the forest in the middle
    plate (std::make_unique<Caption> ("THE SOURCE"), { 16, 8, 180, 18 });
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, pSource, 1);
        cg->setListStyle (true);
        plate (std::move (cg), { 12, 28, 190, 24 * 4 });
    }

    // ---- the three cards (1.4: the Triptych's two side panels are rows now)
    wideCard (0, "I THE FRONT", "what stays in front");
    row (0, pCentre, "Centre");
    row (0, pFront, "Front");
    row (0, pPunch, "Punch");
    row (0, pBass, "Bass");
    row (0, pFrontTake, "Take from front");
    row (0, pCross, "Bass crossover");

    wideCard (0, "II BEHIND YOU", "what goes behind");
    row (0, pSurround, "Surround");
    row (0, pDepth, "Depth");
    row (0, pLevel, "Level");
    row (0, pRearDark, "Rear dark");
    row (0, pSurHp, "Surround low-cut");
    row (0, pMovement, "Movement");

    wideCard (0, "III THE ROOM", "air behind you");
    row (0, pRoom, "Room");
    row (0, pRoomSize, "Room size");
    row (0, pRoomDecay, "Room decay");
    row (0, pDecorr, "Decorrelation");

    finish();
}

void CanopyEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    const auto& v = map.currentView();
    labels.add ("SOURCE");
    values.add (! map.hasView() ? juce::String ("-") : juce::String (v.source == 1 ? "Quad" : (v.source == 2 ? "Mono" : "Stereo")));
    rightLabel = "TRACK";
    rightValue = ! map.hasView() ? juce::String ("-") : (! v.surroundBus ? juce::String ("not 5.1 / 7.1") : juce::String (v.rears ? "7.1" : "5.1"));
}
