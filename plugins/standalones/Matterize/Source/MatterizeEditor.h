#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <memory>
#include <vector>
#include "MatterizeProcessor.h"
#include "MatterizeUI.h"
#include "SummonerKit/SkHelp.h"
#include "SummonerKit/SkLicenseUI.h"
#include "Brand.h"

//==============================================================================
// Live spectrum (input faint, output bright) with the three bands, their gain
// reduction, and draggable crossover handles.
class MzSpectrumView : public juce::Component, private juce::Timer
{
public:
    explicit MzSpectrumView (MatterizeAudioProcessor& p);
    ~MzSpectrumView() override { stopTimer(); }

    void paint (juce::Graphics& g) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

private:
    static constexpr int fftOrder = 11;
    static constexpr int fftSize  = 1 << fftOrder;
    static constexpr int maxCols  = 512;

    void timerCallback() override;
    void analyse (bool output, std::array<float, maxCols>& dest);

    juce::Rectangle<float> plotArea() const;
    float xForFreq (float f) const;
    float freqForX (float x) const;
    int   handleAt (float x) const;
    juce::RangedAudioParameter* paramForHandle (int h) const;

    MatterizeAudioProcessor& proc;
    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) fftSize, juce::dsp::WindowingFunction<float>::hann, false };
    std::array<float, 2 * fftSize> fftData {};
    std::array<float, maxCols> inCols {}, outCols {};
    std::array<float, 4> grShown {};
    int numCols = 0;
    int dragging = 0;
};

//==============================================================================
class MatterizeAudioProcessorEditor : public juce::Component, private juce::Timer, private grimoire::Listener
{
public:
    static constexpr int designW = 940, designH = 660;

    explicit MatterizeAudioProcessorEditor (MatterizeAudioProcessor&);
    bool keyPressed (const juce::KeyPress& k) override { return undo.key (k); }
    ~MatterizeAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    brand::Hook brandHook { *this };   // a click on the logo / "Audio Summoner" / the version opens the website (Brand.h)
    sk::motion::Ambient ambient { [] { return mzui::blue; } };   // quiet drifting motes behind the controls (SkMotion.h)
    void timerCallback() override;
    void styleChanged() override;
    void paintGrimoire (juce::Graphics&);
    MzKnob* addKnob (int paramIndex, const juce::String& label, const juce::Colour& accent,
                     MzKnob::Look look, float dia);

    MatterizeAudioProcessor& proc;
    MzLookAndFeel lnf;
    grimoire::StyleSwitch styleSwitch;
    grimoire::ScopedListener styleListener { *this };

    MzSpectrumView display;
    MzPresetBar presetBar;
    MzPowerButton bypassButton;
    MzTextButton addedButton { "ADDED ONLY" };   // (was WET ONLY)
    MzTextButton matchButton { "MATCH" };
    MzHSlider ceilingSlider { "CEILING", mz::pCeiling };

    std::vector<std::unique_ptr<MzKnob>> knobs;
    std::array<MzKnob*, mz::kNumParams> knobFor {};
    std::vector<std::unique_ptr<juce::SliderParameterAttachment>> sliderAtts;
    std::unique_ptr<juce::SliderParameterAttachment> ceilingAtt;
    std::unique_ptr<juce::ButtonParameterAttachment> bypassAtt, addedAtt, matchAtt;

    sk::extra::ArrowButton undoButton { false, [] { return grimoire::on() ? grimoire::col::ember : mzui::ice; }, [] { return juce::Colour (0x22000000); } };
    sk::extra::ArrowButton redoButton { true,  [] { return grimoire::on() ? grimoire::col::ember : mzui::ice; }, [] { return juce::Colour (0x22000000); } };
    MzTextButton licenseButton { "ENTER KEY" };   // shown only while unlicensed
    sk::extra::StoreLink storeLink { [] { return grimoire::on() ? grimoire::col::ember : mzui::ice; } };
    sk::extra::UndoTracker undo;
    sk::help::Button helpButton;
    sk::help::TooltipWindow tooltips { this, 650 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MatterizeAudioProcessorEditor)
};
