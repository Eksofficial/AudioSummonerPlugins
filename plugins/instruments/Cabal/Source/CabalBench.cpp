// Cabal Bench: Cabal's own processor and engine with a small window that shows one thing at a time: a source, the two filters or one
// effect, with two envelopes and two LFOs. To judge each of them without the rest of Cabal. Built by plugins/instruments/CabalBench
// (the instrument: the filter or effect is fed by the source) and CabalBenchFX (a track effect: filters and effects on the track).
#include "CabalProcessor.h"      // first: it brings in the flags
#if CABAL_BENCH
#include "CabalEditor.h"
#include "CabalLook.h"
#include <juce_audio_utils/juce_audio_utils.h>

using namespace cnc;

//============================================================================== the clean bench
void CabalProcessor::benchDefaults()
{
    front.setOn (false);
    for (int l = 0; l < kLayers; ++l) change (layerS (l, sEngine), (float) (l == 0 ? (kFxBuild ? eNoise : eStrings) : eEmpty));
    // on a track, layer 1 is the silent note that keeps the modulators running (CabalDsp.h)
    change (layerP (0, lMute), kFxBuild ? 1.0f : 0.0f);
#if CABAL_FX
    change (pInTrig, 1);
#endif
    change (glob (uSubFilter), 0); change (glob (uMonoLow), 0); change (glob (uStopSilent), 0);
    benchSet (kFxBuild ? bEffect : bSource, xReverb);
    settle(); back.clear(); fwd.clear();
}
void CabalProcessor::benchSet (int mode, int effect)
{
    for (int f = 0; f < kFx; ++f) change (fxOn (f), mode == bEffect && f == effect ? 1.0f : 0.0f);
    change (filterS (0, gOn), mode == bFilter ? 1.0f : 0.0f); change (filterS (1, gOn), 0);
#if CABAL_FX
    change (pInFilter, mode == bFilter ? 100.0f : 0.0f);
#endif
}

namespace cnc::ui
{
    namespace
    {
        constexpr int kBenchW = 1280, kBenchH = 864, kTop = 64, kMainH = 562, kModY = 636, kModH = 188;

        struct BenchWindow : juce::Component, juce::FileDragAndDropTarget, private juce::Timer
        {
            explicit BenchWindow (CabalProcessor& p) : h (p)
            {
                setOpaque (true); setSize (kBenchW, kBenchH); setLookAndFeel (&benchSkin()); h.root = this; h.goTo = [] (int) {}; h.v = {}; p.copyView (h.v);
                // the mode is read back from what is switched on, so that a reopened project shows what it plays
                effect = xReverb; mode = kFxBuild ? CabalProcessor::bEffect : CabalProcessor::bSource;
                if (h.on (filterS (0, gOn))) mode = CabalProcessor::bFilter;
                for (int f = 0; f < kFx; ++f) if (h.on (fxOn (f))) { mode = CabalProcessor::bEffect; effect = f; break; }
                h.p.engine().show (0, 0); build(); startTimerHz (30);
            }
            ~BenchWindow() override { stopTimer(); setLookAndFeel (nullptr); }

            void build()
            {
                parts.clear(); panels.clear(); keyboard.reset(); h.layer = 0;
                const float left = kFxBuild ? 16.0f : 150.0f;
                if (! kFxBuild) add<Button> (R (left, 16, 100, 32), "Source", [this] { go (CabalProcessor::bSource, effect); }).on = [this] { return mode == CabalProcessor::bSource; };
                add<Button> (R (254, 16, 100, 32), "Filter", [this] { go (CabalProcessor::bFilter, effect); }).on = [this] { return mode == CabalProcessor::bFilter; };
                add<Button> (R (358, 16, 100, 32), "Effect", [this] { go (CabalProcessor::bEffect, effect); }).on = [this] { return mode == CabalProcessor::bEffect; };
                if (mode == CabalProcessor::bEffect)
                {
                    auto& m = add<Menu> (R (474, 16, 200, 32), effectNames(), [this] { return effect; }, [this] (int f) { go (CabalProcessor::bEffect, f); });
                    m.tip = "The effect on the bench.";
                    add<ModulePill> (R (686, 20, 184, 24), -1, effect);
                }
                if (mode == CabalProcessor::bSource) add<ModulePill> (R (474, 20, 184, 24), 0, -1);
                auto& reset = add<Button> (R (1150, 16, 114, 32), "Clean bench", [this] { h.p.benchDefaults(); mode = kFxBuild ? CabalProcessor::bEffect : CabalProcessor::bSource; effect = xReverb; h.remake(); again = true; });
                reset.tip = "Everything off again, and the modulation gone.";

                const float fxX = kFxBuild ? 16.0f : 700.0f;
                if (! kFxBuild)
                {
                    auto s = makeSynthPanel (h); s->setBounds (16, kTop, mode == CabalProcessor::bSource ? kBenchW - 32 : 668, kMainH); hold (std::move (s));
                }
                if (mode == CabalProcessor::bFilter) { auto f = makeFilterPanel (h); f->setBounds ((int) fxX, kTop, 564, kMainH); hold (std::move (f)); }
                if (mode == CabalProcessor::bEffect) { cryptShow (effect); auto e = makeEffectPanel (h); e->setBounds ((int) fxX + 2, kTop, kPopW, kMainH); hold (std::move (e)); }
#if CABAL_FX
                {
                    auto in = std::make_unique<Panel> (h, std::vector<Panel::Tab> { { "Track", col (T().accent) } }, [] (Panel& q, int)
                    {
                        const Col k = col (T().accent);
                        q.dial (pInLevel, 112, 90, 30, "Input level", k); q.dial (pInMix, 272, 90, 30, "Mix", k); q.dial (pMain, 432, 90, 30, "Output", k);
                        q.toggle (R (40, 180, 200, 26), "Hits restart the envelopes", pInTrig);
                        q.dial (pInThresh, 112, 270, 26, "Hit level", k); q.dial (pInHold, 272, 270, 26, "Hit length", k);
                        q.note (R (40, 330, 560, 20), "The LFOs run all the time. The envelopes start again on every hit louder than Hit level.", col (T().muted), 12);
                    });
                    in->setBounds (600, kTop, 664, kMainH); hold (std::move (in));
                }
#else
                keyboard = std::make_unique<juce::MidiKeyboardComponent> (h.p.keys, juce::MidiKeyboardComponent::horizontalKeyboard);
                keyboard->setKeyWidth (22); keyboard->setLowestVisibleKey (36); keyboard->setBounds (16, 828, 1248, 32); addAndMakeVisible (*keyboard);
#endif
                for (int i = 0; i < 2; ++i) { auto m = makeModPanel (h, i); m->setBounds (16 + 626 * i, kModY, 622, kModH); hold (std::move (m)); }
                for (auto* q : panels) q->make();
                repaint();
            }

