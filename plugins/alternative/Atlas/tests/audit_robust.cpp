// Atlas engine audit, part 2: numerical robustness, clicks, denormals, long run, CPU (synthetic signals only).
// g++ -std=c++17 -O2 [-fsanitize=address,undefined] -I Common/Source/SummonerKit -I plugins/alternative/Atlas/Source plugins/alternative/Atlas/tests/audit_robust.cpp -o /tmp/audit_robust
// usage: audit_robust [fuzz] [clicks] [bs] [denorm] [cpu] [long]   (no argument: all but long)
#include "audit_common.h"
#include <cstring>
#include <xmmintrin.h>
#include <pmmintrin.h>

static const double SR = 48000.0;
static double nowSec() { return std::chrono::duration<double> (std::chrono::steady_clock::now().time_since_epoch()).count(); }

static void randomize (Scene& sc, std::mt19937& r, int extreme)
{
    std::uniform_real_distribution<double> u (0, 1);
    for (int i = 0; i < numParams(); ++i)
    {
        const auto& pi = params()[i]; double v;
        if (extreme == 1) v = u (r) < 0.5 ? pi.lo : pi.hi;
        else v = pi.lo + u (r) * (pi.hi - pi.lo);
        if (pi.step > 0.f && pi.step < (pi.hi - pi.lo)) v = std::round (v / pi.step) * pi.step;
        sc.p[(size_t) i] = (float) std::clamp (v, (double) pi.lo, (double) pi.hi);
    }
}

