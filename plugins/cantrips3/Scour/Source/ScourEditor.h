#pragma once

#include "ScourProcessor.h"
#include "SkRite2.h"
#include <functional>
#include <vector>

// Scour's window (0.3.0, a Rite 2.0): the screen holds the chain (eight nodes in the order they run; click one to pick it) over the
// spectrum (in, out, what each spectral module takes in its colour, the print dashed, the hum's harmonics). The switch picks a module,
// and the controls follow it: On, Keep | its two settings, then Ghost, Remove (larger) and one more of its own as the Rite's dials. Order and
// Ghost Out are cells, Learn is the pill, Morph and Output are the rows at the foot. The gear holds the smoothing and the hum's fine tuning.
// Drop a sound on the window: its spectrum becomes Denoise's print (Noise Print: Dropped).
class ScourStage : public juce::Component
{
public:
    explicit ScourStage (ScourProcessor& p) : typed (p) {}
    void paint (juce::Graphics& g) override;
    bool hitTest (int x, int y) override { juce::ignoreUnused (x); return y < kChainH + 22; }   // the chain and the chips take clicks
    void mouseDown (const juce::MouseEvent& e) override;
    scr::Dsp::View view {};
    bool haveView = false;
    int selected = 0, viewMode = 0;   // 0 spectrum, 1 what changed
    std::function<void (int)> onPick;
    juce::String msg; int msgTicks = 0;
    static constexpr int kChainH = 58;

private:
    void chain (juce::Graphics& g, juce::Rectangle<float> r);
    void spectrum (juce::Graphics& g, juce::Rectangle<float> r);
    void changed (juce::Graphics& g, juce::Rectangle<float> r);
    juce::Rectangle<float> chipRect (int i, juce::Rectangle<float> sp) const;
    juce::Point<float> nodeAt (int slot) const;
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
    void flash (const juce::String& m, int ticks) { stage.msg = m; stage.msgTicks = ticks; }

    ScourProcessor& typed;
    ScourStage stage;
    int sel = 0, lastHumSerial = -1;
    sk::rite2::Cell *onCell = nullptr, *keepCell = nullptr, *setA = nullptr, *setB = nullptr;
    std::vector<float> pendingPrint; double pendingSr = 0.0; int sendPos = -1;   // a dropped sound's print, sent to the engine a piece at a time
};
