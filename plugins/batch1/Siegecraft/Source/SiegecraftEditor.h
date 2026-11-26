#pragma once
#include <array>

#include "SiegecraftProcessor.h"
#include "SkUI.h"
#include "SkBank.h"

//==============================================================================
// The battlefield seen from your position: four regiments you drag into place, steel
// sparking where blades meet, arrows streaking in, siege fire flashing on the
// horizon with its sound wave rolling toward you, and your sounds along the bottom.
// It is the plate of the wide Hand (860 x 212): Battle Flow and its readouts stand on
// the left, the field in the middle (x 230 to 630), Route and the host's meters on the
// right. The option lists, the sounds button and the gear are placed by the editor.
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
    void mouseMove (const juce::MouseEvent& e) override;

    std::function<void()> onSounds;   // a click on the sounds strip

private:
    // (1.15: when the map is blown up the sounds strip stands at the bottom, centred)
    juce::Rectangle<float> stripRect() const { return expanded ? juce::Rectangle<float> { (float) getWidth() * 0.5f - 198.0f, (float) getHeight() - 40.0f, 396.0f, 28.0f } : juce::Rectangle<float> { 232.0f, 178.0f, 396.0f, 28.0f }; }
    int unitAt (juce::Point<float> pos) const;
    juce::Point<float> youPos() const;
    void caption (juce::Graphics& g, const juce::String& t, float x, float y);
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

    // files dragged over the window open the sounds panel; drop them on a row or a tile there
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray& files, int x, int y) override;
    void filesDropped (const juce::StringArray&, int, int) override {}

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void openExtras();
    void openSounds();

    SiegecraftProcessor& typed;
    SiegeMap map;
    sk::ui::Row* waveRow = nullptr;
    std::array<float, 6> cardGlow {};   // THE LINES lights when a regiment acts, THE HOST with the drums, horns and roar, THE SPOILS while the limiter takes level off
    juce::Component* gearButton = nullptr;
    juce::Component* soundsButton = nullptr;
    juce::Component::SafePointer<juce::CallOutBox> soundsBox;
};
