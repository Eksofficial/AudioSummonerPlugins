#pragma once

#include "ScourProcessor.h"
#include "SkRite2.h"
#include <functional>
#include <vector>

// Scour's window (0.3.0, a Rite 2.0): the screen holds the chain (nine nodes in the order they run; click one to pick it, drag it to run it earlier or later) over the
// spectrum (in, out, what each spectral module takes in its colour, the print dashed, the hum's harmonics). The switch picks a module,
// and the controls follow it: On, Delta, Bypass | its two settings, then Ghost, Remove (larger) and one more of its own as the Rite's dials.
// Ghost Out is a cell, Learn is the pill (Denoise's print, or the hum on Crackle & Hum; not there for the others), Morph and Output are the rows at the foot. The gear holds the smoothing and the hum's fine tuning.
// Drop a sound on the window: its spectrum becomes Denoise's print (Noise Print: Dropped).
class ScourStage : public juce::Component
{
public:
    explicit ScourStage (ScourProcessor& p) : typed (p) {}
    void paint (juce::Graphics& g) override;
    bool hitTest (int x, int y) override { juce::ignoreUnused (x); return y < kChainH + 22; }   // the chain and the chips take clicks
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    void glide();                              // the nodes move to their places (30 times a second)
    scr::Dsp::View view {};
    bool haveView = false;
    int selected = 0, viewMode = 0;   // 0 spectrum, 1 what changed
    std::function<void (int)> onPick;
    std::function<void (const scr::Chain&)> onOrder;   // a node was dropped in another place
    juce::String msg; int msgTicks = 0;
    static constexpr int kChainH = 58;

private:
    void chain (juce::Graphics& g, juce::Rectangle<float> r);
    void spectrum (juce::Graphics& g, juce::Rectangle<float> r);
    void changed (juce::Graphics& g, juce::Rectangle<float> r);
    juce::Rectangle<float> chipRect (int i, juce::Rectangle<float> sp) const;
    juce::Point<float> nodeAt (int slot) const;
    int slotUnder (juce::Point<float> p) const;        // the node there (its diamond or its name), or -1
    scr::Chain chainNow() const;                       // the chain that runs
    scr::Chain chainShown() const;                     // the same, with the node you are dragging where it would land
    int pressed = -1, dragged = -1, dropSlot = 0;      // modules: the one pressed, the one being dragged; the place it would land
    bool overChain = false, placed = false;
    juce::Point<float> dragAt, at[scr::kModules];      // where the pointer holds the dragged node; where each module is drawn now
    ScourProcessor& typed;
};

class ScourEditor : public sk::rite2::Editor, public juce::FileDragAndDropTarget
{
public:
    explicit ScourEditor (ScourProcessor& p);
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

protected:
    void tick() override;
    void status (juce::String& s) override;
    void footer (juce::String& left, juce::String& right) override;

private:
    void pick (int module);
    void setChain (const scr::Chain& c);
    void flash (const juce::String& m, int ticks) { stage.msg = m; stage.msgTicks = ticks; }

    ScourProcessor& typed;
    ScourStage stage;
    int sel = 0, lastHumSerial = -1;
    sk::rite2::Cell *onCell = nullptr, *keepCell = nullptr, *bypCell = nullptr, *setA = nullptr, *setB = nullptr;
    sk::rite2::Pill* learnPill = nullptr;
};
