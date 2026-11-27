#pragma once

#include "VesselProcessor.h"
#include "SkUI.h"
#include "SkHelp.h"
#include "VesselConsole.h"
#include <array>
#include <vector>

//==============================================================================
// The plate of the wide Hand (860 x 212), on an old card with a worn gold border. Left: the Liquid list. Middle: the
// vessel, a tank of liquid across the spectrum (low left, high right) with its walls, and under it the EQ it makes
// (bars: how far each band sits above or below what it is compared with; line: the gain applied). Drag in the water
// to pour; shift scoops; alt or right-drag stirs; double-click levels it. Right: the Heat style, HEAR CHANGE, LEVEL IT
// and the gear. Under the plate four cards: TONE, ZONES, DYNAMICS, FINISH.
class VesselMap : public sk::ui::MapBase
{
public:
    explicit VesselMap (VesselProcessor& p);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
    void mouseDoubleClick (const juce::MouseEvent&) override { typed.postEvent (vsl::evFlatten); }

    const vsl::Dsp::View& currentView() const { return view; }
    bool hasView() const { return haveView; }

private:
    void tick() override;
    juce::Rectangle<float> tank() const { return { 188.0f, 30.0f, 480.0f, 88.0f }; }
    juce::Rectangle<float> strip() const { return { 188.0f, 128.0f, 480.0f, 38.0f }; }
    float xToUnit (float x) const { return juce::jlimit (0.0f, 1.0f, (x - tank().getX()) / tank().getWidth()); }

    VesselProcessor& typed;
    vsl::Dsp::View view {};
    bool haveView = false, dragging = false;
    int tool = 0;                              // 0 pour, 1 scoop, 2 stir
    juce::Point<float> pos {}, lastPos {};
    float dragX = 0.0f, levelSm = 0.0f, t = 0.0f;
    juce::Image card;
};

//==============================================================================
class VesselEditor : public sk::ui::Editor
{
public:
    explicit VesselEditor (VesselProcessor& p);

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void openExtras();

    VesselProcessor& typed;
    VesselMap map;
    juce::Component* gearButton = nullptr;
    sk::ui::TextButton* hearButton = nullptr;
};

//==============================================================================
// The vessel on a console screen (the water, the walls, the EQ strip): drag in the water to pour; shift scoops; alt or right-drag stirs; double-click levels it.
class VesselTank : public vcon::Screen, public juce::SettableTooltipClient
{
public:
    explicit VesselTank (VesselProcessor& p);
    void tick();
    const vsl::Dsp::View& view() const { return v; }
    bool haveView() const { return have; }
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
    void mouseDoubleClick (const juce::MouseEvent&) override { typed.postEvent (vsl::evFlatten); }
private:
    void drawTank (juce::Graphics& g, juce::Rectangle<float> scr);
    juce::Rectangle<float> tank() const { return { 12.0f, 30.0f, (float) getWidth() - 24.0f, 100.0f }; }
    VesselProcessor& typed;
    vsl::Dsp::View v {};
    bool have = false, dragging = false;
    int tool = 0;
    juce::Point<float> pos {}, lastPos {};
    float dragX = 0.0f, levelSm = 0.0f, t = 0.0f;
};

//==============================================================================
// The console window: same controls as the classic window, laid out like Temper 2.5.
class VesselConsole : public juce::Component, private juce::Timer
{
public:
    VesselConsole (VesselProcessor& p, std::function<void()> onSwitch);
    ~VesselConsole() override { stopTimer(); setLookAndFeel (nullptr); }
    float minScale() const { return 0.7f; }
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override { if (e.eventComponent == &presetScreen) presetMenu(); }
    static constexpr int kW = 900, kH = 624;

private:
    void timerCallback() override;
    void flip (const char* id);
    void presetMenu();
    void openExtras();
    template <class C> C* own (std::unique_ptr<C> c, juce::Rectangle<int> b) { auto* r = c.get(); c->setBounds (b); addAndMakeVisible (*c); owned.push_back (std::move (c)); return r; }

    VesselProcessor& typed;
    sk::ui::LookAndFeel lnf;
    sk::help::TooltipWindow tooltips { this, 650 };
    sk::help::Button helpButton;
    vcon::Screen brand, presetScreen, statusScreen, monitorScreen;
    vcon::Key prevKey, nextKey, bypassKey, licenceKey, layoutKey, hearKey, levelKey, moreKey;
    std::unique_ptr<VesselTank> tankScreen;
    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<vcon::Dial*> dials;
    std::vector<vcon::Segment*> segments;
};
