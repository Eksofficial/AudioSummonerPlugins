#pragma once

#include "ReliquaryProcessor.h"
#include "SkUI.h"
#include "SkRender.h"

//==============================================================================
// The relic on its altar, drawn in ink: it shakes as it rings, cracks with
// age, and the notes it plays glow beneath it. Drop a sound anywhere to make
// it the mallet; click the relic to ring it; drag the chip out to your DAW.
class RelicMap : public sk::ui::MapBase, public juce::FileDragAndDropTarget
{
public:
    explicit RelicMap (ReliquaryProcessor& p);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropping = false; repaint(); }
    void filesDropped (const juce::StringArray& files, int, int) override;

    void browse();
    void forget();
    juce::String soundLabel() const;

private:
    void tick() override;
    juce::Rectangle<float> cardRect() const { return { 12.0f, 12.0f, 250.0f, 54.0f }; }
    juce::Rectangle<float> relicRect() const { return { 120.0f, 78.0f, (float) getWidth() - 240.0f, (float) getHeight() - 140.0f }; }
    void drawRelic (juce::Graphics& g, int relic, juce::Rectangle<float> r, float shake);
    void showError (const juce::String& e) { error = e; errorAge = 0.0f; }

    ReliquaryProcessor& typed;
    rlq::Dsp::View view {};
    bool haveView = false;
    sk::render::OneShot<ReliquaryProcessor, rlq::Dsp> shot;
    sk::ui::TextButton ringButton { "RING" }, armButton { "ARM INPUT" };
    bool dropping = false, cardHover = false, relicHover = false;
    juce::String error;
    float errorAge = 9.0f;
    std::array<float, rlq::Dsp::NB> shown {};
};

//==============================================================================
class ReliquaryEditor : public sk::ui::Editor
{
public:
    explicit ReliquaryEditor (ReliquaryProcessor& p);

private:
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    ReliquaryProcessor& typed;
    RelicMap map;
};
