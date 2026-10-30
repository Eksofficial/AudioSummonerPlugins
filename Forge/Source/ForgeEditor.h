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

        void render (juce::Graphics& g) override;
        void update (float dt) override;

    private:
        ForgeProcessor& typed;
        frg::Dsp::View view {};
        bool haveView = false;
        float phase = 0;
    };

    class ForgeEditor : public sk::ui::Codex
    {
    public:
        explicit ForgeEditor (ForgeProcessor& p);
        ~ForgeEditor() override = default;

    private:
        ForgeProcessor& typed;
        ForgeMap forgeMap;
    };
}
