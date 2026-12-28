#pragma once

#include "ChiselProcessor.h"
#include "ChiselLearn.h"
#include "SkConsole.h"
#include "SkRite.h"
#include <atomic>

// Chisel's window (1.29.0, "see everything that acts on the sound"). The graph shows the EQ as it is set (dashed) and the EQ right now (white), with all that
// makes the difference on it: the six nodes, the auto cuts Learn placed (A1 to A8), the Loud EQ and Make room. Under it a strip of six tabs, one for each thing
// that can change the sound (Learn, EQ, Auto cuts, Loud EQ, Make room, Comp), with its switch and what it does now; the panel below holds the tab that is open.
class ChiselConsole : public sk::con::Console
{
public:
    explicit ChiselConsole (ChiselProcessor& p);
    ~ChiselConsole() override;
    static constexpr int kW = 900, kH = 624;

    void tick() override;
    void levels (float& level, bool& clipped) override { level = haveView ? juce::jmax (view.inLevel, view.outLevel) : 0.0f; clipped = haveView && view.outLevel >= 0.98f; }

private:
    // the pages of the console: the six tabs share the graph (Console::tabPages), each has its own plate
    enum Page { pgLearn = 0, pgExtras = 1, pgBands = 2, pgEq = 3, pgAuto = 4, pgLoud = 5, pgRoom = 6, pgComp = 7, pgBig = 8 };
    enum Tab { tLearn = 0, tEq, tAuto, tLoud, tRoom, tComp, kTabCount };
    static int pageOfTab (int t) { static const int p[kTabCount] = { pgLearn, pgEq, pgAuto, pgLoud, pgRoom, pgComp }; return p[juce::jlimit (0, kTabCount - 1, t)]; }
    int tabOfPage (int p) const { for (int t = 0; t < kTabCount; ++t) if (pageOfTab (t) == p) return t; return -1; }
    int tabNow() { const int t = tabOfPage (getPage()); return t >= 0 ? t : lastTab; }                                                      // the tab the graph belongs to (expanded: the one it was opened from)
    void openTab (int t);
    bool rndShared() const override { return getPage() == pgLearn || getPage() == pgEq || getPage() == pgLoud; }                            // RND moves the nodes only where the nodes are the subject
    int lastTab = 0, lastPage = -1;

    class SpecHit; class TabKey; class Note; class MarkHit;
    void drawGraph (juce::Graphics& g, juce::Rectangle<float> r);
    juce::String statusLine();
    void drawBands (juce::Graphics& g, juce::Rectangle<float> r);
    void drawComp (juce::Graphics& g, juce::Rectangle<float> r);
    void drawLearn (juce::Graphics& g, juce::Rectangle<float> r);
    void drawSlot (juce::Graphics& g, juce::Rectangle<float> r, int h);
    void drawLoudMeter (juce::Graphics& g, juce::Rectangle<float> r);
    void drawRoom (juce::Graphics& g, juce::Rectangle<float> r);
    void drawSpeakers (juce::Graphics& g, juce::Rectangle<float> r);
    float xOf (juce::Rectangle<float> r, double f) const;
    float yOf (juce::Rectangle<float> r, double db) const;
    static juce::Rectangle<float> plotOf (juce::Rectangle<float> scr) { return scr.withTrimmedTop (28.0f).withTrimmedBottom (34.0f).reduced (14.0f, 0.0f); }
    void buildMain (ChiselProcessor& p);
    void buildTabs();
    void buildExtras();
    void buildBands();
    void valuesInto (float* v) { for (int i = 0; i < rkn::kNumParams; ++i) v[i] = typed.getParam (i); }
    bool bypassed() const { auto* b = proc.state->getParameter ("bypass"); return b != nullptr && b->getValue() > 0.5f; }
    juce::var prop (const char* id, juce::var def = {}) const { return typed.state->state.getProperty (id, def); }
    void setProp (const char* id, const juce::var& v) { typed.state->state.setProperty (id, v, nullptr); }

