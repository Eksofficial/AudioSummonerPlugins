#pragma once

#include "ItsComingProcessor.h"
#include "SkCantrip.h"

//==============================================================================
// First person, in the labyrinth: stone halls lit by your own small light,
// walking slowly on. Something is out there. Your heart beats in the corner;
// when it's ahead of you, you see its eyes.
class Labyrinth : public sk::cantrip::Scene
{
public:
    explicit Labyrinth (ItsComingProcessor& p);

private:
    void update (float dt) override;
    void render (sk::cantrip::Pix& px) override;
    void buildMaze (int seed);
    bool wall (int x, int y) const { return x < 0 || y < 0 || x >= N || y >= N || grid[(size_t) (y * N + x)] != 0; }
    void pickNext();

    static constexpr int N = 21;
    ItsComingProcessor& typed;
    itc::Dsp::View view {};
    std::vector<uint8_t> grid;
    std::array<std::array<uint32_t, 16 * 16>, 3> tex {};
    int maze = -1;
    float camX = 1.5f, camY = 1.5f, ang = 0.0f, angTarget = 0.0f, bob = 0.0f;
    int cellX = 1, cellY = 1, nextX = 1, nextY = 1, prevX = 1, prevY = 1;
    float scareFlash = 0.0f;
    int lastHunts = -1;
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
