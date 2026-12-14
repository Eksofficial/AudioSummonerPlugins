#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <memory>
#include <vector>
#include "WarbandProcessor.h"
#include "WarbandUI.h"
#include "SummonerKit/SkLicenseUI.h"
#include "SummonerKit/SkHelp.h"
#include "Brand.h"

//==============================================================================
// The animated war table: the army seen from above, reacting to the settings
// and lighting up voice by voice as the input reaches each one.
class WtMap : public juce::Component, private juce::Timer
{
public:
    explicit WtMap (WarbandAudioProcessor& p);
    ~WtMap() override { stopTimer(); }

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

private:
    static constexpr int NV = wb::WarbandDsp::NV;
    static constexpr int maxDust = 180;

    struct Dust { float x = 0, y = 0, vx = 0, vy = 0, life = 0, seed = 0; };

    void timerCallback() override;
    float envAgo (float ms, bool output) const;
    float radiusFor (float metres) const;
    juce::Point<float> listener() const;
    juce::Point<float> voicePos (const WarbandAudioProcessor::VoiceView& v) const;

    // The surround view, shown only while Surround Wrap is in use (5.1 / 7.1 /
    // binaural with Wrap above 0): you at the centre, the army round you.
    void paintFront (juce::Graphics& g);
    void paintWrap (juce::Graphics& g);
    void updateWrap();
    juce::Point<float> wrapCentre() const;
    float wrapRadius (float metres) const;
    float wrapReach() const;   // radians either side of straight ahead

    WarbandAudioProcessor& proc;
    std::array<WarbandAudioProcessor::VoiceView, NV> views {};
    std::array<juce::Point<float>, NV> shown {};
    std::array<float, NV> act {}, sway {};
    std::array<bool, NV> placed {};
    std::array<Dust, maxDust> dust {};
    juce::Random rng { 4711 };

    float morph = 0.0f;                       // 0 = the front view (as before), 1 = the wrap view
    std::array<juce::Point<float>, NV> shownW {};
    std::array<bool, NV> placedW {};
    std::array<Dust, maxDust> dustW {};
    juce::Random rngW { 1999 };

    double time = 0.0;
    float inRef = 0.05f, outRef = 0.05f, inNow = 0.0f, outNow = 0.0f, echoPulse = 0.0f;
    bool haveView = false;

    juce::Point<int> dragStart;
    float dragDist = 0.0f, dragWidth = 0.0f;
    bool dragging = false;
};

//==============================================================================
// A page of controls with section headings.
class WtPage : public juce::Component
{
public:
    void addHeading (const juce::String& text, int y) { headings.push_back ({ text, y }); }

    void paint (juce::Graphics& g) override
    {
        for (auto& h : headings)
        {
            g.setColour (wt::brass);
            g.setFont (wt::title (11.0f));
            wt::fitText (g, h.first, 0, h.second, getWidth(), 16, juce::Justification::centredLeft);
            g.setColour (wt::border);
            g.fillRect (0, h.second + 17, getWidth(), 1);
        }
    }

private:
    std::vector<std::pair<juce::String, int>> headings;
};

//==============================================================================
// The output check on the TONE page: limiter gain reduction, output peak (held) and what folding the front pair to mono costs.
class WtMeterBox : public juce::Component
{
public:
    explicit WtMeterBox (WarbandAudioProcessor& p) : proc (p) {}

    void refresh()
    {
        const float pk = proc.getMeterPeak();
        peakHold = pk > peakHold ? pk : juce::jmax (pk, peakHold - 0.6f);   // falls about 6 dB a second at 10 Hz
        gr = proc.getMeterGr(); mono = proc.getMeterMono(); corr = proc.getMeterCorr();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const int w = getWidth();
        auto line = [&] (int y, const juce::String& label, const juce::String& value, juce::Colour c)
        {
            g.setColour (wt::dim);
            g.setFont (wt::title (11.0f));
            wt::fitText (g, label, 0, y, w / 2, 18, juce::Justification::centredLeft);
            g.setColour (c);
            wt::fitText (g, value, w / 2, y, w / 2, 18, juce::Justification::centredRight);
        };
        const bool hot = peakHold > -0.2f;
        line (0, "Limiter reduction", gr > -0.05f ? juce::String ("none") : juce::String (gr, 1) + " dB", gr < -6.0f ? juce::Colours::orangered : wt::text);
        // the bar: 0 to -12 dB
        const float f = juce::jlimit (0.0f, 1.0f, -gr / 12.0f);
        g.setColour (wt::border);  g.fillRect (0, 19, w, 3);
        g.setColour (wt::brass);   g.fillRect (0, 19, juce::roundToInt ((float) w * f), 3);
        line (24, "Output peak (held)", peakHold < -90.0f ? juce::String ("-inf") : juce::String (peakHold, 1) + " dBFS", hot ? juce::Colours::orangered : wt::text);
        line (44, "Mono fold (front pair)", juce::String (mono, 1) + " dB   corr " + juce::String (corr, 2), mono < -3.0f ? juce::Colours::orangered : wt::text);
    }

private:
    WarbandAudioProcessor& proc;
    float peakHold = -120.0f, gr = 0.0f, mono = 0.0f, corr = 1.0f;
};

