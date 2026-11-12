#pragma once

#include "InfernoProcessor.h"
#include "SkUI.h"
#include <array>
#include <vector>

//==============================================================================
// The map has three views (the buttons at its top right):
//  PIT    the pit seen from above and a little in front: nine rings, Limbo the rim and Treachery the frozen
//         heart. Each band glows with how much of its circle is blended in and how loud it is; an ember
//         spirals down to the depth you are at. Drag to descend, right-click (or Ctrl-click) a ring to
//         switch its circle off.
//  SPELL  the wiring: the input, the nine circles and the output on a ring. In Spell mode tap a node, then
//         another, to draw (or erase) a line; in the other modes it shows the wiring Descent or Abyss implies.
//  MOD    modulation: six sources on the left, five targets on the right, live values on both. Tap a source,
//         then a target, to wire them; set the amounts with ROUTINGS on THE WEB card.
// The labels follow the style: Grimoire is English, Classic is Italian.
class InfernoMap : public sk::ui::MapBase
{
public:
    explicit InfernoMap (InfernoProcessor& p);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

private:
    enum class View { pit, spell, mod };
    struct NodeSpot { juce::Point<float> p; float angle = 0.0f; };

    void tick() override;
    void paintPit (juce::Graphics& g);
    void paintSpell (juce::Graphics& g);
    void paintMod (juce::Graphics& g);
    void hint (juce::Graphics& g, const juce::String& text);
    float depthAt (juce::Point<float> p) const;
    int circleAt (juce::Point<float> p) const;
    juce::Path ringPath (int i) const;
    juce::Point<float> centreOf (float depth) const;
    float radiusOf (float depth) const;

    NodeSpot spellSpot (int node) const;     // 0 = input, 1..9 = circles, 10 = output
    NodeSpot modSpot (int node) const;       // 0..5 = sources, 6..10 = targets
    int nodeAt (juce::Point<float> p) const;
    std::vector<std::pair<int, int>> wires() const;   // the lines now (or the ones Descent / Abyss imply)
    void toggleWire (int from, int to);
    void toggleRouting (int src, int dst);
    void runAction();

    InfernoProcessor& typed;
    inf::Dsp::View view {};
    bool haveView = false;
    bool dragging = false;
    View viewNow = View::pit;
    int pick = -1;
    sk::ui::TextButton btnPit { "PIT", true }, btnSpell { "SPELL", true }, btnMod { "MOD", true };
    sk::ui::TextButton btnAct { "CLEAR WIRES" };
    std::array<juce::Point<float>, 28> trail {};
    int trailN = 0;
};

//==============================================================================
// A small gold caption on the plate (MODE, TEMPO); it does not take clicks.
class InfernoCaption : public juce::Component
{
public:
    explicit InfernoCaption (const juce::String& t) : text (t) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics& g) override;
private:
    juce::String text;
};

// The gear in the plate's corner: Lock Randomness and RESEED.
class InfernoGear : public juce::Button
{
public:
    InfernoGear() : juce::Button ("Output settings") { setTooltip ("Lock Randomness (repeatable) and RESEED."); }
    void paintButton (juce::Graphics& g, bool over, bool down) override;
};

//==============================================================================
class InfernoEditor : public sk::ui::Editor
{
public:
    explicit InfernoEditor (InfernoProcessor& p);

private:
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void openSettings();
    void openRoutings();
    InfernoProcessor& typed;
    InfernoMap map;
    juce::Component* gearButton = nullptr;
    sk::ui::TextButton* routingsButton = nullptr;
};
