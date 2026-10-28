#pragma once

#include "DescentProcessor.h"
#include "DescentGame.h"
#include "DescentPixels.h"
#include "SkUI.h"
#include <functional>

//==============================================================================
// The run, kept by the editor: it plays the fights on the beat, writes the
// chain into the parameters, and saves itself with the project. Insight and
// unlocks are kept on disk, across projects.
class DescentGame
{
public:
    explicit DescentGame (DescentProcessor& p);
    ~DescentGame();

    dsc::game::Run run;
    dsc::game::Meta meta;

    void tick();                       // 30 times a second
    void changed();                    // after any action: sync the chain and save
    void newRun (bool daily);
    void setSandbox (bool on);
    void audition (const dsc::game::Rite* r);   // nullptr: stop
    void claimInsight();               // once, when a run ends

    dsc::Dsp::View view {};
    int difficulty = 1;
    juce::String outsideNote;          // why we went to Sandbox by ourselves

private:
    juce::File progressFile() const;
    void syncParams();
    void watchOutside();

    DescentProcessor& proc;
    std::array<float, dsc::kNumParams> written {};
    bool haveWritten = false;
    long lastBeat = -1;
    int auditioning = -1;
};

//==============================================================================
// The Pit: the map going down, the fights, the rewards, the market, altars,
// events, and the end of a run. The room and its figures are pixel art lit like
// a diorama (DescentPixels.h); the windows and text are drawn on top of it.
// Buttons are hit-tested.
class DescentPit : public sk::ui::MapBase
{
public:
    DescentPit (DescentProcessor& p, DescentGame& g);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;

private:
    void tick() override;

    struct Hot { juce::Rectangle<float> r; std::function<void()> act; std::function<void()> hover; };
    struct Floater { juce::String text; juce::Colour c; float x, y, age; };

    void button (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, std::function<void()> act, bool enabled = true, bool primary = false);
    void riteCard (juce::Graphics& g, juce::Rectangle<float> r, const dsc::game::Rite& rite, const juce::String& footer, std::function<void()> act, bool enabled = true);
    void relicCard (juce::Graphics& g, juce::Rectangle<float> r, int relic, const juce::String& footer, std::function<void()> act, bool enabled = true);

    void drawStage (juce::Graphics& g);   // the room and its figures, in pixels
    void title (juce::Graphics& g, const juce::String& text, float y, float size, juce::Colour c);
    void subtitle (juce::Graphics& g, const juce::String& text, float y);
    void drawHeader (juce::Graphics& g);
    void drawMap (juce::Graphics& g);
    void drawFight (juce::Graphics& g);
    void drawReward (juce::Graphics& g);
    void drawReplace (juce::Graphics& g, bool pick);
    void drawMarket (juce::Graphics& g);
    void drawEvent (juce::Graphics& g);
    void drawAltar (juce::Graphics& g);
    void drawRelicChoice (juce::Graphics& g);
    void drawEnd (juce::Graphics& g, bool won);
    void drawStart (juce::Graphics& g);
    void drawSandbox (juce::Graphics& g);
    void message (juce::Graphics& g, juce::Rectangle<float> r);

    DescentProcessor& typed;
    DescentGame& game;
    std::vector<Hot> hots;
    std::vector<Floater> floaters;
    juce::Point<float> mouse { -100.0f, -100.0f };
    int hoverCard = -1, lastScreen = -1;
    float hurtFlash = 0.0f, hitFlash = 0.0f, pulse = 0.0f, sacrificeFlash = 0.0f, blessFlash = 0.0f;
    juce::Random rnd;
    dsc::px::Stage stage;
    juce::Image stageImg;
};

//==============================================================================
// Left pages
class ChainPanel : public juce::Component, private juce::Timer
{
public:
    ChainPanel (DescentProcessor& p, DescentGame& g);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;

private:
    void timerCallback() override { repaint(); }
    juce::Rectangle<float> slotRect (int s) const { return { 0.0f, 34.0f + 62.0f * (float) s, (float) getWidth(), 56.0f }; }
    DescentProcessor& proc;
    DescentGame& game;
    int dragSlot = -1;
};

class RelicPanel : public juce::Component, private juce::Timer
{
public:
    RelicPanel (DescentProcessor& p, DescentGame& g);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;

private:
    void timerCallback() override { repaint(); }
    DescentProcessor& proc;
    DescentGame& game;
};

class RunPanel : public juce::Component, private juce::Timer
{
public:
    RunPanel (DescentProcessor& p, DescentGame& g);
    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    DescentProcessor& proc;
    DescentGame& game;
    sk::ui::TextButton newRunB { "NEW RUN" }, dailyB { "DAILY DESCENT" }, sandboxB { "SANDBOX" }, bindB { "BIND THE BUILD" }, diffB { "DIFFICULTY" };
};

class UnlockPanel : public juce::Component, private juce::Timer
{
public:
    explicit UnlockPanel (DescentGame& g);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override { repaint(); }
    DescentGame& game;
};

//==============================================================================
class DescentEditor : public sk::ui::Editor
{
public:
    explicit DescentEditor (DescentProcessor& p);

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;

    DescentProcessor& typed;
    DescentGame game;
    DescentPit pit;
};
