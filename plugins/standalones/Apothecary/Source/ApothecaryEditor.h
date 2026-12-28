#pragma once

#include "ApothecaryProcessor.h"
#include "../../Upmix71/Source/FabUI.h"   // look and feel shared with the other standalones
#include "SummonerKit/SkHelp.h"
#include "SummonerKit/SkLicenseUI.h"
#include <functional>
#include <memory>
#include <vector>
#include "Brand.h"

// Apothecary's window (1.11.0, "Doctor on top"): the upper half never moves and answers "what is wrong?" (verdict, problems,
// fixes, what the last fix changed, loudness, peak, mono loss, output, and the tone balance against the target). Below it one
// section is open at a time: CHARACTER, TONE, GLUE, SPACE, LOUDNESS or METERS. Each tab says what its section is doing now.
// The editor reads only the processor's public API (getAnalysis, getVerdict, applyFix, ...), never the engine.

namespace apui
{
    inline juce::Colour accent()   { return grimoire::on() ? grimoire::col::ember : fab::blue; }
    // verdict colours, kept apart from the ember of the controls (Dark, then darker ones that read on the parchment: 4.9:1 or more)
    inline juce::Colour okColour()   { return grimoire::lightOn() ? juce::Colour (0xff2f6b3a) : juce::Colour (0xff9cc088); }
    inline juce::Colour lookColour() { return grimoire::lightOn() ? juce::Colour (0xff806000) : juce::Colour (0xfff3cb50); }
    inline juce::Colour badColour()  { return grimoire::lightOn() ? juce::Colour (0xffa3124f) : juce::Colour (0xffec4560); }

    // A panel: raised ground, hairline border, rounded edges, a small-caps caption.
    inline void panel (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& name)
    {
        g.setColour (fab::strip);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (fab::border);
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
        if (name.isNotEmpty())
        {
            g.setColour (accent().interpolatedWith (fab::dim, 0.25f));
            g.setFont (fab::caps (10.0f));
            fab::fitText (g, name, { r.getX() + 12.0f, r.getY() + 4.0f, r.getWidth() * 0.5f, 20.0f }, juce::Justification::centredLeft, 0.7f);
        }
    }
}

// A plain text button in the Fab style (fix buttons, RESET, MORE, EDIT).
class ApButton : public juce::Button
{
public:
    std::function<juce::Colour()> colour = [] { return apui::accent(); };
    float fontH = 10.0f;
    explicit ApButton (const juce::String& t) : juce::Button (t) {}
    sk::tactile::CornerFx corners { *this };
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto b = getLocalBounds().toFloat().reduced (0.5f);
        const auto acc = isEnabled() ? colour() : fab::dim;
        if (grimoire::on()) corners.set (over, down);   // four small runes in the corners wake on hover, in Grimoire only (SkTactile.h); drawn last
        juce::ScopeGuard cornersLast { [&] { if (grimoire::on()) corners.paint (g, b, fab::dim, acc, getToggleState()); } };
        g.setColour (down ? acc.withAlpha (0.35f) : (over ? acc.withAlpha (0.18f) : acc.withAlpha (0.06f)));
        g.fillRoundedRectangle (b, 4.0f);
        g.setColour (acc);
        g.drawRoundedRectangle (b, 4.0f, 1.0f);
        g.setColour (over ? fab::text : acc.interpolatedWith (fab::text, 0.35f));
        g.setFont (fab::sans (fontH, true));
        fab::fitText (g, getButtonText(), b.reduced (grimoire::on() ? 14.0f : 4.0f, 0.0f), juce::Justification::centred, 0.7f);   // (clear of the corner runes)
    }
};

