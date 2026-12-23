// Gradient: does it do what it claims? Pitch, beating and dips raw against aligned, seams, new steps, noise.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Gradient/Source plugins/cantrips3/Gradient/tests/t_align.cpp
#include "grd_common.h"
static const double SR = 48000;

// the level through a held crossfade between loop i and i + 1 at u, as (mean dB, wobble dB) over the loop
static void held (const Set& s, const Ladder& ld, int i, double u, double& mid, double& wob)
{
    double a, b; ld.fade (s, i, u, a, b);
    const auto &A = s.loops[(size_t) i], &B = s.loops[(size_t) i + 1]; std::vector<float> x ((size_t) s.length);
    const double ga = std::pow (10, -A.db / 20), gb = std::pow (10, -B.db / 20);
    for (int k = 0; k < s.length; ++k) x[(size_t) k] = (float) (a * ga * A.L[(size_t) (k + kPad)] + b * gb * B.L[(size_t) (k + kPad)]);
    const auto v = levels (x, 4800, 1200); mid = mean (v); wob = spread (v);
}
static double centroid (const Set& s, const Loop& l)
{
    double num = 0, den = 1e-12;
    for (int b = 0; b < kBands; ++b) { const double e = std::pow (10, (l.bands[(size_t) b] - 1) * 5.4), f = std::log (40.0) + (b + 0.5) / kBands * std::log (400.0); num += e * f; den += e; }
    (void) s; return std::exp (num / den);
}
static double pitchOf (const Set& s, const Loop& l) { Source x; x.L.assign (l.L.begin() + kPad, l.L.begin() + kPad + s.length); x.R = x.L; auto a = analyse (x, s.sr); return a.pitched ? a.hz * l.rate : 0; }

// how far the level of one partial moves, dB (50 ms windows)
static double beat (const std::vector<float>& x, double hz)
{
    std::vector<double> v; const int W = 4800;
    for (int i = 0; i + W < (int) x.size(); i += 1200) { C c; for (int k = 0; k < W; ++k) c = c + polar (x[(size_t) (i + k)] * (0.5 - 0.5 * std::cos (kTwoPi * k / W)), -kTwoPi * hz * (i + k) / SR); v.push_back (db (norm (c) / W / W)); }
    return spread (v);
}
static double g2 (Rig& q, const std::vector<float>& p) { return p[pBefore] > 0.5f ? 1.0075 : q.set->refHz * q.set->rateAt (0.5) / 100; }

