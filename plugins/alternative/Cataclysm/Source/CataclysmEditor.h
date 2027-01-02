#pragma once

#include "CataclysmProcessor.h"
#include "SkRite.h"
#include <memory>

// Cataclysm 3.0's window (380 x 400, in the grimoire look): one dial on a blot of ink, the bar that shows where the sound stood between light
// and heavy and where it stands now, and one sentence that says what is being done to it. Behind the gear: Output, Ceiling, Hear Added Only,
// 2.x presets and the light look. A session made with 2.x says so and offers the new sound.

//==============================================================================
// The dial. On a 2.x session it is that engine's Amount (0 to 150 %).
class HeavierDial : public juce::Slider
{
public:
    explicit HeavierDial (CataclysmProcessor& p);
    void paint (juce::Graphics& g) override;
    bool hitTest (int x, int y) override;
    double snapValue (double v, DragMode) override;
    void setClassic (bool on);
    void poll();                                     // Puppeteer's offset (Summoner Link)

    static constexpr float kR = 70.0f;               // the arc

private:
    CataclysmProcessor& proc;
    std::unique_ptr<juce::SliderParameterAttachment> attachment;
    bool classic = false;
    float ringOff = 0.0f;
};

//==============================================================================
// Light to heavy, and the sentence.
class WeightBar : public juce::Component
{
public:
    void paint (juce::Graphics& g) override;
    void show (const cat::Dsp::View& v, bool haveView, float dt);
    juce::String sentence() const;

private:
    cat::Heavy::View now;
    bool classic = false, alive = false;
    int said = cat::Heavy::silent, next = cat::Heavy::silent;
    float in = 0.0f, out = 0.0f, waited = 0.0f, lit = 0.0f;
};

//==============================================================================
class CataclysmEditor : public juce::Component, private juce::Timer
{
public:
    explicit CataclysmEditor (CataclysmProcessor& p);
    ~CataclysmEditor() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

    static constexpr int kW = 380, kH = 448;   // the shape of the suite's tall window; drawn 560 wide (createEditor)

private:
    void timerCallback() override;
    void refreshLook();
    void openPresets();
    void setClassic (bool on);
    bool isClassic() const;

    // a sheet over the window: the settings, and what the plugin does
    struct Sheet : public juce::Component
    {
        explicit Sheet (juce::String heading) : title (std::move (heading)) { addAndMakeVisible (close); }
        void paint (juce::Graphics& g) override;
        void resized() override { close.setBounds (getWidth() - 38, 10, 26, 26); }
        juce::String title, text;
        sk::rite::Glyph close { sk::rite::Glyph::close };
    };

    CataclysmProcessor& proc;
    sk::rite::LookAndFeel lnf;
    brand::Hook brandHook { *this };
    HeavierDial dial;
    WeightBar bar;
    sk::rite::RiteButton bypass { "Bypass" }, key { "Enter key" }, useNew { "Use the new sound" };
    sk::rite::Glyph help { sk::rite::Glyph::help }, gear { sk::rite::Glyph::gear };
    Sheet settings { "Settings" }, about { "What it does" };
    sk::rite::Row output, ceiling, listen, sound2x;
    sk::rite::RiteButton presets2x { "Your presets" }, light { "Light mode" };
    std::unique_ptr<juce::ButtonParameterAttachment> bypassOn;
    struct SoftTip : sk::help::StyledTipWindow { using sk::help::StyledTipWindow::StyledTipWindow; } tips;   // (a window of its own, as in the Rites)
    bool classicShown = false;
};
