#pragma once

#include "DescentProcessor.h"
#include "DescentGame.h"
#include "DescentPixels.h"
#include "SkUI.h"
#include "SkInk.h"
#include <functional>

//==============================================================================
// The run, kept by the editor: it plays the fights on the Ear's beat, writes
// the chain into the parameters, forwards the run's events to the engine, and
// saves itself with the project. Insight and unlocks are kept on disk, across
// projects.
class DescentGame
{
public:
    explicit DescentGame (DescentProcessor& p);
    ~DescentGame();

    dsc::game::Run run;
    dsc::game::Meta meta;

    void tick();                       // 30 times a second
    void changed();                    // after any action: sync the chain, forward the engine events, save
    void newRun (bool daily, int startAct = 0);
    void setSandbox (bool on);
    void audition (const dsc::game::Rite* r);   // nullptr: stop
    void claimInsight();               // once, when a run ends (a victory: when you leave it)
    int invoke (int slot);             // 0 nothing, 1 invoked, 2 Perfect
    void sacrifice();
    void descendDeeper();
    void setFloorClock (bool on);
    bool inFight() const { return run.started && ! run.sandbox && run.screen == dsc::game::scFight && run.enemy >= 0; }

    dsc::Dsp::View view {};
    int difficulty = 1;
    juce::String outsideNote;          // why we went to Sandbox by ourselves

    // invoke feedback, shared by the Pit and the CHAIN page (1 -> 0)
    std::array<float, dsc::kSlots> invokeFlash {}, perfectFlash {};

private:
    juce::File progressFile() const;
    void syncParams();
    void watchOutside();
    void forwardDsp();
    static float tolerance (int param);

    DescentProcessor& proc;
    std::array<float, dsc::kNumParams> written {};
    bool haveWritten = false;
    int lastEarCount = -1;
    long lastBar = -1;
    int auditioning = -1;
};

//==============================================================================
// The Pit: the map going down, the fights, the rewards, the market, altars,
// events, and the end of a run. 2.0: the ground is marbled ink (SkInk.h); in a
// fight the curse IS the ink, blooming around the enemy and breaking into
// sparks as your chain cures it. The pixel figures stand at its hot core.
// Windows are dark amber glass in a thin gold frame. Buttons are hit-tested.
class DescentPit : public sk::ui::MapBase
{
public:
    DescentPit (DescentProcessor& p, DescentGame& g);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;

    // hotkeys 1-6 invoke (added to the editor, so they work wherever the focus is inside it)
    juce::KeyListener& keys() { return keyL; }

private:
    void tick() override;

    struct Hot { juce::Rectangle<float> r; std::function<void()> act; std::function<void()> hover; };
    struct Floater { juce::String text; juce::Colour c; float x, y, age; };
    struct Keys : public juce::KeyListener
    {
        explicit Keys (DescentPit& p) : pit (p) {}
        bool keyPressed (const juce::KeyPress& key, juce::Component*) override;
        DescentPit& pit;
    };
    struct InkBloom { ink::Bloom b; juce::Point<float> at; float radius = 100.0f; };

    void button (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, std::function<void()> act, bool enabled = true, bool primary = false);
    void riteCard (juce::Graphics& g, juce::Rectangle<float> r, const dsc::game::Rite& rite, const juce::String& footer, std::function<void()> act, bool enabled = true);
    void relicCard (juce::Graphics& g, juce::Rectangle<float> r, int relic, const juce::String& footer, std::function<void()> act, bool enabled = true);

    // the ink ground and its figures
    bool groundLight() const;
    void drawGround (juce::Graphics& g);
    void drawCurseBody (juce::Graphics& g, const ink::Palette& pal);
    void drawFigures (juce::Graphics& g, const ink::Palette& pal);
    void bloomAt (juce::Point<float> at, float radius, float energy, float hue, float life, int tendrils);
    void sparkBurst (juce::Point<float> at, float radius, int n, float speed);
    void adapt (float ms);