int main (int argc, char** argv)
{
    auto want = [&] (const char* n) { if (argc == 1) return std::strcmp (n, "long") != 0; for (int i = 1; i < argc; ++i) if (! std::strcmp (argv[i], n)) return true; return false; };
    if (want ("bs"))
    {
        // block size and setParams cadence must not change the sound when the parameters do not change
        Scene sc; sc.apply (presets()[2].values); sc.set (pKeepLevel, 1);
        Out ref; { Dsp d; d.prepare (SR); ref = run (d, sc, SR, 48000, 2, noiseIn (0.1, 1.0, SR), sk::OutMode::stereo, nullptr, 1 << 30); }
        for (int block : { 1, 7, 64, 100, 256, 4096 })
        {
            Dsp d; d.prepare (SR); const auto o = run (d, sc, SR, 48000, 2, noiseIn (0.1, 1.0, SR), sk::OutMode::stereo, nullptr, block);
            size_t diff = 0; for (size_t i = 0; i < o.y.size(); ++i) for (int c = 0; c < 8; ++c) if (o.y[i][(size_t) c] != ref.y[i][(size_t) c]) ++diff;
            std::printf ("bs: block %d: %zu differing samples\n", block, diff);
            CHECK (diff == 0, "block size %d changes the sound with constant parameters", block);
        }
        // a second instance, reset(): bit for bit a fresh one
        Dsp d; d.prepare (SR); run (d, sc, SR, 20000, 2, noiseIn (0.1, 1.0, SR, 7)); d.reset(); d.setParams (sc.p.data());
        const auto o = run (d, sc, SR, 48000, 2, noiseIn (0.1, 1.0, SR), sk::OutMode::stereo);
        size_t diff = 0; for (size_t i = 0; i < o.y.size(); ++i) for (int c = 0; c < 8; ++c) if (o.y[i][(size_t) c] != ref.y[i][(size_t) c]) ++diff;
        std::printf ("bs: reset() against a fresh instance: %zu differing samples\n", diff); CHECK (diff == 0, "reset != fresh");
    }
    if (want ("fuzz"))
    {
        std::mt19937 r (12345); double worstPeak = 0; int bad = 0; const double rates[] = { 8000, 11025, 22050, 44100, 48000, 88200, 96000, 192000 };
        for (int it = 0; it < 160; ++it)
        {
            Scene sc; randomize (sc, r, it % 4 == 0 ? 1 : 0); const double sr = rates[r() % 8]; sc.set (pKeepLevel, (float) (r() % 2));
            const auto mode = (sk::OutMode) (r() % 4);
            Dsp d; d.prepare (sr); const long long n = (long long) (sr * (sr > 100000 ? 0.8 : 1.5)); const int numIn = 1 + (int) (r() % 8);
            auto o = run (d, sc, sr, n, numIn, noiseIn (0.5, 1.0, sr, it + 1, 0), mode, [&] (long long i, Scene& s) { if ((i / 256) % 37 == 5) { for (int k = 0; k < 6; ++k) s.p[(size_t) (pPortal (k, qfOpen))] = (float) (r() % 101); s.p[(size_t) pLisX] = (float) (-200 + (r() % 600)); s.p[(size_t) pLisY] = (float) (-200 + (r() % 600)); } });
            const bool ok = finite (o); const double pk = peakAbs (o); worstPeak = std::max (worstPeak, pk * std::pow (10.0, -sc.p[(size_t) pCeiling] / 20.0));
            if (! ok || pk > 4.0) { ++bad; std::printf ("  fuzz %d: sr %.0f mode %d finite %d peak %g\n", it, sr, (int) mode, (int) ok, pk); }
        }
        std::printf ("fuzz: 160 random/extreme parameter sets at 8..192 kHz: %d bad; worst peak over ceiling %.2f\n", bad, worstPeak);
        CHECK (bad == 0, "fuzz: non-finite or huge output");
        // hand-picked nasty cases
        struct Nasty { const char* n; std::function<void (Scene&)> f; };
        std::vector<Nasty> nasty = {
            { "source on the listener", [] (Scene& s) { s.noRooms(); s.src (0, 10, 10); s.lis (10, 10); s.set (pLisZ, 1.5f); } },
            { "source on the listener, inside a room", [] (Scene& s) { s.src (0, 20, 15); s.lis (20, 15); s.set (pLisZ, 1.5f); } },
            { "source inside a wall", [] (Scene& s) { s.room (0, 10, 10, 12, 9, 4, 0, 0, 0); s.src (0, 10.0f, 14); s.lis (15, 14); } },
            { "source exactly on the door", [] (Scene& s) { s.room (0, 10, 10, 12, 9, 4, 0, 0, 0); s.room (1, 22, 10, 8, 9, 4, 0, 0, 0); s.door (0, 22, 14.5f, 1.f, 100.f); s.src (0, 22, 14.5f); s.lis (15, 14); } },
            { "listener on the door", [] (Scene& s) { s.room (0, 10, 10, 12, 9, 4, 0, 0, 0); s.room (1, 22, 10, 8, 9, 4, 0, 0, 0); s.door (0, 22, 14.5f, 1.f, 100.f); s.lis (22, 14.5f); s.src (0, 15, 14); } },
            { "listener on a corner", [] (Scene& s) { s.room (0, 10, 10, 12, 9, 4, 0, 0, 0); s.room (1, 22, 10, 8, 9, 4, 0, 0, 0); s.lis (22, 10); s.src (0, 15, 14); } },
            { "minimum rooms 2x2x2", [] (Scene& s) { s.room (0, 10, 10, 2, 2, 2, 0, 0, 0); s.src (0, 10.5f, 10.5f, 1.f); s.lis (11.5f, 11.5f); s.set (pLisZ, 1.f); } },
            { "maximum rooms 60x60x30", [] (Scene& s) { s.room (0, 0, 0, 60, 60, 30, 6, 6, 6); s.src (0, 5, 5, 28.f); s.lis (55, 55); s.set (pLisZ, 29.f); } },
            { "source above the ceiling", [] (Scene& s) { s.room (0, 10, 10, 12, 9, 2, 0, 0, 0); s.src (0, 14, 14, 30.f); s.lis (18, 14); } },
            { "four rooms in a row, three doors, far listener", [] (Scene& s) { for (int k = 0; k < 4; ++k) s.room (k, 10.f + 10 * k, 10, 10, 8, 3, 2, 5, 1); for (int k = 0; k < 3; ++k) s.door (k, 20.f + 10 * k, 14.f, 1.f, 100.f); s.src (0, 12, 14); s.lis (38, 14); } },
            { "overlapping rooms", [] (Scene& s) { s.room (0, 10, 10, 12, 9, 4, 0, 0, 0); s.room (1, 12, 12, 12, 9, 4, 2, 2, 2); s.door (0, 12, 14.f, 1.f, 100.f); s.src (0, 14, 14); s.lis (20, 16); } },
            { "four objects, wall to wall", [] (Scene& s) { s.room (0, 10, 10, 12, 9, 4, 0, 0, 0); for (int o = 0; o < 4; ++o) { Vals v; object (v, o, 12.f + o * 2, 10.f, 1.5f, 9.f, 0); s.apply (v); s.set (pDensity (o), 4.f); } s.src (0, 11, 14); s.lis (20, 14); } },
            { "outdoor echoes at 0 and 400 m, source far", [] (Scene& s) { s.noRooms(); s.set (pEchoOn, 1); s.set (pEchoDist, 1.0f); s.set (pEchoDist + 1, 400.f); s.set (pEchoDist + 2, 0.f); s.src (0, 300, 300); s.lis (-100, -100); } },
            { "path with equal and decreasing times", [] (Scene& s) { s.set (pPathOn, 1); s.set (pPathCount, 6); for (int w = 0; w < 6; ++w) { s.set (pWay (w, 0), (float) (w * 10)); s.set (pWay (w, 1), 0); s.set (pWay (w, 2), (float) (w % 2 ? 0 : 3)); } } },
            { "walk speed 4, ping-pong, tiny path", [] (Scene& s) { s.set (pPathOn, 1); s.set (pPathCount, 2); s.set (pPathLoop, loopPingPong); s.set (pPathSpeed, 4.f); s.set (pWay (1, 2), 0.01f); s.set (pWay (0, 2), 0.f); } },
            { "smoothing 10 ms, Doppler on, listener teleports", [] (Scene& s) { s.set (pSmooth, 10); } },
        };
        for (auto& nz : nasty) for (double sr : { 8000.0, 48000.0, 192000.0 })
        {
            Scene sc; sc.only (0); nz.f (sc); sc.set (pKeepLevel, 1);
            Dsp d; d.prepare (sr); const auto o = run (d, sc, sr, (long long) (sr * 1.2), 2, noiseIn (0.5, 1.0, sr), sk::OutMode::stereo, [&] (long long i, Scene& s) { if (i > 0 && i % (long long) (sr * 0.3) < 256) { s.set (pLisX, (float) ((i / (long long) (sr * 0.3)) * 137 % 300 - 100)); } });
            const bool ok = finite (o); std::printf ("nasty: %-48s %6.0f Hz: %s peak %.3f\n", nz.n, sr, ok ? "finite" : "NOT FINITE", peakAbs (o));
            CHECK (ok && peakAbs (o) < 4.0, "nasty %s at %.0f", nz.n, sr);
        }
    }
    if (want ("clicks"))
    {
        // a steady 400 Hz sine; an event at 1.0 s; the largest second difference in the 150 ms after, against the steady largest second difference of that scene
        struct Ev { const char* n; std::function<void (Scene&)> setup; std::function<void (Scene&)> ev; };
        auto base = [] (Scene& s) { s.only (0); s.room (0, 10, 10, 8, 6, 3, 2, 5, 1); s.room (1, 18, 10, 8, 6, 3, 2, 5, 1); s.door (0, 18, 13.f, 1.0f, 100.f); s.src (0, 23, 13.f, 1.5f); s.lis (14, 13.f); s.set (pCeiling, 0); s.set (pReverb, -12); s.set (pKeepLevel, 0); };
        std::vector<Ev> evs = {
            { "door 100 -> 0 %", base, [] (Scene& s) { s.set (pPortal (0, qfOpen), 0); } },
            { "door 0 -> 100 %", [&] (Scene& s) { base (s); s.set (pPortal (0, qfOpen), 0); }, [] (Scene& s) { s.set (pPortal (0, qfOpen), 100); } },
            { "door removed", base, [] (Scene& s) { s.set (pPortal (0, qfOn), 0); } },
            { "listener jumps 1 m", base, [] (Scene& s) { s.lis (13.f, 13.f); } },
            { "listener jumps 4 m through the door", base, [] (Scene& s) { s.lis (19.f, 13.f); } },
            { "listener jumps into the other room", base, [] (Scene& s) { s.lis (20.f, 13.f); } },
            { "source jumps 3 m", base, [] (Scene& s) { s.src (0, 20.f, 13.f, 1.5f); } },
            { "source muted", base, [] (Scene& s) { s.set (pSource (0, sfOn), 0); } },
            { "source level -12 dB", base, [] (Scene& s) { s.set (pSource (0, sfLevel), -12); } },
            { "room 2 resized", base, [] (Scene& s) { s.set (pRoom (1, rfW), 12.f); } },
            { "room 2 material", base, [] (Scene& s) { s.set (pRoom (1, rfWall), 0); } },
            { "room 1 off", base, [] (Scene& s) { s.set (pRoom (0, rfOn), 0); } },
            { "Doppler off", base, [] (Scene& s) { s.set (pDoppler, 0); } },
            { "Doppler on (from off)", [&] (Scene& s) { base (s); s.set (pDoppler, 0); }, [] (Scene& s) { s.set (pDoppler, 1); } },
            { "Air absorption", base, [] (Scene& s) { s.set (pAir, 0); } },
            { "Early Order 1", base, [] (Scene& s) { s.set (pEarlyOrder, 1); } },
            { "Scattering 0", base, [] (Scene& s) { s.set (pScatter, 0); } },
            { "Wall Loss 2", base, [] (Scene& s) { s.set (pWallLoss, 2); } },
            { "Outdoor air courtyard", base, [] (Scene& s) { s.set (pOutdoor, 1); } },
            { "Output -12 dB", base, [] (Scene& s) { s.set (pOutput, -12); } },
            { "Reverb -30 dB", base, [] (Scene& s) { s.set (pReverb, -30); } },
            { "listener faces 90 deg", base, [] (Scene& s) { s.set (pFace, 90); } },
            { "listener faces 180 deg", base, [] (Scene& s) { s.set (pFace, 180); } },
            { "Keep Level on", base, [] (Scene& s) { s.set (pKeepLevel, 1); } },
            { "object appears in the line", base, [] (Scene& s) { Vals v; object (v, 0, 16.f, 12.5f, 1.f, 1.f, 0); s.apply (v); } },
        };
        for (double smooth : { 30.0, 10.0 }) for (auto& e : evs)
        {
            Scene sc; e.setup (sc); sc.set (pSmooth, (float) smooth);
            const double f0 = 400.0, amp = 0.2; Dsp d; d.prepare (SR);
            Scene sc2 = sc;
            const auto o = run (d, sc, SR, (long long) (SR * 1.6), 1, sineIn (f0, amp, SR), sk::OutMode::stereo, [&] (long long i, Scene& s) { if (i == (long long) (SR * 1.0) / 256 * 256) e.ev (s); });
            auto d2 = [&] (size_t i, int c) { return o.y[i][(size_t) c] - 2 * o.y[i - 1][(size_t) c] + o.y[i - 2][(size_t) c]; };
            double steady = 0, evm = 0; for (size_t i = (size_t) (0.7 * SR); i < (size_t) (0.99 * SR); ++i) for (int c = 0; c < 2; ++c) steady = std::max (steady, std::abs (d2 (i, c)));
            for (size_t i = (size_t) (1.0 * SR); i < (size_t) (1.3 * SR); ++i) for (int c = 0; c < 2; ++c) evm = std::max (evm, std::abs (d2 (i, c)));
            // the largest step against the signal level itself (a click is a step that is not part of the tone)
            double lvA = 0, lvB = 0; for (size_t i = (size_t) (0.7 * SR); i < (size_t) (0.99 * SR); ++i) lvA = std::max (lvA, std::abs (o.y[i][0]) + std::abs (o.y[i][1])); for (size_t i = (size_t) (1.4 * SR); i < (size_t) (1.6 * SR); ++i) lvB = std::max (lvB, std::abs (o.y[i][0]) + std::abs (o.y[i][1]));
            const double expected = std::max (lvA, lvB) * std::pow (2 * M_PI * f0 / SR, 2) * 1.2 + 1e-9;   // the second difference of the louder of the two states, if it were a pure tone
            std::printf ("clicks (smoothing %2.0f ms): %-38s 2nd difference %.2e, steady %.2e, event / pure tone %.1f\n", smooth, e.n, evm, steady, evm / expected);
            if (evm / expected > 6.0) std::printf ("   ^^^ a click-like step\n");
        }
    }
    if (want ("denorm"))
    {
        for (int ftz = 0; ftz < 2; ++ftz)
        {
            if (ftz) { _MM_SET_FLUSH_ZERO_MODE (_MM_FLUSH_ZERO_ON); _MM_SET_DENORMALS_ZERO_MODE (_MM_DENORMALS_ZERO_ON); }
            Scene sc; sc.apply (presets()[2].values); sc.set (pKeepLevel, 1);
            Dsp d; d.prepare (SR); d.setOutput (sk::OutMode::stereo, 0.0); d.setParams (sc.p.data());
            double in[8] = {}, out[8]; std::mt19937 r (4); std::uniform_real_distribution<double> u (-1, 1);
            std::printf ("denormals (FTZ %s): seconds of CPU per second of silence after a 1 s burst:", ftz ? "ON" : "off");
            double t0 = nowSec(); long long n = 0;
            for (int sec = 0; sec < 40; ++sec)
            {
                for (int i = 0; i < (int) SR; ++i) { in[0] = in[1] = sec == 0 ? 0.5 * u (r) : 0.0; d.processMulti (in, 2, out); }
                const double t1 = nowSec(); if (sec == 0 || sec == 1 || sec == 3 || sec == 7 || sec == 15 || sec == 25 || sec == 39) std::printf (" [%ds] %.3f", sec, t1 - t0);
                t0 = t1; n += (long long) SR;
            }
            std::printf ("\n");
        }
    }
    if (want ("cpu"))
    {
        for (double sr : { 44100.0, 48000.0, 96000.0 }) for (int mode = 0; mode < 3; ++mode)
        {
            Scene sc; sc.apply (presets()[0].values);   // the default hall
            for (int k = 0; k < 4; ++k) sc.room (k, 10.f + 13 * (k % 2), 10.f + 11 * (k / 2), 12, 9, 4, 2, 5, 1);
            sc.door (0, 22.5f, 14.f, 1.f, 100); sc.door (1, 16.f, 19.f, 1.f, 100); sc.door (2, 29.5f, 19.f, 1.f, 100); sc.door (3, 22.5f, 25.f, 1.f, 100);
            for (int s = 0; s < 8; ++s) sc.src (s, 12.f + 2 * s, 13.f, 1.5f);
            for (int o = 0; o < 4; ++o) { Vals v; object (v, o, 14.f + o, 14.f, 1.f, 1.f, 0); sc.apply (v); }
            sc.set (pOutdoor, 1); sc.set (pEchoOn, 1); sc.set (pEarlyOrder, 3); sc.set (pPathOn, 1); sc.set (pPathCount, 3); sc.set (pWay (1, 0), 30); sc.set (pWay (1, 1), 28); sc.set (pWay (1, 2), 5); sc.set (pWay (2, 2), 10); sc.set (pKeepLevel, 1);
            const auto om = mode == 0 ? sk::OutMode::stereo : mode == 1 ? sk::OutMode::binaural : sk::OutMode::surround71;
            Dsp d; d.prepare (sr); d.setOutput (om, 0.0); d.setParams (sc.p.data()); double in[8], out[8]; std::mt19937 r (4); std::uniform_real_distribution<double> u (-1, 1);
            const long long n = (long long) (sr * 6); double t0 = nowSec(); double worstBlock = 0; double tb = nowSec();
            for (long long i = 0; i < n; ++i)
            {
                if (i % 512 == 0) { for (int k = 0; k < 6; ++k) sc.set (pPortal (k, qfOpen), (float) (50 + 50 * std::sin (i / sr * (1 + k)))); for (int s = 0; s < 8; ++s) { sc.set (pSource (s, sfX), (float) (16 + 10 * std::sin (i / sr * (0.5 + 0.1 * s) + s))); sc.set (pSource (s, sfY), (float) (16 + 8 * std::cos (i / sr * (0.7 + 0.1 * s)))); } d.setParams (sc.p.data()); }
                for (int c = 0; c < 8; ++c) in[c] = 0.3 * u (r);
                d.processMulti (in, 8, out);
                if (i % 512 == 511) { const double t = nowSec(); worstBlock = std::max (worstBlock, t - tb); tb = t; }
            }
            const double dt = nowSec() - t0;
            std::printf ("cpu: %6.0f Hz %-9s 8 moving sources, 4 rooms, 6 animated doors, 4 objects, courtyard: %.1fx real time (worst 512-sample block %.2f ms = %.0f%% of its %.2f ms)\n", sr, mode == 0 ? "stereo" : mode == 1 ? "binaural" : "7.1", (double) n / sr / dt, worstBlock * 1000, 100 * worstBlock / (512.0 / sr), 512000.0 / sr);
        }
    }
    if (want ("long"))
    {
        Scene sc; sc.apply (presets()[2].values); sc.set (pKeepLevel, 1); sc.set (pPathLoop, loopLoop);
        Dsp d; d.prepare (SR); d.setOutput (sk::OutMode::stereo, 0.0); d.setParams (sc.p.data());
        double in[8] = {}, out[8]; std::mt19937 r (9); std::uniform_real_distribution<double> u (-1, 1); double pk = 0, tmax = 0, tprev = nowSec(); bool fin = true; const long long mins = 30; double tsec[4] = {};
        for (long long sec = 0; sec < mins * 60; ++sec)
        {
            if (sec % 5 == 0) { sc.set (pPortal (0, qfOpen), (float) ((sec / 5) % 2 ? 0 : 100)); sc.set (pSource (0, sfX), (float) (24 + (sec % 7))); }
            const bool burst = (sec % 10) < 3;
            for (int i = 0; i < (int) SR; ++i) { if (i % 256 == 0) d.setParams (sc.p.data()); in[0] = burst ? 0.5 * u (r) : 0.0; in[1] = burst ? 0.5 * u (r) : 0.0; d.processMulti (in, 2, out); for (int c = 0; c < 8; ++c) { if (! std::isfinite (out[c])) fin = false; pk = std::max (pk, std::abs (out[c])); } }
            const double t = nowSec(); tmax = std::max (tmax, t - tprev); tprev = t; if (sec == 60 || sec == 600 || sec == 1799) tsec[sec == 60 ? 0 : sec == 600 ? 1 : 2] = t;
        }
        std::printf ("long run: 30 minutes: finite %d, peak %.3f, slowest second %.3f s\n", (int) fin, pk, tmax); CHECK (fin && pk < 1.5, "long run");
    }
    std::printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}
