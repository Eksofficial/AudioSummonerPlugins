// Chisel audit test (2026-12-22): one check or more for every fault fixed in that audit. Synthetic signals only.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Chisel/Source plugins/console/Chisel/tests/t_audit.cpp
#include "ChiselLearn.h"
#include <cstdio>
#include <functional>
#include <random>
#include <string>
using namespace rkn;
typedef std::vector<float> V;
typedef std::function<void (V&)> Set;
static const double tau = 6.283185307179586;
static int fails = 0, checks = 0;
static void check (bool ok, const std::string& w) { ++checks; std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w.c_str()); if (! ok) ++fails; }
static V defs() { V v ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def; return v; }
static std::unique_ptr<Multi> make (const V& v, double sr = 48000.0) { auto m = std::make_unique<Multi>(); m->prepare (sr); m->setParams (v.data()); return m; }

// how sharp the output's corner is (peak of its 4th difference) round a change of settings
static double corner (const Set& a, const Set& b)
{
    V v = defs(); v[pCompOn] = 0; a (v); auto m = make (v); double o[8]; std::vector<double> y;
    for (int i = 0; i < 30000; ++i)
    {
        if (i == 24037) { b (v); m->setParams (v.data()); }
        const double x = 0.25 * std::sin (tau * 110.0 * i / 48000.0) + 0.05 * std::sin (tau * 517.3 * i / 48000.0), in[2] = { x, 0.5 * x };
        m->processMulti (in, 2, o); y.push_back (o[0]);
    }
    double p = 0.0; for (size_t i = 24000; i < y.size(); ++i) p = std::max (p, std::abs (y[i] - 4 * y[i - 1] + 6 * y[i - 2] - 4 * y[i - 3] + y[i - 4]));
    return p;
}

