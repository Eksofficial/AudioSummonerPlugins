#pragma once

#include "LeviathanProcessor.h"
#include "SkUI.h"

//==============================================================================
// The sea in cross-section: the surface (or the ice), you at your depth,
// whales far off, the siren, the undertow swirling round you, sonar rings, the creature where it swims, and the
// place's own floor. Drag up and down to dive, sideways to bring the creature
// nearer or send it away.
class LeviMap : public sk::ui::MapBase
{
public:
    explicit LeviMap (LeviathanProcessor& p);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

private:
    void tick() override;
    float surfaceY() const { return 30.0f; }
    float floorY() const { return (float) getHeight() - 22.0f; }
    static constexpr float fieldL = 190.0f, fieldR = 670.0f;
    float fieldCx() const { return 0.5f * (fieldL + fieldR); }
    float yForDepth (float d) const;
    float depthForY (float y) const;
    void drawFloor (juce::Graphics& g, int space);
    void drawCreature (juce::Graphics& g, int kind, juce::Point<float> p, float scale, float call, float facing);

    LeviathanProcessor& typed;
    lvt::Dsp::View view {};
    bool haveView = false;
    float depthShown = 20.0f;
    int lastPings = 0;
    bool dragging = false;
};

//==============================================================================
class LeviathanEditor : public sk::ui::Editor
{
public:
    explicit LeviathanEditor (LeviathanProcessor& p);

private:
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void openExtras();
    LeviathanProcessor& typed;
    LeviMap map;
    juce::Component* gearButton = nullptr;
};
