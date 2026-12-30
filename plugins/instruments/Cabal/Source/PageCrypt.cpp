// Cabal: CRYPT, the ten effects. The chain with its two sends, and two panels with one tab for each effect.
#include "CabalEditor.h"
#include "CabalLook.h"

namespace cnc::ui
{
    static const char* const kFxName[kFx] = { "Drive", "Chorus", "Transient", "EQ", "Compressor", "Tape stop", "Delay", "Grain", "Afterimage", "Reverb" };
    static void corner (G& g, R r, const Str& s, Just j = Just::topRight) { text (g, s, r.reduced (8, 5), plex (11), col (Scr().muted), j); }
    static std::array<float, kNumParams>& hostNow (Host& h) { static std::array<float, kNumParams> a; for (int i = 0; i < kNumParams; ++i) a[(size_t) i] = h.get (i); return a; }

    // the two lights of this page: the effect's own colour for what it does, a cool blue for what comes in
    static const Tint& lightOf (int f) { static const std::array<Tint, kFx> t = [] { std::array<Tint, kFx> a; for (int i = 0; i < kFx; ++i) a[(size_t) i] = Tint (col (kFxTint[i])); return a; }(); return t[(size_t) f]; }
    static const Tint& cool() { static const Tint t (col (Scr().trace)); return t; }
    static std::uint64_t dialsOf (Host& h, int f) { std::uint64_t k = (std::uint64_t) f + 7; for (int c = fxOn (f); c < (f + 1 < kFx ? fxOn (f + 1) : pSendA); ++c) k = stir (k, h.get (c)); for (int d = 0; d < kFxMore[f]; ++d) k = stir (k, h.get (fxM (f, d))); for (int o : { vA, vB, vC }) k = stir (k, h.get (fxS (f, o))); return k; }
    // a history or a spectrum of 256 values
    static void past (Light& L, const float* y, R q, const Tint& t, float strength, float fill, float width = 1.5f) { P2 p[256]; glow (L, p, trace (p, y, 256, q, 0, 1), t, q.getBottom(), strength, fill, width); }
    // a transfer curve: x 0..1 across, lit brighter as far as the sound reaches into it, with a point where it is now
    static void reach (Light& L, const std::function<P2 (float)>& at, float from, float to, float now, float base, int f)
    {
        std::array<P2, 161> p, o; std::array<float, 161> a; const auto& t = lightOf (f); const bool on = now > -0.5f; for (int i = 0; i <= 160; ++i) { const float x = (float) i / 160; p[(size_t) i] = at (x); o[(size_t) i] = { p[(size_t) i].x, base }; a[(size_t) i] = on && x >= from && x <= to ? 0.75f : 0.32f; }
        L.ribbon (p.data(), o.data(), 161, t.deep, 0.05f, 0.006f); L.poly (p.data(), a.data(), 161, t.main, 1.8f); for (auto& x : a) x = x > 0.5f ? 0.45f : 0.08f; L.poly (p.data(), a.data(), 161, t.hot, 1.1f); if (on) spark (L, at (now), t);
    }

    // the band split: what lies outside passes the effect clean. A tag in a corner of the picture, dragged up or down
    struct SplitTag : ValueCtl
    {
        using ValueCtl::ValueCtl;
        void paint (G& g) override
        {
            const bool below = label == "Clean below", in = below ? own() > 20.5f : own() < 19999.0f; const R r = getLocalBounds().toFloat().reduced (0.5f);
            const bool quiet = ! in && ! hot;                                          // unused: no box, only its name
            if (! quiet) { g.setColour (col (Scr().tabClosed).withAlpha (0.9f)); g.fillRoundedRectangle (r, 5); g.setColour (in ? colour : col (Scr().line2)); g.drawRoundedRectangle (r, 5, 1); }
            text (g, label, r.reduced (7, 0), plex (11.3f, 1), col (Scr().muted, quiet ? 0.6f : 1.0f), Just::centredLeft); if (in || hot) text (g, in ? shown() : Str ("off"), r.reduced (7, 0), mono (11.3f), in ? col (Scr().value) : col (Scr().muted), Just::centredRight);
            ring (g, r, 5);
        }
        R valueArea() const override { return getLocalBounds().toFloat(); }
    };

