#pragma once

// Conflagration's window: the family's Rite frame (title, preset bar, settings drawer, help, credit line, scaling), wide, with a patch
// canvas in the middle: module cards joined by fuses.
//   ADD opens a sidebar with a picture of every module: drag one into the canvas (or click it to add it at the middle).
//   FUSES opens the matrix: every output down the side, every input along the top, a dot where a fuse runs, its size and sign the amount.
//   SLOTS gives the dial you touched last to a host automation Slot. FIT fits the patch in the window.
//   On the canvas: drag from a jack to a jack to burn a fuse; drop on empty space to add a module that fits; right-click or double-click a
//   fuse to remove it; scroll over a fuse to change its amount (it can be negative); drag a card by its head; turn a dial by dragging it
//   (double-click resets it); double-click a Morse card to type its word; drag empty space to pan; scroll to zoom. Hover for what things do.

#include <thread>
#include "ConflagrationProcessor.h"
#include "ConflagrationMatchUI.h"
#include "ConflagrationFlame.h"
#include "SkRite.h"
#include "ConflagrationLayout.h"
#include "ConflagrationGenerator.h"
#include "ConflagrationViews.h"
#include <atomic>
#include <map>
#include <set>

//==============================================================================
// the family's look for menus, message boxes and their buttons
class ConflagrationLnf : public sk::rite::LookAndFeel
{
public:
    ConflagrationLnf();
    juce::Font getPopupMenuFont() override;
    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive, bool isHighlighted, bool isTicked, bool hasSubMenu,
                            const juce::String& text, const juce::String& shortcutKeyText, const juce::Drawable* icon, const juce::Colour* textColour) override;
    void drawPopupMenuSectionHeader (juce::Graphics&, const juce::Rectangle<int>& area, const juce::String& sectionName) override;
    void getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardMenuItemHeight, int& idealWidth, int& idealHeight) override;
    void drawAlertBox (juce::Graphics&, juce::AlertWindow&, const juce::Rectangle<int>& textArea, juce::TextLayout&) override;
    juce::Font getAlertWindowTitleFont() override;
    juce::Font getAlertWindowMessageFont() override;
    juce::Font getAlertWindowFont() override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool isHighlighted, bool isDown) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool isHighlighted, bool isDown) override;
    void fillTextEditorBackground (juce::Graphics&, int width, int height, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int width, int height, juce::TextEditor&) override;
};

//==============================================================================
class PatchCanvas : public juce::Component, public juce::TooltipClient, private juce::Timer
{
public:
    PatchCanvas (cfl::Graph& g, ConflagrationLnf& look);
    ~PatchCanvas() override;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;
    juce::String getTooltip() override;

    void addAtMiddle (const std::string& type);
    void dropModule (const std::string& type, juce::Point<int> localPos);
    void slotMenu (juce::Component* anchor);
    void fit();
    void tidy();                                               // the autolayout: no card over another, no cord across a card
    void copyPatch();
    void pastePatch();
    void clearPatch();
    void undo();
    void redo();
    void duplicateSelected();                                  // a copy of the selected card, with its dials and text (no cables)
    void copySelected();                                       // the selected card to the clipboard
    void pasteCard (bool atMouse);                             // a card from the clipboard
    bool loadPatchText (const std::string& text);              // a whole patch (a user preset)
    // Roll and Breed: built on a worker thread (ConflagrationGenerator.h), then loaded here in one step (Ctrl+Z takes it back); locked cards stay
    void roll (cfl::gen::Style style, int size, unsigned seed);            // seed 0: a new one
    void rollAgain() { roll (rollStyle, rollSize, 0); }
    void breedWith (int presetIndex, const std::string& otherText);        // the patch now, crossed with a preset (index) or a text
    void toggleLock (int id);
    void unlockAll() { locks.clear(); repaint(); }
    bool isLocked (int id) const { auto it = locks.find (id); return it != locks.end() && info (id) != nullptr && info (id)->type == it->second; }
    int lockCount() const { int n = 0; for (const auto& kv : locks) if (isLocked (kv.first)) ++n; return n; }
    cfl::gen::Style rollStyle = cfl::gen::Style::Fx; int rollSize = 9;
    std::string patchText() const { return graph.saveText(); }
    void notify (const juce::String& s) { say (s); }
    bool canUndo() const { return graph.canUndo(); }
    bool canRedo() const { return graph.canRedo(); }
    juce::String statusText() const;
    // Kindle: dials are dragged to where the fire takes them, and Mix and Output can be sent somewhere too
    void setKindle (bool on);
    bool kindling() const { return kindle; }
    void fireEdited() { relevel(); }
    void openDialMenu (int id, int k, juce::Point<int> screen) { refreshInfo(); dialMenu (id, k, screen); }
    void refreshNow() { refreshInfo(); }
    std::function<void()> kindleChanged;
    std::function<float (int)> restOf;                        // a host parameter as it is set (Mix, Output)
    int moduleCount() const { return graph.moduleCount(); }
    int fuseCount() const { return (int) graph.allFuses().size(); }
    int latency() const { return graph.latency(); }

private:
    struct Info { std::string type, title; std::vector<cfl::ParamDef> params; };
    struct JackHit { int m = -1, port = -1; bool isOut = false; };
    enum class Drag { none, pan, card, knob, fuse, widget, rope, kindle, chip };

