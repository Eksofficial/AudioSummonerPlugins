#include "SieveEditor.h"

using namespace siv;
using sk::cantrip::rgb;

namespace
{
    void sievePalette()
    {
        auto& P = sk::cantrip::pal();
        P.panel = juce::Colour (0xff10181c); P.edge = juce::Colour (0xff35505a); P.gold = juce::Colour (0xffd8b25a);
        P.ink = juce::Colour (0xffe6eef0); P.dim = juce::Colour (0xff8aa0a8); P.well = juce::Colour (0xff080d10);
        P.btn = juce::Colour (0xff2d7a86); P.btnInk = juce::Colour (0xffeafcff);
    }

    uint32_t mixc (uint32_t a, uint32_t b, float t)
    {
        t = juce::jlimit (0.0f, 1.0f, t);
        auto ch = [&] (int s) { return (uint32_t) std::lround ((float) ((a >> s) & 255u) * (1.0f - t) + (float) ((b >> s) & 255u) * t); };
        return 0xff000000u | (ch (16) << 16) | (ch (8) << 8) | ch (0);
    }
}

juce::AudioProcessorEditor* SieveTraits::createEditor (sk::SkProcessorBase& p)
{
    sievePalette();
    return sk::cantrip::makeEditor<SieveEditor> (static_cast<SieveProcessor&> (p));
}

//==============================================================================
SieveScene::SieveScene (SieveProcessor& p) : Scene (p), typed (p) {}

void SieveScene::update (float dt)
{
    haveView = typed.copyView (view) || haveView;
    for (int b = 0; b < Dsp::NB; ++b)
    {
        const float g = haveView ? view.gain[b] : 0.0f, l = haveView ? view.level[b] : 0.0f;
        gain[(size_t) b] += (g - gain[(size_t) b]) * juce::jmin (1.0f, dt * 14.0f);
        level[(size_t) b] += (l - level[(size_t) b]) * juce::jmin (1.0f, dt * 10.0f);
        if (gain[(size_t) b] < -0.8f && rnd.nextFloat() < -gain[(size_t) b] * dt * 3.0f)
            grains.push_back ({ 10.0f + (float) b * 8.0f + (float) rnd.nextInt (5), 72.0f - gain[(size_t) b] * 4.0f, 8.0f + rnd.nextFloat() * 20.0f, 0.8f + rnd.nextFloat() * 0.8f });
    }
    for (auto& g : grains) { g.y += g.vy * dt; g.vy += 60.0f * dt; g.life -= dt; }
    grains.erase (std::remove_if (grains.begin(), grains.end(), [] (const Grain& g) { return g.life <= 0.0f || g.y > 124.0f; }), grains.end());
}

void SieveScene::render (sk::cantrip::Pix& px)
{
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            px.set (x, y, mixc (0x0c1316, 0x16232a, (float) y / (float) H));
    for (int y = 10; y < H; y += 12)   // the mesh
        for (int x = 4; x < W; x += 4) px.set (x, y, rgb (0x1f323a));
    const int base = 72;
    for (int x = 4; x < W - 4; ++x) px.set (x, base, rgb (0x4a6a74));

    // before any sound arrives the picture is empty: show a faint example (a muddy hump taken out, a ring lifted) so it is clear what it does
    bool idle = true;
    for (int b = 0; b < Dsp::NB; ++b) if (level[(size_t) b] > 0.02f || std::abs (gain[(size_t) b]) > 0.1f) idle = false;
    if (idle)
    {
        for (int b = 0; b < Dsp::NB; ++b)
        {
            const int x = 8 + b * 8;
            const int lh = (int) std::lround ((0.34f + 0.2f * std::sin ((float) b * 0.55f)) * 54.0f);
            px.rect (x, 122 - lh, 6, lh, rgb (0x15262d));
            if (b >= 5 && b <= 9) px.rect (x, base + 1, 6, 4 + (b == 7 ? 8 : (b == 6 || b == 8 ? 5 : 0)), rgb (0x4a2a1c));
            if (b == 17 || b == 18) px.rect (x, base - 10, 6, 10, rgb (0x4a4426));
        }
        px.text ("PLAY SOUND TO SEE IT WORK", 36, 40, rgb (0x3f5560));
    }
    for (int b = 0; b < Dsp::NB; ++b)
    {
        const int x = 8 + b * 8;
        const int lh = (int) std::lround (level[(size_t) b] * 54.0f);
        px.rect (x, 122 - lh, 6, lh, mixc (0x1c3640, 0x2f6670, level[(size_t) b]));   // how loud the band is
        const float g = gain[(size_t) b];
        const int gh = (int) std::lround (juce::jlimit (-8.0f, 8.0f, g) * 4.0f);
        if (gh < 0) px.rect (x, base + 1, 6, -gh, mixc (0x8a3a22, 0xff7a3a, -g / 8.0f));        // taken out
        else if (gh > 0) px.rect (x, base - gh, 6, gh, mixc (0x8a7a3a, 0xffe08a, g / 6.0f));   // lifted
    }
    for (const auto& g : grains) px.set ((int) g.x, (int) g.y, mixc (0x5a3a2a, 0xffb070, g.life));

    px.text ("20", 4, 4, rgb (0x6f8790));
    px.text ("HZ", 16, 4, rgb (0x6f8790));
    px.text ("20K", W - 22, 4, rgb (0x6f8790));
    if (param (pDelta) > 0.5f) px.text ("DELTA: ONLY WHAT CHANGES", 40, 4, rgb (0xffb070));
    else if (param (pListen) > 0.5f) px.text ("HEARING WHAT IS REMOVED", 40, 4, rgb (0xffb070));
}

//==============================================================================
SieveEditor::SieveEditor (SieveProcessor& p)
    : Editor (p, { "Sieve", sk::ui::Emblem::gem,
                   "An automatic cleaner. It splits the sound into 24 bands and thousands of narrow spots and only moves what stands out from its surroundings: "
                   "muddy humps in the low-mids, ringing resonances and sharp spikes higher up. It adds punch to attacks, lifts the presence as it cleans and keeps the "
                   "loudness the same so a better sound is not just a louder one. In the picture, what hangs below the line is being taken out. "
                   "HEAR REMOVED plays only what it takes out: use it to tune Clean and Sensitivity. Heat turns what was removed into thick, clean harmonics, "
                   "so pushing it hard sounds bigger instead of dull. Best on a single source or a small group; it adds about 43 ms of delay (your DAW compensates)." }),
      typed (p), scene (p)
{
    setScene (scene);
    for (auto* b : { bar (pClean), bar (pPunch), bar (pPresence) })
        b->labelW = 108;   // PRESENCE is 96 px: the default 96 left no gap before the bar
    button ("HEAR REMOVED", [this] { typed.setParamFromUi (pListen, typed.getParam (pListen) > 0.5f ? 0.0f : 1.0f); });
    underButton (pHeat);
    settingPage ("Tone");
    setting (pMonoBelow);
    setting (pNarrow);
    setting (pMaxCut);
    setting (pSens);
    setting (pSpeed);
    settingPage ("Output");
    setting (pMatch);
    setting (pListen);
    setting (pDelta);
    setting (pOutput);
    setting (pCeiling);
    outputSettings();
}

void SieveEditor::footer (juce::String& left, juce::String& right)
{
    Editor::footer (left, right);
    Dsp::View v;
    if (typed.copyView (v))
    {
        left = "Cleaning " + juce::String ((int) std::lround (v.cleaned * 100.0f)) + "%";
        right = "Level match " + juce::String (v.makeup, 1) + " dB";
    }
}
