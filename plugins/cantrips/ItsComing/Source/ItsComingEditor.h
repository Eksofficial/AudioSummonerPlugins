#pragma once

#include "ItsComingProcessor.h"
#include "SkCantrip.h"

//==============================================================================
// First person, in the labyrinth, with a sword. In The Crawl, skeletons come
// out of the dark: click to swing at them. Every kill pushes it back; while
// you are slow (and they get tougher every wave) it gains on you. HIDE holds
// your breath: the skeletons lose you and it may pass, until your breath runs
// out. Your heart beats in the corner; when it's ahead of you, you see its eyes.
class Labyrinth : public sk::cantrip::Scene
{
public:
    explicit Labyrinth (ItsComingProcessor& p);

    // the run
    int depthLvl = 1, kills = 0, best = 1;
    float entity = 1.0f, breath = 1.0f;
    bool crawling() const { return (int) std::lround (param (itc::pCycle)) == 0; }

private:
    void update (float dt) override;
    void render (sk::cantrip::Pix& px) override;
    void sceneDown (juce::Point<float> p, const juce::MouseEvent& e) override;
    void sceneMove (juce::Point<float> p) override;
    void buildMaze (int seed);
    bool wall (int x, int y) const { return x < 0 || y < 0 || x >= N || y >= N || grid[(size_t) (y * N + x)] != 0; }
    void pickNext();

    struct Skel { float d = 6, x = 0, hp = 2, maxHp = 2, speed = 0.5f, cd = 1, flash = 0, dying = -1, rattle = 0; bool knight = false; };
    void updateCrawl (float dt);
    void spawn();
    void hit (Skel& s, bool crit);
    void restartRun();
    juce::Rectangle<int> skelRect (const Skel& s, int horizon) const;
    void say (const juce::String& s, uint32_t c) { msg = s; msgC = c; msgT = 1.6f; }

    static constexpr int N = 21;
    ItsComingProcessor& typed;
    itc::Dsp::View view {};
    std::vector<uint8_t> grid;
    std::array<std::array<uint32_t, 16 * 16>, 3> tex {};
    sk::cantrip::Sprite skelSpr, knightSpr;
    int maze = -1;
    float camX = 1.5f, camY = 1.5f, ang = 0.0f, angTarget = 0.0f, bob = 0.0f;
    int cellX = 1, cellY = 1, nextX = 1, nextY = 1, prevX = 1, prevY = 1;
    float scareFlash = 0.0f;
    int lastHunts = -1;
    // the crawl
    std::vector<Skel> skels;
    int waveKills = 0;
    float spawnT = 2.0f, swingT = 0.0f, swingCd = 0.0f, hurtFlash = 0.0f, hideT = 0.0f, caughtT = 0.0f, msgT = 0.0f, shake = 0.0f;
    bool passed = false, wasHiding = false;
    juce::String msg;
    uint32_t msgC = 0;
    std::array<float, 224> zbufLast {};
    juce::Random rnd;
};

struct DistanceLabel : public juce::Component
{
    ItsComingProcessor* proc = nullptr;
    void paint (juce::Graphics& g) override;
};

//==============================================================================
class ItsComingEditor : public sk::cantrip::Editor
{
public:
    explicit ItsComingEditor (ItsComingProcessor& p);

private:
    void tick() override;
    void footer (juce::String& left, juce::String& right) override;
    ItsComingProcessor& typed;
    Labyrinth labyrinth;
    DistanceLabel distance;
    sk::cantrip::BigButton* hideButton = nullptr;
};