    static void effect (Panel& p, int f)
    {
        Host& h = p.h; const Col k = tinted (kFxTint[f]), m = col (T().muted); const auto& A = h.v.fxA[(size_t) f]; const auto& B = h.v.fxB[(size_t) f]; p.lamp (17, 45, fxOn (f), col (T().value)); auto& nm = p.add<Note> (R (31, 35, 104, 21), kFxName[f], 14.0f, col (T().text)); nm.f = plex (15, 2);
        auto& lane = p.seg (R (447, 35, 148, 21), fxS (f, vLane), list (names::lane)); p.add<ModulePill> (R (296, 34, 146, 23), -1, f); auto& s = p.button (R (599, 35, 22, 21), "Solo", [&h, f] { h.edit ([f] (State& q) { q.fxSolo = (std::int8_t) (q.fxSolo == f ? -1 : f); }); }); s.on = [&h, f] { return h.st().fxSolo == f; }; s.fill = col (T().solo); s.tip = "Hear only this effect.";
#if CABAL_BENCH
        lane.setVisible (false); s.setVisible (false);      // one effect alone: no sends, nothing to solo
#else
        juce::ignoreUnused (lane, s);
#endif
        auto row = [&] (std::vector<std::pair<int, Str>> d, float y, float r) { const float w = 613.0f / (float) d.size(); for (size_t i = 0; i < d.size(); ++i) p.dial (d[i].first, 8 + w * ((float) i + 0.5f), y, r == 25 ? 29.0f : r, d[i].second, k); }; auto menu = [&] (juce::StringArray i) -> Menu& { return p.menu (R (121, 35, 121, 21), fxS (f, vA), std::move (i)); }; const R left (8, 62, 214, 282), right (228, 62, 393, 282), full (8, 62, 613, 282); auto snd = [&h, f] { return h.sounding && h.on (fxOn (f)); }; auto cap = [&] (float x, float w, const char* t) { p.note (R (x, 478, w, 13), t, m, 11, Just::centred); };
        auto off = [&h, f] (G& g, R r) { if (! h.on (fxOn (f))) text (g, "Off: its lamp switches it on", r.translated (0, -14), plex (11.5f), col (Scr().muted), Just::centred); };
        const KeyOf key = [&h, f] { return dialsOf (h, f); };
        switch (f)
        {
            case xDrive:
                menu ({ "Tape", "Tube", "Transformer", "Soft clip", "Hard clip", "Diode", "Fold", "Rectify", "Fuzz", "Crush" });
                lightBox (p.display (left, {}), key, [] (G& g, R r) { const auto q = r.reduced (14, 26); g.setColour (col (Scr().faint, 0.7f)); g.drawLine (q.getX(), q.getBottom(), q.getRight(), q.getY(), 0.8f); corner (g, r, "out", Just::topLeft); corner (g, r, "in", Just::bottomRight); }, [&h, snd] (Light& L, R r)
                {
                    const int t = h.geti (fxS (xDrive, vA)); const float d = h.get (fxP (xDrive, 0)), b = h.get (fxP (xDrive, 1)), in = snd() ? juce::jmin (1.0f, h.v.fxPos[xDrive]) : 0.0f; const bool mt = h.geti (fxS (xDrive, vC)) == 0; const auto q = r.reduced (14, 26);
                    reach (L, [=] (float x) { return P2 (q.getX() + x * q.getWidth(), q.getCentreY() - juce::jlimit (-1.0f, 1.0f, Effects::driveCurve (t, d, b, mt, 2 * x - 1)) * q.getHeight() / 2); }, 0.5f - in / 2, 0.5f + in / 2, in > 0.001f ? 0.5f + in / 2 : -1.0f, q.getCentreY(), xDrive);
                });
                lightBox (p.display (right, {}), key, [] (G& g, R r) { g.setColour (col (Scr().line2, 0.7f)); g.fillRect (R (r.getX(), r.getCentreY(), r.getWidth(), 0.8f)); }, [snd, &A, &B, f] (Light& L, R r)
                {
                    if (! snd()) return; float pk = 0.05f; for (int i = 0; i < 256; ++i) pk = juce::jmax (pk, std::abs (A[(size_t) i]), std::abs (B[(size_t) i])); const auto q = r.reduced (0, 26); P2 a[256]; glow (L, a, trace (a, A.data(), 256, q, -pk, pk), cool(), q.getCentreY(), 0.24f, 0, 1.2f); glow (L, a, trace (a, B.data(), 256, q, -pk, pk), lightOf (f), q.getCentreY(), 0.42f, 0.10f, 1.7f);
                }, [] (G& g, R r) { corner (g, r, "the wave: in blue as it comes in, in ember as it leaves"); });
                row ({ { fxP (f, 0), "Drive" }, { fxP (f, 1), "Bias" }, { fxP (f, 2), "Low keep" }, { fxP (f, 3), "Tone" }, { fxP (f, 4), "Output" }, { fxP (f, 5), "Mix" } }, 387, 25); p.seg (R (86, 455, 150, 21), fxS (f, vB), { "4x", "8x", "1x" }); cap (86, 150, "Quality"); p.seg (R (413, 455, 110, 21), fxS (f, vC), { "On", "Off" }); cap (413, 110, "Match level"); break;
            case xChorus:
                menu ({ "Ensemble", "Flanger", "Comb" });
                lightBox (p.display (R (8, 62, 352, 282), {}), key, [] (G& g, R r) { const auto q = r.reduced (34, 24); for (int ms = 0; ms <= 60; ms += 20) { const float y = q.getBottom() - q.getHeight() * (float) ms / 66; g.setColour (col (Scr().line, 0.7f)); g.fillRect (R (q.getX(), y, q.getWidth(), 0.7f)); text (g, Str (ms), R (r.getX() + 6, y - 7, 24, 14), plex (10), col (Scr().muted), Just::centredRight); } }, [&h, snd, &A, &B, f] (Light& L, R r)
                {
                    const auto q = r.reduced (34, 24); const int n = juce::jlimit (1, 8, h.geti (fxP (xChorus, 0))); const bool on = snd(); const float rest = h.get (fxP (xChorus, 3));
                    for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) { const float x = q.getX() + q.getWidth() * ((float) i + 0.35f + 0.3f * (float) c) / (float) n, y = q.getBottom() - q.getHeight() * juce::jlimit (0.0f, 1.0f, on ? A[(size_t) (i + 8 * c)] : rest / 66), lv = on ? juce::jlimit (0.0f, 1.0f, B[(size_t) i]) : 0; const auto& t = c == 0 ? lightOf (f) : cool(); L.streak (x, y, q.getBottom(), t.main, 0.12f + 0.38f * lv, 0.01f, 2.4f); L.point ({ x, y }, 5.5f, t.main, 0.4f + 0.7f * lv); L.point ({ x, y }, 2.2f, t.hot, 0.35f + 1.1f * lv); }
                }, [] (G& g, R r) { corner (g, r, "delay of each voice, ms: left ember, right blue"); }, 0.5f, 0.5f);
                lightBox (p.display (R (366, 62, 255, 282), {}, false), key, [] (G& g, R r) { axisHz (g, r, 40, 16000); }, [&h, f] (Light& L, R r)
                {
                    const float ms = h.get (fxP (xChorus, 3)), fb = h.get (fxP (xChorus, 4)) * 0.01f, mix = h.get (fxP (xChorus, 7)) * 0.01f; float y[200]; P2 q[200];
                    for (int i = 0; i < 200; ++i) { const float hz = 40 * std::pow (400.0f, (float) i / 199), a = 6.2831853f * hz * ms * 0.001f, re = std::cos (a), im = -std::sin (a), dr = 1 - fb * re, di = -fb * im, dn = juce::jmax (1e-4f, dr * dr + di * di), wr = (re * dr + im * di) / dn, wi = (im * dr - re * di) / dn; y[i] = 20 * std::log10 (juce::jmax (0.001f, std::hypot (1 - mix + mix * wr, mix * wi))); }
                    glow (L, q, trace (q, y, 200, r.withTrimmedTop (24), -30, 14), lightOf (f), r.getBottom(), 0.40f, 0.05f, 1.5f);
                }, [] (G& g, R r) { corner (g, r, "one voice at rest"); }, 0.3f, 0);
                row ({ { fxP (f, 0), "Voices" }, { fxP (f, 1), "Rate" }, { fxP (f, 2), "Depth" }, { fxP (f, 3), "Delay" }, { fxP (f, 4), "Feedback" }, { fxP (f, 7), "Mix" } }, 387, 25); p.quiet (R (8, 454, 613, 34), { { fxP (f, 5), "Detune" }, { fxP (f, 6), "Width" } }, k); break;
            case xTransient:
                menu ({ "Full range", "Lows", "Mids", "Highs" }); 
                lightBox (p.display (R (8, 62, 613, 197), {}), key, {}, [snd, &A, &B, f] (Light& L, R r)
                {
                    if (! snd()) return; const auto q = r.withTrimmedTop (22); past (L, B.data(), q, lightOf (f), 0.42f, 0.06f, 1.6f); const float w = q.getWidth() / 255; for (int i = 0; i < 256; ++i) if (const float up = juce::jlimit (0.0f, 1.0f, (A[(size_t) i] - 0.54f) * 3); up > 0) { const float y = q.getBottom() - juce::jlimit (0.0f, 1.0f, B[(size_t) i]) * q.getHeight(); L.streak (q.getX() + w * (float) i, y, q.getBottom(), lightOf (f).main, 0.40f * up, 0, w); }     // where it lifts, the level burns
                }, [] (G& g, R r) { corner (g, r, "level, the last four seconds; bright where it is lifted"); });
                lightBox (p.display (R (8, 264, 613, 80), {}), key, [] (G& g, R r) { g.setColour (col (Scr().line2)); g.fillRect (R (r.getX(), r.getCentreY(), r.getWidth(), 0.8f)); }, [snd, &A, f] (Light& L, R r) { if (! snd()) return; P2 q[256]; glow (L, q, trace (q, A.data(), 256, r, 0, 1), lightOf (f), r.getCentreY(), 0.42f, 0.12f, 1.6f); spark (L, q[255].translated (-3, 0), lightOf (f), 0.8f); }, [] (G& g, R r) { corner (g, r, "gain it adds, +18 to -18 dB"); });
                row ({ { fxP (f, 0), "Attack" }, { fxP (f, 1), "Sustain" }, { fxP (f, 3), "Drive" }, { fxP (f, 2), "Tilt" }, { fxP (f, 4), "Output" }, { fxP (f, 5), "Mix" } }, 387, 25); p.menu (R (230, 455, 170, 21), fxS (f, vC), { "Tape", "Clip", "Tube", "Diode", "Fold", "Fuzz" }).tip = "What Drive drives into (Anvil's saturators)."; cap (230, 170, "Saturator"); break;
            case xEq:
            {
                static int band = 3; p.seg (R (138, 35, 104, 21), fxS (f, vA), { "Pre", "Post", "Both" }).tip = "The analyser: before the EQ, after it, or both.";
                struct Eq { std::array<float, 200> hz {}, db {}; }; auto E = std::make_shared<Eq>(); for (int i = 0; i < 200; ++i) E->hz[(size_t) i] = 20 * std::pow (1000.0f, (float) i / 199); static const auto inner = [] (R r) { return r.withTrimmedBottom (16).withTrimmedRight (30); }; static const auto yOf = [] (R q, float v) { return q.getCentreY() - juce::jlimit (-1.0f, 1.0f, v / 20) * q.getHeight() / 2; };
                auto& d = lightBox (p.display (full, {}), [&h, f] { auto x = dialsOf (h, f); for (int i = 0; i < 16; ++i) x = stir (x, h.get (sEqType + i)); return x * 9 + (std::uint64_t) band; },
                [] (G& g, R r) { const auto q = inner (r); g.setColour (col (Scr().line2)); g.fillRect (R (q.getX(), q.getCentreY(), q.getWidth(), 0.8f)); for (int v : { 10, -10 }) text (g, (v > 0 ? "+" : "") + Str (v), R (r.getRight() - 28, yOf (q, (float) v) - 7, 22, 14), plex (10), col (Scr().muted), Just::centredRight); axisHz (g, r.withTrimmedRight (30), 20, 20000); },
                [&h, &A, &B, snd, E, f] (Light& L, R r)
                {
                    const auto q = inner (r); const int an = h.geti (fxS (xEq, vA)); if (snd()) { if (an != 1) past (L, A.data(), q, cool(), an == 0 ? 0.24f : 0.12f, 0.035f, 1.1f); if (an != 0) past (L, B.data(), q, cool(), 0.24f, 0.06f, 1.2f); }
                    const float* host = hostNow (h).data(); P2 c[200], o[200]; for (int i = 0; i < 200; ++i) o[i] = { q.getX() + q.getWidth() * (float) i / 199, q.getCentreY() }; Effects::eqResponse (h.st(), host, band, 0, 48000, E->hz.data(), E->db.data(), 200); for (int i = 0; i < 200; ++i) c[i] = { o[i].x, yOf (q, E->db[(size_t) i]) }; L.ribbon (c, o, 200, lightOf (f).main, 0.10f, 0.012f); L.poly (c, 200, lightOf (f).main, 0.10f, 1.1f);
                    Effects::eqResponse (h.st(), host, -1, 0, 48000, E->hz.data(), E->db.data(), 200); for (int i = 0; i < 200; ++i) c[i] = { o[i].x, yOf (q, E->db[(size_t) i]) }; glow (L, c, 200, lightOf (f), q.getCentreY(), 0.46f, 0.03f, 1.8f);
                },
                [&h, E] (G& g, R r) { const auto q = inner (r); for (int b = 0; b < 8; ++b) { const float at = hzX (h.get (eqBand (b, 0)), 20, 20000); const P2 c (q.getX() + q.getWidth() * at, yOf (q, E->db[(size_t) juce::jlimit (0, 199, (int) (at * 199))])); const bool me = b == band; if (me) halo (g, c, 17, col (Scr().accent), 0.6f); g.setColour (col (me ? Scr().accent : T().inset)); g.fillEllipse (R (17, 17).withCentre (c)); g.setColour (col (Scr().accentText)); g.drawEllipse (R (17, 17).withCentre (c), me ? 1.6f : 1.2f); text (g, Str (b + 1), R (17, 17).withCentre (c), plex (11, 2), me ? inkOn (col (Scr().accent)) : col (Scr().text), Just::centred); } });
                d.tip = "Drag a number: across for the frequency, up for the gain."; auto held = std::make_shared<int> (-1); Display* const dp = &d; d.mouse = [&h, held, dp] (const juce::MouseEvent& e, int w) { const float W = (float) dp->getWidth() - 30, H2 = ((float) dp->getHeight() - 16) * 0.5f; if (w == 0) { float best = 16; *held = -1; for (int b = 0; b < 8; ++b) { const float x = W * hzX (h.get (eqBand (b, 0)), 20, 20000); if (std::abs (x - (float) e.x) < best) { best = std::abs (x - (float) e.x); *held = b; } } if (*held >= 0) { if (band != *held) { band = *held; h.remake(); } h.p.begin (eqBand (band, 0)); h.p.begin (eqBand (band, 1)); } } if (w == 1 && *held >= 0) { h.p.setValue (eqBand (*held, 0), 20 * std::pow (1000.0f, juce::jlimit (0.0f, 1.0f, (float) e.x / W))); h.p.setValue (eqBand (*held, 1), juce::jlimit (-18.0f, 18.0f, (H2 - (float) e.y) / H2 * 20)); h.status = "Band " + Str (*held + 1) + ": " + show (h.get (eqBand (*held, 0)), "Hz", 0, false) + ", " + show (h.get (eqBand (*held, 1)), "dB", 1, true); } if (w == 2 && *held >= 0) { h.p.end (eqBand (*held, 0)); h.p.end (eqBand (*held, 1)); *held = -1; } };
                const int b = band; p.dial (eqBand (b, 0), 42.0f, 382, 25, "Freq", k); p.dial (eqBand (b, 1), 114.2f, 382, 25, h.geti (sEqType + b) == 0 || h.geti (sEqType + b) == 5 ? "Slope" : "Gain", k); p.dial (eqBand (b, 2), 187.8f, 382, 25, "Q", k); p.dial (fxP (f, 24), 261.2f, 382, 25, "Scale", k); p.dial (fxP (f, 25), 334.8f, 382, 25, "Output", k); p.dial (fxP (f, 26), 408.2f, 382, 25, "Mix", k); if (h.geti (sEqType + b) == 0 || h.geti (sEqType + b) == 5) dynamic_cast<ValueCtl*> ((p.kids.end() - 5)->get())->fmt = [] (float v) { return Str (Effects::eqSlope (v)) + " dB/oct"; };
                p.menu (R (463, 357, 158, 21), sEqType + b, list (names::eqType)).prefix = "Band " + Str (b + 1) + ": "; p.seg (R (463, 384, 158, 21), sEqType + 8 + b, list (names::eqChan)); auto& hb = p.button (R (463, 411, 158, 22), "Hear band " + Str (b + 1) + " alone", [&h, b] { h.change (fxS (xEq, vB), h.geti (fxS (xEq, vB)) == b + 1 ? 0.0f : (float) (b + 1)); }); hb.on = [&h, b] { return h.geti (fxS (xEq, vB)) == b + 1; };
                for (int i = 0; i < 8; ++i) { auto& q = p.button (R (8 + 76.8f * (float) i, 453, 75, 36), "", [&h, i] { band = i; h.remake(); }); q.on = [i] { return band == i; }; q.fill = tinted (kFxTint[xEq]).withAlpha (0.2f); q.icon = [&h, i] (G& g, R r, Col ink) { const bool on = band == i; const float z = h.get (eqBand (i, 0)); const int t = h.geti (sEqType + i); text (g, (z >= 1000 ? Str (z / 1000, 1) + "k" : Str (juce::roundToInt (z))) + (t == 0 || t == 5 ? Str() : "  " + show (h.get (eqBand (i, 1)), "", 1, true)), r.withHeight (20).translated (0, 1), plex (12, 1), on ? ink : col (T().text), Just::centred); text (g, Str (i + 1) + " " + names::eqType[t], r.withTrimmedTop (18).withTrimmedBottom (2), plex (10.5f), on ? ink.withMultipliedAlpha (0.75f) : col (T().muted), Just::centred); }; } break;
            }
            case xComp:
            {
                juce::StringArray ks { "Key: itself" }; for (int l = 0; l < 8; ++l) ks.add ("Key: " + Str (l + 1) + " " + h.layerName (l)); menu (ks);
                const bool three = h.geti (fxS (xComp, vB)) != 0;
                if (three) for (int b = 0; b < 3; ++b)
                {
                    const float y = 94 + 78.0f * (float) b; p.note (R (14, y + 26, 110, 20), b == 0 ? "Low" : b == 1 ? "Mid" : "High", col (T().text), 15, Just::centredLeft, 2);
                    for (int d = 0; d < 3; ++d) p.dial (fxP (f, 9 + 3 * b + d), 200 + 150.0f * (float) d, y + 34, 22, d == 0 ? "Threshold" : d == 1 ? "Drive" : "Level", k);
                }
                else
                {
                lightBox (p.display (left, {}), key, [&h] (G& g, R r) { const auto q = r.reduced (14, 26); g.setColour (col (Scr().faint, 0.7f)); g.drawLine (q.getX(), q.getBottom(), q.getRight(), q.getY(), 0.8f); const float x = q.getX() + q.getWidth() * (h.get (fxP (xComp, 0)) + 60) / 60; g.fillRect (R (x, q.getY(), 0.8f, q.getHeight())); corner (g, r, "out, dB", Just::topLeft); corner (g, r, "in, dB", Just::bottomRight); }, [&h, snd] (Light& L, R r)
                {
                    const float th = h.get (fxP (xComp, 0)), ra = h.get (fxP (xComp, 1)), kn = h.get (fxP (xComp, 2)), mk = h.get (fxP (xComp, 6)), in = snd() ? juce::jlimit (0.0f, 1.0f, h.v.fxB[xComp][255]) : -1.0f; const auto q = r.reduced (14, 26);
                    reach (L, [=] (float x) { return P2 (q.getX() + q.getWidth() * x, q.getBottom() - q.getHeight() * juce::jlimit (0.0f, 1.0f, (Effects::compOut (-60 + 60 * x, th, ra, kn, mk) + 60) / 60)); }, 0, in, in, q.getBottom(), xComp);
                });
                lightBox (p.display (R (228, 62, 371, 282), {}), key, {}, [snd, &A, &B, f] (Light& L, R r) { if (! snd()) return; const auto q = r.withTrimmedTop (22); past (L, B.data(), q, cool(), 0.26f, 0.05f, 1.2f); float y[256]; P2 c[256]; for (int i = 0; i < 256; ++i) y[i] = 1 - A[(size_t) i]; glow (L, c, trace (c, y, 256, q, 0, 1), lightOf (f), q.getY(), 0.45f, 0.12f, 1.7f); }, [] (G& g, R r) { corner (g, r, "level in blue; from the top, what it takes away"); });
                lightBox (p.display (R (604, 62, 17, 282), {}), key, {}, [snd, &h, f] (Light& L, R r) { const float v = snd() ? juce::jlimit (0.0f, 1.0f, h.v.fxPos[xComp]) : 0, y = r.getY() + 4 + (r.getHeight() - 8) * v; if (v < 0.002f) return; L.streak (r.getCentreX(), r.getY() + 4, y, lightOf (f).main, 0.18f, 0.60f, 7); L.streak (r.getCentreX(), y - 1.5f, y, lightOf (f).hot, 0.9f, 0.9f, 7); }, {}, 0.4f, 0.4f).grid = false;
                }
                row ({ { fxP (f, 0), "Threshold" }, { fxP (f, 1), "Ratio" }, { fxP (f, 3), "Attack" }, { fxP (f, 4), "Release" }, { fxP (f, 6), "Makeup" }, { fxP (f, 18), "Mix" } }, 387, 25);
                auto& bs = p.seg (R (10, 455, 170, 21), { "1 band", "3 bands" }, [&h, f] { return h.geti (fxS (f, vB)); }, [&h, f] (int v) { h.change (fxS (f, vB), (float) v); h.remake(); }); bs.tip = "Three bands: low, mid and high are each compressed and driven by themselves."; juce::ignoreUnused (bs);
                if (three) p.quiet (R (188, 454, 433, 34), { { fxP (f, 2), "Knee" }, { fxP (f, 5), "Key low cut" }, { fxP (f, 7), "Low split" }, { fxP (f, 8), "High split" } }, k);
                else p.quiet (R (188, 454, 433, 34), { { fxP (f, 2), "Knee" }, { fxP (f, 5), "Key low cut" } }, k);
                break;
            }
            case xTape:
            {
                auto& b = p.button (R (138, 35, 80, 21), "Stop now", [&h] { h.change (fxS (xTape, vA), h.on (fxS (xTape, vA)) ? 0.0f : 1.0f); }); b.on = [&h] { return h.on (fxS (xTape, vA)); }; 
                lightBox (p.display (R (8, 62, 613, 180), {}), key, {}, [snd, &A, f] (Light& L, R r) { if (! snd()) return; const auto q = r.withTrimmedTop (22); P2 c[256]; glow (L, c, trace (c, A.data(), 256, q, 0, 1.05f), lightOf (f), q.getBottom(), 0.44f, 0.09f, 1.7f); spark (L, c[255].translated (-3, 0), lightOf (f)); }, [] (G& g, R r) { corner (g, r, "speed, the last four seconds"); });
                lightBox (p.display (R (8, 247, 613, 97), {}), key, {}, [snd, &B] (Light& L, R r) { if (snd()) past (L, B.data(), r.withTrimmedTop (18), cool(), 0.32f, 0.08f, 1.4f); }, [] (G& g, R r) { corner (g, r, "level"); });
                row ({ { fxP (f, 0), "Stop" }, { fxP (f, 1), "Hold" }, { fxP (f, 2), "Start" }, { fxP (f, 3), "Curve" }, { fxP (f, 5), "Mix" } }, 387, 25); p.menu (R (40, 455, 170, 21), fxS (f, vB), { "Only by hand", "Every bar", "Every 2 bars", "Every 4 bars" }); cap (40, 170, "By itself"); auto& q = p.add<Num> (R (232, 455, 150, 21), fxS (f, vC), "Key", k); q.fmt = [] (float v) { return v < 0.5f ? Str ("none") : noteName (23 + juce::roundToInt (v)); }; cap (232, 150, "Hold it to stop"); p.quiet (R (404, 454, 210, 34), { { fxP (f, 4), "Low pass" }, { fxM (f, 0), "Spin back" } }, k); break;
            }
            case xDelay:
            {
                { juce::StringArray ks { "Clean", "Tape", "Dark", "Crushed" }; for (const char* s : fx::kStoneName) ks.add (s); auto& m2 = menu (ks); m2.heads = { { 0, "Echoes" }, { fx::kStone0, "After Hailstone: line 1 sets the length" } }; m2.setBounds (R (121, 35, 158, 21).toNearestInt()); } for (int n = 0; n < 4; ++n) { const float y = 62 + 70.8f * (float) n; const Col c = k.withMultipliedAlpha (1.0f - 0.17f * (float) n); p.note (R (12, y + 4, 20, 20), Str (n + 1), c, 13, Just::centred, 2); auto& t = p.add<Num> (R (32, y + 4, 96, 21), delayLine (n, 0), "Time", c); t.fmt = [&h] (float v) { if (h.on (fxS (xDelay, vB))) return Str (juce::roundToInt (Effects::delayMs (v, true, h.p.tempo()))) + " ms"; static const float at[] = { 0.0625f, 0.125f, 0.1667f, 0.25f, 0.3333f, 0.375f, 0.5f, 0.6667f, 0.75f, 1, 1.5f, 2, 3, 4, 8 }; static const char* const nm2[] = { "1/64", "1/32", "1/16 T", "1/16", "1/8 T", "1/16 D", "1/8", "1/4 T", "1/8 D", "1/4", "1/4 D", "1/2", "1/2 D", "1 bar", "2 bars" }; for (int i = 0; i < 15; ++i) if (std::abs (v - at[i]) < 0.004f) return Str (nm2[i]); return Str (v, 2) + " bt"; }; auto& l = p.add<Slider> (R (10, y + 36, 120, 20), delayLine (n, 1), "Level", c); juce::ignoreUnused (l); auto& q = p.add<Quiet> (R (134, y + 2, 44, 34), delayLine (n, 1), "Level", c); q.last = true; auto& z = p.add<Quiet> (R (178, y + 2, 42, 34), delayLine (n, 2), "Pan", c); z.last = true; z.fmt = [] (float v) { return std::abs (v) < 0.5f ? Str ("C") : Str (std::abs (juce::roundToInt (v))) + (v < 0 ? " L" : " R"); }; }
                struct Echo { float span = 1; }; auto S = std::make_shared<Echo>();
                lightBox (p.display (R (222, 62, 399, 282), {}), [&h, f] { return stir (dialsOf (h, f), (float) h.p.tempo()); }, [] (G& g, R r) { const auto q = r.reduced (22, 28); g.setColour (col (Scr().line2)); g.fillRect (R (q.getX(), q.getCentreY(), q.getWidth(), 0.8f)); corner (g, r, "L", Just::topLeft); corner (g, r, "R", Just::bottomLeft); }, [&h, snd, &B, S, f] (Light& L, R r)
                {
                    const auto q = r.reduced (22, 28); const double bpm = h.p.tempo(); const bool on = snd(); const auto& t0 = lightOf (f); float far_ = 0.25f; auto secs = [&] (int n) { return (float) Effects::delayMs (h.get (delayLine (n, 0)), h.on (fxS (xDelay, vB)), bpm) * 0.001f; }; for (int n = 0; n < 4; ++n) if (h.get (delayLine (n, 1)) > 0.5f) far_ = juce::jmax (far_, secs (n));
                    const int kind = h.geti (fxS (xDelay, vA)); if (kind >= fx::kStone0)
                    {
                        // the stones: the pattern and its first repeats, each echo a stroke placed by its side and lifted or sunk by its pitch
                        const auto& set = fx::stones()[(size_t) juce::jmin (kind - fx::kStone0, fx::kStones - 1)]; const float lv = h.get (delayLine (0, 1)) * 0.01f, len = juce::jmin (10.0f, 2 * secs (0)), fb = h.get (fxP (xDelay, 12)) * 0.01f, half = q.getHeight() / 2, lp = h.get (delayLine (0, 2)) * 0.01f; const bool ping = h.on (fxS (xDelay, vC)); const float span = S->span = juce::jmax (0.05f, len * 2);
                        L.streak (q.getX(), q.getY(), q.getBottom(), t0.main, 0.7f, 0.7f, 2.2f); if (lv < 0.005f) return; float a = lv;
                        for (int k = 0; k < 2; ++k, a *= fb) for (int i = 0; i < set.n; ++i)
                        {
                            const auto& E = set.e[i]; const float g = a * juce::jmin (1.0f, E.gain); if (g < 0.02f) continue; const float ago = len * ((float) k + E.frac), x = q.getX() + q.getWidth() * ago / span, pan = juce::jlimit (-1.0f, 1.0f, (ping ? E.ping : E.pan) + lp);
                            const float y = q.getCentreY() - juce::jlimit (-24.0f, 24.0f, E.semis) / 24 * half * 0.5f, up = g * juce::jmin (1.0f, 1 - pan) * half * 0.5f, dn = g * juce::jmin (1.0f, 1 + pan) * half * 0.5f;
                            L.streak (x, y - up, y, t0.main, 0.5f, 0.8f, 2); L.streak (x, y, y + dn, t0.main, 0.8f, 0.5f, 2); L.point ({ x, y }, 2.6f, t0.hot, 0.5f);
                        }
                        return;
                    }
                    const float span = S->span = far_ * 4, fb = h.get (fxP (xDelay, 12)) * 0.01f, half = q.getHeight() / 2; auto was = [&] (float ago) { return ! on || ago >= 4 ? 0.0f : juce::jlimit (0.0f, 1.0f, B[(size_t) juce::jlimit (0, 255, 255 - (int) (ago * 64))]); };      // how loud the echoes were so many seconds ago
                    if (on) { P2 a[120], b[120]; for (int i = 0; i < 120; ++i) { const float u = (float) i / 119, y = was (u * span) * half * 0.42f, x = q.getX() + u * q.getWidth(); a[i] = { x, q.getCentreY() - y }; b[i] = { x, q.getCentreY() + y }; } L.ribbon (a, b, 120, cool().deep, 0.10f, 0.10f, 0.15f); }
                    const float now = 0.35f + 0.65f * was (0); L.streak (q.getX(), q.getY(), q.getBottom(), t0.main, now, now, 2.2f);
                    for (int n = 0; n < 4; ++n)
                    {
                        const float lv = h.get (delayLine (n, 1)) * 0.01f, t = secs (n), pan = h.get (delayLine (n, 2)) * 0.01f; if (lv < 0.005f || t <= 0) continue; float a = lv;
                        for (int e = 1; e < 40 && t * (float) e <= span && a > 0.02f; ++e, a *= fb) { const float x = q.getX() + q.getWidth() * t * (float) e / span, up = a * juce::jmin (1.0f, 1 - pan) * half, dn = a * juce::jmin (1.0f, 1 + pan) * half, hot = was (t * (float) e), s = (1.0f - 0.15f * (float) n) * (0.30f + 0.75f * hot), y = q.getCentreY(); L.streak (x, y - up, y, t0.main, s * 0.7f, s, 2); L.streak (x, y, y + dn, t0.main, s, s * 0.7f, 2); for (float v : { y - up, y + dn }) L.point ({ x, v }, 2.6f, t0.hot, 0.25f + 1.1f * hot); }
                    }
                }, [S] (G& g, R r) { text (g, Str (S->span, 2) + " s", r.reduced (8, 5), plex (10), col (Scr().muted), Just::bottomRight); corner (g, r, "the echoes; the sound runs through them"); }, 0.4f, 0.5f);
                row ({ { fxP (f, 12), "Feedback" }, { fxP (f, 13), "Low cut" }, { fxP (f, 14), "High cut" }, { fxP (f, 15), "Ducking" }, { fxP (f, 16), "Waver" }, { fxP (f, 17), "Width" }, { fxP (f, 18), "Mix" } }, 387, 23); p.seg (R (106, 455, 110, 21), fxS (f, vB), { "Sync", "ms" }); cap (106, 110, "Time"); p.seg (R (413, 455, 110, 21), fxS (f, vC), { "Off", "On" }); cap (413, 110, "Ping-pong"); break;
            }
            case xGrain: { auto& b = p.button (R (138, 35, 70, 21), "Freeze", [&h] { h.change (fxS (xGrain, vA), h.on (fxS (xGrain, vA)) ? 0.0f : 1.0f); }); b.on = [&h] { return h.on (fxS (xGrain, vA)); }; 
                lightBox (p.display (R (8, 62, 613, 314), {}), key, [] (G& g, R r) { const auto q = r.reduced (36, 20).withTrimmedBottom (12); for (int o = -1; o < 2; ++o) { const float y = q.getCentreY() - (float) o * q.getHeight() * 0.36f; g.setColour (col (Scr().line, 0.8f)); g.fillRect (R (q.getX(), y, q.getWidth(), 0.8f)); text (g, o == 0 ? "0" : o > 0 ? "+12" : "-12", R (r.getX() + 6, y - 7, 26, 14), plex (10), col (Scr().muted), Just::centredRight); } text (g, "now", r.reduced (10, 5), plex (10), col (Scr().muted), Just::bottomRight); text (g, "-4 s", r.reduced (34, 5), plex (10), col (Scr().muted), Just::bottomLeft); }, [snd, &A, &B, f] (Light& L, R r)
                {
                    if (! snd()) return; const auto q = r.reduced (36, 20).withTrimmedBottom (12); past (L, B.data(), q, cool(), 0.16f, 0.045f, 1.1f); const auto& t = lightOf (f);
                    for (int i = 0; i < 64; ++i) { const float en = juce::jlimit (0.0f, 1.0f, A[(size_t) (4 * i + 2)]); if (en < 0.003f) continue; const float x = q.getRight() - q.getWidth() * juce::jlimit (0.0f, 1.0f, A[(size_t) (4 * i)]), st = 12 * std::log2 (juce::jmax (0.05f, std::abs (A[(size_t) (4 * i + 3)]))); const P2 c (x, q.getCentreY() - st / 12 * q.getHeight() * 0.36f + A[(size_t) (4 * i + 1)] * 16); L.point (c, 4 + 8 * en, t.main, 0.15f + 0.45f * en); L.point (c, 1.6f + 1.6f * en, t.hot, 0.3f + 1.2f * en); }
                }, [] (G& g, R r) { corner (g, r, "each light is one grain, over the recording's level"); }, 0.7f, 0.6f);
                row ({ { fxP (f, 0), "Size" }, { fxP (f, 1), "Density" }, { fxP (f, 2), "Scatter" }, { fxP (f, 3), "Octaves" }, { fxP (f, 4), "Reverse" }, { fxM (f, 0), "Pitch" }, { fxM (f, 1), "Feedback" }, { fxP (f, 5), "Mix" } }, 423, 28); break; }
            case xAfter: { auto& b = p.button (R (138, 35, 70, 21), "Hold", [&h] { h.change (fxS (xAfter, vA), h.on (fxS (xAfter, vA)) ? 0.0f : 1.0f); }); b.on = [&h] { return h.on (fxS (xAfter, vA)); }; 
                lightBox (p.display (R (8, 62, 613, 314), {}), key, [] (G& g, R r) { axisHz (g, r, 20, 20000); }, [snd, &A, &B, f] (Light& L, R r)
                {
                    if (! snd()) return; const auto q = r.withTrimmedTop (22).withTrimmedBottom (16); past (L, B.data(), q, cool(), 0.20f, 0.05f, 1.1f); const float w = q.getWidth() / 256; const auto& t = lightOf (f);
                    for (int i = 0; i < 256; ++i) if (const float a = juce::jlimit (0.0f, 1.0f, A[(size_t) i]); a > 0.01f) { const float x = q.getX() + w * ((float) i + 0.5f), y = q.getBottom() - a * q.getHeight(); L.streak (x, y, q.getBottom(), t.main, 0.12f + 0.40f * a, 0.02f, 1.7f); L.point ({ x, y }, 1.9f, t.hot, 0.35f + 0.7f * a); }
                }, [] (G& g, R r) { corner (g, r, "the held tones, over the incoming spectrum in blue"); }, 0.6f, 0.6f);
                row ({ { fxP (f, 0), "Fade" }, { fxP (f, 1), "Smear" }, { fxP (f, 2), "Focus" }, { fxP (f, 3), "Bend" }, { fxP (f, 4), "Tilt" }, { fxM (f, 0), "Noise" }, { fxP (f, 5), "Mix" } }, 423, 28); break; }
            default:
                menu ({ "Hall", "Room", "Plate", "Cave", "Spring" }); struct Rv { float top = 1, hot = 0; }; auto V = std::make_shared<Rv>();
                lightBox (p.display (left, {}), key, [] (G& g, R r) { axisHz (g, r, 40, 16000); }, [&h, snd, &B, V, f] (Light& L, R r)
                {
                    float y[120], top = 0.5f; for (int i = 0; i < 120; ++i) { y[i] = Effects::reverbDecay (40 * std::pow (400.0f, (float) i / 119), h.get (fxP (xReverb, 1)), h.get (fxP (xReverb, 3)), h.get (fxP (xReverb, 4)), h.get (fxP (xReverb, 0))); top = juce::jmax (top, y[i]); } V->top = top;
                    const auto q = r.withTrimmedTop (30).withTrimmedBottom (16); P2 p[120]; trace (p, y, 120, q, 0, top * 1.08f); glow (L, p, 120, lightOf (f), q.getBottom(), 0.40f, 0.06f, 1.8f); if (snd()) for (int i = 0; i < 120; ++i) { const int b = juce::jlimit (0, 255, (int) (256 * hzX (40 * std::pow (400.0f, (float) i / 119), 20, 20000))); L.streak (p[i].x, p[i].y, q.getBottom(), lightOf (f).main, 0.15f * juce::jlimit (0.0f, 1.0f, B[(size_t) b]), 0, q.getWidth() / 119); }      // the pitches the tail holds now
                }, [V] (G& g, R r) { text (g, Str (V->top, 1) + " s", r.reduced (8, 22), plex (10), col (Scr().muted), Just::topLeft); corner (g, r, "decay by pitch"); }, 0.6f, 0.5f);
                lightBox (p.display (right, {}), key, [] (G& g, R r) { const auto q = r.withTrimmedTop (22); g.setColour (col (Scr().line2)); g.fillRect (R (q.getX(), q.getCentreY(), q.getWidth(), 0.8f)); }, [snd, &A, &B, f] (Light& L, R r) { if (! snd()) return; const auto q = r.withTrimmedTop (22); past (L, A.data(), q.withTrimmedBottom (q.getHeight() * 0.5f), lightOf (f), 0.42f, 0.08f, 1.6f); past (L, B.data(), q.withTrimmedTop (q.getHeight() * 0.5f), cool(), 0.28f, 0.07f, 1.2f); }, [] (G& g, R r) { const auto q = r.withTrimmedTop (22); corner (g, r, "the tail's level, four seconds"); text (g, "the tail's spectrum", R (q.getX(), q.getCentreY() + 4, q.getWidth() - 8, 14), plex (11), col (Scr().muted), Just::centredRight); });
                row ({ { fxP (f, 0), "Size" }, { fxP (f, 1), "Decay" }, { fxP (f, 2), "Pre-delay" }, { fxP (f, 5), "Early" }, { fxP (f, 6), "Motion" }, { fxP (f, 7), "Mix" } }, 387, 25); p.quiet (R (8, 454, 613, 34), { { fxP (f, 3), "Low decay" }, { fxP (f, 4), "High decay" }, { fxM (f, 1), "Shimmer" }, { fxM (f, 2), "Ducking" } }, k); break;
        }
        {   // the effect as a toy to drag, where its graphs stand
            if (! (f == xComp && h.geti (fxS (xComp, vB)) != 0)) { auto& t = p.button (R (246, 35, 46, 21), "Toy", [&h] { h.p.desk.fxToy ^= 1; h.remake(); }); t.on = [&h] { return h.p.desk.fxToy != 0; }; t.tip = "Off: the effect's graphs."; }
            if (h.p.desk.fxToy && ! (f == xComp && h.geti (fxS (xComp, vB)) != 0)) { R all; for (auto& c : p.kids) if (dynamic_cast<Display*> (c.get()) != nullptr) { const auto q = c->getBounds().toFloat(); all = all.isEmpty() ? q : all.getUnion (q); c->setVisible (false); } if (! all.isEmpty()) p.add<BigToy> (all, -1, f); }
        }
        if (f != xEq) for (int side = 0; side < 2; ++side)      // over the toy or the graphs, so added after them
        {
            auto& t = p.add<SplitTag> (R (side != 0 ? 478.0f : f == xDelay ? 284.0f : 40.0f, 86, 118, 19), fxS (f, side == 0 ? vLow : vHigh), Str (side == 0 ? "Clean below" : "Clean above"), k);
            t.tip = side == 0 ? "Drag up: what lies under this goes past the effect clean, so that the sub stays whole. Double-click: off." : "Drag down: what lies over this goes past the effect clean. Double-click: off.";
        }
        if (f != xEq && f != xReverb && f != xDelay) for (auto& c : p.kids) if (auto* d = dynamic_cast<Display*> (c.get()); d != nullptr && d->getWidth() > 300) { auto was = d->draw; d->draw = [was, off] (G& g, R r) { was (g, r); off (g, r); }; break; }
    }
    // ---- the pop-up, laid out as the family's pop-ups are: one large display, two tabs, one row of pads, one row of dials
    static int cryptFx = xReverb; static bool cryptRouting = false;

    void popTabs (Panel& p, float y, const juce::StringArray& names, int& cur)
    {
        const auto f = fell (15).withExtraKerningFactor (0.08f); std::vector<float> w; float all = 0; for (const auto& n : names) { w.push_back (wide (n, f) + 20); all += w.back(); }
        float x = ((float) p.getWidth() - all) * 0.5f; for (int i = 0; i < names.size(); ++i) { int* at = &cur; Host& h = p.h; p.add<PopTab> (R (x, y, w[(size_t) i], 27), names[i], [at, i] { return *at == i; }, [at, i, &h] { *at = i; h.remake(); }); x += w[(size_t) i]; }
    }
    void popStrip (Panel& p, float y)
    {
        // what moves something stands first and full; the rest follow as outlines, in cells of the same width so that every name is whole
        std::vector<int> all, free_; for (const int s : stripSources()) (p.h.rowsFrom (s) > 0 ? all : free_).push_back (s); all.insert (all.end(), free_.begin(), free_.end());
        const size_t per = (all.size() + 2) / 3; const float one = 550.0f / (float) per;
        for (size_t i = 0; i < all.size(); ++i) { auto c = sourceCell (p.h, all[i], true); c->setBounds (R (5 + one * (float) (i % per), y + 20.0f * (float) (i / per), one - 2, 18).toNearestInt()); p.addAndMakeVisible (*c); p.kids.push_back (std::move (c)); }
    }
    Panel& popPart (Panel& p, R r, std::function<void (Panel&)> make, float scale)
    {
        auto& q = p.add<Panel> (R (0, 0, r.getWidth(), r.getHeight()), std::vector<Panel::Tab> { { "", col (T().accent) } }, [make] (Panel& z, int) { make (z); });
        q.bare = true; q.setInterceptsMouseClicks (false, true); q.setTransform (juce::AffineTransform::scale (scale).translated (r.getX(), r.getY())); q.make(); return q;
    }
    void cryptShow (int fx) { cryptFx = fx; cryptRouting = false; }

    struct FxPads : Ctl      // the effects in their order, two rows: click to open one, its lamp switches it, S hears it alone, drag to reorder
    {
        FxPads (Host& x) : Ctl (x) { tip = "Click a pad to open the effect, its lamp switches it on, drag it to change the order."; setTitle ("Effects"); } int grab = -1; bool moved = false; P2 at; double sig = -1;
        static constexpr float kStepX = 110, kStepY = 42, kPadW = 106, kPadH = 38;
        R pad (int i) const { return R (kStepX * (float) (i % 5) + 1, kStepY * (float) (i / 5) + 1, kPadW, kPadH); }
        void tick() override { double q = h.st().fxSolo + cryptFx * 31; for (int i = 0; i < kFx; ++i) { const int f = h.st().fxOrder[(size_t) i]; q += (i + 1.3) * f + (h.on (fxOn (f)) ? 977.0 * (i + 1) : 0) + 57.0 * (i + 1) * h.geti (fxS (f, vLane)); } if (q != sig) repaint(); sig = q; }
        void paint (G& g) override
        {
            for (int i = 0; i < kFx; ++i)
            {
                const int f = h.st().fxOrder[(size_t) i]; R q = pad (i); if (grab == i && moved) q = q.withCentre (at); const bool on = h.on (fxOn (f)), sel = f == cryptFx, solo = h.st().fxSolo == f; const Col k = tinted (kFxTint[f]);
                const Col face_ = on ? col (&T() == &kLight ? 0x2a2f36u : 0xe8dfcdu) : col (T().panel), ink = on ? col (&T() == &kLight ? 0xe9eaedu : 0x1a0e08u) : col (T().text);
                g.setColour (face_); g.fillRect (q); g.setColour (col (T().line2)); g.drawRect (q, 1.0f);
                if (sel) { g.setColour (col (T().accent)); g.drawRect (q.expanded (1), 2.0f); }
                const P2 l (q.getX() + 11, q.getCentreY()); if (on) { halo (g, l, 9, k, 0.8f); diamond (g, l, 5.5f, k, k); } else diamond (g, l, 5.0f, col (T().bg), col (T().muted));
                const int lane = h.geti (fxS (f, vLane)); Str name (kFxName[f]); const R w (q.getX() + 20, q.getY() + 1, q.getWidth() - 34, lane > 0 ? 23.0f : q.getHeight() - 2); auto fn = fell (15); float px = 15; while (px > 11.5f && wide (name, fn) > w.getWidth()) fn = fell (px -= 0.5f); text (g, name, w, fn, ink, Just::centred);
                if (lane > 0) text (g, lane == 1 ? "send A" : "send B", R (w.getX(), q.getBottom() - 15, w.getWidth(), 13), fell (11.5f), ink.withAlpha (0.75f), Just::centred);
                text (g, "S", R (q.getRight() - 15, q.getCentreY() - 8, 13, 16), fell (13), solo ? col (T().accent) : ink.withAlpha (0.6f), Just::centred);
            }
        }
        int hit (P2 p) const { for (int i = 0; i < kFx; ++i) if (pad (i).contains (p)) return i; return -1; }
        void mouseDown (const juce::MouseEvent& e) override { grab = hit (e.position); moved = false; at = e.position; }
        void mouseDrag (const juce::MouseEvent& e) override { if (e.getDistanceFromDragStart() > 6) moved = true; at = e.position; repaint(); }
        void mouseUp (const juce::MouseEvent& e) override
        {
            const int i = grab; grab = -1; if (i < 0) return; const int f = h.st().fxOrder[(size_t) i]; const auto q = pad (i);
            if (! moved) { if (e.position.x < q.getX() + 22) h.change (fxOn (f), h.on (fxOn (f)) ? 0.0f : 1.0f); else if (e.position.x > q.getRight() - 18) h.edit ([f] (State& s) { s.fxSolo = (std::int8_t) (s.fxSolo == f ? -1 : f); }); else { cryptFx = f; } h.remake(); return; }
            const int to = juce::jlimit (0, 4, (int) (e.position.x / kStepX)) + 5 * juce::jlimit (0, 1, (int) (e.position.y / kStepY));
            h.edit ([&] (State& s) { std::vector<std::uint8_t> o (s.fxOrder.begin(), s.fxOrder.end()); o.erase (o.begin() + i); o.insert (o.begin() + juce::jlimit (0, (int) o.size(), to), (std::uint8_t) f); for (size_t k = 0; k < kFx; ++k) s.fxOrder[k] = o[k]; }); h.remake();
        }
    };

    // ---- the later controls (CabalParams.h, kFxMore), in the pop-up's own places: a single switch goes under the others in the left column; the sets of
    // them are on a sheet, "More", that takes the picture's place. from: the first of the effect's own widgets; row: the next free row on the left
    static void laterControls (Panel& p, int f, size_t from, int row, float tall)
    {
        Host& h = p.h; const Col k = tinted (kFxTint[f]), m = col (T().muted); const R next (6, 36 + 25.0f * (float) row, 142, 22);
        if (f == xChorus) { auto& q = p.menu (next, fxM (f, 0), list (names::chSync)); q.prefix = "Sync: "; q.tip = "Free: the Rate dial. Otherwise one sweep in this much of the song."; }
        if (f == xGrain) { auto& q = p.menu (next, fxM (f, 2), list (names::grSync)); q.prefix = "Sync: "; q.tip = "Free: the Density dial. Otherwise a grain on every one of these beats."; }
        if (f == xComp) { auto& b = p.toggle (next, "Auto makeup", fxM (f, 0)); b.tip = "Gives back half of what a full-scale sound would lose."; }
        if (f == xReverb) { auto& b = p.toggle (next, "Freeze", fxM (f, 0)); b.tip = "Holds the tail as it is."; }
        if (f != xDrive && f != xTransient && f != xEq && f != xDelay) return;
        const bool open = h.p.desk.fxMore != 0;
        if (open) for (size_t i = from; i < p.kids.size(); ++i) { auto* c = p.kids[i].get(); if (c->getX() >= 150 && c->getY() < 8 + (int) tall) c->setVisible (false); }      // what stood where the sheet goes
        auto& more = p.button (f == xEq ? R (86, 10, 62, 20) : next, "More",      // the EQ's left column is full: beside its name
             [&h] { h.p.desk.fxMore ^= 1; h.remake(); }); more.on = [&h] { return h.p.desk.fxMore != 0; };
        more.tip = f == xDrive ? "Drive of their own for lows, mids and highs." : f == xTransient ? "Attack and sustain of each band by itself." : f == xEq ? "Bands that move with the level." : "Reverse and tone for each line.";
        if (! open) return;
        auto title = [&] (float y, const char* t) { p.note (R (156, y, 398, 15), t, m, 11.0f, Just::centred); };
        if (f == xDrive)
        {
            static const char* const n[5] = { "Lows", "Mids", "Highs", "Low split", "High split" }; title (20, "Extra drive for one part of the sound");
            for (int i = 0; i < 5; ++i) p.dial (fxM (f, i), 156 + 79.6f * ((float) i + 0.5f), 96, 22, n[i], k);
        }
        else if (f == xTransient)
        {
            static const char* const n[8] = { "Low atk", "Lo-mid atk", "Hi-mid atk", "High atk", "Low sus", "Lo-mid sus", "Hi-mid sus", "High sus" };
            for (int i = 0; i < 8; ++i) p.dial (fxM (f, i), 156 + 99.5f * ((float) (i % 4) + 0.5f), i < 4 ? 48.0f : 132.0f, 18, n[i], k);
        }
        else if (f == xEq)
        {
            static const char* const n[16] = { "Range 1", "Range 2", "Range 3", "Range 4", "Range 5", "Range 6", "Range 7", "Range 8", "At 1", "At 2", "At 3", "At 4", "At 5", "At 6", "At 7", "At 8" };
            for (int b = 0; b < 8; ++b) for (int j = 0; j < 2; ++j) p.add<Num> (R (158 + 99.5f * (float) (b % 4), 12 + 30.0f * (float) (2 * (b / 4) + j) + (b >= 4 ? 8.0f : 0.0f), 95, 22), fxM (f, b + 8 * j), n[b + 8 * j], k);
        }
        else
        {
            static const char* const rv[4] = { "Reverse 1", "Reverse 2", "Reverse 3", "Reverse 4" }; static const char* const tn[4] = { "Tone 1", "Tone 2", "Tone 3", "Tone 4" };
            title (14, "Each line's own. Stones have no Reverse.");
            for (int i = 0; i < 4; ++i) { const float x = 156 + 99.5f * ((float) i + 0.5f); p.toggle (R (x - 42, 40, 84, 22), rv[i], fxM (f, i)); p.dial (fxM (f, 4 + i), x, 108, 22, tn[i], k); }
        }
    }

    static void cryptView (Panel& p)
    {
        Host& h = p.h; const int f = cryptFx; const float tall = f == xEq ? 132.0f : 176.0f;
        p.add<PopFrame> (R (2, 2, 556, 186), 151.0f);
        const size_t from = p.kids.size(); effect (p, f);
        // what the effect built, re-seated: names and switches in the left column, its picture beside them, its dials in one row, the rest under them
        std::vector<Knob*> dials; int row = 0;
        for (size_t i = from; i < p.kids.size(); ++i)
        {
            Ctl* c = p.kids[i].get(); const auto b = c->getBounds().toFloat();
            const auto onDisplay = [&] (float h_) { return R (156 + (b.getX() - 8) * 398 / 613, 8 + (b.getY() - 62) * tall / 282, b.getWidth() * 398 / 613, h_).toNearestInt(); };
            if (dynamic_cast<Display*> (c) != nullptr || dynamic_cast<BigToy*> (c) != nullptr) { c->setBounds (onDisplay (b.getHeight() * tall / 282).getIntersection (juce::Rectangle<int> (0, 8, kPopW, (int) tall))); continue; }
            if (auto* t = dynamic_cast<SplitTag*> (c)) { c->setBounds (R (t->label == "Clean below" ? (f == xDelay ? 286.0f : 162.0f) : 454.0f, 14, 96, 20).toNearestInt()); continue; }
            if (dynamic_cast<Lamp*> (c) != nullptr) { c->setBounds (R (8, 11, 18, 18).toNearestInt()); continue; }
            if (b.getY() < 60) { if (auto* n = dynamic_cast<Note*> (c)) { n->f = fell (19); c->setBounds (R (28, 8, 122, 24).toNearestInt()); } else c->setBounds (R (6, 36 + 25.0f * (float) row++, 142, 22).toNearestInt()); continue; }
            if (auto* k = dynamic_cast<Knob*> (c); k != nullptr && ! k->side && b.getY() > 340 && b.getY() < 440) { dials.push_back (k); continue; }
            if (b.getY() < 340) { auto q = onDisplay (b.getHeight()); if (auto* n = dynamic_cast<Num*> (c); n != nullptr && n->label == "Time") n->label = {}; c->setBounds (q); continue; }
            if (f == xEq && b.getY() < 440 && b.getX() > 450) { const int n = b.getY() < 370 ? 0 : b.getY() < 400 ? 1 : 2; c->setBounds (R (n == 0 ? 6.0f : n == 1 ? 192.0f : 372.0f, 404, n == 0 ? 180.0f : n == 1 ? 174.0f : 182.0f, 22).toNearestInt()); continue; }
            if (f == xEq && b.getWidth() < 90 && b.getY() > 440) { c->setBounds (R (6 + (b.getX() - 8) / 76.8f * 68.6f, 160, 67, 28).toNearestInt()); continue; }
            c->setBounds (R (6 + (b.getX() - 8) * 548 / 613, b.getY() - 55, juce::jmin (b.getWidth(), 176.0f), b.getHeight()).toNearestInt());
        }
        if (cryptRouting) for (size_t i = from; i < p.kids.size(); ++i) { auto* c = p.kids[i].get(); if (c->getY() > 300) c->setVisible (false); }
        else { const float step = juce::jmin (90.0f, 548.0f / (float) juce::jmax (1, (int) dials.size())); for (size_t i = 0; i < dials.size(); ++i) { auto* k = dials[i]; k->rad = 22; k->setBounds (R (280 + step * ((float) i - 0.5f * (float) (dials.size() - 1)) - 38, 316, 76, 90).toNearestInt()); } }
        laterControls (p, f, from, row, tall);
#if CABAL_BENCH
        // one effect at a time: no routing and no chain, so what stood under them moves up into their place
        for (auto& c : p.kids) if (c->getY() >= 300) c->setTopLeftPosition (c->getX(), c->getY() - 112);
        return;
#endif
        p.add<PopTab> (R (158, 191, 112, 27), "EFFECT", [] { return ! cryptRouting; }, [&h] { cryptRouting = false; h.remake(); }); p.add<PopTab> (R (290, 191, 112, 27), "ROUTING", [] { return cryptRouting; }, [&h] { cryptRouting = true; h.remake(); });
        p.add<FxPads> (R (5, 222, 550, 86));
        if (cryptRouting)
        {
            static const struct { int c; const char* n; } d[6] = { { pSendA, "Send A" }, { pReturnA, "Return A" }, { pSendB, "Send B" }, { pReturnB, "Return B" }, { pFxMix, "Mix" }, { pFxOut, "Output" } };
            for (int i = 0; i < 6; ++i) p.dial (d[i].c, 280 + 90 * ((float) i - 2.5f), 346, 22, d[i].n, col (T().accent));
            auto& by = p.button (R (230, 408, 100, 24), "Bypass all", [&h] { h.edit ([] (State& s) { s.fxBypass = ! s.fxBypass; }); }); by.on = [&h] { return h.st().fxBypass; }; by.fill = col (T().mute);
        }
        popStrip (p, 439);
    }

#if CABAL_BENCH
    std::unique_ptr<Panel> makeEffectPanel (Host& h)
    {
        return std::make_unique<Panel> (h, std::vector<Panel::Tab> { { "", col (T().accent) } }, [] (Panel& q, int) { cryptView (q); });
    }
#endif

    std::unique_ptr<Page> makeCrypt (Host& h)
    {
        auto u = std::make_unique<Page> (h); auto* p = u.get();
        p->panel (R (0, 50, kPopW, popH (2)), { { "", col (T().accent) } }, [] (Panel& q, int) { cryptView (q); });
        return u;
    }
}
