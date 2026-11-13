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
// chip in the hand and one path on the speaker map. Build lanes first, then the hit.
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

    // the fourteen layers of the hand, in the mixer order (hrb::kMixNames)
    inline const char* const kShort[hrb::kMixLayers] = { "noise", "shep", "pulse", "rev", "sub", "scrape", "boom", "crack", "body", "tail", "synA", "synB", "synC", "synD" };

    // the selected layer, shared by the timeline, the map, the hand and the big card
    struct Selection : public juce::ChangeBroadcaster
    {
        int lane = 0;
        int synth = -1;      // 0..kSynths-1 when a Synth layer is chosen (the lane stays as it was), else -1
        void set (int l) { l = juce::jlimit (0, kLanes - 1, l); if (l != lane || synth >= 0) { lane = l; synth = -1; sendChangeMessage(); } }
        void setSynth (int k) { k = juce::jlimit (0, hrb::kSynths - 1, k); if (k != synth) { synth = k; sendChangeMessage(); } }
        int index() const { return synth >= 0 ? kLanes + synth : lane; }                      // 0..13, the mixer order
        void setIndex (int i) { if (i < kLanes) set (i); else setSynth (i - kLanes); }
    };

    // the 7 speakers of the room the map draws (whatever the output layout, the map folds onto these)
    constexpr int kRoom = 7;
    inline const char* const kRoomNames[kRoom] = { "L", "C", "R", "Ls", "Rs", "Lb", "Rb" };
    inline const float kRoomDeg[kRoom] = { -30.0f, 0.0f, 30.0f, -90.0f, 90.0f, -150.0f, 150.0f };

    juce::Colour laneColour (int lane);
    juce::Colour layerColour (int layer);        // 0..9 the lanes, 10..13 the Synth layers (the mixer order, hrb::kMixNames)

    // Mute / Solo (shift-click, or CLEAR, clears every solo and mute). Layer = 0..13 as above.
    constexpr int kMixLayers = hrb::kMixLayers;
    bool soloCounts (HarbingerProcessor& p, int layer);
    bool anyMixSet (HarbingerProcessor& p);
    void clearMix (HarbingerProcessor& p);
    void toggleMute (HarbingerProcessor& p, int layer, bool clearAll);
    void toggleSolo (HarbingerProcessor& p, int layer, bool clearAll);

    // routes: pick a Motion (Front-to-back and Back-to-front also set the handles), put a lane or every lane back on its composed route
    void setMotion (HarbingerProcessor& p, int route, int motion);
    void resetLane (HarbingerProcessor& p, int lane);
    void resetAll (HarbingerProcessor& p);
}

//==============================================================================
// Renders the whole sound to a multichannel file in the background whenever the
// settings (routes included), the seed, the sound or the track's layout change,
// and keeps the newest few for the chip to drag out (renders you never dragged
// are deleted when the window closes). STEMS renders one file per layer group on request.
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

    // Stems: Build, Hit, Tail, Synths and (with a sound loaded) Your sound, each a file of the same layout as the main render.
    // They skip the loudness target and the tail trim, and use a 0 dB ceiling, so they add up to the mix.
    void requestStems (int autoMode, double bpm);
    std::vector<juce::File> stems() const { const juce::ScopedLock sl (session->lock); return session->stems; }
    bool stemsBusy() const { return stemRenderer.busy(); }
    bool stemsFresh (int autoMode, double bpm) const;       // the files on hand are for the settings as they are now

