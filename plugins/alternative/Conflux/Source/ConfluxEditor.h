#pragma once

#include "ConfluxProcessor.h"
#include "SkRite.h"
#include <array>
#include <memory>
#include <vector>

//==============================================================================
// The Covenant. Eight places stand round the ring and sound travels clockwise, in at
// the top and out at the top. Drag an Invocation to another place to swap them, click an
// empty place to call one, right-click to send one away. Violet threads between
// Invocations are Bindings (click the diamond to switch one); the six Sigils stand on the
// outer ring and reach in to the control they drive.
class ConfluxStage : public sk::rite::Stage
{
public:
    explicit ConfluxStage (ConfluxProcessor& p);

    cfx::Dsp::View view {};
    bool haveView = false;
    int sel = 0;                  // 0..7: a place on the ring; 8, 9: the parallel lane; 10..15: a Sigil
    juce::String hoverText;

    void setPlain (int index, float value) { setParam (index, value); }
    int invAt (int place) const;              // the Invocation standing at a place (0..9), or -1
    int slotParam (int place) const { return place < cfx::kSlots ? cfx::pSlot0 + place : cfx::pLane0 + (place - cfx::kSlots); }
    int placeOf (int inv) const;              // the place an Invocation stands at, or -1

    static constexpr float kR = 104.0f, kSigR = 158.0f, kNodeR = 18.0f;
    static float slotDeg (int k) { return 30.0f + 300.0f * (float) k / 7.0f; }
    juce::Point<float> slotPos (int k) const
    {
        if (k < cfx::kSlots) return sk::rite::onCircle (centre(), kR, slotDeg (k) * sk::rite::kPi / 180.0f);
        return sk::rite::onCircle (centre(), 64.0f, (k == cfx::kSlots ? 222.0f : 138.0f) * sk::rite::kPi / 180.0f);   // the two lane places, below the middle
    }
    float nodeR (int place) const { return place < cfx::kSlots ? kNodeR : 14.0f; }
    juce::Point<float> sigilPos (int s) const;

private:
    void update (float dt) override;
    void draw (juce::Graphics& g) override;
    void stageDown (juce::Point<float> p, const juce::MouseEvent& e) override;
    void stageDrag (juce::Point<float> p, const juce::MouseEvent&) override;
    void stageUp (juce::Point<float> p, const juce::MouseEvent&) override;
    void stageMove (juce::Point<float> p) override;

    int slotAt (juce::Point<float> p) const;
    juce::Point<float> bindMid (int b, juce::Point<float>* a = nullptr, juce::Point<float>* c = nullptr, juce::Point<float>* z = nullptr) const;
    bool bindShown (int b) const { return placeOf (cfx::kBindDefs[b].from) >= 0 && placeOf (cfx::kBindDefs[b].to) >= 0; }
    void addMenu (int place);
    void sigilMenu (int s);
    void removeMenu (int place);
    const float* omenOf (int inv) const;

    ConfluxProcessor& typed;
    int dragSlot = -1, hoverBind = -1;
    bool dragging = false;
    juce::Point<float> dragPos, downPos;
    float levelSm = 0.0f;
};

//==============================================================================
class ConfluxEditor : public sk::rite::Editor
{
public:
    explicit ConfluxEditor (ConfluxProcessor& p);

private:
    void tick() override;
    void status (juce::String& s) override;
    void refreshControls();
    void showSacraments();
    void showGrimoire();
    void applySacrament (const cfx::Sacrament& s);

    ConfluxProcessor& typed;
    ConfluxStage stage;
    std::array<std::vector<sk::rite::Node*>, cfx::kNumInv> invNodes;
    std::array<std::array<sk::rite::Node*, 2>, cfx::kSigils> sigNodes {};
    int shownKey = -2;
    std::unique_ptr<juce::Component> grimoire;
};