    void timerCallback() override;
    void refreshInfo();
    const Info* info (int id) const { auto it = infos.find (id); return it == infos.end() ? nullptr : &it->second; }

    // geometry (world coordinates)
    cfl::lay::Dims dimsOf (int id) const;
    static juce::Rectangle<float> buttonRect (juce::Rectangle<float> card, int i);        // the four small buttons in a card's head: help, collapse, power, remove
    int hitButton (juce::Point<float> w, int& id) const;                                 // -1, or 0..3 and the card
    void drawButtons (juce::Graphics&, int id, juce::Rectangle<float> card);
    void drawScreen (juce::Graphics&, int id, juce::Rectangle<float> box, juce::Colour tint);
    void showHelp (int id);
    void snapCard (int id, float& x, float& y, bool free);                               // grid and alignment with the other cards, with guide lines
    float cardHeight (int id) const;
    juce::Rectangle<float> cardRect (int id) const;
    juce::Point<float> jackPos (int id, int port, bool isOut) const;
    juce::Point<float> knobPos (int id, int k) const;
    juce::Point<float> paramJackPos (int id, int k) const;     // the small jack by a dial: patch anything into it
    juce::Point<float> toWorld (juce::Point<float> screen) const { return { (screen.x - view.x) / view.s, (screen.y - view.y) / view.s }; }
    static void bezier (juce::Point<float> a, juce::Point<float> b, juce::Point<float>& c1, juce::Point<float>& c2, float sway = 0.0f);   // sway: how far the middle is pushed sideways (a swung cord)
    static juce::Point<float> bezierAt (juce::Point<float> a, juce::Point<float> c1, juce::Point<float> c2, juce::Point<float> b, float t);
    JackHit hitJack (juce::Point<float> w) const;
    bool hitKnob (juce::Point<float> w, int& m, int& k) const;
    int hitCard (juce::Point<float> w, bool& inHeader) const;
    int hitFuse (juce::Point<float> w) const;
    // the two modules with something to draw on: Runes (a grid of steps) and Sigil (a curve)
    static float widgetHeight (const std::string& type) { return cfl::lay::widgetHeight (type); }
    juce::Rectangle<float> widgetRect (int id) const;
    bool hitWidget (juce::Point<float> w, int& id) const;
    void drawWidget (juce::Graphics&, int id);
    void widgetDown (int id, juce::Point<float> world, bool right);
    void widgetDrag (juce::Point<float> world);
    void widgetUp();

    // drawing
    void drawCard (juce::Graphics&, int id);
    void drawCompact (juce::Graphics&, int id);
    void drawDial (juce::Graphics&, juce::Point<float> c, float norm, const juce::String& value, const juce::String& label, bool hot, bool lit, bool choice, float tick, float curNorm, bool patched) const;
    void drawDialName (juce::Graphics& g, juce::Point<float> c, const juce::String& label, bool hot) const;
    void drawPlate (juce::Graphics& g, int id, juce::Rectangle<float> r, float c) const;
    void drawFireOn (juce::Graphics& g, int from, int to, juce::Point<float> a, juce::Point<float> b, float sway) const;
    juce::Colour dialTint { 0xffe8683f };                       // the family colour of the card being drawn
    void drawToggle (juce::Graphics&, juce::Point<float> c, bool on, const juce::String& word, const juce::String& label, bool hot, float tick) const;
    void drawScope (juce::Graphics&, int id, juce::Rectangle<float> box);
    void drawJack (juce::Graphics&, juce::Point<float> c, cfl::Sig t, bool used, int state, bool hot, float sc = 1.0f) const;   // state: 0 normal, 1 a place the fuse can go, 2 not
    void drawSignalBar (juce::Graphics&, juce::Point<float> jack, bool isOut, float v) const;
    void drawCord (juce::Graphics&, juce::Point<float> a, juce::Point<float> b, cfl::Sig t, float value, float energy, bool live, bool hot, double now, int seed, float sway = 0.0f) const;
    static juce::Colour sigColour (cfl::Sig t);