int main()
{
    double o[8];
    {   // a mono track: the right side of a stereo output was silent, and an LFE track (the kit averages 0 and 1) 6 dB down
        auto m = make (defs()); double d = 0, p = 0;
        for (int i = 0; i < 9600; ++i) { const double x = 0.1 * std::sin (i * 0.1); m->processMulti (&x, 1, o); d = std::max (d, std::abs (o[0] - o[1])); p = std::max (p, std::abs (o[1])); }
        check (p > 0.09 && d == 0.0, "mono in: both sides carry it");
    }
    {   // the preset "Quick Dynamic Bell": a plain cut on a steady sound, and more of it when its band gets louder than usual (1.31.0: Auto Threshold)
        V v = defs(); bool found = false;
        for (const auto& p : presets()) if (std::string (p.name) == "Quick Dynamic Bell") { found = true; for (const auto& kv : p.values) v[(size_t) kv.first] = kv.second; }
        v[pCompOn] = 0; auto m = make (v); double e = 0, f = 0, g[2];
        for (int i = 0; i < 48000 * 4; ++i)
        {
            const bool burst = i >= 48000 * 3; const double x = (burst ? 0.3 : 0.03) * std::sin (tau * 2800.0 * i / 48000.0), in[2] = { x, x };
            m->processMulti (in, 2, o);
            if ((i > 48000 * 2 && ! burst) || (i > 48000 * 3 + 2400 && i < 48000 * 3 + 12000)) { e += o[0] * o[0]; f += x * x; }
            if (i == 48000 * 3 - 1) { g[0] = 10.0 * std::log10 (e / f); e = f = 0; }
        }
        g[1] = 10.0 * std::log10 (e / f);
        std::printf ("     steady %.1f dB, burst %.1f dB\n", g[0], g[1]);
        check (found && std::abs (g[0] + 4.0) < 0.5 && g[1] < g[0] - 3.0, "Quick Dynamic Bell cuts a sudden loud band more than a steady one");
    }
    {   // Solo of band 4 with 3 bands
        V v = defs(); v[pMbMode] = 1; v[pMbSolo] = 4; auto m = make (v); double p = 0;
        for (int i = 0; i < 9600; ++i) { const double x = 0.1 * std::sin (i * 0.1), in[2] = { x, x }; m->processMulti (in, 2, o); p = std::max (p, std::abs (o[0])); }
        check (p > 0.05, "Solo 4 with 3 bands is not silence");
    }
    for (int k = 0; k < 2; ++k)
    {   // Listen while the single compressor is not running gave a frozen value (DC)
        V v = defs(); auto m = make (v); double lo = 9, hi = -9;
        for (int i = 0; i < 19200; ++i)
        {
            if (i == 5003) { v[pListen] = 1; if (k == 0) v[pCompOn] = 0; else v[pMbMode] = 2; m->setParams (v.data()); }
            const double x = 0.1 * std::sin (i * 0.1), in[2] = { x, x }; m->processMulti (in, 2, o); if (i > 9600) { lo = std::min (lo, o[0]); hi = std::max (hi, o[0]); }
        }
        check (hi > 0.05 && lo < -0.05, k == 0 ? "Listen with the compressor off plays the detector's sound" : "Listen with 4 bands plays the sound");
    }
    {   // the Timeline of a session that was saved with REC on
        V v = defs(); v[pFixRec] = 1; auto m = std::make_unique<Multi>(); m->prepare (48000.0);
        std::string t = "RKT20010"; for (int h = 0; h < kHelpers; ++h) t += "f0";
        m->loadExtra (t); m->setParams (v.data()); check (m->timelineRecorded(), "a session saved with REC on keeps its Timeline");
        m->loadExtra (""); v[pFixRec] = 0; m->setParams (v.data()); check (! m->timelineRecorded(), "a state without a Timeline clears the one before");
        m->loadExtra (t); m->setParams (v.data()); v[pFixRec] = 1; m->setParams (v.data()); check (! m->timelineRecorded(), "pressing REC still starts a new recording");
        m->setTransport (120.0, 1.0e18, true); const double in[2] = { 0.1, 0.1 }; for (int i = 0; i < 64; ++i) m->processMulti (in, 2, o); check (! m->timelineRecorded(), "a song position out of range records nothing");
    }
    {   // a reset gives the same render again
        double worst = 0.0;
        for (int k = 0; k < 4; ++k)
        {
            V v = defs();
            if (k == 0) { v[pDetMode] = 1; v[pTilt] = 4; } if (k == 1) { v[pG (3)] = -4; v[pD (3)] = -80; } if (k == 2) { v[pGale] = 100; v[pGaleG0 + 3] = 9; } if (k == 3) { v[pG (2)] = -6; v[pTrk (2)] = 1; v[pHelper0 + 2] = -9; }
            auto m = make (v); std::vector<double> a;
            for (int pass = 0; pass < 2; ++pass) { std::mt19937 r (5); std::normal_distribution<double> g (0, 0.2); for (int i = 0; i < 24000; ++i) { const double in[2] = { g (r), g (r) }; m->processMulti (in, 2, o); if (pass == 0) a.push_back (o[0]); else worst = std::max (worst, std::abs (o[0] - a[(size_t) i])); } m->reset(); }
        }
        check (worst == 0.0, "a reset renders the same again (worst difference " + std::to_string (worst) + ")");
    }
    {   // RMS and the dynamic nodes average over the same time at every rate
        double lv[2][3];
        for (int r = 0; r < 2; ++r) for (int k = 0; k < 3; ++k)
        {
            const double sr = r == 0 ? 48000.0 : 192000.0; V v = defs(); v[pAuto] = 0;
            if (k == 0) { v[pDetMode] = 1; v[pCompThresh] = -30; v[pRatio] = 8; v[pAttack] = 1; v[pRelease] = 20; v[pScHP] = 20; }
            if (k == 1) { v[pCompOn] = 0; v[pF (1)] = 60; v[pD (1)] = -100; v[pDT (1)] = -25; v[pDynAtk] = 1; v[pDynRel] = 10; }
            if (k == 2) { v[pDetMode] = 1; v[pMbMode] = 1; v[pMbB (0, 0)] = -30; v[pMbB (0, 1)] = 8; v[pMbB (0, 2)] = 1; v[pMbB (0, 3)] = 20; }
            auto m = make (v, sr); double e = 0; const int n = (int) sr;
            for (int i = 0; i < n; ++i) { const double x = (k == 1 ? 0.1 : 0.5) * std::sin (tau * (k == 1 ? 60.0 : 50.0) * i / sr), in[2] = { x, x }; m->processMulti (in, 2, o); if (i >= n / 2) e += o[0] * o[0]; }
            lv[r][k] = 10.0 * std::log10 (e / (n / 2));
        }
        double d = 0; for (int k = 0; k < 3; ++k) d = std::max (d, std::abs (lv[0][k] - lv[1][k]));
        check (d < 0.05, "RMS detectors and dynamic nodes: 48 and 192 kHz within 0.05 dB (" + std::to_string (d) + ")");
    }
    {   // a bell near the top at 44.1 kHz
        double worst = 0, prev = 0; bool first = true;
        for (double f = 19000; f <= 20000; f += 5) { const double m = magDb (peaking (44100, f, -18, 0.7), 19000, 44100); if (! first) worst = std::max (worst, std::abs (m - prev)); prev = m; first = false; }
        check (worst < 0.2, "a bell swept from 19 to 20 kHz at 44.1 kHz does not jump (biggest step " + std::to_string (worst) + " dB)");
    }
    {   // the window's curve has the resonance the filters have
        V v = defs(); v[pHP] = 400; v[pHPRes] = 100; check (std::abs (Dsp::responseDb (v.data(), 400.0) - 17.7) < 0.3, "the window's curve shows High Pass Resonance");
    }
    {   // a following node starts where it is set, not at 20 Hz
        V v = defs(); v[pType (1)] = tNotch; v[pF (1)] = 1800; v[pTrk (1)] = 1; auto m = make (v); const double in[2] = { 0, 0 }; for (int i = 0; i < 40; ++i) m->processMulti (in, 2, o);
        Multi::View w; m->fillView (w); check (std::abs (w.nodeF[1] - 1800.0) < 20.0, "a following node starts at its place (" + std::to_string (w.nodeF[1]) + " Hz)");
    }
    {   // Carve Q reaches the other channel pairs while the cuts stand still
        V s = defs(); s[pCarveMode] = 1; s[pCarveSlot] = 7; s[pCompOn] = 0; V r = s; r[pCarveMode] = 2; r[pCarveDepth] = 100; r[pCvWidth] = 0.5f;
        auto a = make (s), b = make (r); double d = 0, e = 0;
        for (int i = 0; i < 96000; ++i)
        {
            if (i == 60000) { r[pCvWidth] = 4; b->setParams (r.data()); }
            const double x = 0.3 * std::sin (i * 0.05) + 0.3 * std::sin (i * 0.7), in[2] = { x, x }, q = 1.0e-3 * x, six[6] = { q, q, 0, 0, q, q };
            a->processMulti (in, 2, o); b->processMulti (six, 6, o); if (i > 90000) { d = std::max (d, std::abs (o[0] - o[4])); e = std::max (e, std::abs (o[0])); }
        }
        check (e > 0 && d < 0.01 * e, "Carve Q changes the surround pairs too");
    }
    {   // with the compressor switched off the band read-outs are 0
        V v = defs(); v[pMbMode] = 2; v[pCompThresh] = -30; auto m = make (v); Multi::View w;
        for (int i = 0; i < 30000; ++i) { if (i == 15000) { v[pCompOn] = 0; m->setParams (v.data()); } const double x = 0.5 * std::sin (i * 0.1), in[2] = { x, x }; m->processMulti (in, 2, o); }
        m->fillView (w); float mx = 0; for (float g : w.mbGr) mx = std::max (mx, g); check (mx == 0.0f, "compressor off: the bands take off nothing");
    }
    {   // changes no longer step from one sample to the next (the corner before the fix is about 0.01 to 0.3 in these)
        struct T { const char* n; Set a, b; double most; };
        const Set none = [] (V&) {};
        const T ts[] = {
            { "a high shelf 0 to +12 dB", none, [] (V& v) { v[pG (5)] = 12; }, 0.05 },
            { "a low shelf -18 to +18 dB", [] (V& v) { v[pG (0)] = -18; }, [] (V& v) { v[pG (0)] = 18; }, 5.0e-4 },
            { "a bell from 100 Hz to 2 kHz", [] (V& v) { v[pG (1)] = 12; v[pF (1)] = 100; }, [] (V& v) { v[pF (1)] = 2000; }, 2.0e-3 },
            { "High Pass off", [] (V& v) { v[pHP] = 300; }, [] (V& v) { v[pHP] = 20; }, 0.003 },
            { "High Pass on", none, [] (V& v) { v[pHP] = 300; }, 0.003 },
            { "Low Pass on", none, [] (V& v) { v[pLP] = 2000; }, 0.04 },
            { "a node from a cut to a bell", [] (V& v) { v[pF (1)] = 250; v[pType (1)] = tLowCut; }, [] (V& v) { v[pType (1)] = tBell; }, 0.003 },
            { "EQ on Side", [] (V& v) { v[pG (0)] = 12; }, [] (V& v) { v[pEqMode] = 2; }, 0.003 },
            { "the Order", [] (V& v) { v[pCompOn] = 1; v[pG (0)] = 12; v[pCompThresh] = -40; v[pRatio] = 8; }, [] (V& v) { v[pOrder] = 1; }, 0.003 },
            { "the compressor on", [] (V& v) { v[pMakeup] = 12; }, [] (V& v) { v[pCompOn] = 1; }, 0.004 },
            { "4 bands", [] (V& v) { v[pCompOn] = 1; }, [] (V& v) { v[pMbMode] = 2; }, 0.003 },
            { "a band's Solo", [] (V& v) { v[pCompOn] = 1; v[pMbMode] = 2; }, [] (V& v) { v[pMbSolo] = 1; }, 0.003 },
            { "a band's Gain", [] (V& v) { v[pCompOn] = 1; v[pMbMode] = 2; }, [] (V& v) { v[pMbB (0, 4)] = 12; }, 0.004 },
            { "a crossover", [] (V& v) { v[pCompOn] = 1; v[pMbMode] = 2; v[pMbB (0, 4)] = -12; }, [] (V& v) { v[pMbX0] = 600; }, 1.0e-3 },
            { "Listen", [] (V& v) { v[pCompOn] = 1; v[pTilt] = -6; }, [] (V& v) { v[pListen] = 1; }, 0.003 },
            { "a pair Off", [] (V& v) { v[pG (0)] = 12; v[pOutput] = -6; }, [] (V& v) { v[pChOn0] = 0; }, 0.003 },
        };
        for (const auto& t : ts) { const double c = corner (t.a, t.b); char s[160]; std::snprintf (s, sizeof s, "no click: %s (%.6f, at most %.4f)", t.n, c, t.most); check (c < t.most, s); }
    }
    {   // after a dip and glides the sound is exactly what a new engine set that way gives
        V v = defs(); v[pCompOn] = 0; auto a = make (v); v[pG (1)] = 6; v[pF (1)] = 400; v[pType (4)] = tNotch; v[pHP] = 80; auto b = make (v); double d = 0; std::mt19937 r (3); std::normal_distribution<double> g (0, 0.1);
        for (int i = 0; i < 96000; ++i) { if (i == 5000) a->setParams (v.data()); const double in[2] = { g (r), g (r) }; double p[8]; a->processMulti (in, 2, o); b->processMulti (in, 2, p); if (i > 72000) d = std::max (d, std::abs (o[0] - p[0])); }
        check (d < 1.0e-9, "changed while playing or set from the start: the same sound");
    }
    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
