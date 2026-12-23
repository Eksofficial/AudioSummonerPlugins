// Loot 3.0.0: the faults of the 2026-12-23 audit, Mythic's answer, takes. Synthetic: it shows the faults are gone, not how the loot sounds.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch2/Loot/Source plugins/batch2/Loot/tests/t_v3.cpp   (-DOLD with the 2.11.0 headers first: the old numbers)
#include "LootDsp.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
using namespace lot;
static int fails = 0;
static void check (bool ok, const char* w, double v) { std::printf ("%s %s (%.4g)\n", ok ? "ok  " : "FAIL", w, v); if (! ok) ++fails; }
using Set = std::vector<std::pair<int, float>>;
struct Eng
{
    std::unique_ptr<Dsp> d = std::make_unique<Dsp>(); double sr; float p[kNumParams]; unsigned ns = 9;
    Eng (double r, const Set& s, unsigned seed = 7) : sr (r)
    {
        for (int i = 0; i < kNumParams; ++i) p[i] = kParams[i].def;
        p[pDry] = 0; for (auto& kv : s) p[kv.first] = kv.second;
        d->prepare (sr); d->setOutput (sk::OutMode::stereo, 0.0); d->setCaptureAllowed (true); d->setParams (p); d->regenerate (seed);
    }
    void run (double secs, std::vector<double>* o = nullptr, double (*in) (double) = nullptr)
    { double b[8]; for (int i = 0; i < (int) (secs * sr); ++i) { const double x = in ? in (i / sr) : 0.0; d->process (x, x, b); if (! std::isfinite (b[0])) { check (false, "finite", i / sr); return; } if (o) o->push_back (b[0]); } }
    void load (int slot, double secs, double hz)
    {
        const int cap = d->memSlotCap(), n = (int) (secs * sr);
        for (int i = 0; i < n; ++i) d->memAudio()[(size_t) (slot * cap + i)] = (float) (0.6 * std::sin (6.283185307 * hz * i / sr) * std::min (1.0, std::min (i, n - i) / (0.005 * sr)));
        d->memMeta()[(size_t) slot * 3] = (float) n; d->memMeta()[(size_t) slot * 3 + 1] = 0.6f; d->memMeta()[(size_t) slot * 3 + 2] = 1; d->memorySwapped();
    }
};
static double rms (const std::vector<double>& x, size_t a, size_t b) { double s = 0; b = std::min (b, x.size()); for (size_t i = a; i < b; ++i) s += x[i] * x[i]; return std::sqrt (s / std::max<size_t> (1, b - a)); }
static double dB (double v) { return 20 * std::log10 (std::max (v, 1e-9)); }
static double jump (const std::vector<double>& x, size_t a, size_t b) { double m = 0; for (size_t i = std::max<size_t> (2, a); i < std::min (b, x.size()); ++i) m = std::max (m, std::abs (x[i] - 2 * x[i - 1] + x[i - 2])); return m; }
static double hit (double t) { return t > 0.1 ? 0.7 * std::exp (-(t - 0.1) / 0.25) * std::sin (6.283185307 * 330 * t) : 0.0; }

