#pragma once

#include "VaneProcessor.h"
#include "SkGameKit.h"
#include "SkRiteSound.h"

// Vane's window: Temper's console, with the room as the main screen (a top-down 7.1 room: drag a speaker's dot up and down to set its own cutoff).
class VaneConsole : public sk::con::Console, public juce::FileDragAndDropTarget
{
public:
    static constexpr int kW = 900, kH = 624 + sk::con::Console::kPathShift;
    explicit VaneConsole (VaneProcessor& p);

    void tick() override;
    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void levels (float& level, bool& clipped) override { level = haveView ? juce::jmax (view.inLevel, view.outLevel) : 0.0f; clipped = haveView && view.outLevel >= 0.98f; }

private:
    class Hit;                                                  // the mouse over the room screen
    void drawRoom (juce::Graphics& g, juce::Rectangle<float> r);
    void drawStatus (juce::Graphics& g, juce::Rectangle<float> r);
    void drawHex (juce::Graphics& g, juce::Rectangle<float> r);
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
    std::vector<sk::path::Block> pathBlocks() const;
    sk::game::MeterState meters;
    sk::game::Touch roomTouch;
    sk::con::Key* cycleKey (int param, juce::Rectangle<int> b);
    std::vector<std::pair<sk::con::Key*, int>> cycles;
    juce::Point<float> speakerAt (juce::Rectangle<float> r, int slot) const;
    bool active (int slot) const;

    VaneProcessor& typed;
    vne::Dsp::View view {};
    bool haveView = false;
    bool compactRoom = false;                                   // the room drawn small as the shared graph
    sk::con::Screen* roomScreen = nullptr;
    sk::con::Screen* statusScreen = nullptr;
    sk::con::Screen* hexScreen = nullptr;
    std::unique_ptr<juce::Component> hit;
    sk::rite::SoundBox<VaneProcessor> sound;
    sk::rite::TakeSet<VaneProcessor> set;
    sk::rite::DragSet chip;
    sk::con::Key* armKey = nullptr;
    juce::String msg; int msgTicks = 0, lastCaptures = -1, blinkT = 0;
    friend class Hit;
};
