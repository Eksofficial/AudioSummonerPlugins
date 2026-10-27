#pragma once

#include "GnomicideProcessor.h"
#include "SkCantrip.h"

//==============================================================================
// The garden: the horde wanders, chatters and panics. Click a gnome to SMASH
// it; drag the boot into the crowd to scatter them.
class GnomeGarden : public sk::cantrip::Scene
{
public:
    explicit GnomeGarden (GnomicideProcessor& p);

private:
    void update (float dt) override;
    void render (sk::cantrip::Pix& px) override;
    void sceneDown (juce::Point<float> p, const juce::MouseEvent& e) override;
    void sceneDrag (juce::Point<float> p, const juce::MouseEvent& e) override;
    void sceneUp (juce::Point<float> p, const juce::MouseEvent& e) override;
    void sceneMove (juce::Point<float> p) override;

    void buildGarden();
    void resetGnomes (int n);
    int gnomeAt (juce::Point<float> p) const;
    void beginSmash (int victim);

    struct Gnome
    {
        float x = 0, y = 0, vx = 0, vy = 0, tx = 0, ty = 0, bob = 0, wait = 0, talk = 0, fear = 0, gasp = 0, cheer = 0;
        int body = 0;
        bool alive = true, flat = false;
    };
    struct Bit { float x, y, vx, vy, life; uint32_t c; bool hat = false; int bounces = 0; };

    GnomicideProcessor& typed;
    gnm::Dsp::View view {};
    bool haveView = false;
    std::vector<uint32_t> garden;
    std::vector<Gnome> gnomes;
    std::vector<Bit> bits;
    std::array<std::array<sk::cantrip::Sprite, 3>, 5> gnomeSpr;   // [body colour][normal, panic, gasp]
    sk::cantrip::Sprite flatSpr, bootSpr, hammerSpr, anvilSpr, cartSpr, hatSpr;
    int lastScatters = -1, lastSmashes = -1, lastSurvivors = -1, shownHorde = -1;
    int victim = -1, wantVictim = -1, hitShown = 0;
    float smashAge = 99.0f, scatterAge = 99.0f, owAge = 99.0f;
    float bootX = 196.0f, bootY = 14.0f;
    bool draggingBoot = false;
    juce::Point<float> fearFrom;
    juce::Random rnd;
};

//==============================================================================
class GnomicideEditor : public sk::cantrip::Editor
{
public:
    explicit GnomicideEditor (GnomicideProcessor& p);

private:
    void footer (juce::String& left, juce::String& right) override;
    GnomicideProcessor& typed;
    GnomeGarden garden;
};
