#pragma once

#include "StarchaserProcessor.h"
#include "SkRite.h"
#include "SkRiteSound.h"
#include <array>
#include <functional>

//==============================================================================
// A night sky. On top the bed laid out over its hours: every event of the schedule is a star (its colour is its sound, its height
// its pitch, its size its level), a dashed arc is the sun, a line runs along it while you audition and the stars light as it passes.
// Click the empty sky to place a star of your own (the selected sound, at that time and pitch); right-click one to remove it.
// Under the sky eight tiles, one per recording: drop sound files on them (several files fill the tiles from the one you drop on) or
// click a tile and ARM INPUT, then play the sound on the track. The selected tile has its Habit, Rate and Level under it.
class StarchaserStage : public sk::rite::Stage, public juce::FileDragAndDropTarget
{
public:
    explicit StarchaserStage (StarchaserProcessor& p);

    stc::Dsp::View view {};
    bool haveView = false;
    int selected = 0;
    std::array<std::array<float, 40>, stc::kSlots> peaks {};   // a small picture of each recording
    std::array<bool, stc::kSlots> filled {};
    std::function<void (const std::vector<std::pair<int, juce::File>>&)> onFiles;   // (all the files of one drop together: one change to the memory)

    void paint (juce::Graphics& g) override { draw (g); }

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; }
    void fileDragExit (const juce::StringArray&) override { dropping = false; }

    static juce::Rectangle<float> skyRect()           { return { 18.0f, 14.0f, 484.0f, 208.0f }; }
    static juce::Rectangle<float> tileRect (int i)    { return { 38.0f + 56.0f * (float) i, 232.0f, 52.0f, 58.0f }; }
    static juce::Rectangle<float> habitRect()         { return { 38.0f, 300.0f, 132.0f, 20.0f }; }
    static juce::Rectangle<float> rateRect()          { return { 180.0f, 300.0f, 150.0f, 20.0f }; }
    static juce::Rectangle<float> levelRect()         { return { 340.0f, 300.0f, 140.0f, 20.0f }; }

    static juce::Colour slotColour (int s);

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent&) override;
    void stageDrag (juce::Point<float> p, const juce::MouseEvent&) override;
    void stageUp (juce::Point<float>, const juce::MouseEvent&) override { dragEnd(); drag = 0; }
    int tileAt (juce::Point<float> p) const { for (int i = 0; i < stc::kSlots; ++i) if (tileRect (i).contains (p)) return i; return -1; }
    float pitchRange() const;
    void setBar (juce::Point<float> p);

    StarchaserProcessor& typed;
    bool dropping = false;
    int drag = 0;               // 1 = rate bar, 2 = level bar
};

//==============================================================================
class StarchaserEditor : public sk::rite::Editor
{
public:
    explicit StarchaserEditor (StarchaserProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;
    void footer (juce::String& left, juce::String& right) override;
    void refreshPeaks();

    StarchaserProcessor& typed;
    StarchaserStage stage;
    sk::rite::TakeSet<StarchaserProcessor> set;
    sk::rite::DragSet chip;
    sk::rite::RiteButton* armButton = nullptr;
    sk::rite::RiteButton* playButton = nullptr;
    int msgTicks = 0, lastMem = -1;
    juce::String msg;
};