    // actions
    void say (const juce::String& s) { toast = s; toastUntil = juce::Time::getMillisecondCounterHiRes() + 4500.0; repaint(); }
    void tryConnect (const JackHit& from, const JackHit& to);
    void dropMenu (juce::Point<float> screen, const JackHit& from);
    void editText (int id);
    int addModuleAt (const std::string& type, juce::Point<float> world);
    juce::String portName (int id, int port, bool isOut) const;
    juce::PopupMenu::Options menuOptions() const;

    cfl::Graph& graph;
    ConflagrationLnf& lnf;
    std::map<int, Info> infos;
    int infoVersion = -1;
    std::vector<int> z;                                      // back to front

    struct ViewT { float x = 24.0f, y = 24.0f, s = 1.0f; } view;
    Drag drag = Drag::none;
    int dragM = -1, dragK = -1, selected = -1, lastM = -1, lastK = -1, hoverFuse = -1;
    JackHit hoverJack;
    struct BtnHit { int id = -1, i = -1; } hoverBtn;
    std::vector<juce::Line<float>> guides;                    // the lines a card being dragged has snapped to
    float dragVal0 = 0.0f;
    juce::Point<float> dragScreen0, dragWorld0, viewAt0, cardAt0, mouseNow;
    JackHit fuseFrom;
    cfl::Sig fuseType = cfl::Sig::Audio;
    bool didDrag = false;
    int wCh = -1, wStep = -1, wLast = -1; bool wMoved = false;
    struct Tick { juce::String text; double at = -10.0; };
    std::map<int, Tick> ticks;                               // a dial's number just changed: the hop and the ring (SkAnim.h)
    std::vector<float> scopeBuf = std::vector<float> (1024);
    // a cord is a spring: let go of a dragged one and it swings back; the swing is what the Swing setting turns into sound
    struct Rope { float x = 0.0f, v = 0.0f, target = 0.0f; bool held = false; };
    std::map<int, Rope> ropes;                            // by target module * 32 + input; x is how far the middle is off its rest place, in world units
    std::map<int, std::string> locks;                     // locked cards (id -> type, so a new patch's card with the same number is not locked)
    std::atomic<bool> rolling { false }, rollStop { false };
    std::thread roller;      // Roll and Breed work here; the window waits for it when it closes (a loose thread could outlive the plugin)
    void applyRolled (const cfl::gen::Report& r, const juce::String& what);
    void drawLock (juce::Graphics&, juce::Point<float> at) const;
    int heldRope = -1; juce::Point<float> ropeMid, ropeNormal;
    static constexpr float kMaxSway = 110.0f;
    void stepRopes();
    float swayOf (int tm, int tp) const { auto it = ropes.find (tm * 32 + tp); return it == ropes.end() ? 0.0f : it->second.x; }
    void swingMenu (int fuseIndex, juce::Point<float> screen);
    std::map<int, float> scopeGain, cordLevel;            // smoothed over frames, so the scopes and the cords do not flicker
    juce::String jackTooltip (const JackHit& jh) const;
    std::string listDialsOf (int id) const { std::string d; if (auto* in = info (id)) for (size_t k = 0; k < in->params.size(); ++k) d += std::string (k ? ", " : "") + in->params[k].name; return d; }

    juce::String toast;
    double toastUntil = 0.0;

