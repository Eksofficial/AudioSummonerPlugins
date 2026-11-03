#pragma once

#include "SiegecraftProcessor.h"
#include "SkUI.h"
#include "SkBank.h"

//==============================================================================
// The battlefield seen from your position: four regiments you drag into place, steel
// sparking where blades meet, arrows streaking in, siege fire flashing on the
// horizon with its sound wave rolling toward you, and your sounds along the bottom
// along the bottom.
class SiegeMap : public sk::ui::MapBase
{
public:
    explicit SiegeMap (SiegecraftProcessor& p);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void resized() override;

private:
    int unitAt (juce::Point<float> pos) const;
    juce::Point<float> youPos() const;
    int active = -1;
    static constexpr int MAXE = sgc::Dsp::MAXE;

    void tick() override;
    juce::Point<float> listener() const;
    juce::Point<float> toScreen (float xm, float ym) const;
    float radiusFor (float m) const;

    SiegecraftProcessor& typed;
    sgc::Dsp::View view {};
    bool haveView = false;
    std::array<juce::Point<float>, MAXE> shown {}, prev {};
    std::array<int, MAXE> lastType {};
    std::array<float, MAXE> flare {};
};

//==============================================================================
class SiegecraftEditor : public sk::ui::Editor, public juce::FileDragAndDropTarget
{
public:
    explicit SiegecraftEditor (SiegecraftProcessor& p);

    // files dragged over the window open the SOUNDS tab; drop them on a row or a tile there
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray& files, int x, int y) override;
    void filesDropped (const juce::StringArray&, int, int) override {}

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;

    SiegecraftProcessor& typed;
    SiegeMap map;
    sk::ui::Row* journeyRow = nullptr;
    sk::ui::Row* waveRow = nullptr;
    sk::ui::SoundBank<SiegecraftProcessor>* bank = nullptr;
};
