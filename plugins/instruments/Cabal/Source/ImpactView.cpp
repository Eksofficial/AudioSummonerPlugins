// The front's window: the six instruments (the drawings of docs/mockups/cabal/panels.mjs). One component: it draws everything and takes the mouse itself.
#include "ImpactView.h"
#include "CabalToys.h"
#include "CabalFonts.h"      // (the card machines' pictures are in the same binary data as the fonts)

namespace cnc::ui
{
    namespace
    {
        namespace im = cnc::impact;
        constexpr int kSlot[im::kParts] = { 2, 1, 0, 7 };                     // the parts' colours: yellow, blue, rose, green
        // the living machines of the cards: a strip of frames each (art/impact_machines.py), 0 at rest, 1 struck, then settling
        constexpr int kMachineFrames = 12; constexpr double kMachineFps = 22.0;
        const char* const kMachineStrip[im::kMachines] = { "impact_testudo_png", "impact_caltrop_png", "impact_palisade_png", "impact_stones_png", "impact_springald_png", "impact_deadfall_png" };
        constexpr int kToyW = 134, kToyH = 84;      // a pixel toy on its card, drawn at a whole multiple of this
        const char* const kPlace[im::kInstruments] = { "hit", "pass", "call", "machine", "spell", "place" };

        class Front : public juce::Component, public juce::FileDragAndDropTarget, public juce::TooltipClient, private juce::Timer
        {
        public:
            Front (CabalProcessor& q, std::function<void()> w, std::function<void (bool)> t) : p (q), rig (q.impact()), workshop (std::move (w)), theme (std::move (t))
            {
                setSize (1280, 820); setOpaque (true); setWantsKeyboardFocus (true); setTitle ("Cabal");
                cfg = rig.settings(); rig.setOn (true); startTimerHz (30);
                for (int m = 0; m < im::kMachines; ++m) { int size = 0; if (const char* data = CabalFonts::getNamedResource (kMachineStrip[m], size)) strip[(size_t) m] = juce::ImageCache::getFromMemory (data, size); }
            }
            ~Front() override { setLookAndFeel (nullptr); }

            // what is under the mouse, said in a line
            juce::String getTooltip() override
            {
                const P2 at = mouse; if (dragging()) return {};
                static const char* const help[im::kInstruments][im::kBig] = {
                    { "How big the thing is: bigger is lower and longer", "How hard the two things are", "How much weight falls under it", "How hard it is driven", "How far apart the pieces land", "How long it takes to die away" },
                    { "How fast it goes by", "How big the moving thing is", "How close to your ear it passes", "How far the pitch drops as it passes", "How unsteady the air is", "How long the wake lasts" },
                    { "How big the creature is", "How rough and angry the voice is", "Higher or lower", "How far the mouth opens", "How much spit and gurgle", "How long it goes on" },
                    { "How fast the loop runs", "Bigger is lower", "How hard it is working", "How unsteady it is", "How many small things fall on top", "How far every other beat is pushed late" },
                    { "How strong the spell is", "Clean tone or broken", "How long it gathers before it goes", "How much glitter it throws", "How dark it sounds", "How long it hangs after" },
                    { "How far away the walls are", "How much goes on", "How hard the weather blows", "How much moves close by", "How uneasy it feels", "How long before it comes round" } };
                static const char* const extra[4] = { "Trailer size: a crack, a blast and a long tail under the sound", "A low note that swells in under it, with no kick", "Squashes it up and down so every detail is loud", "Left of the middle takes the highs away, right takes the lows away" };
                for (int k = 0; k < kBigShown; ++k) if (at.getDistanceFrom (bigAt (k)) < 46) return k < im::kBig ? help[cfg.instrument][k] : extra[k - im::kBig];
                for (int q = 0; q < im::kParts; ++q)
                {
                    if (at.getDistanceFrom (knobAt (q, 0)) < 22) return Str (def().part[q]) + ": its " + Str (def().knob[q]).toLowerCase();
                    if (at.getDistanceFrom (knobAt (q, 1)) < 22) return "How loud this card is";
                    if (cfg.part[(size_t) q].fx >= 0 && at.getDistanceFrom (knobAt (q, 2)) < 22) return "How much of the effect";
                    if (muteKey (q, 0).contains (at)) return "Silence this card";
                    if (muteKey (q, 1).contains (at)) return "Hear this card alone";
                    if (sourceKey (q, 0).contains (at)) return "What makes the sound: pick another, or drag an audio file onto the card";
                    if (fxKey (q, 0).contains (at)) return "An effect for this card only";
                    if (card (q).contains (at)) return Str (def().job[q]);
                }
                if (farTrack.expanded (8).contains (at)) return "How far away it is heard from";
                if (playKey.contains (at)) return "Play it (space bar)";
                if (takesKey.contains (at)) return "Save eight versions that differ a little, as files";
                if (toKey.contains (at)) return "Put this sound on an empty layer of the Workshop, to build on it";
                if (dragKey.contains (at)) return "Drag the sound from here into your project";
                if (exportKey.contains (at)) return "Save the sound as a WAV file";
                if (diceKey.contains (at)) return "Pick sources and settings at random";
                if (saveKey.contains (at)) return "Keep this as your own preset";
                if (wsKey.contains (at)) return "The full synth, to design sounds from the ground up";
                if (screen.contains (at)) return "Click to play. Drag the round handle to shape the sound";
                return {};
            }

        private:
            // ---------- where everything is
            juce::TooltipWindow tips { this, 600 };
            static R tab (int i) { return { 232.0f + 112.0f * (float) i, 18, 108, 36 }; }
            static R card (int q) { return { 20.0f + 312.0f * (float) q, 358, 304, 254 }; }
            static P2 knobAt (int q, int j) { return { card (q).getX() + 56 + 96.0f * (float) j, 572 }; }
            static R picture (int q) { return { card (q).getX() + 10, 412, 284, 84 }; }
            static constexpr int kBigShown = im::kBig + 4;      // the instrument's six, then Epic, Bass, OTT, Filter
            static P2 bigAt (int k) { return { 82.0f + 123.5f * (float) k + (k >= im::kBig ? 5.0f : 0.0f), 680 }; }
            float& bigValue (int k) { return k < im::kBig ? cfg.big[(size_t) k] : k == im::kBig ? cfg.epic : k == im::kBig + 1 ? cfg.bass : k == im::kBig + 2 ? cfg.ott : cfg.cut; }
            static R muteKey (int q, int solo) { return { card (q).getX() + 230 + 32.0f * (float) solo, 370, 26, 26 }; }
            static R sourceKey (int q, int which) { const float x = card (q).getX(); return which < 0 ? R (x + 14, 500, 24, 22) : which > 0 ? R (x + 266, 500, 24, 22) : R (x + 42, 500, 220, 22); }
            static R fxKey (int q, int which) { return sourceKey (q, which).translated (0, 25); }
            const R wsKey { 1022, 16, 178, 36 }, gearKey { 1212, 16, 46, 36 }, prevKey { 20, 70, 36, 34 }, nameKey { 62, 70, 250, 34 }, nextKey { 318, 70, 36, 34 }, saveKey { 362, 70, 80, 34 }, diceKey { 448, 70, 110, 34 },
                    screen { 20, 114, 1240, 232 }, playKey { 20, 768, 150, 40 }, takesKey { 180, 768, 110, 40 }, farTrack { 400, 779, 240, 20 }, toKey { 862, 768, 146, 40 }, dragKey { 1020, 768, 110, 40 }, exportKey { 1140, 768, 120, 40 }, phraseKey { 1022, 114 + 6, 232, 26 };
            static constexpr float kX0 = 60, kWide = 1170;      // where the picture's time runs

