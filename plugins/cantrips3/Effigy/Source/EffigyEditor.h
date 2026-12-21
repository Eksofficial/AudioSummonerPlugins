#pragma once

#include "EffigyProcessor.h"
#include "SkRite2.h"
#include "SkRiteSound.h"
#include <array>
#include <vector>

//==============================================================================
// The effigy: a little figure made of the chosen material. A hit jolts it and throws chips, breath streams from its mouth, the voice
// opens its jaw. Above it runs what it heard (diamonds: hits; haze: air; a line at your pitch: voice). Under it, four sockets for
// your own samples (drop, click to browse, right-click to empty); a file dropped on the figure is the mouth take.
class EffigyStage : public juce::Component, public juce::SettableTooltipClient, public juce::FileDragAndDropTarget
{
public:
    explicit EffigyStage (EffigyProcessor& p);

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    void fileDragEnter (const juce::StringArray&, int x, int y) override { fileDragMove ({}, x, y); }
    void fileDragMove (const juce::StringArray&, int x, int y) override { dropping = true; dropAt = socketAt ({ (float) x, (float) y }); }
    void fileDragExit (const juce::StringArray&) override { dropping = false; }

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void update();   // from the editor's timer (30 a second)

    std::function<void (const juce::File&)> onTake;                  // a file dropped on the figure
    std::function<void (int, const juce::StringArray&)> onSamples;   // files dropped on a socket (the first one's index)
    std::function<void (int)> onBrowse, onClear;
    efg::Dsp::View view {};
    bool haveView = false;

private:
    struct Chip { float x = 0, y = 0, vx = 0, vy = 0, life = 0, size = 2; };
    struct Column { float air = 0, voice = 0, pitch = 0, hit = 0, colour = 0; };

    static juce::Rectangle<float> socket (int k) { return { 5.0f + (float) k * 77.0f, 218.0f, 73.0f, 55.0f }; }
    static int socketAt (juce::Point<float> p) { for (int k = 0; k < efg::kSamples; ++k) if (socket (k).contains (p)) return k; return -1; }

    float param (int i) const { return typed.getParam (i); }
    void drawFigure (juce::Graphics& g, juce::Point<float> foot);
    void throwChips (float x, float y, int n, float force);

    EffigyProcessor& typed;
    std::array<Chip, 90> chips {};
    std::array<Column, 100> ribbon {};
    int head = 0, lastHits = 0, dropAt = -1;
    float jolt = 0.0f, jaw = 0.0f, breath = 0.0f;
    double time = 0.0;
    bool dropping = false;
    juce::Random rnd { 7 };
};

//==============================================================================
class EffigyEditor : public sk::rite2::Editor
{
public:
    explicit EffigyEditor (EffigyProcessor& p);

protected:
    void tick() override;
    void status (juce::String& s) override;
    void footer (juce::String& left, juce::String& right) override;

private:
    void say (const juce::String& s) { msg = s; msgTicks = 35; }
    void loadSamples (int first, const juce::StringArray& files);
    void clearSample (int k);
    void browseSample (int k);

    EffigyProcessor& typed;
    EffigyStage stage;
    sk::rite::SoundBox<EffigyProcessor> sound;
    sk::rite::TakeSet<EffigyProcessor> set;
    sk::rite::DragSet chip;
    sk::rite2::Pill* armPill = nullptr;
    sk::rite2::Pill* playPill = nullptr;
    std::unique_ptr<juce::FileChooser> chooser;
    int lastCaptures = -1;
    juce::String msg;
    int msgTicks = 0;
};
