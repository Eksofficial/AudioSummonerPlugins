// Anvil 1.21.0: Drive All, the colour types (Iron, Velvet, Halo), the speaker readings and the grown type list. Synthetic sound only (nothing here is heard).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Anvil/Source plugins/console/Anvil/tests/t_colour.cpp
#include "AnvilDsp.h"
#include <complex>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <vector>
using namespace anv;
typedef std::vector<float> Vals; typedef std::vector<double> Sig;
static int fails = 0, total = 0; static const double P2 = 6.283185307179586;
static void check (bool ok, const std::string& w) { ++total; std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w.c_str()); if (! ok) ++fails; }
static std::string f (const char* s, double a, double b = 0.0, double c = 0.0) { char t[240]; std::snprintf (t, sizeof t, s, a, b, c); return t; }
static Vals defaults() { Vals v ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def; return v; }
static Vals all4 (Vals v, int first, float x) { for (int i = 0; i < 4; ++i) v[(size_t) (first + i)] = x; return v; }
static Vals with (Vals v, int i, float x) { v[(size_t) i] = x; return v; }
static double db (double x) { return 20.0 * std::log10 (std::max (x, 1.0e-12)); }
static double rms (const Sig& x, size_t a = 0) { double e = 0; for (size_t i = a; i < x.size(); ++i) e += x[i] * x[i]; return std::sqrt (e / (double) (x.size() - a)); }
static double peak (const Sig& x, size_t a, size_t b) { double m = 0; for (size_t i = a; i < b && i < x.size(); ++i) m = std::max (m, std::abs (x[i])); return m; }
static double loopAt (size_t i, double sr) { const double t = std::fmod (i / sr, 0.25); static unsigned s = 7; if (i == 0) s = 7; s = s * 1664525u + 1013904223u; const double nz = (s >> 9) / 4194304.0 - 1.0; return 0.35 * std::sin (P2 * 58.0 * t) * std::exp (-t * 10.0) + 0.2 * nz * std::exp (-t * 30.0) + 0.1 * std::sin (P2 * 190.0 * t) * std::exp (-t * 14.0); }
static Sig loop (double sr, double sec) { Sig x ((size_t) (sr * sec)); for (size_t i = 0; i < x.size(); ++i) x[i] = loopAt (i, sr); return x; }
static Sig chord (double sr, double sec, double g) { Sig x ((size_t) (sr * sec)); for (size_t i = 0; i < x.size(); ++i) { const double t = i / sr; for (double q : { 110.0, 164.8, 220.0, 277.2 }) for (int h = 1; h < 12; ++h) x[i] += g * 0.03 / h * std::sin (P2 * q * h * t + h * h + q); } return x; }
static Sig run (const Vals& v, const Sig& x, double sr = 48000.0, int n = 2, int ch = 0)
{
    auto d = std::make_unique<Dsp>(); d->setLimiter (false); d->prepare (sr); d->setParams (v.data()); Sig y (x.size()); double in[8], o[8];
    for (size_t i = 0; i < x.size(); ++i) { for (double& q : in) q = x[i]; d->processMulti (in, n, o); y[i] = o[ch]; }
    return y;
}
static double part (const Sig& y, double hz, double sr) { const size_t a = y.size() / 2, n = y.size() - a; std::complex<double> s = 0; double w = 0; for (size_t i = 0; i < n; ++i) { const double h = 0.5 - 0.5 * std::cos (P2 * i / n); s += y[a + i] * h * std::polar (1.0, -P2 * hz * (double) (a + i) / sr); w += h; } return 2.0 * std::abs (s) / w; }
static Sig tone (double sr, double sec, double hz, double a) { Sig x ((size_t) (sr * sec)); for (size_t i = 0; i < x.size(); ++i) x[i] = a * std::sin (P2 * hz * i / sr); return x; }
// roughness (largest third difference) round a switch
static double rough (const Vals& a, const Vals& b, bool sw)
{
    auto d = std::make_unique<Dsp>(); d->setLimiter (false); d->prepare (48000.0); double p[3] = {}, in[8] = {}, o[8], w = 0.0; const int T = 12637;
    for (int i = 0; i < 15000; ++i)
    {
        if (i % 64 == 0) d->setParams ((sw && i >= T ? b : a).data());
        in[0] = 0.3 * std::sin (P2 * 300.0 * i / 48000.0); in[1] = 0.5 * in[0]; d->processMulti (in, 2, o);
        if (i > T - 200) w = std::max (w, std::abs (o[0] - 3.0 * p[0] + 3.0 * p[1] - p[2]));
        p[2] = p[1]; p[1] = p[0]; p[0] = o[0];
    }
    return w;
}
static void noClick (const char* what, const Vals& a, const Vals& b)
{
    const double still = std::max (rough (a, a, false), rough (b, b, false)), sw = std::max (rough (a, b, true), rough (b, a, true));
    check (sw < still * 1.5 + 0.004, std::string ("no click: ") + what + f (" (%.5f at the switch, %.5f with none)", sw, still));
}

