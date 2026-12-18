#pragma once

#include "BlinkstepProcessor.h"
#include "BlinkstepRender.h"
#include "SkUI.h"
#include "SkRite.h"
#include "SkRiteSound.h"
#include <array>
#include <atomic>
#include <vector>

//==============================================================================
// The plate of the wide Hand (860 x 212): the room seen from above, you in the middle and ahead at the top. Each repeat
// (or each open gate step) lights a spark where it threw the sound; the bright dot is where it is now. A ring round the
// room fills as Build runs; in Gate mode the steps of the pattern sit round the room, lit as they play. Drop a sound
// file on the room to keep it for the game exports. Left: the Trigger and Colour (Pattern in Gate mode) lists and three
// rows, STUTTER NOW and GATE. Right: the Slice list (Rate in Gate mode), the export chip, ARM INPUT and LADDER.
class BlinkstepMap : public sk::ui::MapBase, public juce::FileDragAndDropTarget
{
public:
    explicit BlinkstepMap (BlinkstepProcessor& p);

    void paint (juce::Graphics& g) override;
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropping = false; repaint(); }
    void filesDropped (const juce::StringArray& files, int x, int y) override;

    const bks::Dsp::View& currentView() const { return view; }
    bool hasView() const { return haveView; }
    std::function<void (const juce::File&)> onFile;
    std::function<void (int, float)> setParam;   // the editor's: sets a parameter now (a gesture to the host)
    std::string drawnText() const;               // the drawn pattern and path as the engine saves them (for the game takes)
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override { hoverAt = { -1000.0f, -1000.0f }; }
    juce::String message;   // a line under the room (a file loaded, or why not)
    int messageTicks = 0;

private:
    void tick() override;
    static constexpr float kCx = 520.0f, kCy = 106.0f, kR = 62.0f;   // the room: radius 62 px is distance 1 (the sound can go to 1.6)
    // drawing on the room: in Stutter mode (or with Alt) click to put a place on the path, drag one to move it, right-click to take it away;
    // in Gate mode drag round the room to set each step's level (further out = more open), right-drag to close steps
    void roseEdit (juce::Point<float> p, bool rest);
    void pathEdit (const juce::MouseEvent& e, bool down);
    int nearestPoint (juce::Point<float> p, float within) const;
    juce::Point<float> toPx (float az, float dist) const { return { kCx + std::sin (az) * dist * kR, kCy - std::cos (az) * dist * kR }; }

    BlinkstepProcessor& typed;
    bks::Dsp::View view {};
    bool haveView = false, dropping = false;
    std::array<float, bks::Dsp::kEvents> sparkAge {};
    int lastEvents = 0, lastEventsSeen = 0;
    float levelSm = 0.0f;
    juce::Image card;
    // motion: a comet behind the sound, a ring where each repeat lands, embers thrown off, spokes that kick when their step plays,
    // a sweep round the room in Gate mode, ripples where you draw, and a slow breath from the middle
    struct Ember { float x, y, vx, vy, life, size, hue; };
    struct Ripple { float x, y, age, big; };
    std::vector<Ember> embers; std::vector<Ripple> ripples;
    std::array<juce::Point<float>, 56> trail {}; int trailHead = 0, trailCount = 0;
    std::array<float, 32> kick {}; std::array<float, 8> ptPulse {};
    int lastStepSeen = -1; float sweepAng = 0.0f, animT = 0.0f, hoverStep = -1.0f; juce::Point<float> hoverAt { -1000.0f, -1000.0f };
    juce::Random rng;
    float rnd() { return rng.nextFloat(); }
    void burst (juce::Point<float> p, int n, float speed);
    int dragPt = -1, lastStep = -1, editKind = 0;   // editKind: 1 path, 2 rose
    std::array<std::uint8_t, bks::Dsp::kMaxSteps> lvl {};
    int nPts = 0; std::array<float, bks::Dsp::kMaxPts> pAz {}, pDist {};
};

//==============================================================================
class BlinkstepEditor : public sk::ui::Editor
{
public:
    explicit BlinkstepEditor (BlinkstepProcessor& p);
    ~BlinkstepEditor() override;

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void setParamNow (int param, float value);
    void shapesMenu();

    BlinkstepProcessor& typed;
    BlinkstepMap map;
    std::atomic<double> hostBpm { 120.0 };   // (before 'set': the takes render at the host's tempo)
    sk::rite::SoundBox<BlinkstepProcessor> sound;
    sk::rite::TakeSet<BlinkstepProcessor> set;
    sk::rite::DragSet chip;
    juce::CriticalSection drawnLock; std::string drawnShared;   // the map's drawn data for the takes' render thread
    int lastCaptures = -1;

    sk::ui::TextButton *gateButton = nullptr, *armButton = nullptr, *ladderButton = nullptr, *holdButton = nullptr, *autoButton = nullptr;
    sk::ui::Row *autoAmtRow = nullptr, *autoVarRow = nullptr;
    std::vector<juce::Component*> stutterPlate, gatePlate;      // shown in one mode each
    sk::ui::Row *everyRow = nullptr, *everyMsRow = nullptr, *sensRow = nullptr;   // the trigger's own row, one at a time
    std::vector<sk::ui::Row*> stutterRows, gateRows;             // card I: the stutter's rows, or the gate's in the same places
    sk::ui::Row *buildCurveRow = nullptr, *sliceMsRow = nullptr, *gateHzRow = nullptr, *apRateRow = nullptr, *buildTimeRow = nullptr, *buildEndRow = nullptr,
                *followToRow = nullptr, *takesRow = nullptr, *pitchModeRow = nullptr, *dryRow = nullptr;
};
