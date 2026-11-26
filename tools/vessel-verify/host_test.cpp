// Plugin-level checks on the real VesselProcessor (JUCE, in process, no DAW). Built by tools/vessel-verify/CMakeLists.txt.
//   1. a discrete parameter (toggle, choice) written with a fractional value, as a host's fuzz or a stepped lane can, holds a whole step
//   2. the state round trip pluginval's "Plugin state restoration" does: set a parameter, save, write another value, restore:
//      the parameter must be back (within 0.1), for every parameter and several values (as a host or pluginval writes them)
#include <juce_audio_processors/juce_audio_processors.h>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>

extern juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

// JUCE copies a parameter's value into the saved state asynchronously (on the message thread), as in a host
static void pump() { juce::MessageManager::getInstance()->runDispatchLoopUntil (30); }

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    std::unique_ptr<juce::AudioProcessor> p (createPluginFilter());
    p->setPlayConfigDetails (2, 2, 48000.0, 512);
    p->prepareToPlay (48000.0, 512);

    // --shot FILE.png [scale]: the editor of the real processor (the plugin's own code path), drawn to a PNG (run under xvfb-run)
    if (argc > 2 && std::string (argv[1]) == "--shot")
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
        ed->setVisible (true); pump();
        const float scale = argc > 3 ? (float) std::atof (argv[3]) : 2.0f;
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale);
        juce::File f (argv[2]); f.deleteFile(); juce::FileOutputStream out (f);
        juce::PNGImageFormat().writeImageToStream (img, out);
        std::printf ("%dx%d -> %s\n", img.getWidth(), img.getHeight(), argv[2]);
        return 0;
    }

    int fails = 0, checks = 0;
    const float raws[] = { 0.0f, 0.259f, 0.499f, 0.51f, 0.68f, 1.0f };
    for (auto* prm : p->getParameters())
    {
        // 1. whole steps
        if (prm->isDiscrete())
            for (float v : raws)
            {
                prm->setValue (v); ++checks;
                const float g = prm->getValue(), steps = (float) (prm->getNumSteps() - 1), snapped = std::round (g * steps) / steps;
                if (std::abs (g - snapped) > 1.0e-6f) { ++fails; std::printf ("FAIL %-28s setValue(%.3f) left %.4f, not a whole step\n", prm->getName (64).toRawUTF8(), v, g); break; }
            }
        // 2. state restoration
        for (float v0 : { 0.0f, 1.0f })
            for (float v1 : raws)
            {
                prm->setValueNotifyingHost (v0); pump();
                juce::MemoryBlock s; p->getStateInformation (s);
                prm->setValueNotifyingHost (v1); pump();
                p->setStateInformation (s.getData(), (int) s.getSize()); ++checks;
                if (std::abs (prm->getValue() - v0) > 0.1f)
                {
                    ++fails; std::printf ("FAIL %-28s saved %.0f, raw %.3f written, restored to %.4f\n", prm->getName (64).toRawUTF8(), v0, v1, prm->getValue());
                    break;
                }
            }
    }
    std::printf ("%d parameters, %d checks, %d failed\n", p->getParameters().size(), checks, fails);
    return fails ? 1 : 0;
}