    // the strip: is it on, is it doing something now, what it says
    struct Lamp { bool on = false, working = false; juce::String says; float bar = -1.0f; };
    Lamp lampOf (int t);
    void flipTab (int t);
    Lamp lamp[kTabCount];
    TabKey* tabKeys[kTabCount] {};
    sk::con::Key* tabSwitch[kTabCount] {};

    // MOVES: what makes a node's gain or place move
    enum Moves { mFixed = 0, mLoudness, mChase, mBoth, mMixed };
    int movesOf (int k);                                                     // of node k; k = kNodes: of all six (mMixed when they differ)
    bool canMove (int k, int m);                                             // a shelf cannot chase; a cut can do neither; a notch has no gain to react with
    void setMoves (int k, int m);
    juce::String movesNote();
    float keptLoudness[rkn::kNodes] {};                                      // how much a node reacted before it was told to stay put or chase
    // LOUD EQ (the engine's Gale)
    bool loudOn() { return typed.getParam (rkn::pGale) > 0.5f; }
    bool loudView = true;                                                    // on the Loud EQ tab: the nodes draw the LOUD curve
    bool drawsLoud() { return loudView && loudOn() && tabNow() == tLoud; }
    int gainOf (int k) { return drawsLoud() ? rkn::pGaleG0 + k : rkn::pG (k); }
    void setLoudOn (bool on);
    void fillLoud();                                                         // the loud curve starts as a copy of the quiet one (only the nodes nobody shaped)
    bool sameLoud (int k) { return std::abs (typed.getParam (rkn::pGaleG0 + k) - typed.getParam (rkn::pG (k))) < 0.05f; }
    void setGain (int k, float db);                                          // the quiet gain, and the loud one with it while they are the same
    juce::RangedAudioParameter* pairOf (int k);                              // the loud gain to move along with a quiet one (null: it has its own shape, or the Loud EQ is off)
    sk::con::Key* curveKey[2] {};
    juce::RangedAudioParameter* gainPair = nullptr; int lastPreset = -99;
    sk::con::Key* galeAutoKey = nullptr; bool galeListening = false; int galeTicks = 0, galeShow = 0; std::vector<float> galeHeard;
    void galeAutoPress();
    void galeFinish();
    std::unique_ptr<juce::Component> markHit;
    // the auto cuts (the engine's Fix layer: Learn's helpers)
    static int pCut (int h, int k) { return rkn::pHelper0 + 3 * h + k; }     // k: 0 frequency, 1 Q, 2 the deepest cut
    bool cutUsed (int h) { return typed.getParam (pCut (h, 2)) < -0.05f; }
    int cutsUsed() { int n = 0; for (int h = 0; h < rkn::kHelpers; ++h) if (cutUsed (h)) ++n; return n; }
    void selectCut (int h) { selCut = juce::jlimit (0, rkn::kHelpers - 1, h); repaint(); }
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

    void typeMenu (int n);
    void selectNode (int k) { sel = juce::jlimit (0, rkn::kNodes, k); repaint(); }
    sk::con::Key* cycleKey (int param, juce::Rectangle<int> b);
    std::vector<std::pair<sk::con::Key*, int>> cycles;
    Note* note (juce::Rectangle<int> b, float font, std::function<juce::String()> text, bool dim = false);
    std::vector<std::unique_ptr<Note>> notes;
    std::vector<std::pair<sk::con::GlassHit*, int>> nodeCells; int tipState = -1;
    void refreshTips();

    ChiselProcessor& typed;
    rkn::Multi::View view {};
    bool haveView = false;
    int sel = 2;
    sk::con::Screen* specScreen = nullptr;
    sk::con::Screen* compScreen = nullptr;
    std::unique_ptr<juce::Component> specHit, bigHit;
    sk::con::Key* nodeKeys[rkn::kNodes] {};
    sk::con::Key* learnKeys[2] {};
    static constexpr int kTrail = 48;
    std::array<std::vector<juce::Point<float>>, rkn::kNodes> trail;           // where each chasing node has been (frequency, gain), the last 1.6 s
    friend class SpecHit;
};
