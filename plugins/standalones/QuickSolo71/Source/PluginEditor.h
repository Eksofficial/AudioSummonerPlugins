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
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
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
    juce::Rectangle<float> groupBounds (int i) const;   // FRONT, SIDES, BACK
    juce::Rectangle<float> helpBounds() const;          // the ? chip
    juce::Rectangle<float> muteBounds (int ch) const;
    juce::Rectangle<float> stripBounds (int ch) const;
    int channelAt (juce::Point<float>) const;
    void channelMenu (int ch);
    void paintHelp (juce::Graphics&);
    void paintExtras (juce::Graphics&, int ch, bool on);   // trim readout, mute chip, hold line, clip light
    juce::Rectangle<float> nameArea (int ch) const;

    QuickSolo71AudioProcessor& proc;
    grimoire::StyleSwitch styleSwitch;
    grimoire::ScopedListener styleListener { *this };
    sk::extra::StoreLink storeLink { [] { return grimoire::on() ? grimoire::col::ember : juce::Colour (0xff7fb2ff); } };
    bool ready = false;
    bool showHelp = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (QuickSolo71AudioProcessorEditor)
};