// Horizontal mini slider: caption left, value right (both fitted so they never collide), thin track below.
class ApMini : public juce::Slider
{
public:
    ApMini (const juce::String& labelText, int paramIndex, const juce::Colour& accentColour)
        : label (labelText), info (&apo::kParams[paramIndex]), accentRef (&accentColour)
    {
        init();
    }
    // (Track mode's dials come from their own table)
    ApMini (const juce::String& labelText, const apo::ParamInfo& paramInfo, const juce::Colour& accentColour)
        : label (labelText), info (&paramInfo), accentRef (&accentColour)
    {
        init();
    }
    void init()
    {
        setSliderStyle (juce::Slider::LinearHorizontal);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    }

    float labelPt = 8.0f, valuePt = 9.0f, topH = 15.0f;   // text sizes and the height of the text row
    void setText (float label_, float value_) { labelPt = label_; valuePt = value_; topH = label_ > 8.6f ? 17.0f : 15.0f; }
    std::function<juce::String (double)> format;   // overrides the default "value unit" text
    float offAt = -1.0e9f;                           // the value that reads "off"

    juce::String valueText() const
    {
        const double v = getValue();
        if (format) return format (v);
        const auto& p = *info;
        if (std::abs ((float) v - offAt) < 1.0e-4f) return "off";
        juce::String unit (p.unit);
        if (unit == "Hz" && v >= 1000.0) return juce::String (v / 1000.0, 1) + " kHz";
        return juce::String (v, p.decimals) + (unit.isEmpty() ? juce::String() : (unit == ":1" ? unit : " " + unit));
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        const auto mo = sk::motion::animate (*this, (float) valueToProportionOfLength (getValue()), 0.002f);
        const float pos = mo.v;
        const auto top = b.withHeight (topH).reduced (2.0f, 0.0f);
        const juce::String vt = valueText();
        g.setFont (fab::sans (valuePt, true));
        const float vw = juce::jmin (top.getWidth() * 0.55f, juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), vt) + 2.0f);
        g.setColour (fab::text);
        fab::fitText (g, vt, top.withTrimmedLeft (top.getWidth() - vw), juce::Justification::centredRight, 0.75f);
        g.setColour (fab::dim);
        g.setFont (fab::caps (labelPt));
        fab::fitText (g, label, top.withTrimmedRight (vw + 4.0f), juce::Justification::centredLeft, 0.7f);

        const float y = b.getBottom() - 5.0f, x0 = b.getX() + 5.0f, x1 = b.getRight() - 5.0f;
        // ten detents: the one the thumb crosses flashes and the thumb gives a small bump (SkTactile.h)
        auto& tac = sk::tactile::of (*this);
        tac.detents ((float) valueToProportionOfLength (getValue()), isMouseButtonDown());
        sk::tactile::drawDetents (g, tac, x0, x1, y, fab::dim, fab::text);
        const float lift = tac.bump * 2.2f;
        g.setColour (fab::track);
        g.fillRoundedRectangle (x0, y - 1.5f, x1 - x0, 3.0f, 1.5f);
        const juce::Colour acc = *accentRef;
        const float xv = x0 + pos * (x1 - x0);
        sk::motion::drawHalo (g, { xv, y }, 5.0f, acc, mo.hot, mo.flash);
        g.setColour (isMouseOverOrDragging() ? acc.brighter (0.25f) : acc);
        g.fillRoundedRectangle (x0, y - 1.5f, xv - x0, 3.0f, 1.5f);
        if (grimoire::on())
        {
            juce::Path d;   // diamond thumb (design system: Slider)
            d.addQuadrilateral (xv, y - lift - 5.0f, xv + 5.0f, y - lift, xv, y - lift + 5.0f, xv - 5.0f, y - lift);
            g.fillPath (d);
        }
        else g.fillEllipse (xv - 4.5f, y - 4.5f - lift, 9.0f, 9.0f);
    }

private:
    juce::String label;
    const apo::ParamInfo* info;
    const juce::Colour* accentRef;
};

