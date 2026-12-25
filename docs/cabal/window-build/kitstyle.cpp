// Private harness for CUE: the real window, real audio blocks, real mouse events.
#ifndef CABAL_FX
#define CABAL_FX 0
#endif
#include "plugins/instruments/Cabal/Source/CabalProcessor.h"
#include "plugins/instruments/Cabal/Source/CabalEditor.h"
#include <dlfcn.h>
using namespace cnc; using namespace cnc::ui;
static void save (juce::Component& c, juce::File f, float s) { const auto i = c.createComponentSnapshot (c.getLocalBounds(), true, s); f.deleteFile(); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (i, o); std::printf ("%s\n", f.getFullPathName().toRawUTF8()); }
static void faults (juce::Component& c, juce::String path) { auto name = [] (juce::Component& x) { return x.getTitle().isNotEmpty() ? x.getTitle() : juce::String (typeid (x).name()); }; for (int i = 0; i < c.getNumChildComponents(); ++i) { auto* a = c.getChildComponent (i); if (! a->isVisible()) continue; if (! c.getLocalBounds().contains (a->getBounds())) std::printf ("  OUT %s/%s %s\n", path.toRawUTF8(), name (*a).toRawUTF8(), a->getBounds().toString().toRawUTF8()); for (int j = i + 1; j < c.getNumChildComponents(); ++j) { auto* b = c.getChildComponent (j); if (! b->isVisible()) continue; const auto x = a->getBounds().getIntersection (b->getBounds()); if (x.getWidth() > 1 && x.getHeight() > 1 && ! a->getBounds().contains (b->getBounds()) && ! b->getBounds().contains (a->getBounds())) std::printf ("  OVER %s/%s [%s] %s [%s]\n", path.toRawUTF8(), name (*a).toRawUTF8(), a->getBounds().toString().toRawUTF8(), name (*b).toRawUTF8(), b->getBounds().toString().toRawUTF8()); } faults (*a, path + "/" + name (*a)); } }
static juce::StringArray words;
static void check (const char* w, const juce::String& s, float n, float have) { words.addIfNotAlreadyThere (juce::String (w) + " \"" + s + "\" " + juce::String (n, 1) + " in " + juce::String (have, 1)); }
#include "hand.h"
#include "cue.h"
extern "C" int shotRun (const char* dir, const char* what)
{
    CabalProcessor p; p.setPlayConfigDetails (CABAL_FX ? 2 : 0, 2, 48000, 480); p.prepareToPlay (48000, 480); std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditorIfNeeded()); auto* w = dynamic_cast<Editor*> (ed.get()); if (! w) return 2; w->setSize (1280, 820);
    juce::AudioBuffer<float> b (2, 480); int blk = 0; auto run = [&] (int n) { for (int i = 0; i < n; ++i, ++blk) { juce::MidiBuffer m; b.clear(); if (CABAL_FX) for (int c = 0; c < 2; ++c) for (int s = 0; s < 480; ++s) b.setSample (c, s, 0.2f * std::sin ((float) (blk * 480 + s) * 0.0144f) * (float) ((blk / 30) & 1)); p.processBlock (b, m); if (! std::isfinite (b.getMagnitude (0, 480))) std::printf ("NaN\n"); if (blk % 3 == 0) if (ed) if (auto* e = dynamic_cast<Editor*> (ed.get())) e->inner().tick(); if (blk % 20 == 0) { p.engine().service(); if (p.engine().needsPrepare()) p.prepareToPlay (48000, 480); } } };
    cue (ed, p, run, juce::File (dir), juce::String (what)); ed.reset(); for (auto& s : words) std::printf ("%s\n", s.toRawUTF8()); return 0;
}
