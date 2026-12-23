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
    void drawDynamic (juce::Graphics& g, juce::Rectangle<float> r);          // EXTRAS, NODES view: the EQ as it is set against the EQ now, the chasing nodes moving
    void drawGale (juce::Graphics& g, juce::Rectangle<float> r);              // EXTRAS, LOUD EQ view: the quiet curve, the loud curve, the curve now, the level that drives it
    void drawGaleNote (juce::Graphics& g, juce::Rectangle<float> r);          // EXTRAS, LOUD EQ view: when to use it, and what each setting does
    int graphMode = 0, galeHover = -1;                                        // 0 = NODES, 1 = LOUD EQ; its setting last pointed at (0..11, -1 none)
    juce::Component* galeDial[12] {};                                         // the Loud EQ cells and dials (pointing at one says what it does)
    sk::con::Key* galeAutoKey = nullptr; bool galeListening = false; int galeTicks = 0, galeShow = 0; std::vector<float> galeHeard;   // AUTO LEVELS
    void galeAutoPress();
    void galeFinish();
    sk::con::Key* modeKey[2] {};
    void drawDynNote (juce::Graphics& g, juce::Rectangle<float> r);          // EXTRAS: the plain explanation and a readout for each node
    void setExpanded (bool on);                                              // the EQ screen fills the window
    // MOVES: what makes a node's gain or place move (1.27.0: one key for what were two switches)
    enum Moves { mFixed = 0, mLoudness, mChase, mBoth, mMixed };
    int movesOf (int k);                                                     // of node k; k = kNodes: of all six (mMixed when they differ)
    bool canMove (int k, int m);                                             // a shelf cannot chase; a cut can do neither; a notch has no gain for Loudness
    void setMoves (int k, int m);
    void movesMenu (int k, juce::Component* at);
    juce::String movesLine (int k);                                          // the line under the graph: what the node does now, and when to use it
    float keptLoudness[rkn::kNodes] {};                                      // the Loudness a node had before FIXED or CHASE, given back by WITH LOUDNESS
    sk::con::Key* movesKeys[rkn::kNodes] {};                                 // EXTRAS: one for each node
    // LOUD EQ (the engine's Gale): QUIET and LOUD over the graph say which curve the nodes draw
    bool loudOn() { return typed.getParam (rkn::pGale) > 0.5f; }
    bool loudView = false;                                                   // the nodes draw the LOUD curve
    int gainOf (int k) { return loudView && loudOn() ? rkn::pGaleG0 + k : rkn::pG (k); }
    void setLoudOn (bool on);
    void fillLoud();                                                         // the loud curve starts as a copy of the quiet one (only the nodes nobody shaped)
    bool sameLoud (int k) { return std::abs (typed.getParam (rkn::pGaleG0 + k) - typed.getParam (rkn::pG (k))) < 0.05f; }
    void setGain (int k, float db);                                          // the quiet gain, and the loud one with it while they are the same
    juce::RangedAudioParameter* pairOf (int k);                              // the loud gain to move along with a quiet one (null: it has its own shape, or the Loud EQ is off)
    sk::con::Key* loudKey = nullptr; sk::con::Key* curveKey[2] {};
    juce::RangedAudioParameter* gainPair = nullptr; int lastPreset = -99;
    std::vector<std::pair<sk::con::GlassHit*, int>> nodeCells; int tipState = -1;
    void refreshTips();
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
    sk::con::Key* movesKey = nullptr;
    sk::con::Key* expandKey = nullptr;
    std::vector<juce::Component*> mainComps;                                // everything made for the MAIN page after the header (hidden while the EQ is expanded)
    bool expanded = false; juce::Rectangle<int> specNormal;
    bool plateFits() const override { return ! expanded; }                   // the 3D look: the expanded EQ has no plate, so it shows flat
    static constexpr int kTrail = 48;
    std::array<std::vector<juce::Point<float>>, rkn::kNodes> trail;           // where each chasing node has been (frequency, gain), the last 1.6 s
    rkn::Fit fullFit; bool haveFull = false, fullCopy = false, fullMatch = false; float lastAmt = -1.0f;
    float wroteG[rkn::kNodes] {}, wroteH[rkn::kHelpers] {};                          // 1.22.0: what Amount last wrote, so a hand edit is kept
    std::vector<sk::con::Dial*> allDials;
    void carveStatus (juce::String& a, juce::String& b, bool& on);
    rkn::Learner learner, reference; bool matching = false, haveRef = false; bool learning = false, haveUndo = false; juce::String learnNote;
    std::array<float, rkn::kNumParams> undoSnap {};
    friend class SpecHit;
};
