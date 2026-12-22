// Prism, the 2026-12-22 audit: one check (or more) for every fix; each fails on 2.30.1. Plain C++, no JUCE, synthetic sound.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Prism/Source plugins/console/Prism/tests/t_audit.cpp
#include "PrismDsp.h"
#include <chrono>
#include <cstdio>
#include <functional>
#include <limits>
#include <string>
using namespace prm;
static int fails = 0, checks = 0;
static void ok (bool c, const std::string& name, double got) { ++checks; if (! c) ++fails; std::printf ("%s %s (%.4g)\n", c ? "ok  " : "FAIL", name.c_str(), got); }
static double db (double x) { return 20.0 * std::log10 (std::max (x, 1.0e-12)); }
static double sine (double hz, long i, double sr) { return std::sin (6.283185307179586 * hz * (double) i / sr); }

struct P                                                                        // only the echoes, clean, one line
{
    float v[kNumParams];
    P() { for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pWobble] = 0; v[pSpread] = 0; v[pMix] = 100; for (int L = 0; L < kLines; ++L) v[pL (L, lLowPass)] = 20000; }
    P& s (int i, double x) { v[i] = (float) x; return *this; }
};
struct Run
{
    Dsp d; P p; double sr; int n; double o[8] = {};
    Run (P q, int ch = 2, double rate = 48000.0) : p (q), sr (rate), n (ch) { d.prepare (sr); d.setParams (p.v); }
    void go (double x) { const double in[8] = { x, x }; d.processMulti (in, n, o); }
    void set() { d.setParams (p.v); }
};
struct Noise { unsigned s = 5; double next() { s = s * 1664525u + 1013904223u; return (s >> 9) / 4194304.0 - 1.0; } };

// a low sine goes through while a control changes: the most there is above 6 kHz afterwards (a click)
static double click (P a, std::function<void (P&)> change, int ch = 2)
{
    Run r (a, ch); sk::Biquad h1[8], h2[8]; double most = 0.0;
    for (int c = 0; c < 8; ++c) { h1[c].highpass (r.sr, 6000.0, 0.54); h2[c].highpass (r.sr, 6000.0, 1.3); }
    for (long i = 0; i < 168000; ++i)
    {
        if (i == 96000) { change (r.p); r.set(); }
        r.go (0.25 * sine (220.0, i, r.sr));
        for (int c = 0; c < ch; ++c) { const double e = std::abs (h2[c].process (h1[c].process (r.o[c]))); if (i >= 96000) most = std::max (most, e); }
    }
    return db (most);
}
// the time of the echo of one click, in beats
static double beats (double bpm, int div)
{
    Run r (P().s (pSync, 1).s (pDiv, div).s (pFeedback, 0)); r.d.setTransport (bpm, 0.0, true); r.set();
    double m = 0.0; int at = 0;
    for (int i = 0; i < 250000; ++i) { r.go (i == 0 ? 0.5 : 0.0); if (std::abs (r.o[0]) > m) { m = std::abs (r.o[0]); at = i; } }
    return (at - r.d.getLatencySamples()) / r.sr * bpm / 60.0;
}

