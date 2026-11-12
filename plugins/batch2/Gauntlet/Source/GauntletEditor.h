#pragma once

// Gauntlet 2.0 editor: the lane view.
//
// The map is the Stage: a perspective four-lane highway on black, a gold
// Lorenz butterfly behind it (its speed and colour follow the streak and the
// Fury tier; Ascension spins it up, the Fall collapses it), ring notes falling
// to a gold strike line, held notes as curved paths, an ink bloom on every
// Perfect (coloured by lane), PERFECT / GOOD / LATE on the line, and a thin
// monospace HUD (equations, streak, score, the trial, Fury layers, the lanes'
// state). Keys D F J K strike the lanes (Space wakes the ??? lane in a boss
// round), clicks strike too, a drag on the Well lane steers its path. After
// a cleared round the perk offer opens over the highway.
//
// The window is the wide Hand (frame 3): the Stage fills the 860 x 212 plate (the HUD in
// four side columns, the highway in the middle), under it six cards: Wisp, Well, Brazier,
// Bones, Eye (lookahead, prediction, and a call-out for sensitivities and bands) and Seal
// (output). The gear in the plate's corner holds the Wisp's timing, the Well's filter type,
// the Brazier's tone and the listening options. The takes and best scores are saved by the
// kit's extra-state hook (Dsp::saveExtra), so the editor only acknowledges the engine's
// journal every frame (recording stops when nobody acknowledges it for a second).

#include "GauntletProcessor.h"
#include "SkUI.h"
#include "SkInk.h"

//==============================================================================
class GauntletStage : public sk::ui::MapBase, public juce::TooltipClient
{
public:
    explicit GauntletStage (GauntletProcessor& p);
    ~GauntletStage() override;

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    bool keyPressed (const juce::KeyPress& k) override;
    bool keyStateChanged (bool isKeyDown) override;
    void focusLost (juce::Component::FocusChangeType cause) override;
    juce::String getTooltip() override;

    static constexpr int kMaxBlooms = 6;

private:
    void tick() override;

    // geometry (map pixels)
    int lanesShown() const { return view.boss ? gnt::kAllLanes : gnt::kLanes; }
    float laneWidth() const { return lanesShown() == 5 ? 76.0f : 90.0f; }
    float cx() const { return (float) getWidth() * 0.5f; }
    float depthScale (float t) const;                       // t = beats ahead / lookahead (0 = the line)
    float yAt (float t) const;
    float laneX (int lane, float s) const;                  // lane centre at perspective scale s
    float laneEdge (int edge, float s) const;
    juce::Point<float> notePos (int lane, float t) const;
    int laneAt (juce::Point<float> p) const;
    juce::Rectangle<float> offerCard (int slot) const;
    juce::Rectangle<float> offerLater() const;

    // input
    void strike (int lane, bool down);
    void releaseAll();
    void pickOffer (int slot);

    // drawing
    void updateInk (float dt);
    void spawnBloom (int lane, float energy, float x, float y);
    void drawHighway (juce::Graphics& g);
    void drawNotes (juce::Graphics& g);
    void drawLine (juce::Graphics& g);
    void drawResults (juce::Graphics& g);
    void drawLeftHud (juce::Graphics& g);
    void drawRightHud (juce::Graphics& g);
    void drawBanner (juce::Graphics& g);
    void drawOffer (juce::Graphics& g);
    void adapt (float ms);
    void banner (const juce::String& text, juce::Colour c, float seconds = 2.2f);

    GauntletProcessor& typed;
    gnt::Dsp::View view {};
    bool haveView = false;
    float lastBeat = -1.0e9f;

    // ink
    ink::Palette pal = ink::Palette::forStyle();
    std::array<ink::Palette, gnt::kAllLanes> lanePal;
    std::array<juce::Colour, gnt::kAllLanes> laneCol;
    bool palGrimoire = false;
    ink::Sprites sprites;
    ink::Lorenz lorenz;
    ink::Lorenz::Params lzp;
    ink::Quality q;
    juce::Path scratch;
    struct Slot { ink::Bloom b; float x = 0, y = 0, radius = 60; int lane = 0; };
    std::array<Slot, kMaxBlooms> blooms;
    uint32_t bloomSeed = 7919u;
    float avgMs = 0.0f, ambientBloomIn = 0.0f, familiarBloomIn = 0.0f;
    int overCount = 0, underCount = 0, fps = 30, fpsCheck = 0;
    double lastMs = 0.0;
    float clock = 0.0f;

    // smoothed look
    float rhoNow = 28.0f, speedNow = 0.5f, levelNow = 0.6f, swayNow = 0.55f, ascAmt = 0.0f, fallAmt = 0.0f, beatPulse = 0.0f;

    // edges in the view (for blooms, banners)
    std::array<float, gnt::kAllLanes> prevAge {};
    std::array<int8_t, gnt::kAllLanes> prevResult {};
    bool prevAsc = false, prevFall = false, prevBoss = false;
    int prevRoundsEnded = -1, prevBossResult = 0;
    juce::String bannerText;
    juce::Colour bannerCol;
    float bannerAge = 99.0f, bannerLife = 2.0f;

    // input state
    std::array<bool, gnt::kAllLanes> keyHeld {};
    int mouseLane = -1;
    bool steering = false, steerOnly = false;
    float steerStart = 0.5f, steerSent = -1.0f;
    juce::Point<float> mouse { -100.0f, -100.0f };
    int hoverCard = -1;
};

//==============================================================================
// RUN page: the four takes (select, record, clear a lane or all of it).
class GauntletTakes : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit GauntletTakes (GauntletProcessor& p);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override { hover = {}; repaint(); }

    static constexpr int kHeight = 150;

private:
    void timerCallback() override;
    juce::Rectangle<float> slot (int t) const;
    juce::Rectangle<float> recBox() const      { return { 0.0f, 52.0f, 92.0f, 24.0f }; }
    juce::Rectangle<float> clearBox() const    { return { 98.0f, 52.0f, 100.0f, 24.0f }; }
    juce::Rectangle<float> newRunBox() const   { return { 204.0f, 52.0f, (float) getWidth() - 204.0f, 24.0f }; }
    juce::Rectangle<float> laneChip (int l) const;
    void confirmOr (const juce::String& what, std::function<void()> act);

    GauntletProcessor& proc;
    gnt::Dsp::View v {};
    bool have = false;
    juce::Point<float> hover;
    juce::String confirming;
    double confirmUntil = 0.0;
    float blink = 0.0f;
};

//==============================================================================
// RUN page: best scores, the perks you hold, the last round.
class GauntletRunPanel : public juce::Component, private juce::Timer
{
public:
    explicit GauntletRunPanel (GauntletProcessor& p);
    void paint (juce::Graphics& g) override;
    static constexpr int kHeight = 196;

private:
    void timerCallback() override;
    GauntletProcessor& proc;
    gnt::Dsp::View v {};
    bool have = false;
};

//==============================================================================
class GauntletEditor : public sk::ui::Editor
{
public:
    explicit GauntletEditor (GauntletProcessor& p);

private:
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void openExtras();
    void openChart (juce::Component* anchor);
    GauntletProcessor& typed;
    GauntletStage stage;
    juce::Component* gearButton = nullptr;
};
