// The front's window: the six instruments (the drawings of docs/mockups/cabal/panels.mjs). One component: it draws everything and takes the mouse itself.
#include "ImpactView.h"
#include "CabalToys.h"

namespace cnc::ui
{
    namespace
    {
        namespace im = cnc::impact;
        constexpr int kSlot[im::kParts] = { 2, 1, 0, 7 };                     // the parts' colours: yellow, blue, rose, green
        constexpr int kMachineToy[im::kMachines] = { 3, 3, 4, 10, 4, 8 };     // whose toy a machine borrows
        const char* const kPlace[im::kInstruments] = { "hit", "pass", "call", "machine", "spell", "place" };

        class Front : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
        {
        public:
            Front (CabalProcessor& q, std::function<void()> w, std::function<void (bool)> t) : p (q), rig (q.impact()), workshop (std::move (w)), theme (std::move (t))
            {
                setSize (1280, 820); setOpaque (true); setWantsKeyboardFocus (true); setTitle ("Cabal");
                set = rig.settings(); rig.setOn (true); startTimerHz (30);
            }
            ~Front() override { setLookAndFeel (nullptr); }

        private:
            // ---------- where everything is
            static R tab (int i) { return { 232.0f + 112.0f * (float) i, 18, 108, 36 }; }
            static R card (int q) { return { 20.0f + 312.0f * (float) q, 358, 304, 254 }; }
            static P2 knobAt (int q, int j) { return { card (q).getX() + 56 + 96.0f * (float) j, 568 }; }
            static P2 bigAt (int k) { return { 128.0f + 205.0f * (float) k, 680 }; }
            static R muteKey (int q, int solo) { return { card (q).getX() + 230 + 32.0f * (float) solo, 370, 26, 26 }; }
            static R sourceKey (int q, int which) { const float x = card (q).getX(); return which < 0 ? R (x + 14, 486, 24, 24) : which > 0 ? R (x + 266, 486, 24, 24) : R (x + 42, 486, 220, 24); }
            static R fxKey (int q, int which) { return sourceKey (q, which).translated (0, 28); }
            const R wsKey { 1022, 16, 178, 36 }, gearKey { 1212, 16, 46, 36 }, prevKey { 20, 70, 36, 34 }, nameKey { 62, 70, 250, 34 }, nextKey { 318, 70, 36, 34 }, saveKey { 362, 70, 80, 34 }, diceKey { 448, 70, 110, 34 },
                    screen { 20, 114, 1240, 232 }, playKey { 20, 768, 150, 40 }, takesKey { 180, 768, 110, 40 }, farTrack { 400, 779, 240, 20 }, dragKey { 1020, 768, 110, 40 }, exportKey { 1140, 768, 120, 40 };
            static constexpr float kX0 = 60, kWide = 1170;      // where the picture's time runs

            const im::Def& def() const { return im::kDef[set.instrument]; }
            int count() const { return (int) im::presets (set.instrument).size(); }
            bool loops() const { return set.instrument == im::iMachine || set.instrument == im::iWorld; }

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
                    const R r = tab (i); const bool me = i == set.instrument;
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
                for (int q = 0; q < im::kParts; ++q) paintCard (g, q);
                g.setColour (col (T().panel)); g.fillRoundedRectangle (R (20, 622, 1240, 136), 14); g.setColour (col (T().line)); g.drawRoundedRectangle (R (20, 622, 1240, 136).reduced (0.5f), 14, 1);
                const std::uint32_t tint[im::kBig] = { T().accent, T().slot[2], T().slot[0], T().accent, T().slot[7], T().slot[1] };
                for (int k = 0; k < im::kBig; ++k) knob (g, bigAt (k), 36, set.big[(size_t) k], def().big[k], col (tint[k]), true);
                const auto big = fell (19);
                key (g, playKey, loops() ? (rig.looping() ? "Stop" : "Play loop") : "Play", true, &big); key (g, takesKey, "8 Takes"); key (g, dragKey, "Drag WAV"); key (g, exportKey, "Export");
                text (g, "Distance", R (322, 779, 72, 18), fell (15), col (T().muted));
                const float away = std::log (set.distance) / std::log (50.0f), x = farTrack.getX() + away * farTrack.getWidth();
                g.setColour (col (T().line)); g.fillRoundedRectangle (farTrack.withSizeKeepingCentre (240, 4), 2); g.setColour (col (T().accent)); g.fillRect (R (farTrack.getX(), 787, x - farTrack.getX(), 4));
                g.setColour (col (T().text)); g.fillEllipse (R (x, 789, 0, 0).expanded (8));
                text (g, Str (juce::roundToInt (set.distance)) + " m", R (654, 779, 60, 20), mono (13), col (T().text));
                if (fresh()) text (g, "peak " + Str (shown->peakDb, 1) + " dB  .  loudest " + Str (shown->loudDb, 1) + " dB", R (730, 779, 280, 20), mono (12), col (T().muted), Just::centredRight);
            }

