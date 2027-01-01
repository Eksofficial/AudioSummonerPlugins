#pragma once

#include "PluginProcessor.h"
#include "Grimoire.h"
#include "SummonerKit/SkExtras.h"
#include "Brand.h"

class QuickSolo71AudioProcessorEditor : public juce::AudioProcessorEditor,
                                        private juce::Timer,
                                        private grimoire::Listener
{
public:
    explicit QuickSolo71AudioProcessorEditor (QuickSolo71AudioProcessor&);
    ~QuickSolo71AudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    brand::Hook brandHook { *this };   // a click on the logo / "Audio Summoner" / the version opens the website (Brand.h)
    sk::motion::Ambient ambient { [] { return grimoire::on() ? grimoire::col::ember : juce::Colour (0xff7fb2ff); } };   // quiet drifting motes behind the controls (SkMotion.h)
    void timerCallback() override { repaint(); }
    void styleChanged() override { repaint(); }

    void paintClassic (juce::Graphics&);
    void paintGrimoire (juce::Graphics&);

    juce::Rectangle<float> buttonBounds (int ch) const;
    juce::Rectangle<float> clearBounds() const;
    juce::Rectangle<float> modeBounds() const;
    juce::Rectangle<float> helpBounds() const;
    void presetMenu();                       // your own presets: every solo, mute, trim and the click mode
    juce::TextButton presetKey { "PRESETS" };
    sk::extra::UserPresets userPresets { "QuickSolo71" };

    QuickSolo71AudioProcessor& proc;
    grimoire::StyleSwitch styleSwitch;
    grimoire::ScopedListener styleListener { *this };
    sk::extra::StoreLink storeLink { [] { return grimoire::on() ? grimoire::col::ember : juce::Colour (0xff7fb2ff); } };
    bool ready = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (QuickSolo71AudioProcessorEditor)
};
