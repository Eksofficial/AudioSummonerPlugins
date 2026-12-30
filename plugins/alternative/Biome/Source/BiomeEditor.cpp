#include "BiomeEditor.h"
#include <algorithm>
#include <cmath>

using namespace bio;

namespace
{
    constexpr float kPi = juce::MathConstants<float>::pi;

    void biomePalette()
    {
        // moss and bark: a living green on a dark forest ground
        skc::grimoireAccent() = { juce::Colour (0xff8fc46a), juce::Colour (0xffe3f2cf), juce::Colour (0xffc7b27a), juce::Colour (0xff0d1710) };
    }

    juce::Colour layerColour (int l)
    {
        static const juce::uint32 c[kSpots] = { 0xff8fc46a, 0xffe2c24f, 0xffd9895a, 0xff5fb39a, 0xff6fa8e0, 0xffc58ad8 };
        return juce::Colour (c[juce::jlimit (0, kSpots - 1, l)]);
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

    std::vector<sk::ui::BankDef> bankDefs()
    {
        static std::vector<juce::String> names;
        names.clear();
        for (int l = 0; l < kSpots; ++l) names.push_back ("Layer " + juce::String (l + 1));
        for (int b = 0; b < kBeds; ++b) names.push_back ("Bed " + juce::String (b + 1));
        std::vector<sk::ui::BankDef> defs;
        for (int l = 0; l < kSpots; ++l) defs.push_back ({ names[(size_t) l].toRawUTF8(), spotFirst (l), kSpotSlots });
        for (int b = 0; b < kBeds; ++b) defs.push_back ({ names[(size_t) (kSpots + b)].toRawUTF8(), bedFirst (b), kBedSlots });
        return defs;
    }

    // a card's picture: the layer's category and its slots (lit where a sound is loaded; the first lights when it fires)
    void artLayer (juce::Graphics& g, juce::Rectangle<float> r, int l, const std::function<float (int)>& pv, const Dsp::View* v)
    {
        const auto col = layerColour (l);
        const int cat = juce::jlimit (0, kCategories - 1, juce::roundToInt (pv (pCat0 + l)));
        g.setColour (col.withAlpha (0.9f)); g.setFont (captionFont());
        g.drawText (kCategoryNames[cat], r.withTrimmedBottom (r.getHeight() * 0.45f), juce::Justification::centred, true);
        const float w = (r.getWidth() - 20.0f) / (float) kSpotSlots;
        for (int i = 0; i < kSpotSlots; ++i)
        {
            const bool on = v != nullptr && v->slotLen[(size_t) spotFirst (l) + (size_t) i] > 0.0f;
            const auto t = juce::Rectangle<float> (r.getX() + 10.0f + (float) i * w + 2.0f, r.getBottom() - 16.0f, w - 4.0f, 8.0f);
            g.setColour (on ? col.withAlpha (0.8f) : skc::dim.withAlpha (0.25f)); g.fillRoundedRectangle (t, 2.0f);
        }
        if (v != nullptr && v->flash[(size_t) l] > 0.05f) { g.setColour (col.withAlpha (v->flash[(size_t) l] * 0.5f)); g.fillRoundedRectangle (r.reduced (2.0f), 4.0f); }
    }

    void artBed (juce::Graphics& g, juce::Rectangle<float> r, int b, const std::function<float (int)>& pv, const Dsp::View* v)
    {
        const int cat = juce::jlimit (0, kCategories - 1, juce::roundToInt (pv (pBCat0 + b)));
        g.setColour (skc::brass); g.setFont (captionFont()); g.drawText (kCategoryNames[cat], r.withTrimmedBottom (r.getHeight() * 0.45f), juce::Justification::centred, true);
        const float lvl = v != nullptr ? v->bedLevel[(size_t) b] : 0.0f;
        juce::Path p;
        for (int i = 0; i <= 40; ++i) { const float u = (float) i / 40.0f; const float y = r.getBottom() - 12.0f - (4.0f + 10.0f * lvl) * std::sin (u * 14.0f + (float) b * 2.0f); if (i == 0) p.startNewSubPath (r.getX() + 10.0f + u * (r.getWidth() - 20.0f), y); else p.lineTo (r.getX() + 10.0f + u * (r.getWidth() - 20.0f), y); }
        g.setColour (juce::Colour (0xff8fc46a).withAlpha (0.4f + 0.5f * lvl)); g.strokePath (p, juce::PathStrokeType (1.6f));
    }

    void artPlace (juce::Graphics& g, juce::Rectangle<float> r, const std::function<float (int)>& pv)
    {
        const int e = juce::jlimit (0, 6, juce::roundToInt (pv (pEnv)));
        g.setColour (skc::brass); g.setFont (captionFont()); g.drawText (kEnvNames[e], r.withTrimmedBottom (r.getHeight() * 0.45f), juce::Justification::centred, true);
        const float room = pv (pRoom) * 0.01f;
        for (int i = 0; i < 5; ++i) { g.setColour (juce::Colour (0xff8fc46a).withAlpha ((0.55f - 0.1f * (float) i) * (0.3f + room))); g.drawEllipse (r.getCentreX() - 6.0f - (float) i * 9.0f * (0.5f + room), r.getBottom() - 22.0f - (float) i * 2.0f, 12.0f + (float) i * 18.0f * (0.5f + room), 12.0f + (float) i * 4.0f, 1.0f); }
    }
}

juce::AudioProcessorEditor* BiomeTraits::createEditor (sk::SkProcessorBase& p)
{
    biomePalette();
    skc::useSoftSkin();
    return sk::ui::makeEditor<BiomeEditor> (static_cast<BiomeProcessor&> (p));
}

//==============================================================================
BiomeMap::BiomeMap (BiomeProcessor& p) : MapBase (p), typed (p) {}

void BiomeMap::tick()
{
    if (typed.copyView (view)) haveView = true;
    for (int l = 0; l < kSpots; ++l) flash[(size_t) l] = std::max (flash[(size_t) l] * 0.9f, view.flash[(size_t) l]);
    for (int b = 0; b < kBeds; ++b) bedSm[(size_t) b] += (view.bedLevel[(size_t) b] - bedSm[(size_t) b]) * 0.2f;
    repaint();
}

void BiomeMap::paint (juce::Graphics& g)
{
    beginClip (g);
    {
        juce::ColourGradient bg (juce::Colour (0xff0f1c13), 0.0f, 0.0f, juce::Colour (0xff070d09), 0.0f, 212.0f, false);
        g.setGradientFill (bg); g.fillRect (juce::Rectangle<float> (0.0f, 0.0f, 860.0f, 212.0f));
    }
    const juce::Point<float> c (430.0f, 106.0f);
    const float R = 94.0f;
    auto radius = [R] (float metres) { return 8.0f + (R - 8.0f) * std::pow (juce::jlimit (0.0f, 1.0f, metres / 250.0f), 0.5f); };   // a square-root scale: near is spread out

    // the beds: a glow on each side of you
    for (int b = 0; b < kBeds; ++b)
    {
        const float a = 0.05f + 0.35f * bedSm[(size_t) b];
        const float cx = c.x + (b == 0 ? -1.0f : 1.0f) * (R + 40.0f);
        g.setColour (juce::Colour (0xff8fc46a).withAlpha (a));
        g.fillEllipse (cx - 52.0f, c.y - 80.0f, 104.0f, 160.0f);
        g.setColour (skc::dim); g.setFont (captionFont().withHeight (10.0f));
        g.drawText ("BED " + juce::String (b + 1), juce::Rectangle<float> (cx - 40.0f, c.y + 62.0f, 80.0f, 14.0f), juce::Justification::centred, false);
    }

    // the rings
    g.setFont (captionFont().withHeight (9.0f));
    for (float m : { 10.0f, 30.0f, 100.0f, 250.0f })
    {
        const float r = radius (m);
        g.setColour (skc::dim.withAlpha (0.3f)); g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 0.8f);
        g.setColour (skc::dim.withAlpha (0.8f)); g.drawText (juce::String ((int) m) + " m", juce::Rectangle<float> (c.x - 20.0f, c.y - r - 1.0f, 40.0f, 10.0f), juce::Justification::centred, false);
    }
    g.setColour (skc::dim.withAlpha (0.25f));
    g.drawLine (c.x - R, c.y, c.x + R, c.y, 0.6f); g.drawLine (c.x, c.y - R, c.x, c.y + R, 0.6f);

