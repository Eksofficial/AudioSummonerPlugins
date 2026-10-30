#pragma once

#include "ForgeProcessor.h"
#include "SkUI.h"

namespace frg
{
    class ForgeMap : public sk::ui::MapBase
    {
    public:
        explicit ForgeMap (ForgeProcessor& p);
        ~ForgeMap() override = default;

        void paint (juce::Graphics& g) override;
        void tick() override;

    private:
        ForgeProcessor& typed;
        frg::Dsp::View view {};
        bool haveView = false;
        float phase = 0;
    };

    class ForgeEditor : public sk::ui::Editor
    {
    public:
        explicit ForgeEditor (ForgeProcessor& p);
        ~ForgeEditor() override = default;

    private:
        void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
        ForgeProcessor& typed;
        ForgeMap forgeMap;
    };
}
