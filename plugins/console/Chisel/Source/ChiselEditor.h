#pragma once

#include "ChiselProcessor.h"
#include "ChiselLearn.h"
#include "SkConsole.h"
#include "SkRite.h"
#include <atomic>

// Chisel's window (1.31.0). The graph fills the width; what a node is and whether it moves with the sound is in a small box beside it. Under the graph a strip of
// four tabs (Learn, EQ, Make room, Comp), each with its switch and what it does now; the panel below holds the tab that is open. The EQ tab's panel follows the
// chosen node (plain, moving when its band is loud, following a ring). The overall level EQ, the compressor's bands and a surround track's speakers take the
// same window over when they are asked for.
class ChiselConsole : public sk::con::Console
{
public:
    explicit ChiselConsole (ChiselProcessor& p);
    ~ChiselConsole() override;
    static constexpr int kW = 900, kH = 624;

    void tick() override;
    void levels (float& level, bool& clipped) override { level = haveView ? juce::jmax (view.inLevel, view.outLevel) : 0.0f; clipped = haveView && view.outLevel >= 0.98f; }

private:
    // the pages of the console (each has its own plate, and the kit keeps plates for pages 0 to 9): all but the expanded graph are tabs of one main page
    enum Page { pgLearn = 0, pgSpeakers = 1, pgBands = 2, pgEq = 3, pgDyn = 4, pgLoud = 5, pgRoom = 6, pgComp = 7, pgBig = 8, pgRing = 9 };
    enum Tab { tLearn = 0, tEq, tRoom, tComp, kTabCount };
    static bool eqPageOf (int p) { return p == pgEq || p == pgDyn || p == pgRing; }
    int bandsMode() { return juce::roundToInt (typed.getParam (rkn::pMbMode)); }       // 0: one band
    int eqPage();                                                            // the EQ tab's panel for the chosen node
    int pageOfTab (int t) { return t == tLearn ? pgLearn : t == tEq ? eqPage() : t == tRoom ? pgRoom : bandsMode() > 0 ? pgBands : pgComp; }
    static int tabOfPage (int p) { return p == pgLearn ? tLearn : eqPageOf (p) || p == pgLoud ? tEq : p == pgRoom ? tRoom : p == pgComp || p == pgBands ? tComp : -1; }
    int basePage() const { return getPage() == pgBig ? backPage : getPage(); }         // the page the graph belongs to (expanded: the one it was opened from)
    int tabNow() { const int t = tabOfPage (basePage()); return t >= 0 ? t : lastTab; }
    void openTab (int t);
    void goPage (int p);
    void syncPage();                                                         // what comes and goes with the page and the settings
    bool rndShared() const override { const int p = getPage(); return p == pgLearn || eqPageOf (p) || p == pgLoud; }   // RND moves a node only where the nodes are the subject
    int lastTab = 0, lastPage = -1, backPage = pgEq;

    class SpecHit; class TabKey; class Note; class MarkHit; class Knob; class NodeBox; class ThrHit; class CrossHit; struct Touch;
    void drawGraph (juce::Graphics& g, juce::Rectangle<float> r);
    void drawStatus (juce::Graphics& g, juce::Rectangle<float> r);
    juce::String statusLine();
    void drawBands (juce::Graphics& g, juce::Rectangle<float> r);
    void drawComp (juce::Graphics& g, juce::Rectangle<float> r);
    void drawLearn (juce::Graphics& g, juce::Rectangle<float> r);
    void drawSlot (juce::Graphics& g, juce::Rectangle<float> r, int h);
    void drawLoudMeter (juce::Graphics& g, juce::Rectangle<float> r);
    void drawRoom (juce::Graphics& g, juce::Rectangle<float> r);
    void drawSpeakers (juce::Graphics& g, juce::Rectangle<float> r);
    void drawThreshold (juce::Graphics& g, juce::Rectangle<float> r);
    void drawEqText (juce::Graphics& g, juce::Rectangle<float> r, bool ring);
    float xOf (juce::Rectangle<float> r, double f) const;
    float yOf (juce::Rectangle<float> r, double db) const;
    static juce::Rectangle<float> plotOf (juce::Rectangle<float> scr) { return scr.withTrimmedTop (30.0f).withTrimmedBottom (40.0f).reduced (14.0f, 0.0f); }
    static juce::Rectangle<int> graphRect() { return { 30, 72, 840, 256 }; }
    static juce::Rectangle<int> bigRect() { return { 20, 64, 860, 476 }; }
    juce::Rectangle<int> graphNow() const { return getPage() == pgBig ? bigRect() : graphRect(); }
    void buildMain (ChiselProcessor& p);
    void buildTabs();
    void buildEqPages();
    void buildComp();
    void valuesInto (float* v) { for (int i = 0; i < rkn::kNumParams; ++i) v[i] = typed.getParam (i); }
    bool bypassed() const { auto* b = proc.state->getParameter ("bypass"); return b != nullptr && b->getValue() > 0.5f; }
    juce::var prop (const char* id, juce::var def = {}) const { return typed.state->state.getProperty (id, def); }
    void setProp (const char* id, const juce::var& v) { typed.state->state.setProperty (id, v, nullptr); }