    // the layers' markers on the rim: they flash when the layer fires
    for (int l = 0; l < kSpots; ++l)
    {
        const float ang = -kPi * 0.5f + 2.0f * kPi * ((float) l + 0.5f) / (float) kSpots;
        const juce::Point<float> p (c.x + std::cos (ang) * (R + 12.0f), c.y + std::sin (ang) * (R + 12.0f));
        const float f = flash[(size_t) l];
        g.setColour (layerColour (l).withAlpha (0.25f + 0.75f * f)); g.fillEllipse (p.x - 4.0f - 3.0f * f, p.y - 4.0f - 3.0f * f, 8.0f + 6.0f * f, 8.0f + 6.0f * f);
    }

    // the sounds that are playing, where they are (0 degrees is ahead, up the picture)
    for (int i = 0; i < view.n; ++i)
    {
        const auto& d = view.dots[(size_t) i];
        const float r = radius (d.dist * 250.0f);
        const juce::Point<float> p (c.x + std::sin (d.az) * r, c.y - std::cos (d.az) * r);
        const float s = 3.0f + 5.0f * d.level;
        g.setColour (layerColour (d.layer).withAlpha (0.25f)); g.fillEllipse (p.x - s * 2.0f, p.y - s * 2.0f, s * 4.0f, s * 4.0f);
        g.setColour (layerColour (d.layer).withAlpha (0.95f)); g.fillEllipse (p.x - s * 0.5f, p.y - s * 0.5f, s, s);
    }