            const im::Def& def() const { return im::kDef[cfg.instrument]; }
            int count() const { return (int) im::presets (cfg.instrument).size(); }
            bool loops() const { return cfg.instrument == im::iMachine || cfg.instrument == im::iWorld; }

            // ---------- drawing
            void key (G& g, R r, const Str& s, bool on = false, const juce::Font* f = nullptr, bool quiet = false)
            {
                const bool hot = r.contains (mouse) && ! dragging();
                g.setColour (on ? col (T().accent) : col (T().text, hot ? 0.08f : 0.0f)); g.fillRoundedRectangle (r, 6);
                g.setColour (col (on ? T().accent : T().line)); g.drawRoundedRectangle (r.reduced (0.5f), 6, 1);
                text (g, s, r.reduced (2, 0), f != nullptr ? *f : fell (15), on ? inkOn (col (T().accent)) : col (quiet ? T().muted : T().text), Just::centred);
            }
            void knob (G& g, P2 c, float rad, float v, const Str& name, Col k, bool big, bool off = false)
            {
                const float from = juce::MathConstants<float>::pi * 1.25f, span = juce::MathConstants<float>::pi * 1.5f, w = big ? 5.0f : 3.0f;
                const auto arc = [&] (float to) { juce::Path a; a.addCentredArc (c.x, c.y, rad, rad, 0, from, to, true); return a; };
                if (off) k = col (T().muted, 0.4f);
                g.setColour (k.withAlpha (0.10f)); g.fillEllipse (R (c.x, c.y, 0, 0).expanded (rad - 5));
                g.setColour (col (T().line)); g.strokePath (arc (from + span), juce::PathStrokeType (w));
                g.setColour (k); g.strokePath (arc (from + span * juce::jmax (0.001f, v)), juce::PathStrokeType (w));
                const float a = from + span * v; g.setColour (col (off ? T().muted : T().text)); g.fillEllipse (R (c.x + rad * std::sin (a), c.y - rad * std::cos (a), 0, 0).expanded (big ? 5.0f : 3.5f));
                if (big) text (g, Str (juce::roundToInt (v * 100)), R (c.x - 30, c.y - 10, 60, 20), mono (15), col (T().text), Just::centred);
                text (g, name, R (c.x - 60, c.y + rad + (big ? 9.0f : 6.0f), 120, 18), fell (big ? 15.0f : 12.0f).withExtraKerningFactor (0.14f), col (off ? T().muted : T().text), Just::centred);
            }
            void paint (G& g) override
            {
                g.fillAll (col (T().bg));
                text (g, "Audio Summoner . Rite", R (24, 8, 180, 14), fell (12).withExtraKerningFactor (0.06f), col (T().text));
                text (g, "CABAL", R (22, 20, 190, 36), fell (36).withExtraKerningFactor (0.06f), col (T().text));
                for (int i = 0; i < im::kInstruments; ++i)
                {
                    const R r = tab (i); const bool me = i == cfg.instrument;
                    text (g, im::kDef[i].name, r, fell (22).withExtraKerningFactor (0.06f), me ? col (T().accent) : col (r.contains (mouse) ? T().text : T().muted), Just::centred);
                    if (me) { g.setColour (col (T().accent)); g.fillRect (r.withTrimmedTop (r.getHeight() - 3)); }
                }
                key (g, wsKey, "Open the Workshop"); key (g, gearKey, "");
                {
                    const P2 c = gearKey.getCentre(); g.setColour (col (T().text)); juce::Path cog; cog.addEllipse (R (c.x, c.y, 0, 0).expanded (5.5f)); g.strokePath (cog, juce::PathStrokeType (2.4f));
                    for (int i = 0; i < 8; ++i) { const float a = juce::MathConstants<float>::twoPi * (float) i / 8.0f; g.drawLine (c.x + 6.0f * std::cos (a), c.y + 6.0f * std::sin (a), c.x + 9.0f * std::cos (a), c.y + 9.0f * std::sin (a), 2.6f); }
                }
                const auto nf = fell (19), pf = plex (14);
                key (g, prevKey, "<"); key (g, nameKey, rig.name() + (edited() ? " *" : ""), false, &nf); key (g, nextKey, ">"); key (g, saveKey, "Save"); key (g, diceKey, "Surprise me");
                if (note.isNotEmpty()) text (g, note, R (576, 70, 684, 34), pf, col (T().muted), Just::centredRight);
                paintScreen (g);
                if (const int k = juce::jlimit (1, 3, juce::roundToInt (g.getInternalContext().getPhysicalPixelScaleFactor())); k != crisp) { crisp = k; drawToys (clock()); }
                for (int q = 0; q < im::kParts; ++q) paintCard (g, q);
                g.setColour (col (T().panel)); g.fillRoundedRectangle (R (20, 622, 1240, 136), 14); g.setColour (col (T().line)); g.drawRoundedRectangle (R (20, 622, 1240, 136).reduced (0.5f), 14, 1);
                const std::uint32_t tint[im::kBig] = { T().accent, T().slot[2], T().slot[0], T().accent, T().slot[7], T().slot[1] };
                for (int k = 0; k < im::kBig; ++k) knob (g, bigAt (k), 36, cfg.big[(size_t) k], def().big[k], col (tint[k]), true);
                g.setColour (col (T().line)); g.fillRect (R ((bigAt (im::kBig - 1).x + bigAt (im::kBig).x) * 0.5f, 636, 1, 108));
                { static const char* const n[4] = { "Epic", "Bass", "OTT", "Filter" }; const std::uint32_t c[4] = { T().accent, T().slot[1], T().slot[2], T().slot[7] }; for (int k = im::kBig; k < kBigShown; ++k) knob (g, bigAt (k), 36, bigValue (k), n[k - im::kBig], col (c[k - im::kBig]), true); }
                if (cfg.instrument == im::iCreature) key (g, phraseKey, "Phrase: " + Str (im::kPhraseName[cfg.phrase]));
                const auto big = fell (19);
                key (g, playKey, loops() ? (rig.looping() ? "Stop" : "Play loop") : "Play", true, &big); key (g, takesKey, "8 Takes"); key (g, dragKey, "Drag WAV"); key (g, toKey, "To Workshop"); key (g, exportKey, "Export");
                text (g, "Distance", R (322, 779, 72, 18), fell (15), col (T().muted));
                const float away = std::log (cfg.distance) / std::log (50.0f), x = farTrack.getX() + away * farTrack.getWidth();
                g.setColour (col (T().line)); g.fillRoundedRectangle (farTrack.withSizeKeepingCentre (240, 4), 2); g.setColour (col (T().accent)); g.fillRect (R (farTrack.getX(), 787, x - farTrack.getX(), 4));
                g.setColour (col (T().text)); g.fillEllipse (R (x, 789, 0, 0).expanded (8));
                text (g, Str (juce::roundToInt (cfg.distance)) + " m", R (654, 779, 60, 20), mono (13), col (T().text));
                if (fresh()) { text (g, "peak " + Str (shown->peakDb, 1) + " dB", R (722, 770, 130, 18), mono (11), col (T().muted), Just::centredRight); text (g, "loudest " + Str (shown->loudDb, 1) + " dB", R (722, 788, 130, 18), mono (11), col (T().muted), Just::centredRight); }
            }

