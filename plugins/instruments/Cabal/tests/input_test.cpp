// Cabal FX: the track's input as a ninth layer. Parts, to run side by side: 1 the way through, latency, Mix, block sizes; 2 ties to the input; 3 ties from the input; 4 trigger; 5 surround, presets, allocations, CPU.
// g++ -std=c++17 -O2 -I ../../../Common/Source/SummonerKit -I Source -I ../../../retired/Ashes/Source -I ../../../retired/Gurdy/Source -I ../Forged/Source tests/input_test.cpp   then   ./a.out 1 .. 5 (none = all)
#define CABAL_FX 1
#define RIG_WATCH_NEW 1
#include "rig.h"
#include "CabalStateText.h"
#include <functional>
using namespace rig;
namespace
{
    using In = std::function<void (int, double*)>;
    struct Fx : Rig
    {
        std::array<std::vector<float>, 8> in, out; int n = 0, channels = 2; sk::OutMode mode = sk::OutMode::stereo; In src;
        Fx() { d->factory = &sines; st.set (layerS (0, sEngine), (float) eEmpty); src = [] (int i, double* x) { x[0] = 0.25 * std::sin (6.283185307 * 330 * i / 48000); x[1] = 0.2 * std::sin (6.283185307 * 441 * i / 48000 + 1); }; }
        void begin (double sr = 48000) { d->setOutput (mode, 0.3); prepare (sr); d->setOutput (mode, 0.3); d->service(); }
        void go (int m, int block = 480)
        {
            for (int i = 0; i < m; i += block)
            {
                d->setParams (h.data()); d->setOutput (mode, 0.3); d->setTransport (120, n * 2.0 / 48000, true);
                for (int j = 0; j < std::min (block, m - i); ++j)
                {
                    double x[8] {}, o[8]; src (n, x); for (auto& v : x) v = (float) v; d->processMulti (x, channels, o); ++n;
                    for (int c = 0; c < 8; ++c) { finite = finite && std::isfinite (o[c]); if (keep) { in[(size_t) c].push_back ((float) x[c]); out[(size_t) c].push_back ((float) o[c]); } }
                }
            }
        }
        // the largest difference from the input, late by `late`
        double off (int late, int c = 0, size_t from = 0) const { double w = 0; for (size_t i = std::max (from, (size_t) late); i < out[(size_t) c].size(); ++i) w = std::max (w, (double) std::fabs (out[(size_t) c][i] - in[(size_t) c][i - (size_t) late])); return w; }
        double level (size_t a, size_t b, int c = 0) const { return db (rms (out[(size_t) c], a, b)); }
    };
    void noise (Fx& f, double g = 0.3) { auto r = std::make_shared<fgd::Rng> (9); f.src = [r, g] (int, double* x) { x[0] = g * r->sym(); x[1] = g * r->sym(); }; }

