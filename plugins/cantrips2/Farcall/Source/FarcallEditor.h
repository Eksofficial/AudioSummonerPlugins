#pragma once

#include "FarcallProcessor.h"
#include "SkUI.h"
#include "SkRiteSound.h"
#include <array>
#include <vector>

//==============================================================================
// The plate of the wide Hand (860 x 212). Left and right: the option lists (Space, Motion with GO,
// Haunted, Barrier, Material; the editor places them). Middle: your sound (waveform; click it to
// load, drop a file on it), PLAY / LOAD / FORGET, the chip to drag the set into your DAW, and
// under them the field: you on the left, the bell where the Distance puts it (drag it), a wall
// between when something stands in the way, rings crossing to you. The three cards under the plate
// draw their own pictures from the same view.
class FarcallMap : public sk::ui::MapBase, public juce::FileDragAndDropTarget
{
public:
    explicit FarcallMap (FarcallProcessor& p);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropping = false; repaint(); }
    void filesDropped (const juce::StringArray& files, int, int) override;

    const fcl::Dsp::View& currentView() const { return view; }
    bool hasView() const { return haveView; }
    bool hasSound() const { return sound.hasSound(); }
    bool setBusy() const { return set.busy(); }
    juce::String soundLabel() const { return sound.hasSound() ? sound.soundName() : juce::String ("none (the track, live)"); }
    juce::String seconds() const { return juce::String (sound.seconds(), 2) + " s"; }
    juce::String takeMessage() const { return msgTicks > 0 ? msg : juce::String(); }

    void browse();
    void forget();

private:
    void tick() override;
    juce::Rectangle<float> cardRect() const { return { 332.0f, 14.0f, 304.0f, 50.0f }; }
    juce::Rectangle<float> fieldRect() const { return { 332.0f, 140.0f, 304.0f, 64.0f }; }
    float fieldX (float distPct) const;
    void drawBloom (juce::Graphics& g, juce::Point<float> centre, float radius, float energy, float visibility);
    void say (const juce::String& m) { msg = m; msgTicks = 60; }

    FarcallProcessor& typed;
    fcl::Dsp::View view {};
    bool haveView = false, dropping = false, cardHover = false, draggingBell = false;
    sk::rite::SoundBox<FarcallProcessor> sound;
    sk::rite::TakeSet<FarcallProcessor> set;
    sk::rite::DragSet chip;
    sk::ui::TextButton playButton { "PLAY" }, loadButton { "LOAD" }, forgetButton { "FORGET" };
    int lastCaptures = -1, msgTicks = 0;
    juce::String msg;
    std::vector<float> waves;        // rings travelling from the bell to you, 0..1
    float waveT = 0.0f, levelSm = 0.0f;
    juce::Image card;   // the plate's backdrop (SkCard.h), made on the first paint
};

//==============================================================================
class FarcallEditor : public sk::ui::Editor
{
public:
    explicit FarcallEditor (FarcallProcessor& p);

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void openExtras();

    FarcallProcessor& typed;
    FarcallMap map;
    juce::Component* gearButton = nullptr;
    sk::ui::TextButton* goButton = nullptr;
};
