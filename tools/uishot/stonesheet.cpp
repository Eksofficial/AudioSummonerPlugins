// Renders a sheet of the stone and bronze controls (SkStone.h) to PNG, with no plugin involved.
// usage: uishot_StoneSheet <out_dir>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_graphics/juce_graphics.h>
#include "SkStone.h"
#include <iostream>

namespace
{
    struct Sheet : juce::Component
    {
        Sheet() { setSize (900, 600); }
        void paint (juce::Graphics& g) override
        {
            namespace gc = grimoire::col;
            g.fillAll (gc::bg);
            const auto label = [&] (const juce::String& t, float x, float y)
            {
                g.setColour (gc::muted);
                g.setFont (grimoire::italic (13.0f));
                g.drawText (t, (int) x, (int) y, 300, 16, juce::Justification::centredLeft, false);
            };
            // panels
            label ("stone panel (raised, with the engraved rule)", 24, 12);
            sk::stone::panel (g, { 24, 32, 260, 150 }, 4.0f, false, true);
            label ("inset panel", 304, 12);
            sk::stone::panel (g, { 304, 32, 260, 150 }, 4.0f, true, true);
            label ("grain tile, 256 px (PROCEDURAL PLACEHOLDER)", 584, 12);
            g.drawImage (sk::stone::grainTile(), 584, 32, 150, 150, 0, 0, 256, 256);
            // sliders
            label ("engraved sliders: 0, 35 %, 100 %, hovered", 24, 206);
            sk::stone::panel (g, { 24, 226, 540, 150 }, 4.0f, false, false);
            const float v[4] = { 0.0f, 0.35f, 1.0f, 0.6f };
            for (int i = 0; i < 4; ++i)
            {
                g.setColour (gc::fg);
                g.setFont (grimoire::display (14.0f).withExtraKerningFactor (0.05f));
                g.drawText (juce::String ("DEPTH ") + juce::String (i + 1), 44, 238 + i * 34, 90, 22, juce::Justification::centredLeft, false);
                sk::stone::slider (g, { 140, (float) (238 + i * 34), 330, 22 }, v[i], i == 3);
                g.setColour (gc::amber);
                g.setFont (grimoire::body (13.0f, true));
                g.drawText (juce::String (juce::roundToInt (v[i] * 100)) + " %", 478, 238 + i * 34, 70, 22, juce::Justification::centredRight, false);
            }
            // toggles and chips
            label ("toggles off, on, on (hovered)", 584, 206);
            sk::stone::panel (g, { 584, 226, 292, 150 }, 4.0f, false, false);
            sk::stone::toggle (g, { 604, 244, 44, 22 }, false, false);
            sk::stone::toggle (g, { 604, 284, 44, 22 }, true, false);
            sk::stone::toggle (g, { 604, 324, 44, 22 }, true, true);
            g.setColour (gc::fg);
            g.setFont (grimoire::display (15.0f));
            g.drawText ("Sustain", 664, 244, 160, 22, juce::Justification::centredLeft, false);
            g.drawText ("Binaural", 664, 284, 160, 22, juce::Justification::centredLeft, false);
            g.drawText ("Lock randomness", 664, 324, 200, 22, juce::Justification::centredLeft, false);
            label ("chips: chosen, hovered, quiet", 24, 398);
            sk::stone::chip (g, { 24, 420, 120, 34 }, "THE ABYSS", true, false);
            sk::stone::chip (g, { 154, 420, 120, 34 }, "KELP FOREST", false, true);
            sk::stone::chip (g, { 284, 420, 120, 34 }, "TRENCH", false, false);
            sk::stone::chip (g, { 414, 420, 150, 34 }, "SUNKEN SHIP", false, false);
            // the beads and the token swatches
            label ("bronze bead: quiet, hovered, lit", 584, 398);
            sk::stone::bead (g, { 620, 440 }, 10.0f, false);
            sk::stone::bead (g, { 690, 440 }, 10.0f, true);
            sk::stone::bead (g, { 760, 440 }, 10.0f, false, true);
            label ("tokens: stone, stone-hi, stone-lo, bronze, bronze-hi, bronze-deep, amber", 24, 478);
            const juce::Colour sw[7] = { gc::stone, gc::stoneHi, gc::stoneLo, gc::bronze, gc::bronzeHi, gc::bronzeDeep, gc::amber };
            for (int i = 0; i < 7; ++i)
            {
                g.setColour (sw[i]);
                g.fillRect (24 + i * 120, 500, 110, 44);
                g.setColour (gc::line);
                g.drawRect (24 + i * 120, 500, 110, 44, 1);
            }
            g.setColour (gc::muted);
            g.setFont (grimoire::italic (13.0f));
            g.drawText ("Stone and bronze, phase 1. The grain is procedural and temporary.", 24, 560, 700, 18, juce::Justification::centredLeft, false);
        }
    };
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::File out = argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]) : juce::File::getCurrentWorkingDirectory();
    out.createDirectory();
    Sheet s;
    auto img = s.createComponentSnapshot (s.getLocalBounds(), true, 2.0f);
    auto f = out.getChildFile ("StoneSheet.png");
    juce::FileOutputStream os (f);
    os.setPosition (0); os.truncate();
    juce::PNGImageFormat().writeImageToStream (img, os);
    std::cout << f.getFullPathName() << "\n";
    return 0;
}
