#pragma once

#include "TankProcessor.h"
#include "TankRender.h"
#include "SkRite2.h"
#include "SkRiteSound.h"
#include "SkRiteExport.h"
#include <array>
#include <atomic>

//==============================================================================
// The screen: the pan seen from above with its real springs in it, drawn from the engine's state. Each spring shows what travels along
// it (the delay line itself), its swing against the pan's walls, its pull and its wear; broken ones hang from their hook. Click the pan
// to kick it, click a spring to pluck it, drag one to pull it and let go. Under the pan: the chirp, the time every frequency takes to
// make its first trips. A sound file dropped here is kept for the game takes.
class TankStage : public juce::Component, public juce::SettableTooltipClient, public juce::FileDragAndDropTarget
{
public:
    explicit TankStage (TankProcessor& p);

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; }
    void fileDragExit (const juce::StringArray&) override { dropping = false; }

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; }
    void update();                                   // from the editor's timer (30 a second)

    std::function<void (const juce::File&)> onFile;
    tnk::Dsp::View view {};
    bool haveView = false;

private:
    static constexpr float kPanX = 10.0f, kPanY = 27.0f, kPanW = 294.0f, kPanH = 196.0f;
    float param (int i) const { return typed.getParam (i); }
    int springs() const { return juce::jlimit (1, tnk::kSprings, juce::roundToInt (param (tnk::pSprings))); }
    float rowY (int i) const;                        // the middle of a spring
    float rowGap() const;
    int springAt (juce::Point<float> p) const;       // -1: the pan itself
    float stretchPx (int i) const;                   // how far its far hook stands
    void buildPan();
    void drawSpring (juce::Graphics& g, int i);
    void drawBroken (juce::Graphics& g, int i);
    void drawChirp (juce::Graphics& g, juce::Rectangle<float> r);
    void sparks (float x, float y, int n, float force);
    juce::Colour metal (int i, float light) const;

    struct Spark { float x = 0, y = 0, vx = 0, vy = 0, life = 0; };
    TankProcessor& typed;
    juce::Image pan;
    std::array<Spark, 90> spark {};
    std::array<float, tnk::kSprings> swing {}, swingWas {}, pull {}, slapWas {}, hang {}, hangV {};
    std::array<std::array<float, tnk::Dsp::kWave>, tnk::kSprings> wave {};
    float jolt = 0.0f, joltX = 0.0f, joltY = 0.0f, glow = 0.0f;
    int lastKicks = -1, lastSnaps = -1, hover = -1, dragSpring = -1;
    bool pulled = false, dropping = false;
    double time = 0.0;
    juce::Random rnd { 11 };
};

//==============================================================================
class TankEditor : public sk::rite2::Editor
{
public:
    explicit TankEditor (TankProcessor& p);
    ~TankEditor() override;

protected:
    void tick() override;
    void status (juce::String& s) override;
    void footer (juce::String& left, juce::String& right) override;

private:
    void say (const juce::String& s) { msg = s; msgTicks = 45; }

    TankProcessor& typed;
    TankStage stage;
    sk::rite::SoundBox<TankProcessor> sound;
    std::atomic<unsigned int> seedNow { 1 };         // (before the sets: the kicks render with it)
    sk::rite::TakeSet<TankProcessor> takes;
    sk::rite::ExportSet<TankProcessor> kicks;
    sk::rite::DragSet takeChip, kickChip;
    sk::rite::RiteButton* armButton = nullptr, *loadButton = nullptr;
    int lastCaptures = -1, slowTick = 0;
    juce::String msg;
    int msgTicks = 0;
};