// N-way segmented switch bound to a choice parameter.
class ApSeg : public juce::Component, public juce::SettableTooltipClient
{
public:
    ApSeg (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, juce::StringArray labels, const juce::String& captionText = {})
        : names (std::move (labels)), caption (captionText),
          attach (*apvts.getParameter (paramId), [this] (float v) { index = juce::jlimit (0, names.size() - 1, (int) std::round (v)); repaint(); })
    {
        attach.sendInitialUpdate();
    }
    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat().reduced (0.5f);
        if (caption.isNotEmpty())
        {
            g.setColour (fab::dim);
            g.setFont (fab::caps (juce::jmin (pt, 8.5f)));
            fab::fitText (g, caption, b.removeFromLeft (captionW), juce::Justification::centredLeft, 0.7f);
        }
        const juce::Colour acc = apui::accent();
        const float r = grimoire::on() ? 2.0f : b.getHeight() * 0.5f, seg = b.getWidth() / (float) names.size();
        g.setColour (fab::pillOff);
        g.fillRoundedRectangle (b, r);
        g.setColour (fab::border);
        g.drawRoundedRectangle (b, r, 1.0f);
        slide.to ((float) index);   // choice slide (SkAnim.h)
        const juce::Rectangle<float> sel (b.getX() + seg * juce::jlimit (0.0f, (float) names.size() - 1.0f, slide.get()), b.getY(), seg, b.getHeight());
        g.setColour (acc.withAlpha (0.30f));
        g.fillRoundedRectangle (sel.reduced (1.5f), juce::jmax (1.0f, r - 1.5f));
        g.setColour (acc);
        g.drawRoundedRectangle (sel.reduced (1.5f), juce::jmax (1.0f, r - 1.5f), 1.0f);
        g.setFont (fab::caps (pt));
        for (int i = 0; i < names.size(); ++i)
        {
            g.setColour ((i == index ? fab::text : fab::dim).withMultipliedAlpha ((dimMask >> i) & 1 ? grimoire::dimmed (0.42f) : 1.0f));
            fab::fitText (g, names[i], juce::Rectangle<float> (b.getX() + seg * (float) i, b.getY(), seg, b.getHeight()).reduced (3.0f, 0.0f), juce::Justification::centred, 0.7f);
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const float x0 = caption.isNotEmpty() ? captionW : 0.0f;
        if (e.position.x < x0) return;
        const int i = juce::jlimit (0, names.size() - 1, (int) ((e.position.x - x0) / ((float) getWidth() - x0) * (float) names.size()));
        if (i != index) { attach.setValueAsCompleteGesture ((float) i); index = i; repaint(); }
    }
    float captionW = 70.0f, pt = 8.0f;
    int dimMask = 0;   // segments the layout has no use for (bit i): dimmed, never hidden
private:
    juce::StringArray names;
    juce::String caption;
    int index = 0;
    sk::anim::Spring slide { *this, 1.3f };
    juce::ParameterAttachment attach;
};

// A button showing the current choice of a choice parameter; a click opens the list.
class ApChoice : public juce::Component, public juce::SettableTooltipClient
{
public:
    ApChoice (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, juce::StringArray items)
        : names (std::move (items)),
          attach (*apvts.getParameter (paramId), [this] (float v) { index = juce::jlimit (0, names.size() - 1, (int) std::round (v)); repaint(); })
    {
        attach.sendInitialUpdate();
    }
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (0.5f);
        const bool over = isMouseOver();
        g.setColour (over ? fab::pillOff.brighter (0.08f) : fab::pillOff);
        g.fillRoundedRectangle (b, grimoire::on() ? 2.0f : 5.0f);
        g.setColour (over ? apui::accent() : fab::border);
        g.drawRoundedRectangle (b, grimoire::on() ? 2.0f : 5.0f, 1.0f);
        juce::Path tri;   // the menu mark
        const float cx = b.getRight() - 12.0f, cy = b.getCentreY();
        tri.addTriangle (cx - 4.0f, cy - 2.5f, cx + 4.0f, cy - 2.5f, cx, cy + 3.0f);
        g.setColour (apui::accent());
        g.fillPath (tri);
        g.setColour (fab::text);
        g.setFont (fab::sans (pt, true));
        fab::fitText (g, names[index], b.reduced (8.0f, 0.0f).withTrimmedRight (16.0f), juce::Justification::centredLeft, 0.7f);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override
    {
        juce::PopupMenu m;
        for (int i = 0; i < names.size(); ++i) m.addItem (i + 1, names[i], true, i == index);
        m.setLookAndFeel (&fab::lnf());   // the menu takes the window's look (a menu has none of its own)
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                         [safe = juce::Component::SafePointer<ApChoice> (this)] (int r)
                         {
                             if (safe == nullptr || r <= 0) return;
                             safe->attach.setValueAsCompleteGesture ((float) (r - 1));
                             safe->index = r - 1;
                             safe->repaint();
                             if (safe->onPick) safe->onPick (r - 1);
                         });
    }
    float pt = 10.0f;
    std::function<void (int)> onPick;   // after the user picks an item from the list
