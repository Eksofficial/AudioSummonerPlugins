#pragma once

#include "LegionProcessor.h"
#include "SkUI.h"
#include "SkBank.h"
#include "SkFolderUI.h"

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
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

    const lgn::Dsp::View& current() const { return view; }
    bool hasView() const { return haveView; }
    // 2.9: the map has little writing on the plate; blow it up (the button in the field's corner) for all of it
    juce::Rectangle<int> expandSpot() const override;

private:
    static constexpr int NE = lgn::Dsp::NE;
    static constexpr int NF = lgn::Dsp::NF;
    static constexpr int NBan = lgn::Dsp::NBan;

    void tick() override;
    // the field on the plate (the wide Hand's 860 x 212): its rectangle, size, and a plate point in the field's own coordinates
    juce::Rectangle<float> fieldRect() const;
    float fW() const;
    float fH() const;
    juce::Point<float> inField (juce::Point<float> p) const;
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
    bool gesturing = false;             // a mouse gesture began on the field
    bool dragLocked = false;            // you have walked away from the start: the field can't be dragged
    std::array<float, NBan> bearing0 {};
    float dist0 = 15.0f;
    std::vector<int> gestureIds;
};

//==============================================================================
// The SOUNDS button's pop-up: the bank of sounds (drop files on a row or a tile), Build From Input and the three sound
// rows. It is what the old SOUNDS tab held.
class LegionSounds : public juce::Component
{
public:
    explicit LegionSounds (LegionProcessor& p);
    void paint (juce::Graphics& g) override;
    void resized() override;
    sk::ui::SoundBank<LegionProcessor>& soundBank() { return bank; }

private:
    sk::ui::ToggleRow fromInput;
    sk::ui::SoundBank<LegionProcessor> bank;
    sk::ui::FolderPicker<LegionProcessor> folder;
    sk::ui::Row weight, pitchSpread, variation;
};

//==============================================================================
class LegionEditor : public sk::ui::Editor, public juce::FileDragAndDropTarget
{
public:
    explicit LegionEditor (LegionProcessor& p);

    // files dragged over the window open the SOUNDS pop-up; drop them on a row or a tile there
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray& files, int x, int y) override;
    void filesDropped (const juce::StringArray&, int, int) override {}

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void switchHand (int h);
    void openSounds();

    LegionProcessor& typed;
    LegionMap map;
    sk::ui::TextButton* listenButton = nullptr;
    sk::ui::TextButton* handButton[2] = { nullptr, nullptr };
    sk::ui::Row* journeyRow = nullptr;
    juce::Component* soundsButton = nullptr;
    juce::Component::SafePointer<LegionSounds> sounds;
    bool wantFold = false, askedSounds = false;
};
