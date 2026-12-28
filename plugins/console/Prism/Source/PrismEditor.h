#pragma once

// Prism 4.0's window, a Pillars console of three pages.
// One switch, DRAWN or TERRAIN, in the same place on MAIN and EXTRAS, says what makes the echoes; the glass only shows the one in charge.
//   MAIN    the sixteen echoes on a time line, and under it one lane at a time to draw (time, level, pitch, filter, place), or the ground and
//           the falling stone with the pitch and filter lanes.
//   EXTRAS  the ground again with the stone's own controls, or Cast (a recording's rhythm fills the drawing in); shatter, surfaces and space.
//   GAME    the game dial and Distance, your sound and its eight variations, what counts as a hit, no two the same, ducking.

#include "PrismProcessor.h"
#include "PrismCast.h"
#include "PrismRender.h"
#include "SkConsole.h"
#include "SkRiteExport.h"
#include <array>
#include <memory>
#include <vector>

// your sound (memory slot 0), for PLAY and the eight variations
struct PrismSound
{
    explicit PrismSound (PrismProcessor& p) : proc (p) {}
    bool load (const juce::File& f, juce::String& error);
    void forget();
    void refresh();                                  // reads the memory again
    PrismProcessor& proc;
    std::vector<float> wave; bool has = false; juce::String name;
    // what the export renders: replaced as a whole, never changed under the render thread
    struct Held { juce::CriticalSection lock; std::shared_ptr<const std::vector<float>> audio; };
    std::shared_ptr<Held> held = std::make_shared<Held>();
};

class PrismConsole : public sk::con::Console, public juce::FileDragAndDropTarget
{
public:
    static constexpr int kH = 624;
    explicit PrismConsole (PrismProcessor& p);

    enum Lane { lTime = 0, lLevel, lPitch, lFilter, lPlace, kLanes };

    void tick() override;
    void levels (float& level, bool& clipped) override { level = haveView ? view.wet : 0.0f; clipped = false; }

    bool isInterestedInFileDrag (const juce::StringArray& f) override;
    void filesDropped (const juce::StringArray& f, int x, int y) override;

private:
    class Pad;                                       // the mouse on a glass: forwards to the functions below

    void buildMain();
    void buildExtras();
    void buildGame();

    float par (int i) const { return (float) typed.getParam (i); }
    void set (int param, float v);
    bool terrain() const { return par (prm::pSource) > 0.5f; }
    bool groundOnMain() const { return terrain() && lane != lPitch && lane != lFilter; }   // the stone sets time, level and place: the ground takes their lanes' place
    bool bent() const { return terrain() && (par (prm::pGrid) > 0.5f || par (prm::pTighten) > 0.0f); }   // the echoes no longer come when the stone lands
    bool oldStone() const { return par (prm::pOldStone) > 0.5f; }
    void say (const juce::String& m) { msg = m; msgTicks = 150; }
    void refreshPattern();
    prm::Lanes lanes() const;
    void setLanes (const prm::Lanes& l, bool time, bool level, bool pitch, bool filter, bool place);
    void sourceSwitch();                             // DRAWN / TERRAIN, on MAIN and on EXTRAS
    void shape (int i);                              // the seven keys under MAIN's glass
    void setGround (int i);                          // a ground to start from
    void castKey (int i);                            // the keys under EXTRAS' glass in Drawn
    void bakeTerrain();

    // MAIN's pad
    struct MainGeom { juce::Rectangle<float> title, strip, lane, radar, foot; };
    MainGeom mainGeom (juce::Rectangle<float> pad) const;
    float timeX (const MainGeom& m, double t) const;
    juce::Rectangle<float> groundRect (const MainGeom& m) const { return m.lane.getUnion (m.foot); }
    juce::Rectangle<float> cornerKey (juce::Rectangle<float> pad, int i) const;   // on the ground: COPY TO MY DRAWING, and the old stone's key
    juce::String stoneKeyText() const;
    int part (const MainGeom& m, juce::Point<float> p) const;
    void paintMain (juce::Graphics& g, juce::Rectangle<float> pad);
    void paintStrip (juce::Graphics& g, const MainGeom& m);
    void paintLane (juce::Graphics& g, const MainGeom& m);
    void mainDown (juce::Point<float> p, juce::Rectangle<float> pad);
    void mainDrag (juce::Point<float> p, juce::Rectangle<float> pad, bool fine, float dy);
    void mainMove (juce::Point<float> p, juce::Rectangle<float> pad);
    void mainDouble (juce::Point<float> p, juce::Rectangle<float> pad);
    void drawAt (juce::Point<float> p, juce::Point<float> from, juce::Rectangle<float> pad, bool fine);
    juce::String describe (int echo) const;