    void through()
    {
        std::printf ("the way through\n");
        for (double sr : { 44100.0, 48000.0, 96000.0, 176400.0, 192000.0 })
        {
            Fx f; noise (f); f.begin (sr); f.go (48000); const int late = f.d->getLatencySamples(); int found = -1; for (int l = 0; l < 4000 && found < 0; ++l) if (f.off (l, 0, 1000) == 0) found = l;
            std::printf ("  %.0f Hz: reports %d samples, measured %d; off by %g and %g\n", sr, late, found, f.off (late), f.off (late, 1)); CHECK (found == late && f.off (late) == 0 && f.off (late, 1) == 0, "latency or the way through");
        }
        {   // every kind of tie at 0 %, the engine playing nothing
            Fx f; noise (f); for (int k = 0; k < kTieKinds; ++k) { f.tie (k, k & 3, kInput, k, 0); f.tie (k + 6, kInput, k & 3, k, 0); } f.begin(); f.go (24000); CHECK (f.off (f.d->getLatencySamples()) == 0, "ties at 0 %% touch the input: %g", f.off (f.d->getLatencySamples()));
        }
        {   // Mix at 0 with a note playing gives the input back
            Fx f; noise (f); f.engine (0, eIron); f.h[pInMix] = 0; f.begin(); f.on (60); f.go (24000); CHECK (f.off (f.d->getLatencySamples()) == 0, "Mix 0: %g", f.off (f.d->getLatencySamples()));
            Fx g; g.src = [] (int i, double* x) { x[0] = x[1] = 0.3 * std::sin (6.283185307 * 1000 * i / 48000); }; g.h[pInMix] = 50; g.begin(); g.go (24000); CHECK (g.off (g.d->getLatencySamples()) < 1e-6, "Mix 50 combs: %g", g.off (g.d->getLatencySamples()));
        }
        {   // a gesture ends the sound exactly; the input goes on
            Fx f; f.engine (0, eIron); f.st.gesture.on = true; f.st.gesture.seconds = 0.3f; f.h[layerP (0, lR)] = 5; f.begin(); f.on (60); f.go (48000); const int late = f.d->getLatencySamples();
            CHECK (f.off (late, 0, 26000) == 0 && f.off (late, 0, 2000) > 0.05, "the end of a gesture reaches the input: %g", f.off (late, 0, 26000));
        }
        {
            std::vector<float> first; for (int b : { 1, 7, 32, 64, 333, 1024 })
            {
                Fx f; f.d->factory = &makeSpirit; f.engine (0, eIron); f.engine (1, eChoir); f.tie (0, kInput, 0, tExcite, 80); f.tie (1, 1, kInput, tRing, 50); f.tie (2, kInput, 1, tDuck, 60); f.tie (3, 0, kInput, tFM, 40); f.h[pInFilter] = 40; f.h[filterP (0, fCutoff)] = 900; f.h[pInTrig] = 1; f.h[pInThresh] = -30;
                f.src = [] (int i, double* x) { const double e = std::exp (-(i % 9000) / 2500.0); x[0] = x[1] = 0.6 * e * std::sin (6.283185307 * 180 * i / 48000); }; f.begin(); f.go (30000, b);
                if (first.empty()) first = f.out[0]; else CHECK (first == f.out[0], "block size %d differs", b);
            } std::printf ("  blocks of 1, 7, 32, 64, 333, 1024: the same\n");
        }
        { Fx f; f.begin(); f.go (9600); f.h[pInLevel] = -20; f.h[pInPan] = 60; f.h[pInFilter] = 100; f.h[filterP (0, fCutoff)] = 300; f.go (24000); f.h[pInMute] = 1; f.go (9600); f.h[pInMute] = 0; f.go (9600); const double c = std::max (click (f.out[0], 5000, 52000), click (f.out[1], 5000, 52000)); std::printf ("  level, pan, filters, mute moved: %.1f dB above 8 kHz; muted %.0f dB\n", db (c), f.level (40000, 43000)); CHECK (c < 0.002 && f.level (40000, 43000) < -80, "controls"); }
    }
    // the input on the flight: only when asked, latency unchanged, travels, and is never cut by a gesture's final fade
    void onFlight()
    {
        std::printf ("the input on the flight\n");
        auto line = [] (Flight& f) { f.on = true; f.seconds = 2; f.n = 2; f.p[0] = { -20, 2, 0 }; f.p[1] = { 20, 2, 1 }; };
        auto run = [&] (int kind, float amount, sk::OutMode m = sk::OutMode::stereo)
        {
            auto f = std::make_unique<Fx>(); f->mode = m; f->src = [] (int i, double* x) { x[0] = x[1] = 0.3 * std::sin (6.283185307 * 440 * i / 48000); };
            f->engine (0, eIron); f->h[layerP (0, lLevel)] = -60; f->st.gesture.on = true; f->st.gesture.seconds = 0.5f; f->h[layerP (0, lR)] = 5;
            if (kind > 0) { line (f->st.flight); f->st.flight.input = kind == 2; } (void) amount; f->begin(); f->d->play (true); f->go (120000); return f;
        };
        auto plain = run (0, 0), off = run (1, 0), on = run (2, 0); const int late = plain->d->getLatencySamples();
        CHECK (on->d->getLatencySamples() == late && off->off (late, 0, 0) == 0, "the input moves without being asked: %g", off->off (late, 0, 0));
        const double l0 = on->level (4000, 20000, 0), r0 = on->level (4000, 20000, 1), l1 = on->level (80000, 96000, 0), r1 = on->level (80000, 96000, 1);
        CHECK (l0 > r0 + 3 && r1 > l1 + 3, "does not travel: %g %g then %g %g", l0, r0, l1, r1);
        CHECK (on->level (40000, 120000, 1) > -50, "the end of a gesture takes the flying input: %g", on->level (40000, 120000, 1));
        for (auto m : { sk::OutMode::surround51, sk::OutMode::surround71 }) { auto s = run (2, 0, m); CHECK (s->level (40000, 60000, 2) > -60, "nothing in the centre as it passes"); }
        State a; a.flight.input = true; a.flight.on = true; State b; CHECK (text::read (text::write (a), b) && b.flight.input, "the input flag is not saved");
    }