private:
    struct Session
    {
        juce::CriticalSection lock;
        juce::StringArray written, kept, stemWritten;
        std::vector<juce::File> latest, stems;
        int channels = 0;
        juce::uint64 stemHash = 0;
    };
    juce::uint64 hash (int autoMode, double bpm) const;
    void request (int autoMode, double bpm);

    HarbingerProcessor& proc;
    sk::render::Renderer renderer, stemRenderer;
    std::shared_ptr<Session> session = std::make_shared<Session>();
    bool dirty = true;
    int quiet = 0, renderCount = 0, stemCount = 0, soundGen = 0;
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
// (click its path, its chip or its timeline lane) and drag its START and END
// handles: angle round you, and distance (out at the speakers, or towards you).
// It is the left half of the plate (400 x 170): the action buttons stand over its left edge, the caption on its right.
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
    int laneNearPath (juce::Point<float> p) const;
    int handleAt (juce::Point<float> p) const;          // 0 none, 1 start, 2 end (of the selected lane)
    void estimateSpeakers (int lane, bool (&used)[hrbui::kRoom]) const;
    void drawRoom (juce::Graphics& g);
    void drawCaption (juce::Graphics& g);
    void gestureBegin (std::initializer_list<int> ids);
    void gestureEnd();

    HarbingerProcessor& typed;
    hrbui::Selection& sel;
    hrb::Dsp::View view {};
    bool haveView = false;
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
// The rise timeline (450 x 170): one thin row per layer (the ten lanes, then the four Synth layers) across Build / Gap / Hit / Tail,
// with a moving playhead and CLEAR. Click a row to choose its layer, double-click to reset its route. The timeline is schematic:
// the build, the gap and the tail each get a fixed share of the width. Mute, Solo and Level stand on the chips and the big card.
class HarbingerTimeline : public juce::Component, public juce::SettableTooltipClient, private juce::Timer, private juce::ChangeListener
{
public:
    HarbingerTimeline (HarbingerProcessor& p, HarbingerMap& m, std::shared_ptr<hrbui::Selection> s);
    ~HarbingerTimeline() override;

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    std::function<void (int)> onReset;

private:
    void timerCallback() override { if (isShowing()) repaint(); }
    void changeListenerCallback (juce::ChangeBroadcaster*) override { repaint(); }
    int rowAt (juce::Point<int> p) const;
    float rowH() const;

    HarbingerProcessor& typed;
    HarbingerMap& map;
    std::shared_ptr<hrbui::Selection> keep;     // (the editor's members go before its pages do)
    hrbui::Selection& sel;
};

//==============================================================================
// The hand: fourteen small cards along the foot of the plate, one per layer. Click one to choose its layer (it lifts and takes a ring);
// M and S mute and solo it; the small bar shows what it is playing.
class HarbingerHand : public juce::Component, public juce::SettableTooltipClient, private juce::Timer, private juce::ChangeListener
{
public:
    HarbingerHand (HarbingerProcessor& p, HarbingerMap& m, std::shared_ptr<hrbui::Selection> s);
    ~HarbingerHand() override;

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    std::function<void (int)> onReset;

private:
    void timerCallback() override { if (isShowing()) repaint(); }
    void changeListenerCallback (juce::ChangeBroadcaster*) override { repaint(); }
    juce::Rectangle<float> chipRect (int i) const;
    int chipAt (juce::Point<float> p) const;

    HarbingerProcessor& typed;
    HarbingerMap& map;
    std::shared_ptr<hrbui::Selection> keep;
    hrbui::Selection& sel;
};

//==============================================================================
// STEMS: click to render one file per layer group (Build, Hit, Tail, Synths, Your sound), then drag them all into the DAW.
class HarbingerStemChip : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void()> render;                              // start the background render
    std::function<std::vector<juce::File>()> files;
    std::function<bool()> busy, fresh;
    std::function<void (const std::vector<juce::File>&)> onDragged;

    HarbingerStemChip();
    void paint (juce::Graphics& g) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;

private:
    bool ready() const { return fresh && fresh() && files && ! files().empty(); }
    bool dragging = false;
};

// AUDITION, ARM INPUT, NEW SEED, the chip to drag the rendered file out, and STEMS: one column over the left edge of the map.
class HarbingerActionBar : public juce::Component
{
public:
    HarbingerActionBar (std::function<void()> onAudition, std::function<void()> onArm, std::function<void()> onSeed,
                        std::function<juce::File()> file, std::function<bool()> busy, std::function<void (const juce::File&)> dragged);
    void resized() override;
    void update (const hrb::Dsp::View& v);
    HarbingerStemChip stems;
    std::function<void()> onClearSound;       // CLEAR SOUND: forget the sound you recorded or loaded
    std::function<bool()> hasSound;           // (the button is dimmed while there is none)

private:
    sk::ui::TextButton audition { "AUDITION" }, arm { "ARM INPUT" }, seed { "NEW SEED" }, clearSound { "CLEAR SOUND" };
    sk::render::DragChip chip;
};

//==============================================================================
// The plate (860 x 212): the speaker map on the left, the rise timeline on the right, the hand of fourteen layer cards along the foot.
class HarbingerPlate : public juce::Component
{
public:
    HarbingerPlate (HarbingerProcessor& p, std::shared_ptr<hrbui::Selection> s);
    void setActions (std::unique_ptr<HarbingerActionBar> a);
    void resized() override;

    HarbingerMap map;
    HarbingerTimeline timeline;
    HarbingerHand hand;
    std::unique_ptr<HarbingerActionBar> actions;
};

