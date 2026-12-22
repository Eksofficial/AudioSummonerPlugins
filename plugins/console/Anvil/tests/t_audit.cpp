// Anvil audit test (2026-12-22): one check or more for every fault found, and the figures the audit relied on.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Anvil/Source plugins/console/Anvil/tests/t_audit.cpp
#include "AnvilDsp.h"
#include <chrono>
#include <cstdio>
#include <memory>
#include <random>
#include <vector>
using namespace anv;
typedef std::vector<float> Vals; typedef std::vector<double> Sig;
static int fails = 0, total = 0;
static void check (bool ok, const char* w) { ++total; std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static Vals defaults() { Vals v ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def; return v; }
static Vals with (Vals v, std::initializer_list<std::pair<int, float>> s) { for (auto& p : s) v[(size_t) p.first] = p.second; return v; }
static Vals all4 (Vals v, int first, float x) { for (int i = 0; i < 4; ++i) v[(size_t) (first + i)] = x; return v; }
static double hit (int i, double sr, double every = 0.25) { const double t = std::fmod (i / sr, every); return 0.6 * std::sin (6.283185307179586 * 60.0 * t) * std::exp (-t * 20.0) + 0.3 * std::sin (6.283185307179586 * 2500.0 * t) * std::exp (-t * 60.0); }
static double rms (const Sig& x, size_t a, size_t b) { double e = 0; for (size_t i = a; i < b; ++i) e += x[i] * x[i]; return std::sqrt (e / (double) (b - a)); }

// the roughness (largest third difference) of a steady tone round a switch from a to b, against the same with no switch
static double rough (const Vals& a, const Vals& b, int n, int c, double f, bool sw)
{
    auto d = std::make_unique<Dsp>(); d->prepare (48000.0); const int T = 33637; double p[3] = {}, in[8], o[8], w = 0.0;
    for (int i = 0; i < 44000; ++i)
    {
        if (i % 64 == 0) d->setParams ((sw && i >= T ? b : a).data());
        for (int k = 0; k < 8; ++k) in[k] = 0.4 * std::sin (6.283185307179586 * f * i / 48000.0) * (k == 1 ? 0.6 : 1.0);
        d->processMulti (in, n, o); const double y = o[c];
        if (i > T - 200) w = std::max (w, std::abs (y - 3.0 * p[0] + 3.0 * p[1] - p[2]));
        p[2] = p[1]; p[1] = p[0]; p[0] = y;
    }
    return w;
}
static void click (const char* name, const Vals& a, const Vals& b, double limit, int n = 2, int c = 0, double f = 300.0)
{
    const double still = std::max (rough (a, b, n, c, f, false), rough (b, a, n, c, f, false)), sw = std::max (rough (a, b, n, c, f, true), rough (b, a, n, c, f, true));
    char s[160]; std::snprintf (s, sizeof s, "no click: %s (roughness %.5f at a switch, %.5f with none)", name, sw, still); check (sw < limit, s);
}

int main()
{
    char s[220];
    {   // 1. the curve tables are ready before the audio thread needs them (first: they are filled once per process)
        auto d = std::make_unique<Dsp>(); d->prepare (48000.0); auto v = all4 (defaults(), pDrv0, 40); d->setParams (v.data());
        double in[2] = { 0.1, 0.1 }, o[8]; const auto t0 = std::chrono::steady_clock::now();
        d->processMulti (in, 2, o);
        const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
        std::snprintf (s, sizeof s, "the first driven sample takes %.3f ms", ms); check (ms < 3.0, s);
    }
    {   // 2. a mono track plays on both sides
        auto d = std::make_unique<Dsp>(); d->prepare (48000.0); auto v = all4 (defaults(), pDrv0, 30); d->setParams (v.data()); double o[8], e = 0, diff = 0;
        for (int i = 0; i < 9600; ++i) { const double x = hit (i, 48000.0); d->processMulti (&x, 1, o); e += o[0] * o[0]; diff = std::max (diff, std::abs (o[0] - o[1])); }
        check (e > 1.0 && diff == 0.0, "one channel in: the left and the right are the same");
    }
    {   // 3. Busy Mix counts the hits whatever the other channels do
        auto rate = [] (int n, int mode, float st)
        {
            auto d = std::make_unique<Dsp>(); d->prepare (48000.0); auto v = with (defaults(), { { pBusy, 100 }, { pStMode, st } }); d->setParams (v.data()); double in[8] = {}, o[8];
            for (int i = 0; i < 144000; ++i) { const double x = hit (i, 48000.0); in[0] = mode == 2 ? 0.0 : x; in[1] = mode == 1 ? 0.0 : x; d->processMulti (in, n, o); }
            Dsp::View w; d->fillView (w); return (double) w.rate;
        };
        const double st = rate (2, 0, 0), bin = rate (8, 0, 0), l = rate (2, 1, 0), ms = rate (2, 0, 2);
        std::snprintf (s, sizeof s, "hits counted: stereo %.2f, stereo as 7.1 (monitor key) %.2f, left only %.2f, mono sound in Mid / Side %.2f", st, bin, l, ms);
        check (st > 3.0 && std::abs (bin - st) < 0.3 && std::abs (l - st) < 0.3 && std::abs (ms - st) < 0.3, s);
    }
    {   // 4. the first hit of a render gets the Intensity like the later ones
        auto d = std::make_unique<Dsp>(); d->prepare (48000.0); auto v = with (all4 (all4 (all4 (all4 (defaults(), pIgL0, -100), pIgA0, 0), pIgS0, 0), pIgD0, 0), { { pIntens, 100 }, { pCeiling, 0 } }); d->setParams (v.data()); Sig y; double o[8];
        for (int i = 0; i < 72000; ++i) { const double x = hit (i, 48000.0, 0.5); const double in[2] = { x, x }; d->processMulti (in, 2, o); y.push_back (o[0]); }
        const double g = 20.0 * std::log10 (rms (y, 0, 2400) / rms (y, 48000, 50400)); std::snprintf (s, sizeof s, "Intensity 100: the first hit against the third, %.2f dB", g); check (std::abs (g) < 0.2, s);
    }
    {   // 5. reset() gives the same render, bit for bit
        bool same = true;
        for (int pr : { 1, 11, 31, 34, 47 })
        {
            auto d = std::make_unique<Dsp>(); d->prepare (48000.0); auto v = sk::presetValues (presets()[(size_t) pr], kParams, kNumParams); Sig y[2];
            for (int q = 0; q < 2; ++q) { double o[8]; for (int i = 0; i < 30000; ++i) { if (i % 512 == 0) d->setParams (v.data()); const double in[2] = { hit (i, 48000.0), 0.7 * hit (i, 48000.0) }; d->processMulti (in, 2, o); y[q].push_back (o[0]); y[q].push_back (o[1]); } d->reset(); }
            if (y[0] != y[1]) same = false;
        }
        check (same, "a reset gives the same render, bit for bit (5 presets)");
    }
    {   // 6. one wild sample does not silence the plugin
        double worst = 0.0;
        for (double bad : { 1.0e30, -3.0e38, (double) NAN, (double) INFINITY })
        {
            Sig y[2]; auto v = with (all4 (defaults(), pDrv0, 30), { { pAtk0, 50 }, { pSus1, 50 } });
            for (int q = 0; q < 2; ++q) { auto d = std::make_unique<Dsp>(); d->prepare (48000.0); d->setParams (v.data()); double o[8]; for (int i = 0; i < 144000; ++i) { double x = hit (i, 48000.0); if (q && i == 5000) x = bad; const double in[2] = { x, x }; d->processMulti (in, 2, o); y[q].push_back (std::isfinite (o[0]) ? o[0] : 1.0e9); } }
            worst = std::max (worst, std::abs (20.0 * std::log10 (rms (y[1], 120000, 144000) / rms (y[0], 120000, 144000))));
        }
        std::snprintf (s, sizeof s, "2.4 s after one sample of 1e30, -3e38, NaN or infinity the level is back (within %.2f dB)", worst); check (worst < 0.5, s);
    }
    {   // 7. switches and steps
        const auto v = all4 (defaults(), pDrv0, 50), sus = all4 (v, pSus0, 100), cut = all4 (defaults(), pSus0, -100);
        click ("Oversample (Tape)", v, with (v, { { pOver, 0 } }), 0.003);
        click ("Oversample (Tube)", all4 (v, pType0, 1), with (all4 (v, pType0, 1), { { pOver, 0 } }), 0.003);
        click ("Saturator Place, Sustain +100", sus, with (sus, { { pSatPos, 0 } }), 0.08);
        click ("Saturator Place, no Drive", cut, with (cut, { { pSatPos, 0 } }), 0.003);
        click ("Delta Listen", defaults(), with (defaults(), { { pDelta, 1 } }), 0.003);
        click ("Shape the LFE", v, with (v, { { pLfe, 1 } }), 0.004, 6, 3, 60.0);
        click ("Depth on a driven band", v, all4 (v, pDepth0, 20), 0.003);
        click ("Centre Amount", v, with (v, { { pCentre, 10 } }), 0.003, 6, 2);
        click ("Rear Amount", v, with (v, { { pRear, 10 } }), 0.003, 6, 4);
        click ("Hit Sat", v, with (v, { { pHitSat, 60 } }), 0.003);
        click ("Crossover 1", with (defaults(), { { pX1, 60 } }), with (defaults(), { { pX1, 400 } }), 0.006);
        click ("Crossover 2", with (defaults(), { { pX2, 250 } }), with (defaults(), { { pX2, 2500 } }), 0.006);
        click ("a saturator type with Oversample off", with (v, { { pOver, 0 } }), all4 (with (v, { { pOver, 0 } }), pType0, 5), 0.05);     // Fuzz without oversampling is 0.040 by itself
    }
    {   // 8. AUTO PLACE hears a 5.1 track whose sound is in the centre
        auto d = std::make_unique<Dsp>(); d->prepare (48000.0); auto v = defaults(); d->setParams (v.data()); d->command (Dsp::cmdAnalyse); double in[6] = {}, o[8];
        for (int i = 0; i < 96000; ++i) { in[2] = hit (i, 48000.0); d->processMulti (in, 6, o); }
        Dsp::View w; d->fillView (w); check (w.anaSec > 0.3 && Dsp::autoPlace (w.spec.data()).ok, "AUTO PLACE hears the centre of a 5.1 track");
    }
    {   // 9. the latency is what is reported (the untouched LFE), and nothing set is flat, at every rate
        bool ok = true; double worst = 0.0;
        for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
        {
            auto d = std::make_unique<Dsp>(); d->prepare (sr); auto v = with (defaults(), { { pCeiling, 0 } }); d->setParams (v.data()); double in[6] = {}, o[8]; Sig y; int at = -1; double pk = 0;
            const int N = 32768; for (int i = 0; i < N; ++i) { in[0] = in[3] = i == 0 ? 0.5 : 0.0; d->processMulti (in, 6, o); y.push_back (o[0]); if (std::abs (o[3]) > pk) { pk = std::abs (o[3]); at = i; } }
            if (at != d->getLatencySamples() || std::abs (pk - 0.5) > 1e-12) ok = false;
            for (double f = 30.0; f < std::min (20000.0, sr * 0.45); f *= 1.15) { double re = 0, im = 0; for (int i = 0; i < N; ++i) { re += y[(size_t) i] * std::cos (6.283185307179586 * f * i / sr); im += y[(size_t) i] * std::sin (6.283185307179586 * f * i / sr); } worst = std::max (worst, std::abs (20.0 * std::log10 (2.0 * std::sqrt (re * re + im * im)))); }
        }
        std::snprintf (s, sizeof s, "the reported latency is exact and nothing set is flat within %.4f dB at 44.1 to 192 kHz", worst); check (ok && worst < 0.01, s);
    }
    {   // 10. the same shaping at every sample rate, and extremes stay finite and under the ceiling
        double lo = 99, hi = -99;
        for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
        {
            auto d = std::make_unique<Dsp>(); d->prepare (sr); auto v = with (all4 (all4 (defaults(), pAtk0, 60), pSus0, -40), { { pCeiling, 0 }, { pOutput, -12 } }); d->setParams (v.data()); Sig y; double o[8];
            for (int i = 0; i < (int) sr; ++i) { const double in[2] = { hit (i, sr), hit (i, sr) }; d->processMulti (in, 2, o); y.push_back (o[0]); }
            const double l = 20.0 * std::log10 (rms (y, y.size() / 2, y.size())); lo = std::min (lo, l); hi = std::max (hi, l);
        }
        std::snprintf (s, sizeof s, "the same level at 44.1, 48, 96 and 192 kHz (%.2f dB apart)", hi - lo); check (hi - lo < 0.15, s);
        std::mt19937 rng (11); std::uniform_real_distribution<double> u (0.0, 1.0); bool ok = true; double pk = 0.0; const int chans[4] = { 1, 2, 6, 8 };
        for (int t = 0; t < 60; ++t)
        {
            auto d = std::make_unique<Dsp>(); const double sr = t % 3 == 0 ? 44100.0 : (t % 3 == 1 ? 96000.0 : 192000.0); d->prepare (sr); auto v = defaults(); double in[8], o[8]; const int n = chans[t % 4];
            for (int i = 0; i < 6000; ++i)
            {
                if (i % 377 == 0) { for (int k = 0; k < kNumParams; ++k) { const auto& q = kParams[k]; const double r = u (rng); v[(size_t) k] = q.kind ? (float) (int) (r * (q.hi + 0.999)) : (float) (r < 0.3 ? q.lo : (r > 0.7 ? q.hi : q.lo + (q.hi - q.lo) * u (rng))); } v[pCeiling] = -1.0f; d->setParams (v.data()); if (t % 7 == 0) d->command (1 + i % 2); }
                for (auto& x : in) x = 2.0 * u (rng) - 1.0;
                d->processMulti (in, n, o); for (int k = 0; k < 8; ++k) { if (! std::isfinite (o[k]) || (k >= std::max (2, n) && o[k] != 0.0)) ok = false; pk = std::max (pk, std::abs (o[k])); }
            }
        }
        std::snprintf (s, sizeof s, "60 random runs of extreme settings: finite, spare channels silent, peak %.4f under the -1 dB ceiling", pk); check (ok && pk <= 0.8913, s);
    }
    {   // 11. AUTO PLACE always answers inside the dials; presets hold only real values
        std::mt19937 rng (4); std::uniform_real_distribution<float> u (-9.0f, 0.0f); bool ok = true;
        for (int t = 0; t < 20000; ++t) { float e[Dsp::kSpecN]; for (auto& x : e) x = std::pow (10.0f, u (rng) * (float) (t % 4)); const auto p = Dsp::autoPlace (e); for (int j = 0; j < 3; ++j) if (! (p.x[j] >= kParams[pX1 + j].lo && p.x[j] <= kParams[pX1 + j].hi)) ok = false; if (p.x[1] < p.x[0] * 1.24f || p.x[2] < p.x[1] * 1.24f) ok = false; }
        check (ok, "AUTO PLACE: 20000 random spectra, always in range and in order");
        ok = std::string (presetGroups()).size() == presets().size();
        for (auto& p : presets()) for (auto& kv : p.values) { const auto& q = kParams[kv.first]; if (kv.first < 0 || kv.first >= kNumParams || kv.second < q.lo || kv.second > q.hi || (q.kind && kv.second != std::floor (kv.second))) { ok = false; std::printf ("  %s: %s = %g\n", p.name, q.name, kv.second); } }
        check (ok, "every preset value is in range, one group letter each");
    }
    std::printf ("\n%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}