    // the strip: is it on, is it doing something now, what it says
    struct Lamp { bool on = false, working = false; juce::String says; };
    Lamp lampOf (int t);
    void flipTab (int t);
    Lamp lamp[kTabCount];
    TabKey* tabKeys[kTabCount] {};
    sk::con::Key* tabSwitch[kTabCount] {};

    // what makes a node's gain or place move
    enum Moves { mFixed = 0, mLoudness, mChase, mBoth, mMixed };
    int movesOf (int k);                                                     // of node k; k = kNodes: of all six (mMixed when they differ)
    bool canMove (int k, int m);                                             // a shelf cannot chase; a cut can do neither; a notch has no gain to react with
    void setMoves (int k, int m);
    float keptLoudness[rkn::kNodes] {};                                      // how much a node reacted before it was told to stay put or chase
    // the box beside a node (or an auto cut)
    std::unique_ptr<NodeBox> box; bool boxOpen = true, cutBox = false, dragHide = false;
    bool boxShows();
    void placeBox();
    juce::Point<float> nodeAt (juce::Rectangle<float> plot, int n);
    void channelMenu (int k);
    // the overall level EQ (the engine's Gale; "Loud EQ" until 1.31.0)
    bool loudOn() { return typed.getParam (rkn::pGale) > 0.5f; }
    bool loudView = true;                                                    // on its page: the nodes draw the LOUD curve
    bool drawsLoud() { return loudView && loudOn() && basePage() == pgLoud; }
    int gainOf (int k) { return drawsLoud() ? rkn::pGaleG0 + k : rkn::pG (k); }
    void setLoudOn (bool on);
    void fillLoud();                                                         // the loud curve starts as a copy of the quiet one (only the nodes nobody shaped)
    bool sameLoud (int k) { return std::abs (typed.getParam (rkn::pGaleG0 + k) - typed.getParam (rkn::pG (k))) < 0.05f; }
    void setGain (int k, float db);                                          // the quiet gain, and the loud one with it while they are the same
    juce::RangedAudioParameter* pairOf (int k);                              // the loud gain to move along with a quiet one (null: it has its own shape, or it is off)
    sk::con::Key* curveKey[2] {};
    int lastPreset = -99;
    sk::con::Key* galeAutoKey = nullptr; bool galeListening = false; int galeTicks = 0, galeShow = 0; std::vector<float> galeHeard;
    void galeAutoPress();
    void galeFinish();
    std::unique_ptr<juce::Component> markHit, thrHit, crossHit;
    // the auto cuts (the engine's Fix layer: Learn's helpers)
    static int pCut (int h, int k) { return rkn::pHelper0 + 3 * h + k; }     // k: 0 frequency, 1 Q, 2 the deepest cut
    bool cutUsed (int h) { return typed.getParam (pCut (h, 2)) < -0.05f; }
    int cutsUsed() { int n = 0; for (int h = 0; h < rkn::kHelpers; ++h) if (cutUsed (h)) ++n; return n; }
    void selectCut (int h) { selCut = juce::jlimit (0, rkn::kHelpers - 1, h); cutBox = true; repaint(); }
    void removeCut (int h) { typed.setParamFromUi (pCut (h, 2), 0.0f); }
    int selCut = 0;
    // LEARN: what it wrote, kept with the session (so Undo and Learn strength still work after the window was closed)
    struct Wrote { int p = 0; float before = 0.0f, wrote = 0.0f, full = 0.0f; bool scaled = false; };
    std::vector<Wrote> memo; juce::String memoText, memoNote; float memoHeard = 0.0f;
    void readMemo(); void saveMemo();
    void writeLearned (int p, float v, bool scaled);
    const Wrote* wroteFor (int p) const { for (const auto& w : memo) if (w.p == p) return &w; return nullptr; }
    bool stillLearned (int p) { const auto* w = wroteFor (p); return w != nullptr && std::abs (typed.getParam (p) - w->wrote) < 0.06f; }
    bool nodeFromLearn (int k) { const auto* w = wroteFor (rkn::pG (k)); return w != nullptr && std::abs (w->full) > 0.05f && stillLearned (rkn::pG (k)) && stillLearned (rkn::pF (k)); }
    void applyStrength();                                                    // Learn strength, live: what Learn found times the strength; a value moved by hand is left alone
    void learnPress (int which);                                             // 0 the left key (Listen, or the reference), 1 the right one (Apply, or match to it)
    void learnApply (const rkn::Fit& fit, bool copy, bool match);
    void learnUndo();
    float lastAmt = -1.0f;
    rkn::Learner learner, reference; bool learning = false, matching = false, haveRef = false; juce::String learnNote;
    // MAKE ROOM
    void roomMenu();
    void nameEdit();
    juce::String roomNames();                                                // "VOCAL", "VOCAL + 1", or empty
    std::unique_ptr<juce::TextEditor> nameBox; sk::con::Key* roomKey = nullptr; sk::con::Key* nameKey = nullptr;
    // 1.31.0: right-click menus, adding a node, a node's switch and its band alone
    void typeMenu (int n);
    bool nodeOn (int k) { return typed.getParam (rkn::pOn (k)) > 0.5f; }
    int hearing() { return juce::roundToInt (typed.getParam (rkn::pHear)); }          // 0, or the node heard alone + 1
    bool nodeFlat (int k);                                                   // it does nothing: flat, not dynamic, not chasing
    void nodeMenu (int n);
    void cutMenu (int h);
    void addNodeAt (double f, double db);
    void detectorMenu();
    void ceilMenu();
    void viewMenu();
    void slopeMenu (int param, juce::Component* at);
    sk::con::Key* hearsKey = nullptr; sk::con::Key* ceilKey = nullptr;
    juce::String flash; int flashTicks = 0;                                  // a short message on the status line
    // the numbers of what is under the mouse, on the graph, and typing a value
    int hover = -1;                                                          // a node, 100 + an auto cut, or -1
    void drawReadout (juce::Graphics& g, juce::Rectangle<float> r);
    struct Later : juce::Timer { std::function<void()> go; void timerCallback() override { stopTimer(); if (go) go(); } };
    Later later;                                                             // a click on a value waits to see whether it is a double-click
    std::unique_ptr<juce::TextEditor> valueBox;
    void typeValue (int param, juce::Rectangle<int> b);
    std::function<void (bool)> valueDone;                                    // closes the box (true: takes what was typed); a click elsewhere calls it
    void closeValue (bool keep) { if (valueBox != nullptr && valueDone) valueDone (keep); }
    bool heardKept = false;                                                  // Learn was stopped: APPLY still uses what it heard
    void selectNode (int k) { sel = juce::jlimit (0, rkn::kNodes, k); cutBox = false; repaint(); }
    // UNDO and REDO: the settings as they were, step by step (kept by the processor's engine, so closing the window keeps them)
    std::vector<float> settingsNow();
    void historyTick();
    void historyStep (int by);
    bool canUndo(); bool canRedo();
    void abSwitched() override;
    std::vector<float> seen; int stillTicks = 0; bool touched = false; int idleTicks = 0;
    std::unique_ptr<Touch> touch;

