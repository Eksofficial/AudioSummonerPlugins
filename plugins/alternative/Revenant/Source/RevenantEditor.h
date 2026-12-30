#pragma once

#include "RevenantProcessor.h"
#include "SkRiteWide.h"
#include "SkRiteSound.h"
#include <vector>

//==============================================================================
// The vigil. The disc is a strip of time: the last few seconds of what comes out, the voice as pale columns and
// the swell as dark violet ones, 'now' at the right. Each swell climbs toward the voice it announces. Drop a sound
// on it to render it with its swells (drag the result out).
class RevenantStage : public sk::rite::Stage, public juce::FileDragAndDropTarget
{
public:
    explicit RevenantStage (RevenantProcessor& p);
    void paint (juce::Graphics& g) override { sk::rite::wide::plate (g, getLocalBounds().toFloat(), {}); draw (g); }

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; }
    void fileDragExit (const juce::StringArray&) override { dropping = false; }

    std::function<void (const juce::File&)> onFile;
    std::vector<float> wave;       // the sound's peaks, set by the editor
    rev::Dsp::View view {};
    bool haveView = false;

private:
    static juce::Point<float> mid() { return { 144.0f, 134.0f }; }
    void update (float dt) override;
    void draw (juce::Graphics& g) override;

    RevenantProcessor& typed;
    float levelSm = 0.0f, stateSm = 0.0f;
    bool dropping = false;
};

//==============================================================================
// The two modes, each with what it does in a line. (Neither is lit in a project saved in the old Tension mode.)
class RevenantModes : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit RevenantModes (RevenantProcessor& p);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override { hoverTo (at (e.position)); }
    void mouseExit (const juce::MouseEvent&) override { hoverTo (-1); }
    void follow() { const int m = (int) std::lround (typed.getParam (rev::pMode)); if (m != shown) { shown = m; repaint(); } }

private:
    static constexpr int kTiles = 2;
    juce::Rectangle<float> tile (int i) const;
    int at (juce::Point<float> p) const { for (int i = 0; i < kTiles; ++i) if (tile (i).contains (p)) return i; return -1; }
    void hoverTo (int i) { if (i != hover) { hover = i; repaint(); } }
    RevenantProcessor& typed;
    int hover = -1, shown = -1;
};

//==============================================================================
// Revenant 2.9.0: the wide Rite (SkRiteWide.h). The mode across the top, the vigil and your sound on the left; on the right the swell in
// two rows of dials, what only Live uses, and the levels. The gear holds only Light mode and Lock random.
class RevenantEditor : public sk::rite::wide::Window
{
public:
    explicit RevenantEditor (RevenantProcessor& p);

private:
    void follow() override;
    void status (juce::String& s) override;
    void audition();
    void say (const juce::String& t) { msg = t; msgTicks = 30; }

    RevenantProcessor& typed;
    RevenantModes modes;
    RevenantStage stage;
    sk::rite::SoundBox<RevenantProcessor> sound;
    sk::rite::TakeSet<RevenantProcessor> set;
    sk::rite::DragSet chip;
    sk::rite::wide::SoundName soundName;
    sk::rite::wide::Label lookName { "Look-ahead" };
    sk::rite::RiteButton *armButton = nullptr, *playButton = nullptr, *forgetButton = nullptr;
    std::vector<juce::Component*> swell, live;   // what the old Tension mode does not use, what only Live uses
    int lastCaptures = -1;
    int wantPlay = 0;   // AUDITION is asked for: 1 = as soon as the render is ready; more = first give a new file a moment to arrive
    juce::String msg;
    int msgTicks = 0;
};
