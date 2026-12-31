#pragma once

#include "BiomeProcessor.h"
#include "BiomeLoad.h"
#include "SkUI.h"
#include "SkBank.h"
#include "SkFolderUI.h"
#include <juce_gui_extra/juce_gui_extra.h>

//==============================================================================
// The sounds: a folder (each placed sound takes what fits its category), or files dropped on a row or a tile. A one-shot sound has four
// tiles, a loop one. It takes the island's place in the window while open (nothing native can be drawn over a web view on Windows).
class BiomeSounds : public juce::Component
{
public:
    explicit BiomeSounds (BiomeProcessor& p);
    void paint (juce::Graphics& g) override;
    void resized() override;
    void setLengths (const std::vector<float>& seconds) { bank.setLengths (seconds); }
private:
    sk::ui::SoundBank<BiomeProcessor> bank;
    sk::ui::FolderPicker<BiomeProcessor> folder;
};

//==============================================================================
// The frame: the suite's own header, footer and controls round an open middle, where the island (or the sounds) stands.
class BiomeFrame : public sk::ui::Editor
{
public:
    static constexpr int kWide = 1040, kHigh = 700;
    static inline const juce::Rectangle<int> hole { 132, 72, 776, 516 };
    explicit BiomeFrame (BiomeProcessor& p);
    std::function<void()> onSounds;
    void setSoundsOpen (bool open) { soundsButton.setToggleState (open, juce::dontSendNotification); }
    void setView (const bio::Dsp::View& v) { view = v; }

private:
    void layoutStage() override;
    void paintStage (juce::Graphics& g) override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;

    BiomeProcessor& typed;
    sk::ui::Knob activity, variation, height, room, air, level;
    sk::ui::ChoiceGrid env;
    sk::ui::Row ceiling;
    sk::ui::ToggleRow follow, lock, phones;
    sk::ui::TextButton soundsButton { "SOUNDS..." }, rollButton { "NEW ROLL" };
    bio::Dsp::View view {};
};

//==============================================================================
// Biome's window: the frame, scaled like every kit window, and in its middle the island, a three.js page (../web) in a web view. The web view
// is beside the frame, not in it, so it is never drawn through a transform. The page gets the settings and the engine's view 20 times a
// second, and sends back what was changed.
class BiomeEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit BiomeEditor (BiomeProcessor& p);
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (skc::bg); }
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { showSounds (true); }
    void filesDropped (const juce::StringArray&, int, int) override {}

private:
    void timerCallback() override;
    void command (const juce::var& m);
    juce::var state();
    void showSounds (bool show);
    void loadFiles (int sound);
    void clearSound (int sound);

    BiomeProcessor& proc;
    BiomeFrame frame;
   #if JUCE_WEB_BROWSER
    std::unique_ptr<juce::WebBrowserComponent> web;
   #else
    std::unique_ptr<juce::Component> web;      // (a build without a browser shows the sounds)
   #endif
    std::unique_ptr<BiomeSounds> sounds;
    std::unique_ptr<juce::FileChooser> chooser;
    bio::Dsp::View view {};
    bool pageReady = false, ready = false;
};