            void paint (G& g) override
            {
                g.fillAll (col (T().bg));
                if (! kFxBuild) text (g, "Cabal Bench", R (18, 14, 130, 36), fell (21), col (T().text));
                else text (g, "Cabal Bench FX", R (480 + 420, 14, 230, 36), fell (21), col (T().text));
                if (! kFxBuild) text (g, h.status, R (884, 16, 258, 32), plex (11.5f), col (T().muted), Just::centredRight);
                else text (g, h.status, R (16, kBenchH - 28, kBenchW - 32, 20), plex (11.5f), col (T().muted));
            }
            void paintOverChildren (G& g) override
            {
                if (h.dragSrc <= 0) return;
                const R r (h.dragAt.x + 10, h.dragAt.y - 10, 66, 20); g.setColour (col (T().panel)); g.fillRect (r);
                g.setColour (srcCol (h.dragSrc)); g.drawRect (r, 1.0f); text (g, srcName (h.dragSrc), r, plex (11, 1), col (T().text), Just::centred);
            }

            bool isInterestedInFileDrag (const juce::StringArray& f) override { for (const auto& s : f) if (h.p.readsFile (s)) return true; return false; }
            void filesDropped (const juce::StringArray& f, int, int) override { h.p.importSounds (f, 0); }

            Host h; int mode = 0, effect = 0, built = 0, quiet = 0; bool again = false; juce::String said;
            std::vector<std::unique_ptr<Ctl>> parts; std::vector<Panel*> panels; std::unique_ptr<juce::MidiKeyboardComponent> keyboard;

        private:
            template <class C, class... A> C& add (R r, A&&... a)
            {
                auto u = std::make_unique<C> (h, std::forward<A> (a)...); auto& c = *u; c.setBounds (r.toNearestInt()); addAndMakeVisible (c); parts.push_back (std::move (u)); return c;
            }
            void hold (std::unique_ptr<Panel> p) { addAndMakeVisible (*p); panels.push_back (p.get()); parts.push_back (std::move (p)); }
            static juce::StringArray effectNames() { juce::StringArray s; for (const char* n : { "Drive", "Chorus", "Transient", "EQ", "Compressor", "Tape stop", "Delay", "Grain", "Afterimage", "Reverb" }) s.add (n); return s; }   // in the order of cnc::Fx
            // never from inside a child's own click: the children are remade at the next tick
            void go (int m, int f) { h.p.benchSet (m, f); mode = m; effect = f; again = true; }

            void timerCallback() override
            {
                h.p.copyView (h.v); quiet = h.v.voices > 0 ? 0 : quiet + 1; h.sounding = kFxBuild || quiet < 60; ++h.beat;
                if (const auto m = h.p.takeMessage(); m.isNotEmpty()) h.status = m;
                if (const int n = h.p.generation(); n != built) { built = n; h.rebuild = true; }
                const bool free = juce::Component::getNumCurrentlyModalComponents() == 0 && ! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown();
                if (again && free) { again = false; h.rebuild = false; build(); }
                else if (h.rebuild && free) { h.rebuild = false; for (auto* q : panels) q->make(); }
                if (h.dragSrc > 0 && h.dragOver != nullptr) h.dragOver->repaint();
                for (auto& c : parts) if (c->isVisible()) c->tick();
                if (h.status != said) { said = h.status; repaint(); }
            }
        };

        struct BenchEditor : juce::AudioProcessorEditor
        {
            explicit BenchEditor (CabalProcessor& p) : juce::AudioProcessorEditor (&p), pr (p), skin (benchSkin()), w (p)
            {
                addAndMakeVisible (w); setResizable (true, true); setResizeLimits (kBenchW * 3 / 4, kBenchH * 3 / 4, kBenchW * 2, kBenchH * 2);
                if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) kBenchW / kBenchH);
                const float s = juce::jlimit (0.75f, 2.0f, p.uiScale); setSize (juce::roundToInt (kBenchW * s), juce::roundToInt (kBenchH * s)); pr.windowUp = true;
            }
            ~BenchEditor() override { pr.windowUp = false; }
            void resized() override { const float s = (float) getWidth() / kBenchW; w.setTransform (juce::AffineTransform::scale (s)); pr.uiScale = s; }
            CabalProcessor& pr; juce::LookAndFeel& skin; BenchWindow w;
        };
    }

    juce::AudioProcessorEditor* makeBenchWindow (CabalProcessor& p) { return new BenchEditor (p); }
}
#endif
