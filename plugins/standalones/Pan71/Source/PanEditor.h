#pragma once

#include "PanProcessor.h"
#include "../../Upmix71/Source/FabUI.h"   // look and feel shared with the other standalones
#include "SummonerKit/SkHelp.h"
#include "SummonerKit/SkLicenseUI.h"
#include <functional>
#include <memory>
#include <vector>
#include "Brand.h"

//==============================================================================
// Small widgets in the Fab style (the same family as Masonry's, kept local so the plugins stay independent).

class PnTextButton : public juce::Button
{
public:
    explicit PnTextButton (const juce::String& t) : juce::Button (t) {}
    sk::tactile::CornerFx corners { *this };
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto b = getLocalBounds().toFloat().reduced (0.5f);
        const auto acc = grimoire::on() ? grimoire::col::ember : fab::blue;
        if (grimoire::on()) corners.set (over, down);   // four small runes in the corners wake on hover, in Grimoire only (SkTactile.h); drawn last
        juce::ScopeGuard cornersLast { [&] { if (grimoire::on()) corners.paint (g, b, fab::dim, acc, getToggleState()); } };
        g.setColour (down ? acc.withAlpha (0.3f) : (over ? acc.withAlpha (0.12f) : juce::Colours::transparentBlack));
        g.fillRoundedRectangle (b, 4.0f);
        g.setColour (acc);
        g.drawRoundedRectangle (b, 4.0f, 1.0f);
        g.setFont (fab::sans (10.5f, true));
        fab::fitText (g, getButtonText(), b.reduced (3.0f, 0.0f), juce::Justification::centred);
    }
};

// Horizontal mini slider: caption and value above a thin track.
class PnSlider : public juce::Slider
{
public:
    PnSlider (const juce::String& labelText, const juce::String& suffixText, int decimalPlaces, const juce::Colour& accentColour)
        : label (labelText), suffix (suffixText), decimals (decimalPlaces), accentRef (&accentColour)
    {
        setSliderStyle (juce::Slider::LinearHorizontal);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    }
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        const auto mo = sk::motion::animate (*this, (float) valueToProportionOfLength (getValue()), 0.002f);   // glides, glows
        const float pos = mo.v;
        const auto valueText = juce::String (getValue(), decimals) + suffix;
        const auto valueFont = fab::sans (10.0f, true);
        const float valueW = juce::GlyphArrangement::getStringWidth (valueFont, valueText) + 6.0f;
        g.setColour (fab::dim);
        g.setFont (fab::caps (9.0f));
        fab::fitText (g, label, b.withHeight (14.0f).withTrimmedRight (valueW), juce::Justification::centredLeft);   // label gives way to the value
        vtick.changed (valueText);   // value tick (SkAnim.h)
        g.setColour (vtick.colour (fab::text, *accentRef));
        g.setFont (valueFont);
        g.drawText (valueText, b.withHeight (14.0f).translated (0.0f, vtick.offset()), juce::Justification::centredRight, false);
        const float y = b.getBottom() - 7.0f, x0 = b.getX() + 4.0f, x1 = b.getRight() - 4.0f;
        // ten detents: the one the thumb crosses flashes and the thumb gives a small bump (SkTactile.h)
        auto& tac = sk::tactile::of (*this);
        tac.detents ((float) valueToProportionOfLength (getValue()), isMouseButtonDown());
        sk::tactile::drawDetents (g, tac, x0, x1, y, fab::dim, fab::text);
        const float lift = tac.bump * 2.2f;
        g.setColour (fab::track);
        g.fillRoundedRectangle (x0, y - 1.5f, x1 - x0, 3.0f, 1.5f);
        const juce::Colour acc = *accentRef;
        const float xv = x0 + pos * (x1 - x0);
        sk::motion::drawHalo (g, { xv, y }, 6.0f, acc, mo.hot, mo.flash);
        g.setColour (isMouseOverOrDragging() ? acc.brighter (0.25f) : acc);
        g.fillRoundedRectangle (x0, y - 1.5f, xv - x0, 3.0f, 1.5f);
        g.fillEllipse (xv - 5.0f, y - 5.0f - lift, 10.0f, 10.0f);
    }
private:
    sk::anim::ValueTick vtick { *this };
    juce::String label, suffix;
    int decimals;
    const juce::Colour* accentRef;
};

