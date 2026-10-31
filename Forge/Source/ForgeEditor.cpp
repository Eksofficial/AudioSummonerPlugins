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

void ForgeMap::tick()
{
    haveView = typed.copyView (view);
    phase += 1.0f / 60.0f;
}

void ForgeMap::paint (juce::Graphics& g)
{
    beginClip (g);
    grid (g, 30.0f, 0.05f);
    const auto r = getLocalBounds().toFloat();
    const auto center = r.getCentre();
    
    // Background: Molten floor
    g.setColour (skc::bg.darker (0.5f));
    g.fillAll();
    
    if (view.mode == 0) // Ironclad (Machine)
    {
        // Draw spinning gears
        g.setColour (skc::brass.withAlpha (0.5f));
        for (int i = 0; i < 3; ++i)
        {
            float s = 40.0f + i * 30.0f;
            float rot = phase * (1.0f + i * 0.5f);
            juce::Path p;
            p.addRectangle (-s, -5, s * 2, 10);
            p.addRectangle (-5, -s, 10, s * 2);
            g.strokePath (p, juce::PathStrokeType (2.0f), juce::AffineTransform::rotation (rot).translated (center.x + (i - 1) * 60.0f, center.y));
        }
    }
    else if (view.mode == 1) // Mycelium (Organic)
    {
        // Draw growing mycelium threads
        g.setColour (skc::brass.withAlpha (0.4f));
        for (int i = 0; i < 8; ++i)
        {
            float a = i * (juce::MathConstants<float>::pi * 0.25f) + std::sin (phase * 0.5f) * 0.2f;
            g.drawLine (center.x, center.y, center.x + std::cos (a) * 90, center.y + std::sin (a) * 90, 1.5f);
        }
    }
    else // Crucible (Alchemical)
    {
        // Draw bubbling liquid
        g.setColour (skc::spark.withAlpha (0.3f));
        for (int i = 0; i < 12; ++i)
        {
            float x = center.x + std::sin (phase + i) * 70;
            float y = center.y + std::cos (phase * 0.7f + i * 0.5f) * 50;
            g.drawEllipse (x - 6, y - 6, 12, 12, 1.2f);
        }
    }
    endClip (g);
}

//==============================================================================
ForgeEditor::ForgeEditor (ForgeProcessor& p) 
    : Editor (p, { "THE", "FORGE", "INDUSTRIAL TRANSMUTER", "FORGE", "INDUSTRIAL TRANSMUTER", { "IRONCLAD", "MYCELIUM", "CRUCIBLE", "OUTPUT" }, sk::ui::Emblem::flame, 1 }), 
      typed (p), forgeMap (p)
{
    setMap (forgeMap);

    knob (pMode, "MODE");
    knob (pOil, "OIL");
    knob (pSpores, "SPORES");
    knob (pMaterial, "MATERIAL");
    knob (pMix, "MIX");

    heading (0, "MECHANICAL ENGINE");
    row (0, pMode, "Engine Mode");
    row (0, pOil, "Oil Viscosity");
    row (0, pHeat, "Industrial Heat");
    row (0, pPressure, "Pressure");
    row (0, pClunks, "Clunks");
    
    heading (1, "BIOLOGICAL GROWTH");
    row (1, pSpores, "Spores");
    row (1, pGrowth, "Growth");
    row (1, pDecay, "Decay");
    row (1, pParasite, "Parasite");
    
    heading (2, "ALCHEMICAL STATE");
    choices (2, pMaterial, 2);
    row (2, pMelt, "Melt Pitch");
    row (2, pShift, "Shift");
    row (2, pCorrode, "Corrode");
    
    heading (3, "MASTER FORGE");
    row (3, pMix, "Mix");
    row (3, pOutput, "Output Level");
    row (3, pCeiling, "Ceiling");
    outputSection (3);
    button (3, "RESEED", [this] { typed.reroll(); });

    finish();
}

void ForgeEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("ENGINE");
    values.add (typed.getParam (pMode) < 0.5f ? "Ironclad" : (typed.getParam (pMode) < 1.5f ? "Mycelium" : "Crucible"));
    rightLabel = "STATUS";
    rightValue = "READY";
}

juce::AudioProcessorEditor* ForgeTraits::createEditor (sk::SkProcessorBase& p)
{
    forgePalette();
    return sk::ui::makeEditor<ForgeEditor> (static_cast<ForgeProcessor&> (p));
}
