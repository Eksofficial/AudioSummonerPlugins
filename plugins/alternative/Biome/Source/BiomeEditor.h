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
// Biome's window: a top bar of the plugin's own controls, and under it the island, a three.js page (../web) in a web view. The page only
// draws and edits: it gets the settings and the engine's view 20 times a second, and sends back what was changed.
class BiomeEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit BiomeEditor (BiomeProcessor& p);
    void paint (juce::Graphics& g) override;
    void resized() override;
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
    void refreshPresets();
    void savePreset();
    bio::Loops loops() const;

    BiomeProcessor& proc;
   #if JUCE_WEB_BROWSER
    std::unique_ptr<juce::WebBrowserComponent> web;
   #else
    std::unique_ptr<juce::Component> web;      // (a build without a browser shows the sounds)
   #endif
    std::unique_ptr<BiomeSounds> sounds;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::ComboBox presetBox;
    juce::TextButton saveButton { "Save" }, deleteButton { "Delete" }, rollButton { "New roll" }, soundsButton { "Sounds..." }, lightButton { "Light" };
    juce::ToggleButton lockButton { "Lock randomness" }, followButton { "Follow timeline" }, phonesButton { "Headphones" };
    std::unique_ptr<juce::ButtonParameterAttachment> lockLink, followLink, phonesLink;
    juce::TooltipWindow tips { this, 600 };

    bio::Dsp::View view {};
    bool pageReady = false;
};