    // EXTRAS' pad
    juce::Point<float> world (juce::Rectangle<float> pad, double x, double y) const;
    // one throw as the window knows it: its echoes, its landings and the stone's way
    struct Seen
    {
        prm::Pattern p; prm::Landings l; prm::Flyer flyer; prm::StoneWay way; prm::Flight old; bool real = false;
        std::array<float, prm::kNumParams> of {}; juce::uint32 seed = 0, var = 0; bool have = false;
        void work (const float* v, double bpm, juce::uint32 sd, juce::uint32 variation);
        bool at (double t, double& x, double& y, double& turn) const;
        double end() const { return real ? way.end : old.end; }
        int landings() const { return real ? l.all : juce::jmax (0, old.hits - (of[(size_t) prm::pSkip] > 0.5f ? 1 : 0)); }
        const prm::Impact* landing (int echo) const;                // null: that echo is no landing
        const prm::Impact* fall() const;                            // the landing the sound itself is
    };
    double flightTime (double age, const Seen& f) const;
    void paintTerrain (juce::Graphics& g, juce::Rectangle<float> pad);
    void paintCast (juce::Graphics& g, juce::Rectangle<float> pad);
    void groundDown (juce::Point<float> p, juce::Rectangle<float> pad);
    void groundDrag (juce::Point<float> p, juce::Rectangle<float> pad);
    float handRoom() const { return seen.real ? juce::jmax (16.0f, 6.0f + (float) prm::stoneRadius (now[(size_t) prm::pSize] * 0.01f) * 135.0f) : 16.0f; }   // the arrow starts outside the stone
    void groundMove (juce::Point<float> p, juce::Rectangle<float> pad);

    void body (juce::Graphics& g, juce::Point<float> p, float r, double turn, float glow, juce::Colour tint);   // the stone as it is: its shape, its turn
    void stone (juce::Graphics& g, juce::Point<float> p, float r, float glow, float spin, juce::Colour tint);
    void release();                                  // ends the gestures a drag opened

    // cast and your sound
    void castFrom (std::vector<float> l, std::vector<float> r, double rate, const juce::String& name);
    void castFile (const juce::File& f);
    void applyCast();
    void tap();
    void openFile (bool rhythm);
    juce::Rectangle<float> tile (juce::Rectangle<float> r, int i) const;

    PrismProcessor& typed;
    PrismSound sound;
    sk::rite::ExportSet<PrismProcessor> renders;

    prm::Dsp::View view {};
    bool haveView = false;
    std::array<float, prm::kNumParams> now {};
    Seen seen; prm::Pattern& pat = seen.p;           // Drawn: as set, without Humanise. Terrain: the throw heard last
    struct Fly { float age = -1; Seen f; bool ok = false; };
    std::array<Fly, 3> flying;
    double secs = 1.0;

    int lane = lLevel;
    enum Grab { gNone, gLaneGrab, gStrip, gRadar, gGround, gStone, gArrow };
    Grab grab = gNone; int grabPart = 0, grabEcho = -1; juce::Point<float> last, hover { -1.0f, -1.0f }, groundHover { -1.0f, -1.0f }; juce::String hoverText;
    std::vector<juce::RangedAudioParameter*> touched;
    uint32_t shapeSeed = 1;

    std::vector<float> castL, castR, castPeaks; std::vector<prm::CastHit> castHitList; double castRate = 48000, castSens = 0.6; juce::String castName;
    juce::Array<double> taps;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String msg; int msgTicks = 0, lastCaptures = -1, lastMem = -1, purgeTicks = 0;
    juce::uint32 lastSeed = 0; bool exportOpen = false, dragging = false;

    std::array<sk::con::Key*, 5> laneKeys {};
    std::array<sk::con::Key*, 7> shapeKeys {};
    std::array<sk::con::Key*, 7> groundKeys {};
    std::vector<std::unique_ptr<juce::Component>> pads;
};