private:
    juce::StringArray names;
    int index = 0;
    juce::ParameterAttachment attach;
};

// Invisible area that only carries a hover tooltip.
struct ApTip : public juce::Component, public juce::SettableTooltipClient
{
    ApTip() { setInterceptsMouseClicks (true, false); }
};

// The response of one group's four tone bands (low shelf, two bells, high shelf), drawn from the parameters.
void apDrawEqCurve (juce::Graphics& g, juce::Rectangle<float> r, const ApothecaryAudioProcessor& proc, int group, float rangeDb, bool grid);

// One of the six section tabs: a dot (lit while the section changes the sound), its name and one line on what it does now.
class ApTab : public juce::Button
{
public:
    explicit ApTab (const juce::String& t) : juce::Button (t) {}
    static constexpr int kH = 50, kOpenH = 60;   // the open tab reaches over the edge of the page below it
    bool open = false;
    void setState (const juce::String& text, int newLevel)   // 0 at rest, 1 working, 2 a problem
    {
        if (text != state || newLevel != level) { state = text; level = newLevel; repaint(); }
    }
    const juce::String& getState() const { return state; }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto b = getLocalBounds().toFloat().reduced (0.5f);
        const float w = b.getWidth();
        const juce::Colour lit = level >= 2 ? apui::badColour() : apui::accent();
        if (open)
        {
            juce::Path p;   // open at the foot: it runs into the page
            const float bot = (float) getHeight(), r = 6.0f;
            p.startNewSubPath (b.getX(), bot);
            p.lineTo (b.getX(), b.getY() + r);
            p.quadraticTo (b.getX(), b.getY(), b.getX() + r, b.getY());
            p.lineTo (b.getRight() - r, b.getY());
            p.quadraticTo (b.getRight(), b.getY(), b.getRight(), b.getY() + r);
            p.lineTo (b.getRight(), bot);
            g.setColour (fab::strip); g.fillPath (p);
            g.setColour (apui::accent()); g.strokePath (p, juce::PathStrokeType (1.2f));
        }
        else
        {
            g.setColour (over ? fab::strip : fab::bg.withAlpha (0.7f)); g.fillRoundedRectangle (b, 6.0f);
            g.setColour (over ? apui::accent() : fab::border); g.drawRoundedRectangle (b, 6.0f, 1.0f);
        }
        const juce::Rectangle<float> dot (10.5f, 12.5f, 7.0f, 7.0f);
        if (level > 0) { g.setColour (lit); g.fillEllipse (dot); }
        else           { g.setColour (fab::dim); g.drawEllipse (dot, 1.0f); }
        g.setColour (open || over ? fab::text : fab::dim);
        g.setFont (fab::caps (11.5f));
        fab::fitText (g, getButtonText(), { 25.0f, 4.0f, w - 32.0f, 24.0f }, juce::Justification::centredLeft, 0.7f);
        g.setColour (level >= 2 ? lit : (level == 1 ? fab::text : fab::dim));
        g.setFont (fab::sans (9.0f));
        fab::fitText (g, state, { 12.0f, 27.0f, w - 20.0f, 18.0f }, juce::Justification::centredLeft, 0.75f);
    }
