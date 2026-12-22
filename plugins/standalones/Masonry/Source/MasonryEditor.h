#pragma once

#include "MasonryProcessor.h"
#include "../../Upmix71/Source/FabUI.h"   // look and feel shared with the other standalones
#include "SummonerKit/SkHelp.h"
#include "SummonerKit/SkMaterialArt.h"
#include "SummonerKit/SkLicenseUI.h"
#include "../../Hollow/Source/RoomFiles.h"   // room link: the shared last-room file
#include <functional>
#include <memory>
#include <vector>
#include "Brand.h"

//==============================================================================
// Colours per surface (W E N S Floor Ceiling, 6 = 2nd/3rd order). W..S follow the style switch.
inline juce::Colour masonrySurfaceColour (int s)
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

// Which wall (0 West, 1 East, 2 North, 3 South, 4 Floor, 5 Ceiling) the pointer is over / the user picked. Shared by the
// room plan, the echogram legend and the Surfaces tiles. Purely visual: nothing here is saved.
struct WallFocus
{
    int hover = -1, selected = -1;
    int shown() const { return hover >= 0 ? hover : selected; }
};

// A plain text button in the Fab style.
class MsTextButton : public juce::Button
{
public:
    explicit MsTextButton (const juce::String& t) : juce::Button (t) {}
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
        g.drawFittedText (getButtonText(), b.reduced (2.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
    }
};

// Horizontal mini slider: caption and value above a thin track.
class MiniSlider : public juce::Slider
{
public:
    MiniSlider (const juce::String& labelText, const juce::String& suffixText, int decimalPlaces, const juce::Colour& accentColour)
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
        g.setColour (fab::dim);
        g.setFont (fab::caps (9.0f));
        g.drawText (label, b.withHeight (14.0f), juce::Justification::centredLeft, false);
        const auto vtxt = reason.isNotEmpty() ? reason : juce::String (getValue(), decimals) + suffix;   // a control that does not apply says why in the value slot
        vtick.changed (vtxt);   // value tick (SkAnim.h)
        g.setColour (reason.isNotEmpty() ? fab::dim : vtick.colour (fab::text, *accentRef));
        g.setFont (fab::sans (reason.isNotEmpty() ? 9.5f : 10.0f, reason.isEmpty()));
        g.drawText (vtxt, b.withHeight (14.0f).translated (0.0f, vtick.offset()), juce::Justification::centredRight, false);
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

// N-way segmented switch bound to a choice parameter.
class SegSwitch : public juce::Component, public juce::SettableTooltipClient
{
public:
    SegSwitch (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, juce::StringArray labels)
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
            g.drawFittedText (names[i], juce::Rectangle<float> (b.getX() + seg * (float) i, b.getY(), seg, b.getHeight()).reduced (2.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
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

// A button that opens a menu of the choices of a choice parameter. surface >= 0 draws a colour chip
// and a caption (the wall it belongs to).
class ChoiceButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    ChoiceButton (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, juce::StringArray items,
                  const juce::String& captionText, int surfaceIndex)
        : names (std::move (items)), caption (captionText), surface (surfaceIndex),
          attach (*apvts.getParameter (paramId), [this] (float v) { index = juce::jlimit (0, names.size() - 1, (int) std::round (v)); repaint(); })
    {
        attach.sendInitialUpdate();
    }
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (0.5f);
        const bool over = isMouseOver();
        const bool lit = focus != nullptr && surface >= 0 && focus->shown() == surface;   // its wall is hovered / selected elsewhere
        g.setColour (over || lit ? fab::pillOff.brighter (0.08f) : fab::pillOff);
        g.fillRoundedRectangle (b, 5.0f);
        g.setColour (lit ? masonrySurfaceColour (surface) : (isEnabled() ? (over ? fab::dim : fab::border) : fab::faint));
        g.drawRoundedRectangle (b, 5.0f, lit ? 1.8f : 1.0f);
        auto inner = b.reduced (6.0f, 2.0f);
        if (surface >= 0)
        {
            // a swatch of the material, edged in the surface's own colour (the one the plan and the legend use)
            const juce::Rectangle<float> sw (inner.getX() - 1.0f, inner.getY() + 2.0f, 12.0f, inner.getHeight() - 4.0f);
            sk::matart::fill (g, sw, index, isEnabled() ? 1.0f : 0.4f, 0.55f);
            g.setColour (masonrySurfaceColour (surface)); g.drawRect (sw, 1.4f);
            inner.removeFromLeft (16.0f);
        }
        if (caption.isNotEmpty())
        {
            g.setColour (fab::dim);
            g.setFont (fab::caps (8.0f));
            g.drawFittedText (caption, inner.removeFromTop (inner.getHeight() * 0.42f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
        }
        g.setColour (isEnabled() ? fab::text : fab::dim);
        g.setFont (fab::sans (10.5f, true));
        g.drawFittedText (names[index], inner.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    }
    void mouseDown (const juce::MouseEvent&) override
    {
        if (focus != nullptr && surface >= 0) focus->selected = surface;
        showMenu();
    }
    void mouseEnter (const juce::MouseEvent&) override { if (focus != nullptr && surface >= 0) focus->hover = surface; repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { if (focus != nullptr && focus->hover == surface) focus->hover = -1; repaint(); }

    // Opens the choice menu: under the button, or at screenArea (screen coordinates) when given (the room plan opens it at the wall).
    void showMenu (const juce::Rectangle<int>* screenArea = nullptr)
    {
        if (! isEnabled()) return;
        juce::PopupMenu m;
        for (int i = 0; i < names.size(); ++i) m.addItem (i + 1, names[i], true, i == index);
        auto opts = juce::PopupMenu::Options();
        opts = screenArea != nullptr ? opts.withTargetScreenArea (*screenArea) : opts.withTargetComponent (this);
        m.setLookAndFeel (&fab::lnf());   // the menu takes the window's look (a menu has none of its own)
        m.showMenuAsync (opts,
                         [safe = juce::Component::SafePointer<ChoiceButton> (this)] (int r)
                         {
                             if (safe == nullptr || r <= 0) return;
                             safe->attach.setValueAsCompleteGesture ((float) (r - 1));
                             safe->index = r - 1;
                             safe->repaint();
                         });
    }
    WallFocus* focus = nullptr;
    int materialIndex() const { return index; }
    juce::String materialName() const { return names[juce::jlimit (0, names.size() - 1, index)]; }
private:
    juce::StringArray names;
    juce::String caption;
    int surface, index = 0;
    juce::ParameterAttachment attach;
};

//==============================================================================
// The echogram: delay (x) against level (y) of every tap; drag a first-order stem to move its wall.
class EchogramView : public juce::Component, public juce::SettableTooltipClient
{
public:
    EchogramView (MasonryAudioProcessor& p, const masonry::View& v) : proc (p), view (v) {}
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; if (focus != nullptr) focus->hover = -1; repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    WallFocus* focus = nullptr;
    std::function<juce::String (int)> materialOf;   // wall -> material name (for the readout)

private:
    bool slapMode() const { return proc.raw (mp::Mode) > 0.5f; }
    juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().withTrimmedLeft (42.0f).withTrimmedRight (14.0f).withTrimmedTop (34.0f).withTrimmedBottom (26.0f); }
    float rangeMs() const;
    float xOf (float ms) const;
    float yOf (float db) const;
    int  tapAt (juce::Point<float> p) const;
    int  dragKind (const masonry::Tap& t) const;   // 0 none, 1 room wall, 2 slap wall 1, 3 slap wall 2
    juce::Rectangle<float> rangeButton() const { return { (float) getWidth() - 150.0f, 8.0f, 136.0f, 20.0f }; }
    void applyDrag (float delayMs);
    void endGestures();

    MasonryAudioProcessor& proc;
    const masonry::View& view;
    float roomRange = 100.0f, slapRange = 0.0f;   // ms; 0 = auto
    int hover = -1;

    // drag state
    int dragTapIdx = -1, kind = 0, surf = 0;
    masonry::View v0 {};
    float start[mp::Count] = {};
    std::vector<juce::RangedAudioParameter*> touched;
};

// Room plan (Room mode) or the wall strip (Slapback mode).
class PlanView : public juce::Component, public juce::SettableTooltipClient
{
public:
    PlanView (MasonryAudioProcessor& p, const masonry::View& v) : proc (p), view (v) {}
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    WallFocus* focus = nullptr;
    std::function<void (int wall, juce::Rectangle<int> screenArea)> onWallMenu;   // open that surface's material menu there
    std::function<juce::String (int)> materialOf;                                  // wall -> material name

private:
    bool slapMode() const { return proc.raw (mp::Mode) > 0.5f; }
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat().withTrimmedLeft (16.0f).withTrimmedRight (16.0f).withTrimmedTop (34.0f).withTrimmedBottom (50.0f); }
    juce::Rectangle<float> chipRect (int wall) const   // Floor (4) and Ceiling (5) chips under the plan
    {
        const auto b = getLocalBounds().toFloat();
        return wall == 4 ? juce::Rectangle<float> (16.0f, b.getBottom() - 46.0f, 58.0f, 14.0f)
                         : juce::Rectangle<float> (80.0f, b.getBottom() - 46.0f, 66.0f, 14.0f);
    }
    int  hitWall (juce::Point<float> p) const;   // 0..3 plan walls, 4 floor chip, 5 ceiling chip, -1
    void applyWallDrag (const juce::MouseEvent& e);
    void setFocusHover (int w);
    juce::String dimsText() const;
    struct Xf { float ox, oy, s; };
    Xf xf() const;
    juce::Point<float> toPx (const Xf& t, float x, float y) const { return { t.ox + x * t.s, t.oy + y * t.s }; }
    juce::Point<float> distMap (float x, float y) const;
    int  hitRoom (juce::Point<float> p) const;   // 0 listener, 1 A, 2 B, 3 source, -1
    int  hitSlap (juce::Point<float> p) const;   // 1 wall 1, 2 wall 2, -1
    float slapY (float dist) const;
    float slapDistAt (float y) const;
    void beginGesture (std::initializer_list<int> idx);
    void endGestures();
    void setParam (int idx, float v);

    MasonryAudioProcessor& proc;
    const masonry::View& view;
    int drag = -1;
    std::vector<juce::RangedAudioParameter*> touched;

    // wall drag (the room resizes through the room-size parameters; positions are kept inside)
    int wallDrag = -1;
    bool wallMoved = false;
    juce::Point<float> downPos;
    float dragScale = 1.0f;          // pixels per scene metre at mouse-down (frozen so the live re-fit of the plan cannot feed back)
    float startVal[mp::Count] = {};
};

//==============================================================================
class MasonryAudioProcessorEditor : public juce::Component,
                                    private juce::Timer,
                                    private grimoire::Listener
{
public:
    static constexpr int designW = 860, designH = 744;

    explicit MasonryAudioProcessorEditor (MasonryAudioProcessor&);
    ~MasonryAudioProcessorEditor() override;
    bool keyPressed (const juce::KeyPress& k) override { return undo.key (k); }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    brand::Hook brandHook { *this };   // a click on the logo / "Audio Summoner" / the version opens the website (Brand.h)
    sk::motion::Ambient ambient { [] { return grimoire::on() ? grimoire::col::ember : fab::blue; } };   // quiet drifting motes behind the controls (SkMotion.h)
    void timerCallback() override;
    void styleChanged() override;
    void applyModeLayout();
    void showOptions();
    void setParamGesture (int idx, float v);

    // room link (SAVE ROOM / LOAD ROOM / USE LAST ROOM, shared with Hollow)
    void setStatus (const juce::String& text, bool ok);

    MasonryAudioProcessor& proc;
    masonry::View view {};
    // what the live graphs last drew: they repaint only when this changes (the software renderer made a 30 Hz repaint of all of them slow)
    std::array<float, mp::Count> shownParams {};
    masonry::View shownKey {};
    float shownPeaks[8] {};
    bool haveShown = false;
    bool shownSlap = false;

    EchogramView echo;
    PlanView plan;

    FabKnob kSize, kDist, kPre, kFade, kReflect, kExag, kBright, kGiant, kDiffuse, kSeed, kMix, kOut;
    FabKnob kSDist, kSLevel, kSRep, kSTone, kSWidth;
    FabModeSwitch modeSwitch;
    SegSwitch moveSwitch;
    FabSwitch sLoop, sDoppler, sSync, sSlap2, sPreview;
    MiniSlider mSpeed, mRadius, mS2Dist, mS2Level, mBass, mChar;
    std::unique_ptr<ChoiceButton> mats[6];
    ChoiceButton noteButton;
    MsTextButton optionsButton { "OPTIONS" };
    MsTextButton allWallsButton { "ALL WALLS..." };
    void pickAllWalls();
    MsTextButton linkButton { "LINKED" };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::File lastFolder = roomfiles::defaultFolder();
    juce::String statusText;
    bool statusOk = true;
    juce::uint32 statusUntil = 0;

    sk::extra::ArrowButton undoButton { false, [] { return grimoire::on() ? grimoire::col::ember : fab::blue; }, [] { return fab::pillOff; } };
    sk::extra::ArrowButton redoButton { true,  [] { return grimoire::on() ? grimoire::col::ember : fab::blue; }, [] { return fab::pillOff; } };
    juce::TextButton licenseButton { "ENTER KEY" };   // shown only while unlicensed
    sk::extra::StoreLink storeLink { [] { return grimoire::on() ? grimoire::col::ember : fab::blue; } };
    sk::extra::UndoTracker undo;
    WallFocus wallFocus;
    int lastFocusKey = -2;
    sk::help::Button helpButton;
    sk::help::TooltipWindow tooltips { this, 650 };
    grimoire::StyleSwitch styleSwitch;
    FabPresetBar presetBar;
    grimoire::ScopedListener styleListener { *this };

    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::vector<std::unique_ptr<SliderAtt>> sliderAtts;
    std::vector<std::unique_ptr<ButtonAtt>> buttonAtts;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MasonryAudioProcessorEditor)
};
