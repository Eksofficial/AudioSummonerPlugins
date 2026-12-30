#pragma once

#include "SlumberProcessor.h"
#include "SlumberArt.h"

//==============================================================================
// The sleeper. Its bubble shows the preset, or what is happening by itself; a click holds the sound (Freeze) and lets it go again.
class SlumberScene : public sk::cantrip::Scene
{
public:
    explicit SlumberScene (SlumberProcessor& p) : Scene (p), typed (p) {}
    void rolled() { st.stir = 1.0f; }
    void kept() { st.kept = 2.5f; }

private:
    void update (float dt) override;
    void render (sk::cantrip::Pix& px) override { painter.draw (px, st); }
    void sceneDown (juce::Point<float>, const juce::MouseEvent&) override;

    SlumberProcessor& typed;
    slm::Dsp::View view {};
    slm::art::State st;
    slm::art::Painter painter;
};

//==============================================================================
// Three bars, ROLL OVER, GO BACK and KEEP. The dreams you came from are kept with the session ("dreams" in the state).
class SlumberEditor : public sk::cantrip::Editor
{
public:
    explicit SlumberEditor (SlumberProcessor& p);

    void resized() override { Editor::resized(); pair.setBounds (pair.getBounds().withHeight (28)); }   // (the row under the big button is 22 high: too low for a key's letters)

private:
    void tick() override;
    void roll();
    void goBack();
    void keep();
    int dream() const { return (int) std::lround (typed.getParam (slm::pDream)); }
    juce::String presetNow() const;
    juce::StringArray been() const;
    void setBeen (const juce::StringArray& a);

    struct Pair : public juce::Component
    {
        sk::cantrip::BigButton back { "Go Back" }, keep { "Keep" };
        Pair() { addAndMakeVisible (back); addAndMakeVisible (keep); }
        void resized() override { back.setBounds (0, 0, 82, getHeight()); keep.setBounds (88, 0, 82, getHeight()); }
    };
    SlumberProcessor& typed;
    SlumberScene scene;
    Pair pair;
    sk::cantrip::BigButton* over = nullptr;
};