private:
    juce::String state;
    int level = 0;
};

// One speaker group in the TONE section: its name, trim (when moved), level, and whether it is the one being shaped.
class ApGroupKey : public juce::Button
{
public:
    ApGroupKey() : juce::Button ("group") {}
    juce::String label, trim;
    float levelDb = -120.0f;
    bool picked = false;
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto b = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (picked ? apui::accent().withAlpha (0.16f) : fab::bg.withAlpha (0.5f)); g.fillRoundedRectangle (b, 5.0f);
        g.setColour (picked || over ? apui::accent() : fab::border); g.drawRoundedRectangle (b, 5.0f, 1.0f);
        const float w = b.getWidth(), th = b.getHeight() - 12.0f;
        g.setColour (picked ? fab::text : fab::dim); g.setFont (fab::caps (10.5f));
        fab::fitText (g, label, { 10.0f, 2.0f, 60.0f, th }, juce::Justification::centredLeft, 0.7f);
        g.setColour (fab::text); g.setFont (fab::sans (8.0f));
        fab::fitText (g, trim, { 74.0f, 2.0f, 44.0f, th }, juce::Justification::centredLeft, 0.7f);
        g.setColour (fab::dim); g.setFont (fab::sans (8.5f));
        fab::fitText (g, levelDb <= -119.0f ? juce::String ("-inf dB") : juce::String ((int) std::round (levelDb)) + " dB", { w - 54.0f, 2.0f, 44.0f, th }, juce::Justification::centredRight, 0.7f);
        const juce::Rectangle<float> bar (10.0f, b.getBottom() - 9.0f, w - 20.0f, 4.0f);
        g.setColour (fab::track); g.fillRoundedRectangle (bar, 2.0f);
        const float f = juce::jlimit (0.0f, 1.0f, (levelDb + 60.0f) / 60.0f);
        g.setColour (fab::dim); if (f > 0.0f) g.fillRoundedRectangle (bar.withWidth (juce::jmax (2.0f, bar.getWidth() * f)), 2.0f);
    }
};

