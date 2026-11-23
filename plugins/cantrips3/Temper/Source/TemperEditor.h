#pragma once

#include "TemperProcessor.h"
#include "TemperArt.h"
#include "SkCard.h"
#include "SkUI.h"
#include "SkRite.h"
#include "SkRiteSound.h"
#include <array>
#include <functional>
#include <memory>
#include <vector>

//==============================================================================
// The Grand Hand, as a little handheld console: a pink body, and on it a teal screen. The screen (the plate, 860 x 212) shows the spectrum
// as it is split: every bar is coloured by the stream it belongs to (pink, teal, amber, violet) and the four modes are its tabs (TRANSIENT, FREQ,
// LOUD, HARMONIC). The old anvil stands at its right and throws sparks on every attack. Under it: THE SPLIT (the dials of the chosen mode), THE BLEND (Mix, Output, Quality),
// THE EXPORT (ARM INPUT and the chip that drags out each stream as its own file) and, two units wide, THE STREAMS (Gain, Pan, Mute, Solo of each).
class TemperMap : public sk::ui::MapBase, public juce::FileDragAndDropTarget
{
public:
    explicit TemperMap (TemperProcessor& p);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; }
    void fileDragExit (const juce::StringArray&) override { dropping = false; }
    std::function<void (const juce::File&)> onFile;

    const tpr::Dsp::View& currentView() const { return view; }
    bool hasView() const { return haveView; }

    static juce::Rectangle<int> tabRect (int i) { return { 22 + i * 124, 8, 118, 22 }; }
    static juce::Rectangle<int> screenRect() { return { 16, 36, 640, 164 }; }

private:
    void tick() override;
    TemperProcessor& typed;
    tpr::Dsp::View view {};
    bool haveView = false;
    // the anvil (1.0.1: back from the old Temper) at the right of the plate (860 x 212), its sparks and its glow
    static constexpr float kAnvilS = 0.42f, kAnvilX = 745.0f, kAnvilY = 6.0f;
    static constexpr float kFaceX = kAnvilX + tpr::art::faceX * kAnvilS, kFaceY = kAnvilY + tpr::art::faceY * kAnvilS;
    struct Spark { float x = 0, y = 0, vx = 0, vy = 0, life = 0, max = 1; };
    std::array<Spark, 48> sparks {};
    int nextSpark = 0;
    juce::Image card, anvil;
    float levelSm = 0.0f, prevLv = 0.0f, heat = 0.0f;
    uint32_t sparkSeed = 12345u;
    float sparkRnd() { sparkSeed = sparkSeed * 1664525u + 1013904223u; return (float) (sparkSeed >> 8) / 16777216.0f; }
    int hoverTab = -1;
    bool dropping = false;
};

//==============================================================================
class TemperEditor : public sk::ui::Editor
{
public:
    explicit TemperEditor (TemperProcessor& p);

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;

    TemperProcessor& typed;
    TemperMap map;
    sk::rite::SoundBox<TemperProcessor> sound;
    sk::rite::TakeSet<TemperProcessor> set;
    class ModeRows* modeRows = nullptr;
    class StreamStrips* strips = nullptr;
    class ExportCard* exportCard = nullptr;
    int lastCaptures = -1, msgTicks = 0;
    juce::String msg;
};
