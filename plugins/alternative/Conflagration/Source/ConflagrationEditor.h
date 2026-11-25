#pragma once

// Conflagration's window: the family's Rite frame (title, preset bar, settings drawer, help, credit line, scaling), wide, with a patch
// canvas in the middle: module cards joined by fuses.
//   drag from a jack to a jack to burn a fuse; drop on empty space to add a module that fits; right-click or double-click a fuse to remove it;
//   drag a card by its header; turn a dial by dragging it (double-click resets it); drag empty space to pan, scroll to zoom.
// The buttons under the canvas are the keyboard route: ADD, PATCHES, FUSES (list, remove, connect), SLOTS, FIT.

#include "ConflagrationProcessor.h"
#include "SkRite.h"
#include <map>

//==============================================================================
class PatchCanvas : public juce::Component, private juce::Timer
{
public:
    explicit PatchCanvas (cfl::Graph& g);
    ~PatchCanvas() override;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

    void addMenu (juce::Component* anchor);
    void patchMenu (juce::Component* anchor);
    void fuseMenu (juce::Component* anchor);
    void slotMenu (juce::Component* anchor);
    void fit();
    void copyPatch();
    void pastePatch();
    void clearPatch();
    juce::String statusText() const;
    int moduleCount() const { return graph.moduleCount(); }
    int fuseCount() const { return (int) graph.allFuses().size(); }
    int latency() const { return graph.latency(); }

private:
    struct Info { std::string type, title; std::vector<cfl::ParamDef> params; };
    struct JackHit { int m = -1, port = -1; bool isOut = false; };
    enum class Drag { none, pan, card, knob, fuse };

    void timerCallback() override;
    void refreshInfo();
    const Info* info (int id) const { auto it = infos.find (id); return it == infos.end() ? nullptr : &it->second; }

    // geometry (world coordinates)
    float cardHeight (int id) const;
    juce::Rectangle<float> cardRect (int id) const;
    juce::Point<float> jackPos (int id, int port, bool isOut) const;
    juce::Point<float> knobPos (int id, int k) const;
    juce::Point<float> toWorld (juce::Point<float> screen) const { return { (screen.x - view.x) / view.s, (screen.y - view.y) / view.s }; }
    static void bezier (juce::Point<float> a, juce::Point<float> b, juce::Point<float>& c1, juce::Point<float>& c2);
    static juce::Point<float> bezierAt (juce::Point<float> a, juce::Point<float> c1, juce::Point<float> c2, juce::Point<float> b, float t);
    juce::Path fusePath (juce::Point<float> a, juce::Point<float> b) const;
    JackHit hitJack (juce::Point<float> w) const;
    bool hitKnob (juce::Point<float> w, int& m, int& k) const;
    int hitCard (juce::Point<float> w, bool& inHeader) const;
    int hitFuse (juce::Point<float> w) const;

    // drawing
    void drawCard (juce::Graphics&, int id);
    void drawDial (juce::Graphics&, juce::Point<float> c, float norm, const juce::String& value, const juce::String& label, bool hot, bool lit) const;
    void drawJack (juce::Graphics&, juce::Point<float> c, cfl::Sig t, bool used, int state, bool hot) const;   // state: 0 normal, 1 a place the fuse can go, 2 not
    void drawCord (juce::Graphics&, juce::Point<float> a, juce::Point<float> b, cfl::Sig t, bool live, bool hot, double now, int seed) const;
    static juce::Colour sigColour (cfl::Sig t);

    // actions
    void say (const juce::String& s) { toast = s; toastUntil = juce::Time::getMillisecondCounterHiRes() + 4500.0; repaint(); }
    void tryConnect (const JackHit& from, const JackHit& to);
    void dropMenu (juce::Point<float> screen, const JackHit& from);
    void editText (int id);
    int addModuleAt (const std::string& type, juce::Point<float> world);
    juce::String portName (int id, int port, bool isOut) const;

    cfl::Graph& graph;
    std::map<int, Info> infos;
    int infoVersion = -1;
    std::vector<int> z;                                      // back to front

    struct ViewT { float x = 24.0f, y = 24.0f, s = 1.0f; } view;
    Drag drag = Drag::none;
    int dragM = -1, dragK = -1, selected = -1, lastM = -1, lastK = -1, hoverFuse = -1;
    JackHit hoverJack;
    float dragVal0 = 0.0f;
    juce::Point<float> dragScreen0, dragWorld0, viewAt0, cardAt0, mouseNow;
    JackHit fuseFrom;
    cfl::Sig fuseType = cfl::Sig::Audio;
    bool didDrag = false;

    juce::String toast;
    double toastUntil = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PatchCanvas)
};

//==============================================================================
class ConflagrationEditor : public sk::rite::Editor
{
public:
    explicit ConflagrationEditor (ConflagrationProcessor& p);
    void resized() override;

private:
    void status (juce::String& s) override;
    void footer (juce::String& left, juce::String& right) override;

    ConflagrationProcessor& typed;
    PatchCanvas canvas;
};