            // ---------- the picture
            bool fresh() const { return shown != nullptr && shown->instrument == set.instrument; }
            float xAt (double share) const { return screen.getX() + kX0 - 20 + (float) share * kWide; }
            void mark (G& g, float x, const Str& s) { g.setColour (col (T().accent)); g.fillRect (R (x, screen.getY() + 14, 2, 204)); if (s.isNotEmpty()) text (g, s, R (x + 8, screen.getY() + 12, 120, 14), plex (12), col (T().accent)); }
            P2 handle() const
            {
                const float mid = screen.getCentreY(); if (! fresh()) return { -100, -100 };
                const double secs = shown->seconds();
                switch (set.instrument)
                {
                    case im::iImpact: return { xAt (0.35 + 0.55 * set.big[5]), mid };
                    case im::iWhoosh: return { xAt (0.2 + 0.6 * set.mark), screen.getBottom() - 42 };
                    case im::iCreature: return { xAt (0.62), mid - (set.mark - 0.5f) * 150.0f - 60.0f };
                    case im::iMachine: return { xAt (shown->loopTo / shown->sr / secs), screen.getBottom() - 42 };
                    case im::iMagic: return { xAt (go() / secs), screen.getBottom() - 42 };
                    default: return { xAt (1.0), mid };
                }
            }
            double go() const { return std::min (shown->seconds() * 0.7, 0.2 + 2.4 * std::pow ((double) set.big[2], 1.5)); }      // when the spell is let go (as ImpactEngine has it)
            void dragScreen (P2 at)
            {
                if (! fresh()) return;
                const double secs = shown->seconds(); const float share = (at.x - xAt (0)) / kWide; const auto unit = [] (double v) { return (float) juce::jlimit (0.0, 1.0, v); };
                switch (set.instrument)
                {
                    case im::iImpact: set.big[5] = unit ((share - 0.35) / 0.55); break;
                    case im::iWhoosh: set.mark = unit ((share - 0.2) / 0.6); break;
                    case im::iCreature: set.mark = unit (0.5 + (screen.getCentreY() - 60.0 - at.y) / 150.0); break;
                    case im::iMachine: set.mark = unit (1.0 - (secs - (0.5 + 0.3 * set.big[2]) - share * secs) / (0.35 * secs)); break;
                    case im::iMagic: set.big[2] = unit (std::pow (std::max (0.0, share * secs - 0.2) / 2.4, 1.0 / 1.5)); break;
                    default: set.big[5] = unit (from + (at.x - downAt.x) / 600.0); break;
                }
                rig.set (set); repaint();
            }
            void paintScreen (G& g)
            {
                g.setColour (col (Scr().inset)); g.fillRoundedRectangle (screen, 14);
                const float mid = screen.getCentreY(), half = 96;
                if (! fresh()) { text (g, Str ("Making the ") + kPlace[set.instrument] + "...", screen, plex (14), col (Scr().muted), Just::centred); return; }
                const double secs = shown->seconds(), every = secs > 12.0 ? 5.0 : secs > 3.0 ? 1.0 : 0.5;
                for (double s = every; s < secs - every * 0.3; s += every)
                {
                    const float x = xAt (s / secs); g.setColour (col (Scr().text, 0.08f)); g.fillRect (R (x, screen.getY() + 14, 1, 204));
                    text (g, Str (s, every < 1 ? 1 : 0) + " s", R (x + 5, screen.getBottom() - 20, 60, 14), plex (11), col (Scr().muted));
                }
                if (shown->loopTo > 0) { g.setColour (col (Scr().text, 0.05f)); g.fillRect (R (xAt (shown->loopFrom / shown->sr / secs), screen.getY() + 14, xAt (shown->loopTo / shown->sr / secs) - xAt (shown->loopFrom / shown->sr / secs), 204)); }
                const int order[im::kParts] = { 2, 1, 3, 0 }; const float alpha[im::kParts] = { 0.6f, 0.65f, 0.95f, 0.5f };
                for (int q : order)
                {
                    const auto& s = shown->shape[(size_t) q]; juce::Path path; path.startNewSubPath (xAt (0), mid);
                    for (int i = 0; i < im::kBins; ++i) path.lineTo (xAt ((double) i / im::kBins), mid - juce::jmax (0.4f, half * std::sqrt (s[(size_t) i])));
                    for (int i = im::kBins; --i >= 0;) path.lineTo (xAt ((double) i / im::kBins), mid + juce::jmax (0.4f, half * std::sqrt (s[(size_t) i])));
                    path.closeSubPath(); g.setColour (col (Scr().slot[kSlot[q]], alpha[q])); g.fillPath (path);
                }
                const auto pf = plex (12); const Col faint = col (Scr().muted);
                Str hint;
                switch (set.instrument)
                {
                    case im::iImpact: mark (g, xAt (0), "HIT"); hint = "drag to set the tail"; break;
                    case im::iWhoosh:
                    {
                        const float x = xAt (0.2 + 0.6 * set.mark); mark (g, x, "PASS"); hint = "drag to move the pass";
                        juce::Path way, dashed; const float y = screen.getY() + 44; way.startNewSubPath (xAt (0.02), y - 14); way.cubicTo (x - 260, y - 22, x - 140, y + 28, x, y + 30); way.cubicTo (x + 130, y + 28, x + 240, y - 20, xAt (0.98), y - 16);
                        const float dash[2] = { 3, 5 }; juce::PathStrokeType (1.5f).createDashedStroke (dashed, way, dash, 2); g.setColour (col (Scr().text, 0.7f)); g.fillPath (dashed);
                        text (g, "left", R (xAt (0.02), screen.getY() + 10, 40, 14), pf, faint); text (g, "right", R (xAt (0.98) - 40, screen.getY() + 10, 40, 14), pf, faint, Just::centredRight);
                        break;
                    }
                    case im::iCreature:
                    {
                        const char* const cry[3] = { "grunt", "huff", "roar" }; const double at[3] = { 0.02, 0.20, 0.36 }, len[3] = { 0.14, 0.10, 0.52 }, bend[3] = { 0.10, 0.06, 0.12 + 0.35 * (set.mark - 0.5) };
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
                const auto r = card (q); const auto& s = set.part[(size_t) q]; const Col k = col (T().slot[kSlot[q]]);
                g.setColour (col (T().panel)); g.fillRoundedRectangle (r, 14); g.setColour (col (T().line)); g.drawRoundedRectangle (r.reduced (0.5f), 14, 1);
                { juce::Graphics::ScopedSaveState save (g); g.reduceClipRegion (r.withHeight (3).toNearestInt()); g.setColour (k); g.fillRoundedRectangle (r, 14); }
                text (g, def().part[q], R (r.getX() + 16, 366, 190, 28), fell (24), col (T().text));
                text (g, def().job[q], R (r.getX() + 16, 394, 200, 18), plex (13), col (T().muted));
                const auto f = plex (13);
                key (g, muteKey (q, 0), "M", s.mute, &f); key (g, muteKey (q, 1), "S", s.solo, &f);
                const R pic (r.getX() + 14, 416, 276, 64); g.setColour (col (Scr().inset)); g.fillRoundedRectangle (pic, 10);
                if (s.source.group < 0 && s.wave != nullptr)
                {
                    const auto& w = *s.wave; const size_t n = w.size() / 2; juce::Path path; g.setColour (k);
                    for (int i = 0; i < 260 && n > 0; ++i) { float top = 0; for (size_t j = n * (size_t) i / 260; j < n * (size_t) (i + 1) / 260; j += 8) top = juce::jmax (top, std::abs (w[j * 2])); g.fillRect (R (pic.getX() + 8 + (float) i, pic.getCentreY() - 28 * juce::jmin (1.0f, top), 1.0f, 56 * juce::jmin (1.0f, top) + 1)); }
                }
                else if (s.source.group < 0) text (g, "drop a sound here, or click the name below", pic, plex (12), col (Scr().muted), Just::centred);
                else if (toy[(size_t) q].isValid()) { g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality); g.drawImage (toy[(size_t) q], pic.withSizeKeepingCentre (96, 60), juce::RectanglePlacement::centred); }
                const auto sf = plex (14);
                key (g, sourceKey (q, -1), "<"); key (g, sourceKey (q, 0), sourceName (s), false, &sf); key (g, sourceKey (q, 1), ">");
                key (g, fxKey (q, -1), "<"); key (g, fxKey (q, 0), s.fx < 0 ? Str ("No effect") : Str (im::kEffectName[s.fx]) + " . " + modules::effect (s.fx, s.fxPreset).name, false, &sf, s.fx < 0); key (g, fxKey (q, 1), ">");
                knob (g, knobAt (q, 0), 15, s.knob, def().knob[q], k, false); knob (g, knobAt (q, 1), 15, s.level, "Level", k, false); knob (g, knobAt (q, 2), 15, s.fx < 0 ? 0.0f : s.fxAmount, "Effect", k, false, s.fx < 0);
                if (s.mute) { g.setColour (col (T().bg, 0.45f)); g.fillRoundedRectangle (R (r.getX() + 2, 414, r.getWidth() - 4, 196), 10); }
            }
            void drawToys (double time)
            {
                const float at = rig.position();
                for (int q = 0; q < im::kParts; ++q)
                {
                    const int group = set.part[(size_t) q].source.group; if (group < 0) continue;
                    const int e = group < im::kEngineSources ? group : kMachineToy[group - im::kEngineSources];
                    constexpr int w = 96, hh = 60; buf.assign ((size_t) (w * hh), 0u);
                    toys::Live v; v.time = time; v.level = at >= 0 ? (loops() ? 0.6f : juce::jmax (0.0f, 1.0f - at * 3.0f)) : 0.0f; v.hitAge = (float) juce::jmin (1.0e9, time - struck);
                    toys::draw (e, v, kEngineTint[e], buf.data(), w, hh);
                    auto& img = toy[(size_t) q]; if (! img.isValid()) img = juce::Image (juce::Image::ARGB, w, hh, true, juce::SoftwareImageType());
                    juce::Image::BitmapData px (img, juce::Image::BitmapData::writeOnly);
                    for (int y = 0; y < hh; ++y) std::memcpy (px.getLinePointer (y), buf.data() + (size_t) y * w, (size_t) w * 4);
                }
            }

            // ---------- the clock
            void timerCallback() override
            {
                const double time = juce::Time::getMillisecondCounterHiRes() * 0.001; bool again = false;
                if (rig.version() != seen) { seen = rig.version(); shown = rig.hit(); again = true; }
                if (const auto s = rig.settings(); ! dragging() && ! im::same (s, set)) { set = s; again = true; }      // a project or a preset changed it
                if (hear && ! dragging() && rig.ready()) { hear = false; if (! loops()) strike(); }      // a loop is started by hand; one that runs follows by itself
                const bool live = rig.position() >= 0;
                if (live || wasLive || again || first) { drawToys (time); again = true; }
                if (rig.ready() != wasReady) { wasReady = ! wasReady; again = true; }
                wasLive = live; first = false; if (again) repaint();
            }
            bool edited() const { im::Settings s (set.instrument); s.load (set.preset); return ! im::same (s, set); }
            void strike() { rig.play(); struck = juce::Time::getMillisecondCounterHiRes() * 0.001; }
            void apply (bool sound = true) { rig.set (set); if (sound) hear = true; repaint(); }

            // ---------- the mouse
            bool dragging() const { return held != nullptr || screenDrag || farDrag; }
            float* knobUnder (P2 at)
            {
                for (int k = 0; k < im::kBig; ++k) if (at.getDistanceFrom (bigAt (k)) < 46) return &set.big[(size_t) k];
                for (int q = 0; q < im::kParts; ++q)
                {
                    auto& s = set.part[(size_t) q];
                    if (at.getDistanceFrom (knobAt (q, 0)) < 22) return &s.knob; if (at.getDistanceFrom (knobAt (q, 1)) < 22) return &s.level; if (s.fx >= 0 && at.getDistanceFrom (knobAt (q, 2)) < 22) return &s.fxAmount;
                }
                return nullptr;
            }
            float restOf (const float* v) const { for (const auto& s : set.part) if (v == &s.fxAmount) return 1.0f; return 0.5f; }
            void mouseMove (const juce::MouseEvent& e) override { mouse = e.position; repaint(); }
            void mouseExit (const juce::MouseEvent&) override { mouse = { -1, -1 }; repaint(); }
            void mouseDown (const juce::MouseEvent& e) override
            {
                const P2 at = e.position; downAt = at; grabKeyboardFocus();
                if ((held = knobUnder (at)) != nullptr) { from = *held; return; }
                if (at.getDistanceFrom (handle()) < 16) { screenDrag = true; from = set.big[5]; return; }
                if (farTrack.expanded (8).contains (at)) { farDrag = true; setFar (at.x); return; }
                if (playKey.contains (at) || (screen.contains (at) && ! loops())) strike();
            }
            void setFar (float x) { set.distance = std::pow (50.0f, juce::jlimit (0.0f, 1.0f, (x - farTrack.getX()) / farTrack.getWidth())); repaint(); rig.set (set); }
            void mouseDrag (const juce::MouseEvent& e) override
            {
                mouse = e.position;
                if (held != nullptr) { *held = juce::jlimit (0.0f, 1.0f, from - (float) e.getDistanceFromDragStartY() * (e.mods.isShiftDown() ? 0.001f : 0.005f)); rig.set (set); repaint(); return; }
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
                for (int i = 0; i < im::kInstruments; ++i) if (tab (i).contains (at) && i != set.instrument) { rig.choose (i); set = rig.settings(); note.clear(); hear = true; repaint(); return; }
                if (gearKey.contains (at)) menu();
                if (prevKey.contains (at)) load ((set.preset + count() - 1) % count());
                if (nextKey.contains (at)) load ((set.preset + 1) % count());
                if (nameKey.contains (at)) presetMenu();
                if (saveKey.contains (at)) save();
                if (diceKey.contains (at)) dice();
                if (takesKey.contains (at)) takes();
                if (exportKey.contains (at)) exportOne();
                if (dragKey.contains (at)) say ("Drag this key onto a track or a folder.");
                for (int q = 0; q < im::kParts; ++q)
                {
                    auto& s = set.part[(size_t) q];
                    if (muteKey (q, 0).contains (at)) { s.mute = ! s.mute; apply(); }
                    if (muteKey (q, 1).contains (at)) { s.solo = ! s.solo; apply(); }
                    for (int d : { -1, 1 })
                    {
                        if (sourceKey (q, d).contains (at))
                        {
                            if (s.source.group < 0) s.source = im::refOf (im::presets (set.instrument)[(size_t) set.preset].part[q].source);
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
                else if (farTrack.expanded (8).contains (e.position)) { set.distance = 1.0f; apply(); }
            }
            void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
            {
                if (float* v = knobUnder (e.position)) { *v = juce::jlimit (0.0f, 1.0f, *v + (w.deltaY > 0 ? 0.02f : w.deltaY < 0 ? -0.02f : 0.0f)); apply(); }
            }
            bool keyPressed (const juce::KeyPress& k) override
            {
                if (k.isKeyCode (juce::KeyPress::spaceKey)) { strike(); return true; }
                if (k.isKeyCode (juce::KeyPress::leftKey) || k.isKeyCode (juce::KeyPress::rightKey)) { load ((set.preset + (k.isKeyCode (juce::KeyPress::leftKey) ? count() - 1 : 1)) % count()); return true; }
                return false;
            }

            // ---------- what the keys do
            void say (const Str& s) { note = s; repaint(); }
            void load (int i) { set.load (i); rig.setName ({}); note.clear(); apply(); }
            void open (juce::PopupMenu& m, R at, std::function<void (int)> take)
            {
                juce::Component::SafePointer<Front> safe (this); const int was = set.instrument;
                m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (at.toNearestInt())).withParentComponent (getParentComponent()), [safe, take, was] (int r) { if (safe != nullptr && r > 0 && safe->set.instrument == was) take (r); });
            }
            void sourceMenu (int q)
            {
                juce::PopupMenu m; const auto now = set.part[(size_t) q].source;
                for (int group = 0; group < im::kEngineSources + im::kMachines; ++group)
                {
                    if (group == 0) m.addSectionHeader ("Cabal's sources");
                    if (group == im::kEngineSources) m.addSectionHeader ("The instruments");
                    juce::PopupMenu sub; for (int i = 0; i < im::itemsIn (group); ++i) sub.addItem (1 + group * 100 + i, im::itemName ({ group, i }), true, now.group == group && now.item == i);
                    m.addSubMenu (im::groupName (group), sub, true, juce::Image(), now.group == group);
                }
                m.addSeparator(); m.addItem (5000, "Your own file...", true, now.group < 0);
                open (m, sourceKey (q, 0), [this, q] (int r) { if (r == 5000) askFile (q); else { set.part[(size_t) q].source = { (r - 1) / 100, (r - 1) % 100 }; apply(); } });
            }
            void fxMenu (int q)
            {
                juce::PopupMenu m; const auto& s = set.part[(size_t) q];
                m.addItem (1, "No effect", true, s.fx < 0); m.addSeparator();
                for (int f = 0; f < im::kEffects; ++f)
                {
                    juce::PopupMenu sub; for (int i = 0; i < modules::kEach; ++i) sub.addItem (100 + f * 100 + i, modules::effect (f, i).name, true, s.fx == f && s.fxPreset == i);
                    m.addSubMenu (im::kEffectName[f], sub, true, juce::Image(), s.fx == f);
                }
                open (m, fxKey (q, 0), [this, q] (int r) { auto& p_ = set.part[(size_t) q]; if (r == 1) p_.fx = -1; else { p_.fx = (r - 100) / 100; p_.fxPreset = (r - 100) % 100; if (p_.fxAmount <= 0.001f) p_.fxAmount = 1.0f; } apply(); });
            }
            void takeFile (int q, const juce::File& f)
            {
                auto s = set.part[(size_t) q]; if (! im::loadFile (s, f)) { say ("That file could not be read."); return; }
                set.part[(size_t) q] = s; note.clear(); apply();
            }
            void askFile (int q)
            {
                chooser = std::make_unique<juce::FileChooser> ("A sound for " + Str (def().part[q]), juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
                juce::Component::SafePointer<Front> safe (this); const int was = set.instrument;
                chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe, q, was] (const juce::FileChooser& c) { if (safe != nullptr && safe->set.instrument == was && c.getResult().existsAsFile()) safe->takeFile (q, c.getResult()); });
            }
            bool isInterestedInFileDrag (const juce::StringArray& files) override { return files.size() == 1 && juce::File (files[0]).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3"); }
            void filesDropped (const juce::StringArray& files, int x, int y) override { if (sending) return; for (int q = 0; q < im::kParts; ++q) if (card (q).contains ((float) x, (float) y)) takeFile (q, juce::File (files[0])); }
            Str presetFolder() const { return Str (def().name) + " Presets"; }
            void presetMenu()
            {
                juce::PopupMenu m; for (int i = 0; i < count(); ++i) m.addItem (i + 1, im::presets (set.instrument)[(size_t) i].name, true, i == set.preset && rig.name() == im::presets (set.instrument)[(size_t) i].name);
                auto files = im::folder (presetFolder().toRawUTF8()).findChildFiles (juce::File::findFiles, false, "*.xml"); files.sort();
                if (! files.isEmpty()) m.addSectionHeader ("Yours");
                for (int i = 0; i < files.size(); ++i) m.addItem (1000 + i, files[i].getFileNameWithoutExtension());
                open (m, nameKey, [this, files] (int r)
                {
                    if (r < 1000) { load (r - 1); return; }
                    if (auto x = juce::parseXML (files[r - 1000])) { const auto got = im::read (*x); if (got.instrument != set.instrument) { say ("That sound is for another instrument."); return; } set = got; rig.setName (files[r - 1000].getFileNameWithoutExtension()); apply(); }
                });
            }
            void save()
            {
                const auto dir = im::folder (presetFolder().toRawUTF8());
                int i = 1; juce::File f; do f = dir.getChildFile (Str (im::presets (set.instrument)[(size_t) set.preset].name) + " " + Str (i++) + ".xml"); while (f.existsAsFile());
                chooser = std::make_unique<juce::FileChooser> ("Save this sound", f, "*.xml"); dir.createDirectory();
                juce::Component::SafePointer<Front> safe (this); const auto s = set;
                chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [safe, s] (const juce::FileChooser& c)
                {
                    const auto to = c.getResult(); if (safe == nullptr || to == juce::File()) return;
                    juce::XmlElement e (im::kTag); im::write (s, e);
                    if (e.writeTo (to.withFileExtension ("xml"))) { safe->rig.setName (to.getFileNameWithoutExtension()); safe->say ("Saved."); } else safe->say ("It could not be saved there.");
                });
            }
            void dice()      // another sound: any source on any card, sometimes an effect, around a preset
            {
                auto& rnd = juce::Random::getSystemRandom(); set.load (rnd.nextInt (count())); rig.setName ({});
                for (int q = 0; q < im::kParts; ++q)
                {
                    auto& s = set.part[(size_t) q]; s.knob = 0.3f + 0.4f * rnd.nextFloat();
                    if (rnd.nextFloat() < 0.6f) { const int group = rnd.nextInt (im::kEngineSources + im::kMachines); s.source = { group, rnd.nextInt (im::itemsIn (group)) }; }
                    if (rnd.nextFloat() < 0.25f) { s.fx = rnd.nextInt (im::kEffects); s.fxPreset = rnd.nextInt (modules::kEach); s.fxAmount = 0.3f + 0.5f * rnd.nextFloat(); }
                }
                for (int k = 0; k < im::kBig; ++k) set.big[(size_t) k] = 0.3f + 0.4f * rnd.nextFloat();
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
                juce::Component::SafePointer<Front> safe (this); const auto s = set; const double sr = shown != nullptr ? shown->sr : 48000.0; const auto name = fileName();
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
            im::Settings set; std::shared_ptr<const im::Hit> shown; int seen = -1; bool hear = false, wasReady = false, wasLive = false, first = true, screenDrag = false, farDrag = false, sending = false;
            float* held = nullptr; float from = 0; P2 mouse { -1, -1 }, downAt; Str note; double struck = -1.0e9;
            std::array<juce::Image, im::kParts> toy; std::vector<std::uint32_t> buf; std::unique_ptr<juce::FileChooser> chooser;
        };
    }

    std::unique_ptr<juce::Component> makeImpactView (CabalProcessor& p, std::function<void()> workshop, std::function<void (bool)> theme) { return std::make_unique<Front> (p, std::move (workshop), std::move (theme)); }
}