int main()
{
    const Sig L = loop (48000.0, 2.0), C = chord (48000.0, 2.0, 1.0), q = chord (48000.0, 2.0, 0.1);
    // 1. the grown list: old lanes keep their types, new ones have a window, the index is plain
    {
        bool old = true, back = true, wide = true; int moved = 0, all = 0;
        for (int i = 0; i < 6; ++i) old = old && sk::grownIndex (6, 9, i / 5.0) == i && sk::grownPlace (6, i) == i / 5.0;
        for (int i = 0; i < 9; ++i) back = back && sk::grownIndex (6, 9, sk::grownPlace (6, i)) == i;
        for (int k = 0; k <= 10000; ++k) { const double p = k / 10000.0; const int a = (int) (p * 5.0 + 0.5), b = sk::grownIndex (6, 9, p); ++all; if (a != b) { ++moved; wide = wide && b >= 6; } }
        for (int k = 0; k <= 10; ++k) { const int i = sk::grownIndex (6, 9, k / 10.0); back = back && i >= 0 && i < 9; }
        check (old, "an automated type from before 1.21 still picks the same type"); check (back, "every type has a place on the lane and comes back from it");
        check (wide && moved < all / 15, f ("between the old places %.1f %% of the lane is new", 100.0 * moved / all));
        check (kParams[pType2].grownFrom == 6 && kParams[pType2].numChoices == kTypes, "the four type parameters are marked as grown");
    }
    // 2. Drive All
    {
        const Vals v = defaults();
        for (int t = 0; t < kTypes; ++t)
        {
            const Vals a = all4 (v, pType0, (float) t); double w = 0.0;
            for (float al : { 30.0f, 60.0f }) for (const Sig* x : { &L, &C, &q }) w = std::max (w, std::abs (db (rms (run (with (a, pDrvAll, al), *x)) / rms (*x))));
            check (w < (t == 3 ? 2.6 : 2.0), std::string (kTypeNames[t]) + f (": Drive All 30 and 60 keep the level (furthest %.1f dB)", w));
        }
        const Vals on = with (v, pDrvAll, 100);
        auto same = [&] (const Vals& a, const Vals& b, int n = 2, int ch = 0) { const Sig x = run (a, L, 48000.0, n, ch), y = run (b, L, 48000.0, n, ch); double e = 0; for (size_t i = 0; i < x.size(); ++i) e = std::max (e, std::abs (x[i] - y[i])); return e; };
        check (same (all4 (on, pDepth0, 0), v) < 1e-9, "Depth 0: Drive All does not touch the band");
        check (same (with (on, pSatMix, 0), v) < 1e-9, "Sat Blend 0: Drive All does not touch the sound");
        check (same (with (with (on, pRear, 0), pCentre, 0), v, 8, 4) < 1e-9 && same (with (with (on, pRear, 0), pCentre, 0), v, 8, 2) < 1e-9, "Rear 0 and Centre 0: Drive All does not touch those speakers");
        check (same (with (all4 (v, pDrv0, 100), pDrvAll, 50), all4 (v, pDrv0, 100)) < 1e-9, "a band already at 100 does not change");
        auto d = std::make_unique<Dsp>(); d->prepare (48000.0); double o[8], e = 0; Sig one;
        for (int pass = 0; pass < 2; ++pass) { d->setParams (on.data()); for (size_t i = 0; i < 24000; ++i) { const double in[2] = { L[i], L[i] }; d->processMulti (in, 2, o); if (pass == 0) one.push_back (o[0]); else e = std::max (e, std::abs (o[0] - one[i])); } d->reset(); }
        check (e == 0.0, "after a reset the same sound comes out again");
        noClick ("Fuzz, Drive All 5, a band's own Drive 0 to 1", with (all4 (v, pType0, 5), pDrvAll, 5), all4 (with (all4 (v, pType0, 5), pDrvAll, 5), pDrv0, 1));
        std::printf ("     for comparison, a band's own Fuzz Drive 5 to 6: %.5f\n", rough (all4 (all4 (v, pType0, 5), pDrv0, 5), all4 (all4 (v, pType0, 5), pDrv0, 6), true));
        for (float al : { 30.0f, 60.0f, 100.0f }) for (int a = 0; a < kTypes; ++a) for (int b = a + 1; b < kTypes; ++b)
        {   // a new type for all four bands with Drive All up: no louder on the way than at either end, and no click
            const Vals x = all4 (with (v, pDrvAll, al), pType0, (float) a), y = all4 (with (v, pDrvAll, al), pType0, (float) b);
            const double still = std::max (rough (x, x, false), rough (y, y, false)), sw = std::max (rough (x, y, true), rough (y, x, true));
            if (sw > still * 1.5 + 0.006) check (false, std::string ("no click with Drive All up: ") + kTypeNames[a] + " and " + kTypeNames[b] + f (" at %.0f (%.5f, %.5f with none)", al, sw, still));
        }
        check (true, "types changed with Drive All at 30, 60 and 100 (a fault is listed above)");
        {
            double worst = 0.0, fold = 0.0; std::string who;
            for (int t = 0; t < kTypes; ++t) { Sig x (72000); for (size_t i = 48000; i < x.size(); ++i) x[i] = 0.4 * std::sin (P2 * 2000.0 * (i - 48000) / 48000.0); const Sig y = run (all4 (with (v, pDrvAll, 60), pType0, (float) t), x), z = run (v, x);
                for (size_t m = 1; m < 6; ++m) { double a = 0, b = 0; for (size_t i = 48020 + m * 48; i < 48068 + m * 48; ++i) { a += y[i] * y[i]; b += z[i] * z[i]; } const double e = 10.0 * std::log10 (a / b); if (t == 3) fold = std::min (fold, e); else if (e < worst) { worst = e; who = kTypeNames[t]; } } }
            check (worst > -3.0, f ("a hit after silence keeps its start with Drive All 60 (lowest %.1f dB, 2nd to 6th ms) ", worst) + who);
            check (fold > -4.5, f ("the same on Fold, the least even of them: %.1f dB", fold));
        }
        noClick ("Drive All 60, Linked and Dual", with (v, pDrvAll, 60), with (with (v, pDrvAll, 60), pStMode, 1));
        noClick ("Fuzz with its own Drive 1, Drive All 0 to 10", all4 (all4 (v, pType0, 5), pDrv0, 1), with (all4 (all4 (v, pType0, 5), pDrv0, 1), pDrvAll, 10));
        noClick ("Drive All 0 to 60 on Tape", v, with (v, pDrvAll, 60));
    }
    // 3. the colour types: less distortion than the curves, the level kept, no spike after silence, clean at every rate
    {
        for (int t = kColour; t < kTypes; ++t)
        {
            const Vals v = all4 (all4 (defaults(), pType0, (float) t), pDrv0, 50); const std::string nm = kTypeNames[t];
            auto thd = [] (const Vals& a) { const Sig y = run (a, tone (48000, 1.0, 400, 0.25)); double e = 0; for (int h = 2; h < 12; ++h) { const double m = part (y, 400.0 * h, 48000); e += m * m; } return 100.0 * std::sqrt (e) / part (y, 400, 48000); };
            const double mine = thd (v), tape = thd (all4 (v, pType0, 0)); check (mine < tape * 0.5, nm + f (": %.1f %% harmonics at Drive 50, Tape %.1f %%", mine, tape));
            double far = 0.0; for (float dr : { 50.0f, 100.0f }) for (const Sig* x : { &L, &C, &q }) far = std::max (far, std::abs (db (rms (run (all4 (v, pDrv0, dr), *x)) / rms (*x))));
            check (far < 2.5, nm + f (": the level stays within %.1f dB at Drive 50 and 100", far));
            Sig hat (24000); for (size_t i = 4800; i < 14400; ++i) { const double s = (i - 4800) / 48000.0; hat[i] = 0.45 * std::sin (P2 * 8000.0 * s) * std::exp (-s * 30.0); }
            const double sp = db (peak (run (all4 (v, pDrv0, 100), hat), 0, 24000) / peak (run (defaults(), hat), 0, 24000)); check (sp < 3.5, nm + f (": a hit after silence is %+.1f dB", sp));
            double al = -200.0;
            for (double sr : { 44100.0, 48000.0, 96000.0 }) for (double hz : { 5000.0, 7000.0, 9000.0 })
            {
                const Sig y = run (all4 (v, pDrv0, 100), tone (sr, 0.4, hz, 0.5), sr); const double r = part (y, hz, sr);
                for (int h = 3; h < 40; ++h) { double a = std::fmod (hz * h, sr); if (a > sr / 2) a = sr - a; bool harm = a < 60.0; for (int k = 1; k * hz < sr / 2 + 100; ++k) harm = harm || std::abs (a - k * hz) < 60.0; if (hz * h > sr / 2 && ! harm && a < 16000.0) al = std::max (al, db (part (y, a, sr) / r)); }
            }
            check (al < -50.0, nm + f (": aliases of a high tone stay under %.0f dB", al));
        }
        for (int a = 0; a < kTypes; ++a) for (int b = std::max (a + 1, kColour); b < kTypes; ++b)
        { const Vals v = all4 (defaults(), pDrv0, 60); noClick ((std::string (kTypeNames[a]) + " and " + kTypeNames[b]).c_str(), all4 (v, pType0, (float) a), all4 (v, pType0, (float) b)); }
        for (int t = kColour; t < kTypes; ++t)
        {
            const Vals v = all4 (all4 (defaults(), pType0, (float) t), pDrv0, 60);
            noClick ((std::string (kTypeNames[t]) + ", Linked and Mid / Side").c_str(), v, with (v, pStMode, 2)); noClick ((std::string (kTypeNames[t]) + ", Oversample").c_str(), v, with (v, pOver, 0)); noClick ((std::string (kTypeNames[t]) + ", Drive to 0").c_str(), v, all4 (v, pDrv0, 0));
        }
    }
    {
        const Vals v = with (with (all4 (all4 (defaults(), pType0, tIron), pIgD0, 80), pIntens, 100), pHitSat, 0); noClick ("Iron driven by the Intensity map only, Linked and Mid / Side", v, with (v, pStMode, 2));
    }
    // 4. types, drives, stereo and the switches thrown about every few milliseconds in 7.1: finite and bounded
    {
        auto d = std::make_unique<Dsp>(); d->prepare (48000.0); unsigned s = 11; auto rnd = [&] (int n) { s = s * 1664525u + 1013904223u; return (int) ((s >> 12) % (unsigned) n); }; double m = 0; bool fin = true; Vals v = defaults(); double in[8], o[8];
        for (int i = 0; i < 96000; ++i)
        {
            if (i % 200 == 0) { v[(size_t) (pType0 + rnd (4))] = (float) rnd (kTypes); v[(size_t) (pDrv0 + rnd (4))] = (float) rnd (101); if (rnd (4) == 0) v[pStMode] = (float) rnd (3); if (rnd (6) == 0) v[pOver] = (float) rnd (2); v[pDrvAll] = (float) (rnd (3) * 40); if (rnd (9) == 0) v[pLfe] = (float) rnd (2); v[pHitSat] = (float) (rnd (3) * 100 - 100); d->setParams (v.data()); }
            for (int c = 0; c < 8; ++c) in[c] = L[(size_t) (i % 90000)] * (1.0 - 0.1 * c);
            d->processMulti (in, 8, o); for (double y : o) { fin = fin && std::isfinite (y); m = std::max (m, std::abs (y)); }
        }
        check (fin && m < 1.0, f ("everything thrown about: finite, peak %.2f under the Ceiling", m));
    }
    // 5. the speaker readings
    {
        auto view = [&] (const Vals& v, int n, double g5 = 0.5) { auto d = std::make_unique<Dsp>(); d->prepare (48000.0); d->setParams (v.data()); double in[8], o[8]; for (size_t i = 0; i < L.size(); ++i) { for (int c = 0; c < 8; ++c) in[c] = L[i] * (c == 5 ? g5 : 1.0 - 0.1 * c); d->processMulti (in, n, o); } auto w = std::make_unique<Dsp::View>(); d->fillView (*w); return w; };
        for (int n : { 1, 2, 6, 8 }) for (float st : { 0.0f, 2.0f })
        { const auto w = view (with (defaults(), pStMode, st), n); double e = 0; for (int c = 0; c < n; ++c) { const size_t k = (size_t) c; e = std::max ({ e, std::abs (db (w->spkOut[k] / std::max (1e-9f, w->spkIn[k]))), (double) std::abs (w->spkHit[k]), (double) std::abs (w->spkBody[k]), (double) w->spkSat[k] }); } check (e < 0.02, f ("nothing set, %.0f channels, stereo mode %.0f: no speaker reads a change (%.4f)", n, st, e)); }
        const auto a = view (with (with (all4 (defaults(), pAtk0, 80), pRear, 50), pCentre, 0), 8);
        check (a->spkHit[0] > 3.0f && std::abs (a->spkHit[2]) < 0.05f && a->spkHit[4] > 1.0f && a->spkHit[4] < a->spkHit[0] - 1.0f, f ("Attack 80, Centre 0, Rear 50: HIT reads L %+.1f, C %+.1f, Ls %+.1f", a->spkHit[0], a->spkHit[2], a->spkHit[4]));
        check (! a->spkShaped[3] && std::abs (a->spkHit[3]) < 0.01f, "the LFE is marked as not shaped until it is");
        const auto b = view (all4 (defaults(), pSus0, -100), 2); check (b->spkBody[0] < -5.0f && b->spkBody[0] < b->spkHit[0] - 3.0f, f ("Sustain -100: BODY reads %+.1f, HIT %+.1f", b->spkBody[0], b->spkHit[0]));
        const auto c = view (all4 (defaults(), pDrv0, 70), 2), e = view (defaults(), 2); check (c->spkSat[0] > 0.02f && e->spkSat[0] == 0.0f, "SAT CHANGE moves with the Drive only");
        // the WET meter's comparison: the output against the phase-matched dry sound
        auto d = std::make_unique<Dsp>(); d->prepare (48000.0); d->setParams (defaults().data()); double o[8], w = 0; for (size_t i = 0; i < L.size(); ++i) { const double in[2] = { L[i], L[i] }; d->processMulti (in, 2, o); w = std::max (w, std::abs (o[0] - d->meterDry (0))); }
        check (w < 1e-4, f ("nothing set: the WET meter reads %.0f dBFS", db (w)));
    }
    std::printf ("\n%d checks, %d failed\n", total, fails); return fails ? 1 : 0;
}
