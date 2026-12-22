// Room audit: how close are Hollow (late tail) and Masonry (early reflections) to room-acoustics theory?
// g++ -std=c++17 -O2 -I plugins/standalones/Hollow/Source -I plugins/standalones/Masonry/Source -I Common/Source/SummonerKit \
//     plugins/standalones/Hollow/tests/room_audit.cpp -o /tmp/room_audit && /tmp/room_audit
// SYNTHETIC measurements only (impulse responses, Schroeder integration): they compare the engines to formulas (Eyring, image sources,
// critical distance), not to a real room or to how a game or film sounds.
#include "HollowDsp.h"
#include "MasonryDsp.h"
#include <cmath>
#include <cstdio>
#include <vector>
#include <functional>

static const double SR = 48000.0;
using Buf = std::vector<std::vector<float>>;

static Buf renderH (hollow::Engine& e, int n)
{
    Buf o (8, std::vector<float> ((size_t) n, 0.f)); std::vector<float> l (512), r (512);
    for (int pos = 0; pos < n;) { int b = std::min (512, n - pos); for (int i = 0; i < b; ++i) l[(size_t) i] = r[(size_t) i] = (pos + i == 0) ? 1.f : 0.f;
        float* p[8]; for (int c = 0; c < 8; ++c) p[c] = o[(size_t) c].data() + pos; e.process (l.data(), r.data(), p, b); pos += b; }
    return o;
}
static Buf renderM (masonry::Engine& e, int n)
{
    Buf o (8, std::vector<float> ((size_t) n, 0.f)); std::vector<float> l (512), r (512);
    for (int pos = 0; pos < n;) { int b = std::min (512, n - pos); for (int i = 0; i < b; ++i) l[(size_t) i] = r[(size_t) i] = (pos + i == 0) ? 1.f : 0.f;
        float* p[8]; for (int c = 0; c < 8; ++c) p[c] = o[(size_t) c].data() + pos; e.process (l.data(), r.data(), p, b); pos += b; }
    return o;
}
// power sum over the seven speakers
static std::vector<double> power (const Buf& o) { std::vector<double> p (o[0].size(), 0.0); for (int c : { 0, 1, 2, 4, 5, 6, 7 }) for (size_t i = 0; i < p.size(); ++i) p[i] += (double) o[(size_t) c][i] * o[(size_t) c][i]; return p; }

struct Bq { double b0, b1, b2, a1, a2, z1 = 0, z2 = 0; double run (double x) { double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; } };
static Bq bp (double f, double Q) { const double w = 2 * M_PI * f / SR, al = std::sin (w) / (2 * Q), a0 = 1 + al; return { al / a0, 0, -al / a0, -2 * std::cos (w) / a0, (1 - al) / a0 }; }
// octave band energy of the 7 speakers (4th order band-pass per channel)
static std::vector<double> bandPower (const Buf& o, double fc)
{
    std::vector<double> p (o[0].size(), 0.0);
    for (int c : { 0, 1, 2, 4, 5, 6, 7 }) { Bq a = bp (fc, 1.4), b = bp (fc, 1.4); for (size_t i = 0; i < p.size(); ++i) { const double y = b.run (a.run (o[(size_t) c][i])); p[i] += y * y; } }
    return p;
}
// Schroeder: RT60 from a T20 fit (-5..-25 dB); begins at startS (the tail's onset)
static double rt60 (const std::vector<double>& e, double startS = 0.0)
{
    std::vector<double> edc (e.size()); double s = 0; for (size_t i = e.size(); i-- > 0;) { s += e[i]; edc[i] = s; }
    const size_t i0 = (size_t) (startS * SR); const double ref = edc[i0] + 1e-30;
    double t5 = -1, t25 = -1;
    for (size_t i = i0; i < e.size(); ++i) { const double d = 10 * std::log10 (edc[i] / ref + 1e-30); if (t5 < 0 && d <= -5) t5 = (double) i / SR; if (t25 < 0 && d <= -25) { t25 = (double) i / SR; break; } }
    return (t5 < 0 || t25 < 0) ? -1.0 : 3.0 * (t25 - t5);
}
static double totalE (const std::vector<double>& p, double a = 0, double b = 1e9) { double s = 0; for (size_t i = (size_t) (a * SR); i < p.size() && i < (size_t) (b * SR); ++i) s += p[i]; return s; }

