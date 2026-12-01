#pragma once

#include "ReckonerProcessor.h"
#include "ReckonerConform.h"
#include "SkConsole.h"
#include "SkRite.h"
#include "SkRender.h"
#include <atomic>

// Reckoner's window: the spectrum with the EQ curve and its six nodes (drag them), the compressor's curve, the node's dials, Carve and the House Curve batch
// (drop a few files on the window: the first is the reference).
class ReckonerConsole : public sk::con::Console, public juce::FileDragAndDropTarget
{
public:
    explicit ReckonerConsole (ReckonerProcessor& p);
    ~ReckonerConsole() override;
    static constexpr int kW = 900, kH = 720;

    void tick() override;
    void levels (float& level, bool& clipped) override { level = haveView ? juce::jmax (view.inLevel, view.outLevel) : 0.0f; clipped = haveView && view.outLevel >= 0.98f; }

    bool isInterestedInFileDrag (const juce::StringArray& files) override { for (auto& f : files) if (sk::render::isAudioFile (f)) return true; return false; }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropping = false; repaint(); }

private:
    class SpecHit; class ListHit; class Runner;
    void drawSpectrum (juce::Graphics& g, juce::Rectangle<float> r);
    void drawComp (juce::Graphics& g, juce::Rectangle<float> r);
    void drawBatch (juce::Graphics& g, juce::Rectangle<float> r);
    void selectNode (int k);
    float xOf (juce::Rectangle<float> r, double f) const;
    float yOf (juce::Rectangle<float> r, double db) const;
    void startBatch();
    void saveResults();

    ReckonerProcessor& typed;
    rkn::Dsp::View view {};
    bool haveView = false, dropping = false;
    int sel = 2;
    sk::con::Screen* specScreen = nullptr;
    sk::con::Screen* compScreen = nullptr;
    sk::con::Screen* batchScreen = nullptr;
    std::unique_ptr<juce::Component> specHit, listHit;
    std::vector<sk::con::Dial*> nodeDials[rkn::kNodes];
    sk::rite::DragSet chip;
    std::unique_ptr<Runner> runner;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::StringArray queue;                       // the dropped files: the first is the reference
    juce::String msg; int msgTicks = 0;
    friend class SpecHit; friend class ListHit; friend class Runner;
};