    sk::con::Key* cycleKey (int param, juce::Rectangle<int> b);
    std::vector<std::pair<sk::con::Key*, int>> cycles;
    Note* note (juce::Rectangle<int> b, float font, std::function<juce::String()> text, bool dim = false, juce::Justification just = juce::Justification::topLeft);
    std::vector<std::unique_ptr<Note>> notes;
    std::vector<std::unique_ptr<juce::Component>> extra;                     // the invisible stand-ins RND moves for the box's knobs

    ChiselProcessor& typed;
    rkn::Multi::View view {};
    bool haveView = false;
    int sel = 2, selBand = 0;
    sk::con::Screen* specScreen = nullptr;
    sk::con::Screen* compScreen = nullptr;
    std::unique_ptr<juce::Component> specHit, bigHit;
    sk::con::Key* nodeKeys[rkn::kNodes + 1] {};                              // the six, and ALL NODES
    sk::con::Key* learnKeys[2] {};
    sk::con::Key* viewKey = nullptr; sk::con::Key* expandKey = nullptr; bool surround();
    sk::con::Key* speakKey = nullptr; sk::con::Key* levelKeys[3] {}; sk::con::Key* slopeKeys[3][2] {};
    sk::con::Key* lookKeys[2] {}; sk::con::Key* orderKeys[2] {}; sk::con::Key* autoBandKey = nullptr; sk::con::Key* soloKey = nullptr;
    sk::con::Key* compSetKey = nullptr; sk::con::Key* followKey = nullptr; sk::con::Key* cutsKey = nullptr; sk::con::Key* liveKey = nullptr;
    static constexpr int kTrail = 48;
    std::array<std::vector<juce::Point<float>>, rkn::kNodes> trail;           // where each chasing node has been (frequency, gain), the last 1.6 s
    friend class SpecHit;
};
