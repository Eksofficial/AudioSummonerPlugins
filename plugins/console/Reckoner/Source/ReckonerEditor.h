#pragma once

#include "ReckonerProcessor.h"
#include "ReckonerLearn.h"
#include "SkConsole.h"
#include "SkRite.h"
#include <atomic>

// Reckoner's window: the spectrum with the EQ curve and its six nodes (drag them, click the chosen one to say what it is), the compressor's curve, each node's dials,
// Carve and Learn (play a sound; the nodes and the compressor are placed for it).
class ReckonerConsole : public sk::con::Console
{
public:
    explicit ReckonerConsole (ReckonerProcessor& p);
    ~ReckonerConsole() override;
    static constexpr int kW = 900, kH = 720 + sk::con::Console::kPathShift;

    void tick() override;
    void levels (float& level, bool& clipped) override { level = haveView ? juce::jmax (view.inLevel, view.outLevel) : 0.0f; clipped = haveView && view.outLevel >= 0.98f; }

private:
    class SpecHit;
    std::vector<sk::path::Block> pathBlocks() const;
    void drawSpectrum (juce::Graphics& g, juce::Rectangle<float> r);
    void drawComp (juce::Graphics& g, juce::Rectangle<float> r);
    void drawBands (juce::Graphics& g, juce::Rectangle<float> r);
    void drawLearn (juce::Graphics& g, juce::Rectangle<float> r);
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
    sk::con::Screen* nodeNote = nullptr;
    std::vector<sk::con::Dial*> allDials;
    void carveStatus (juce::String& a, juce::String& b, bool& on);
    void drawNodeNote (juce::Graphics& g, juce::Rectangle<float> r);
    rkn::Learner learner, reference; bool matching = false, haveRef = false; bool learning = false, haveUndo = false; juce::String learnNote;
    std::array<float, rkn::kNumParams> undoSnap {};
    friend class SpecHit;
};
