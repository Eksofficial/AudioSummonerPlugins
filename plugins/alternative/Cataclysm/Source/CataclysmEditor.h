#pragma once

#include "CataclysmProcessor.h"
#include "SkUI.h"
#include <array>

//==============================================================================
// The plate of the wide Hand (860 x 212): the low end, seen. Twelve bands from 25 to 320 Hz: the grey column is what goes in, the coloured
// column on it is what comes out (the part above the grey is what Cataclysm adds, red under it where the Tight or the limiter takes weight
// off), a line marks the top of the low band and a marker where the sub is (half the pitch the divider hears). Right: what each part is
// adding now (SUB, HARMONICS, BODY, PUNCH, DROP) and what the low bus and the limiter are taking off. Left: Sub Octaves, LOWS MONO and
// SOLO ADDED. Under the plate six cards: THE SUB, THE HARMONICS, BODY AND PUNCH, THE LOW BUS, THE DROP, THE OUTPUT.
class CataclysmMap : public sk::ui::MapBase
{
public:
    explicit CataclysmMap (CataclysmProcessor& p);

    void paint (juce::Graphics& g) override;

    const cat::Dsp::View& currentView() const { return view; }
    bool hasView() const { return haveView; }

private:
    void tick() override;

    CataclysmProcessor& typed;
    cat::Dsp::View view {};
    bool haveView = false;
    int lastHits = -1;
    float flash = 0.0f;
    std::array<float, cat::kBands> inSm {}, outSm {};
    std::array<float, 8> bar {};
};

//==============================================================================
class CataclysmEditor : public sk::ui::Editor
{
public:
    explicit CataclysmEditor (CataclysmProcessor& p);

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;

    CataclysmProcessor& typed;
    CataclysmMap map;
    sk::ui::TextButton *monoButton = nullptr, *soloButton = nullptr;
};
