#pragma once

#include "FarcallProcessor.h"
#include "SkUI.h"
#include <array>
#include <vector>

//==============================================================================
// The plate of the wide Hand (860 x 212). Left and right: the option lists (Space, Motion with GO,
// Haunted, Barrier, Material; the editor places them). Middle: the field: you on the left, the bell
// where the Distance puts it (drag it), a wall between when something stands in the way, rings
// crossing to you. (The bound sound, PLAY / LOAD / FORGET and the dragged set are gone: Farcall
// works on the track, live.) The three cards under the plate draw their own pictures from the same view.
class FarcallMap : public sk::ui::MapBase
{
public:
    explicit FarcallMap (FarcallProcessor& p);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;


    const fcl::Dsp::View& currentView() const { return view; }
    bool hasView() const { return haveView; }


private:
    void tick() override;
    juce::Rectangle<float> fieldRect() const { return { 332.0f, 128.0f, 304.0f, 76.0f }; }
    float fieldX (float distPct) const;
    void drawBloom (juce::Graphics& g, juce::Point<float> centre, float radius, float energy, float visibility, int material = 0);   // material: the flower takes its colour (0 = the orange it always had)

    FarcallProcessor& typed;
    fcl::Dsp::View view {};
    bool haveView = false, draggingBell = false;
    std::vector<float> waves;        // rings travelling from the bell to you, 0..1
    float waveT = 0.0f, levelSm = 0.0f;
    juce::Image card;   // the plate's backdrop (SkCard.h), made on the first paint
};

//==============================================================================
class FarcallEditor : public sk::ui::Editor
{
public:
    explicit FarcallEditor (FarcallProcessor& p);

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void openExtras();

    FarcallProcessor& typed;
    FarcallMap map;
    juce::Component* gearButton = nullptr;
    sk::ui::TextButton* goButton = nullptr;
    sk::ui::Row *bodyRow = nullptr, *echoRow = nullptr, *whisperRow = nullptr, *presenceRow = nullptr, *weatherRow = nullptr;   // greyed while their switch is off
    float moveGlow = 0.0f, outGlow = 0.0f;   // card I lights while the sound moves, card IV while the limiter takes level off
};
