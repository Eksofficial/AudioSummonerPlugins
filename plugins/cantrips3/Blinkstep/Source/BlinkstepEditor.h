#pragma once

#include "BlinkstepProcessor.h"
#include "BlinkstepRender.h"
#include "SkRite2.h"
#include "SkRiteSound.h"
#include <array>
#include <atomic>
#include <vector>

//==============================================================================
// The screen: the buffer as a disc of 16 sectors, turning in time under a fixed picture. What came out is written round it as it plays,
// in the colour of the failure that broke it; the rim shows the sectors that will break this turn. The laser is where the sound is read
// from: when it skips, drags or runs back you see it leave the write mark and leap across the disc. Outside the rim a spark shows where
// round you the sound was thrown. The hub names the failure. Drop a sound on it for the takes.
class BlinkstepStage : public juce::Component, public juce::SettableTooltipClient, public juce::FileDragAndDropTarget
{
public:
    explicit BlinkstepStage (BlinkstepProcessor& p);

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; }
    void fileDragExit (const juce::StringArray&) override { dropping = false; }

    void paint (juce::Graphics& g) override;
    void update();   // from the editor's timer (30 a second)

    void mouseDown (const juce::MouseEvent& e) override;

    std::function<void (const juce::File&)> onFile;
    std::function<void()> onSeedBack;
    bool canGoBack = false;
    bks::Dsp::View view {};
    bool haveView = false;

private:
    struct Shard { float x = 0, y = 0, vx = 0, vy = 0, w = 2, h = 1, life = 0; int fam = 0; };
    static constexpr float kCx = 157.0f, kCy = 139.0f, kHub = 47.0f, kIn = 52.0f, kOut = 100.0f, kRim = 107.0f, kThrow = 122.0f;
    static juce::Point<float> at (float turn, float r) { const float a = turn * juce::MathConstants<float>::twoPi; return { kCx + std::sin (a) * r, kCy - std::cos (a) * r }; }
    static int mainFam (int bits) { return bits & 1 ? 0 : bits & 2 ? 1 : bits & 4 ? 2 : bits & 8 ? 3 : -1; }
    void drawHub (juce::Graphics& g);

    BlinkstepProcessor& typed;
    std::array<std::array<float, 2>, 26> trail {};      // the read head's last places: turn, and how far it is from the write mark
    std::array<Shard, 90> shards {};
    std::array<float, bks::kSteps> glowS {};            // each sector's rim, easing in and out
    float jolt = 0.0f, joltDir = 1.0f, spark = 0.0f, sparkAz = 0.0f;
    int head = 0, lastJumps = 0, nextShard = 0;
    juce::String name, shownName; int nameHold = 0, nameFam = -1;
    bool dropping = false;
    juce::Random rnd { 11 };
};

//==============================================================================
class BlinkstepEditor : public sk::rite2::Editor
{
public:
    explicit BlinkstepEditor (BlinkstepProcessor& p);
    ~BlinkstepEditor() override;
    void resized() override;

protected:
    void tick() override;
    void status (juce::String& s) override;
    void footer (juce::String& left, juce::String& right) override;

private:
    void say (const juce::String& s) { msg = s; msgTicks = 60; }
    void newSeed();
    void lastSeed();

    BlinkstepProcessor& typed;
    BlinkstepStage stage;
    std::atomic<double> takeBpm { 120.0 };              // (before 'set': the takes render at the song's tempo)
    sk::rite::SoundBox<BlinkstepProcessor> sound;
    sk::rite::TakeSet<BlinkstepProcessor> set;
    sk::rite::DragSet chip;
    sk::rite::RiteButton armButton { "Arm" };
    sk::rite2::Pill *seedPill = nullptr, *keepPill = nullptr, *freezePill = nullptr, *glitchPill = nullptr;
    std::vector<unsigned int> seeds;                    // the seeds NEW SEED replaced, to go back to
    bool glitchDown = false;
    int lastCaptures = -1;
    juce::String msg;
    int msgTicks = 0;
};