            // ---------- the picture
            bool fresh() const { return shown != nullptr && shown->instrument == cfg.instrument; }
            float xAt (double share) const { return screen.getX() + kX0 - 20 + (float) share * kWide; }
            void mark (G& g, float x, const Str& s) { g.setColour (col (T().accent)); g.fillRect (R (x, screen.getY() + 14, 2, 204)); if (s.isNotEmpty()) text (g, s, R (x + 8, screen.getY() + 12, 120, 14), plex (12), col (T().accent)); }
            P2 handle() const
            {
                const float mid = screen.getCentreY(); if (! fresh()) return { -100, -100 };
                const double secs = shown->seconds();
                switch (cfg.instrument)
                {
                    case im::iImpact: return { xAt (0.35 + 0.55 * cfg.big[5]), mid };
                    case im::iWhoosh: return wayAt (way().pass, way());
                    case im::iCreature: return { xAt (0.62), mid - (cfg.mark - 0.5f) * 150.0f - 60.0f };
                    case im::iMachine: return { xAt (shown->loopTo / shown->sr / secs), screen.getBottom() - 42 };
                    case im::iMagic: return { xAt (go() / secs), screen.getBottom() - 42 };
                    default: return { xAt (1.0), mid };
                }
            }
            // Whoosh from above: you, under the pass (so across is when), ahead of you is up
            float earY() const { return screen.getY() + 172; }
            im::Way way() const { return { cfg, shown->seconds(), im::wayPass (cfg), cfg.bend }; }
            P2 wayAt (double time, const im::Way& w) const { const auto p = w.at (time); return { xAt (w.pass / w.secs) + (float) p.first * 150.0f, earY() - (float) p.second * 30.0f }; }
            double go() const { return std::min (shown->seconds() * 0.7, 0.2 + 2.4 * std::pow ((double) cfg.big[2], 1.5)); }      // when the spell is let go (as ImpactEngine has it)
            void dragScreen (P2 at)
            {
                if (! fresh()) return;
                const double secs = shown->seconds(); const float share = (at.x - xAt (0)) / kWide; const auto unit = [] (double v) { return (float) juce::jlimit (0.0, 1.0, v); };
                switch (cfg.instrument)
                {
                    case im::iImpact: cfg.big[5] = unit ((share - 0.35) / 0.55); break;
                    case im::iWhoosh: cfg.mark = unit ((share - 0.2) / 0.6); cfg.bend = unit (from + (downAt.y - at.y) / 140.0); break;      // across: when it passes. Up and down: the curve
                    case im::iCreature: cfg.mark = unit (0.5 + (screen.getCentreY() - 60.0 - at.y) / 150.0); break;
                    case im::iMachine: cfg.mark = unit (1.0 - (secs - (0.5 + 0.3 * cfg.big[2]) - share * secs) / (0.35 * secs)); break;
                    case im::iMagic: cfg.big[2] = unit (std::pow (std::max (0.0, share * secs - 0.2) / 2.4, 1.0 / 1.5)); break;
                    default: cfg.big[5] = unit (from + (at.x - downAt.x) / 600.0); break;
                }
                rig.set (cfg); repaint();
            }
            void paintScreen (G& g)
            {
                g.setColour (col (Scr().inset)); g.fillRoundedRectangle (screen, 14);
                const float mid = screen.getCentreY(), half = 96;
                if (! fresh()) { text (g, Str ("Making the ") + kPlace[cfg.instrument] + "...", screen, plex (14), col (Scr().muted), Just::centred); return; }
                const double secs = shown->seconds(), every = secs > 12.0 ? 5.0 : secs > 3.0 ? 1.0 : 0.5;
                for (double s = every; s < secs - every * 0.3; s += every)
                {
                    const float x = xAt (s / secs); g.setColour (col (Scr().text, 0.08f)); g.fillRect (R (x, screen.getY() + 14, 1, 204));
                    text (g, Str (s, every < 1 ? 1 : 0) + " s", R (x + 5, screen.getBottom() - 20, 60, 14), plex (11), col (Scr().muted));
                }
                if (shown->loopTo > 0) { g.setColour (col (Scr().text, 0.05f)); g.fillRect (R (xAt (shown->loopFrom / shown->sr / secs), screen.getY() + 14, xAt (shown->loopTo / shown->sr / secs) - xAt (shown->loopFrom / shown->sr / secs), 204)); }
                const int order[im::kParts] = { 2, 1, 3, 0 }; const float alpha[im::kParts] = { 0.6f, 0.65f, 0.95f, 0.5f };
                const float dim = cfg.instrument == im::iWhoosh ? 0.4f : 1.0f;      // under Whoosh's path
                for (int q : order)
                {
                    const auto& s = shown->shape[(size_t) q]; juce::Path path; path.startNewSubPath (xAt (0), mid);
                    for (int i = 0; i < im::kBins; ++i) path.lineTo (xAt ((double) i / im::kBins), mid - juce::jmax (0.4f, half * std::sqrt (s[(size_t) i])));
                    for (int i = im::kBins; --i >= 0;) path.lineTo (xAt ((double) i / im::kBins), mid + juce::jmax (0.4f, half * std::sqrt (s[(size_t) i])));
                    path.closeSubPath(); g.setColour (col (Scr().slot[kSlot[q]], alpha[q] * dim)); g.fillPath (path);
                }
                const auto pf = plex (12); const Col faint = col (Scr().muted);
                Str hint;
                switch (cfg.instrument)
                {
                    case im::iImpact: mark (g, xAt (0), "HIT"); hint = "drag to set the tail"; break;
                    case im::iWhoosh:
                    {
                        const im::Way w = way();
                        const P2 ear (xAt (im::wayPass (cfg)), earY()), nearest = wayAt (w.pass, w);
                        {
                            juce::Graphics::ScopedSaveState save (g); g.reduceClipRegion (screen.reduced (6).toNearestInt());
                            juce::Path line; for (int i = 0; i <= 120; ++i) { const auto p = wayAt (w.secs * i / 120.0, w); if (i == 0) line.startNewSubPath (p); else line.lineTo (p); }
                            g.setColour (col (Scr().text, 0.85f)); g.strokePath (line, juce::PathStrokeType (2.0f));
                            for (int i = 0; i <= 16; ++i) { const auto p = wayAt (w.secs * i / 16.0, w); g.fillEllipse (R (p.x, p.y, 0, 0).expanded (i == 0 ? 4.0f : 2.0f)); }      // equal times apart, from the start
                            g.setColour (col (T().accent, 0.8f)); g.drawLine (ear.x, ear.y, nearest.x, nearest.y, 1.0f);
                            g.fillEllipse (R (ear.x, ear.y, 0, 0).expanded (7)); juce::Path nose; nose.addTriangle (ear.x - 4, ear.y - 6, ear.x + 4, ear.y - 6, ear.x, ear.y - 12); g.fillPath (nose);
                        }
                        text (g, "you", R (ear.x - 30, ear.y + 10, 60, 14), pf, col (T().accent), Just::centred);
                        text (g, "left", R (xAt (0.0), screen.getY() + 10, 40, 14), pf, faint); text (g, "right", R (xAt (0.98) - 40, screen.getY() + 10, 40, 14), pf, faint, Just::centredRight);
                        hint = "drag: across the pass, up or down the curve"; break;
                    }
                    case im::iCreature:
                    {
                        const char* const cry[3] = { "grunt", "huff", "roar" }; const double at[3] = { 0.02, 0.20, 0.36 }, len[3] = { 0.14, 0.10, 0.52 }, bend[3] = { 0.10, 0.06, 0.12 + 0.35 * (cfg.mark - 0.5) };
                        g.setColour (col (Scr().text));
                        for (int c = 0; c < 3; ++c)
                        {
                            text (g, cry[c], R (xAt (at[c]), screen.getY() + 12, 60, 14), pf, faint);
                            juce::Path line; for (int i = 0; i <= 40; ++i) { const double u = i / 40.0; const float x = xAt (at[c] + u * len[c]), y = mid - (float) ((bend[c] * std::sin (3.14159265 * u) - bend[c] * 0.8 * u) * 190.0) - 30.0f; if (i == 0) line.startNewSubPath (x, y); else line.lineTo (x, y); }
                            g.setColour (col (Scr().text)); g.strokePath (line, juce::PathStrokeType (2.0f));
                        }
                        hint = "drag up or down to bend the roar"; break;
                    }
                    case im::iMachine: mark (g, xAt (0), "START"); mark (g, xAt (shown->loopFrom / shown->sr / secs), "RUN . loops"); mark (g, xAt (shown->loopTo / shown->sr / secs), "STOP"); hint = "drag to set the loop"; break;
                    case im::iMagic: text (g, "charge", R (xAt (0), screen.getY() + 12, 60, 14), pf, faint); mark (g, xAt (go() / secs), "RELEASE"); hint = "drag to set the charge"; break;
                    default: mark (g, xAt (shown->loopFrom / shown->sr / secs), "LOOP"); mark (g, xAt (1.0), {}); hint = "drag to set the length"; break;
                }
                if (const float at = rig.position(); at >= 0) { g.setColour (col (Scr().text, 0.7f)); g.fillRect (R (xAt (at), screen.getY() + 14, 1.5f, 204)); }
                if (! rig.ready()) text (g, "working...", R (screen.getRight() - 180, screen.getY() + 12, 164, 16), pf, faint, Just::centredRight);
                const auto h = handle(); g.setColour (col (Scr().text)); g.fillEllipse (R (h.x, h.y, 0, 0).expanded (6));
                text (g, hint, R (juce::jlimit (screen.getX() + 8, screen.getRight() - 228, h.x - 110), h.y - 28, 220, 16), pf, col (Scr().text), Just::centred);
            }

