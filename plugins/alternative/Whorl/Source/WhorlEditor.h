#pragma once

#include "WhorlProcessor.h"
#include "SkUI.h"
#include <array>
#include <vector>

//==============================================================================
// The wide Hand (frame 3) in rust. Two Hands, switched from the plate (SOUND / MOTION):
//   SOUND:  the plate is the whorl (spiral arms that turn with the pitch and Motion, rings for the echoes, a halo for the
//           reverb, speckle for the texture, a tint for the colour; it freezes when Freeze is on) with the delay Range list,
//           the two Hand buttons and FREEZE; under it six cards: DELAY, REVERB, PITCH and MOD, TEXTURE, COLOR, MIX.
//   MOTION: the plate is the modulation matrix: four sources (LFO 1, LFO 2, the envelope follower, the random source) by
//           eight destinations, each cell a bar you drag (double-click clears it), with each source live in its header and
//           what each destination is being moved by now at the right; under it the sources' own settings.
class WhorlMap : public sk::ui::MapBase
{
public:
    explicit WhorlMap (WhorlProcessor& p);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;

    void setHand (int h) { hand = h; repaint(); }
    const whl::Dsp::View& currentView() const { return view; }
    bool hasView() const { return haveView; }

private:
    void tick() override;
    void paintScene (juce::Graphics& g);
    void paintMatrix (juce::Graphics& g);
    juce::Rectangle<float> cell (int s, int d) const { return { 256.0f + (float) s * 124.0f, 36.0f + (float) d * 21.0f, 120.0f, 19.0f }; }
    bool cellAt (juce::Point<float> p, int& s, int& d) const;
    void setCellFromX (float x);

    WhorlProcessor& typed;
    whl::Dsp::View view {};
    bool haveView = false;
    int hand = 0, dragS = -1, dragD = -1, hoverS = -1, hoverD = -1;
    float t = 0.0f, rot = 0.0f, levelSm = 0.0f;
    juce::Image card;
};

//==============================================================================
class WhorlEditor : public sk::ui::Editor
{
public:
    explicit WhorlEditor (WhorlProcessor& p);

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void switchHand (int h);

    WhorlProcessor& typed;
    WhorlMap map;
    sk::ui::TextButton* handButton[2] = { nullptr, nullptr };
    sk::ui::TextButton* freezeButton = nullptr;
    std::vector<juce::Component*> soundOnly;   // the plate's widgets that belong to the SOUND Hand
};
