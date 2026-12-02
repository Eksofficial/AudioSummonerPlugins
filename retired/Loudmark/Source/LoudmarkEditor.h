#pragma once

#include "LoudmarkProcessor.h"
#include "../../Upmix71/Source/FabUI.h"   // look and feel shared with the other standalones
#include "SummonerKit/SkHelp.h"
#include <memory>
#include <vector>
#include "Brand.h"

// A plain text button in the Fab style; the text and accent can change at run time.
class LmButton : public juce::Button
{
public:
    std::function<juce::Colour()> accent = [] { return grimoire::on() ? grimoire::col::ember : fab::blue; };
    bool big = false;
    explicit LmButton (const juce::String& t) : juce::Button (t) {}
    sk::tactile::CornerFx corners { *this };
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto b = getLocalBounds().toFloat().reduced (0.5f);
        const auto acc = isEnabled() ? accent() : fab::dim;
        if (grimoire::on()) corners.set (over, down);   // four small runes in the corners wake on hover, in Grimoire only (SkTactile.h); drawn last
        juce::ScopeGuard cornersLast { [&] { if (grimoire::on()) corners.paint (g, b, fab::dim, acc, getToggleState()); } };
        g.setColour (down ? acc.withAlpha (0.35f) : (over ? acc.withAlpha (0.18f) : acc.withAlpha (big ? 0.10f : 0.0f)));
        g.fillRoundedRectangle (b, 5.0f);
        g.setColour (acc);
        g.drawRoundedRectangle (b, 5.0f, big ? 1.6f : 1.0f);
        g.setFont (fab::sans (big ? 15.0f : 10.5f, true));
        fab::fitText (g, getButtonText(), b.reduced (3.0f, 0.0f), juce::Justification::centred);
    }
};

// Three-way mode switch bound to a choice parameter.
class LmModeSwitch : public juce::Component, public juce::SettableTooltipClient
{
public:
    LmModeSwitch (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, juce::StringArray labels)
        : names (std::move (labels)),
          attach (*apvts.getParameter (paramId), [this] (float v) { index = juce::jlimit (0, names.size() - 1, (int) std::round (v)); repaint(); })
    {
        attach.sendInitialUpdate();
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (0.5f);
        const juce::Colour acc = grimoire::on() ? grimoire::col::ember : fab::blue;
        const float r = b.getHeight() * 0.5f, seg = b.getWidth() / (float) names.size();
        g.setColour (fab::pillOff);
        g.fillRoundedRectangle (b, r);
        g.setColour (fab::border);
        g.drawRoundedRectangle (b, r, 1.0f);
        slide.to ((float) index);   // choice slide (SkAnim.h)
        const juce::Rectangle<float> sel (b.getX() + seg * juce::jlimit (0.0f, (float) names.size() - 1.0f, slide.get()), b.getY(), seg, b.getHeight());
        g.setColour (acc.withAlpha (0.30f));
        g.fillRoundedRectangle (sel.reduced (1.5f), r - 1.5f);
        g.setColour (acc);
        g.drawRoundedRectangle (sel.reduced (1.5f), r - 1.5f, 1.0f);
        g.setFont (fab::caps (10.0f));
        for (int i = 0; i < names.size(); ++i)
        {
            g.setColour (i == index ? fab::text : fab::dim);
            fab::fitText (g, names[i], juce::Rectangle<float> (b.getX() + seg * (float) i, b.getY(), seg, b.getHeight()).reduced (2.0f, 0.0f), juce::Justification::centred);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = juce::jlimit (0, names.size() - 1, (int) (e.position.x / (float) getWidth() * (float) names.size()));
        if (i != index) { attach.setValueAsCompleteGesture ((float) i); index = i; repaint(); }
    }

private:
    juce::StringArray names;
    int index = 0;
    sk::anim::Spring slide { *this, 1.3f };
    juce::ParameterAttachment attach;
};

// Invisible area that only carries a hover tooltip.
struct LmTipArea : public juce::Component, public juce::SettableTooltipClient {};

class LoudmarkAudioProcessorEditor : public juce::Component,
                                     private juce::Timer,
                                     private grimoire::Listener
{
public:
    static constexpr int designW = 900, designH = 568;

    explicit LoudmarkAudioProcessorEditor (LoudmarkAudioProcessor&);
    ~LoudmarkAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    brand::Hook brandHook { *this };   // a click on the logo / "Audio Summoner" / the version opens the website (Brand.h)
    sk::motion::Ambient ambient { [] { return grimoire::on() ? grimoire::col::ember : fab::blue; } };   // quiet drifting motes behind the controls (SkMotion.h)
    void timerCallback() override;
    void styleChanged() override;

    struct Verdict
    {
        enum Kind { waiting, pass, over, under } kind = waiting;
        juce::StringArray reasons;
    };
    Verdict judge() const;

    void drawColumn (juce::Graphics&, juce::Rectangle<float> col, const juce::String& label, const juce::String& value,
                     const juce::String& unit, float frac, juce::Colour barColour, float markFrac, float tolFrac,
                     const juce::String& foot, float tickFrac = -1.0f, bool fromTop = false) const;
    void drawHistory (juce::Graphics&, juce::Rectangle<float> r) const;

    LoudmarkAudioProcessor& proc;

    FabKnob kTarget, kCeiling, kTol;
    LmModeSwitch modeSwitch;
    FabSwitch sBypass;
    FabPresetBar specBar;
    LmButton measureButton { "MEASURE" };
    LmButton resetButton { "RESET METERS" };
    LmTipArea tipMeters[6], tipBadge, tipHist;
    sk::help::Button helpButton;
    sk::help::TooltipWindow tooltips { this, 650 };
    grimoire::StyleSwitch styleSwitch;
    grimoire::ScopedListener styleListener { *this };

    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::vector<std::unique_ptr<SliderAtt>> sliderAtts;
    std::vector<std::unique_ptr<ButtonAtt>> buttonAtts;

    // polled state (message thread)
    loudmark::Readout ro;
    float grHeld = 0.0f;
    // average and max of the momentary and short-term readings since the last RESET METERS (silence below -70 LUFS is left out)
    float maxM = -120.0f, maxS = -120.0f;
    double sumMPow = 0.0, sumSPow = 0.0;
    long nM = 0, nS = 0;
    int tick = 0, epoch = 0, shownMode = -1;
    std::vector<float> histM, histS;   // one point per 0.5 s, newest last
    static constexpr int histMax = 240;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LoudmarkAudioProcessorEditor)
};
