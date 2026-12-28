#include "LeylineEditor.h"

using namespace lyl;
using sk::cantrip::rgb;

namespace
{
    void leylinePalette()
    {
        auto& P = sk::cantrip::pal();
        P.panel = juce::Colour (0xff12161c); P.edge = juce::Colour (0xff3a4656); P.gold = juce::Colour (0xffd8b25a);
        P.ink = juce::Colour (0xffe8ecf2); P.dim = juce::Colour (0xff8c97a8); P.well = juce::Colour (0xff090c10);
        P.btn = juce::Colour (0xff3f6f9c); P.btnInk = juce::Colour (0xffeef6ff);
    }

    uint32_t mixc (uint32_t a, uint32_t b, float t)
    {
        t = juce::jlimit (0.0f, 1.0f, t);
        auto ch = [&] (int s) { return (uint32_t) std::lround ((float) ((a >> s) & 255u) * (1.0f - t) + (float) ((b >> s) & 255u) * t); };
        return 0xff000000u | (ch (16) << 16) | (ch (8) << 8) | ch (0);
    }

    // loudness (LUFS) to a row of the scene: -50 at the bottom, -5 at the top
    int rowOf (float db)
    {
        return (int) std::lround (118.0f - juce::jlimit (0.0f, 1.0f, (db + 50.0f) / 45.0f) * 106.0f);
    }
}

juce::AudioProcessorEditor* LeylineTraits::createEditor (sk::SkProcessorBase& p)
{
    leylinePalette();
    return sk::cantrip::makeEditor<LeylineEditor> (static_cast<LeylineProcessor&> (p));
}

//==============================================================================
LeylineScene::LeylineScene (LeylineProcessor& p) : Scene (p), typed (p) {}

void LeylineScene::update (float dt)
{
    haveView = typed.copyView (view) || haveView;
    acc += dt;
    while (acc >= 0.045f)   // one column every 45 ms: about nine seconds across
    {
        acc -= 0.045f;
        for (int i = 0; i < Cols - 1; ++i) cols[(size_t) i] = cols[(size_t) i + 1];
        cols[(size_t) (Cols - 1)] = haveView ? Col { view.inDb, view.outDb, view.gain } : Col {};
    }
}

void LeylineScene::render (sk::cantrip::Pix& px)
{
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            px.set (x, y, mixc (0x0b0f14, 0x161d27, (float) y / (float) H));
    for (int y = 12; y < H; y += 12)   // faint rules every 5 LU
        for (int x = 2; x < W; x += 4) px.set (x, y, rgb (0x1d2733));

    const float level = haveView ? view.level : param (pLevel);
    const int ly = rowOf (level);

    for (int i = 0; i < Cols; ++i)
    {
        const auto& c = cols[(size_t) i];
        const int x = 2 + i;
        const int yi = rowOf (c.in), yo = rowOf (c.out);
        if (c.in > -100.0f)
        {
            px.rect (x, yi, 1, 118 - yi + 1, rgb (0x2a3a4e));   // what arrived
            const float k = juce::jlimit (-1.0f, 1.0f, c.gain / 12.0f);
            if (std::abs (yo - yi) > 0)   // the gain, between the two tops
                px.rect (x, std::min (yi, yo), 1, std::abs (yo - yi) + 1, k > 0 ? mixc (0x6a5a2a, 0xffe08a, k) : mixc (0x5a3a2a, 0xff8a50, -k));
            px.rect (x, yo, 1, 118 - yo + 1, mixc (0x3d6a9a, 0x9fd0ff, juce::jlimit (0.0f, 1.0f, (c.out + 50.0f) / 45.0f)));   // what leaves
        }
    }

    // the level line, with its weight at the left
    for (int x = 2; x < W - 2; ++x) px.set (x, ly, rgb (0xd8b25a));
    px.rect (0, ly - 2, 3, 5, rgb (0xffe08a));

    // the look-ahead bracket: what it has just heard coming
    if (haveView && view.ahead > -100.0f)
    {
        const int ay = rowOf (view.ahead);
        px.rect (W - 6, ay, 5, 1, rgb (0xffffff));
        px.rect (W - 6, std::min (ay, ly), 1, std::abs (ay - ly) + 1, rgb (0xffe08a));
    }

    const juce::String lvl ((int) std::lround (level));
    px.text (lvl, 6, std::max (4, ly - 9), rgb (0xffe08a));
    px.text ("LUFS", 6 + lvl.length() * 6 + 4, std::max (4, ly - 9), rgb (0x8c97a8));
    if (param (pOriginal) > 0.5f) px.text ("HEARING THE ORIGINAL", 40, 4, rgb (0xff8a50));
}

//==============================================================================
LeylineEditor::LeylineEditor (LeylineProcessor& p)
    : Editor (p, { "Leyline", sk::ui::Emblem::gem,
                   "A voice leveler that listens ahead. Set the loudness you want; it hears the next fraction of a second before it plays, "
                   "so it has already moved the volume by the time a phrase starts, and every voice ends up the same loudness. "
                   "Pauses and background noise are never lifted: it holds its level through them and moves in the gap before the next voice. "
                   "In the picture, pale columns are what comes in, blue what goes out, and the gold line is your Level. "
                   "Strength is how much of the way to Level it goes, Range how far it will turn anything up or down, Speed how closely it "
                   "follows (slow: a whole phrase at a time, fast: word by word). HEAR ORIGINAL compares. "
                   "It delays the sound by the Look-ahead (your DAW compensates)." }),
      typed (p), scene (p)
{
    setScene (scene);
    for (auto* b : { bar (pLevel), bar (pStrength), bar (pRange) }) b->labelW = 104;   // "STRENGTH" touched the bar at the default 96
    button ("HEAR ORIGINAL", [this] { typed.setParamFromUi (pOriginal, typed.getParam (pOriginal) > 0.5f ? 0.0f : 1.0f); });
    underButton (pLook);
    settingPage ("Rider");
    setting (pSpeed);
    setting (pLook);
    setting (pOriginal);
    settingPage ("Output");
    setting (pOutput);
    setting (pCeiling);
    outputSettings();
}

void LeylineEditor::footer (juce::String& left, juce::String& right)
{
    Editor::footer (left, right);
    Dsp::View v;
    if (typed.copyView (v))
    {
        left = (v.gain >= 0.0f ? "Lifting " : "Cutting ") + juce::String (std::abs (v.gain), 1) + " dB";
        if (v.shortBy > 0.5f) left += ", held by Range";
        right = v.floorDb > -100.0f ? "Noise floor " + juce::String ((int) std::lround (v.floorDb)) : juce::String();
    }
}
