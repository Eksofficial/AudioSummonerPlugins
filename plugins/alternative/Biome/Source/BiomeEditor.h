#pragma once

#include "BiomeProcessor.h"
#include "BiomeLoad.h"
#include "SkUI.h"
#include "SkBank.h"
#include "SkFolderUI.h"
#include <array>

//==============================================================================
// The plate (860 x 212): the simulation. You stand in the middle and never move. Rings mark 10, 30, 100 and 250 metres; every sound that is
// playing is a dot where it is (its bearing round you, its distance out, in the colour of its layer, fading as it ends). A layer that has just
// fired flashes its marker on the rim. The two beds glow on the left and the right of you. Nothing in the picture is drawn for show: it is the
// engine's own list of what is sounding now.
class BiomeMap : public sk::ui::MapBase
{
public:
    explicit BiomeMap (BiomeProcessor& p);
    void paint (juce::Graphics& g) override;
    const bio::Dsp::View& current() const { return view; }
    bool hasView() const { return haveView; }
private:
    void tick() override;
    BiomeProcessor& typed;
    bio::Dsp::View view {};
    bool haveView = false;
    std::array<float, bio::kSpots> flash {};
    std::array<float, bio::kBeds> bedSm {};
    std::array<float, bio::Dsp::kShown> trail[8] {};
};

//==============================================================================
// The sounds: a folder (each layer takes what fits its category), or files dropped on a row or a tile.
class BiomeSounds : public juce::Component
{
public:
    explicit BiomeSounds (BiomeProcessor& p);
    void paint (juce::Graphics& g) override;
    void resized() override;
    sk::ui::SoundBank<BiomeProcessor>& soundBank() { return bank; }
private:
    sk::ui::SoundBank<BiomeProcessor> bank;
    sk::ui::FolderPicker<BiomeProcessor> folder;
};

//==============================================================================
class BiomeEditor : public sk::ui::Editor, public juce::FileDragAndDropTarget
{
public:
    explicit BiomeEditor (BiomeProcessor& p);
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { openSounds(); }
    void filesDropped (const juce::StringArray&, int, int) override {}
private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void openSounds();

    BiomeProcessor& typed;
    BiomeMap map;
    juce::Component* soundsButton = nullptr;
    juce::Component::SafePointer<BiomeSounds> sounds;
    bool askedSounds = false;
};