    if (view.halted)   // (or it looks broken)
    {
        g.setColour (skc::brass); g.setFont (captionFont().withHeight (10.0f));
        g.drawText ("PRESS PLAY IN YOUR DAW", juce::Rectangle<float> (c.x - 100.0f, c.y + 14.0f, 200.0f, 14.0f), juce::Justification::centred, false);
    }

    // you
    g.setColour (skc::text); g.fillEllipse (c.x - 4.0f, c.y - 4.0f, 8.0f, 8.0f);
    g.setColour (skc::text.withAlpha (0.4f)); g.drawEllipse (c.x - 8.0f, c.y - 8.0f, 16.0f, 16.0f, 1.0f);
    endClip (g);
}

//==============================================================================
BiomeSounds::BiomeSounds (BiomeProcessor& p)
    : bank (p, bankDefs(), kSlotSeconds), folder (p, {}, kTiles, kSlotSeconds)
{
    folder.tiles = bank.tiles = tileKit(); folder.filesPerTile = kPickFiles;
    bank.showNamesOnHover();
    folder.targetsFn = [&p]
    {
        std::vector<sk::folder::Target> t;
        for (int l = 0; l < kSpots; ++l) t.push_back (categoryTarget (juce::roundToInt (p.getParam (pCat0 + l)), spotFirst (l), kSpotSlots, false));
        for (int b = 0; b < kBeds; ++b) t.push_back (categoryTarget (juce::roundToInt (p.getParam (pBCat0 + b)), bedFirst (b), kBedSlots, true));
        return t;
    };
    folder.onChanged = [this] { bank.repaint(); };
    addAndMakeVisible (folder); addAndMakeVisible (bank);
    setSize (400, 30 + 34 + (kSpots + kBeds) * 26 + 8);
}

void BiomeSounds::paint (juce::Graphics& g)
{
    g.fillAll (skc::bg); g.setColour (skc::brass); g.setFont (captionFont());
    g.drawText ("A FOLDER, OR FILES (SHORT ONES SHARE A TILE)", 12, 8, getWidth() - 24, 18, juce::Justification::centredLeft, false);
}

void BiomeSounds::resized()
{
    folder.setBounds (12, 30, getWidth() - 24, 28);
    bank.setBounds (12, 64, getWidth() - 24, (kSpots + kBeds) * 26);
}

