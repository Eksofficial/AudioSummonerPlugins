#pragma once

// Prism 4.0's window, a Pillars console of three pages.
//   MAIN    the sixteen echoes on the glass: a time line, and one lane at a time (time, level, pitch, filter, place) to draw across.
//   EXTRAS  what the echoes land on: the ground and the falling stone, or a recording's rhythm; shatter, surfaces and space.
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
    enum Ground { gTerrain = 0, gCast };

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
    bool laneTaken() const { return terrain() && (lane == lTime || lane == lLevel || lane == lPlace); }
    void say (const juce::String& m) { msg = m; msgTicks = 150; }
    void refreshPattern();
    prm::Lanes lanes() const;
    void setLanes (const prm::Lanes& l, bool time, bool level, bool pitch, bool filter, bool place);
    void shape (int i);                              // the six keys under MAIN's glass
    void groundKey (int i);                          // the seven keys under EXTRAS' glass
    void bakeTerrain();

    // MAIN's pad
    struct MainGeom { juce::Rectangle<float> title, strip, lane, radar, foot; };
    MainGeom mainGeom (juce::Rectangle<float> pad) const;
    float timeX (const MainGeom& m, double t) const;
    juce::Rectangle<float> overKey (const MainGeom& m, int i) const;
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
    double flightTime (double age, const prm::Pattern& q, const prm::Flight& f) const;
    void paintGround (juce::Graphics& g, juce::Rectangle<float> pad);
    void paintTerrain (juce::Graphics& g, juce::Rectangle<float> pad);
    void paintCast (juce::Graphics& g, juce::Rectangle<float> pad);
    void groundDown (juce::Point<float> p, juce::Rectangle<float> pad);
    void groundDrag (juce::Point<float> p, juce::Rectangle<float> pad);
    void groundMove (juce::Point<float> p, juce::Rectangle<float> pad);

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
    prm::Pattern pat; prm::Flight flight;            // as set (variation 0, no Humanise)
    struct Fly { float age = -1; prm::Pattern p; prm::Flight f; bool ok = false; };
    std::array<Fly, 3> flying;
    double secs = 1.0;

    int lane = lLevel, ground = gTerrain;
    enum Grab { gNone, gLaneGrab, gStrip, gRadar, gGround, gStone, gArrow };
    Grab grab = gNone; int grabPart = 0, grabEcho = -1; juce::Point<float> last, hover { -1.0f, -1.0f }, groundHover { -1.0f, -1.0f }; juce::String hoverText;
    std::vector<juce::RangedAudioParameter*> touched;
    uint32_t shapeSeed = 1;

    std::vector<float> castL, castR, castPeaks; std::vector<prm::CastHit> castHitList; double castRate = 48000, castSens = 0.6; juce::String castName;
    juce::Array<double> taps;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String msg; int msgTicks = 0, lastCaptures = -1, lastMem = -1, purgeTicks = 0;
    juce::uint32 lastSeed = 0; bool exportOpen = false, dragging = false;

    std::array<sk::con::Key*, 6> shapeKeys {};
    std::array<sk::con::Key*, 7> groundKeys {};
    std::vector<std::unique_ptr<juce::Component>> pads;
};