//==============================================================================
// A labelled choice on one line: the name, and a drop-down for the options. Follows its parameter, or (custom) calls back so the editor can do more.
class HarbingerPick : public juce::Component, public juce::SettableTooltipClient
{
public:
    HarbingerPick (HarbingerProcessor& p, int param, const juce::String& label, std::vector<juce::String> names = {},
                   std::function<void (int)> onPick = {}, int labelWidth = 60);
    void resized() override;
    void paint (juce::Graphics& g) override;
    void sync();                         // a custom pick follows its parameter (automation, the map's handles)
    void setDimmed (bool d) { setAlpha (d ? 0.4f : 1.0f); }

private:
    HarbingerProcessor& proc;
    int idx;
    juce::String label;
    int labelW;
    juce::ComboBox box;
    std::unique_ptr<juce::ComboBoxParameterAttachment> att;
};

// Length in seconds, or in bars while Length unit is Bars (one slot, two sliders)
class HarbingerLengthCell : public juce::Component
{
public:
    explicit HarbingerLengthCell (HarbingerProcessor& p);
    void resized() override;
    void update();
private:
    HarbingerProcessor& proc;
    sk::ui::Row seconds, bars;
};

// A small square button (M, S, MORE, RESET)
class HarbingerMini : public juce::Button
{
public:
    explicit HarbingerMini (const juce::String& t) : juce::Button (t) {}
    void paintButton (juce::Graphics& g, bool over, bool down) override;
    bool lit = false;
    juce::Colour tint;
};

//==============================================================================
// The big card: the chosen layer only. Its name and colour, Mute / Solo, then two columns: Level and route (or the Synth's source),
// and the layer's sound design (a MORE toggle swaps in the rarely used settings). Swaps its content when the selection changes.
class HarbingerLayerCard : public juce::Component, private juce::ChangeListener
{
public:
    HarbingerLayerCard (HarbingerProcessor& p, HarbingerMap& m, std::shared_ptr<hrbui::Selection> s);
    ~HarbingerLayerCard() override;
    void resized() override;
    void paint (juce::Graphics& g) override;
    void update();                                  // from the editor's timer: dim what the chosen Motion or source does not use, follow the buttons

    static constexpr int kTitleH = 24, kCell = 27, kCaptionH = 13;

private:
    struct Page
    {
        bool built = false;
        std::vector<std::unique_ptr<juce::Component>> owned;
        std::vector<juce::Component*> left, right, more;
        std::vector<sk::ui::Row*> routeRows;        // lane: Start angle, End angle, Start distance, End distance
        std::vector<sk::ui::Row*> synRows;          // Synth: Pitch start, Pitch end, Cutoff start, Cutoff end, Resonance, Time
        HarbingerPick* motion = nullptr;
        sk::ui::Row* copyRow = nullptr;
    };

    void changeListenerCallback (juce::ChangeBroadcaster*) override { apply(); }
    void apply();
    void build (int layer);
    void layoutPage();
    template <class C> C* own (Page& pg, std::unique_ptr<C> c);
    int heightOf (juce::Component* c) const;

    HarbingerProcessor& typed;
    HarbingerMap& map;
    std::shared_ptr<hrbui::Selection> keep;
    hrbui::Selection& sel;
    std::array<Page, hrb::kMixLayers> pages;
    int shown = -1;
    bool showMore = false;
    HarbingerMini mute { "M" }, solo { "S" }, moreBtn { "MORE" }, resetBtn { "RESET" };
};

//==============================================================================
// The gear's callout: listening, rendering and the rarely used settings.
class HarbingerGear : public juce::Button
{
public:
    HarbingerGear() : juce::Button ("Settings") { setTooltip ("Headphones (binaural), LFE send, Lock Randomness, Start with host, Trim tail, your own sound (load or forget it) and reset every route."); }
    void paintButton (juce::Graphics& g, bool over, bool down) override;
};

//==============================================================================
class HarbingerEditor : public sk::ui::Editor, public juce::FileDragAndDropTarget
{
public:
    explicit HarbingerEditor (HarbingerProcessor& p);
    ~HarbingerEditor() override = default;

    // a sound dropped anywhere on the window is layered into the hit
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void openSettings();

    HarbingerProcessor& typed;
    std::shared_ptr<hrbui::Selection> selection = std::make_shared<hrbui::Selection>();
    HarbingerPlate board;
    HarbingerSound sound;
    HarbingerRenders set;
    HarbingerGear* gear = nullptr;
    HarbingerLayerCard* layerCard = nullptr;
    HarbingerLengthCell* lengthCell = nullptr;
    HarbingerPick* lenUnit = nullptr;
    sk::ui::Row* outputRow = nullptr;
    int lastCaptures = -1;
    juce::String msg;
    int msgTicks = 0;
};
