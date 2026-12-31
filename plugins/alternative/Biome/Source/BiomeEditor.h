#pragma once

#include "BiomeProcessor.h"
#include "BiomeLoad.h"
#include "BiomeModels.h"
#include "SkUI.h"
#include "SkRiteWide.h"
#include "SkRitePick.h"
#include "SkRenderer.h"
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
// The window round the island: the wide Rite (SkRiteWide.h): its header (the three islands, presets, undo, the gear with what is set once,
// "?"), and along the
// foot the dials of the whole place, the Environment and two keys. Everything above them is the island, or the sounds.
class BiomeFrame : public sk::rite::wide::Window
{
public:
    static inline const juce::Rectangle<int> hole { 10, 58, 860, 446 };
    explicit BiomeFrame (BiomeProcessor& p);
    void paint (juce::Graphics& g) override;
    std::function<void()> onSounds;
    void setSoundsOpen (bool open) { soundsKey->setToggleState (open, juce::dontSendNotification); }
    void webTouched() { touched(); }                  // an edit made on the island (not with this window's mouse), for Undo
    void webHold (bool h) { holding = h; touched(); }  // a drag on the island is one step

private:
    void tick() override { if (! holding) sk::rite::wide::Window::tick(); }
    void follow() override;

    sk::rite::RiteButton* isles[4] = {};

    sk::rite::Pick env;
    sk::rite::RiteButton* soundsKey = nullptr;
    bool holding = false;
};

//==============================================================================
// Biome's window: the frame, scaled like every kit window, and in its middle the island, a three.js page (../web) in a web view. The web view
// is beside the frame, not in it, so it is never drawn through a transform; it steps aside while the gear or "?" is open. The page gets the
// settings and the engine's view 20 times a second, and sends back what was changed.
class BiomeEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit BiomeEditor (BiomeProcessor& p);
    void resized() override;
    void parentHierarchyChanged() override { sk::useSoftwareRenderer (*this); }
    void paint (juce::Graphics& g) override { g.fillAll (sk::rite::pal().bg); }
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
    juce::SharedResourcePointer<bio::Models> models;   // picture import's download, one for all of Biome's windows
    juce::String sceneSent;                            // the picture island as the page last had it
    bool wasBusy = false;
    void sendModels();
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