// normalized echo density (Abel & Huang) of a mono IR: fraction of samples outside one sigma in a 20 ms window, / 0.3173
static double ned (const std::vector<float>& h, double tS)
{
    const int W = (int) (0.02 * SR), c = (int) (tS * SR); double s = 0; int n = 0;
    for (int i = std::max (0, c - W / 2); i < std::min ((int) h.size(), c + W / 2); ++i) { s += (double) h[(size_t) i] * h[(size_t) i]; ++n; }
    const double sd = std::sqrt (s / std::max (1, n)); int out = 0;
    for (int i = std::max (0, c - W / 2); i < std::min ((int) h.size(), c + W / 2); ++i) if (std::abs (h[(size_t) i]) > sd) ++out;
    return (double) out / std::max (1, n) / 0.3173;
}

// Eyring RT per band for a shoebox of the given materials (alpha from SkRoom), with air
static double eyring (double W, double D, double H, const int mat[6], int band, double occ = 0)
{
    const double V = W * D * H, S = 2 * (W * D + W * H + D * H);
    const double Sx = D * H, Sy = W * H, Sz = W * D, area[6] = { Sx, Sx, Sy, Sy, Sz, Sz };
    double A = 0; for (int i = 0; i < 6; ++i) A += area[i] * sk::room::materialAlpha (mat[i], band);
    (void) occ; const double air[3] = { hollow::detail::kAirM[0], hollow::detail::kAirM[1], hollow::detail::kAirM[2] };
    const double a = A / S; return 0.161 * V / (-S * std::log (1 - a) + 4 * air[band] * V);
}

struct Room { const char* name; double W, D, H; int mat[6]; };