//==============================================================================
class ApothecaryAudioProcessorEditor : public juce::Component,
                                       private juce::Timer,
                                       private grimoire::Listener
{
public:
    static constexpr int designW = 1000, designH = 770;

    explicit ApothecaryAudioProcessorEditor (ApothecaryAudioProcessor&);
    ~ApothecaryAudioProcessorEditor() override;
    bool keyPressed (const juce::KeyPress& k) override { return undo.key (k); }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    brand::Hook brandHook { *this };   // a click on the credit line opens the website (Brand.h)
    sk::motion::Ambient ambient { [] { return apui::accent(); } };
    void timerCallback() override;
    void styleChanged() override;

    // ---- sections ----
    enum Tab : int { tCharacter = 0, tTone, tGlue, tSpace, tLoudness, tMeters, kNumTabs };
    static int tabOf (int param);              // the section a parameter lives in (-1: always visible)
    void openTab (int t, int group = -1);      // and, in TONE, the speaker group; saved with the session (the processor's viewTab, viewGroup)
    void readView();                           // takes the open section from the processor (a session loaded while the window is open)
    void updateVisibility();                   // the one place that shows and hides controls
    void showLastFix();                        // SHOW ME: opens the section of the last fix and outlines what it set
    juce::String lastFixText() const;
    std::vector<std::pair<int, int>> fixPages() const;   // the sections (and speaker groups) the last fix touched and that still hold it
    bool fixWasPending = false;
    size_t showStep = 0;                       // SHOW ME goes through them, one press each
    juce::String groupName (int g) const;
    void updateTabs();

    // where the doctor's rows and its card for the last fix go
    struct DoctorPlan { int n = 0; bool big = true, card = false; float rowH = 54.0f, pitch = 60.0f, cardY = 0.0f; };
    DoctorPlan doctorPlan() const;
    juce::Rectangle<float> rowArea (const DoctorPlan&, int i) const;
    void placeDoctor();

    ApMini& mini (int p, const juce::String& label, const juce::Colour& acc, int tab, int group = -1, float labelPt = 9.5f, float valuePt = 10.5f);
    void onPage (juce::Component& c, int tab, int group = -1) { pageItems.push_back ({ &c, tab, group }); }
    bool presetEdited() const;
    float peakLimitDb() const;                 // the ceiling in force (0 dBTP with none)

    void paintDoctor (juce::Graphics&);
    void paintBalance (juce::Graphics&);
    void paintCharacter (juce::Graphics&);
    void paintTone (juce::Graphics&);
    void paintGlue (juce::Graphics&);
    void paintSpace (juce::Graphics&);
    void paintLoudness (juce::Graphics&);
    void paintMeters (juce::Graphics&);
    void paintOverChildren (juce::Graphics&) override;

    ApothecaryAudioProcessor& proc;
    apo::Layout layout;
    int shownChannels = -1, tab = 0, toneGroup = 0;
    struct PageItem { juce::Component* c; int tab, group; };
    std::vector<PageItem> pageItems;
    juce::Component* byParam[apo::kNumParams] = {};
    double flashUntil = 0.0;

    FabKnob kWeight, kAir, kDepth, kPunch;
    FabSwitch sBypass, sAuto, sSpecOn, sHold, sBusLimit, sLfeLimit;
    ApSeg riderSeg, flipSeg;
    ApChoice specMenu;
    ApChoice contextMenu;
    ApTip rowTip[6];
    ApButton fixButton[6] { ApButton ("FIX"), ApButton ("FIX"), ApButton ("FIX"), ApButton ("FIX"), ApButton ("FIX"), ApButton ("FIX") };
    ApButton showButton { "SHOW ME" }, resetButton { "RESET METERS" };
    ApTab tabs[kNumTabs] { ApTab ("CHARACTER"), ApTab ("TONE"), ApTab ("GLUE"), ApTab ("SPACE"), ApTab ("LOUDNESS"), ApTab ("METERS") };
    ApGroupKey groupKey[apo::kNumGroups];

    std::vector<std::unique_ptr<ApMini>> minis;
    ApMini* mTarget = nullptr; ApMini* mCeiling = nullptr; ApMini* mMaxLra = nullptr; ApMini* mSpecLfe = nullptr; ApMini* mRange = nullptr;
    ApMini* mGlue[7] = {};
    ApMini* mGroup[apo::kNumGroups][apo::kGF] = {};   // every speaker group's thirteen controls (TONE; sens and depth in GLUE)
    ApMini* mRumble = nullptr; ApMini* mTilt = nullptr;
    ApMini* mOutput = nullptr; ApMini* mBusCeil = nullptr; ApMini* mFrontW = nullptr; ApMini* mSurW = nullptr; ApMini* mSurBal = nullptr;
    ApMini* mDlg = nullptr; ApMini* mDlgDepth = nullptr;
    ApMini* mLfeLp = nullptr; ApMini* mLfeCeil = nullptr; ApMini* mRedirect = nullptr; ApMini* mMonoBass = nullptr;

    ApTip tipVerdict, tipBalance, tipFoot, tipLoud, tipPeaks, tipImage, tipSurround, tipChannels, tipReport, tipMacroRead;

    sk::extra::ArrowButton undoButton { false, [] { return apui::accent(); }, [] { return fab::pillOff; } };
    sk::extra::ArrowButton redoButton { true,  [] { return apui::accent(); }, [] { return fab::pillOff; } };
    juce::TextButton licenseButton { "ENTER KEY" };   // shown only while unlicensed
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

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ApothecaryAudioProcessorEditor)
};
