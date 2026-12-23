#pragma once

#include "HailstoneProcessor.h"
#include "HailstoneCast.h"
#include "HailstoneRender.h"
#include "SkUI.h"
#include "SkRiteExport.h"
#include <array>

// Your sound (memory slot 0), shared by the plate and the SOUND page.
struct HailstoneSound
{
    explicit HailstoneSound (HailstoneProcessor& p) : proc (p) {}
    bool load (const juce::File& f, juce::String& error);
    void forget();
    void refresh();                                  // reads the memory again
    HailstoneProcessor& proc;
    std::vector<float> wave; bool has = false; juce::String name;
    // what the export renders: replaced as a whole, never changed under the render thread
    struct Held { juce::CriticalSection lock; std::shared_ptr<const std::vector<float>> audio; };
    std::shared_ptr<Held> held = std::make_shared<Held>();
};

//==============================================================================
// The plate (860 x 212, or the whole window with the key in its corner). Down the left: what you see and draw: TIME, LEVEL, PITCH, FILTER,
// PLACE (the 16 echoes, drag across them all), TERRAIN (the ground and the stone) and CAST (a recording's rhythm). Down the right: shapes to
// start from. A stone hops along the echoes as they are heard; in Terrain it flies over the ground.
class HailstoneMap : public sk::ui::MapBase, public juce::FileDragAndDropTarget, public juce::TooltipClient
{
public:
    HailstoneMap (HailstoneProcessor& p, HailstoneSound& s);

    enum View { vTime, vLevel, vPitch, vFilter, vPlace, vTerrain, vCast, kViews };

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override { hover = {}; hoverText = {}; repaint(); }
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    juce::String getTooltip() override;
    bool isInterestedInFileDrag (const juce::StringArray& f) override;
    void fileDragEnter (const juce::StringArray&, int x, int y) override { dropX = x; dropY = y; dropping = true; repaint(); }
    void fileDragMove (const juce::StringArray&, int x, int y) override { dropX = x; dropY = y; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropping = false; repaint(); }
    void filesDropped (const juce::StringArray& f, int x, int y) override;

    const hail::Dsp::View& current() const { return view; }
    bool hasView() const { return haveView; }
    juce::String message() const { return msgTicks > 0 ? msg : juce::String(); }
    void say (const juce::String& m) { msg = m; msgTicks = 150; repaint(); }
    void castFrom (std::vector<float> l, std::vector<float> r, double rate, const juce::String& name);
    void castFile (const juce::File& f);

private:
    void tick() override;
    juce::Rectangle<int> expandSpot() const override { return { getWidth() - 30, 8, 22, 22 }; }

    // where everything is, at any size
    juce::Rectangle<float> tabRect (int v) const;
    juce::Rectangle<float> centre() const;           // the drawing area
    juce::Rectangle<float> strip() const;            // the time line over the lanes
    juce::Rectangle<float> lane() const;             // the 16 columns
    juce::Rectangle<float> radar() const;
    juce::Rectangle<float> sideKey (int i) const;
    juce::Rectangle<float> overKey (int i) const;    // the two keys over a lane that Terrain has taken
    juce::StringArray sideNames() const;
    void sideClick (int i);

    bool terrain() const { return typed.getParam (hail::pSource) > 0.5f; }
    bool laneTaken() const { return terrain() && (shown == vTime || shown == vLevel || shown == vPlace); }
    void show (int v);
    void refreshPattern();
    void setLanes (const hail::Lanes& l, bool time, bool level, bool pitch, bool filter, bool place);
    hail::Lanes lanes() const;
    void set (int param, float v);
    void drawAt (juce::Point<float> p, juce::Point<float> from);
    int part (juce::Point<float> p) const;           // which band of a lane view a point is in
    double flightTime (double age, const hail::Pattern& q, const hail::Flight& f) const;
    juce::Point<float> world (double x, double y) const;
    float timeX (double t) const;
    double shownSeconds() const;
    void bakeTerrain();
    void applyCast();
    void tap();
    void openFile();

    void paintLane (juce::Graphics& g);
    void paintStrip (juce::Graphics& g);
    void paintTerrain (juce::Graphics& g);
    void paintCast (juce::Graphics& g);
    void paintKey (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& t, bool on, bool faint = false);
    void stone (juce::Graphics& g, juce::Point<float> p, float r, float glow, float spin);

    HailstoneProcessor& typed;
    HailstoneSound& sound;
    hail::Dsp::View view {};
    bool haveView = false;
    int shown = vTime; bool wasTerrain = false;
    std::array<float, hail::kNumParams> par {};
    hail::Pattern pat; hail::Flight flight;          // as set (variation 0, no Humanise)
    struct Fly { float age = -1; hail::Pattern p; hail::Flight f; uint32_t var = 0; bool ok = false; };
    std::array<Fly, 3> flying;
    uint32_t stampSeen = 0; double secs = 1.0;
    // the hand
    enum Grab { gNone, gLane, gStrip, gRadar, gGround, gStone, gArrow };
    Grab grab = gNone; int grabPart = 0, grabEcho = -1; juce::Point<float> last, hover; juce::String hoverText;
    uint32_t shapeSeed = 1;
    // cast
    std::vector<float> castL, castR; std::vector<float> castPeaks; std::vector<hail::CastHit> castHits; double castRate = 48000, castSens = 0.6; juce::String castName;
    juce::Array<double> taps;
    std::unique_ptr<juce::FileChooser> chooser;
    bool dropping = false; int dropX = 0, dropY = 0;
    juce::String msg; int msgTicks = 0;
    int lastCaptures = -1, lastMem = -1;
};

//==============================================================================
class HailstoneEditor : public sk::ui::Editor
{
public:
    explicit HailstoneEditor (HailstoneProcessor& p);
    ~HailstoneEditor() override;

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;

    class SoundBox; class ExportBox;
    HailstoneProcessor& typed;
    HailstoneSound sound;
    HailstoneMap map;
    sk::rite::ExportSet<HailstoneProcessor> renders;
    SoundBox* soundBox = nullptr; ExportBox* exportBox = nullptr;
    juce::Component *dLength = nullptr, *dBounce = nullptr, *rGravity = nullptr; std::vector<juce::Component*> throwRows;
    bool soundPage = false; juce::uint32 lastSeed = 0;
};