            // ---------- the cards
            Str sourceName (const im::PartSet& s) const
            {
                if (s.source.group < 0) return s.file.empty() ? Str ("Your file: none") : s.wave == nullptr ? Str ("File not found") : juce::File (Str::fromUTF8 (s.file.c_str())).getFileName();
                return Str (im::groupName (s.source.group)) + " . " + Str (im::itemName (s.source));
            }
            void paintCard (G& g, int q)
            {
                const auto r = card (q); const auto& s = cfg.part[(size_t) q]; const Col k = col (T().slot[kSlot[q]]);
                g.setColour (col (T().panel)); g.fillRoundedRectangle (r, 14); g.setColour (col (T().line)); g.drawRoundedRectangle (r.reduced (0.5f), 14, 1);
                { juce::Graphics::ScopedSaveState save (g); g.reduceClipRegion (r.withHeight (3).toNearestInt()); g.setColour (k); g.fillRoundedRectangle (r, 14); }
                text (g, def().part[q], R (r.getX() + 16, 366, 190, 28), fell (24), col (T().text));
                text (g, def().job[q], R (r.getX() + 16, 394, 200, 18), plex (13), col (T().muted));
                const auto f = plex (13);
                key (g, muteKey (q, 0), "M", s.mute, &f); key (g, muteKey (q, 1), "S", s.solo, &f);
                const R pic = picture (q); g.setColour (col (Scr().inset)); g.fillRoundedRectangle (pic, 10);
                if (s.source.group < 0 && s.wave != nullptr)
                {
                    const auto& w = *s.wave; const size_t n = w.size() / 2; juce::Path path; g.setColour (k);
                    for (int i = 0; i < 268 && n > 0; ++i) { float top = 0; for (size_t j = n * (size_t) i / 268; j < n * (size_t) (i + 1) / 268; j += 8) top = juce::jmax (top, std::abs (w[j * 2])); g.fillRect (R (pic.getX() + 8 + (float) i, pic.getCentreY() - 38 * juce::jmin (1.0f, top), 1.0f, 76 * juce::jmin (1.0f, top) + 1)); }
                }
                else if (s.source.group < 0) text (g, "drop a sound here, or click the name below", pic, plex (12), col (Scr().muted), Just::centred);
                else paintLiving (g, q, pic, k);
                const auto sf = plex (14);
                key (g, sourceKey (q, -1), "<"); key (g, sourceKey (q, 0), sourceName (s), false, &sf); key (g, sourceKey (q, 1), ">");
                key (g, fxKey (q, -1), "<"); key (g, fxKey (q, 0), s.fx < 0 ? Str ("No effect") : Str (im::kEffectName[s.fx]) + " . " + modules::effect (s.fx, s.fxPreset).name, false, &sf, s.fx < 0); key (g, fxKey (q, 1), ">");
                knob (g, knobAt (q, 0), 15, s.knob, def().knob[q], k, false); knob (g, knobAt (q, 1), 15, s.level, "Level", k, false); knob (g, knobAt (q, 2), 15, s.fx < 0 ? 0.0f : s.fxAmount, "Effect", k, false, s.fx < 0);
                if (s.mute) { g.setColour (col (T().bg, 0.45f)); g.fillRoundedRectangle (R (r.getX() + 2, 410, r.getWidth() - 4, 200), 10); }
            }
            // a card's picture: its instrument, moved by its own part's sound, with the glow of its level behind it and the sparks of its last hit
            void paintLiving (G& g, int q, R pic, Col k)
            {
                juce::Graphics::ScopedSaveState save (g); g.reduceClipRegion (pic.toNearestInt());
                const auto& a = alive[(size_t) q]; const int group = cfg.part[(size_t) q].source.group; const double age = clock() - a.struck;
                const P2 c = pic.getCentre(); const float floor = pic.getBottom() - 9;
                if (a.level > 0.01f)
                {
                    g.setGradientFill (juce::ColourGradient (k.withAlpha (0.38f * juce::jmin (1.0f, a.level)), c.x, c.y + 14, k.withAlpha (0.0f), c.x + 110, c.y + 14, true));
                    g.fillRect (pic);
                }
                for (int side : { -1, 1 })      // coals on each side of it
                    for (int i = 0; i < 4; ++i)
                    {
                        const float x = c.x + (float) side * (82.0f + 15.0f * (float) i), y = floor - (float) ((i * 5 + (side > 0 ? 2 : 0)) % 4);
                        const float e = juce::jlimit (0.0f, 1.0f, a.level * (1.5f - 0.22f * (float) i));
                        g.setColour (col (Scr().text, 0.10f)); g.fillEllipse (x - 4.0f, y - 2.5f, 8.0f, 5.0f);
                        if (e > 0.02f) { g.setColour (k.withAlpha (0.25f * e)); g.fillEllipse (x - 7.0f, y - 6.0f, 14.0f, 12.0f); g.setColour (k.interpolatedWith (juce::Colours::white, 0.45f * e).withAlpha (e)); g.fillEllipse (x - 3.0f, y - 2.0f, 6.0f, 4.0f); }
                    }
                const float jolt = age < 0.14 ? (float) ((0.14 - age) / 0.14) * 2.0f * a.force * (std::sin ((float) age * 150.0f) > 0 ? 1.0f : -1.0f) : 0.0f;
                if (group >= im::kEngineSources)
                {
                    const auto& s = strip[(size_t) (group - im::kEngineSources)]; if (! s.isValid()) return;
                    const int fw = s.getWidth() / kMachineFrames, fh = s.getHeight();
                    const int frame = age >= 0 && age < (kMachineFrames - 1) / kMachineFps ? 1 + (int) (age * kMachineFps) : 0;
                    const float tall = pic.getHeight(), wide = tall * (float) fw / (float) fh;
                    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
                    g.setOpacity (1.0f);      // an image takes the current colour's alpha, and the coals are faint
                    g.drawImage (s.getClippedImage ({ fw * juce::jmin (frame, kMachineFrames - 1), 0, fw, fh }), R (c.x - wide * 0.5f, pic.getY() + jolt, wide, tall));
                }
                else if (toy[(size_t) q].isValid())
                {
                    g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
                    g.setOpacity (1.0f);      // an image takes the current colour's alpha, and the coals are faint
                    g.drawImage (toy[(size_t) q], pic.withSizeKeepingCentre ((float) kToyW, (float) kToyH).translated (0, jolt));
                }
                if (age >= 0 && age < 0.45)      // sparks out to both sides
                {
                    const float u = (float) (age / 0.45);
                    for (int i = 0; i < 12; ++i)
                    {
                        const float side = i % 2 ? 1.0f : -1.0f, lift = (float) ((i * 7) % 11) / 10.0f, reach = 40.0f + (float) ((i * 13) % 9) * 9.0f;
                        const float x = c.x + side * (26.0f + reach * std::sqrt (u) * (0.4f + a.force)), y = c.y + 18.0f - lift * 70.0f * u + 70.0f * u * u;
                        g.setColour (k.interpolatedWith (juce::Colours::white, 0.5f * (1 - u)).withAlpha ((1 - u) * juce::jmin (1.0f, 0.3f + a.force)));
                        g.drawLine (x, y, x - side * 7.0f * (1 - u), y + (lift - 0.6f) * 5.0f * (1 - u), 1.8f);
                    }
                }
            }
            void drawToys (double time)
            {
                for (int q = 0; q < im::kParts; ++q)
                {
                    const int group = cfg.part[(size_t) q].source.group; if (group < 0 || group >= im::kEngineSources) continue;
                    const int w = kToyW * crisp, hh = kToyH * crisp; buf.assign ((size_t) (w * hh), 0u);
                    const auto& a = alive[(size_t) q];
                    toys::Live v; v.time = time; v.level = juce::jmin (1.0f, a.level); v.hitAge = (float) juce::jmin (1.0e9, time - a.struck);
                    toys::draw (group, v, kEngineTint[group], buf.data(), w, hh);
                    auto& img = toy[(size_t) q]; if (! img.isValid() || img.getWidth() != w) img = juce::Image (juce::Image::ARGB, w, hh, true, juce::SoftwareImageType());
                    juce::Image::BitmapData px (img, juce::Image::BitmapData::writeOnly);
                    for (int y = 0; y < hh; ++y) std::memcpy (px.getLinePointer (y), buf.data() + (size_t) y * w, (size_t) w * 4);
                }
            }
            // what each card's part is doing now, from its own peaks in the hit at the place the newest voice has reached.
            // True while any card still moves
            bool follow (double time)
            {
                const float at = rig.position(); bool moving = false, anySolo = false;
                for (const auto& s : cfg.part) anySolo = anySolo || s.solo;
                for (int q = 0; q < im::kParts; ++q)
                {
                    auto& a = alive[(size_t) q]; const auto& s = cfg.part[(size_t) q]; float top = 0;
                    if (at >= 0 && fresh() && ! s.mute && (! anySolo || s.solo))
                    {
                        const auto& shape = shown->shape[(size_t) q];
                        const int b = juce::jlimit (0, im::kBins - 1, (int) (at * (float) im::kBins));
                        int was = a.bin; if (was < 0 || b < was) { was = juce::jmax (-1, b - 40); a.usual = 0; }      // started, started again, or gone round
                        for (int i = was + 1; i <= b; ++i)
                        {
                            const float v = std::sqrt (shape[(size_t) i]); top = juce::jmax (top, v);
                            if (v > 0.12f && v > a.usual * 1.35f + 0.05f && time - a.struck > 0.11) { a.struck = time; a.force = v; }
                            a.usual += (v - a.usual) * (v > a.usual ? 0.5f : 0.08f);
                        }
                        if (was == b) top = std::sqrt (shape[(size_t) b]);
                        // a loop that has no new hit of its own keeps working, faster when it is louder
                        if (loops() && top > 0.12f && time - a.struck > 0.85 - 0.35 * top) { a.struck = time; a.force = 0.7f * top; }
                        a.bin = b;
                    }
                    else { a.bin = -1; a.usual = 0; }
                    a.level = juce::jmax (top, a.level * 0.8f); if (a.level < 0.01f) a.level = 0;
                    moving = moving || a.level > 0 || time - a.struck < 0.7;
                }
                return moving;
            }