//==============================================================================
BiomeEditor::BiomeEditor (BiomeProcessor& p)
    : Editor (p, { "Bio", "me", "an ambience made only of your own sounds",
                   "BIOME", "3D AMBIENCE CREATOR", { "LAYERS", "BEDS AND PLACE" }, sk::ui::Emblem::leaf, 3, "BOOK IV", 4, 6 }),
      typed (p), map (p)
{
    setMap (map);
    setTightRows();

    // ---- the plate (860 x 212): the sounds, a new roll, the simulation in the middle
    plate (std::make_unique<Caption> ("YOU, AND WHAT IS SOUNDING"), { 16, 8, 240, 18 });
    {
        auto b = std::make_unique<sk::ui::TextButton> ("SOUNDS...");
        b->setTooltip ("Choose a folder: every layer takes the sounds that fit its category (or drop files on a row or a tile). Nothing is generated: a layer with no sound is silent.");
        b->onClick = [this] { openSounds(); };
        soundsButton = plate (std::move (b), { 12, 150, 110, 26 });
    }
    {
        auto b = std::make_unique<sk::ui::TextButton> ("NEW ROLL");
        b->setTooltip ("Roll a new ambience from the same sounds: other times, cuts and places, from now on. For other files from your folder, use RESHUFFLE in SOUNDS.");
        b->onClick = [this] { proc.reroll(); };
        plate (std::move (b), { 126, 150, 110, 26 });
    }
    plate (std::make_unique<sk::ui::ToggleRow> (proc, pFollow, "Follow Timeline"), { 14, 88, 222, 20 });
    plate (std::make_unique<sk::ui::Row> (proc, pActivity, "Activity"), { 12, 114, 224, 30 })->setStacked (true);
    plate (std::make_unique<sk::ui::Row> (proc, pLevel, "Level"), { 12, 180, 224, 28 })->setStacked (true);
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, pEnv, 1);
        cg->setListStyle (true);
        plate (std::move (cg), { 740, 24, 112, 24 * 7 });
        plate (std::make_unique<Caption> ("PLACE"), { 744, 6, 100, 18 });
    }

    // ---- the cards: page 1, the six layers
    const std::function<float (int)> pv = [this] (int i) { return typed.getParam (i); };
    static const char* const roman[] = { "I", "II", "III", "IV", "V", "VI" };
    for (int l = 0; l < kSpots; ++l)
    {
        wideCard (0, juce::String (roman[l]) + " LAYER " + juce::String (l + 1), "one-shots round you",
                  [this, pv, l] (juce::Graphics& g, juce::Rectangle<float> box) { artLayer (g, box, l, pv, map.hasView() ? &map.current() : nullptr); });
        dial (0, pDen0 + l, "Density", 42);
        row (0, pCat0 + l, "Category");
        row (0, pLvl0 + l, "Level");
        row (0, pRng0 + l, "Range");
    }

    // ---- page 2: the beds and the place
    for (int b = 0; b < kBeds; ++b)
    {
        wideCard (1, juce::String (roman[b]) + " BED " + juce::String (b + 1), "a long sound under everything",
                  [this, pv, b] (juce::Graphics& g, juce::Rectangle<float> box) { artBed (g, box, b, pv, map.hasView() ? &map.current() : nullptr); });
        row (1, pBCat0 + b, "Category");
        row (1, pBLvl0 + b, "Level");
        row (1, pBWide0 + b, "Width");
    }
    wideCard (1, "III THE PLACE", "the room and the air", [pv] (juce::Graphics& g, juce::Rectangle<float> box) { artPlace (g, box, pv); });
    row (1, pEnv, "Environment");
    row (1, pRoom, "Room");
    row (1, pAir, "Air");
    wideCard (1, "IV THE SCENE", "how busy, how varied");
    row (1, pActivity, "Activity");
    row (1, pVariation, "Variation");
    row (1, pHeight, "Height");
    wideCard (1, "V THE PITCH", "how much each layer wanders");
    for (int l = 0; l < kSpots; ++l) row (1, pPit0 + l, "Layer " + juce::String (l + 1));
    wideCard (1, "VI THE OUTPUT", "level and ceiling");
    row (1, pLevel, "Level");
    row (1, pCeiling, "Ceiling");

    enableLightMode();   // the light mode key (SkLight.h)
    finish();
}

void BiomeEditor::openSounds()
{
    if (soundsButton == nullptr || sounds != nullptr) return;
    auto panel = std::make_unique<BiomeSounds> (typed);
    sounds = panel.get();
    juce::CallOutBox::launchAsynchronously (std::move (panel), getLocalArea (soundsButton, soundsButton->getLocalBounds()), this);
}

bool BiomeEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
    return false;
}

void BiomeEditor::tick()
{
    if (! askedSounds) { askedSounds = true; if (sk::ui::memoryEmpty (typed)) openSounds(); }
    if (sounds != nullptr && map.hasView())
    {
        std::vector<float> lens ((size_t) kTiles);
        for (int i = 0; i < kTiles; ++i) lens[(size_t) i] = map.current().slotLen[(size_t) i];
        sounds->soundBank().setLengths (lens);
    }
}

void BiomeEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    int loaded = 0;
    if (map.hasView()) for (int i = 0; i < kTiles; ++i) if (map.current().slotLen[(size_t) i] > 0.0f) ++loaded;
    labels.add ("SOUNDS"); values.add (juce::String (loaded) + " of " + juce::String (kTiles) + " tiles" + (map.hasView() ? ", " + juce::String (map.current().files) + " files" : juce::String()));
    labels.add ("PLACE"); values.add (kEnvNames[juce::jlimit (0, 6, juce::roundToInt (typed.getParam (pEnv)))]);
    rightLabel = "PLAYED";
    rightValue = map.hasView() ? juce::String (map.current().fired) : juce::String ("0");
}
