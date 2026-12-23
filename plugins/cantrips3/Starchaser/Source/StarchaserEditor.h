#pragma once

#include "StarchaserProcessor.h"
#include "SkRiteWide.h"
#include "SkRiteSound.h"
#include <array>
#include <functional>

//==============================================================================
// A night sky: the bed laid out over its hours. Every event of the schedule is a star (its colour is its sound, its height its pitch, its
// size its level), a dashed arc is the sun, a line runs along it while you audition and the stars light as it passes. Click the empty sky to
// place a star of your own (the selected sound, at that time and pitch); right-click one to remove it.
class StarchaserStage : public sk::rite::Stage
{
public:
    explicit StarchaserStage (StarchaserProcessor& p);

    stc::Dsp::View view {};
    bool haveView = false;
    int selected = 0;

    std::function<bool()> mayPlace;   // false: the selected row has no sound to place

    void paint (juce::Graphics& g) override { draw (g); }
    static juce::Colour slotColour (int s);

private:
    juce::Rectangle<float> skyRect() const { return getLocalBounds().toFloat().reduced (0.5f); }
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent&) override;
    float pitchRange() const;

    StarchaserProcessor& typed;
};

//==============================================================================
// One sound: its colour, its name over a small picture of it, its Habit, Rate and Level, and ARM, LOAD and CLEAR (then BACK).
class StarRow : public juce::Component, public juce::SettableTooltipClient
{
public:
    struct State { juce::String name; bool filled = false, selected = false, dropHere = false, canUndo = false; int arm = 0; float level = 0.0f; };   // arm: 0 idle, 1 armed, 2 recording
    StarRow (StarchaserProcessor& p, int slot);
    void show (const State& s);
    void resized() override;
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;

    std::function<void()> onSelect;
    std::array<float, 48> peaks {};
    sk::rite::RiteButton arm { "ARM" }, load { "LOAD" }, clear { "CLEAR" };

    static constexpr int kName = 140, kHabit = 80, kRate = 84, kLevel = 84;   // the columns
private:
    juce::Rectangle<int> habitRect() const { return { kName + 4, (getHeight() - 24) / 2, kHabit, 24 }; }
    void habitMenu();
    StarchaserProcessor& typed;
    int slot;
    State state;
    bool shownOnce = false;
    sk::rite::wide::Level rate, level;
};

//==============================================================================
// Starchaser 1.7.0: the wide Rite (SkRiteWide.h). The sky across the top, the eight sounds as rows under it, what scatters them on the right.
// The gear holds only Light mode, Play with song, Dry, Ceiling and Lock random.
class StarchaserEditor : public sk::rite::wide::Window, public juce::FileDragAndDropTarget
{
public:
    explicit StarchaserEditor (StarchaserProcessor& p);

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    void fileDragMove (const juce::StringArray&, int, int y) override { dropRow = rowAt (y); showRows(); }
    void fileDragEnter (const juce::StringArray& f, int x, int y) override { fileDragMove (f, x, y); }
    void fileDragExit (const juce::StringArray&) override { dropRow = -1; showRows(); }

private:
    struct Kept { std::vector<float> audio; double rate = 48000.0; float peak = 0.0f; juce::String name; };

    void follow() override;
    void status (juce::String& s) override;
    void footer (juce::String& left, juce::String& right) override;
    int rowAt (int y) const;   // the row under a dropped file (the sky: the selected one)
    void loadFiles (const std::vector<std::pair<int, juce::File>>& files);
    void browse (int slot);
    void clearOrBack (int slot);
    void refreshSounds();
    void showRows();
    void setName (int slot, const juce::String& n);
    juce::String nameOf (int slot) const;
    bool any() const { for (bool f : filled) if (f) return true; return false; }

    StarchaserProcessor& typed;
    StarchaserStage stage;
    std::array<std::unique_ptr<StarRow>, stc::kSlots> rows;
    std::array<sk::rite::wide::Label, 3> heads { sk::rite::wide::Label { "Habit" }, sk::rite::wide::Label { "Rate /min" }, sk::rite::wide::Label { "Level dB" } };
    std::array<float, stc::kSlots> lastHabit {};
    std::array<bool, stc::kSlots> filled {};
    std::array<double, stc::kSlots> seconds {};
    std::array<Kept, stc::kSlots> cleared;            // what CLEAR took away, until the window closes
    sk::rite::TakeSet<StarchaserProcessor> set;
    sk::rite::DragSet chip;
    sk::rite::RiteButton *playButton = nullptr, *clearStars = nullptr;
    std::unique_ptr<juce::FileChooser> chooser;
    int msgTicks = 0, lastMem = -1, lastCaptures = -1, lastArmed = 0, dropRow = -1;
    juce::String msg;
};
