#pragma once

#include "HarbingerProcessor.h"
#include "SkUI.h"
#include "SkRender.h"
#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <vector>

//==============================================================================
// The ten layers as the editor shows them: one lane each on the timeline, one
// key entry and one path on the speaker map. Build lanes first, then the hit.
namespace hrbui
{
    struct Lane
    {
        const char* name;
        int layer;          // hrb::Layer (the engine's level meters)
        int route;          // hrb::RouteId, or -1 (Sub swell, Boom: front L / R and the LFE only)
        int widthParam;     // Sub swell / Boom: their Width parameter, else -1
        int section;        // 0 build, 1 hit, 2 tail
    };

    constexpr int kLanes = 10;
    inline const Lane kLane[kLanes] =
    {
        { "Noise sweep",   hrb::LNoise,  hrb::rtNoise,  -1, 0 },
        { "Shepard rise",  hrb::LShep,   hrb::rtShep,   -1, 0 },
        { "Pulse",         hrb::LPulse,  hrb::rtPulse,  -1, 0 },
        { "Reverse swell", hrb::LRev,    hrb::rtRev,    -1, 0 },
        { "Sub swell",     hrb::LSub,    -1, hrb::pSubWidth, 0 },
        { "Scrape",        hrb::LScrape, hrb::rtScrape, -1, 0 },
        { "Boom",          hrb::LBoom,   -1, hrb::pBoomWidth, 1 },
        { "Crack",         hrb::LCrack,  hrb::rtCrack,  -1, 1 },
        { "Body",          hrb::LBody,   hrb::rtBody,   -1, 1 },
        { "Tail",          hrb::LTail,   hrb::rtTail,   -1, 2 },
    };

    // the selected layer, shared by the timeline, the map and the route controls
    struct Selection : public juce::ChangeBroadcaster
    {
        int lane = 0;
        int synth = -1;      // 0..kSynths-1 when a Synth layer is chosen in the layer list (the lane stays as it was), else -1
        void set (int l) { l = juce::jlimit (0, kLanes - 1, l); if (l != lane || synth >= 0) { lane = l; synth = -1; sendChangeMessage(); } }
        void setSynth (int k) { k = juce::jlimit (0, hrb::kSynths - 1, k); if (k != synth) { synth = k; sendChangeMessage(); } }
    };

    // the 7 speakers of the room the map draws (whatever the output layout, the map folds onto these)
    constexpr int kRoom = 7;
    inline const char* const kRoomNames[kRoom] = { "L", "C", "R", "Ls", "Rs", "Lb", "Rb" };
    inline const float kRoomDeg[kRoom] = { -30.0f, 0.0f, 30.0f, -90.0f, 90.0f, -150.0f, 150.0f };

    juce::Colour laneColour (int lane);
}

//==============================================================================
// Renders the whole sound to a multichannel file in the background whenever the
// settings (routes included), the seed, the sound or the track's layout change,
// and keeps the newest few for the chip to drag out (renders you never dragged
// are deleted when the window closes).
class HarbingerRenders
{
public:
    explicit HarbingerRenders (HarbingerProcessor& p) : proc (p) {}
    ~HarbingerRenders();

    // From the editor's timer. autoMode: the track's OutMode (0 stereo, 1 binaural, 2 5.1, 3 7.1).
    void poll (bool soundChanged, int autoMode, double bpm);
    std::vector<juce::File> files() const { const juce::ScopedLock sl (session->lock); return session->latest; }
    void keep (const std::vector<juce::File>& f) { const juce::ScopedLock sl (session->lock); for (auto& x : f) session->kept.addIfNotAlreadyThere (x.getFullPathName()); }
    bool busy() const { return renderer.busy() || dirty; }
    int channels() const { const juce::ScopedLock sl (session->lock); return session->channels; }

private:
    struct Session { juce::CriticalSection lock; juce::StringArray written, kept; std::vector<juce::File> latest; int channels = 0; };
    juce::uint64 hash (int autoMode, double bpm) const;
    void request (int autoMode, double bpm);

