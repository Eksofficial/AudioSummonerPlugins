#pragma once

#include "SiegecraftProcessor.h"
#include "SkUI.h"
#include "SkBank.h"
#include "SkRender.h"
#include "SiegecraftStarter.h"
#include "SiegecraftRender.h"
#include <memory>

//==============================================================================
// The battlefield seen from your position: four regiments you drag into place, steel
// sparking where blades meet, arrows streaking in, siege fire flashing on the
// horizon with its sound wave rolling toward you, and your sounds along the bottom.
// It is the plate of the wide Hand (860 x 212): Battle Flow and its readouts stand on
// the left, the field in the middle (x 230 to 630), Route and the host's meters on the
// right. The option lists, the sounds button and the gear are placed by the editor.
class SiegeMap : public sk::ui::MapBase
{
public:
    explicit SiegeMap (SiegecraftProcessor& p);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;

    std::function<void()> onSounds;   // a click on the sounds strip

private:
    // (1.15: when the map is blown up the sounds strip stands at the bottom, centred)
    juce::Rectangle<float> stripRect() const { return expanded ? juce::Rectangle<float> { (float) getWidth() * 0.5f - 198.0f, (float) getHeight() - 40.0f, 396.0f, 28.0f } : juce::Rectangle<float> { 232.0f, 178.0f, 396.0f, 28.0f }; }
    int unitAt (juce::Point<float> pos) const;
    juce::Point<float> youPos() const;
    void caption (juce::Graphics& g, const juce::String& t, float x, float y);
    int active = -1;
    bool hover = false;   // 2.14.0: the pointer is over the small map (its hint shows)
    static constexpr int MAXE = sgc::Dsp::MAXE;

    void tick() override;
    juce::Point<float> listener() const;
    juce::Point<float> toScreen (float xm, float ym) const;
    float radiusFor (float m) const;
    float maxRadius() const;   // 2.14.0: the small map uses more of its height
    float kxNow() const;       // ... and keeps its sides inside the field

    SiegecraftProcessor& typed;
    sgc::Dsp::View view {};
    bool haveView = false;
    std::array<juce::Point<float>, MAXE> shown {}, prev {};
    std::array<int, MAXE> lastType {};
    std::array<float, MAXE> flare {};

    // 2.16.0: what a regiment does is played out on the map: rings where it acts, a streak from the Shield Wall to you,
    // dotted trails behind arrows and shells, a ring where each arrow or hoof lands, a shock wave under siege fire
    enum FxKind { fxAct = 0, fxStrike, fxLand, fxHoof };
    struct Fx { int kind = 0; double t0 = -100.0; juce::Point<float> a, b; juce::Colour c; };
    static constexpr int NFX = 48, TRAIL = 15;
    std::array<Fx, NFX> fx {};
    int fxNext = 0;
    std::array<std::array<juce::Point<float>, TRAIL>, MAXE> trail {};
    std::array<float, sgc::kUnits> lastPulse {};
    std::array<double, sgc::kUnits> lastAct { -100.0, -100.0, -100.0, -100.0 };
    double lastHoof = -100.0, lastNear = -100.0, lastKnock = -100.0;
    float gateShake = 0.0f;   // the gate on the map jitters while it rattles
    float wallBearing() const;   // which way the castle's gate faces: toward the enemy
    void drawWalls (juce::Graphics& g, float amount);
    void addFx (int kind, juce::Point<float> a, juce::Point<float> b, juce::Colour c);
    void drawFx (juce::Graphics& g);
    void drawTrail (juce::Graphics& g, int i, juce::Colour c, float headR);
};

//==============================================================================
class SiegecraftEditor : public sk::ui::Editor, public juce::FileDragAndDropTarget
{
public:
    explicit SiegecraftEditor (SiegecraftProcessor& p);

    // files or a folder dragged over the window open the sounds panel; drop files on a row or a tile there
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray& files, int x, int y) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    ~SiegecraftEditor() override;

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void openExtras();
    void openSounds();

public:
    // 2.14.0: STARTER SOUNDS and RENDER, run on background threads (the panels that start them come and go)
    void makeStarter();
    void renderBed();
    bool starterBusy() const { return starterJob.busy(); }
    bool bedBusy() const { return bedJob.busy(); }
    juce::File bedFile() const { return bedJob.latest(); }
    int bedSeconds() const;        // the length RENDER makes: 30, 60, 120 or 240 s, saved with the session
    void nextBedSeconds();

private:
    struct StarterResult { juce::CriticalSection lock; bool ready = false; sgc::starter::Kit kit; };
    std::shared_ptr<StarterResult> starterResult = std::make_shared<StarterResult>();
    sk::render::Renderer starterJob, bedJob;
    juce::Component* routeList = nullptr;
    juce::Component* phonesRow = nullptr;

    SiegecraftProcessor& typed;
    SiegeMap map;
    sk::ui::Row* waveRow = nullptr;
    juce::Component* journeyDial = nullptr;
    juce::Component* gearButton = nullptr;
    juce::Component* soundsButton = nullptr;
    // YOUR SOUNDS stands over the window until you close it (it was a pop-up that shut when you switched to your file browser)
    std::unique_ptr<juce::Component> sheet;
};
