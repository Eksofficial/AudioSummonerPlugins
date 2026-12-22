#pragma once

#include "HollowProcessor.h"
#include "../../Upmix71/Source/FabUI.h"   // look and feel shared with the other standalones
#include "SummonerKit/SkHelp.h"
#include "SummonerKit/SkMaterialArt.h"
#include "SummonerKit/SkLicenseUI.h"
#include <functional>
#include <memory>
#include <vector>
#include "Brand.h"

//==============================================================================
// Colours per surface (W E N S Floor Ceiling), the same as Masonry's plan.
inline juce::Colour hollowSurfaceColour (int s)
{
    switch (s)
    {
        case 0: return fab::blue;
        case 1: return fab::teal;
        case 2: return fab::violet;
        case 3: return fab::amber;
        case 4: return juce::Colour (0xff7fb069);
        case 5: return juce::Colour (0xffc77f9a);
        default: return fab::dim;
    }
}

// A plain text button in the Fab style.
class HlTextButton : public juce::Button
{
public:
    explicit HlTextButton (const juce::String& t) : juce::Button (t) {}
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
        g.setFont (fab::sans (11.0f, true));
        g.drawText (getButtonText(), b, juce::Justification::centred, false);
    }
};

// Horizontal mini slider: caption and value above a thin track.
class HlMiniSlider : public juce::Slider
{
public:
    HlMiniSlider (const juce::String& labelText, const juce::String& suffixText, int decimalPlaces, const juce::Colour& accentColour)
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
        const auto valueText = reason.isNotEmpty() ? reason : juce::String (getValue(), decimals) + suffix;   // a control that does not apply says why in the value slot
        const auto valueFont = fab::sans (reason.isNotEmpty() ? 9.5f : 10.0f, reason.isEmpty());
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
    void setReason (const juce::String& r, bool dimmed)   // docs/design-system: dim to 42 %, the reason in the value slot
    {
        if (reason != r) { reason = r; repaint(); }
        setAlpha (dimmed ? 0.42f : 1.0f);
    }
private:
    juce::String reason;
    sk::anim::ValueTick vtick { *this };
    juce::String label, suffix;
    int decimals;
    const juce::Colour* accentRef;
};

// A button that opens a menu of the choices of a choice parameter. surface >= 0 draws a colour chip
// and a caption (the wall it belongs to); surface < 0 with a caption just shows the caption.
class HlChoice : public juce::Component, public juce::SettableTooltipClient
{
public:
    HlChoice (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, juce::StringArray items,
              const juce::String& captionText, int surfaceIndex)
        : names (std::move (items)), caption (captionText), surface (surfaceIndex),
          attach (*apvts.getParameter (paramId), [this] (float v) { index = juce::jlimit (0, names.size() - 1, (int) std::round (v)); repaint(); })
    {
        attach.sendInitialUpdate();
    }
    void setReason (const juce::String& r, bool dimmed) { if (reason != r) { reason = r; repaint(); } setAlpha (dimmed ? 0.42f : 1.0f); }
    juce::String reason;
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (0.5f);
        const bool over = isMouseOver();
        g.setColour (over ? fab::pillOff.brighter (0.08f) : fab::pillOff);
        g.fillRoundedRectangle (b, 5.0f);
        g.setColour (isEnabled() ? (over ? fab::dim : fab::border) : fab::faint);
        g.drawRoundedRectangle (b, 5.0f, 1.0f);
        auto inner = b.reduced (6.0f, 2.0f);
        if (surface >= 0)
        {
            // a swatch of the material, edged in the surface's own colour (the one the plan and the legend use)
            const juce::Rectangle<float> sw (inner.getX() - 1.0f, inner.getY() + 2.0f, 12.0f, inner.getHeight() - 4.0f);
            sk::matart::fill (g, sw, index, isEnabled() ? 1.0f : 0.4f, 0.55f);
            g.setColour (hollowSurfaceColour (surface)); g.drawRect (sw, 1.4f);
            inner.removeFromLeft (16.0f);
        }
        if (caption.isNotEmpty())
        {
            g.setColour (fab::dim);
            g.setFont (fab::caps (9.0f));
            g.drawText (caption, inner.removeFromTop (inner.getHeight() * 0.42f), juce::Justification::centredLeft, false);
        }
        g.setColour (isEnabled() && reason.isEmpty() ? fab::text : fab::dim);
        g.setFont (fab::sans (10.5f, reason.isEmpty()));
        g.drawFittedText (reason.isNotEmpty() ? reason : names[index], inner.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    }
    void mouseDown (const juce::MouseEvent&) override
    {
        if (! isEnabled()) return;
        juce::PopupMenu m;
        for (int i = 0; i < names.size(); ++i) m.addItem (i + 1, names[i], true, i == index);
        m.setLookAndFeel (&fab::lnf());   // the menu takes the window's look (a menu has none of its own)
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                         [safe = juce::Component::SafePointer<HlChoice> (this)] (int r)
                         {
                             if (safe == nullptr || r <= 0) return;
                             safe->attach.setValueAsCompleteGesture ((float) (r - 1));
                             safe->index = r - 1;
                             safe->repaint();
                         });
    }
