#pragma once

#include "CastboundProcessor.h"
#include "SkUI.h"
#include "SkRender.h"

//==============================================================================
// The casting field, from above: you in the middle, the target where you drag
// it, the flight path, the spell flying, and the five stages on a timeline.
// Drop a sound anywhere on it to bind it to the spell. A single row along the
// top holds the sound card (waveform, click to load), the scroll to drag out to
// your DAW, and CAST; arming the input is on the SPELL page.
class CastMap : public sk::ui::MapBase, public juce::FileDragAndDropTarget
{
public:
    explicit CastMap (CastboundProcessor& p);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropping = false; repaint(); }
    void filesDropped (const juce::StringArray& files, int, int) override;

    void browse();
    void forget();
    juce::String soundLabel() const;
    int armState() const { return view.recording ? 2 : (view.armed ? 1 : 0); }

private:
    void tick() override;
    juce::Rectangle<float> cardRect() const { return { 12.0f, 12.0f, 250.0f, 54.0f }; }
    juce::Rectangle<float> arenaRect() const;
    juce::Rectangle<float> timelineRect() const;
    float radius() const;
    juce::Point<float> toScreen (double xm, double ym) const;
    void showError (const juce::String& e) { error = e; errorAge = 0.0f; }

    CastboundProcessor& typed;
    cbd::Dsp::View view {};
    bool haveView = false;
    sk::render::OneShot<CastboundProcessor, cbd::Dsp> shot;
    sk::ui::TextButton castButton { "CAST" };
    bool dropping = false, cardHover = false, draggingTarget = false;
    juce::String error;
    float errorAge = 9.0f;
    std::array<juce::Point<float>, 18> orbTrail {};
    int orbN = 0, lastStage = -1;
    float impactAge = 9.0f;
    juce::Point<float> impactAt;
    struct Mote { float a = 0, r = 0, life = 0, spin = 0; };
    std::array<Mote, 40> motes {};
    juce::Random rnd;
};

//==============================================================================
class CastboundEditor : public sk::ui::Editor
{
public:
    explicit CastboundEditor (CastboundProcessor& p);

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    CastboundProcessor& typed;
    CastMap map;
    sk::ui::TextButton* armPageButton = nullptr;
    int lastEl = -1, lastArm = -1;
};