    HarbingerProcessor& proc;
    sk::render::Renderer renderer;
    std::shared_ptr<Session> session = std::make_shared<Session>();
    bool dirty = true;
    int quiet = 0, renderCount = 0;
    juce::uint64 lastHash = 0;
};

//==============================================================================
// Your own sound, layered into the hit: load a file, forget it, know when it changed.
class HarbingerSound
{
public:
    explicit HarbingerSound (HarbingerProcessor& p) : proc (p) { refresh(); }

    void refresh();
    bool poll (int engineMemVersion);                  // true when the sound changed (a capture, a load, a session restore)
    void captured();
    bool load (const juce::File& f, juce::String& error);
    void forget();
    void browse (std::function<void (const juce::String&)> done);

    bool hasSound() const { return has; }
    juce::String soundName() const;

private:
    HarbingerProcessor& proc;
    bool has = false;
    int lastEngine = -1;
    std::unique_ptr<juce::FileChooser> chooser;
};

//==============================================================================
// The speaker map: a circular 7.1 room (L C R Ls Rs Lb Rb, and the LFE), you in
// the middle. Every layer's route is drawn from the same maths the engine uses,
// with a dot per layer that moves with what the engine is playing. Select a layer
// (click its path, its key entry or its timeline lane) and drag its START and END
// handles: angle round you, and distance (out at the speakers, or towards you).
class HarbingerMap : public sk::ui::MapBase
{
public:
    HarbingerMap (HarbingerProcessor& p, hrbui::Selection& s);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

    const hrb::Dsp::View& current() const { return view; }
    bool hasView() const { return haveView; }
    float hitFlash() const { return flash; }
    void setLarge (bool b) { if (b != large) { large = b; repaint(); } }

    // "L C R Ls": the speakers a layer uses (live once it has played, else from its route)
    juce::String speakersOf (int lane) const { return spk[(size_t) lane]; }
    // the route a lane draws: the edited one, or for Auto the closest custom match to the composed behaviour
    int motionOf (int route) const;

    std::function<void (int)> onReset;       // lane: reset its route

private:
    void tick() override;
    juce::Point<float> centre() const;
    float radius() const;
    juce::Point<float> at (double az, double dist) const;
    juce::Path pathOf (int lane, double offset) const;
    void routeEnds (int route, juce::Point<float>& s, juce::Point<float>& e) const;
    int laneAtKey (juce::Point<float> p) const;
    int laneNearPath (juce::Point<float> p) const;
    int handleAt (juce::Point<float> p) const;          // 0 none, 1 start, 2 end (of the selected lane)
    void estimateSpeakers (int lane, bool (&used)[hrbui::kRoom]) const;
    void drawRoom (juce::Graphics& g);
    void drawKey (juce::Graphics& g);
    void drawReadout (juce::Graphics& g);
    void gestureBegin (std::initializer_list<int> ids);
    void gestureEnd();

    HarbingerProcessor& typed;
    hrbui::Selection& sel;
    hrb::Dsp::View view {};
    bool haveView = false, large = false;
    std::array<float, hrb::kNumParams> pv {};
    hrb::Routes routes;
    float flash = 0.0f, lastPlay = 0.0f;
    // levels folded onto the 7 room speakers, per lane (smoothed), and which each has used lately
    float lvl[hrbui::kLanes][hrbui::kRoom] = {};
    float held[hrbui::kLanes][hrbui::kRoom] = {};
    float lfeLvl = 0.0f;
    juce::Point<float> dot[hrbui::kLanes];
    float dotLvl[hrbui::kLanes] = {};
    std::array<juce::String, hrbui::kLanes> spk;

    int dragHandle = 0, hover = 0;
    std::vector<int> gestureIds;
};

