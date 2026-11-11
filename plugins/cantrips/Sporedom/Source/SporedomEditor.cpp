#include "SporedomEditor.h"

using namespace spdm;
using sk::cantrip::rgb;

namespace
{
    void sporedomPalette()
    {
        auto& P = sk::cantrip::pal();
        P.panel = juce::Colour (0xff1a1410); P.edge = juce::Colour (0xff5a4527); P.gold = juce::Colour (0xffd9a441);
        P.ink = juce::Colour (0xfff3e7cc); P.dim = juce::Colour (0xffa8977a); P.well = juce::Colour (0xff0f0b07);
        P.btn = juce::Colour (0xffb8402c); P.btnInk = juce::Colour (0xfffff3dc);
    }
    const char* const kSeasonNames[4] = { "SPRING", "SUMMER", "AUTUMN", "WINTER" };
}

juce::AudioProcessorEditor* SporedomTraits::createEditor (sk::SkProcessorBase& p)
{
    sporedomPalette();
    return sk::cantrip::makeEditor<SporedomEditor> (static_cast<SporedomProcessor&> (p));
}

//==============================================================================
SporedomScene::SporedomScene (SporedomProcessor& p) : Scene (p, spda::W, spda::H, 20), typed (p) {}

void SporedomScene::update (float dt)
{
    haveView = typed.copyView (view) || haveView;
    const bool still = ! view.active || view.paused;   // the simulation is not moving: the folk stroll by themselves
    for (int i = 0; i < spd::kMaxVill; ++i)
    {
        auto& v = view.sim.v[i]; auto& a = idle[(size_t) i];
        if (! v.alive) { a.x = v.x; a.target = v.x; continue; }
        if (still)
        {
            a.wait -= dt;
            if (a.wait <= 0.0f) { a.target = juce::jlimit (4.0f, 443.0f, v.x + (rnd.nextFloat() - 0.5f) * 90.0f); a.wait = 1.0f + rnd.nextFloat() * 4.0f; }
            const float d = a.target - a.x, step = 9.0f * dt;
            if (std::abs (d) > step) { a.x += d > 0 ? step : -step; v.dir = d > 0 ? 1 : -1; v.task = spd::tWander; }
            else v.task = spd::tIdle;
            v.x = a.x;
        }
        else
        {
            const float d = v.x - a.x, step = 60.0f * dt;     // back to where the simulation has them
            a.x = std::abs (d) > step ? a.x + (d > 0 ? step : -step) : v.x;
            a.target = v.x; a.wait = 0.0f;
        }
    }
    const float target = haveView && view.sim.dayT > 0.78f ? 0.62f : 1.0f;
    shade += (target - shade) * juce::jmin (1.0f, dt * 1.5f);
}

void SporedomScene::render (sk::cantrip::Pix& px)
{
    art.render (view.sim, time, shade, frame, view.active && ! view.paused);
    for (int y = 0; y < spda::H; ++y)
        for (int x = 0; x < spda::W; ++x)
            px.set (x, y, frame[(size_t) (y * spda::W + x)]);

    const auto& v = view.sim;
    const juce::String season = kSeasonNames[juce::jlimit (0, 3, v.season)];
    px.text (season + "  YEAR " + juce::String (v.year + 1), 6, 5, rgb (0xfff6e8));
    px.text (juce::String (v.pop) + " FOLK  " + juce::String (v.built) + "/" + juce::String (v.total) + " BUILT", 6, 15, rgb (0xffe08a));
    if (haveView && view.paused) { if (((int) (time * 2.0)) % 2 == 0) px.text ("PAUSED", spda::W - 44, 5, rgb (0xffd23a)); }
    else if (haveView && ! view.active) px.text ("WAITING FOR AUDIO", spda::W - 104, 5, rgb (0xb8a888));
    if (v.storm > 0.5f) px.text ("STORM", spda::W - 34, 15, rgb (0x9ab0d8));
    else if (v.festival > 0.5f) px.text ("FESTIVAL", spda::W - 50, 15, rgb (0xffb0c8));
}

//==============================================================================
SporedomEditor::SporedomEditor (SporedomProcessor& p)
    : Editor (p, { "Sporedom", sk::ui::Emblem::hat,
                   "A village of mushroom folk that grows while your audio plays, and only then (it never grows in silence; they still stroll about on screen). "
                   "Every building they put up adds one effect to your sound: the well an echo, the bakery warmth, the forge crunch on attacks, the market width and chatter, "
                   "the tavern a small room, the chapel a long reverb, the mill a tape wobble, the farms a slow filter swell; a building only works while someone works it, "
                   "so a busy, happy village sounds fuller than a sulking one. Seasons change the tone (spring bright, summer dry, autumn warm, winter dark with long tails). "
                   "The whole village is built in about an hour of audio at Growth 100%. Loud peaks bring storms that damage a building (the builders repair it). "
                   "PAUSE VILLAGE freezes everything that changes the sound. CALM soothes the folk; NEW VILLAGE starts over." }),
      typed (p), scene (p)
{
    setScene (scene);
    bar (pMix);
    bar (pGrowth);
    bar (pSeason, "SEASON");
    pauseButton = &button ("PAUSE VILLAGE", [this] { typed.setParamFromUi (pPause, typed.getParam (pPause) > 0.5f ? 0.0f : 1.0f); });
    underButton (pLean);
    settingPage ("Village");
    setting (pFolk);
    setting (pGuard);
    settingButton ("CALM", [this] { typed.sendCommand (cmdCalm); });
    settingButton ("NEW VILLAGE", [this]
    {
        if (armed > 0) { armed = 0; typed.reroll(); }     // the second press (within 5 s) starts a new village
        else armed = 50;
    });
    settingPage ("Output");
    setting (pOutput);
    setting (pCeiling);
}

void SporedomEditor::tick()
{
    if (pauseButton != nullptr) pauseButton->setButtonText (typed.getParam (pPause) > 0.5f ? "RESUME VILLAGE" : "PAUSE VILLAGE");
    if (armed > 0) { --armed; repaint(); }
}

void SporedomEditor::footer (juce::String& left, juce::String& right)
{
    Editor::footer (left, right);
    Dsp::View v;
    if (armed > 0) { left = "Press NEW VILLAGE again to start over"; right = ""; return; }
    if (typed.copyView (v))
    {
        left = juce::String (kSeasonNames[juce::jlimit (0, 3, v.sim.season)]).toLowerCase() + ", year " + juce::String (v.sim.year + 1) + " - " + juce::String (v.sim.pop) + " folk";
        right = v.paused ? "Paused" : (v.active ? "Village " + juce::String ((int) std::lround (v.sim.P * 100.0f)) + "%" : "Waiting for audio");
    }
}
