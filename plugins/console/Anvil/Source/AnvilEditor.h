#pragma once

#include "AnvilProcessor.h"
#include "AnvilLive.h"
#include "SkConsole.h"
#include "SkGameKit.h"

// Anvil's window (1.12.0: the path pad, Prism's layout). MAIN: the glass (the three crossovers | Auto Place, Speed, Ceiling; the gain of every band over time
// in the middle), four band cards (Solo, Mute, the saturator, Attack, Sustain, Level, Depth, Drive, a meter), Mix and Output at the foot. EXTRAS: the glass
// (where the saturator sits, Hit Sat, Sat Blend | Stereo, Oversample, Delta Listen; the four curves and the bands), THE FOLLOWERS and SURROUND cards.
// 1.21.0: under the graph one strip for all four bands (a saturator key and Drive All); on EXTRAS the SURROUND card has a before / after meter of every speaker.
// GAME: the band, the Intensity map on the glass (Weapon, Busy Mix), THE HITS and EVERY SPEAKER. Before 1.12.0: a scope of what every band is doing (the gain each band has now as a line, the hit it is in as a glow), four bands (Solo, Mute, a saturator key
// that opens a picker with a picture of each curve, Attack, Sustain, Level, Depth, the Drive as a fader) with a small meter each, and the crossovers. Page 2: the followers; where the
// saturator sits and Hit Sat; the surround amounts and Delta Listen.
class AnvilConsole : public sk::con::Console
{
public:
    static constexpr int kW = 900, kH = 624;
    static constexpr float kCellH = 34.0f;
    explicit AnvilConsole (AnvilProcessor& p);
    ~AnvilConsole() override { if (listening) typed.sendCommand (anv::Dsp::cmdStopAnalyse); }      // the engine does not go on listening behind a closed window
    void tick() override;
    void levels (float& level, bool& clipped) override { level = haveView ? juce::jmax (view.inLevel, view.outLevel) : 0.0f; clipped = haveView && view.outLevel >= 0.98f; }

private:
    // two short lines under a dial of EXTRAS: what turning it does
    struct Caption : juce::Component
    {
        juce::String a, b;
        Caption (const char* one, const char* two) : a (one), b (two) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override { auto r = getLocalBounds().toFloat(); sk::con::caption (g, a, r.withHeight (12.0f), sk::con::kInk, juce::Justification::centred); sk::con::caption (g, b, r.withTrimmedTop (12.0f).withHeight (12.0f), sk::con::kInk, juce::Justification::centred); }
    };
    std::vector<std::unique_ptr<Caption>> captions;
    anv::Live live() const { return anv::liveNow ([this] (int i) { return typed.getParam (i); }); }
    std::function<bool()> idle (int param) const { return [this, param] { return ! lives.can (param); }; }      // greyed: it changes nothing just now (AnvilLive.h)
    static juce::Rectangle<float> bandMapIn (juce::Rectangle<float> scope);
    class SplitDrag;
    std::unique_ptr<juce::Component> splits;
    int splitHot = -1;                                // the split line under the mouse
    void drawScope (juce::Graphics& g, juce::Rectangle<float> r);
    void drawMini (juce::Graphics& g, juce::Rectangle<float> r, int band);
    void drawMap (juce::Graphics& g, juce::Rectangle<float> r);
    void drawRate (juce::Graphics& g, juce::Rectangle<float> r);
    void drawCurves (juce::Graphics& g, juce::Rectangle<float> r);
    void drawSpeakers (juce::Graphics& g, juce::Rectangle<float> r);
    float totalDrive (int band) const;                               // 0 to 1: the band's Drive with Drive All and the Intensity map, through its Depth
    int commonType() const;                                          // the type all four bands share, or -1
    void pickType (int type);
    float cellValue (int t, int b) const;
    sk::con::Key* cycleKey (int param, juce::Rectangle<int> b);
    static juce::Colour bandColour (int i);
    void autoPress();
    void autoFinish();

    AnvilProcessor& typed;
    anv::Dsp::View view {};
    bool haveView = false;
    anv::Live lives { [] (int i) { return anv::kParams[i].def; } };        // refreshed in tick()
    std::vector<std::pair<juce::Component*, int>> idleFaders;
    int mapRow = 0;                                                         // GAME: the row whose four lines the graph draws
    static constexpr int kHist = 360;
    float histG[4][kHist] {}, histH[4][kHist] {};
    int histPos = 0;
    std::vector<std::pair<sk::con::Key*, int>> cycles;
    juce::String autoText;                    // what the AUTO PLACE cell says after a press
    bool listening = false; int autoShow = 0, lostTicks = 0;
    // page 3
    static constexpr int kH3 = 360;
    float rateHist[kH3] {}, tightHist[kH3] {}, hitHist[kH3] {};
    int h3 = 0;
    std::vector<float> ripples;
    bool hitWas = false;
    sk::game::MeterState meters;
    sk::game::Touch gridTouch;
    int dragCell = -1; float dragY0 = 0.0f, dragV0 = 0.0f;
    juce::String msg; int msgTicks = 0;
    std::unique_ptr<juce::Component> picker; int pickTarget = 0;     // the saturator picker and the band it is for (-1: all four)
    sk::con::Key* allKey = nullptr;
    std::vector<sk::con::Fader*> driveFaders; std::vector<juce::Component*> surroundOnly;
    float lastAll = -1.0f; int liveMask = 3;
    bool canPutBack = false; float putBack[4] {}; int putBackPreset = -1, putBackType = 0;     // the four types from before the last ALL BANDS pick
};
