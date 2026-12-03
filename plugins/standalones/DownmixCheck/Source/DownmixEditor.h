#pragma once

#include "DownmixProcessor.h"
#include "DownmixVerdict.h"
#include "../../Upmix71/Source/FabUI.h"   // look and feel shared with Upmix71 (fab::, FabKnob, FabSwitch, FabPresetBar)
#include "SummonerKit/SkHelp.h"
#include <array>
#include <functional>
#include <memory>
#include <vector>
#include "Brand.h"

// A row of exclusive choices in the Upmix style (listen mode, coefficient set, bass management).
class DmxSegment : public juce::Component, public juce::SettableTooltipClient
{
public:
    DmxSegment (const juce::StringArray& labels, const juce::Colour& accentColour, float fontSize)
        : names (labels), accentRef (&accentColour), fontPx (fontSize) {}

    std::function<void (int)> onPick;

    void setIndex (int i) { if (i != index) { index = i; repaint(); } }
    int getIndex() const { return index; }

    void paint (juce::Graphics& g) override
    {
        const int n = names.size();
        if (n == 0) return;
        const float w = (float) getWidth() / (float) n;
        for (int i = 0; i < n; ++i)
        {
            const auto r = juce::Rectangle<float> (w * (float) i, 0.0f, w, (float) getHeight()).reduced (2.0f);
            const bool on = i == index, hot = i == hover;
            if (grimoire::on())
            {
                grimoire::button (g, r, names[i], on, hot, fontPx + 1.0f);
                continue;
            }
            const juce::Colour acc = *accentRef;
            g.setColour (on ? acc.withAlpha (0.30f) : (hot ? fab::pillOff.brighter (0.1f) : fab::pillOff));
            g.fillRoundedRectangle (r, 6.0f);
            g.setColour (on ? acc : (hot ? fab::dim : fab::border));
            g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, on ? 1.5f : 1.0f);
            g.setColour (on ? fab::text : fab::dim);
            g.setFont (fab::sans (fontPx, true));
            g.drawFittedText (names[i], r.reduced (2.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { setHover (indexAt (e.x)); }
    void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = indexAt (e.x);
        if (i >= 0 && onPick) onPick (i);
    }

private:
    int indexAt (int x) const
    {
        const int n = names.size();
        return n > 0 ? juce::jlimit (0, n - 1, x * n / juce::jmax (1, getWidth())) : -1;
    }
    void setHover (int h) { if (h != hover) { hover = h; repaint(); } }

    juce::StringArray names;
    const juce::Colour* accentRef;
    float fontPx;
    int index = 0, hover = -1;
};

// A small amber button that applies one fix of the verdict (1.3)
class DmxFixButton : public juce::Button
{
public:
    DmxFixButton() : juce::Button ("fix") {}
    sk::tactile::CornerFx corners { *this };
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        if (grimoire::on()) corners.set (over, down);   // four small runes in the corners wake on hover, in Grimoire only (SkTactile.h); drawn last
        juce::ScopeGuard cornersLast { [&] { if (grimoire::on()) corners.paint (g, r, fab::dim, fab::amber, getToggleState()); } };
        if (grimoire::on()) { grimoire::button (g, r, getButtonText(), true, over, 10.0f); return; }
        g.setColour (down ? fab::amber.withAlpha (0.55f) : (over ? fab::amber.withAlpha (0.35f) : fab::pillOff));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (fab::amber);
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
        g.setColour (fab::text);
        g.setFont (fab::sans (10.0f, true));
        g.drawFittedText (getButtonText(), getLocalBounds().reduced (4, 0), juce::Justification::centred, 1, 0.7f);
    }
};

class DownmixCheckAudioProcessorEditor : public juce::Component,
                                         private juce::Timer,
                                         private grimoire::Listener
{
public:
    static constexpr int designW = 860, designH = 744;

    explicit DownmixCheckAudioProcessorEditor (DownmixCheckAudioProcessor&);
    ~DownmixCheckAudioProcessorEditor() override;
    bool keyPressed (const juce::KeyPress& k) override { return undo.key (k); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    brand::Hook brandHook { *this };   // a click on the logo / "Audio Summoner" / the version opens the website (Brand.h)
    sk::motion::Ambient ambient { [] { return grimoire::on() ? grimoire::col::ember : fab::blue; } };   // quiet drifting motes behind the controls (SkMotion.h)
    void timerCallback() override;
    void styleChanged() override;
    void bindSegment (DmxSegment& seg, const char* id, std::unique_ptr<juce::ParameterAttachment>& att);
    int flagAt (juce::Point<float> p) const;   // -1 if none
    void applyFix (int row, int slot);
    void updateVerdict();
    void drawMeters (juce::Graphics&);
    sk::anim::Embers embers { *this };
    void drawAnalysis (juce::Graphics&);
    void drawGuardReadout (juce::Graphics&);
    void drawActivity (juce::Graphics&);
    void drawLowEnd (juce::Graphics&);

    DownmixCheckAudioProcessor& proc;
    dmx::Analysis an;
    int hoverFlag = -1;
    dmx::Verdict verdict;
    std::array<DmxFixButton, 6> fixButtons;   // three issue rows, two fixes each

    DmxSegment listenSeg, coefSeg, bassSeg, viewSeg;   // viewSeg: LEVELS / ACTIVITY on the left-hand panel
    DmxFixButton clearButton;                           // forgets the activity history
    bool activityView = false;
    int actCount = 0;
    float actBins[dmx::kNumCh][dmx::kActBins] = {};
    FabKnob kCentre, kSide, kRear, kLfeFold, kTrim, kXover, kCeiling;
    FabSwitch sFoldLfe, sNormalise, sLowpass, sPolarity, sMute, sBypass;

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
    std::unique_ptr<juce::ParameterAttachment> listenAtt, coefAtt, bassAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DownmixCheckAudioProcessorEditor)
};
