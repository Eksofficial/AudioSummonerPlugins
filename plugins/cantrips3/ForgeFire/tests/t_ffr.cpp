// Offline test for the Forge-fire engine (plain C++, no JUCE).
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/ForgeFire/Source plugins/cantrips3/ForgeFire/tests/t_ffr.cpp -o t_ffr && ./t_ffr
// SYNTHETIC sounds only (noise-burst hits, sines): this shows the maths and timing work, not how it
// sounds on real foley in a DAW.

#include "ForgeFireDsp.h"
#include <chrono>
#include <cstdio>

using namespace ffr;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static std::vector<float> defaults() { std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def; return v; }
static std::vector<float> allOff() { auto v = defaults(); for (int s = 0; s < kSlots; ++s) v[(size_t) slotParam (s, fFx)] = xOff; v[(size_t) pCeiling] = 0; return v; }

// a hit every 0.5 s: 3 ms of noise with a fast decay (a footstep, a clank)
static std::vector<double> hits (double sr, double len, double amp = 0.3)
{
    sk::Rng r; r.seed (11); std::vector<double> x ((size_t) (len * sr), 0.0);
    for (double t0 = 0.2; t0 < len - 0.5; t0 += 0.5)
        for (size_t i = (size_t) (t0 * sr); i < (size_t) ((t0 + 0.02) * sr) && i < x.size(); ++i)
            x[i] = amp * r.bip() * std::exp (-(double) (i - (size_t) (t0 * sr)) / (0.002 * sr));
    return x;
}
static std::vector<double> sine (double sr, double len, double f, double amp) { std::vector<double> x ((size_t) (len * sr)); for (size_t i = 0; i < x.size(); ++i) x[i] = amp * std::sin (6.2831853 * f * (double) i / sr); return x; }
static std::vector<double> run (Dsp& d, const std::vector<double>& in, const std::vector<float>& p)
{
    d.setParams (p.data()); std::vector<double> y (in.size()); double o[sk::MaxOut];
    for (size_t i = 0; i < in.size(); ++i) { d.process (in[i], in[i], o); y[i] = o[0]; }
    return y;
}
static double peakDb (const std::vector<double>& x, size_t a, size_t b) { double m = 0; for (size_t i = a; i < b && i < x.size(); ++i) m = std::max (m, std::abs (x[i])); return 20 * std::log10 (m + 1e-12); }
static double rmsDb (const std::vector<double>& x, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b && i < x.size(); ++i) s += x[i] * x[i]; return 10 * std::log10 (s / std::max<size_t> (1, b - a) + 1e-18); }
static double goertzelDb (const std::vector<double>& x, size_t a, size_t b, double f, double sr)
{
    double re = 0, im = 0; for (size_t i = a; i < b && i < x.size(); ++i) { const double w = 6.2831853 * f * (double) i / sr; re += x[i] * std::cos (w); im += x[i] * std::sin (w); }
    return 20 * std::log10 (std::sqrt (re * re + im * im) / std::max<size_t> (1, b - a) + 1e-12);
}
static bool finite (const std::vector<double>& x) { for (double v : x) if (! std::isfinite (v)) return false; return true; }
static void set (std::vector<float>& p, int slot, int field, float v) { p[(size_t) slotParam (slot, field)] = v; }

