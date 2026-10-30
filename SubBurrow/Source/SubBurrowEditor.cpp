#include "SubBurrowProcessor.h"
#include "SkCantrip.h"

using namespace sbr;

//==============================================================================
class TeckelScene : public sk::cantrip::Scene
{
public:
    TeckelScene (SubBurrowProcessor& p) : typed (p) 
    {
        // Load teckel sprites here (placeholders for now)
        // teckel.load (BinaryData::teckel_png, BinaryData::teckel_pngSize);
    }

    void update (float dt) override
    {
        view = typed.view();
        
        // Teckel dig animation based on dirt level
        if (view.barkTriggered > 0.1f) digPhase += dt * 10.0f;
        else digPhase += dt * 2.0f * view.dirtLevel;
        
        if (digPhase > 1.0f) digPhase -= 1.0f;
    }

    void render (sk::cantrip::Pix& px) override
    {
        px.fill (0xff2a1a14); // Dark earthy brown background

        // Draw ground layers
        for (int y = 60; y < 126; ++y)
        {
            uint32_t c = (y > 90) ? 0xff1a100d : 0xff231511;
            px.line (0, y, 224, y, c);
        }

        // Draw teckel (placeholder rectangle)
        int tx = 80, ty = 80;
        px.rect (tx, ty, 60, 24, 0xff8b4513); // Body
        px.rect (tx - 10, ty + 4, 15, 12, 0xff8b4513); // Head
        
        // Digging effects (dirt particles)
        if (view.dirtLevel > 0.1f)
        {
            for (int i = 0; i < 5; ++i)
            {
                int px_x = tx + 50 + (int)(std::sin(digPhase * 20.0f + i) * 10.0f);
                int px_y = ty + 10 + (int)(std::cos(digPhase * 20.0f + i) * 5.0f);
                px.pixel (px_x, px_y, 0xff5c4033);
            }
        }
        
        // Bark visual
        if (view.barkTriggered > 0.5f)
        {
            px.text (tx - 20, ty - 10, "BARK!", 0xffffd04a);
        }
    }

    SubBurrowProcessor& typed;
    Dsp::View view;
    float digPhase = 0;
};

//==============================================================================
class SubBurrowEditor : public sk::cantrip::Editor
{
public:
    explicit SubBurrowEditor (SubBurrowProcessor& p) : sk::cantrip::Editor (p), typed (p), scene (p)
    {
        setup (scene);
        
        // Face knobs
        addKnob (pSub, "SUB");
        addKnob (pDirt, "DIRT");
        addKnob (pGrit, "GRIT");
        
        // Action button
        addButton ("BARK", [this] { typed.postCommand (cmdBark); });
        
        // Drawer parameters
        addDrawerKnob (pRumbleFreq, "Rumble");
        addDrawerKnob (pDirtDensity, "Density");
        addDrawerKnob (pFormant, "Formant");
        addDrawerKnob (pBarkSens, "Sens");
    }

    void tick() override {}
    
    void footer (juce::String& left, juce::String& right) override
    {
        auto v = typed.view();
        left = "EXCAVATING...";
        right = "SUB: " + juce::String (typed.getParam (pSub), 1) + " dB";
    }

private:
    SubBurrowProcessor& typed;
    TeckelScene scene;
};

juce::AudioProcessorEditor* SubBurrowProcessor::createEditor() { return new SubBurrowEditor (*this); }
