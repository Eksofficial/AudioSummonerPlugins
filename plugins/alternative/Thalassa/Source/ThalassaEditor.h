#pragma once

#include "ThalassaProcessor.h"
#include "SkUI.h"
#include "SkRender.h"
#include "SkBank.h"
#include <array>

//==============================================================================
// The plate of the wide Hand (860 x 212), in the dark: the left column holds the Perspective list, Width
// and a line on where you are; the middle is the picture of the water (a cross-section with the rays your
// sound takes, and a sonar scope with the creatures, ships and pings out in the murk); the right column
// holds the Calls list, Size and Travel Time, CALL and PING, and RECORDINGS. Drop sound files on the plate
// to fill the recordings.
class ThalassaMap : public sk::ui::MapBase, public juce::FileDragAndDropTarget
{
public:
    explicit ThalassaMap (ThalassaProcessor& p);

    void paint (juce::Graphics& g) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropping = false; repaint(); }
    void filesDropped (const juce::StringArray& files, int, int) override;

    int loadedCount() const;
    sk::ui::TextButton recButton { "RECORDINGS" };

private:
    void tick() override;
    void paintSection (juce::Graphics& g, juce::Rectangle<float> r);
    void paintScope (juce::Graphics& g, juce::Point<float> c, float radius);

    ThalassaProcessor& typed;
    tha::Dsp::View view {};
    bool haveView = false, dropping = false;
    sk::ui::TextButton callButton { "CALL" }, pingButton { "PING" };
    float clockT = 0.0f, flash = 0.0f, pingFlash = 0.0f;
    int lastCalls = -1, lastPings = -1, lastCracks = -1;
    juce::String error;
    float errorAge = 9.0f;
    struct Mote { float x = 0, y = 0, s = 0, v = 0; };
    std::array<Mote, 40> motes2 {};
    std::array<float, 24> seabedBumps {};
};

//==============================================================================
class ThalassaEditor : public sk::ui::Editor
{
public:
    explicit ThalassaEditor (ThalassaProcessor& p);

private:
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void openExtras();
    void openRecordings();
    ThalassaProcessor& typed;
    ThalassaMap map;
    juce::Component* gearButton = nullptr;
};
