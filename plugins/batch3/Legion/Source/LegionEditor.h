#pragma once

#include "LegionProcessor.h"
#include "SkUI.h"
#include "SkBank.h"

//==============================================================================
// The field, heading-up (2.0): you near the bottom, the way the army marches is
// up, and the ground, the road and whatever stands by it (trees, rocks, houses,
// water) scroll past as the army walks. Your army in its banner colours, the foe
// in crimson with a wedge showing where you hear it from and a label (how many,
// how far, which o'clock, what it is doing). The view zooms to fit. Drag a
// banner to aim it, the foe's banner to place the foe, the field for distance /
// wheel. In camp (2.1) night falls, tents go up about you, the fire burns just
// ahead and the horses stand behind.
class LegionMap : public sk::ui::MapBase
{
public:
    explicit LegionMap (LegionProcessor& p);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

    const lgn::Dsp::View& current() const { return view; }
    bool hasView() const { return haveView; }

private:
    static constexpr int NE = lgn::Dsp::NE;
    static constexpr int NF = lgn::Dsp::NF;
    static constexpr int NBan = lgn::Dsp::NBan;

    void tick() override;
    juce::Point<float> centre() const;
    float maxRadius() const;
    float pxPerM() const;
    float toRadius (float metres) const;
    float toMetres (float radius) const;
    juce::Point<float> toScreen (float xm, float ym) const;
    juce::Point<float> bannerPoint (int b) const;
    juce::Point<float> foePoint() const;
    int bannerAt (juce::Point<float> p) const;
    bool foeAt (juce::Point<float> p) const;
    bool foeDraggable() const;

    void drawScenery (juce::Graphics& g, int env, float travel);
    void drawFoe (juce::Graphics& g);
    void drawCamp (juce::Graphics& g, float camp);
    void drawSpeakers (juce::Graphics& g, juce::Point<float> c);
    void drawStatus (juce::Graphics& g);
    void drawShield (juce::Graphics& g, juce::Point<float> p, float facing, float s, float act, float alpha, juce::Colour c);
    void drawBanner (juce::Graphics& g, juce::Point<float> p, juce::Colour col, const juce::String& numeral, bool hot);

    void gestureBegin (std::initializer_list<int> ids);
    void gestureEnd();

    LegionProcessor& typed;
    lgn::Dsp::View view {};
    bool haveView = false;
    std::array<juce::Point<float>, NE> shown {}, vel {};
    std::array<float, NE> act {};
    std::array<bool, NE> placed {};
    float viewM = 60.0f;                // metres from you to the top edge (the view zooms to fit)
    bool zoomed = false;

    int dragBanner = -1;                // -1 = dragging the field
    bool dragFoe = false;
    bool dragLocked = false;            // you have walked away from the start: the field can't be dragged
    std::array<float, NBan> bearing0 {};
    float dist0 = 15.0f;
    std::vector<int> gestureIds;
};

//==============================================================================
class LegionEditor : public sk::ui::Editor, public juce::FileDragAndDropTarget
{
public:
    explicit LegionEditor (LegionProcessor& p);

    // files dragged over the window open the SOUNDS tab; drop them on a row or a tile there
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray& files, int x, int y) override;
    void filesDropped (const juce::StringArray&, int, int) override {}

private:
    static constexpr int kSoundsTab = 6;

    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;

    LegionMap map;
    sk::ui::TextButton* listenButton = nullptr;
    sk::ui::Row* journeyRow = nullptr;
    sk::ui::SoundBank<LegionProcessor>* bank = nullptr;
    bool wantFold = false;
};