// N-way segmented switch bound to a choice parameter.
class PnSeg : public juce::Component, public juce::SettableTooltipClient
{
public:
    PnSeg (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, juce::StringArray labels)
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
        g.setFont (fab::caps (9.0f));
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

// A button that opens a menu of fixed values for a float parameter (the beats per cycle).
class PnValueMenu : public juce::Component, public juce::SettableTooltipClient
{
public:
    PnValueMenu (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, std::vector<float> v, const juce::String& captionText)
        : values (std::move (v)), caption (captionText),
          attach (*apvts.getParameter (paramId), [this] (float x) { current = x; repaint(); })
    {
        attach.sendInitialUpdate();
    }
    static juce::String beatsText (float v)
    {
        const juce::String n = std::abs (v - std::round (v)) < 0.001f ? juce::String ((int) std::lround (v)) : juce::String (v, 2);
        return n + (std::abs (v - 1.0f) < 0.001f ? " beat" : " beats");
    }
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (0.5f);
        const bool over = isMouseOver() && isEnabled();
        g.setColour (over ? fab::pillOff.brighter (0.08f) : fab::pillOff);
        g.fillRoundedRectangle (b, 5.0f);
        g.setColour (isEnabled() ? (over ? fab::dim : fab::border) : fab::faint);
        g.drawRoundedRectangle (b, 5.0f, 1.0f);
        auto inner = b.reduced (6.0f, 2.0f);
        if (caption.isNotEmpty())
        {
            g.setColour (fab::dim);
            g.setFont (fab::caps (8.0f));
            g.drawText (caption, inner.removeFromTop (inner.getHeight() * 0.42f), juce::Justification::centredLeft, false);
        }
        g.setColour (isEnabled() ? fab::text : fab::dim);
        g.setFont (fab::sans (10.5f, true));
        g.drawFittedText (beatsText (current), inner.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    }
    void mouseDown (const juce::MouseEvent&) override
    {
        if (! isEnabled()) return;
        juce::PopupMenu m;
        for (size_t i = 0; i < values.size(); ++i)
            m.addItem ((int) i + 1, beatsText (values[i]), true, std::abs (values[i] - current) < 0.001f);
        m.setLookAndFeel (&fab::lnf());   // the menu takes the window's look (a menu has none of its own)
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                         [safe = juce::Component::SafePointer<PnValueMenu> (this)] (int r)
                         {
                             if (safe == nullptr || r <= 0 || r > (int) safe->values.size()) return;
                             safe->current = safe->values[(size_t) r - 1];
                             safe->attach.setValueAsCompleteGesture (safe->current);
                             safe->repaint();
                         });
    }
private:
    std::vector<float> values;
    juce::String caption;
    float current = 4.0f;
    juce::ParameterAttachment attach;
};

//==============================================================================
// The top-down field: speakers glow with their live gain, the source dot is dragged to set angle (and distance).
class PanFieldView : public juce::Component, public juce::SettableTooltipClient
{
public:
    PanFieldView (PanAudioProcessor& p, const pan71::View& v) : proc (p), view (v) {}
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    juce::Point<float> centre() const;
    float radius() const;                                   // pixels at distance 1
    juce::Point<float> toPx (float azDeg, float distFrac) const;
    int  hit (juce::Point<float> p) const;                  // 1 A, 2 B, 3 base/field, -1
    void setP (int idx, float v);
    void applyDrag (const juce::MouseEvent& e);
    void endGestures();

    PanAudioProcessor& proc;
    const pan71::View& view;
    int drag = -1;
    std::vector<juce::RangedAudioParameter*> touched;
};

// The distance-law settings (opened from the DISTANCE / OUTPUT button).
class PanDistPanel : public juce::Component
{
public:
    explicit PanDistPanel (PanAudioProcessor& p);
    void paint (juce::Graphics& g) override { g.fillAll (fab::strip); }
    void resized() override;
private:
    PnSlider sMax, sRef, sFloor, sAir, sClose, sCloseM, sRear;
    PnSeg hardSeg;
    FabSwitch sKeepLR;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> atts;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> batts;
};

//==============================================================================
class PanAudioProcessorEditor : public juce::Component,
                                private juce::Timer,
                                private grimoire::Listener
{
public:
    static constexpr int designW = 900, designH = 656;

    explicit PanAudioProcessorEditor (PanAudioProcessor&);
    ~PanAudioProcessorEditor() override;
    bool keyPressed (const juce::KeyPress& k) override { return undo.key (k); }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    brand::Hook brandHook { *this };   // a click on the logo / "Audio Summoner" / the version opens the website (Brand.h)
    sk::motion::Ambient ambient { [] { return grimoire::on() ? grimoire::col::ember : fab::blue; } };   // quiet drifting motes behind the controls (SkMotion.h)
    void timerCallback() override;
    void styleChanged() override;
    void applyModeLayout();
    void showDistanceSetup();

    PanAudioProcessor& proc;
    pan71::View view {};
    int shownMode = -1;

    PanFieldView field;

    FabKnob kAngle, kDist, kSpread, kFocus, kWidth, kLfe, kRolloff, kMix, kOut;
    PnSeg modeSeg, dirSeg;
    FabSwitch sSync, sLoop, sRestartPlay, sCentre, sDelay, sDoppler, sDistSpread, sPreview;
    PnSlider mSpeed, mPhase, mF8Angle, mF8Dist, mWanderAmt, mWanderRate, mSeed, mPathA, mPathB, mSpreadAmt;
    PnValueMenu beatsMenu;
    PnTextButton restartButton { "RESTART" };
    PnTextButton distButton { "DISTANCE / OUTPUT" };

    sk::extra::ArrowButton undoButton { false, [] { return grimoire::on() ? grimoire::col::ember : fab::blue; }, [] { return fab::pillOff; } };
    sk::extra::ArrowButton redoButton { true,  [] { return grimoire::on() ? grimoire::col::ember : fab::blue; }, [] { return fab::pillOff; } };
    juce::TextButton licenseButton { "ENTER KEY" };   // shown only while unlicensed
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

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PanAudioProcessorEditor)
};