            // ---------- the clock
            void timerCallback() override
            {
                const double time = clock(); bool again = false;
                if (rig.version() != seen) { seen = rig.version(); shown = rig.hit(); again = true; }
                if (const auto s = rig.settings(); ! dragging() && ! im::same (s, cfg)) { cfg = s; again = true; }      // a project or a preset changed it
                if (hear && ! dragging() && rig.ready()) { hear = false; if (! loops()) strike(); }      // a loop is started by hand; one that runs follows by itself
                const bool live = rig.position() >= 0;
                const bool moving = follow (time), cards = moving || wasMoving;      // one more frame after they stop: their rest
                if (live || wasLive || again || first) again = true;
                if (rig.ready() != wasReady) { wasReady = ! wasReady; again = true; }
                if (cards || again) drawToys (time);
                wasLive = live; wasMoving = moving; first = false;
                if (again) repaint(); else if (cards) repaint (card (0).getUnion (card (im::kParts - 1)).toNearestInt());
            }
            static double clock() { return juce::Time::getMillisecondCounterHiRes() * 0.001; }
            bool edited() const { im::Settings s (cfg.instrument); s.load (cfg.preset); return ! im::same (s, cfg); }
            void strike() { rig.play(); }      // the cards move when their parts are heard (follow)
            void apply (bool sound = true) { rig.set (cfg); if (sound) hear = true; repaint(); }