int main()
{
    {   // a mono track (one input, stereo output)
        Run r (P().s (pTime, 50), 1); double a = 0.0, b = 0.0;
        for (int i = 0; i < 9600; ++i) { r.go (i == 0 ? 0.5 : 0.0); a += std::abs (r.o[0]); b += std::abs (r.o[1]); }
        ok (b > 0.99 * a && a > 0.1, "a mono input is heard on both sides (right / left)", b / a);
    }
    for (double bad : { (double) std::numeric_limits<double>::quiet_NaN(), (double) INFINITY })
    {
        P p; p.s (pTime, 50).s (pMix, 50).s (pTrail, 30).s (pDuck, 50); Run r (p), q (p); double e = 0.0;
        for (long i = 0; i < 240000; ++i) { const double x = 0.2 * sine (330.0, i, 48000.0); r.go (i == 1000 ? bad : x); q.go (i == 1000 ? 0.0 : x); e = std::max (e, std::abs (r.o[0] - q.o[0])); }
        ok (e < 1.0e-9, "one bad input sample counts as silence and leaves nothing behind", e);
    }
    {
        Run r (P().s (pTopology, tAdrift).s (pHumanize, 60).s (pTrail, 60).s (pPath, 3).s (pSpread, 60).s (pWobble, 30).s (pLines, 4));
        auto render = [&] { std::vector<double> o; Noise z; for (int i = 0; i < 72000; ++i) { r.go (i < 24000 ? 0.3 * z.next() : 0.0); o.push_back (r.o[0]); } return o; };
        const auto a = render(); r.d.reset(); r.set(); const auto b = render(); double m = 0.0;
        for (size_t i = 0; i < a.size(); ++i) m = std::max (m, std::abs (a[i] - b[i]));
        ok (m == 0.0, "a render after a reset is the same", m);
    }

    // changes without a click (dB above 6 kHz; the sine alone is under -87)
    P b; b.s (pFeedback, 40);
    auto quiet = [] (const char* name, double lvl, double limit = -70.0) { ok (lvl < limit, std::string ("no click: ") + name, lvl); };
    quiet ("Time 380 to 60 ms", click (b, [] (P& p) { p.s (pTime, 60); }));
    quiet ("Time 60 to 380 ms", click (P (b).s (pTime, 60), [] (P& p) { p.s (pTime, 380); }));
    quiet ("Time 380 to 60 ms, Pitch 7", click (P (b).s (pPitch, 7), [] (P& p) { p.s (pTime, 60); }));
    quiet ("Freeze on", click (P (b).s (pTime, 303), [] (P& p) { p.s (pFreeze, 1); }));
    quiet ("Single to Ping Pong", click (P (b).s (pTime, 303), [] (P& p) { p.s (pTopology, tPingPong); }));
    quiet ("Single to Cascade", click (P (b).s (pTime, 303).s (pLines, 4), [] (P& p) { p.s (pTopology, tCascade); }));
    quiet ("Cascade, 4 lines to 2", click (P (b).s (pTime, 303).s (pLines, 4).s (pTopology, tCascade), [] (P& p) { p.s (pLines, 2); }));
    quiet ("Smear on", click (b, [] (P& p) { p.s (pSmear, 40); }));
    quiet ("Smear off", click (P (b).s (pSmear, 40), [] (P& p) { p.s (pSmear, 0); }));
    quiet ("Smear 30 to 90", click (P (b).s (pSmear, 30), [] (P& p) { p.s (pSmear, 90); }));
    quiet ("a line moved in a 7.1 room", click (P (b).s (pAngle0, -61), [] (P& p) { p.s (pAngle0, 90); }, 8));
    quiet ("Radius in a 7.1 room", click (P (b).s (pAngle0, -61), [] (P& p) { p.s (pDistance, 0); }, 8));
    quiet ("Rear Level in a 7.1 room", click (P (b).s (pAngle0, 150), [] (P& p) { p.s (pRearLvl, -24); }, 8));
    quiet ("the Circle path in a 7.1 room", click (P (b).s (pAngle0, 150).s (pPath, 1).s (pTime, 100), [] (P&) {}, 8));
    {   // the mode changes in the middle of a crossfade
        Run r (b); sk::Biquad h1, h2; h1.highpass (r.sr, 6000.0, 0.54); h2.highpass (r.sr, 6000.0, 1.3); double m = 0.0;
        for (long i = 0; i < 144000; ++i)
        {
            if (i == 96000) { r.p.s (pTime, 500); r.set(); }
            if (i == 98000) { r.p.s (pMode, mDoppler); r.set(); }
            r.go (0.25 * sine (220.0, i, r.sr)); const double e = std::abs (h2.process (h1.process (r.o[0]))); if (i > 90000) m = std::max (m, e);
        }
        quiet ("Fade to Doppler inside a crossfade", db (m));
    }

    // when the song stops
    for (int tail : { 1, 2 })
    {
        Run r (P (b).s (pTime, 300).s (pFeedback, 95).s (pTail, tail).s (pFade, 0.5)); sk::Biquad h1, h2; h1.highpass (r.sr, 6000.0, 0.54); h2.highpass (r.sr, 6000.0, 1.3);
        double m = 0.0, back = 0.0;
        for (long i = 0; i < 264000; ++i)
        {
            if (i % 480 == 0) r.d.setTransport (120.0, 0.0, i < 144000 || i >= 216000);
            r.go (i < 144000 ? 0.1 * sine (220.0, i, r.sr) : 0.0);
            const double e = std::abs (h2.process (h1.process (r.o[0])));
            if (i > 144000 && i < 192000) m = std::max (m, e);
            if (i >= 216000) back = std::max (back, std::abs (r.o[0]));
        }
        if (tail == 1) quiet ("Cut when the song stops", db (m), -50.0);
        ok (db (back) < -100.0, tail == 1 ? "after Cut the next play is clean, dB" : "after Fade the old echoes do not come back with the next play, dB", db (back));
    }
    {   // Fade is switched to Ring Out while the song stands still
        Run r (P (b).s (pTail, 2).s (pFade, 0.1)); double m = 0.0;
        for (long i = 0; i < 144000; ++i)
        {
            if (i % 480 == 0) r.d.setTransport (120.0, 0.0, i < 24000);
            if (i == 48000) { r.p.s (pTail, 0); r.set(); }
            r.go (0.1 * sine (220.0, i, r.sr)); if (i > 120000) m = std::max (m, std::abs (r.o[0]));
        }
        ok (m > 0.05, "Fade chosen no more: the echoes are heard again", m);
    }
    {   // emptying the lines on the audio thread
        Run r (P().s (pTail, 1), 2, 192000.0); r.d.setTransport (120.0, 0.0, true); double worst = 1.0e9;
        for (int k = 0; k < 5; ++k)
        {
            r.d.setTransport (120.0, 0.0, true); for (int i = 0; i < 64; ++i) r.go (0.1);
            const auto t0 = std::chrono::steady_clock::now(); r.d.setTransport (120.0, 0.0, false);
            for (int i = 0; i < 2048; ++i) r.go (0.0);
            double us = std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - t0).count();
            const auto t1 = std::chrono::steady_clock::now(); for (int i = 0; i < 2048; ++i) r.go (0.0);
            us -= std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - t1).count(); worst = std::min (worst, us);
        }
        ok (worst < 1000.0, "Cut at 192 kHz costs no spike (microseconds, best of 5)", worst);
    }

    // tempo
    ok (std::abs (beats (20.0, 5) - 1.0) < 0.001, "20 bpm, 1/4 (beats)", beats (20.0, 5));
    ok (std::abs (beats (450.0, 5) - 1.0) < 0.001, "450 bpm, 1/4 (beats)", beats (450.0, 5));
    ok (std::abs (beats (40.0, 8) - 2.0) < 0.001, "40 bpm, 1 Bar does not fit the line: halved, on the beat (beats)", beats (40.0, 8));
    ok (std::abs (beats (120.0, 8) - 4.0) < 0.001, "120 bpm, 1 Bar (beats)", beats (120.0, 8));
    {
        double worst = 0.0;
        for (const auto& pr : presets()) { float sync = 0, size = 50; for (auto& kv : pr.values) { if (kv.first == pSync) sync = kv.second; if (kv.first == pSize) size = kv.second; } if (sync > 0.5f) worst = std::max (worst, (double) std::abs (size - 50.0f)); }
        ok (worst == 0.0, "presets in Tempo Sync have Room Size 50 (51 made every echo 1.4 % late)", worst);
    }
    for (double sm : { 25.0, 70.0 })
    {
        Run r (P().s (pTime, 500).s (pFeedback, 90).s (pSmear, sm)); double e[2] = {}, m[2] = {};
        for (int i = 0; i < 132000; ++i) { r.go (i == 0 ? 0.9 : 0.0); if (i >= 108000) for (int c = 0; c < 2; ++c) { const double y = r.o[c] * r.o[c]; e[c] += y; m[c] += y * (i - 120000 - r.d.getLatencySamples()); } }
        const double late = std::max (std::abs (m[0] / e[0]), std::abs (m[1] / e[1])) / 48.0;
        ok (late < 1.5, "Smear " + std::to_string ((int) sm) + ": the 5th echo is on time (ms)", late);
    }

    {   // the shortest line, backwards
        Run r (P().s (pTime, 10).s (pSize, 0).s (pFeedback, 0).s (pReverse, 100)); Noise z; double m = 0.0;
        for (int i = 0; i < 288000; ++i) { r.go (i < 9600 ? 0.3 * z.next() : 0.0); if (i > 48000) m = std::max (m, std::abs (r.o[0])); }
        ok (db (m) < -100.0, "a 5 ms reversed line does not play the sound again 5.5 s later, dB", db (m));
    }
    {   // Freeze: nothing new goes in (the trail's notes did), and a pitched pad holds
        Run r (P().s (pTime, 300).s (pFeedback, 50).s (pTrail, 100).s (pFreeze, 1)); Noise z; double e = 0.0;
        for (int i = 0; i < 240000; ++i) { r.go (i < 144000 ? 0.3 * z.next() : 0.0); if (i == 144000) { r.p.s (pTrailLen, 0.2f); r.p.s (pTrail, 0); r.set(); } if (i > 216000) e += r.o[0] * r.o[0]; }
        ok (10.0 * std::log10 (e / 24000.0 + 1.0e-20) < -70.0, "Freeze: the magic trail does not go into the held pad, dB", 10.0 * std::log10 (e / 24000.0 + 1.0e-20));
        Run q (P().s (pTime, 500).s (pPitch, 7).s (pFeedback, 60)); double e1 = 0.0, e2 = 0.0;
        for (long i = 0; i < 48000 * 14; ++i)
        {
            if (i == 48000 * 2) { q.p.s (pFreeze, 1); q.set(); }
            q.go (i < 48000 * 2 ? 0.2 * sine (220.0, i, 48000.0) : 0.0); const double y = q.o[0] * q.o[0];
            if (i > 48000 * 2 && i < 48000 * 4) e1 += y;
            if (i > 48000 * 12) e2 += y;
        }
        ok (10.0 * std::log10 (e2 / e1 + 1.0e-30) > -8.0, "Freeze with Pitch 7 holds: the change over 10 s, dB", 10.0 * std::log10 (e2 / e1 + 1.0e-30));
    }

    // a control that moves all the time does not hurry or stop the slow things
    for (int every : { 16, 512 })
    {
        Run r (P().s (pPath, 1).s (pTime, 500).s (pStep, 30), 8); Dsp::View w;
        for (int i = 0; i < 96000; ++i) { if (i % every == 0) { r.p.s (pMix, 50 + (i / every) % 2); r.set(); } r.go (0.0); }
        r.d.fillView (w); ok (std::abs (w.lineAngle[0] - 120.0) < 1.0, "Circle, a control moving every " + std::to_string (every) + " samples: 4 repeats of 30 degrees", w.lineAngle[0]);
    }
    {
        double hi[2] = { -999.0, -999.0 };
        for (int au : { 0, 1 }) { Run r (P().s (pPath, 3).s (pTime, 100), 8); Dsp::View w; for (int i = 0; i < 48000 * 5; ++i) { if (au && i % 512 == 0) { r.p.s (pMix, 50 + (i / 512) % 2); r.set(); } r.go (0.0); if (i % 4800 == 0) { r.d.fillView (w); hi[au] = std::max (hi[au], (double) w.lineAngle[0]); } } }
        ok (std::abs (hi[0] - hi[1]) < 5.0, "Random path: automation does not change where it goes (degrees)", hi[1] - hi[0]);
    }

    // sample rates: what Crush Rate adds, and how fast a line wanders
    double img[2], moved[2]; int k = 0;
    for (double sr : { 48000.0, 192000.0 })
    {
        Run r (P().s (pTime, 100).s (pRate, 8).s (pFeedback, 0), 2, sr); sk::Biquad h1, h2; h1.highpass (sr, 3000.0); h2.highpass (sr, 3000.0); double e = 0.0;
        for (long i = 0; i < (long) sr; ++i) { r.go (0.3 * sine (300.0, i, sr)); const double y = h2.process (h1.process (r.o[0])); if (i > (long) sr / 2) e += y * y; }
        img[k] = 10.0 * std::log10 (e / (sr / 2.0));
        Run q (P().s (pTopology, tAdrift).s (pHumanize, 100).s (pTime, 500), 2, sr); double last = 0.0; moved[k] = 0.0;
        for (long i = 0; i < (long) (sr * 12.0); ++i) { q.go (0.0); if (i % (long) (sr / 10.0) == 0) { const double t = q.d.currentDelay (0) / sr * 1000.0; if (last > 0.0) moved[k] += std::abs (t - last); last = t; } }
        ++k;
    }
    ok (std::abs (img[1] - img[0]) < 1.0, "Crush Rate 8 sounds the same at 48 and 192 kHz (dB apart)", img[1] - img[0]);
    ok (moved[1] / moved[0] < 1.45, "Adrift and Humanize wander as fast at 192 kHz as at 48 (ratio)", moved[1] / moved[0]);

    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails == 0 ? 0 : 1;
}
