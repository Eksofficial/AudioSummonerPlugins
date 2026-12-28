#pragma once

#include "ReaverLook.h"
#include "SkRender.h"

//==============================================================================
// Spell's window: what Castbound's was. The casting field, from above: you in the middle, the target where you drag
// it, the flight path, the spell flying, and the five stages on a timeline.
// Drop a sound anywhere on it to bind it to the spell. It is the plate of the wide
// Hand (860 x 212): the left column holds the sound card (waveform, click to load)
// with LOAD / BUILT-IN SPARK under it, the field and the timeline sit in the middle
// (x 238 to 678), the right column holds the scroll to drag out to your DAW, CAST
// and ARM INPUT. The option lists (Element, Direction, Trigger) are placed on the
// plate by the editor.
class SpellMap : public sk::ui::MapBase, public juce::FileDragAndDropTarget
{
public:
    explicit SpellMap (ReaverProcessor& p);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropping = false; repaint(); }
    void filesDropped (const juce::StringArray& files, int, int) override;

    void browse();
    void forget();
    void saveSound();                       // your sound as a WAV file
    bool hasSound() const { return shot.hasSound(); }
    juce::String soundLabel() const;
    int armState() const { return view.recording ? 2 : (view.armed ? 1 : 0); }

private:
    void tick() override;
    juce::Rectangle<float> cardRect() const { return { 14.0f, 112.0f, 208.0f, 46.0f }; }
    juce::Rectangle<float> arenaRect() const;
    juce::Rectangle<float> timelineRect() const;
    float radiusX() const;
    float radiusY() const;
    juce::Point<float> toScreen (double xm, double ym) const;
    void showError (const juce::String& e) { error = e; errorAge = 0.0f; }

    ReaverProcessor& typed;
    spl::Dsp::View view {};
    bool haveView = false;
    sk::render::OneShot<ReaverProcessor, spl::Dsp> shot;
    sk::ui::TextButton castButton { "CAST" }, armButton { "ARM INPUT" }, loadButton { "LOAD..." }, sparkButton { "BUILT-IN SPARK" };
    int lastArmState = -1;
    bool lastLocked = false;
    bool dropping = false, cardHover = false, draggingTarget = false;
    juce::String error;
    float errorAge = 9.0f;
    std::array<juce::Point<float>, 18> orbTrail {};
    int orbN = 0, lastStage = -1;
    float impactAge = 9.0f;
    juce::Point<float> impactAt;
    struct Mote { float a = 0, r = 0, life = 0, spin = 0; };
    std::array<Mote, 40> motes {};
    juce::Random rnd;
};

//==============================================================================
class SpellEditor : public sk::ui::Editor
{
public:
    explicit SpellEditor (ReaverProcessor& p);

private:
    void tick() override;
    rvl::Look look() const { return { rvm::mSpell, juce::jlimit (0, 5, juce::roundToInt (typed.getParam (rvm::sp::pElement))) }; }
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    ReaverProcessor& typed;
    SpellMap map;
    rvl::ModeSwitch modes;
    juce::Colour elementTint() const;
    void openExtras();
    int lastEl = -1;
    juce::Component* gearButton = nullptr;
    sk::ui::GearPopup popup;
};
