#pragma once

#include "DelveProcessor.h"
#include "SkUI.h"
#include "SkRite.h"
#include "SkRiteExport.h"
#include <array>
#include <functional>

//==============================================================================
// The plate of the wide Hand (860 x 212): a map of the eight places, joined by corridors. Each is a numbered room that glows from green
// to red with its dread; the one you are in has a gold ring, the enemy circles it (closer as it comes nearer) and a ripple runs out from
// every event. Click a room to go there (the old one fades out along the corridor). Left: how the move sounds (Travel, its time, the
// Loop Length) and the chip that drags out the loops and one-shots of the place you are in. Right: Tension and Menace, the table's
// buttons (ROLL INITIATIVE / NEXT ROUND, VICTORY / REST, BLOODIED, COMBAT) and the eight cue pads. The cards under the plate are the
// place you are in (the page follows it): THE BED, THE WEIGHT, EVENTS, THE CREATURE, THE WORLD, THE OUTPUT.
class DelveMap : public sk::ui::MapBase
{
public:
    explicit DelveMap (DelveProcessor& p);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;

    const dlv::Dsp::View& currentView() const { return view; }
    bool hasView() const { return haveView; }

private:
    void tick() override;
    int roomAt (juce::Point<float> p) const;
    static juce::Point<float> roomPos (int i);
    float dreadOf (int room) const;

    struct Ripple { juce::Point<float> at; float age = 1.0f; };

    DelveProcessor& typed;
    dlv::Dsp::View view {};
    bool haveView = false;
    int hover = -1, lastEv = -1, lastEn = -1, lastPad = -1;
    float levelSm = 0.0f, combatSm = 0.0f, padFlash = 0.0f, enFlash = 0.0f, shake = 0.0f;
    std::array<Ripple, 6> ripples {};
    int nextRipple = 0;
    juce::Image card;
};

//==============================================================================
class DelveEditor : public sk::ui::Editor
{
public:
    explicit DelveEditor (DelveProcessor& p);

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;

    DelveProcessor& typed;
    DelveMap map;
    sk::rite::ExportSet<DelveProcessor> set;
    void setParamValue (int index, float value);
    sk::ui::TextButton* combatButton = nullptr;
    sk::ui::TextButton* initButton = nullptr;
    sk::ui::TextButton* restButton = nullptr;
    sk::ui::TextButton* bloodButton = nullptr;
    sk::ui::TextButton* renderButton = nullptr;
    int shownPage = -1, msgTicks = 0, renderTicks = 0;
    juce::String msg;
};