int main (int argc, char** argv)   // the sample rate, or none for 48 and 96 kHz
{
    for (double sr : (argc > 1 ? std::vector<double> { std::atof (argv[1]) } : std::vector<double> { 48000.0, 96000.0 }))
    {
        std::printf ("%.0f Hz\n", sr);
        const size_t lat = (size_t) Eng (sr, {}).d->getLatencySamples();
        {   // Corrupted never swallows the first note
            const Set base = { { pKind, 6 }, { pRarity, 3 }, { pFlavour, 2 }, { pChime, 54 }, { pSparkle, 0 }, { pSub, 0 } }; int bad = 0, n = 0;
            for (float amt : { 35.0f, 70.0f, 100.0f }) for (unsigned k = 0; k < 20; ++k)
            {
                auto s = base; s.push_back ({ pFlavourAmt, amt }); Eng e (sr, s, 100 + k * 7), pure (sr, base, 100 + k * 7); pure.p[pFlavour] = 0; pure.d->setParams (pure.p);
                e.run (0.3 + 0.11 * k); std::vector<double> a, b; e.d->command (cmdPlay); e.run (0.06, &a); pure.d->command (cmdPlay); pure.run (0.06, &b);
                const size_t w = (size_t) (0.04 * sr); bad += dB (rms (a, lat, lat + w)) < dB (rms (b, lat, lat + w)) - 10; ++n;
            }
            check (bad == 0, "Corrupted: plays (of 60) whose first note is swallowed", bad);
        }
        {   // the stutter repeats itself, and every seed has its own
            int found = 0; double worst = 1;
            for (unsigned k = 1; k <= 6; ++k)
            {
                Eng e (sr, { { pKind, 1 }, { pRarity, 4 }, { pFlavour, 2 }, { pFlavourAmt, 60 }, { pSparkle, 0 } }, k); std::vector<double> a; e.d->command (cmdPlay); e.run (2.5, &a);
                const size_t L = (size_t) (int) (0.06 * sr); double best = 0;
                for (size_t i = (size_t) (0.1 * sr); i + 2 * L < a.size(); i += L / 60) { double xy = 0, xx = 1e-9, yy = 1e-9; for (size_t j = 0; j < L * 0.6; j += 7) { const double x = a[i + j], y = a[i + j + L]; xy += x * y; xx += x * x; yy += y * y; } if (xx > 1e-4) best = std::max (best, xy / std::sqrt (xx * yy)); }
                found += best > 0.995; worst = std::min (worst, best);
            }
            check (found == 6, "Corrupted: takes (of 6) with a stutter that repeats", found);
            Eng a (sr, { { pFlavour, 2 }, { pFlavourAmt, 60 }, { pSparkle, 0 }, { pSub, 0 }, { pRarity, 3 } }, 1), b (sr, { { pFlavour, 2 }, { pFlavourAmt, 60 }, { pSparkle, 0 }, { pSub, 0 }, { pRarity, 3 } }, 2);
            std::vector<double> x, y; a.d->command (cmdPlay); a.run (1.5, &x); b.d->command (cmdPlay); b.run (1.5, &y); double df = 0; for (size_t i = 0; i < x.size(); ++i) df += (x[i] - y[i]) * (x[i] - y[i]);
            check (dB (std::sqrt (df / x.size()) / rms (x, 0, x.size())) > -20, "RESEED changes it, dB of difference", dB (std::sqrt (df / x.size()) / rms (x, 0, x.size())));
        }
        {   // the thump does not click on a quick second Play (its bend stays near what the thump itself does)
            const Set s = { { pSub, 100 }, { pChime, 0 }, { pSeed, 0 }, { pSparkle, 0 }, { pShimmer, 0 }, { pRarity, 4 }, { pSpeed, 220 } }; double w = 0, fresh = 0;
            { Eng e (sr, s); std::vector<double> a; e.d->command (cmdPlay); e.run (0.05, &a); for (size_t i = 1; i < lat + 200; ++i) fresh = std::max (fresh, std::abs (a[i] - a[i - 1])); }
            for (int k = 0; k < 8; ++k) { Eng e (sr, s); std::vector<double> a; e.d->command (cmdPlay); e.run (0.1 + 0.0031 * k, &a); const size_t at = a.size() + lat; e.d->command (cmdPlay); e.run (0.05, &a); double m = 0; for (size_t i = at - 3; i < at + 3 && i < a.size(); ++i) m = std::max (m, std::abs (a[i] - a[i - 1])); w = std::max (w, m); }
            check (w < fresh + 0.05, "Thump at 100, Play again: step at the second Play over a first Play's own", w - fresh);
        }
        {   // a save (one block without the memory) in the middle of a recording
            Eng e (sr, {}); e.load (0, 0.5, 500); const auto before = e.d->memAudio(); e.d->command (cmdArm);
            double b[8]; int n = 0; bool touched = false;
            for (int i = 0; i < (int) (2.5 * sr); ++i) { const double t = i / sr; e.d->setCaptureAllowed (! (t > 0.3 && t < 0.3107)); const double x = hit (t); e.d->process (x, x, b); if (t > 0.2 && t < 0.4 && ! touched) touched = e.d->memAudio()[1000] != before[1000]; ++n; }
            const double len = e.d->memMeta()[0] / sr; Dsp::View v; e.d->fillView (v);
            check (! touched, "a save during a recording: the old sound is not written over", touched);
            check (len > 0.9 && ! v.armed, "  and the take is whole, seconds", len);
        }
        {   // a sound loaded while the loot rings
            Eng e (sr, { { pRarity, 4 }, { pShimmer, 80 } }); std::vector<double> a; e.d->command (cmdPlay); e.run (0.5, &a); const size_t at = a.size() + lat; e.load (0, 0.3, 700); e.run (0.02, &a);
            double m = 0, own = 0; for (size_t i = at - 400; i < at + 40; ++i) (i < at - 3 ? own : m) = std::max (i < at - 3 ? own : m, std::abs (a[i] - a[i - 1])); check (m < own * 1.2, "a load while it rings: the step, over the loot's own", m / own);
            check (std::abs (a[at + (size_t) (0.006 * sr)]) < 1e-4, "  and it is silent 6 ms later", std::abs (a[at + (size_t) (0.006 * sr)]));
            e.run (3.0); for (int q : { pSeed, pChime, pSparkle, pSub }) e.p[q] = 0; e.d->setParams (e.p); std::vector<double> z; e.d->command (cmdPlay); e.run (0.5, &z);
            check (dB (rms (z, 0, z.size())) < -90, "  the next Play brings back nothing of it, dB", dB (rms (z, 0, z.size())));
        }
        {   // Ancient's dust fades with the loot
            Eng e (sr, { { pKind, 0 }, { pRarity, 4 }, { pSpeed, 32 }, { pSparkle, 85 }, { pShimmer, 55 }, { pFlavour, 4 }, { pFlavourAmt, 30 } }); std::vector<double> a; e.d->command (cmdPlay); e.run (7.0, &a);
            double m = 0; for (size_t i = (size_t) (5 * sr); i < a.size(); ++i) m = std::max (m, std::abs (a[i])); check (dB (m) < -50, "Ancient Gold Hoard at 5 to 7 s: peak dB", dB (m));
        }
        {   // a long sound of your own has a voice for every note
            Eng e (sr, { { pKind, 4 }, { pRarity, 4 }, { pSpeed, 38 }, { pChime, 0 }, { pSparkle, 0 }, { pShimmer, 0 }, { pSub, 0 }, { pOutput, -24 } }); e.load (0, 1.5, 300); std::vector<double> a; e.d->command (cmdPlay); e.run (1.2, &a);
            double m = 0; for (size_t i = lat + 100; i < a.size(); ++i) m = std::max (m, std::abs (a[i] - a[i - 1])); check (m < 0.02 * 48000 / sr, "12 notes and a chord of a 1.5 s sound: biggest step (level -24 dB)", m);
        }
#ifndef OLD
        {   // PLAY repeats the take you drag out; takes differ, even without sparkles
            const Set s = { { pKind, 3 }, { pRarity, 0 }, { pSparkle, 0 }, { pSub, 0 } }; Eng e (sr, s, 5), f (sr, s, 6); std::vector<double> a, b, c; e.d->command (cmdPlay); e.run (1.5, &a); e.run (6); e.d->command (cmdPlay); e.run (1.5, &b); f.d->command (cmdPlay); f.run (1.5, &c);
            double ab = 0, ac = 0; for (size_t i = 0; i < a.size(); ++i) { ab = std::max (ab, std::abs (a[i] - b[i])); ac += (a[i] - c[i]) * (a[i] - c[i]); }
            check (ab < 1e-5, "PLAY twice: the same take, biggest difference", ab); check (dB (std::sqrt (ac / a.size()) / rms (a, 0, a.size())) > -20, "  another seed: dB of difference", dB (std::sqrt (ac / a.size()) / rms (a, 0, a.size())));
        }
        for (int kind = 0; kind < 8; ++kind)
        {   // Mythic answers; every kind, no overs
            Eng l (sr, { { pKind, (float) kind }, { pRarity, 4 } }), m (sr, { { pKind, (float) kind }, { pRarity, 5 } }); std::vector<double> a, b; l.d->command (cmdPlay); l.run (3, &a); m.d->command (cmdPlay); m.run (3, &b);
            double pk = 0; for (double v : b) pk = std::max (pk, std::abs (v)); Dsp::View v; m.d->fillView (v); const double gain = dB (rms (b, 0, b.size()) / rms (a, 0, a.size()));
            if (pk > 0.8914 || v.answers < 2 || gain < 0.8) check (false, "Mythic", gain); else std::printf ("ok   Mythic %-9s %d answers, %.1f dB over Legendary (3 s)\n", kKinds[kind], v.answers, gain);
        }
#endif
    }
    // surround: finite, sound where it belongs, silence on the channels a stereo host does not have; and the CPU of the biggest loot
    for (int m = 0; m < 3; ++m)
    {
        const double sr = argc > 1 ? std::atof (argv[1]) : 48000.0;
        Eng e (sr, { { pRarity, 5.0f }, { pKind, 1.0f }, { pFlavour, 3.0f }, { pFlavourAmt, 100.0f } });
        e.d->setOutput (m == 0 ? sk::OutMode::stereo : m == 1 ? sk::OutMode::surround51 : sk::OutMode::surround71, 0.3);
        e.d->command (cmdPlay);
        double b[8], pk[8] = {}; bool fin = true; const int n = (int) (4.0 * sr);
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < n; ++i) { for (auto& x : b) x = 9.0; e.d->process (0, 0, b); for (int c = 0; c < 8; ++c) { fin = fin && std::isfinite (b[c]); pk[c] = std::max (pk[c], std::abs (b[c])); } }
        const double cpu = 25.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        double most = 0, unused = 0; for (int c = 0; c < 8; ++c) { most = std::max (most, pk[c]); if (c >= (m == 0 ? 2 : m == 1 ? 6 : 8)) unused = std::max (unused, pk[c]); }
        std::printf ("%s  peaks", m == 0 ? "2.0" : m == 1 ? "5.1" : "7.1"); for (double x : pk) std::printf (" %.3f", x); std::printf ("   CPU %.1f %%\n", cpu);
        check (fin && most > 0.05 && most <= 0.8913 + 1e-3, "surround: finite, sounding, under the ceiling", most);
        check (unused == 0.0, "surround: unused channels silent", unused);
    }
    std::printf ("\n%d failed\n", fails); return fails ? 1 : 0;
}
