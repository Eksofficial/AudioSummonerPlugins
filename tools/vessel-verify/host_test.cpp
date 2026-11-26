// Plugin-level checks on the real VesselProcessor (JUCE, in process, no DAW). Built by tools/vessel-verify/CMakeLists.txt.
//   1. a discrete parameter (toggle, choice) written with a fractional value, as a host's fuzz or a stepped lane can, holds a whole step
//   2. the state round trip pluginval's "Plugin state restoration" does: set a parameter, save, write another value, restore:
//      the parameter must be back (within 0.1), for every parameter and several values (as a host or pluginval writes them)
//   3. a NaN and an Inf input sample in the real processor (default settings and the first three programs): the output must be finite again within
//      a second (needs Traits kSanitizeInput; a plugin without it stays poisoned and fails here)
#include <juce_audio_processors/juce_audio_processors.h>
#include "SkProcessor.h"
#include <cxxabi.h>
#include <cmath>
#include <cstdio>
#include <limits>
#include <cstdlib>
#include <functional>
#include <typeinfo>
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

    // --shot FILE.png [scale [sizeFactor [dump.json]]]: the editor of the real processor (the plugin's own code path) drawn to a PNG (run under
    // xvfb-run). sizeFactor resizes the window first (1 = default, 0.7 = the smallest the kit allows); dump.json lists every component with its
    // bounds in the editor's own coordinates (for tools/vessel-verify/ui_check.py)
    if (argc > 2 && std::string (argv[1]) == "--shot")
    {
        // SHOT_SET=id=value,id=value: set parameters (by id, in their own units) before the window opens, e.g. SHOT_SET=splash=60,pool=-50,heat=40
        if (const char* ss = std::getenv ("SHOT_SET"))
            for (const auto& kv : juce::StringArray::fromTokens (juce::String (ss), ",", ""))
            {
                const auto parts = juce::StringArray::fromTokens (kv, "=", "");
                if (parts.size() == 2)
                    for (auto* prm : p->getParameters())
                        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm); rp != nullptr && rp->paramID == parts[0])
                            rp->setValueNotifyingHost (rp->convertTo0to1 ((float) parts[1].getDoubleValue()));
            }
        // SHOT_PLAY=<amplitude>: first run 2 s of a two-tone signal (100 Hz + 3 kHz) of that amplitude through the processor, so the tank, the
        // zone gains and the output meter have something to show (2.0 or more drives the limiter)
        if (const char* pl = std::getenv ("SHOT_PLAY"))
        {
            const float amp = (float) std::atof (pl); juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi; long t = 0;
            for (int blk = 0; blk < 190; ++blk)
            {
                for (int i = 0; i < 512; ++i, ++t) { const float x = amp * (0.6f * std::sin (6.2831853f * 100.0f * (float) t / 48000.0f) + 0.4f * std::sin (6.2831853f * 3000.0f * (float) t / 48000.0f)); buf.setSample (0, i, x); buf.setSample (1, i, x); }
                p->processBlock (buf, midi);
            }
        }
        // SHOT_COMMAND=<n>[,<seconds>]: send the plugin's command n (Castbound: 0 = cast), then run that many seconds (default 1.2) of a 220 Hz tone so the effect is under way
        if (const char* sc = std::getenv ("SHOT_COMMAND"))
        {
            const auto parts = juce::StringArray::fromTokens (juce::String (sc), ",", "");
            if (auto* sp = dynamic_cast<sk::SkProcessorBase*> (p.get())) sp->sendCommand (parts[0].getIntValue());
            const int blocks = (int) ((parts.size() > 1 ? parts[1].getDoubleValue() : 1.2) * 48000.0 / 512.0); juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi; long t = 0;
            for (int blk = 0; blk < blocks; ++blk)
            {
                for (int i = 0; i < 512; ++i, ++t) { const float x = 0.3f * std::sin (6.2831853f * 220.0f * (float) t / 48000.0f); buf.setSample (0, i, x); buf.setSample (1, i, x); }
                p->processBlock (buf, midi);
            }
        }
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
        ed->setVisible (true); pump(); if (std::getenv ("SHOT_PLAY")) { pump(); pump(); }
        if (std::getenv ("SHOT_COMMAND")) for (int k = 0; k < 12; ++k) pump();   // the editor's timer ticks (easing, glows) before the picture
        const float scale = argc > 3 ? (float) std::atof (argv[3]) : 2.0f, sizeF = argc > 4 ? (float) std::atof (argv[4]) : 1.0f;
        if (sizeF != 1.0f) { ed->setSize (juce::roundToInt ((float) ed->getWidth() * sizeF), juce::roundToInt ((float) ed->getHeight() * sizeF)); pump(); pump(); }
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale);
        juce::File f (argv[2]); f.deleteFile(); juce::FileOutputStream out (f);
        juce::PNGImageFormat().writeImageToStream (img, out);
        std::printf ("%dx%d (window %dx%d) -> %s\n", img.getWidth(), img.getHeight(), ed->getWidth(), ed->getHeight(), argv[2]);
        if (argc > 5)
        {
            FILE* fp = std::fopen (argv[5], "w"); std::fprintf (fp, "{\"window\":[%d,%d],\"scale\":%g,\"components\":[\n", ed->getWidth(), ed->getHeight(), (double) scale);
            bool first = true;
            std::function<void (juce::Component&, int)> walk = [&] (juce::Component& c, int depth)
            {
                for (auto* ch : c.getChildren())
                {
                    if (! ch->isVisible()) continue;
                    const auto b = ed->getLocalArea (ch, ch->getLocalBounds());
                    int st = 0; char* dm = abi::__cxa_demangle (typeid (*ch).name(), nullptr, nullptr, &st);
                    juce::String tip; if (auto* tc = dynamic_cast<juce::SettableTooltipClient*> (ch)) tip = tc->getTooltip().substring (0, 40).replaceCharacters ("\"\\\n", "'/ ");
                    std::fprintf (fp, "%s{\"cls\":\"%s\",\"x\":%d,\"y\":%d,\"w\":%d,\"h\":%d,\"depth\":%d,\"tip\":\"%s\"}", first ? "" : ",\n", dm ? dm : "?", b.getX(), b.getY(), b.getWidth(), b.getHeight(), depth, tip.toRawUTF8());
                    std::free (dm); first = false;
                    walk (*ch, depth + 1);
                }
            };
            walk (*ed, 0); std::fprintf (fp, "\n]}\n"); std::fclose (fp);
        }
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
    // 3. NaN / Inf input
    {
        const int nch = std::max (2, std::max (p->getTotalNumInputChannels(), p->getTotalNumOutputChannels()));
        for (int prog = -1; prog < std::min (3, p->getNumPrograms()); ++prog)
            for (float bad : { std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity() })
            {
                if (prog >= 0) p->setCurrentProgram (prog); pump();
                p->reset(); p->prepareToPlay (48000.0, 512);
                juce::AudioBuffer<float> b (nch, 512); juce::MidiBuffer m; bool poisoned = false; long n = 0;
                for (int blk = 0; blk < 120; ++blk)   // 1.3 s; the bad sample is in block 20
                {
                    b.clear(); for (int c = 0; c < std::min (2, nch); ++c) for (int i = 0; i < 512; ++i) b.setSample (c, i, 0.3f * std::sin (0.03f * (float) (n + i)));
                    if (blk == 20) for (int c = 0; c < std::min (2, nch); ++c) b.setSample (c, 100, bad);
                    p->processBlock (b, m); n += 512;
                    if (blk >= 100) for (int c = 0; c < nch; ++c) for (int i = 0; i < 512; ++i) if (! std::isfinite (b.getSample (c, i))) poisoned = true;
                }
                ++checks; if (poisoned) { ++fails; std::printf ("FAIL NaN/Inf input (%s, program %d): the output is still not finite a second later\n", std::isnan (bad) ? "NaN" : "Inf", prog); }
            }
    }
    std::printf ("%d parameters, %d checks, %d failed\n", p->getParameters().size(), checks, fails);
    return fails ? 1 : 0;
}