private:
    juce::StringArray names;
    juce::String caption;
    int surface, index = 0;
    juce::ParameterAttachment attach;
};

//==============================================================================
// The four read-only displays. Each paints from the editor's View (refreshed ~30 x per second).
class HollowDisplay : public juce::Component, public juce::SettableTooltipClient
{
public:
    HollowDisplay (HollowAudioProcessor& p, const hollow::View& v) : proc (p), view (v) {}
protected:
    HollowAudioProcessor& proc;
    const hollow::View& view;
};

// The energy decay curve: dB (0 .. -60) against time. The double slope of a coupled room shows here.
class EdcView : public HollowDisplay
{
public:
    using HollowDisplay::HollowDisplay;
    void paint (juce::Graphics&) override;
};

// Top-down room sketch (north up): walls in the surface colours, openings as gaps, axis weights as arrows.
class SketchView : public HollowDisplay
{
public:
    using HollowDisplay::HollowDisplay;
    void paint (juce::Graphics&) override;
    // 2026-12-14 audit: S (Source) and L (Listener) are dragged in the sketch; they write Source X / Y and Listener X / Y
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    juce::Rectangle<float> roomRect;   // the main room as last drawn
    bool sourceDraggable = false;
    int dragging = -1;                 // 0 = source, 1 = listener
    juce::Point<float> markPos (int which) const;
    void moveTo (int which, juce::Point<float> p);
};

// Reverb time readouts: bands, axes, chamber, exterior.
class RtView : public HollowDisplay
{
public:
    using HollowDisplay::HollowDisplay;
    void paint (juce::Graphics&) override;
};

// The 7 speakers with live bars.
class SpeakerView : public HollowDisplay
{
public:
    using HollowDisplay::HollowDisplay;
    void paint (juce::Graphics&) override;
};

//==============================================================================
class HollowAudioProcessorEditor : public juce::Component,
                                   private juce::Timer,
                                   private grimoire::Listener
{
public:
    static constexpr int designW = 940, designH = 886;

    explicit HollowAudioProcessorEditor (HollowAudioProcessor&);
    ~HollowAudioProcessorEditor() override;
    bool keyPressed (const juce::KeyPress& k) override { return undo.key (k); }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    brand::Hook brandHook { *this };   // a click on the logo / "Audio Summoner" / the version opens the website (Brand.h)
    sk::motion::Ambient ambient { [] { return grimoire::on() ? grimoire::col::ember : fab::blue; } };   // quiet drifting motes behind the controls (SkMotion.h)
    void timerCallback() override;
    void styleChanged() override;
    void showOptions();
    void setParamGesture (int idx, float v);

    // room link
    void setStatus (const juce::String& text, bool ok);

    HollowAudioProcessor& proc;
    hollow::View view {};
    // what the live graphs last drew: they repaint only when this changes (the software renderer made a 30 Hz repaint of all of them slow)
    std::array<float, hp::Count> shownParams {};
    hollow::View shownKey {};
    float shownPeaks[8] {};
    bool haveShown = false;

    EdcView edc;
    SketchView sketch;
    RtView rt;
    SpeakerView spk;

    // bottom strip (small) and the big feature knobs
    FabKnob kSize, kPre, kOnset, kTail, kDecay, kBright, kEndless, kLow, kHigh, kMix, kOut;
    FabKnob kOpen, kAxis, kOcc;
    HlMiniSlider mW, mD, mH, mSize;
    HlMiniSlider mCSize, mCDecay, mDoorway, mCLevel;
    HlMiniSlider mOpenSpeed, mOutLevel, mBass, mChar;
    FabSwitch sChamber, sSource, sNatural, sAuto, sAfter, sPreview;
    std::unique_ptr<HlChoice> mats[6];
    HlChoice chamberMat, outsideType;
    HlTextButton linkButton { "LINKED" };
    HlTextButton optionsButton { "OPTIONS" }, allWallsButton { "ALL WALLS..." };
    void pickAllWalls();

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

    std::unique_ptr<juce::FileChooser> chooser;
    juce::File lastFolder;
    juce::String statusText;
    bool statusOk = true;
    juce::uint32 statusUntil = 0;

    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::vector<std::unique_ptr<SliderAtt>> sliderAtts;
    std::vector<std::unique_ptr<ButtonAtt>> buttonAtts;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HollowAudioProcessorEditor)
};