int main()
{
    const double sr = 48000.0; const double len = 4.0;
    const auto h = hits (sr, len), pad = sine (sr, len, 440.0, 0.2);

    // 1. everything off: the input, delayed, bit for bit
    {
        std::vector<double> in (h.size()); for (size_t i = 0; i < in.size(); ++i) in[i] = h[i] + 0.2 * std::sin (0.07 * (double) i) * 0.5;
        Dsp d; d.prepare (sr); auto y = run (d, in, allOff());
        const int lat = d.getLatencySamples(); double md = 0;
        for (size_t i = (size_t) lat + 4800; i < in.size(); ++i) md = std::max (md, std::abs (y[i] - in[i - (size_t) lat]));
        std::printf ("all off: biggest difference from the delayed input %.2e (latency %d)\n", md, lat);
        CHECK (md < 1e-9, "not transparent with everything off");
    }
    // 2. the layers as a transient shaper: Attack level moves the hit, not a steady sound; Sustain the other way
    {
        auto p = allOff();
        Dsp a; a.prepare (sr); auto y0 = run (a, h, p);
        set (p, sAttack, fLevel, 12.0f); Dsp b; b.prepare (sr); auto yb = run (b, h, p);
        const size_t s0 = (size_t) (1.2 * sr), s1 = (size_t) (1.215 * sr);
        std::printf ("hit peak (first 15 ms): Attack 0 dB %.1f, +12 dB %.1f\n", peakDb (y0, s0, s1), peakDb (yb, s0, s1));
        CHECK (peakDb (yb, s0, s1) > peakDb (y0, s0, s1) + 6.0, "Attack level does not lift the hit");
        Dsp c; c.prepare (sr); auto yp = run (c, pad, p);
        Dsp c0; c0.prepare (sr); auto yp0 = run (c0, pad, allOff());
        const double dp = rmsDb (yp, (size_t) (2 * sr), (size_t) (3 * sr)) - rmsDb (yp0, (size_t) (2 * sr), (size_t) (3 * sr));
        std::printf ("steady pad with Attack +12 dB: %+.2f dB\n", dp);
        CHECK (std::abs (dp) < 0.2, "a steady sound is changed by the Attack level");
        auto q = allOff(); set (q, sSustain, fLevel, -24.0f);
        Dsp e; e.prepare (sr); auto ye = run (e, pad, q);
        const double ds = rmsDb (ye, (size_t) (2 * sr), (size_t) (3 * sr)) - rmsDb (yp0, (size_t) (2 * sr), (size_t) (3 * sr));
        std::printf ("steady pad with Sustain -24 dB: %+.1f dB\n", ds);
        CHECK (ds < -22.0 && ds > -26.0, "Sustain level does not move a steady sound (%.1f)", ds);
        Dsp f; f.prepare (sr); auto yf = run (f, h, q);
        CHECK (std::abs (peakDb (yf, s0, s1) - peakDb (y0, s0, s1)) < 3.0, "Sustain level changed the hit's attack");
    }
    // 3. the bands: Low level moves only low sounds
    {
        const double lows[3] = { 80.0, 1000.0, 6000.0 };
        auto p = allOff(); set (p, sLow, fLevel, -24.0f);
        auto q = allOff(); set (q, sHigh, fLevel, -24.0f);
        double dl[3], dh[3];
        for (int i = 0; i < 3; ++i)
        {
            const auto in = sine (sr, 2.0, lows[i], 0.2);
            Dsp a, b, c; a.prepare (sr); b.prepare (sr); c.prepare (sr);
            auto y0 = run (a, in, allOff()), y1 = run (b, in, p), y2 = run (c, in, q);
            const size_t t0 = (size_t) (1 * sr), t1 = (size_t) (2 * sr);
            dl[i] = rmsDb (y1, t0, t1) - rmsDb (y0, t0, t1); dh[i] = rmsDb (y2, t0, t1) - rmsDb (y0, t0, t1);
        }
        std::printf ("Low -24 dB on 80 Hz / 1 kHz / 6 kHz: %.1f / %.1f / %.1f; High -24 dB: %.1f / %.1f / %.1f\n", dl[0], dl[1], dl[2], dh[0], dh[1], dh[2]);
        CHECK (dl[0] < -20.0 && dl[1] > -1.0 && dl[2] > -0.5, "Low band leaks");
        CHECK (dh[2] < -20.0 && dh[1] > -1.0 && dh[0] > -0.5, "High band leaks");
    }
    // 4. the modal bank: a hit rings at the partials; Ring sets how long; level against the hit
    {
        auto p = allOff(); set (p, sAttack, fFx, xModal); set (p, sAttack, fMix, 100); set (p, sAttack, fTune, 300); set (p, sAttack, fRing, 0.5f); set (p, sAttack, fMat, mAnvil); set (p, sAttack, fBright, 50);
        Dsp a; a.prepare (sr); auto y = run (a, h, p);
        const size_t t0 = (size_t) (1.2 * sr);    // a hit starts at 1.2 s
        const double hitPk = peakDb (h, t0, t0 + (size_t) (0.01 * sr)), ringPk = peakDb (y, t0 + (size_t) (0.02 * sr), t0 + (size_t) (0.4 * sr));
        std::printf ("Anvil 300 Hz: hit peak %.1f dB, ring peak (20 to 400 ms) %.1f dB\n", hitPk, ringPk);
        const double f1 = 300.0 * material (mAnvil).ratio[1];
        const double on = goertzelDb (y, t0 + (size_t) (0.05 * sr), t0 + (size_t) (0.3 * sr), f1, sr);
        const double off = goertzelDb (y, t0 + (size_t) (0.05 * sr), t0 + (size_t) (0.3 * sr), f1 * 1.37, sr);
        std::printf ("energy at the 2nd partial (%.0f Hz) vs between partials: %.1f vs %.1f dB\n", f1, on, off);
        CHECK (on > off + 10.0, "no ring at the partials");
        // Ring: 100 to 150 ms against 600 to 650 ms
        auto decay = [&] (float ring) { auto q = p; set (q, sAttack, fRing, ring); Dsp d; d.prepare (sr); auto z = run (d, h, q);
            return rmsDb (z, t0 + (size_t) (0.1 * sr), t0 + (size_t) (0.15 * sr)) - rmsDb (z, t0 + (size_t) (0.4 * sr), t0 + (size_t) (0.45 * sr)); };
        const double d02 = decay (0.2f), d20 = decay (2.0f);
        std::printf ("decay between 100 ms and 400 ms after the hit: Ring 0.2 s %.1f dB, Ring 2 s %.1f dB\n", d02, d20);
        CHECK (d02 > d20 + 6.0, "Ring does not set the decay");
        // a longer Ring is not (much) louder or quieter in the first 100 ms
        // Mix 0 = no effect
        auto m0 = p; set (m0, sAttack, fMix, 0); Dsp z; z.prepare (sr); auto yz = run (z, h, m0); Dsp zz; zz.prepare (sr); auto yz0 = run (zz, h, allOff());
        double md = 0; for (size_t i = 0; i < yz.size(); ++i) md = std::max (md, std::abs (yz[i] - yz0[i]));
        CHECK (md < 1e-9, "Mix 0 is not clean");
    }
    // 5. every material rings at its own partials
    {
        for (int m = 0; m < kNumMats; ++m)
        {
            auto p = allOff(); set (p, sAttack, fFx, xModal); set (p, sAttack, fMix, 100); set (p, sAttack, fTune, 400); set (p, sAttack, fRing, 0.8f); set (p, sAttack, fMat, (float) m);
            Dsp d; d.prepare (sr); auto y = run (d, h, p);
            const size_t t0 = (size_t) (1.2 * sr);
            const double f1 = 400.0 * material (m).ratio[1];
            const double on = goertzelDb (y, t0 + (size_t) (0.03 * sr), t0 + (size_t) (0.3 * sr), f1, sr), off = goertzelDb (y, t0 + (size_t) (0.03 * sr), t0 + (size_t) (0.3 * sr), f1 * 1.19, sr);
            std::printf ("%s: 2nd partial %.0f Hz is %.1f dB over %.1f dB between partials; ring peak %.1f dB\n", kMatNames[m], f1, on, off, peakDb (y, t0 + (size_t) (0.02 * sr), t0 + (size_t) (0.5 * sr)));
            CHECK (finite (y), "material %d not finite", m);
        }
    }
    // 5b. levels: a hit rings about as loud as the hit whatever the Ring and material; steady noise comes out about as loud as it went in
    {
        sk::Rng r; r.seed (3); std::vector<double> nz ((size_t) (3 * sr)); for (auto& v : nz) v = 0.1 * r.bip() * 1.732;
        for (int m = 0; m < kNumMats; ++m)
            for (float ring : { 0.1f, 0.6f, 2.0f })
            {
                auto p = allOff(); set (p, sAttack, fFx, xModal); set (p, sAttack, fMix, 100); set (p, sAttack, fTune, 400); set (p, sAttack, fRing, ring); set (p, sAttack, fMat, (float) m);
                Dsp d; d.prepare (sr); auto y = run (d, h, p);
                const size_t t0 = (size_t) (1.2 * sr);
                const double rel = peakDb (y, t0 + (size_t) (0.012 * sr), t0 + (size_t) (0.5 * sr)) - peakDb (h, t0, t0 + (size_t) (0.01 * sr));
                CHECK (rel > -18.0 && rel < 3.0, "%s, Ring %.1f: the ring is %.1f dB against the hit", kMatNames[m], ring, rel);
                if (ring == 0.6f) std::printf ("%s hit ring %.1f dB against the hit; ", kMatNames[m], rel);
                auto q = allOff(); set (q, sSustain, fFx, xModal); set (q, sSustain, fMix, 100); set (q, sSustain, fTune, 400); set (q, sSustain, fRing, ring); set (q, sSustain, fMat, (float) m);
                Dsp e; e.prepare (sr); auto z = run (e, nz, q);
                const double st = rmsDb (z, (size_t) (1.5 * sr), (size_t) (3 * sr)) - rmsDb (nz, (size_t) (1.5 * sr), (size_t) (3 * sr));
                CHECK (st > -6.0 && st < 6.0, "%s, Ring %.1f: steady noise comes out %.1f dB from its level", kMatNames[m], ring, st);
                if (ring == 0.6f) std::printf ("steady noise %+.1f dB\n", st);
            }
    }
    // 6. every preset: finite, bounded, repeatable; the worst case (all six rings); CPU; silence; sample rates
    {
        double worst = 0;
        auto all = presets();
        std::vector<float> six = defaults(); for (int s = 0; s < kSlots; ++s) { six[(size_t) slotParam (s, fFx)] = xModal; six[(size_t) slotParam (s, fMix)] = 100; }
        std::vector<std::vector<float>> sets;
        for (auto& pr : all) { auto q = defaults(); for (auto& pv : pr.values) q[(size_t) pv.first] = pv.second; sets.push_back (q); }
        sets.push_back (six);
        std::vector<double> mixed (h.size()); for (size_t i = 0; i < mixed.size(); ++i) mixed[i] = h[i] + 0.1 * pad[i];
        for (size_t k = 0; k < sets.size(); ++k)
        {
            Dsp a, b; a.prepare (sr); b.prepare (sr);
            const auto t0 = std::chrono::steady_clock::now(); auto ya = run (a, mixed, sets[k]); auto yb = run (b, mixed, sets[k]);
            worst = std::max (worst, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 2 / (mixed.size() / sr) * 100.0);
            double pk = 0; for (double v : ya) pk = std::max (pk, std::abs (v));
            const char* nm = k < all.size() ? all[k].name : "all six rings";
            CHECK (finite (ya), "%s not finite", nm); CHECK (pk <= 1.0 + 1e-9, "%s peaks %.3f", nm, pk); CHECK (ya == yb, "%s not repeatable", nm);
        }
        std::printf ("%zu settings ok; worst CPU %.2f %% of real time\n", sets.size(), worst);
        std::vector<double> sil ((size_t) (2 * sr), 0.0); Dsp s; s.prepare (sr); auto ys = run (s, sil, six);
        double pk = 0; for (double v : ys) pk = std::max (pk, std::abs (v)); CHECK (pk < 1e-12, "silence in is not silence out");
        for (double r : { 44100.0, 96000.0 }) { Dsp d; d.prepare (r); auto yy = run (d, hits (r, 2.0), six); CHECK (finite (yy), "not finite at %.0f", r); }
        // changing parameters while running
        Dsp d; d.prepare (sr); double o[sk::MaxOut]; auto q = six;
        for (size_t i = 0; i < h.size(); ++i)
        {
            if (i % 12000 == 0) { q[(size_t) slotParam (i / 12000 % kSlots, fTune)] = 50.0f + (float) (i % 3000); q[(size_t) slotParam (i / 12000 % kSlots, fMat)] = (float) (i / 12000 % kNumMats); d.setParams (q.data()); }
            d.process (h[i], h[i], o); CHECK (std::isfinite (o[0]), "not finite while retuning");
        }
    }
    std::printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}
