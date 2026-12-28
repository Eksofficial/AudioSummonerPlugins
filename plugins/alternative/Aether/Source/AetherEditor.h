#pragma once

#include "AetherProcessor.h"
#include <atomic>
#include <thread>
#include "SkRite.h"

//==============================================================================
// The dial. A ring marked in semitones (-24 left round to +24); a bright needle
// is the pitch now (it glides when you move it), a second small mark on the
// inner ring is where the formants are. Drag up and down on the dial to set the
// pitch (hold Shift for fine steps); double-click for 0.
class AetherStage : public sk::rite::Stage
{
public:
    explicit AetherStage (AetherProcessor& p);
    ~AetherStage() override { if (worker.joinable()) worker.join(); }      // (a tenth of a second at most)

    aet::Dsp::View view {};
    bool haveView = false;
    bool chordMode() const { return (int) std::lround (param (aet::pMode)) == 3; }
    juce::String chordStatus() const;

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageDrag (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageUp (juce::Point<float>, const juce::MouseEvent&) override { dragEnd(); dragging = false; }
    void stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w) override;
    void stageDouble (juce::Point<float> p) override;

    // Chord mode: three columns in the middle of the dial (the note that sounds, how far it moves, what it becomes) and Listen
    static constexpr float kDisc = 92.0f;
    juce::Rectangle<float> column (int j) const;
    juce::Rectangle<float> listenKey() const;
    juce::Rectangle<float> backKey() const;
    void drawChord (juce::Graphics& g, float setSt);
    void noteMenu (int j);
    void listen();
    void heard (const aether::Heard& h);
    void setNote (int j, int midi);
    int columnAt (juce::Point<float> p) const;

    std::thread worker; std::atomic<bool> ready { false }; bool listening = false; aether::Heard found;
    int before[3] = { 0, 0, 0 }, guess[3] = { 0, 0, 0 }; bool canPutBack = false, unsure[3] = { false, false, false };
    juce::String said; double saidUntil = 0.0; int dragColumn = -1; float wheelSum = 0.0f;

    AetherProcessor& typed;
    float inSm = 0.0f, outSm = 0.0f, transSm = 0.0f, startY = 0.0f, needle = 0.0f;
    bool dragging = false;
};

//==============================================================================
class AetherEditor : public sk::rite::Editor
{
public:
    explicit AetherEditor (AetherProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;

    AetherProcessor& typed;
    AetherStage stage;
    sk::rite::RiteButton* lockButton = nullptr;
    sk::rite::RiteButton* linkButton = nullptr;
    sk::rite::RiteButton* modeButton = nullptr;
    sk::rite::Node* nodeTrans = nullptr;
    sk::rite::Node* nodeTonal = nullptr;
    sk::rite::Node* nodeWeight = nullptr;
    sk::rite::Node* nodePunch = nullptr;
    // "1.23 sound": a session from before 1.24, one click from the new one
    struct OldSound : public juce::Component, public juce::SettableTooltipClient
    {
        std::function<void()> onClick;
        void paint (juce::Graphics& g) override;
        void mouseUp (const juce::MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition()) && onClick) onClick(); }
    } oldSound;
    // what lies over a dial its mode does not use: the ground's colour, half through (the dial stays under the hand)
    struct Veil : public juce::Component { Veil() { setInterceptsMouseClicks (false, false); } void paint (juce::Graphics& g) override; } veil[4];
    void set (int param, float plain);
    int lastState = -1;
};
