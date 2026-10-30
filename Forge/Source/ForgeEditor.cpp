#include "ForgeEditor.h"

using namespace frg;

namespace
{
    void forgePalette()
    {
        // Dark metallic forge with molten amber accents
        skc::classic() = { 
            juce::Colour (0xff0a0908), juce::Colour (0xff1a1816), juce::Colour (0xff141210), juce::Colour (0xff3a3530),
            juce::Colour (0xff4a423a), juce::Colour (0xffd0c0b0), juce::Colour (0xff7a6a5a), juce::Colour (0xffffa040),
            juce::Colour (0xffd0c0b0), juce::Colour (0xffc43a14), juce::Colour (0xff261c16), juce::Colour (0xfff0e0d0),
            juce::Colour (0xffff8020), juce::Colour (0xff1a140d), juce::Colour (0xff403020) 
        };
        skc::grimoireAccent() = { juce::Colour (0xffffa040), juce::Colour (0xffffd080), juce::Colour (0xffc9a46a), juce::Colour (0xff1f1a10) };
    }
}

//==============================================================================
ForgeMap::ForgeMap (ForgeProcessor& p) : MapBase (p), typed (p)
{
    startTimerHz (60);
}

void ForgeMap::update (float dt)
{
    haveView = typed.fillView (view);
    phase += dt;
}

void ForgeMap::render (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const auto center = r.getCentre();
    
    // Background: Molten floor
    g.setColour (skc::dark.darker (0.5f));
    g.fillAll();
    
    if (view.mode == 0) // Ironclad (Machine)
    {
        // Draw spinning gears
        g.setColour (skc::brass.withAlpha (0.4f));
        for (int i = 0; i < 3; ++i)
        {
            float s = 40.0f + i * 30.0f;
            float rot = phase * (1.0f + i * 0.5f);
            juce::Path p;
            p.addRectangle (-s, -5, s * 2, 10);
            p.addRectangle (-5, -s, 10, s * 2);
            g.strokePath (p, juce::PathStrokeType (2.0f), juce::AffineTransform::rotation (rot).translated (center.x + i * 40 - 40, center.y));
        }
    }
    else if (view.mode == 1) // Mycelium (Organic)
    {
        // Draw growing mycelium threads
        g.setColour (skc::accent.withAlpha (0.3f));
        for (int i = 0; i < 8; ++i)
        {
            float a = i * (pi * 0.25f) + std::sin (phase * 0.5f) * 0.2f;
            g.drawLine (center.x, center.y, center.x + std::cos (a) * 80, center.y + std::sin (a) * 80, 1.5f);
        }
    }
    else // Crucible (Alchemical)
    {
        // Draw bubbling liquid
        g.setColour (skc::bright.withAlpha (0.2f));
        for (int i = 0; i < 10; ++i)
        {
            float x = center.x + std::sin (phase + i) * 60;
            float y = center.y + std::cos (phase * 0.7f + i * 0.5f) * 40;
            g.drawEllipse (x - 5, y - 5, 10, 10, 1.0f);
        }
    }
}

//==============================================================================
ForgeEditor::ForgeEditor (ForgeProcessor& p) 
    : Codex (p, { "THE", "FORGE", "INDUSTRIAL TRANSMUTER", "FORGE", "INDUSTRIAL TRANSMUTER", { "IRONCLAD", "MYCELIUM", "CRUCIBLE", "OUTPUT" }, sk::ui::Emblem::flame, 1 }), 
      typed (p), forgeMap (p)
{
    // Setup pages (tabs)
    heading (0, "MECHANICAL ENGINE");
    row (0, pOil, "OIL");
    row (0, pHeat, "HEAT");
    row (0, pPressure, "PRESSURE");
    row (0, pClunks, "CLUNKS");
    
    heading (1, "BIOLOGICAL GROWTH");
    row (1, pSpores, "SPORES");
    row (1, pGrowth, "GROWTH");
    row (1, pDecay, "DECAY");
    row (1, pParasite, "PARASITE");
    
    heading (2, "ALCHEMICAL STATE");
    choices (2, pMaterial, 2);
    row (2, pMelt, "MELT");
    row (2, pShift, "SHIFT");
    row (2, pCorrode, "CORRODE");
    
    outputSection (3);
    row (3, pMix, "MIX");
    row (3, pOutput, "LEVEL");
    row (3, pCeiling, "CEILING");
    
    // Map on the right
    setMap (forgeMap);
    finish();
}

juce::AudioProcessorEditor* Traits::createEditor (sk::SkProcessorBase& p)
{
    forgePalette();
    return sk::ui::makeEditor<ForgeEditor> (static_cast<ForgeProcessor&> (p));
}
