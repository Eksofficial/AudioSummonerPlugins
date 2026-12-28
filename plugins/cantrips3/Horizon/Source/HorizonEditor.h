#pragma once

#include "HorizonProcessor.h"
#include "SkRite.h"
#include "SkRiteSound.h"
#include <vector>

//==============================================================================
// A plate in black and white. The black hole stands in a frame of fine lines with its disc of streaks seen edge-on and its light
// bent over and under it; the disc turns faster and the hole grows as the sound falls in. Under it the plugin's name in a big
// serif that is eaten by the Decay setting (and by the erosion while it plays). SOUND: drop a sound on the plate to fall with it.
// LIVE (1.7.0): the passing track runs into the hole; a click lets it fall, another brings it back.
class HorizonStage : public sk::rite::Stage, public juce::FileDragAndDropTarget, public juce::SettableTooltipClient
{
public:
    explicit HorizonStage (HorizonProcessor& p);

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; }
    void fileDragExit (const juce::StringArray&) override { dropping = false; }

    void paint (juce::Graphics& g) override { draw (g); }
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override { overTab = -1; }
    juce::String getTooltip() override;

    std::function<void (const juce::File&)> onFile;
    hzn::Dsp::View view {};
    bool haveView = false, live = true;
    std::function<void()> onTab;

private:
    static inline const juce::Rectangle<float> kPlate { 22.0f, 28.0f, 476.0f, 196.0f };
    static juce::Rectangle<float> tab (int i) { return { 176.0f + 84.0f * (float) i, 2.0f, 80.0f, 19.0f }; }
    bool passing() const;
    void drawPassing (juce::Graphics& g, juce::Rectangle<float> plate, float u);
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void drawHole (juce::Graphics& g, juce::Rectangle<float> plate, float u, float erode, float lvl);
    void drawWord (juce::Graphics& g, juce::Rectangle<float> r, float erode);

    HorizonProcessor& typed;
    float levelSm = 0.0f, uSm = 0.0f, rateSm = 1.0f, erodeSm = 0.0f;
    double phase = 0.0;
    bool dropping = false;
    int overTab = -1;
};

//==============================================================================
// A key of the LIVE row: a plain one (parameter -1), or a choice with its name on the left, its value on the right and a list under it.
class LiveKey : public juce::Button
{
public:
    LiveKey (HorizonProcessor& p, int parameter, const juce::String& caption);
    void paintButton (juce::Graphics& g, bool over, bool down) override;
    void refresh() { if (param >= 0 && juce::roundToInt (typed.getParam (param)) != shown) repaint(); }
private:
    void choose();
    HorizonProcessor& typed;
    int param, shown = -1;
    juce::String caption;
};

//==============================================================================
class HorizonEditor : public sk::rite::Editor
{
public:
    explicit HorizonEditor (HorizonProcessor& p);

private:
    void showTab();
    void tick() override;
    void status (juce::String& s) override;
    void footer (juce::String& left, juce::String& right) override;

    HorizonProcessor& typed;
    HorizonStage stage;
    LiveKey fallKey, lengthKey, backKey;   // the LIVE row
    sk::rite::Node* timeDial = nullptr;
    sk::rite::SoundBox<HorizonProcessor> sound;
    sk::rite::TakeSet<HorizonProcessor> set;
    sk::rite::DragSet chip;
    sk::rite::RiteButton* armButton = nullptr;
    sk::rite::RiteButton* playButton = nullptr;
    bool tabChosen = false;
    int lastCaptures = -1;
    int playAfter = -1;   // a dropped file plays once the engine has its memory (the view's memVersion moves on)
    juce::String msg;
    int msgTicks = 0;
};
