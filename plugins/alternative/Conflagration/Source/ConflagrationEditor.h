#pragma once

// The Pyre: Conflagration's window. A canvas of module cards joined by fuses (the approved browser prototype, in JUCE).
//   drag from a jack to a jack to burn a fuse; drop on empty space to add a module that fits; right-click or double-click a fuse to remove it;
//   drag a card by its header; turn a dial by dragging it (double-click resets it); drag empty space to pan, scroll to zoom.
// The buttons at the top are the keyboard route: ADD, PATCHES, FUSES (list, remove, connect), SLOTS, FIT.

#include "ConflagrationProcessor.h"
#include <map>

class ConflagrationEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ConflagrationEditor (ConflagrationProcessor& p);
    ~ConflagrationEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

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
    juce::Path fusePath (juce::Point<float> a, juce::Point<float> b) const;
    JackHit hitJack (juce::Point<float> w) const;
    bool hitKnob (juce::Point<float> w, int& m, int& k) const;
    int hitCard (juce::Point<float> w, bool& inHeader) const;
    int hitFuse (juce::Point<float> w) const;

    // drawing
    void drawJack (juce::Graphics&, juce::Point<float> c, cfl::Sig t, bool used, int state) const;   // state: 0 normal, 1 a place the fuse can go, 2 not
    void drawCard (juce::Graphics&, int id);
    static juce::Colour sigColour (cfl::Sig t);

    // actions
    void say (const juce::String& s) { toast = s; toastUntil = juce::Time::getMillisecondCounterHiRes() + 4500.0; repaint(); }
    void tryConnect (const JackHit& from, const JackHit& to);
    void dropMenu (juce::Point<float> screen, const JackHit& from);
    void addMenu();
    void patchMenu();
    void fuseMenu();
    void slotMenu();
    void editText (int id);
    void fit();
    int addModuleAt (const std::string& type, juce::Point<float> world);
    juce::String portName (int id, int port, bool isOut) const;

    ConflagrationProcessor& proc;
    cfl::Graph& graph;
    std::map<int, Info> infos;
    int infoVersion = -1;
    std::vector<int> z;                                      // back to front

    struct ViewT { float x = 24.0f, y = 56.0f, s = 1.0f; } view;
    Drag drag = Drag::none;
    int dragM = -1, dragK = -1, selected = -1, lastM = -1, lastK = -1;
    float dragVal0 = 0.0f;
    juce::Point<float> dragScreen0, dragWorld0, viewAt0, cardAt0, mouseNow;
    JackHit fuseFrom;
    cfl::Sig fuseType = cfl::Sig::Audio;
    bool didDrag = false;

    juce::String toast;
    double toastUntil = 0.0;

    juce::TextButton addButton { "ADD" }, patchButton { "PATCHES" }, fuseButton { "FUSES" }, slotButton { "SLOTS" }, fitButton { "FIT" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ConflagrationEditor)
};
