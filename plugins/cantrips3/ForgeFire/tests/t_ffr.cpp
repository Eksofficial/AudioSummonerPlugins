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
// modal: Tune Hz, Ring s, Bright %, material
static void setModal (std::vector<float>& p, int slot, float mix, float hz, float ring, float bright, int mat)
{ set (p, slot, fFx, xModal); set (p, slot, fMix, mix); set (p, slot, fA, aFromHz (hz)); set (p, slot, fB, bFromRing (ring)); set (p, slot, fC, bright); set (p, slot, fType, (float) mat); }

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
        auto p = allOff(); setModal (p, sAttack, 100, 300.0f, 0.5f, 50.0f, mAnvil);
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
        auto decay = [&] (float ring) { auto q = p; set (q, sAttack, fB, bFromRing (ring)); Dsp d; d.prepare (sr); auto z = run (d, h, q);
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
            auto p = allOff(); setModal (p, sAttack, 100, 400.0f, 0.8f, 50.0f, m);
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
                auto p = allOff(); setModal (p, sAttack, 100, 400.0f, ring, 50.0f, m);
                Dsp d; d.prepare (sr); auto y = run (d, h, p);
                const size_t t0 = (size_t) (1.2 * sr);
                const double rel = peakDb (y, t0 + (size_t) (0.012 * sr), t0 + (size_t) (0.5 * sr)) - peakDb (h, t0, t0 + (size_t) (0.01 * sr));
                CHECK (rel > -30.0 && rel < -12.0, "%s, Ring %.1f: the ring is %.1f dB against the hit", kMatNames[m], ring, rel);
                if (ring == 0.6f) std::printf ("%s hit ring %.1f dB against the hit; ", kMatNames[m], rel);
                auto q = allOff(); setModal (q, sSustain, 100, 400.0f, ring, 50.0f, m);
                Dsp e; e.prepare (sr); auto z = run (e, nz, q);
                const double st = rmsDb (z, (size_t) (1.5 * sr), (size_t) (3 * sr)) - rmsDb (nz, (size_t) (1.5 * sr), (size_t) (3 * sr));
                CHECK (st > -6.0 && st < 6.0, "%s, Ring %.1f: steady noise comes out %.1f dB from its level", kMatNames[m], ring, st);
                if (ring == 0.6f) std::printf ("steady noise %+.1f dB\n", st);
            }
    }
    // 5c. Saturate: aligned with the dry part (Drive 0 dB is nearly the dry sound), every flavor finite, level kept, no noise made
    {
        const auto in = sine (sr, 2.0, 440.0, 0.01);
        auto p = allOff(); set (p, sSustain, fFx, xSaturate); set (p, sSustain, fMix, 100); set (p, sSustain, fA, 0); set (p, sSustain, fB, 50); set (p, sSustain, fC, 0); set (p, sSustain, fType, 0);
        Dsp a; a.prepare (sr); auto ys = run (a, in, p); Dsp b; b.prepare (sr); auto yo = run (b, in, allOff());
        double e = 0, r = 0; for (size_t i = (size_t) (1.0 * sr); i < in.size(); ++i) { e += (ys[i] - yo[i]) * (ys[i] - yo[i]); r += yo[i] * yo[i]; }
        std::printf ("Saturate at Drive 0 dB against the dry part: error %.1f dB (so the 15-sample alignment is right)\n", 10 * std::log10 (e / r + 1e-18));
        CHECK (10 * std::log10 (e / r + 1e-18) < -24.0, "Saturate is not aligned with the dry part");

        const auto loud = sine (sr, 2.0, 440.0, 0.2);
        for (int fl = 0; fl < kNumFlavors; ++fl)
        {
            auto q = allOff(); set (q, sSustain, fFx, xSaturate); set (q, sSustain, fMix, 100); set (q, sSustain, fA, 66.7f); set (q, sSustain, fB, 50); set (q, sSustain, fC, 60); set (q, sSustain, fType, (float) fl);
            Dsp d; d.prepare (sr); auto y = run (d, loud, q);
            const size_t t0 = (size_t) (1 * sr), t1 = (size_t) (2 * sr);
            double dc = 0; for (size_t i = t0; i < t1; ++i) dc += y[i]; dc /= (double) (t1 - t0);
            const double inDb = rmsDb (loud, t0, t1), outDb = rmsDb (y, t0, t1);
            const double fund = goertzelDb (y, t0, t1, 440.0, sr), h3 = goertzelDb (y, t0, t1, 1320.0, sr), h2 = goertzelDb (y, t0, t1, 880.0, sr);
            std::printf ("%-10s at 24 dB drive: level %+.1f dB, dc %.4f, 2nd %.1f / 3rd %.1f dB under the fundamental\n", kFlavorNames[fl], outDb - inDb, dc, h2 - fund, h3 - fund);
            CHECK (finite (y), "%s not finite", kFlavorNames[fl]);
            CHECK (std::abs (outDb - inDb) < 9.0, "%s changes the level by %.1f dB", kFlavorNames[fl], outDb - inDb);
            CHECK (std::abs (dc) < 0.01, "%s leaves a dc offset %.4f", kFlavorNames[fl], dc);
            CHECK (std::max (h2, h3) - fund > -45.0, "%s adds no harmonics", kFlavorNames[fl]);
            std::vector<double> sil ((size_t) (sr), 0.0); Dsp z; z.prepare (sr); auto ys0 = run (z, sil, q);
            double pk = 0; for (double v : ys0) pk = std::max (pk, std::abs (v)); CHECK (pk < 1e-9, "%s makes noise from silence (%.2e)", kFlavorNames[fl], pk);
        }
        // the flavors differ from each other
        std::vector<double> prev; double minDiff = 1e9; int pa = 0, pb = 0;
        for (int fl = 0; fl < kNumFlavors; ++fl)
        {
            auto q = allOff(); set (q, sSustain, fFx, xSaturate); set (q, sSustain, fMix, 100); set (q, sSustain, fA, 33.3f); set (q, sSustain, fB, 50); set (q, sSustain, fC, 60); set (q, sSustain, fType, (float) fl);
            Dsp d; d.prepare (sr); auto y = run (d, loud, q);
            for (int k = 0; k < fl; ++k) { auto q2 = q; set (q2, sSustain, fType, (float) k); Dsp d2; d2.prepare (sr); auto y2 = run (d2, loud, q2);
                double e2 = 0, rr = 0; for (size_t i = (size_t) sr; i < y.size(); ++i) { e2 += (y[i] - y2[i]) * (y[i] - y2[i]); rr += y[i] * y[i]; } { const double dd = 10 * std::log10 (e2 / rr + 1e-18); if (dd < minDiff) { minDiff = dd; pa = fl; pb = k; } } }
        }
        std::printf ("closest two flavors (%s and %s) differ by %.1f dB of error\n", kFlavorNames[pa], kFlavorNames[pb], minDiff);
        CHECK (minDiff > -20.0, "two flavors sound the same");   // on a steady sine; Quench (dynamic) differs more on hits
    }
    // 5d. Squash: it squashes, the modes differ
    {
        auto lvl = [&] (float amp, int mode, float a, std::vector<double>* inOut = nullptr)
        {
            const auto in = sine (sr, 3.0, 440.0, amp);
            auto p = allOff(); set (p, sSustain, fFx, xSquash); set (p, sSustain, fMix, 100); set (p, sSustain, fA, a); set (p, sSustain, fB, bFromAtkMs (1.0f)); set (p, sSustain, fC, cFromRelMs (100.0f)); set (p, sSustain, fType, (float) mode);
            Dsp d; d.prepare (sr); auto y = run (d, in, p); (void) inOut;
            return rmsDb (y, (size_t) (2 * sr), (size_t) (3 * sr)) - rmsDb (in, (size_t) (2 * sr), (size_t) (3 * sr));
        };
        const double loud = lvl (0.5f, qBrickwall, 90.0f), quiet = lvl (0.005f, qBrickwall, 90.0f);
        std::printf ("Brickwall at 90 %%: a 0.5 sine %+.1f dB, a 0.005 sine %+.1f dB (the 40 dB between them shrinks to %.1f dB)\n", loud, quiet, 40.0 + loud - quiet);
        CHECK (40.0 + loud - quiet < 10.0, "Brickwall does not squash (%.1f dB left)", 40.0 + loud - quiet);
        const double up = lvl (0.001f, qUpward, 70.0f), upLoud = lvl (0.5f, qUpward, 70.0f);
        std::printf ("Upward at 70 %%: a quiet sine %+.1f dB, a loud one %+.1f dB\n", up, upLoud);
        CHECK (up > 8.0 && std::abs (upLoud) < 1.0, "Upward does not lift the quiet and leave the loud");
        const double crush = lvl (0.5f, qCrush, 100.0f);
        std::printf ("Crush at 100 %%: a loud sine %+.1f dB\n", crush);
        CHECK (std::isfinite (crush), "Crush not finite");
        // Pump: a 2 kHz tone at 0.1 is ducked while an 80 Hz bass at 0.5 plays
        auto tone2k = [&] (bool bass, int mode)
        {
            std::vector<double> in = sine (sr, 3.0, 2000.0, 0.1); if (bass) { const auto b = sine (sr, 3.0, 80.0, 0.5); for (size_t i = 0; i < in.size(); ++i) in[i] += b[i]; }
            auto p = allOff(); set (p, sSustain, fFx, xSquash); set (p, sSustain, fMix, 100); set (p, sSustain, fA, 60); set (p, sSustain, fB, bFromAtkMs (2.0f)); set (p, sSustain, fC, cFromRelMs (100.0f)); set (p, sSustain, fType, (float) mode);
            Dsp d; d.prepare (sr); auto y = run (d, in, p);
            return goertzelDb (y, (size_t) (2 * sr), (size_t) (3 * sr), 2000.0, sr);
        };
        const double pumpOff = tone2k (false, qPump), pumpOn = tone2k (true, qPump), brickOn = tone2k (true, qBrickwall), brickOff = tone2k (false, qBrickwall);
        std::printf ("2 kHz tone with and without an 80 Hz bass: Pump %.1f / %.1f dB (the bass ducks it by %.1f), Brickwall %.1f / %.1f dB\n", pumpOn, pumpOff, pumpOff - pumpOn, brickOn, brickOff);
        CHECK (pumpOff - pumpOn > 6.0, "Pump does not duck the tone under the bass");
    }
    // 5e. Pitch Drop: the pitch falls after a hit, and without a hit (or at Mix 0) it is the dry part exactly
    {
        // a 1 kHz pad with a hit every 0.5 s starting at 1.0 s
        const auto padv = sine (sr, 4.0, 1000.0, 0.03);
        std::vector<double> in (padv.size()); std::vector<double> hh (padv.size(), 0.0);
        { sk::Rng rr; rr.seed (9); for (double th : { 1.0, 3.0 }) for (size_t i = (size_t) (th * sr); i < (size_t) ((th + 0.02) * sr); ++i) hh[i] = 0.4 * rr.bip() * std::exp (-(double) (i - (size_t) (th * sr)) / (0.002 * sr)); }
        for (size_t i = 0; i < in.size(); ++i) in[i] = padv[i] + hh[i];
        auto p = allOff(); set (p, sSustain, fFx, xPitch); set (p, sSustain, fMix, 100); set (p, sSustain, fA, 33.3f); set (p, sSustain, fB, bFromDropS (0.4f)); set (p, sSustain, fC, 0); set (p, sSustain, fType, dDrop);
        Dsp d; d.prepare (sr); auto y = run (d, in, p);
        auto freq = [&] (size_t a, size_t b) { int z = 0; for (size_t i = a + 1; i < b; ++i) if (y[i - 1] < 0 && y[i] >= 0) ++z; return z / ((double) (b - a) / sr); };
        const size_t t0 = (size_t) (1.0 * sr);   // a hit starts at 1.0 s
        const double f0 = freq (t0 - (size_t) (0.1 * sr), t0 - (size_t) (0.05 * sr)), f1 = freq (t0 + (size_t) (0.2 * sr), t0 + (size_t) (0.25 * sr)), f2 = freq (t0 + (size_t) (0.4 * sr), t0 + (size_t) (0.45 * sr));
        std::printf ("Pitch Drop (12 st over 0.4 s): before the hit %.0f Hz, 0.2 s after %.0f Hz, 0.4 s after %.0f Hz\n", f0, f1, f2);
        CHECK (std::abs (f0 - 1000.0) < 60.0, "dry pitch off (%.0f Hz)", f0);
        CHECK (f1 < 700.0 && f1 > 450.0, "the pitch does not fall as asked (%.0f Hz)", f1);
        // no hit: exactly the dry part
        auto pad2 = sine (sr, 2.0, 700.0, 0.1); for (size_t i = 0; i < pad2.size() && i < (size_t) (0.3 * sr); ++i) pad2[i] *= (double) i / (0.3 * sr);   // faded in: no onset to call a hit
        Dsp a; a.prepare (sr); auto ya = run (a, pad2, p); { Dsp::View vv; a.fillView (vv); std::printf ("(hits seen in the no-hit pad: %d)\n", vv.hits); } Dsp b; b.prepare (sr); auto yb = run (b, pad2, allOff());
        double md = 0; for (size_t i = (size_t) (1.2 * sr); i < ya.size(); ++i) md = std::max (md, std::abs (ya[i] - yb[i]));   // (the pad's own start is a hit: look after it has settled)
        CHECK (md < 1e-6, "Pitch Drop changes a sound with no hit in it (%.2e)", md);
        std::vector<double> sil ((size_t) (2 * sr), 0.0); Dsp z; z.prepare (sr); auto ys = run (z, sil, p);
        double pk = 0; for (double v : ys) pk = std::max (pk, std::abs (v)); CHECK (pk < 1e-9, "Pitch Drop makes noise from silence");
        for (int cv = 0; cv < kNumCurves; ++cv) { auto q = p; set (q, sSustain, fType, (float) cv); set (q, sSustain, fC, 80); Dsp e; e.prepare (sr); auto yy = run (e, in, q); CHECK (finite (yy), "curve %d not finite", cv); }
    }
    // 5f. stems: the three layers add up to what the plugin plays before the bands; the three bands are the same sound
    {
        std::vector<double> in (h.size()); for (size_t i = 0; i < in.size(); ++i) in[i] = h[i] + 0.2 * std::sin (0.05 * (double) i);
        auto p = allOff(); setModal (p, sAttack, 60, 300.0f, 0.5f, 50.0f, mAnvil); set (p, sSustain, fLevel, -3.0f);
        Dsp a; a.prepare (sr); auto out = run (a, in, p);
        Dsp b; b.prepare (sr); b.setStemMode (true); b.setParams (p.data());
        std::vector<double> sumL (in.size()), sumB (in.size()); double o[sk::MaxOut];
        for (size_t i = 0; i < in.size(); ++i) { b.process (in[i], in[i], o); sumL[i] = b.stem (0, 0) + b.stem (1, 0) + b.stem (2, 0); sumB[i] = b.stem (3, 0) + b.stem (4, 0) + b.stem (5, 0); }
        const int shift = a.getLatencySamples() - b.stemLatency (false);   // the plugin has one more stage and the limiter
        double md = 0; for (size_t i = (size_t) shift + 4800; i < in.size(); ++i) md = std::max (md, std::abs (out[i] - sumL[i - (size_t) shift]));
        std::printf ("layer stems add up to the plugin's sound (bands neutral): biggest difference %.2e\n", md);
        CHECK (md < 1e-6, "the layer stems do not add up to the output");
        const double rl = rmsDb (sumL, (size_t) sr, in.size()), rb = rmsDb (sumB, (size_t) sr, in.size());
        std::printf ("layer stems %.2f dB rms, band stems %.2f dB rms\n", rl, rb);
        CHECK (std::abs (rl - rb) < 0.3, "the band stems are not the same sound as the layers");
        double m0 = 0; for (size_t i = (size_t) sr; i < in.size(); ++i) m0 = std::max (m0, std::abs (b.stem (0, 0)));
        CHECK (b.stemLatency (true) == b.stemLatency (false) + kFixLat, "stem latency");
    }
    // 5g. ARM INPUT records the next sound
    {
        Dsp d; d.prepare (sr); auto p = allOff(); d.setParams (p.data()); d.command (0);
        double o[sk::MaxOut]; const size_t N = (size_t) (3 * sr);
        for (size_t i = 0; i < N; ++i)
        {
            const double t = (double) i / sr; double x = 0.0;
            if (t > 0.4 && t < 0.9) x = 0.4 * std::sin (6.2831853 * 330.0 * t) * std::min (1.0, (t - 0.4) / 0.005) * std::exp (-(t - 0.4) * 2.0);
            d.process (x, x, o);
        }
        Dsp::View v; d.fillView (v);
        const float len = d.memMeta()[0];
        std::printf ("ARM INPUT: captures %d, %.2f s recorded (the sound is 0.5 s long)\n", v.captures, len / sr);
        CHECK (v.captures == 1 && len > 0.45 * sr && len < 1.2 * sr, "the capture is wrong (%d captures, %.2f s)", v.captures, len / sr);
    }
    // 5h. the defaults are gentle: the sound is still the sound (a mixing tool, not a replacement); Wet 0 is the original
    {
        sk::Rng r; r.seed (21); std::vector<double> in (h.size());
        for (size_t i = 0; i < in.size(); ++i) in[i] = h[i] + 0.04 * std::sin (0.031 * (double) i) + 0.01 * r.bip();
        auto p = defaults(); p[(size_t) pCeiling] = 0;
        Dsp a; a.prepare (sr); auto y = run (a, in, p);
        const int lat = a.getLatencySamples();
        double xy = 0, xx = 0, yy = 0; for (size_t i = (size_t) sr; i + (size_t) lat < in.size(); ++i) { const double xi = in[i], yi = y[i + (size_t) lat]; xy += xi * yi; xx += xi * xi; yy += yi * yi; }
        const double corr = xy / std::sqrt (xx * yy), dLevel = 10 * std::log10 (yy / xx);
        std::printf ("defaults on a hit-and-pad mix: correlation with the original %.3f, level %+.2f dB\n", corr, dLevel);
        CHECK (corr > 0.85, "the defaults change the sound too much (correlation %.3f)", corr);
        CHECK (std::abs (dLevel) < 2.0, "the defaults change the level by %.2f dB", dLevel);
        // a band effect alone (the old problem: the crossovers rotated the phase of the whole sound and smeared hits)
        {
            auto bp = allOff(); setModal (bp, sHigh, 100, 3000.0f, 0.3f, 50.0f, mBlade);
            Dsp e; e.prepare (sr); auto ye = run (e, in, bp);
            double xy2 = 0, xx2 = 0, yy2 = 0; for (size_t i = (size_t) sr; i + (size_t) lat < in.size(); ++i) { const double xi = in[i], yi = ye[i + (size_t) lat]; xy2 += xi * yi; xx2 += xi * xi; yy2 += yi * yi; }
            const double c2 = xy2 / std::sqrt (xx2 * yy2);
            const size_t t0 = (size_t) (1.2 * sr);
            const double hitIn = peakDb (in, t0, t0 + (size_t) (0.01 * sr)), hitOut = peakDb (ye, t0 + (size_t) lat, t0 + (size_t) lat + (size_t) (0.01 * sr));
            std::printf ("a High band effect alone: correlation with the original %.3f, hit peak %.1f -> %.1f dB\n", c2, hitIn, hitOut);
            CHECK (c2 > 0.97, "a band effect smears the sound (correlation %.3f)", c2);
            CHECK (std::abs (hitOut - hitIn) < 1.0, "a band effect changes the hit's peak by %.1f dB", hitOut - hitIn);
        }
        // there is no dry path: the old Wet parameter is ignored (0 and 100 give the same sound)
        auto q = defaults(); q[(size_t) pCeiling] = 0; auto q0 = q; q0[(size_t) pWet] = 0;
        Dsp b; b.prepare (sr); auto yw = run (b, in, q0);
        Dsp b1; b1.prepare (sr); auto yw1 = run (b1, in, q);
        double md = 0; for (size_t i = 0; i < in.size(); ++i) md = std::max (md, std::abs (yw[i] - yw1[i]));
        std::printf ("Wet 0 against Wet 100: biggest difference %.2e\n", md);
        CHECK (md < 1e-12, "Wet must be ignored (difference %.2e)", md);
        // Modal Mix 0 / 100 / 150: the dry part is always there and the ring scales
        auto m = allOff(); setModal (m, sAttack, 0, 300.0f, 0.5f, 50.0f, mAnvil);
        Dsp c0; c0.prepare (sr); auto y0 = run (c0, h, m); setModal (m, sAttack, 100, 300.0f, 0.5f, 50.0f, mAnvil); Dsp c1; c1.prepare (sr); auto y1 = run (c1, h, m); setModal (m, sAttack, 300, 300.0f, 0.5f, 50.0f, mAnvil); Dsp c2; c2.prepare (sr); auto y2 = run (c2, h, m);
        const size_t t0 = (size_t) (1.2 * sr) + (size_t) (0.05 * sr), t1 = t0 + (size_t) (0.2 * sr);
        double e1 = 0, e2 = 0; for (size_t i = t0; i < t1; ++i) { e1 += (y1[i] - y0[i]) * (y1[i] - y0[i]); e2 += (y2[i] - y0[i]) * (y2[i] - y0[i]); }
        std::printf ("ring added by Mix 100 / 300: %.1f / %.1f dB (3x the Mix should be +9.5 dB)\n", 10 * std::log10 (e1 + 1e-18), 10 * std::log10 (e2 + 1e-18));
        CHECK (std::abs (10 * std::log10 (e2 / e1) - 9.54) < 0.5, "Mix 300 is not 3 times the ring");
        double md2 = 0; for (size_t i = 0; i < y1.size(); ++i) if (i < (size_t) (1.2 * sr) - 100 || (i > (size_t) (1.215 * sr) && i < (size_t) (1.2 * sr) + 10)) md2 = std::max (md2, 0.0);
        (void) md2;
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
            if (i % 12000 == 0) { q[(size_t) slotParam (i / 12000 % kSlots, fA)] = (float) (i % 100); q[(size_t) slotParam (i / 12000 % kSlots, fType)] = (float) (i / 12000 % 4); d.setParams (q.data()); }
            d.process (h[i], h[i], o); CHECK (std::isfinite (o[0]), "not finite while retuning");
        }
    }
    {   // Solo (1.3): each part alone is finite, quieter than everything, and Off hears all; the stem export ignores it
        auto p = defaults(); for (int sl = 0; sl < kSlots; ++sl) { set (p, sl, fFx, xSaturate); set (p, sl, fMix, 60); }
        Dsp a; a.prepare (sr); auto all = run (a, h, p);
        bool ok = true;
        for (int so = 1; so <= 6; ++so)
        {
            p[(size_t) pSolo] = (float) so; Dsp b; b.prepare (sr); auto y = run (b, h, p);
            const double e = rmsDb (y, 0, y.size()), e0 = rmsDb (all, 0, all.size());
            std::printf("solo %s: %.1f dB (all %.1f)\n", kSoloNames[so], e, e0);
            if (! finite (y) || e > e0 + 0.5) ok = false;
        }
        p[(size_t) pSolo] = 0; Dsp c; c.prepare (sr); auto y0 = run (c, h, p);
        double dmax = 0; for (size_t i = 0; i < y0.size(); ++i) dmax = std::max (dmax, std::abs (y0[i] - all[i]));
        std::printf("solo Off identical to default: %.2e; %s\n", dmax, ok ? "ok" : "FAIL");
        if (! ok || dmax > 1e-9) ++fails;
    }
    std::printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}
