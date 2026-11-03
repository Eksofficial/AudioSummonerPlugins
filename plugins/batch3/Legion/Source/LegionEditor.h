#pragma once

#include "LegionProcessor.h"
#include "SkUI.h"
#include "SkBank.h"

//==============================================================================
// The war table: you at the centre, every copy of the sound standing exactly
// where the engine has it, shields lighting up as each one answers. Drag a
// banner to aim (and pull it in or out); drag the field to march and wheel.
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
    static constexpr int NBan = lgn::Dsp::NBan;

    void tick() override;
    juce::Point<float> centre() const;
    float maxRadius() const;
    float toRadius (float metres) const;
    float toMetres (float radius) const;
    juce::Point<float> toScreen (float xm, float ym) const;
    juce::Point<float> bannerPoint (int b) const;
    int bannerAt (juce::Point<float> p) const;
    void drawShield (juce::Graphics& g, juce::Point<float> p, float facing, float s, float act, float alpha, juce::Colour c);
    void drawBanner (juce::Graphics& g, int b, juce::Point<float> p, bool hot);

    void gestureBegin (std::initializer_list<int> ids);
    void gestureEnd();

    LegionProcessor& typed;
    lgn::Dsp::View view {};
    bool haveView = false;
    std::array<juce::Point<float>, NE> shown {};
    std::array<float, NE> act {};
    std::array<bool, NE> placed {};
    float pulse = 0.0f;

    int dragBanner = -1;                // -1 = dragging the field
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
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;

    LegionMap map;
    sk::ui::TextButton* listenButton = nullptr;
    sk::ui::Row* journeyRow = nullptr;
    sk::ui::SoundBank<LegionProcessor>* bank = nullptr;
    bool wantFold = false;
};