int main()
{
    // ---- the FFT ----
    for (int n : { 48000, 44100, 22050 * 3, 1000 })
    {
        Fft f (n); std::vector<C> x ((size_t) n), y; sk::Rng r; r.seed (3); for (auto& v : x) v = { r.bip(), r.bip() };
        y = x; f.forward (y); C d; for (int i = 0; i < n; ++i) d = d + x[(size_t) i] * polar (1, -kTwoPi * 7 * i / n);
        const double e1 = std::sqrt (norm (d - y[7])); f.inverse (y); double e2 = 0; for (int i = 0; i < n; ++i) e2 = std::max (e2, std::sqrt (norm (x[(size_t) i] - y[(size_t) i])));
        CHECK (e1 < 1e-6 && e2 < 1e-9);
    }
    // ---- reading the pitch ----
    std::printf ("pitch reading\n");
    for (auto [hz, br, nz, wb] : { std::array<double, 4> { 32, 400, 0.02, 0.01 }, { 57, 800, 0.05, 0.015 }, { 98, 1500, 0.0, 0.0 }, { 220, 900, 0.1, 0.01 }, { 641, 3000, 0.02, 0.005 } })
    {
        const auto a = analyse (tone ({ hz, br, nz, wb, 5 }, SR), SR);
        std::printf ("  %.0f Hz -> %.2f  voiced %.2f %s\n", hz, a.hz, a.voiced, a.pitched ? "" : "NO PITCH");
        CHECK (a.pitched && std::abs (1200 * std::log2 (a.hz / hz)) < 40);
    }
    for (auto [lo, hi] : { std::array<double, 2> { 20, 300 }, { 100, 2000 }, { 500, 12000 } })
    {
        const auto a = analyse (noise (lo, hi, 0.1, 8, 5, SR, 6), SR);
        std::printf ("  noise %.0f-%.0f -> voiced %.2f %s\n", lo, hi, a.voiced, a.pitched ? "PITCHED" : "no pitch");
        CHECK (! a.pitched);
    }

    auto p = defaults(); p[pDrift] = 0; p[pBrighten] = 0; p[pGrit] = 0; p[pSteps] = 0; p[pLength] = 4;
    // ---- an engine: four layers, different pitches and phases ----
    Sources eng; eng[0] = tone ({ 55, 500, 0.01, 0.012, 11 }, SR); eng[1] = tone ({ 82, 900, 0.015, 0.010, 22 }, SR); eng[2] = tone ({ 118, 1600, 0.02, 0.008, 33 }, SR); eng[3] = tone ({ 170, 2600, 0.03, 0.006, 44 }, SR);
    for (int mode : { modeGlide, modeMatch, modeKeep })
        for (int lock = 1; lock >= 0; --lock)
        {
            p[pMode] = (float) mode; p[pLock] = (float) lock;
            Rig g (SR); const double t = g.make (eng, p); const auto& s = *g.set;
            Ladder ld; ld.gain.assign (32, 0); ld.params (p.data()); ld.fit (s);
            double dip = 0, wob = 0, ends = 0;
            for (int i = 0; i + 1 < (int) s.loops.size(); ++i)
                for (int k = 0; k <= 8; ++k) { double m, w; held (s, ld, i, k / 8.0, m, w); double m0, w0, m1, w1; held (s, ld, i, 0, m0, w0); held (s, ld, i, 1, m1, w1);
                    dip = std::max (dip, (m0 + (m1 - m0) * k / 8.0) - m); wob = std::max (wob, w); ends = std::max ({ ends, w0, w1 }); }
            std::printf ("%s lock %d: %d samples, %d cycles, build %.2f s, rho", kModeNames[mode], lock, s.length, s.cycles, t); for (double r : s.rho) std::printf (" %.2f", r);
            std::printf ("  dip %.2f dB  level wobble in the fades %.2f dB (the loops alone %.2f)\n", dip, wob, ends);
            if (mode != modeKeep && lock) { CHECK (dip < 0.8); CHECK (wob < ends + 0.6); for (double r : s.rho) CHECK (r > 0.55); }
        }
    // ---- before and after, as played: held half way between two layers ----
    p[pMode] = modeGlide; p[pLock] = 1;
    {
        Rig g (SR); g.load (eng); g.make (eng, p); std::vector<float> L, R; g.d->command (cmdPlay);
        double w[2] = {}, worst[2] = {};
        for (int k = 1; k < 6; k += 2)
            for (int before = 0; before < 2; ++before)
            {
                p[pIntensity] = (float) (100 * k / 6.0); p[pBefore] = (float) before; p[pInertia] = 0;
                g.run (p, 24000, L, R); g.run (p, 144000, L, R);
                const double x = spread (levels (L, 1200, 300)); w[before] += x / 3; worst[before] = std::max (worst[before], x);
            }
        std::printf ("held half way between layers, 25 ms levels: before %.1f dB of beating (worst %.1f), after %.1f (worst %.1f)\n", w[1], worst[1], w[0], worst[0]);
        CHECK (w[0] < 0.35 * w[1]);
        // close pitches beat slowest and worst: 100 against 101.5 Hz
        Sources two; two[0] = tone ({ 100, 700, 0, 0, 5 }, SR); two[1] = tone ({ 101.5, 1500, 0, 0, 6 }, SR);
        Rig q (SR); q.load (two); q.make (two, p); q.d->command (cmdPlay); double z[2], f1[2];
        for (int before = 0; before < 2; ++before) { p[pIntensity] = 50; p[pBefore] = (float) before; q.run (p, 24000, L, R); q.run (p, 144000, L, R); z[before] = spread (levels (L, 1200, 300)); f1[before] = beat (L, 100 * g2 (q, p)); }
        std::printf ("100 against 101.5 Hz: before %.1f dB of beating (the fundamental alone %.1f), after %.2f (%.2f)\n", z[1], f1[1], z[0], f1[0]); CHECK (z[1] > 3 && z[0] < 1.0 && f1[1] > 12 && f1[0] < 1.0);
        p[pBefore] = 0;
    }
    // ---- the pitch follows the curve ----
    {
        Rig g (SR); g.make (eng, p); std::printf ("glide: heard pitch"); const double want[4] = { 55, 82, 118, 170 };
        for (int i = 0; i < 4; ++i) { const double h = pitchOf (*g.set, g.set->loops[(size_t) i]); std::printf (" %.1f", h); CHECK (std::abs (1200 * std::log2 (h / want[i])) < 25); }
        std::printf ("  (played 55 82 118 170), rates"); for (auto& l : g.set->loops) std::printf (" %.3f", l.rate); std::printf ("\n");
    }
    // ---- seams: is the step from the last sample to the first like any other step? ----
    {
        Sources mix = eng; mix[4] = noise (100, 6000, 0.1, 5, 1.3, SR);               // (one shorter than the loop: laid out of stretches)
        for (int mode : { modeGlide, modeKeep })
        {
            p[pMode] = (float) mode; p[pSteps] = 1; p[pDrift] = 40; p[pGrit] = 40; Rig g (SR); g.make (mix, p); double worst = 0, jump = 0;
            for (auto& l : g.set->loops)
            {
                const int N = g.set->length; const float* x = l.L.data() + kPad; double e = 1e-12, big = 0;
                auto dd = [&] (int i) { return x[((i + 1) % N + N) % N] - 2.0 * x[(i % N + N) % N] + x[((i - 1) % N + N) % N]; };
                for (int i = 0; i < N; ++i) { const double v = dd (i); e += v * v; big = std::max (big, std::abs (v)); }
                double seam = 0; for (int i = -3; i <= 3; ++i) seam = std::max (seam, std::abs (dd (i)));
                worst = std::max (worst, seam / big); 
                const std::vector<float> y (x, x + N); std::vector<float> two = y; two.insert (two.end(), y.begin(), y.end());
                const auto lv = levels (two, 2400, 1200); const double at = lv[(size_t) (N / 1200 - 1)]; jump = std::max (jump, std::max (mean (levels (y, 2400, 1200)) - at - 0.0, 0.0));
                CHECK ((int) l.L.size() == N + 2 * kPad);
            }
            std::printf ("seam (%s, %d loops): curvature at the seam is at most %.2f of the largest elsewhere; level across it at most %.1f dB under the mean\n", kModeNames[mode], (int) g.set->loops.size(), worst, jump);
            CHECK (worst <= 1.0); CHECK (jump < 6);
        }
        p[pDrift] = 0; p[pGrit] = 0;
    }
    // ---- new steps lie between their neighbours ----
    {
        Sources two; two[0] = tone ({ 90, 0, 0.0, 0.0, 3, 5, 0.3, 350 }, SR); two[1] = tone ({ 140, 0, 0.0, 0.0, 4, 5, 0.3, 2400 }, SR);
        for (int mode : { modeGlide, modeMatch, modeKeep })
        {
            p[pMode] = (float) mode; p[pSteps] = 3; Rig g (SR); g.make (two, p); double lc = 0, lp = 0; std::printf ("steps (%s): ", kModeNames[mode]);
            for (size_t i = 0; i < g.set->loops.size(); ++i)
            {
                const auto& l = g.set->loops[i]; const double c = centroid (*g.set, l), h = pitchOf (*g.set, l); std::printf (" %.0f Hz centre %.0f |", h, c);
                if (i > 0) { CHECK (c > lc * 1.05); if (mode != modeMatch) CHECK (h > lp * 1.02); else CHECK (std::abs (h / lp - 1) < 0.01); } lc = c; lp = h;
            }
            std::printf ("\n");
            // a real morph: half way there is a peak between the two, not two peaks
            const auto& m = g.set->loops[2]; int top = 0; for (int b = 0; b < kBands; ++b) if (m.bands[(size_t) b] > m.bands[(size_t) top]) top = b;
            const double f = 40 * std::pow (400.0, (top + 0.5) / kBands); std::printf ("   half way the spectrum peaks at %.0f Hz (from 350 to 2400; half way is 917)\n", f); CHECK (f > 550 && f < 1500);
        }
    }
    // ---- noise keeps its level ----
    {
        Sources fire; fire[0] = noise (40, 600, 0.05, 5, 6, SR, 4); fire[1] = noise (60, 2000, 0.1, 6, 9, SR, 8); fire[2] = noise (80, 6000, 0.2, 7, 2.5, SR, 12);
        Sources same; same[0] = noise (100, 3000, 0.1, 5, 6, SR); same[1] = same[0];
        p[pMode] = modeKeep; p[pLength] = 6;
        for (int st = 0; st < 3; st += 2)
            for (int which = 0; which < 2; ++which)
            {
                p[pSteps] = (float) st; Rig g (SR); g.make (which ? same : fire, p); const auto& s = *g.set; Ladder ld; ld.gain.assign (32, 0); ld.params (p.data()); ld.fit (s); double off[3] = {};
                for (int law = 0; law < 3; ++law) { ld.law = law; for (int i = 0; i + 1 < (int) s.loops.size(); ++i) for (int k = 0; k <= 8; ++k) { double m0, m1, m, w; held (s, ld, i, 0, m0, w); held (s, ld, i, 1, m1, w); held (s, ld, i, k / 8.0, m, w); const double e = m - (m0 + (m1 - m0) * k / 8); if (std::abs (e) > std::abs (off[law])) off[law] = e; } }
                std::printf ("%s, %d new steps: rho", which ? "the same noise twice" : "three fires", st); for (double r : s.rho) std::printf (" %.2f", r);
                std::printf ("  worst level error: measured %.2f dB, equal power %.2f, linear %.2f\n", off[0], off[1], off[2]); CHECK (std::abs (off[0]) < 0.7);
            }
    }
    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