            // ---------- the mouse
            bool dragging() const { return held != nullptr || screenDrag || farDrag; }
            float* knobUnder (P2 at)
            {
                for (int k = 0; k < kBigShown; ++k) if (at.getDistanceFrom (bigAt (k)) < 46) return &bigValue (k);
                for (int q = 0; q < im::kParts; ++q)
                {
                    auto& s = cfg.part[(size_t) q];
                    if (at.getDistanceFrom (knobAt (q, 0)) < 22) return &s.knob; if (at.getDistanceFrom (knobAt (q, 1)) < 22) return &s.level; if (s.fx >= 0 && at.getDistanceFrom (knobAt (q, 2)) < 22) return &s.fxAmount;
                }
                return nullptr;
            }
            float restOf (const float* v) const { im::Settings fresh_ (cfg.instrument); fresh_.load (cfg.preset); if (v == &cfg.epic) return fresh_.epic; if (v == &cfg.bass) return fresh_.bass; if (v == &cfg.ott) return fresh_.ott; if (v == &cfg.cut) return 0.5f; for (const auto& s : cfg.part) if (v == &s.fxAmount) return 1.0f; return 0.5f; }
            void mouseMove (const juce::MouseEvent& e) override { mouse = e.position; repaint(); }
            void mouseExit (const juce::MouseEvent&) override { mouse = { -1, -1 }; repaint(); }
            void mouseDown (const juce::MouseEvent& e) override
            {
                const P2 at = e.position; downAt = at; grabKeyboardFocus();
                if ((held = knobUnder (at)) != nullptr) { from = *held; return; }
                if (at.getDistanceFrom (handle()) < 16) { screenDrag = true; from = cfg.instrument == im::iWhoosh ? cfg.bend : cfg.big[5]; return; }
                if (farTrack.expanded (8).contains (at)) { farDrag = true; setFar (at.x); return; }
                if (playKey.contains (at) || (screen.contains (at) && ! loops())) strike();
            }
            void setFar (float x) { cfg.distance = std::pow (50.0f, juce::jlimit (0.0f, 1.0f, (x - farTrack.getX()) / farTrack.getWidth())); repaint(); rig.set (cfg); }
            void mouseDrag (const juce::MouseEvent& e) override
            {
                mouse = e.position;
                if (held != nullptr) { *held = juce::jlimit (0.0f, 1.0f, from - (float) e.getDistanceFromDragStartY() * (e.mods.isShiftDown() ? 0.001f : 0.005f)); rig.set (cfg); repaint(); return; }
                if (screenDrag) { dragScreen (e.position); return; }
                if (farDrag) { setFar (e.position.x); return; }
                if (dragKey.contains (e.mouseDownPosition) && e.getDistanceFromDragStart() > 6 && ! sending) dragOut();
            }
            void mouseUp (const juce::MouseEvent& e) override
            {
                if (dragging()) { const bool turned = e.getDistanceFromDragStart() > 0; held = nullptr; screenDrag = farDrag = false; if (turned || e.mouseDownPosition != e.position) hear = true; return; }
                sending = false;
                const P2 at = e.position; if (e.getDistanceFromDragStart() > 6) return;
                if (wsKey.contains (at)) { workshop(); return; }      // (this window goes away)
                for (int i = 0; i < im::kInstruments; ++i) if (tab (i).contains (at) && i != cfg.instrument) { rig.choose (i); cfg = rig.settings(); note.clear(); hear = true; repaint(); return; }
                if (gearKey.contains (at)) menu();
                if (prevKey.contains (at)) load ((cfg.preset + count() - 1) % count());
                if (nextKey.contains (at)) load ((cfg.preset + 1) % count());
                if (nameKey.contains (at)) presetMenu();
                if (saveKey.contains (at)) save();
                if (diceKey.contains (at)) dice();
                if (takesKey.contains (at)) takes();
                if (cfg.instrument == im::iCreature && phraseKey.contains (at))
                {
                    juce::PopupMenu m; for (int i = 0; i < im::kPhrases; ++i) m.addItem (i + 1, im::kPhraseName[i], true, i == cfg.phrase);
                    open (m, phraseKey, [this] (int r) { cfg.phrase = r - 1; apply(); });
                }
                if (exportKey.contains (at)) exportOne();
                if (toKey.contains (at)) { toWorkshop(); return; }      // (this window may be gone)
                if (dragKey.contains (at)) say ("Drag this key onto a track or a folder.");
                for (int q = 0; q < im::kParts; ++q)
                {
                    auto& s = cfg.part[(size_t) q];
                    if (muteKey (q, 0).contains (at)) { s.mute = ! s.mute; apply(); }
                    if (muteKey (q, 1).contains (at)) { s.solo = ! s.solo; apply(); }
                    for (int d : { -1, 1 })
                    {
                        if (sourceKey (q, d).contains (at))
                        {
                            if (s.source.group < 0) s.source = im::refOf (im::presets (cfg.instrument)[(size_t) cfg.preset].part[q].source);
                            else { const int m = im::itemsIn (s.source.group); s.source.item = (s.source.item + m + d) % m; }
                            apply();
                        }
                        if (fxKey (q, d).contains (at))      // the effects in turn, "none" between the last and the first
                        {
                            s.fx = (s.fx + 1 + im::kEffects + 1 + d) % (im::kEffects + 1) - 1; s.fxPreset = 0; apply();
                        }
                    }
                    if (sourceKey (q, 0).contains (at)) sourceMenu (q);
                    if (fxKey (q, 0).contains (at)) fxMenu (q);
                }
            }
            void mouseDoubleClick (const juce::MouseEvent& e) override
            {
                if (float* v = knobUnder (e.position)) { *v = restOf (v); apply(); }
                else if (farTrack.expanded (8).contains (e.position)) { cfg.distance = 1.0f; apply(); }
            }
            void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
            {
                if (float* v = knobUnder (e.position)) { *v = juce::jlimit (0.0f, 1.0f, *v + (w.deltaY > 0 ? 0.02f : w.deltaY < 0 ? -0.02f : 0.0f)); apply(); }
            }
            bool keyPressed (const juce::KeyPress& k) override
            {
                if (k.isKeyCode (juce::KeyPress::spaceKey)) { strike(); return true; }
                if (k.isKeyCode (juce::KeyPress::leftKey) || k.isKeyCode (juce::KeyPress::rightKey)) { load ((cfg.preset + (k.isKeyCode (juce::KeyPress::leftKey) ? count() - 1 : 1)) % count()); return true; }
                return false;
            }

