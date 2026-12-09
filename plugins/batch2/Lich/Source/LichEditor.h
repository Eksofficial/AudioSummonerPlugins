#pragma once

#include "LichProcessor.h"
#include "SkUI.h"
#include <array>
#include <vector>

//==============================================================================
// The plate of the grand Hand (860 x 212): the creature list on the left, the scene in the middle, the signal chain on the right.
// What you've become, cut in wood: a cowled figure in black ink and one vermilion, standing between hatched hills in a halo of
// runes. Its eye opens with your voice and burns with the rasp, its fur bristles with the growl, the Dead are rings of runes,
// the Doubles stand beside it as ghosts, and rot chips it all away. Drag up and down for pitch, sideways for rot.
class LichMap : public sk::ui::MapBase
{
public:
    explicit LichMap (LichProcessor& p);

    // plate coordinates: the creature list's backing, the scene (the part you drag), the chain's panel
    static inline const juce::Rectangle<int> listPanel  { 8, 8, 164, 196 };
    static inline const juce::Rectangle<int> sceneRect  { 176, 0, 262, 212 };
    static inline const juce::Rectangle<int> chainPanel { 442, 8, 410, 196 };

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }   // the hint shows only while the mouse is over the picture
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

private:
    void tick() override;
    void buildArt();
    void paintScene (juce::Graphics& g);
    void drawField (juce::Graphics& g);
    void drawHalo (juce::Graphics& g, juce::Point<float> c, float scale, float alpha, float spin, float chip);
    void drawFigure (juce::Graphics& g, juce::Point<float> c, float s, int creature, float alpha);

    struct Blade { float x, y, len, ph; };
    struct Fur { float x, t, len, lean; };

    LichProcessor& typed;
    lch::Dsp::View view {};
    bool haveView = false;
    float jaw = 0.0f, eyes = 0.0f, haloAngle = 0.0f, bristle = 0.0f, barkS = 0.0f;

    // the scene's strokes, built once for the size of the plate
    int artW = 0, artH = 0;
    float groundY = 0.0f, sc = 1.0f;   // sc: the scene's scale (the old map was 340 high)
    juce::Path hillL, hillR;
    std::vector<Blade> grass;
    std::array<juce::Path, 12> haloGroup;
    std::vector<Fur> fur;
};

//==============================================================================
// The signal chain on the plate: the input, the creature, then the twelve modules in order with how much of each is on.
// Click a stage to open it in the big card; click a module's dot to switch it on or off (off = its amount at zero).
class LichChain : public juce::Component, private juce::Timer
{
public:
    LichChain (sk::SkProcessorBase& p, std::function<void (int)> onSelect) : proc (p), select (std::move (onSelect)) { startTimerHz (8); }

    static constexpr int kStages = 16;   // 0 = input, 1 = creature, 2 to 13 = the twelve modules, 14 = the Beast, 15 = the render
    static constexpr int kBeastStage = 14, kRenderStage = 15;
    static bool isModule (int s) { return s >= 2 && s < kBeastStage; }
    std::function<juce::String()> renderInfo;   // the RENDER chip's line (the editor knows the take)

    void setSelected (int s) { if (s != sel) { sel = s; repaint(); } }
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override { setHover (-1, false); }

private:
    void timerCallback() override { if (isShowing()) repaint(); }
    juce::Rectangle<float> chipRect (int stage) const;
    juce::Rectangle<float> powerRect (int stage) const;
    int stageAt (juce::Point<float> p) const;
    void setHover (int stage, bool power);
    void togglePower (int module);

    sk::SkProcessorBase& proc;
    std::function<void (int)> select;
    int sel = 2, hover = -1;
    bool hoverPower = false;
    std::array<float, 12> memory {};   // the amount a module had before it was switched off
    float memorySecond = 0.0f;
};

//==============================================================================
// The big card's body: one pane of controls per stage (the input, the creature, the twelve modules), the chosen one shown.
class LichStageCard : public juce::Component
{
public:
    explicit LichStageCard (LichProcessor& p);
    void show (int stage);
    void resized() override;
    juce::String renderInfo() const;   // the take, for the RENDER chip

private:
    std::vector<std::unique_ptr<juce::Component>> panes;
    juce::Component* render = nullptr;
};

//==============================================================================
class LichEditor : public sk::ui::Editor
{
public:
    explicit LichEditor (LichProcessor& p);

private:
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void selectStage (int stage);
    void openExtras();

    LichProcessor& typed;
    LichMap map;
    LichChain* chain = nullptr;
    LichStageCard* stageCard = nullptr;
    juce::Component* gear = nullptr;
    int stage = 2;
};
