#pragma once

#include "UpmixProcessor.h"
#include "FabUI.h"
#include "SummonerKit/SkLicenseUI.h"
#include "SummonerKit/SkHelp.h"
#include <memory>
#include <vector>
#include "Brand.h"

// A plain text button in the Upmix style (licence).
class FabTextButton : public juce::Button
{
public:
    explicit FabTextButton (const juce::String& t) : juce::Button (t) {}
    sk::tactile::CornerFx corners { *this };
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto b = getLocalBounds().toFloat().reduced (0.5f);
        const auto acc = grimoire::on() ? grimoire::col::ember : fab::blue;
        if (grimoire::on()) corners.set (over, down);   // four small runes in the corners wake on hover, in Grimoire only (SkTactile.h); drawn last
        juce::ScopeGuard cornersLast { [&] { if (grimoire::on()) corners.paint (g, b, fab::dim, acc, getToggleState()); } };
        g.setColour (down ? acc.withAlpha (0.3f) : (over ? acc.withAlpha (0.12f) : juce::Colours::transparentBlack));
        grimoire::fillBox (g, b, 2.0f);
        g.setColour (acc);
        grimoire::drawBox (g, b, 2.0f, 1.0f);   // (the corners of the On / Off buttons)
        g.setFont (fab::sans (10.5f, true));
        fab::fitText (g, getButtonText(), b, juce::Justification::centred);
    }
};

class Upmix71AudioProcessorEditor : public juce::Component,
                                    private juce::Timer,
                                    private grimoire::Listener
{
public:
    static constexpr int designW = 860, designH = 536;

    explicit Upmix71AudioProcessorEditor (Upmix71AudioProcessor&);
    ~Upmix71AudioProcessorEditor() override;
    bool keyPressed (const juce::KeyPress& k) override { return undo.key (k); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

private:
    brand::Hook brandHook { *this };   // a click on the logo / "Audio Summoner" / the version opens the website (Brand.h)
    sk::motion::Ambient ambient { [] { return grimoire::on() ? grimoire::col::ember : fab::blue; } };   // quiet drifting motes behind the controls (SkMotion.h)
    void timerCallback() override;
    void styleChanged() override;

    int speakerAt (juce::Point<float> p) const;          // -1 if none
    juce::Rectangle<float> clearSoloBounds() const;
    void drawSpeaker (juce::Graphics&, int ch, bool glowPass);

    Upmix71AudioProcessor& proc;

    FabKnob kCenter, kFront, kSide, kRear, kWidth, kLfe, kCeiling, kMaster, kInC, kInS, kInL;
    FabKnob kBSide, kBSideW, kBRear, kBRearW, kDrift, kRate, kDark, kSeed;   // Ambience Bed
    FabKnob kcFront, kcCentre, kcSurround, kcDepth, kcDecorr, kcDark, kcRoom, kcSize, kcDecay, kcPunch, kcBass;   // Canopy mode
    FabModeSwitch modeSwitch;
    bool shownBed = false, shownCanopy = false;
    void applyModeLayout();
    FabSwitch sMono, sPreview;
    FabTextButton licenseButton { "UNLICENSED - ENTER KEY" };
    FabTextButton sourceButton { "SOURCE: AUTO" };   // cycles Auto, Stereo, Quad, 5.1
    sk::extra::ArrowButton undoButton { false, [] { return grimoire::on() ? grimoire::col::ember : fab::blue; }, [] { return fab::pillOff; } };
    sk::extra::ArrowButton redoButton { true,  [] { return grimoire::on() ? grimoire::col::ember : fab::blue; }, [] { return fab::pillOff; } };
    sk::extra::StoreLink storeLink { [] { return grimoire::on() ? grimoire::col::ember : fab::blue; } };
    sk::extra::UndoTracker undo;
    sk::help::Button helpButton;
    sk::help::TooltipWindow tooltips { this, 650 };
    grimoire::StyleSwitch styleSwitch;
    FabPresetBar presetBar;
    grimoire::ScopedListener styleListener { *this };

    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::vector<std::unique_ptr<SliderAtt>> sliderAtts;
    std::vector<std::unique_ptr<ButtonAtt>> buttonAtts;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Upmix71AudioProcessorEditor)
};