//==============================================================================
// One lane per layer across Build / Gap / Hit / Tail, with the hit marker and a
// moving playhead. Click a lane to select its layer. The timeline is schematic:
// the build, the gap and the tail each get a fixed share of the width.
class HarbingerTimeline : public juce::Component, public juce::SettableTooltipClient, private juce::Timer, private juce::ChangeListener
{
public:
    // highlight: the section this page is about (0 build, 1 hit, 2 tail, -1 none)
    HarbingerTimeline (HarbingerProcessor& p, HarbingerMap& m, std::shared_ptr<hrbui::Selection> s, int highlight);
    ~HarbingerTimeline() override;

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    std::function<void (int)> onReset;

private:
    void timerCallback() override { if (isShowing()) repaint(); }
    void changeListenerCallback (juce::ChangeBroadcaster*) override { repaint(); }
    int laneAt (juce::Point<int> p) const;

    HarbingerProcessor& typed;
    HarbingerMap& map;
    std::shared_ptr<hrbui::Selection> keep;     // (the editor's members go before its pages do)
    hrbui::Selection& sel;
    int section;
};

//==============================================================================
// AUDITION, ARM INPUT, NEW SEED, and the chip to drag the rendered file out.
class HarbingerActionBar : public juce::Component
{
public:
    HarbingerActionBar (std::function<void()> onAudition, std::function<void()> onArm, std::function<void()> onSeed,
                        std::function<juce::File()> file, std::function<bool()> busy, std::function<void (const juce::File&)> dragged);
    void resized() override;
    void update (const hrb::Dsp::View& v);

private:
    sk::ui::TextButton audition { "AUDITION" }, arm { "ARM INPUT" }, seed { "NEW SEED" };
    sk::render::DragChip chip;
};

// LOAD FILE / FORGET SOUND side by side
class HarbingerSoundButtons : public juce::Component
{
public:
    HarbingerSoundButtons (std::function<void()> onLoad, std::function<void()> onForget);
    void resized() override;
private:
    sk::ui::TextButton load { "LOAD FILE" }, forget { "FORGET SOUND" };
};

//==============================================================================
// The selected layer's route: Motion, the START / END angle and distance, Width,
// and RESET ROUTE / RESET ALL. Sub swell and Boom only have a front Width.
class HarbingerRoutePanel : public juce::Component, private juce::ChangeListener
{
public:
    HarbingerRoutePanel (HarbingerProcessor& p, HarbingerMap& m, std::shared_ptr<hrbui::Selection> s);
    ~HarbingerRoutePanel() override;

    void resized() override;
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void update();                                  // from the editor's timer: dim what the chosen Motion does not use
    void mouseExit (const juce::MouseEvent&) override { setHover (-1); }

    static void setMotion (HarbingerProcessor& p, int route, int motion);
    static void resetLane (HarbingerProcessor& p, int lane);
    static void resetAll (HarbingerProcessor& p);

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }
    void refresh();
    juce::Rectangle<int> chip (int i) const;
    int chipAt (juce::Point<int> p) const;
    void setHover (int i) { if (i != hover) { hover = i; repaint(); } }

    HarbingerProcessor& typed;
    HarbingerMap& map;
    std::shared_ptr<hrbui::Selection> keep;
    hrbui::Selection& sel;
    int hover = -1;
    std::vector<std::unique_ptr<sk::ui::Row>> rows[hrb::kRoutes];     // start angle, end angle, start dist, end dist, width
    std::unique_ptr<sk::ui::Row> frontRows[2];                         // Sub swell, Boom
    sk::ui::TextButton resetRoute { "RESET ROUTE" }, resetEvery { "RESET ALL" };
};

//==============================================================================
// The Synth layers: four layers of your own sound design in the render. Pick A to D, then choose the source
// (noise, saw, square or your own sound), when it plays (rises to the hit, or decays after it), the filter
// that sweeps over it, the pitch it glides through, where it sits round you, and how loud.
class HarbingerSynthPanel : public juce::Component
{
public:
    explicit HarbingerSynthPanel (HarbingerProcessor& p);
    void resized() override;
    void paint (juce::Graphics& g) override;
    void update();                       // dim what the chosen source does not use
    void select (int layer);
    void hideChips();                    // the layer list picks the layer instead
private:
    juce::ComboBox& combo (int i) { return *combos[(size_t) i]; }