    bool kindle = false; int chip = -1;
    static juce::Rectangle<float> chipRect (int i) { return { 18.0f + (float) i * 226.0f, 16.0f, 216.0f, 28.0f }; }   // 0: Mix, 1: Output (on the canvas, not in the patch)
    void drawKindle (juce::Graphics&, int id, int k, juce::Point<float> c) const;
    void drawChips (juce::Graphics&) const;
    juce::String fireWords (int id, int k) const;
    void dialMenu (int id, int k, juce::Point<int> screen);
    // after the fire's places change, the patch's loudness is measured again on a worker thread
    void relevel() { if (graph.getTrim() != cfl::Graph::Trim {}) { levelAt = juce::Time::getMillisecondCounterHiRes() + 700.0; levelTries = 0; } }
    void stepLevel();
    std::thread leveller; std::atomic<bool> levelDone { false }, levelStop { false }; bool levelling = false; int levelTries = 0; double levelAt = 0.0;
    std::string levelText; cfl::Graph::Trim levelResult {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PatchCanvas)
};

//==============================================================================
// every module as a picture and a few words; drag one into the canvas
class Sidebar : public juce::Component
{
public:
    Sidebar();
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    std::function<void (const std::string&, juce::Point<int>)> onDrag, onDrop;   // the module, the pointer on screen
    std::function<void (const std::string&)> onPick;                              // a click: add it at the middle

private:
    int cardAt (juce::Point<int> p) const;
    static constexpr int kCard = 96;
    int scroll = 0, hover = -1, down = -1;
    bool dragging = false;
};

//==============================================================================
// the picture that follows the pointer while a module is dragged out of the sidebar
class DragGhost : public juce::Component
{
public:
    DragGhost() { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;
    std::string type;
};

//==============================================================================
// the fuse matrix: every output down the side, every input along the top; a dot where a fuse runs
class MatrixPanel : public juce::Component
{
public:
    MatrixPanel (cfl::Graph& g, ConflagrationLnf& look);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void visibilityChanged() override { if (isVisible()) { grabKeyboardFocus(); repaint(); } }
    std::function<void()> onClose;

private:
    struct Ref { int m, p; };
    void rebuild();
    juce::Rectangle<int> gridArea() const;
    bool cellAt (juce::Point<int> p, int& row, int& col) const;
    void toggle (int row, int col);
    void setAmount (int row, int col, float a);
    juce::Rectangle<int> closeRect() const { return { getWidth() - 40, 10, 26, 26 }; }

    cfl::Graph& graph;
    ConflagrationLnf& lnf;
    std::vector<Ref> outs, ins;                                // rows: outputs; columns: inputs
    std::map<int, std::string> titles;
    int version = -1, scrollX = 0, scrollY = 0, curRow = 0, curCol = 0, hoverRow = -1, hoverCol = -1;
    bool dragging = false; float dragAmount0 = 0.0f; juce::Point<int> dragFrom;
    static constexpr int kCell = 22, kRowHead = 176, kColHead = 136, kTop = 44, kBottom = 34;
};

//==============================================================================
class ConflagrationEditor : public sk::rite::Editor
{
public:
    explicit ConflagrationEditor (ConflagrationProcessor& p);
    ~ConflagrationEditor() override;
    void resized() override;
    void paint (juce::Graphics& g) override;

private:
    void status (juce::String& s) override;
    void footer (juce::String& left, juce::String& right) override;
    void tick() override;
    void myPresetsMenu();
    void moreMenu();
    void showMatrix (bool show);
    void savePresetDialog();
    void rollMenu();
    void seedDialog();
    juce::File userDir() const;
    void showGhost (const std::string& type, juce::Point<int> screen);
    void endDrag (const std::string& type, juce::Point<int> screen);

    ConflagrationProcessor& typed;
    ConflagrationLnf lnf;
    PatchCanvas canvas;
    Sidebar sidebar;
    MatrixPanel matrix;
    DragGhost ghost;
    bool sidebarOpen = false;
    std::unique_ptr<MatchStrip> match;
    ViewHost viewHost; std::unique_ptr<TimingPanel> timingView; std::unique_ptr<RackPanel> rackView;
    int viewNow = 0;                                           // 0 the patch, 1 timing, 2 the rack
    void showView (int v);
    sk::rite::RiteButton* addB = nullptr; sk::rite::RiteButton* fitB = nullptr; sk::rite::RiteButton* moreB = nullptr; sk::rite::RiteButton* lookB = nullptr; sk::rite::RiteButton* kindleB = nullptr;
    sk::rite::RiteButton* undoB = nullptr; sk::rite::RiteButton* redoB = nullptr; sk::rite::RiteButton* rollB = nullptr;
    int shownPreset = -2;
};
