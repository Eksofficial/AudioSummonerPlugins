#pragma once

#include "ReckonerProcessor.h"
#include "ReckonerLearn.h"
#include "SkConsole.h"
#include "SkRite.h"
#include <atomic>

// Reckoner's window (1.21.0, the path pad): the glass holds the spectrum with the EQ curve and its six nodes (drag them, click the chosen one to say what it is)
// between the chosen node's cells; under it the compressor, Learn (play a sound; the nodes and the compressor are placed for it), the filters and Carve.
class ReckonerConsole : public sk::con::Console
{
public:
    explicit ReckonerConsole (ReckonerProcessor& p);
    ~ReckonerConsole() override;
    static constexpr int kW = 900, kH = 624;

    void tick() override;
    void levels (float& level, bool& clipped) override { level = haveView ? juce::jmax (view.inLevel, view.outLevel) : 0.0f; clipped = haveView && view.outLevel >= 0.98f; }

private:
    class SpecHit;
    void drawSpectrum (juce::Graphics& g, juce::Rectangle<float> r);
    void drawBands (juce::Graphics& g, juce::Rectangle<float> r);
    void drawComp (juce::Graphics& g, juce::Rectangle<float> r);
    void drawLearn (juce::Graphics& g, juce::Rectangle<float> r);
    void drawDynamic (juce::Graphics& g, juce::Rectangle<float> r);          // EXTRAS: what the dynamic nodes do (static curve against the live one, the nodes moving)
    void drawGale (juce::Graphics& g, juce::Rectangle<float> r);              // EXTRAS, GALE view: the Calm curve, the Gale curve, the curve now, the level that drives the morph
    void drawGaleNote (juce::Graphics& g, juce::Rectangle<float> r);          // EXTRAS, GALE view: what each Gale knob does, in words
    int graphMode = 0, galeHover = -1;                                        // 0 = DYNAMIC NODES, 1 = GALE; the Gale knob last pointed at (0..11, -1 none)
    juce::Component* galeDial[12] {};                                         // the Gale cells and knobs (pointing at one says what it does)
    sk::con::Key* galeAutoKey = nullptr; bool galeListening = false; int galeTicks = 0, galeShow = 0; std::vector<float> galeHeard;   // Gale AUTO LEVELS
    void galeAutoPress();
    void galeFinish();
    sk::con::Key* modeKey[2] {};
    void drawDynNote (juce::Graphics& g, juce::Rectangle<float> r);          // EXTRAS: the plain explanation and a readout for each node
    void setExpanded (bool on);                                              // the EQ screen fills the window
    void toggleFollow();
    void applyAmount (bool all = false);                                                      // Learn's Amount, live: the node gains and the Fix cuts are the learned result times Amount
    void typeMenu (int n);
    void learnPress();
    void matchPress();
    void learnUndo();
    void selectNode (int k);
    sk::con::Key* cycleKey (int param, juce::Rectangle<int> b);
    std::vector<std::pair<sk::con::Key*, int>> cycles;
    float xOf (juce::Rectangle<float> r, double f) const;
    float yOf (juce::Rectangle<float> r, double db) const;

    ReckonerProcessor& typed;
    rkn::Multi::View view {};
    bool haveView = false;
    int sel = 2;
    sk::con::Screen* specScreen = nullptr;
    sk::con::Screen* compScreen = nullptr;
    sk::con::Screen* learnScreen = nullptr;
    std::unique_ptr<juce::Component> specHit;
    std::vector<sk::con::Dial*> nodeDials[rkn::kNodes];
    sk::con::Key* nodeKeys[rkn::kNodes] {};
    sk::con::Key* learnKey = nullptr;
    sk::con::Key* matchKey = nullptr;
    sk::con::Key* allKey = nullptr;
    sk::con::Key* followKey = nullptr;
    sk::con::Key* expandKey = nullptr;
    std::vector<juce::Component*> mainComps;                                // everything made for the MAIN page after the header (hidden while the EQ is expanded)
    bool expanded = false; juce::Rectangle<int> specNormal;
    bool plateFits() const override { return ! expanded; }                   // the 3D look: the expanded EQ has no plate, so it shows flat
    static constexpr int kTrail = 48;
    std::array<std::vector<juce::Point<float>>, rkn::kNodes> trail;           // where each dynamic node has been (frequency, gain), the last 1.6 s
    rkn::Fit fullFit; bool haveFull = false, fullCopy = false, fullMatch = false; float lastAmt = -1.0f;
    float wroteG[rkn::kNodes] {}, wroteH[rkn::kHelpers] {};                          // 1.22.0: what Amount last wrote, so a hand edit is kept
    sk::con::Screen* nodeNote = nullptr;
    std::vector<sk::con::Dial*> allDials;
    void carveStatus (juce::String& a, juce::String& b, bool& on);
    void drawNodeNote (juce::Graphics& g, juce::Rectangle<float> r);
    rkn::Learner learner, reference; bool matching = false, haveRef = false; bool learning = false, haveUndo = false; juce::String learnNote;
    std::array<float, rkn::kNumParams> undoSnap {};
    friend class SpecHit;
};
