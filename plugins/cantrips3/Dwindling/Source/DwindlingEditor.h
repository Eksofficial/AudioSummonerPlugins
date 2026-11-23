#pragma once

#include "DwindlingProcessor.h"
#include "SkUI.h"
#include "SkRite.h"
#include "SkRiteSound.h"
#include <array>
#include <functional>

//==============================================================================
// The plate of the wide Hand (860 x 212): a gauge, a needle that falls from healthy to dead (a green arc, then amber, then red), with a
// flicker and a crack when a dropout happens, and the Course drawn as a curve with a dot walking along it and the scar as a line it cannot go
// under. Left: the Mode and the Device. Next: the Course, RUN and REPAIR. Right: the Noise Type, ARM INPUT and the chip that drags out the
// kept sound at steps of health. Drop a sound on the plate to keep it. Under the plate three cards: THE COURSE, THE DAMAGE, THE END.
class DwindlingMap : public sk::ui::MapBase, public juce::FileDragAndDropTarget
{
public:
    explicit DwindlingMap (DwindlingProcessor& p);

    void paint (juce::Graphics& g) override;
    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; }
    void fileDragExit (const juce::StringArray&) override { dropping = false; }

    const bro::Dsp::View& currentView() const { return view; }
    bool hasView() const { return haveView; }
    std::function<void (const juce::File&)> onFile;

private:
    void tick() override;

    DwindlingProcessor& typed;
    bro::Dsp::View view {};
    bool haveView = false, dropping = false;
    float needle = 1.0f, flick = 0.0f, phase = 0.0f;
    int lastDrops = -1;
};

//==============================================================================
class DwindlingEditor : public sk::ui::Editor
{
public:
    explicit DwindlingEditor (DwindlingProcessor& p);

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;

    DwindlingProcessor& typed;
    DwindlingMap map;
    sk::rite::SoundBox<DwindlingProcessor> sound;
    sk::rite::TakeSet<DwindlingProcessor> set;
    sk::ui::TextButton* armButton = nullptr;
    sk::rite::DragSet* chip = nullptr;
    int lastCaptures = -1, msgTicks = 0;
    juce::String msg;
};