int main()
{
    using namespace sk::room;
    const Room rooms[] = {
        { "Living room 5x4x2.7, plaster, carpet floor", 5, 4, 2.7, { MatPlaster, MatPlaster, MatPlaster, MatPlaster, MatCarpet, MatPlaster } },
        { "Hall 12x9x4 (default): plaster, flagstone, wood ceiling", 12, 9, 4, { MatPlaster, MatPlaster, MatPlaster, MatPlaster, MatFlagstone, MatWood } },
        { "Cathedral 40x16x20, vaulted stone", 40, 16, 20, { MatVaultedStone, MatVaultedStone, MatVaultedStone, MatVaultedStone, MatFlagstone, MatVaultedStone } },
        { "Tapestry chamber 8x6x3", 8, 6, 3, { MatTapestry, MatTapestry, MatTapestry, MatStone, MatFlagstone, MatWood } },
    };
    std::printf ("=== 1. Hollow decay time per band: measured (Schroeder T20 on the output) vs Eyring from the same absorption table\n");
    std::printf ("%-60s %6s %9s %9s %9s\n", "room", "band", "measured", "Eyring", "View");
    for (const auto& R : rooms)
    {
        hollow::Engine e; e.prepare (SR, 512); hollow::Params p; p.roomW = (float) R.W; p.roomD = (float) R.D; p.roomH = (float) R.H;
        for (int i = 0; i < 6; ++i) p.material[i] = R.mat[i]; p.preDelayMs = 0; p.onsetMs = 0; e.setParams (p);
        const auto o = renderH (e, (int) (SR * 14)); hollow::View v; e.fillView (v);
        const double fc[3] = { 250, 1000, 4000 };
        for (int b = 0; b < 3; ++b) { const double m = rt60 (bandPower (o, fc[b])); std::printf ("%-60s %4.0fHz %8.2fs %8.2fs %8.2fs\n", b == 0 ? R.name : "", fc[b], m, eyring (R.W, R.D, R.H, R.mat, b), v.rt60[b]); }
    }

    std::printf ("\n=== 2. Hollow level balance: is the tail where physics puts it? (default tail level 0 dB, unit impulse in)\n");
    std::printf ("(theory: reverberant/direct energy = 16 pi r^2 (1-a)/(S a); r_eq is the source distance at which the tail would be at its natural level)\n");
    for (const auto& R : rooms)
    {
        hollow::Engine e; e.prepare (SR, 512); hollow::Params p; p.roomW = (float) R.W; p.roomD = (float) R.D; p.roomH = (float) R.H;
        for (int i = 0; i < 6; ++i) p.material[i] = R.mat[i]; e.setParams (p);
        const auto o = renderH (e, (int) (SR * 12)); const double Et = totalE (power (o));
        const double S = 2 * (R.W * R.D + R.W * R.H + R.D * R.H); double A = 0; const double Sx = R.D * R.H, Sy = R.W * R.H, Sz = R.W * R.D, ar[6] = { Sx, Sx, Sy, Sy, Sz, Sz };
        for (int i = 0; i < 6; ++i) A += ar[i] * materialAlpha (R.mat[i], 1);
        const double a = A / S, req = std::sqrt (Et * S * a / (16 * M_PI * (1 - a)));
        std::printf ("%-60s tail/dry %+6.1f dB, natural at r = %5.2f m (default listener distance 3.0 m)\n", R.name, 10 * std::log10 (Et), req);
    }
    std::printf ("Hollow's tail does not depend on source or listener position (the code says so): moving the source away does not change tail/dry in the tail itself.\n");

    std::printf ("\n=== 3. Hollow echo density (normalized, 1.0 = Gaussian noise) in the left channel after a 0 ms onset\n");
    {
        hollow::Engine e; e.prepare (SR, 512); hollow::Params p; p.preDelayMs = 0; p.onsetMs = 0; e.setParams (p);
        const auto o = renderH (e, (int) (SR * 3));
        std::printf ("  t = 10 ms %.2f   30 ms %.2f   60 ms %.2f   120 ms %.2f   250 ms %.2f   500 ms %.2f\n", ned (o[0], .01), ned (o[0], .03), ned (o[0], .06), ned (o[0], .12), ned (o[0], .25), ned (o[0], .5));
    }

    std::printf ("\n=== 4. Hollow openings: decay time at the mid band, door-sized and window-sized holes vs the control\n");
    {
        const int mat[6] = { MatPlaster, MatPlaster, MatPlaster, MatPlaster, MatFlagstone, MatWood };
        const double V = 12 * 9 * 4, S = 2 * (12 * 9 + 12 * 4 + 9 * 4);
        std::printf ("  room 12x9x4, surface %.0f m2. A door (2 m2) is %.1f %% of the surface, a big window (3 m2) %.1f %%; Hollow's Openness 1 = 30 %% of every wall.\n", S, 200.0 / S, 300.0 / S);
        const double ops[] = { 0.0, 0.03, 0.1, 0.3, 1.0 };
        for (double op : ops)
        {
            hollow::Engine e; e.prepare (SR, 512); hollow::Params p; for (int i = 0; i < 6; ++i) p.material[i] = mat[i]; p.openness = (float) op; p.outsideLevelDb = -60; p.preDelayMs = 0; p.onsetMs = 0; e.setParams (p);
            const auto o = renderH (e, (int) (SR * 8)); hollow::View v; e.fillView (v);
            std::printf ("  Openness %.2f: open area %5.1f m2 (%4.1f %%), RT mid %.2f s (measured %.2f s)\n", op, v.openArea, v.openArea / S * 100, v.rt60[1], rt60 (bandPower (o, 1000)));
        }
        (void) V;
    }

    std::printf ("\n=== 5. Masonry first-order reflections vs the analytic image sources (room 12x9x4, source (6,3,1.6), listener (6,6,1.6))\n");
    {
        masonry::Engine e; e.prepare (SR, 512); masonry::Params p; p.reflectPct = 100; p.diffuse = 0; p.maxOrder = 1; p.fadeOutMs = 3000;
        for (int i = 0; i < 6; ++i) p.material[i] = masonry::MatStone; e.setParams (p); renderM (e, (int) SR);
        masonry::View v; e.fillView (v);
        const double s[3] = { 6, 3, 1.6 }, l[3] = { 6, 6, 1.6 }, dim[3] = { 12, 9, 4 };
        const double direct = std::sqrt (9.0);
        std::printf ("  direct %.2f m (%.1f ms)\n  %-8s %10s %10s | %10s %10s\n", direct, direct / 343 * 1000, "wall", "ideal ms", "ideal dB", "Masonry ms", "Masonry dB");
        const char* nm[6] = { "West", "East", "North", "South", "Floor", "Ceiling" };
        for (int w = 0; w < 6; ++w)
        {
            const int ax = w / 2; double im[3] = { s[0], s[1], s[2] }; im[ax] = (w % 2 == 0) ? -s[ax] : 2 * dim[ax] - s[ax];
            const double d = std::sqrt ((im[0] - l[0]) * (im[0] - l[0]) + (im[1] - l[1]) * (im[1] - l[1]) + (im[2] - l[2]) * (im[2] - l[2]));
            const double idealMs = (d - direct) / 343 * 1000, idealDb = 20 * std::log10 (direct / d);   // perfectly reflecting wall
            double mMs = -1, mDb = -999; for (int k = 0; k < v.numTaps; ++k) if (v.taps[k].surface == w && v.taps[k].order == 1) { mMs = v.taps[k].delayMs; mDb = v.taps[k].levelDb; }
            std::printf ("  %-8s %9.2f %10.1f | %10.2f %10.1f   (Stone: pressure refl 0.92 = %.1f dB on its own)\n", nm[w], idealMs, idealDb, mMs, mDb, 20 * std::log10 (0.92));
        }
    }

    std::printf ("\n=== 6. Do the early (Masonry) and late (Hollow) halves agree on how absorbing a surface is?\n");
    std::printf ("%-14s %-34s %-34s\n", "material", "Masonry: energy lost per bounce", "Hollow alpha 250 / 1k / 4k");
    {
        masonry::Engine dummy;
        for (int m = 0; m < kNumMaterials; ++m)
        {
            const auto ps = physicalSurface (m);
            std::printf ("%-14s classic %3.0f %%  physical %3.0f %% (LP %5.0f Hz, HP %3.0f Hz)   Hollow alpha low / mid / high %.3f / %.3f / %.3f\n", materialName (m),
                         100 * (1 - masonry::Engine::materialReflectance (m) * masonry::Engine::materialReflectance (m)), 100 * (1 - ps.reflectance * ps.reflectance), ps.cutoffHz, ps.hpHz,
                         materialAlpha (m, 0), materialAlpha (m, 1), materialAlpha (m, 2));
        }
    }

    std::printf ("\n=== 7. Early + late together: energy per 10 ms from the first reflection (room 12x9x4, default settings of both engines, tail at its natural level r=3 m)\n");
    {
        masonry::Engine m; m.prepare (SR, 512); masonry::Params mp; m.setParams (mp); const auto om = renderM (m, (int) (SR * 1.0));
        hollow::Engine h; h.prepare (SR, 512); hollow::Params hp; h.setParams (hp); const auto oh = renderH (h, (int) (SR * 1.0));
        const auto pm = power (om), ph = power (oh);
        std::printf ("  ms:        ");
        for (int t = 0; t < 400; t += 20) std::printf ("%6d", t); std::printf ("\n  early dB:  ");
        double ref = 1e-30; for (int t = 0; t < 400; t += 20) ref = std::max (ref, totalE (pm, t * 0.001, (t + 20) * 0.001));
        for (int t = 0; t < 400; t += 20) std::printf ("%6.0f", 10 * std::log10 (totalE (pm, t * 0.001, (t + 20) * 0.001) / ref + 1e-12)); std::printf ("\n  late dB:   ");
        for (int t = 0; t < 400; t += 20) std::printf ("%6.0f", 10 * std::log10 (totalE (ph, t * 0.001, (t + 20) * 0.001) / ref + 1e-12)); std::printf ("\n");
        int nTaps = 0; masonry::View v; m.fillView (v); nTaps = v.numTaps;
        std::printf ("  Masonry renders %d discrete reflections (room mode order<=3, cap 64); the real count to 100 ms in this room is about %d.\n", nTaps, (int) (4 * M_PI * 343.0 * 343.0 * 343.0 * 0.1 * 0.1 * 0.1 / (3 * 432.0)));
    }

    // 8. the fixes: checks
    int fails = 0;
    auto CHECK = [&fails] (bool c, const char* what) { if (! c) { ++fails; std::printf ("FAIL: %s\n", what); } };
    std::printf ("\n=== 8. the fixes\n");
    {   // Masonry physical surfaces: a stone room's first order floor reflection vs a carpet floor, against the ideal image source
        auto floorDb = [&] (int mat, int physical)
        {
            masonry::Engine e; e.prepare (SR, 512); masonry::Params p; p.diffuse = 0; p.maxOrder = 1; p.fadeOutMs = 3000; p.physical = physical;
            for (int i = 0; i < 6; ++i) p.material[i] = masonry::MatStone; p.material[4] = mat; e.setParams (p); renderM (e, (int) SR);
            masonry::View v; e.fillView (v); for (int k = 0; k < v.numTaps; ++k) if (v.taps[k].surface == 4 && v.taps[k].order == 1) return (double) v.taps[k].levelDb; return -999.0;
        };
        const double ideal = 20 * std::log10 (3.0 / std::sqrt (3.0 * 3.0 + 2 * 1.6 * 2 * 1.6));   // source and listener 3 m apart at 1.6 m height
        const double stonePhys = floorDb (masonry::MatFlagstone, 1), carpetPhys = floorDb (masonry::MatCarpet, 1), carpetClassic = floorDb (masonry::MatCarpet, 0);
        std::printf ("  floor reflection: ideal %.1f dB, flagstone physical %.1f dB, carpet physical %.1f dB (classic %.1f dB; real carpet loses about %.1f dB more than a hard floor in the mids)\n",
                     ideal, stonePhys, carpetPhys, carpetClassic, -20 * std::log10 (std::sqrt (1 - 0.45f)) + 20 * std::log10 (std::sqrt (1 - 0.03f)) * -1 - 0);
        CHECK (stonePhys > ideal - 1.0, "a stone floor returns almost all of the sound");
        CHECK (carpetPhys < stonePhys - 1.5 && carpetPhys > carpetClassic + 5.0, "carpet is much less dead than the classic table said, and still softer than stone");
    }
    {   // Hollow natural level: the tail follows r^2 and sits at the textbook ratio
        for (const auto& R : rooms)
        {
            double dbAt[2];
            for (int k = 0; k < 2; ++k)
            {
                hollow::Engine e; e.prepare (SR, 512); hollow::Params p; p.roomW = (float) R.W; p.roomD = (float) R.D; p.roomH = (float) R.H; for (int i = 0; i < 6; ++i) p.material[i] = R.mat[i];
                p.natural = 1; p.srcX = 0.5f; p.srcY = 1; p.srcZ = 1.5f; p.lisX = 0.5f + (k == 0 ? 1.5f : 3.f); p.lisY = 1; p.lisZ = 1.5f; e.setParams (p);
                const auto o = renderH (e, (int) (SR * 12));
                Buf dry (1, std::vector<float> (4800, 0.f)); dry.resize (8, dry[0]); dry[0][0] = dry[1][0] = 1.f;   // (the sound goes into L and R, and its dry comes out of both)
                dbAt[k] = 10 * std::log10 (totalE (bandPower (o, 1000.0)) / totalE (bandPower (dry, 1000.0)) + 1e-30);   // in the 1 kHz octave, where the theory below is worked out (2026-12-22: it was the whole band, whose highs die sooner in a cathedral's air)
                hollow::View v; e.fillView (v);
                if (k == 1)
                {
                    const double S = 2 * (R.W * R.D + R.W * R.H + R.D * R.H); double A = 0; const double Sx = R.D * R.H, Sy = R.W * R.H, Sz = R.W * R.D, ar[6] = { Sx, Sx, Sy, Sy, Sz, Sz };
                    for (int i = 0; i < 6; ++i) A += ar[i] * sk::room::materialAlpha (R.mat[i], 1);
                    const double a = A / S, ratio = 16 * M_PI * 9.0 * (1 - a) / (S * a), th = 10 * std::log10 (ratio), crit = std::sqrt (S * a / (16 * M_PI * (1 - a)));
                    std::printf ("  %-60s r = 3 m: tail/dry %+5.1f dB, theory %+5.1f dB; critical distance %.2f m (View %.2f m)\n", R.name, dbAt[1], th, crit, v.criticalDistance);
                    CHECK (std::abs (dbAt[1] - th) < 2.6, "natural tail within 2.5 dB of theory");
                    CHECK (std::abs (v.criticalDistance - crit) < 0.15 * crit, "critical distance");
                }
            }
            CHECK (std::abs ((dbAt[1] - dbAt[0]) - 6.0) < 1.0, "doubling the distance (1.5 m to 3 m) raises the tail by 6 dB");
        }
    }
    std::printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}