    HarbingerProcessor& proc;
    int layer = 0;
    bool chipsOff = false;
    juce::TextButton chips[hrb::kSynths];
    std::unique_ptr<juce::ComboBox> combos[3];
    std::unique_ptr<juce::ComboBoxParameterAttachment> comboAtt[3];
    std::vector<std::unique_ptr<sk::ui::Row>> rows;
    std::vector<int> rowField;
};

//==============================================================================
// The layer list: every layer of the render as a chip (the ten lanes, then the four Synth layers).
// Click one to inspect it: its route (lanes) or its sound design (Synth layers) shows under the list.
class HarbingerLayerList : public juce::Component, private juce::ChangeListener
{
public:
    explicit HarbingerLayerList (std::shared_ptr<hrbui::Selection> s);
    ~HarbingerLayerList() override;
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
    static constexpr int kRows = (hrbui::kLanes + hrb::kSynths + 1) / 2, kRowH = 22;
private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { repaint(); }
    juce::Rectangle<int> chip (int i) const;
    int chipAt (juce::Point<int> p) const;
    void setHover (int i) { if (i != hover) { hover = i; repaint(); } }
    std::shared_ptr<hrbui::Selection> keep;
    hrbui::Selection& sel;
    int hover = -1;
};

// The inspector under the list: the route panel for a lane, the sound-design panel for a Synth layer.
class HarbingerInspector : public juce::Component, private juce::ChangeListener
{
public:
    HarbingerInspector (std::shared_ptr<hrbui::Selection> s, std::unique_ptr<HarbingerRoutePanel> r, std::unique_ptr<HarbingerSynthPanel> y);
    ~HarbingerInspector() override;
    void resized() override;
    void update();
    HarbingerRoutePanel& routePanel() { return *route; }
private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { apply(); }
    void apply();
    std::shared_ptr<hrbui::Selection> keep;
    hrbui::Selection& sel;
    std::unique_ptr<HarbingerRoutePanel> route;
    std::unique_ptr<HarbingerSynthPanel> synth;
};

//==============================================================================
// Length in bars: sits over the Length knob while Length unit is Bars.
class HarbingerBarsKnob : public sk::ui::Knob
{
public:
    HarbingerBarsKnob (HarbingerProcessor& p) : Knob (p, hrb::pBars, "Length (bars)") {}
    void paint (juce::Graphics& g) override { g.fillAll (skc::panel); Knob::paint (g); }
};

//==============================================================================
class HarbingerEditor : public sk::ui::Editor, public juce::FileDragAndDropTarget, private juce::ChangeListener
{
public:
    explicit HarbingerEditor (HarbingerProcessor& p);
    ~HarbingerEditor() override { selection->removeChangeListener (this); }

    // a sound dropped anywhere on the window is layered into the hit
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    void tick() override;
    // clicking a layer (in a timeline on any page) takes you to that layer's settings: its route on the SPACE page
    void changeListenerCallback (juce::ChangeBroadcaster*) override { if (inspector != nullptr && ! inspector->isShowing()) selectTab (3); }
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;

    HarbingerProcessor& typed;
    std::shared_ptr<hrbui::Selection> selection = std::make_shared<hrbui::Selection>();
    HarbingerMap map;
    HarbingerSound sound;
    HarbingerRenders set;
    std::vector<HarbingerActionBar*> bars;
    HarbingerInspector* inspector = nullptr;
    HarbingerRoutePanel* routePanel = nullptr;
    sk::ui::Knob* lengthKnob = nullptr;
    std::unique_ptr<HarbingerBarsKnob> barsKnob;
    sk::ui::Row* barsRow = nullptr;
    int lastCaptures = -1;
    juce::String msg;
    int msgTicks = 0;
};