    void title (juce::Graphics& g, const juce::String& text, float y, float size, juce::Colour c);
    void subtitle (juce::Graphics& g, const juce::String& text, float y);
    void drawHeader (juce::Graphics& g);
    void drawMap (juce::Graphics& g);
    void drawFight (juce::Graphics& g);
    void drawIntent (juce::Graphics& g, juce::Rectangle<float> r);
    void drawResolve (juce::Graphics& g, juce::Rectangle<float> r);
    void drawEnemyCard (juce::Graphics& g, juce::Rectangle<float> r);
    void drawEar (juce::Graphics& g, juce::Rectangle<float> r);
    void drawCurses (juce::Graphics& g, juce::Rectangle<float> r);
    void drawTell (juce::Graphics& g, juce::Rectangle<float> r);
    void drawSlots (juce::Graphics& g);
    void drawReward (juce::Graphics& g);
    void drawReplace (juce::Graphics& g, bool pick);
    void drawMarket (juce::Graphics& g);
    void drawEvent (juce::Graphics& g);
    void drawAltar (juce::Graphics& g);
    void drawRelicChoice (juce::Graphics& g);
    void drawEnd (juce::Graphics& g, bool won);
    void drawStart (juce::Graphics& g);
    void drawSandbox (juce::Graphics& g);
    void drawBanner (juce::Graphics& g);
    void message (juce::Graphics& g, juce::Rectangle<float> r);

    static juce::Rectangle<float> slotChip (int s);

    DescentProcessor& typed;
    DescentGame& game;
    Keys keyL { *this };
    std::vector<Hot> hots;
    std::vector<Floater> floaters;
    juce::Point<float> mouse { -100.0f, -100.0f };
    int hoverCard = -1, lastScreen = -1, lastEnemy = -1, phaseShown = 0;
    float hurtFlash = 0.0f, hitFlash = 0.0f, pulse = 0.0f, sacrificeFlash = 0.0f, blessFlash = 0.0f;
    float parryFlash = 0.0f, curseFlash = 0.0f, phaseFlash = 0.0f, noResolveFlash = 0.0f, cureFlash = 0.0f;
    juce::String banner;
    juce::Colour bannerCol;
    float bannerAge = 99.0f;
    juce::Random rnd;

    // ink
    ink::Palette warm = ink::Palette::warmLight(), ember = ink::Palette::ember (juce::Colour (0xff0c0805));
    ink::Sprites inkSprites;
    ink::Marble marble;
    ink::Lorenz lorenz;
    ink::Quality q;
    juce::Image marbleImg;
    std::array<float, 96 * 64> marbleBuf {};
    juce::Path scratch;
    std::array<InkBloom, 6> blooms;
    ink::ParticlePool<192> sparks;
    uint32_t bloomSeed = 7919u;
    bool lastLight = true, marbleDirty = true;
    int marbleFrame = 0, overCount = 0, underCount = 0;
    float avgMs = 0.0f, budgetMs = 7.0f, inkClock = 0.0f, curseHeat = 0.0f;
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
    juce::Rectangle<float> invokeRect (int s) const { const auto r = slotRect (s); return { r.getRight() - 70.0f, r.getY() + 4.0f, 66.0f, 20.0f }; }
    juce::Rectangle<float> pipRect (int s, int k) const { const auto r = slotRect (s); return { r.getRight() - 100.0f + 9.0f * (float) k, r.getBottom() - 15.0f, 8.0f, 8.0f }; }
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
    sk::ui::TextButton newRunB { "NEW RUN" }, dailyB { "DAILY DESCENT" }, sandboxB { "SANDBOX" }, bindB { "BIND THE BUILD" }, diffB { "DIFFICULTY" },
                       clockB { "FLOOR CLOCK" };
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
    ~DescentEditor() override;

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;

    DescentProcessor& typed;
    DescentGame game;
    DescentPit pit;
};
