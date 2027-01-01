#pragma once

#include "VaneProcessor.h"
#include "VaneWords.h"
#include "SkGameKit.h"
#include "SkRiteSound.h"

// Vane's window (1.19.0, the path pad): a tall glass with the room in the middle (a top-down 7.1 room: drag a speaker's dot up and down to set its own cutoff,
// drag the room to place the Orbit's bright spot) and the filter's cells down both sides; the room's place, Vane's status and the speakers in cards under it.
class VaneConsole : public sk::con::Console, public juce::FileDragAndDropTarget
{
public:
    static constexpr int kH = 624;
    explicit VaneConsole (VaneProcessor& p);

    void tick() override;
    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void levels (float& level, bool& clipped) override { level = haveView ? juce::jmax (view.inLevel, view.outLevel) : 0.0f; clipped = haveView && view.outLevel >= 0.98f; }

private:
    class Hit;                                                  // the mouse over the room screen
    void drawRoom (juce::Graphics& g, juce::Rectangle<float> r, bool compact = false);
    void drawShape (juce::Graphics& g, juce::Rectangle<float> r);
    class ShapeDrag;                                            // the mouse on that picture
    std::unique_ptr<juce::Component> shapeDrag;
    void drawWords (juce::Graphics& g, juce::Rectangle<float> r);
    void drawCutoffs (juce::Graphics& g, juce::Rectangle<float> r);
    void drawPath (juce::Graphics& g, juce::Rectangle<float> r);
    void drawFollow (juce::Graphics& g, juce::Rectangle<float> r);
    void drawSound (juce::Graphics& g, juce::Rectangle<float> r);
    void drawFiles (juce::Graphics& g, juce::Rectangle<float> r);
    // page 4 (GAME): the wall and the fly-by
    void drawGameRoom (juce::Graphics& g, juce::Rectangle<float> r);
    void drawWall (juce::Graphics& g, juce::Rectangle<float> r);
    void drawFlyGraph (juce::Graphics& g, juce::Rectangle<float> r);
    void drawSpeakers (juce::Graphics& g, juce::Rectangle<float> r);
    sk::game::MeterState meters;
    sk::game::Touch roomTouch;
    sk::con::Key* cycleKey (int param, juce::Rectangle<int> b);
    std::vector<std::pair<sk::con::Key*, int>> cycles;
    juce::Point<float> roomCentre (juce::Rectangle<float> r, bool compact = false) const;
    float roomRadius (juce::Rectangle<float> r, bool compact = false) const;
    juce::Point<float> speakerAt (juce::Rectangle<float> r, int slot, bool compact = false) const;
    bool active (int slot) const;
    void wordCell (juce::Rectangle<int> r, int param, std::function<juce::String()> title, std::function<vne::Word (int)> word);
    bool isIdle (int param) const;                               // turning it changes nothing just now (VaneWords.h)
    void greyIdle (sk::con::Dial* d, int param);

    VaneProcessor& typed;
    vne::Dsp::View view {};
    bool haveView = false;
    sk::con::Screen* roomScreen = nullptr;
    sk::con::Screen* statusScreen = nullptr;
    sk::con::Screen* wordScreen = nullptr;
    std::unique_ptr<juce::Component> hit;
    std::vector<std::unique_ptr<juce::Component>> extraHits;       // the same mouse over the small room above EXTRAS, EXPORT and GAME
    sk::rite::SoundBox<VaneProcessor> sound;
    sk::rite::TakeSet<VaneProcessor> set;
    sk::rite::DragSet chip;
    sk::con::Key* armKey = nullptr;
    double bpmSeen = 120.0; int bpmTicks = 0;
    juce::String msg; int msgTicks = 0, lastCaptures = -1, blinkT = 0;
    friend class Hit;
};
