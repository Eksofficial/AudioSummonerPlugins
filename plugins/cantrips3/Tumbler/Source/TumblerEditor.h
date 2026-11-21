#pragma once

#include "TumblerProcessor.h"
#include "SkRite.h"
#include "SkCard.h"
#include "SkRiteSound.h"
#include <array>
#include <functional>

//==============================================================================
// An old black card. On top, the mechanism seen from the front: its parts (pins, wheels, stages, seals or gears) standing in a row,
// each lifting and glowing when it is set, the spring over them tightening, the wear showing as cracks, a red cross when it is
// jammed, the door swinging when it opens. Under it eight tiles, one per recording (Click, Pin, Spring, Scrape, Catch, Servo, Jam,
// Release): drop sound files on them (several at once fill the tiles from the one you drop on), or click a tile and ARM INPUT, then
// play the sound on the track. Under the tiles PICK, SOLVE, WRONG, JIGGLE and RESET, and four dials.
class TumblerStage : public sk::rite::Stage, public juce::FileDragAndDropTarget
{
public:
    explicit TumblerStage (TumblerProcessor& p);

    tmb::Dsp::View view {};
    bool haveView = false;
    int selected = 0;
    std::array<std::array<float, 40>, tmb::kSlots> peaks {};   // a small picture of each recording (0 = empty)
    std::array<bool, tmb::kSlots> filled {};
    std::function<void (int slot, const juce::File&)> onFile;

    void paint (juce::Graphics& g) override { draw (g); }

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; }
    void fileDragExit (const juce::StringArray&) override { dropping = false; }

    static juce::Rectangle<float> tileRect (int i)     { return { 38.0f + 56.0f * (float) i, 206.0f, 52.0f, 62.0f }; }
    static juce::Rectangle<float> templateRect()       { return { 38.0f, 20.0f, 124.0f, 18.0f }; }
    static juce::Rectangle<float> partsRect()          { return { 170.0f, 20.0f, 90.0f, 18.0f }; }
    static juce::Rectangle<float> triggerRect()        { return { 268.0f, 20.0f, 124.0f, 18.0f }; }
    static juce::Rectangle<float> buttonRect (int i)   { return { 38.0f + 88.0f * (float) i, 276.0f, 80.0f, 20.0f }; }

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent&) override;
    void drawMechanism (juce::Graphics& g);
    int tileAt (juce::Point<float> p) const { for (int i = 0; i < tmb::kSlots; ++i) if (tileRect (i).contains (p)) return i; return -1; }

    TumblerProcessor& typed;
    juce::Image card;
    bool built = false, dropping = false;
    float shake = 0.0f, doorSm = 0.0f, flash = 0.0f;
    std::array<float, 8> liftSm {};
    int lastActions = -1;
};

//==============================================================================
class TumblerEditor : public sk::rite::Editor
{
public:
    explicit TumblerEditor (TumblerProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;
    void footer (juce::String& left, juce::String& right) override;
    void refreshPeaks();

    TumblerProcessor& typed;
    TumblerStage stage;
    sk::rite::TakeSet<TumblerProcessor> set;
    sk::rite::DragSet chip;
    sk::rite::RiteButton* armButton = nullptr;
    int lastCaptures = -1, msgTicks = 0, lastMem = -1;
    juce::String msg;
};