            // ---------- what the keys do
            void say (const Str& s) { note = s; repaint(); }
            void load (int i) { cfg.load (i); rig.setName ({}); note.clear(); apply(); }
            void open (juce::PopupMenu& m, R at, std::function<void (int)> take)
            {
                juce::Component::SafePointer<Front> safe (this); const int was = cfg.instrument;
                m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (at.toNearestInt())).withParentComponent (getParentComponent()), [safe, take, was] (int r) { if (safe != nullptr && r > 0 && safe->cfg.instrument == was) take (r); });
            }
            void sourceMenu (int q)
            {
                juce::PopupMenu m; const auto now = cfg.part[(size_t) q].source;
                for (int group = 0; group < im::kEngineSources + im::kMachines; ++group)
                {
                    if (group == 0) m.addSectionHeader ("Cabal's sources");
                    if (group == im::kEngineSources) m.addSectionHeader ("The instruments");
                    juce::PopupMenu sub;
                    if (group == cnc::eLegion)      // a submenu for each family of models
                    {
                        juce::PopupMenu family; Str heading; bool here = false;
                        const auto close = [&] { if (heading.isNotEmpty()) sub.addSubMenu (heading, family, true, juce::Image(), here); family = {}; here = false; };
                        for (int i = 0; i < im::itemsIn (group); ++i)
                        {
                            const int model = modules::legionModel (i); const Str of (cnc::kModelGroup[cnc::modelGroup (model)].name), name (cnc::kModel[model].name);
                            if (of != heading) { close(); heading = of; }
                            Str label (im::itemName ({ group, i })); if (! label.containsIgnoreCase (name)) label << "  (" << name << ")";
                            const bool on = now.group == group && now.item == i; here = here || on; family.addItem (1 + group * 100 + i, label, true, on);
                        }
                        close();
                    }
                    else for (int i = 0; i < im::itemsIn (group); ++i) sub.addItem (1 + group * 100 + i, im::itemName ({ group, i }), true, now.group == group && now.item == i);
                    m.addSubMenu (im::groupName (group), sub, true, juce::Image(), now.group == group);
                }
                m.addSeparator(); m.addItem (5000, "Your own file...", true, now.group < 0);
                open (m, sourceKey (q, 0), [this, q] (int r) { if (r == 5000) askFile (q); else { cfg.part[(size_t) q].source = { (r - 1) / 100, (r - 1) % 100 }; apply(); } });
            }
            void fxMenu (int q)
            {
                juce::PopupMenu m; const auto& s = cfg.part[(size_t) q];
                m.addItem (1, "No effect", true, s.fx < 0); m.addSeparator();
                for (int f = 0; f < im::kEffects; ++f)
                {
                    juce::PopupMenu sub; for (int i = 0; i < modules::kEach; ++i) sub.addItem (100 + f * 100 + i, modules::effect (f, i).name, true, s.fx == f && s.fxPreset == i);
                    m.addSubMenu (im::kEffectName[f], sub, true, juce::Image(), s.fx == f);
                }
                open (m, fxKey (q, 0), [this, q] (int r) { auto& p_ = cfg.part[(size_t) q]; if (r == 1) p_.fx = -1; else { p_.fx = (r - 100) / 100; p_.fxPreset = (r - 100) % 100; if (p_.fxAmount <= 0.001f) p_.fxAmount = 1.0f; } apply(); });
            }
            void takeFile (int q, const juce::File& f)
            {
                auto s = cfg.part[(size_t) q]; if (! im::loadFile (s, f)) { say ("That file could not be read."); return; }
                cfg.part[(size_t) q] = s; note.clear(); apply();
            }
            void askFile (int q)
            {
                chooser = std::make_unique<juce::FileChooser> ("A sound for " + Str (def().part[q]), juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
                juce::Component::SafePointer<Front> safe (this); const int was = cfg.instrument;
                chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe, q, was] (const juce::FileChooser& c) { if (safe != nullptr && safe->cfg.instrument == was && c.getResult().existsAsFile()) safe->takeFile (q, c.getResult()); });
            }
            bool isInterestedInFileDrag (const juce::StringArray& files) override { return files.size() == 1 && juce::File (files[0]).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3"); }
            void filesDropped (const juce::StringArray& files, int x, int y) override { if (sending) return; for (int q = 0; q < im::kParts; ++q) if (card (q).contains ((float) x, (float) y)) takeFile (q, juce::File (files[0])); }
            Str presetFolder() const { return Str (def().name) + " Presets"; }
            void presetMenu()
            {
                juce::PopupMenu m; for (int i = 0; i < count(); ++i) m.addItem (i + 1, im::presets (cfg.instrument)[(size_t) i].name, true, i == cfg.preset && rig.name() == im::presets (cfg.instrument)[(size_t) i].name);
                auto files = im::folder (presetFolder().toRawUTF8()).findChildFiles (juce::File::findFiles, false, "*.xml"); files.sort();
                if (! files.isEmpty()) m.addSectionHeader ("Yours");
                for (int i = 0; i < files.size(); ++i) m.addItem (1000 + i, files[i].getFileNameWithoutExtension());
                open (m, nameKey, [this, files] (int r)
                {
                    if (r < 1000) { load (r - 1); return; }
                    if (auto x = juce::parseXML (files[r - 1000])) { const auto got = im::read (*x); if (got.instrument != cfg.instrument) { say ("That sound is for another instrument."); return; } cfg = got; rig.setName (files[r - 1000].getFileNameWithoutExtension()); apply(); }
                });
            }
            void save()
            {
                const auto dir = im::folder (presetFolder().toRawUTF8());
                int i = 1; juce::File f; do f = dir.getChildFile (Str (im::presets (cfg.instrument)[(size_t) cfg.preset].name) + " " + Str (i++) + ".xml"); while (f.existsAsFile());
                chooser = std::make_unique<juce::FileChooser> ("Save this sound", f, "*.xml"); dir.createDirectory();
                juce::Component::SafePointer<Front> safe (this); const auto s = cfg;
                chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [safe, s] (const juce::FileChooser& c)
                {
                    const auto to = c.getResult(); if (safe == nullptr || to == juce::File()) return;
                    juce::XmlElement e (im::kTag); im::write (s, e);
                    if (e.writeTo (to.withFileExtension ("xml"))) { safe->rig.setName (to.getFileNameWithoutExtension()); safe->say ("Saved."); } else safe->say ("It could not be saved there.");
                });
            }
            void dice()      // another sound: any source on any card, sometimes an effect, around a preset
            {
                auto& rnd = juce::Random::getSystemRandom(); cfg.load (rnd.nextInt (count())); rig.setName ({});
                for (int q = 0; q < im::kParts; ++q)
                {
                    auto& s = cfg.part[(size_t) q]; s.knob = 0.3f + 0.4f * rnd.nextFloat();
                    if (rnd.nextFloat() < 0.6f) { const int group = rnd.nextInt (im::kEngineSources + im::kMachines); s.source = { group, rnd.nextInt (im::itemsIn (group)) }; }
                    if (rnd.nextFloat() < 0.25f) { s.fx = rnd.nextInt (im::kEffects); s.fxPreset = rnd.nextInt (modules::kEach); s.fxAmount = 0.3f + 0.5f * rnd.nextFloat(); }
                }
                for (int k = 0; k < im::kBig; ++k) cfg.big[(size_t) k] = 0.3f + 0.4f * rnd.nextFloat();
                apply();
            }
            Str fileName() const { return juce::File::createLegalFileName (rig.name()).replaceCharacter (' ', '_'); }
            void dragOut()
            {
                if (! fresh() || ! rig.ready()) return;
                const auto f = im::folder (def().name).getChildFile (fileName() + ".wav").getNonexistentSibling();
                if (! im::writeWav (f, *shown)) { say ("The file could not be written."); return; }
                sending = true; juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
            }
            void toWorkshop()      // the hit as it is heard, as a sample on an empty layer
            {
                if (! fresh() || ! rig.ready()) { say ("Still making the sound: try again in a moment."); return; }
                int l = -1; for (int i = kLayers; --i >= 0;) if ((int) std::lround (p.value (layerS (i, sEngine))) >= kEngines) l = i;
                if (l < 0) { say ("All " + Str (kLayers) + " layers of the Workshop are in use: empty one there first."); return; }
                const auto f = im::folder ("Takes").getChildFile (fileName() + ".wav").getNonexistentSibling();
                if (! im::writeWav (f, *shown)) { say ("The file could not be written."); return; }
                p.edit ([l] (State& s) { s.set (layerS (l, sEngine), (float) eWitness); for (int i = 0; i < kOpts; ++i) s.set (layerS (l, sOpt + i), 0); });
                for (int d = 0; d < kDials; ++d) { const auto& i = dialInfo (eWitness, d, 0); p.begin (layerP (l, d)); p.setValue (layerP (l, d), unwarp (i.def, i.lo, i.hi, i.centre)); p.end (layerP (l, d)); }
                p.importSounds ({ f.getFullPathName() }, l); workshop();
            }
            void exportOne()
            {
                if (! fresh() || ! rig.ready()) return;
                chooser = std::make_unique<juce::FileChooser> ("Export this sound", im::folder (def().name).getChildFile (fileName() + ".wav"), "*.wav"); im::folder (def().name).createDirectory();
                juce::Component::SafePointer<Front> safe (this); auto h = shown;
                chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [safe, h] (const juce::FileChooser& c)
                {
                    const auto to = c.getResult(); if (safe == nullptr || to == juce::File()) return;
                    safe->say (im::writeWav (to.withFileExtension ("wav"), *h) ? "Exported." : "The file could not be written.");
                });
            }
            void takes()      // eight that differ as eight strikes would
            {
                const auto dir = im::folder (def().name).getChildFile (fileName() + " takes").getNonexistentSibling();
                say ("Writing 8 takes...");
                juce::Component::SafePointer<Front> safe (this); const auto s = cfg; const double sr = shown != nullptr ? shown->sr : 48000.0; const auto name = fileName();
                juce::Thread::launch ([safe, s, sr, dir, name]
                {
                    im::Maker maker; int done = 0;
                    for (int k = 0; k < 8; ++k) done += im::writeWav (dir.getChildFile (name + "_" + Str (k + 1).paddedLeft ('0', 2) + ".wav"), *maker.make (s, sr, k)) ? 1 : 0;
                    juce::MessageManager::callAsync ([safe, dir, done] { if (safe == nullptr) return; safe->say (Str (done) + " takes in " + dir.getFullPathName()); dir.revealToUser(); });
                });
            }
            void menu()
            {
                juce::PopupMenu m; m.addItem (1, "Dark", true, ! savedLight()); m.addItem (2, "Light", true, savedLight()); m.addSeparator(); m.addItem (3, "Open the Workshop");
                open (m, gearKey, [this] (int r) { if (r == 3) workshop(); else theme (r == 2); });
            }

            CabalProcessor& p; im::Rig& rig; std::function<void()> workshop; std::function<void (bool)> theme;
            im::Settings cfg; std::shared_ptr<const im::Hit> shown; int seen = -1; bool hear = false, wasReady = false, wasLive = false, first = true, screenDrag = false, farDrag = false, sending = false;
            float* held = nullptr; float from = 0; P2 mouse { -1, -1 }, downAt; Str note;
            // the cards: what each part is doing, the machines' frames, and the toys at `crisp` times their size
            struct Alive { double struck = -1.0e9; float force = 0, level = 0, usual = 0; int bin = -1; };
            std::array<Alive, im::kParts> alive; std::array<juce::Image, im::kMachines> strip; int crisp = 0; bool wasMoving = false;
            std::array<juce::Image, im::kParts> toy; std::vector<std::uint32_t> buf; std::unique_ptr<juce::FileChooser> chooser;
        };
    }

    std::unique_ptr<juce::Component> makeImpactView (CabalProcessor& p, std::function<void()> workshop, std::function<void (bool)> theme) { return std::make_unique<Front> (p, std::move (workshop), std::move (theme)); }
}