//==============================================================================
// The output meter in the footer: a peak bar (60 dB, falling 20 dB a second), the number, and a light that is on while the limiter takes level off.
class WtOutMeter : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit WtOutMeter (WarbandAudioProcessor& p) : proc (p)
    {
        setTooltip ("Output level (peak, falling 20 dB a second). The light comes on while the limiter at the Ceiling is taking level off.");
        startTimerHz (30);
    }
    ~WtOutMeter() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const float cy = (float) getHeight() * 0.5f;
        g.setColour (limiting ? wt::alert : wt::border);
        g.fillEllipse (2.0f, cy - 4.0f, 8.0f, 8.0f);
        if (! limiting) { g.setColour (wt::line); g.drawEllipse (2.0f, cy - 4.0f, 8.0f, 8.0f, 1.0f); }
        const float x0 = 20.0f, bw = 104.0f;
        const float f = juce::jlimit (0.0f, 1.0f, (peakDb + 60.0f) / 60.0f);
        g.setColour (wt::bg);
        g.fillRoundedRectangle (x0, cy - 4.0f, bw, 8.0f, 2.0f);
        g.setColour (peakDb >= -1.0f ? wt::rust : (peakDb >= -6.0f ? wt::alert : wt::brass));
        g.fillRoundedRectangle (x0, cy - 4.0f, bw * f, 8.0f, 2.0f);
        g.setColour (wt::border);
        g.drawRoundedRectangle (x0, cy - 4.0f, bw, 8.0f, 2.0f, 1.0f);
        g.setColour (wt::dim);
        g.setFont (wt::sans (11.0f));
        wt::fitText (g, peakDb < -59.0f ? juce::String ("-inf") : juce::String (peakDb, 1) + " dB", (int) (x0 + bw + 8.0f), 0, getWidth() - (int) (x0 + bw + 8.0f), getHeight(),
                     juce::Justification::centredLeft);
    }

private:
    void timerCallback() override
    {
        const float now = proc.getMeterPeak();
        peakDb = juce::jmax (now, peakDb - 20.0f / 30.0f);
        const bool lim = proc.getMeterGr() < -0.3f;
        if (lim) holdLight = 6;
        const bool show = holdLight > 0;
        if (holdLight > 0) --holdLight;
        if (show != limiting) limiting = show;
        repaint();
    }

    WarbandAudioProcessor& proc;
    float peakDb = -100.0f;
    bool limiting = false;
    int holdLight = 0;
};

//==============================================================================
class WarbandAudioProcessorEditor : public juce::Component, private juce::Timer, private grimoire::Listener
{
public:
    explicit WarbandAudioProcessorEditor (WarbandAudioProcessor&);
    ~WarbandAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    bool keyPressed (const juce::KeyPress& k) override;

private:
    brand::Hook brandHook { *this };   // a click on the logo / "Audio Summoner" / the version opens the website (Brand.h)
    std::vector<float> snapshot() const;
    void trackUndo();
    void stepUndo (bool back);
    void timerCallback() override;
    void showTab (int index);
    void styleChanged() override;
    juce::Rectangle<int> badgeArea() const;

    WarbandAudioProcessor& proc;
    WtLookAndFeel lnf;
    grimoire::StyleSwitch styleSwitch;
    grimoire::ScopedListener styleListener { *this };

    WtMap map;
    WtPresetBar presetBar;
    WtTextButton bypassButton { "BYPASS" };
    WtTextButton rerollButton { "REROLL VOICES" };
    WtTextButton spaceButton { "CHOOSE A SPACE ..." };
    std::unique_ptr<WtToggleRow> babbleToggle;
    WtMeterBox meters { proc };
    WtOutMeter outMeter { proc };
    WtArrowButton undoButton { false }, redoButton { true };
    WtTextButton licenseButton { "UNLICENSED - ENTER KEY" };
    sk::help::Button helpButton;
    sk::help::TooltipWindow tooltips { this, 650 };
    int touchTicks = 0;

    std::array<std::unique_ptr<WtTextButton>, 6> tabs;
    std::array<WtPage, 6> pages;
    std::vector<std::unique_ptr<WtRow>> rows;
    std::unique_ptr<WtToggleRow> chantToggle;
    std::unique_ptr<WtShapeGrid> shapeGrid;
    WtRow* timingRow = nullptr;
    WtRow* lockRow = nullptr;
    WtRow* groupsRow = nullptr;
    WtRow* bandSpreadRow = nullptr;
    WtRow* lfeRow = nullptr;
    WtRow* wrapRow = nullptr;
    std::unique_ptr<WtToggleRow> headphonesToggle, lockToggle;
    std::unique_ptr<WtRow> footDry, footArmy;   // Dry and Army Level in the footer, always at hand
    std::vector<std::unique_ptr<WtMiniToggle>> miniToggles;
    std::vector<std::unique_ptr<WtToggleRow>> extraToggles;   // Clean Voices, Clean Echo
    std::unique_ptr<juce::ButtonParameterAttachment> bypassAtt;
    int currentTab = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WarbandAudioProcessorEditor)
};

//==============================================================================
// The plugin window: holds the editor at its design size and scales it to
// whatever size you drag the window to (fixed shape, 70 % .. 250 %).
class WarbandScaledEditor : public juce::AudioProcessorEditor
{
public:
    explicit WarbandScaledEditor (WarbandAudioProcessor& p);
    void resized() override;

private:
    WarbandAudioProcessor& proc;
    WarbandAudioProcessorEditor content;
    bool ready = false;
};
