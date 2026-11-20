#pragma once

#include "SieveProcessor.h"
#include "SkCantrip.h"

//==============================================================================
// The sieve: 24 columns, one per band. Dim columns are how loud each band is;
// what hangs below the line is being taken out (and falls away as dust), what
// stands above is being lifted.
class SieveScene : public sk::cantrip::Scene
{
public:
    explicit SieveScene (SieveProcessor& p);

private:
    void update (float dt) override;
    void render (sk::cantrip::Pix& px) override;

    struct Grain { float x, y, vy, life; };

    SieveProcessor& typed;
    siv::Dsp::View view {};
    bool haveView = false;
    std::array<float, siv::Dsp::NB> gain {}, level {};
    std::vector<Grain> grains;
    juce::Random rnd { 5 };
};

//==============================================================================
class SieveEditor : public sk::cantrip::Editor
{
public:
    explicit SieveEditor (SieveProcessor& p);

private:
    void footer (juce::String& left, juce::String& right) override;
    SieveProcessor& typed;
    SieveScene scene;
    sk::cantrip::Bar heatBar;   // the Heat bar under the button, with its own label
};