    void toInput()
    {
        std::printf ("ties to the input: the source's drive changes it, no click when switched, exact again afterwards\n");
        for (int kind = 0; kind < kTieKinds; ++kind) for (float am : { 90.0f, -90.0f })
        {
            Fx f; f.engine (0, eIron); f.h[layerP (0, lMute)] = 1; f.tie (0, 0, kInput, kind, am); if (kind == tStrike || kind == tExcite) f.st.set (tieS (0, zOwn), 30); f.h[tieP (0, yOn)] = 0; f.begin();
            f.on (55); f.go (24000); f.h[tieP (0, yOn)] = 1; f.go (24000); f.on (62); f.go (12000); const int late = f.d->getLatencySamples(); const double off0 = f.off (late, 0, 5000); f.h[tieP (0, yOn)] = 0; f.go (24000);
            std::vector<float> tail (f.out[0].begin() + 72000, f.out[0].end()); double after = 0; for (size_t i = 0; i < tail.size(); ++i) after = std::max (after, (double) std::fabs (tail[i] - f.in[0][72000 + i - (size_t) late]));
            const double c = std::max (click (f.out[0], 23000, 27000), click (f.out[0], 59000, 63000)), sure = click (f.out[0], 34000, 46000); std::printf ("  %-6s %+3.0f: moved %.3f, switching %.1f dB above 8 kHz (steady %.1f), level %.1f to %.1f dB, afterwards %g\n", kKind[kind], am, off0, db (c), db (sure), f.level (10000, 22000), f.level (32000, 46000), after);
            CHECK (f.finite && f.d->badBlocks() == 0, "%s not finite", kKind[kind]); CHECK (off0 > 0.01, "%s does nothing", kKind[kind]); CHECK (after == 0, "%s stays", kKind[kind]); CHECK (c < std::max (0.004, 1.5 * sure), "%s clicks: %.4f", kKind[kind], c);
        }
        {   // struck: with Own at 0 the input is heard at the hits only
            Fx f; f.engine (0, eIron); f.h[layerP (0, lMute)] = 1; f.tie (0, 0, kInput, tStrike, 100); f.st.set (tieS (0, zOwn), 0); f.begin(); f.go (24000); f.on (55); f.go (24000); std::printf ("  struck, Own 0: %.1f dB before the note, %.1f dB in its first 50 ms, %.1f dB later\n", f.level (12000, 24000), f.level (24000, 26400), f.level (44000, 48000));
            CHECK (f.level (12000, 24000) < -80 && f.level (24000, 26400) > -30 && f.level (44000, 48000) < -40, "strike as a gate");
        }
        { Fx f; f.engine (0, eIron); f.tie (0, 0, kInput, tRing, 80); f.begin(); f.on (50); f.go (12000); f.st.tie[0].kind = tDuck; f.push(); f.go (12000); f.st.tie[0] = Tie {}; f.push(); f.go (12000); f.off (50); f.go (12000); const double c = click (f.out[0], 6000, 47000); std::printf ("  a tie changed and cut while it plays: %.1f dB above 8 kHz\n", db (c)); CHECK (c < 0.004 && f.finite, "changing a tie clicks"); }
    }
    void fromInput()
    {
        std::printf ("ties from the input\n");
        for (int kind = 0; kind < kTieKinds; ++kind) for (float am : { 90.0f, -90.0f })
        {
            auto run = [&] (bool tied) { auto f = std::make_unique<Fx>(); if (kind == tStrike) f->d->factory = &makeSpirit; f->h[pInMute] = 1; f->engine (0, eIron); f->st.set (filterS (0, gOn), 0); if (tied) f->tie (0, kInput, 0, kind, am); if (kind == tStrike || kind == tExcite) f->st.set (tieS (0, zOwn), 40); f->h[tieP (0, yOn)] = 0;
                f->src = [] (int i, double* x) { x[0] = x[1] = 0.3 * std::sin (6.283185307 * 220 * i / 48000) * (0.55 + 0.45 * std::sin (6.283185307 * 3 * i / 48000)); }; f->begin(); f->on (55); f->go (24000); f->h[tieP (0, yOn)] = tied; f->go (30000); f->h[tieP (0, yOn)] = 0; f->go (12000); return f; };
            const auto a = run (false), b = run (true); double w = 0; for (size_t i = 30000; i < 54000; ++i) w = std::max (w, (double) std::fabs (a->out[0][i] - b->out[0][i])); const double c = std::max (click (b->out[0], 23000, 27000), click (b->out[0], 53000, 57000)), sure = click (b->out[0], 34000, 50000);
            std::printf ("  %-6s %+3.0f: moved %.3f, switching %.1f dB above 8 kHz (steady %.1f)\n", kKind[kind], am, w, db (c), db (sure)); CHECK (b->finite && b->d->badBlocks() == 0, "not finite"); CHECK (w > 0.01, "%s does nothing", kKind[kind]); if (kind != tStrike) CHECK (c < std::max (0.004, 1.5 * sure), "%s clicks", kKind[kind]);
        }
        {   // the real engines, the input driving all eight and all eight driving it
            Fx f; f.d->factory = &makeSpirit; for (int l = 0; l < 8; ++l) { f.engine (l, l + 1); f.h[layerP (l, lLevel)] = -10; f.tie (l, kInput, l, l % 6, 80); f.tie (l + 8, l, kInput, (l + 3) % 6, l & 1 ? -70.0f : 70.0f); } noise (f); f.begin(); for (int n : { 40, 52, 59, 67 }) f.on (n); f.go (48000);
            std::printf ("  sixteen ties, eight engines, four notes: %.1f dB, %u blocks thrown away\n", f.level (12000, 48000), f.d->badBlocks()); CHECK (f.finite && f.d->badBlocks() == 0, "not finite");
        }
    }
    void trigger()
    {
        std::printf ("the trigger\n");
        auto hits = [] (double hz, std::initializer_list<int> at) { std::vector<int> a (at); return [a, hz] (int i, double* x) { x[0] = x[1] = 0; for (int t : a) if (i >= t) { const double e = std::exp (-(i - t) / 4000.0); x[0] = x[1] = 0.7 * e * std::sin (6.283185307 * hz * (i - t) / 48000); } }; };
        Fx f; f.engine (0, eIron); f.h[pInTrig] = 1; f.h[pInHold] = 60; f.h[pInMute] = 1; f.h[layerP (0, lR)] = 0.02f; f.st.set (inputS (iNote), 67); f.src = hits (180, { 9600, 28811, 48007 }); f.begin(); std::vector<int> on, off, note; bool was = false; View v;
        for (int i = 0; i < 70000; i += 4) { f.go (4, 4); bool now = false; int nn = -1; for (const auto& q : f.d->allVoices()) if (q.active && q.held && ! q.ghost) { now = true; nn = q.note; } if (now && ! was) { on.push_back (i); note.push_back (nn); } if (! now && was) off.push_back (i); was = now; }
        std::printf ("  hits at 9600 28811 48007, notes from"); for (int o : on) std::printf (" %d", o); std::printf (", up at"); for (int o : off) std::printf (" %d", o); std::printf ("\n");
        CHECK (on.size() == 3 && off.size() == 3 && note[0] == 67, "three hits, %d notes", (int) on.size()); const int at[3] = { 9600, 28811, 48007 }; for (size_t i = 0; i < std::min<size_t> (3, on.size()); ++i) CHECK (on[i] - at[i] >= 0 && on[i] - at[i] <= 72 + 24 + 36, "note %d is %d samples late", (int) i, on[i] - at[i]);
        // how exact the start is in the sound: the same delay from hit to note for every hit
        { std::vector<int> d; for (int t : { 9600, 28811, 48007 }) { int i = t; while (i < t + 2000 && std::fabs (f.out[0][(size_t) i]) < 1e-5f) ++i; d.push_back (i - t); } std::printf ("  heard %d %d %d samples after the hit (reported latency %d + 72 to hear how hard it is)\n", d[0], d[1], d[2], f.d->getLatencySamples()); CHECK (std::abs (d[1] - d[0]) <= 2 && std::abs (d[2] - d[0]) <= 2, "uneven"); }
        for (int n : { 45, 52, 57, 64, 71, 76 })
        {
            Fx g; g.engine (0, eIron); g.h[pInTrig] = 1; g.st.set (inputS (iPitch), 1); const double hz = 440 * std::pow (2, (n - 69) / 12.0); g.src = [hz] (int i, double* x) { double y = 0; if (i > 4800) for (int k = 1; k < 9; ++k) y += std::sin (6.283185307 * hz * k * (i - 4800) / 48000) / k; x[0] = x[1] = 0.25 * y; }; g.begin(); int got = -1, when = 0;
            for (int i = 0; i < 19200 && got < 0; i += 32) { g.go (32); for (const auto& q : g.d->allVoices()) if (q.active && ! q.ghost) { got = q.note; when = i - 4800; } } std::printf ("  a tone at key %d strikes %d after %.0f ms\n", n, got, when / 48.0); CHECK (got == n && when < 48 * 55, "pitch heard");
        }
        { Fx g; g.engine (0, eIron); g.h[pInTrig] = 1; g.h[pInThresh] = -12; g.src = [] (int i, double* x) { x[0] = x[1] = 0.1 * std::sin (i * 0.05); }; g.begin(); g.go (24000); CHECK (g.d->sounding() == 0, "below the threshold"); }
        {   // the soft part: midi and the trigger together, the note off when the trigger is switched off
            Fx g; g.engine (0, eIron); g.h[pInTrig] = 1; g.h[layerP (0, lR)] = 0.01f; g.src = [] (int i, double* x) { x[0] = x[1] = 0.5 * std::sin (i * 0.05); }; g.begin(); g.go (9600); CHECK (g.d->sounding() == 1, "holds"); g.h[pInTrig] = 0; g.go (9600); CHECK (g.d->sounding() == 0, "hangs");
        }
    }
    void rest()
    {
        std::printf ("surround tracks\n");
        for (auto m : { sk::OutMode::surround51, sk::OutMode::surround71 })
        {
            Fx f; f.mode = m; f.channels = m == sk::OutMode::surround51 ? 6 : 8; const int nc = f.channels; f.src = [nc] (int i, double* x) { for (int c = 0; c < nc; ++c) x[c] = 0.2 * std::sin ((0.01 + 0.004 * c) * i); }; f.begin(); f.go (24000); const int late = f.d->getLatencySamples();
            for (int c = 0; c < 8; ++c) CHECK (f.off (late, c) == 0, "%d channels: channel %d off by %g", nc, c, f.off (late, c));
            Fx g; g.mode = m; g.begin(); g.go (24000); CHECK (g.off (late, 0) < 1e-7 && g.off (late, 1) < 1e-7, "a stereo track in surround: %g", g.off (late)); for (int c = 2; c < 8; ++c) CHECK (rms (g.out[(size_t) c], 0, 24000) == 0, "channel %d not silent", c);
            Fx q; q.mode = m; q.channels = nc; q.src = f.src; q.engine (0, eIron); for (int k = 0; k < 6; ++k) q.tie (k, 0, kInput, k, 60); q.h[layerP (0, lMute)] = 1; q.begin(); q.on (50); q.go (24000); CHECK (q.finite && q.d->badBlocks() == 0, "ties on %d channels", nc); std::printf ("  %d channels: exact; with all six ties", nc); for (int c = 0; c < nc; ++c) std::printf (" %.1f", q.level (6000, 24000, c)); std::printf (" dB\n");
        }
        {   // the input turned to the back
            Fx f; f.mode = sk::OutMode::surround71; f.st.set (inputS (iAzimuth), 180); f.begin(); f.go (24000); CHECK (f.level (6000, 24000, 6) > -20 && f.level (6000, 24000, 0) < -80, "input behind");
        }
        std::printf ("presets\n");
        { Fx f; f.tie (0, kInput, 2, tVocode, 40); f.tie (1, 1, kInput, tDuck, 40); f.tie (2, 1, 2, tRing, 40); f.st.set (inputS (iNote), 41); f.h[pInLevel] = -7; const auto t = text::write (f.st, true, f.h.data()); State b; std::vector<float> h ((size_t) kNumParams); CHECK (text::read (t, b, h.data()) && b.tie[0].from == kInput && b.tie[1].to == kInput && b.get (inputS (iNote)) == 41 && h[pInLevel] == -7 && text::write (b, true, h.data()) == t, "text"); if (const char* p = std::getenv ("FX_TEXT")) { FILE* o = std::fopen (p, "w"); std::fputs (t.c_str(), o); std::fclose (o); } }
        std::printf ("allocations and CPU\n");
        {
            Fx f; f.d->factory = &makeSpirit; for (int l = 0; l < 4; ++l) f.engine (l, l + 1); for (int k = 0; k < 6; ++k) { f.tie (k, k & 3, kInput, k, 60); f.tie (k + 6, kInput, k & 3, k, 60); } f.h[pInFilter] = 50; f.h[pInTrig] = 1; f.st.set (inputS (iPitch), 1); f.st.set (tieS (0, zDelay), 5); f.st.set (tieS (7, zDelay), 5); noise (f, 0.5); f.begin(); f.go (4800); f.keep = false; f.on (60); gAllocs = 0; gWatch = true; f.go (24000); f.h[tieP (2, yOn)] = 0; f.off (60); f.go (24000); gWatch = false; CHECK (gAllocs == 0, "%ld allocations on the audio thread", gAllocs.load());
        }
        for (int k = 0; k < 4; ++k)
        {
            Fx f; f.keep = false; f.d->loadSays = -1; if (k == 1) { f.h[pInTrig] = 1; f.st.set (inputS (iPitch), 1); f.src = [] (int i, double* x) { x[0] = x[1] = 0.0005 * std::sin (i * 0.03); }; } if (k == 2) { f.h[pInTrig] = 1; f.st.set (inputS (iPitch), 1); } if (k == 3) f.h[pInFilter] = 100; f.begin(); f.go (9600);
            const auto t0 = std::chrono::steady_clock::now(); f.go (480000); const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); static const char* const what[] = { "input alone", "trigger listening", "trigger playing at the pitch heard, no layers", "through both filters" }; std::printf ("  CPU, no notes, %s: %.2f %% of a core at 48 kHz\n", what[k], s * 10);
        }
    }
}
int main (int n, char** a)
{
    const int p = n > 1 ? std::atoi (a[1]) : 0; if (p == 0 || p == 1) through(); if (p == 0 || p == 2) toInput(); if (p == 0 || p == 3) fromInput(); if (p == 0 || p == 4) trigger(); if (p == 0 || p == 6) onFlight(); if (p == 0 || p == 5) rest();
    std::printf (fails ? "%d FAILED\n" : "all right\n", fails); return fails != 0;
}
