#pragma once

#include "TemperProcessor.h"
#include "TemperArt.h"
#include "SkRite.h"
#include "SkCard.h"
#include "SkRiteSound.h"
#include "SkAB.h"
#include "TemperAnalysis.h"
#include <array>
#include <functional>

//==============================================================================
// An old black card with a worn gold border and an anvil in verdigris stipple. Three columns, one per band (Low, Mid, High),
// each with an Attack dial, a Sustain dial and a Level dial. Under each column the gain being applied now (embers for an
// attack lifted, steel for a sustain), two lamps that light while that band is attacking or falling away, and a Solo switch.
// Switches on the card: DELTA (hear only what the shaper changes), STEREO (Linked, Dual, Mid-Side), MATCH, and STEMS. A hit
// throws sparks off the anvil, and ARM INPUT keeps a sound whose stems you can drag out.
class TemperStage : public sk::rite::Stage, public juce::FileDragAndDropTarget
{
public:
    explicit TemperStage (TemperProcessor& p);

    tpr::Dsp::View view {};
    bool haveView = false;
    std::function<void (const juce::File&)> onFile;   // a sound dropped on the card
    // the hit report (the editor fills these in)
    tpr::Report report, templ;
    bool showReport = false;
    juce::String soundName, matchText;
    double matchProgress = -1.0;
    std::function<void()> onSetTemplate, onMatch, onClearTemplate;

    void paint (juce::Graphics& g) override { draw (g); }   // no ritual circle: the card is the picture

    static float columnX (int band) { return 100.0f + 160.0f * (float) band; }

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; }
    void fileDragExit (const juce::StringArray&) override { dropping = false; }

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent&) override;
    static juce::Rectangle<float> soloRect (int band) { return { columnX (band) - 24.0f, 372.0f, 48.0f, 18.0f }; }
    static juce::Rectangle<float> deltaRect()  { return { 26.0f, 36.0f, 124.0f, 18.0f }; }
    static juce::Rectangle<float> stereoRect() { return { 26.0f, 58.0f, 124.0f, 18.0f }; }
    static juce::Rectangle<float> stemsRect()  { return { 26.0f, 80.0f, 124.0f, 18.0f }; }
    static juce::Rectangle<float> reportRect() { return { 26.0f, 102.0f, 124.0f, 18.0f }; }
    static juce::Rectangle<float> matchRect()  { return { 402.0f, 36.0f, 92.0f, 18.0f }; }
    static juce::Rectangle<float> abRect (int slot) { return { 402.0f + 48.0f * (float) slot, 58.0f, 44.0f, 18.0f }; }
    static juce::Rectangle<float> panelRect()  { return { 50.0f, 40.0f, 420.0f, 342.0f }; }
    static juce::Rectangle<float> setTemplRect() { return { 66.0f, 350.0f, 130.0f, 20.0f }; }
    static juce::Rectangle<float> doMatchRect()  { return { 204.0f, 350.0f, 92.0f, 20.0f }; }
    static juce::Rectangle<float> clearRect()    { return { 304.0f, 350.0f, 150.0f, 20.0f }; }
    void drawReport (juce::Graphics& g);

    struct Spark { float x = 0, y = 0, vx = 0, vy = 0, life = 0, max = 1; };

    TemperProcessor& typed;
    sk::ABSlots ab;
    juce::Image card, anvil;
    bool built = false, dropping = false;
    std::array<Spark, 96> sparks {};
    int nextSpark = 0, lastHits = -1;
    uint32_t rng = 12345u;
    std::array<float, tpr::kBands> gainSm {}, attackSm {}, sustainSm {}, levelSm {};
    float heat = 0.0f;
    float rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) (rng >> 8) * (1.0f / 16777216.0f); }
};

//==============================================================================
class TemperEditor : public sk::rite::Editor
{
public:
    explicit TemperEditor (TemperProcessor& p);

public:
    ~TemperEditor() override;

private:
    void tick() override;
    void status (juce::String& s) override;
    void footer (juce::String& left, juce::String& right) override;
    void resetShaping();
    void refreshReport();
    void startMatch();
    void saveTemplate();

    struct MatchJob : public juce::Thread
    {
        MatchJob (TemperEditor& e) : juce::Thread ("Temper match"), owner (&e) {}
        ~MatchJob() override { stopThread (3000); }
        juce::Component::SafePointer<TemperEditor> owner;
        tpr::Report templ; std::vector<float> audio, params; double sr = 48000.0;
        std::atomic<double> progress { 0.0 };
        void run() override;
    };
    std::unique_ptr<MatchJob> match;

    TemperProcessor& typed;
    TemperStage stage;
    sk::rite::SoundBox<TemperProcessor> sound;
    sk::rite::TakeSet<TemperProcessor> set;
    sk::rite::DragSet chip;
    sk::rite::RiteButton* armButton = nullptr;
    int lastCaptures = -1, msgTicks = 0, lastMemVersion = -1;
    juce::String msg;
    std::array<std::array<sk::rite::Node*, 3>, tpr::kBands> dials {};
};
