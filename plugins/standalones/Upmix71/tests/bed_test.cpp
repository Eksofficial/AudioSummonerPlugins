// Offline test of the Upmix71 Ambience Bed engine (no JUCE):
//   g++ -std=c++17 -O2 -I plugins/standalones/Upmix71/Source plugins/standalones/Upmix71/tests/bed_test.cpp -o bed_test && ./bed_test
// Seeds repeat (bit-identical, also after reset() and across block sizes), different seeds
// differ, no NaN over random settings at 44.1/48/96k, mono-fold loss (ITU fold vs the front
// pair alone, broadband and per band), channel correlation matrix at width 1 and 0, drift
// click/pitch test on a sine, seed change mid-run, CPU.
#include "BedDsp.h"
#include <chrono>
#include <complex>
#include <cstdio>
#include <cstring>
#include <vector>

using Buf = std::vector<std::vector<float>>;
static int failures = 0;
static void check (bool ok, const char* what) { if (! ok) { ++failures; std::printf ("  FAIL: %s\n", what); } }

struct Rng { uint64_t s; explicit Rng (uint64_t v) : s (v) {} double u() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return (double) (s >> 11) / 9007199254740992.0; } double b() { return 2 * u() - 1; } };

enum Src { White, Pink, StereoPink, Sine };

static void makeInput (Src src, double sr, int n, std::vector<float>& L, std::vector<float>& R, double sineHz = 1000.0)
{
    L.assign ((size_t) n, 0); R.assign ((size_t) n, 0);
    Rng r (12345);
    double p[2][7] = {};
    for (int i = 0; i < n; ++i)
    {
        if (src == Sine) { L[i] = R[i] = (float) (0.5 * std::sin (2 * M_PI * sineHz * i / sr)); continue; }
        for (int c = 0; c < 2; ++c)
        {
            const double w = r.b();
            if (src == White) { (c == 0 ? L : R)[i] = (float) (0.3 * w); continue; }
            double* b = p[c];   // Paul Kellet pink
            b[0] = 0.99886 * b[0] + w * 0.0555179; b[1] = 0.99332 * b[1] + w * 0.0750759;
            b[2] = 0.96900 * b[2] + w * 0.1538520; b[3] = 0.86650 * b[3] + w * 0.3104856;
            b[4] = 0.55000 * b[4] + w * 0.5329522; b[5] = -0.7616 * b[5] - w * 0.0168980;
            const double y = b[0] + b[1] + b[2] + b[3] + b[4] + b[5] + b[6] + w * 0.5362; b[6] = w * 0.115926;
            (c == 0 ? L : R)[i] = (float) (0.06 * y);
        }
        if (src != StereoPink) R[i] = L[i];
    }
}

static Buf render (const bed::Params& p, double sr, const std::vector<float>& L, const std::vector<float>& R,
                   int block = 512, bool mono = false, double* secs = nullptr)
{
    bed::Engine e;
    e.setParams (p);
    e.prepare (sr);
    const int n = (int) L.size();
    Buf out (8, std::vector<float> ((size_t) n));
    Rng br (99);
    const auto t0 = std::chrono::steady_clock::now();
    for (int pos = 0; pos < n;)
    {
        const int b = std::min (n - pos, block > 0 ? block : 1 + (int) (br.u() * 700));
        float* o[8];
        for (int c = 0; c < 8; ++c) o[c] = out[c].data() + pos;
        e.process (L.data() + pos, mono ? nullptr : R.data() + pos, o, b);
        pos += b;
    }
    if (secs) *secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    return out;
}

static bool sameBits (const Buf& a, const Buf& b)
{
    for (int c = 0; c < 8; ++c) if (std::memcmp (a[c].data(), b[c].data(), a[c].size() * sizeof (float)) != 0) return false;
    return true;
}

static bool finite (const Buf& a, double& peak)
{
    peak = 0;
    for (auto& ch : a) for (float v : ch) { if (! std::isfinite (v)) return false; peak = std::max (peak, (double) std::fabs (v)); }
    return true;
}

static double corr (const std::vector<float>& a, const std::vector<float>& b, int skip)
{
    double ab = 0, aa = 0, bb = 0;
    for (size_t i = (size_t) skip; i < a.size(); ++i) { ab += (double) a[i] * b[i]; aa += (double) a[i] * a[i]; bb += (double) b[i] * b[i]; }
    return aa > 0 && bb > 0 ? ab / std::sqrt (aa * bb) : 0.0;
}

static double rmsDb (const std::vector<float>& a, int skip)
{
    double s = 0; for (size_t i = (size_t) skip; i < a.size(); ++i) s += (double) a[i] * a[i];
    return 10 * std::log10 (s / (double) (a.size() - (size_t) skip) + 1e-30);
}

// ---------------------------------------------------------------- spectra
static void fft (std::vector<std::complex<double>>& a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const std::complex<double> wl (std::cos (-2 * M_PI / (double) len), std::sin (-2 * M_PI / (double) len));
        for (size_t i = 0; i < n; i += len)
        {
            std::complex<double> w (1);
            for (size_t k = 0; k < len / 2; ++k) { auto u = a[i + k], v = a[i + k + len / 2] * w; a[i + k] = u + v; a[i + k + len / 2] = u - v; w *= wl; }
        }
    }
}

static std::vector<double> welch (const std::vector<float>& x, int skip, int N = 8192)
{
    std::vector<double> P ((size_t) N / 2 + 1, 0.0);
    std::vector<std::complex<double>> a ((size_t) N);
    int segs = 0;
    for (size_t s = (size_t) skip; s + (size_t) N <= x.size(); s += (size_t) N / 2, ++segs)
    {
        for (int i = 0; i < N; ++i) a[(size_t) i] = x[s + (size_t) i] * (0.5 - 0.5 * std::cos (2 * M_PI * i / N));
        fft (a);
        for (int k = 0; k <= N / 2; ++k) P[(size_t) k] += std::norm (a[(size_t) k]);
    }
    for (auto& v : P) v /= std::max (1, segs);
    return P;
}

struct FoldResult { double broadband, worstThird, worstThirdHz, worstFine, worstFineHz; };

// ITU fold: L + R + 0.707 (C + Ls + Rs + Lsr + Rsr), LFE dropped; vs L + R alone
static FoldResult monoFold (const Buf& o, double sr, int skip)
{
    const size_t n = o[0].size();
    std::vector<float> fold (n), front (n);
    for (size_t i = 0; i < n; ++i)
    {
        front[i] = o[0][i] + o[1][i];
        fold[i] = front[i] + 0.70710678f * (o[2][i] + o[4][i] + o[5][i] + o[6][i] + o[7][i]);
    }
    FoldResult r {};
    r.broadband = rmsDb (fold, skip) - rmsDb (front, skip);
    const int N = 32768;   // 1.5 Hz bins at 48k
    auto Pf = welch (fold, skip, N), Pr = welch (front, skip, N);
    auto band = [&] (double lo, double hi) {
        double a = 0, b = 0;
        for (int k = 1; k <= N / 2; ++k) { const double f = k * sr / N; if (f >= lo && f < hi) { a += Pf[(size_t) k]; b += Pr[(size_t) k]; } }
        return b > 0 ? 10 * std::log10 (a / b) : 0.0;
    };
    r.worstThird = 1e9; r.worstFine = 1e9;
    for (double fc = 50; fc <= 16000; fc *= std::pow (2.0, 1.0 / 3.0))
    {
        const double v = band (fc / std::pow (2.0, 1.0 / 6.0), fc * std::pow (2.0, 1.0 / 6.0));
        if (v < r.worstThird) { r.worstThird = v; r.worstThirdHz = fc; }
    }
    // fine: 1/24-octave bands from 250 Hz (>= 5 bins per band)
    for (double fc = 250; fc <= 16000; fc *= std::pow (2.0, 1.0 / 24.0))
    {
        const double v = band (fc / std::pow (2.0, 1.0 / 48.0), fc * std::pow (2.0, 1.0 / 48.0));
        if (v < r.worstFine) { r.worstFine = v; r.worstFineHz = fc; }
    }
    return r;
}

// same 2nd-order band-pass (300 Hz HP + 3 kHz LP) on every channel, so the width-0 check
// measures the shared signal, not the ring HP / darkness filters by design
static Buf inBand (const Buf& o, double sr)
{
    Buf r = o;
    auto bq = [sr] (std::vector<float>& x, double f, bool hp) {
        const double w0 = 2 * M_PI * f / sr, cw = std::cos (w0), al = std::sin (w0) / (2 * 0.7071067811865476), a0 = 1 + al;
        const double b0 = (hp ? (1 + cw) : (1 - cw)) * 0.5 / a0, b1 = (hp ? -(1 + cw) : (1 - cw)) / a0, b2 = b0, a1 = -2 * cw / a0, a2 = (1 - al) / a0;
        double z1 = 0, z2 = 0;
        for (auto& v : x) { const double y = b0 * v + z1; z1 = b1 * v - a1 * y + z2; z2 = b2 * v - a2 * y; v = (float) y; }
    };
    for (auto& ch : r) { bq (ch, 300, true); bq (ch, 3000, false); }
    return r;
}

static const char* chName[8] = { "L", "R", "C", "LFE", "Ls", "Rs", "Lsr", "Rsr" };

static void corrMatrix (const Buf& o, int skip, double& maxRingVsFront, double& minRingVsFront, double& maxRingVsRing)
{
    maxRingVsFront = 0; minRingVsFront = 1; maxRingVsRing = 0;
    std::printf ("        ");
    for (int c = 0; c < 8; ++c) if (c != 3) std::printf ("%6s", chName[c]);
    std::printf ("\n");
    for (int a = 0; a < 8; ++a)
    {
        if (a == 3) continue;
        std::printf ("    %-4s", chName[a]);
        for (int b = 0; b < 8; ++b)
        {
            if (b == 3) continue;
            const double c = corr (o[a], o[b], skip);
            std::printf ("%6.2f", c);
            if (a >= 4 && b <= 1) { maxRingVsFront = std::max (maxRingVsFront, std::fabs (c)); minRingVsFront = std::min (minRingVsFront, c); }
            if (a >= 4 && b >= 4 && a < b) maxRingVsRing = std::max (maxRingVsRing, std::fabs (c));
        }
        std::printf ("\n");
    }
}

// max |y[n]-y[n-1]| over the ring channels, plus instantaneous pitch spread (cents) on Ls
static void sineStats (const Buf& o, double sr, double hz, int skip, double& maxJump, double& maxCents)
{
    maxJump = 0;
    for (int c = 4; c < 8; ++c)
        for (size_t i = (size_t) skip + 1; i < o[c].size(); ++i) maxJump = std::max (maxJump, (double) std::fabs (o[c][i] - o[c][i - 1]));
    // zero-crossing periods on Ls, averaged over 10 cycles
    std::vector<double> zc;
    const auto& x = o[4];
    for (size_t i = (size_t) skip + 1; i < x.size(); ++i)
        if (x[i - 1] < 0 && x[i] >= 0) zc.push_back ((double) (i - 1) + x[i - 1] / (double) (x[i - 1] - x[i]));
    maxCents = 0;
    for (size_t k = 10; k < zc.size(); ++k)
    {
        const double f = 10.0 * sr / (zc[k] - zc[k - 10]);
        maxCents = std::max (maxCents, std::fabs (1200.0 * std::log2 (f / hz)));
    }
}

int main()
{
    const double SR = 48000.0;
    const int N = (int) (SR * 20);
    const int skip = (int) (SR * 0.5);
    std::vector<float> L, R;

    // ---- seeds ----
    std::printf ("Seeds / determinism\n");
    makeInput (StereoPink, SR, (int) SR * 6, L, R);
    bed::Params p; p.seed = 7; p.drift = 1.0f; p.driftRate = 0.3f;
    auto a = render (p, SR, L, R, 512);
    auto b = render (p, SR, L, R, 512);
    auto c = render (p, SR, L, R, 0);   // random block sizes
    check (sameBits (a, b), "same seed not bit-identical");
    check (sameBits (a, c), "output depends on block size");
    {
        bed::Engine e; e.setParams (p); e.prepare (SR);
        Buf o1 (8, std::vector<float> (L.size())), o2 = o1;
        float* q[8];
        for (int k = 0; k < 8; ++k) q[k] = o1[k].data();
        e.process (L.data(), R.data(), q, (int) L.size());
        e.reset();
        for (int k = 0; k < 8; ++k) q[k] = o2[k].data();
        e.process (L.data(), R.data(), q, (int) L.size());
        check (sameBits (o1, o2), "reset() does not restore the seed state");
        std::printf ("  same seed identical: %s, block-size invariant: %s, reset repeats: %s\n",
                     sameBits (a, b) ? "yes" : "NO", sameBits (a, c) ? "yes" : "NO", sameBits (o1, o2) ? "yes" : "NO");
    }
    p.seed = 8;
    auto d = render (p, SR, L, R, 512);
    double cs = 0; for (int k = 4; k < 8; ++k) cs = std::max (cs, std::fabs (corr (a[k], d[k], skip)));
    check (! sameBits (a, d) && cs < 0.5, "different seeds too similar");
    std::printf ("  seed 7 vs 8: differ, max ring corr between them %.3f\n", cs);

    // ---- NaN / levels across settings and rates ----
    std::printf ("NaN / levels (random settings, 44.1/48/96k, mono + stereo, white + pink)\n");
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        Rng pr (77);
        double worst = 0;
        for (int t = 0; t < 12; ++t)
        {
            bed::Params q;
            q.front = (float) (2 * pr.u()); q.centre = (float) pr.u(); q.sideLevel = (float) (2 * pr.u()); q.rearLevel = (float) (2 * pr.u());
            q.sideWidth = (float) pr.u(); q.rearWidth = (float) pr.u(); q.drift = (float) pr.u(); q.driftRate = (float) (0.02 + 0.28 * pr.u());
            q.depthDark = (float) pr.u(); q.lfe = (float) pr.u(); q.seed = (float) (int) (pr.u() * 1000); q.master = (float) (-24 + 36 * pr.u());
            if (t == 0) q = bed::Params();
            makeInput (t % 2 ? White : StereoPink, sr, (int) (sr * 3), L, R);
            auto o = render (q, sr, L, R, 0, t % 3 == 0);
            double pk = 0;
            check (finite (o, pk), "NaN/Inf");
            worst = std::max (worst, pk / std::pow (10.0, q.master / 20.0));
        }
        // silence stays silent and finite
        std::vector<float> z ((size_t) sr * 2, 0.0f);
        auto o = render (bed::Params(), sr, z, z);
        double pk = 0; check (finite (o, pk) && pk == 0.0, "silence not silent");
        std::printf ("  %6.0f Hz: all finite, worst peak re master %.2f (input peak ~0.3-0.6), silence -> %g\n", sr, worst, pk);
    }

    // ---- default levels ----
    std::printf ("Default-setting channel levels (mono pink in, dBFS RMS)\n");
    makeInput (Pink, SR, N, L, R);
    {
        auto o = render (bed::Params(), SR, L, R);
        std::printf ("  in %.1f |", rmsDb (L, skip));
        for (int k = 0; k < 8; ++k) std::printf (" %s %.1f", chName[k], o[k][skip] == 0 && k == 3 ? -999.0 : rmsDb (o[k], skip));
        std::printf ("\n");
    }

    // ---- mono fold ----
    std::printf ("Mono fold (ITU: C/surr -3 dB, LFE dropped) vs front pair alone, dB (negative = loss)\n");
    struct Case { const char* name; Src src; float sideW, rearW, sideL, rearL, drift; };
    const Case cases[] = {
        { "default, mono pink  ", Pink, 1, 1, 0.8f, 0.7f, 0.3f },
        { "default, mono white ", White, 1, 1, 0.8f, 0.7f, 0.3f },
        { "default, stereo pink", StereoPink, 1, 1, 0.8f, 0.7f, 0.3f },
        { "width 0.5, mono pink", Pink, 0.5f, 0.5f, 0.8f, 0.7f, 0.3f },
        { "width 0, mono pink  ", Pink, 0, 0, 0.8f, 0.7f, 0.3f },
        { "levels 2, drift 1   ", Pink, 1, 1, 2.0f, 2.0f, 1.0f },
        { "levels 2, width .3  ", White, 0.3f, 0.3f, 2.0f, 2.0f, 1.0f },
    };
    double worstLoss = 0;
    for (const auto& cs2 : cases)
    {
        bed::Params q; q.sideWidth = cs2.sideW; q.rearWidth = cs2.rearW; q.sideLevel = cs2.sideL; q.rearLevel = cs2.rearL; q.drift = cs2.drift;
        double fr = 0;
        for (int seed : { 1, 2, 3 })
        {
            q.seed = (float) seed;
            makeInput (cs2.src, SR, N, L, R);
            auto o = render (q, SR, L, R);
            auto f = monoFold (o, SR, skip);
            if (seed == 1)
                std::printf ("  %s  broadband %+5.2f | worst 1/3-oct %+5.2f @ %5.0f Hz | worst 1/24-oct %+5.2f @ %5.0f Hz\n",
                             cs2.name, f.broadband, f.worstThird, f.worstThirdHz, f.worstFine, f.worstFineHz);
            fr = std::min ({ fr, f.broadband, f.worstThird });
            worstLoss = std::min (worstLoss, f.worstFine);
        }
        check (fr > -3.0, "mono fold loses more than 3 dB (broadband or 1/3 octave)");
    }
    std::printf ("  worst 1/24-oct dip over all cases and seeds 1-3: %+.2f dB\n", worstLoss);

    // ---- correlation ----
    for (float w : { 1.0f, 0.0f })
        for (Src s : { Pink, White })
        {
            bed::Params q; q.sideWidth = q.rearWidth = w;
            makeInput (s, SR, N, L, R);
            auto o = render (q, SR, L, R);
            std::printf ("Correlation matrix, width %.0f, mono %s in\n", w, s == Pink ? "pink" : "white");
            double mx, mn, rr;
            corrMatrix (o, skip, mx, mn, rr);
            std::printf ("  ring vs front: max |r| %.3f, min r %.3f; ring vs ring max |r| %.3f\n", mx, mn, rr);
            if (w == 1.0f) { check (mx < 0.3, "ring vs front correlation >= 0.3 at width 1"); check (rr < 0.3, "ring vs ring correlation >= 0.3 at width 1"); }
            else
            {
                auto ib = inBand (o, SR);
                double mn2 = 1;
                for (int k = 4; k < 8; ++k) mn2 = std::min (mn2, corr (ib[k], ib[0], skip));
                std::printf ("  in-band (300 Hz-3 kHz, same filter on all) ring vs front min r %.3f\n", mn2);
                check (mn2 > 0.9, "ring vs front in-band correlation not ~1 at width 0");
            }
        }

    // ---- drift click / pitch ----
    std::printf ("Drift click / pitch test (sine, width 1, rings only)\n");
    for (double hz : { 440.0, 3000.0 })
    {
        makeInput (Sine, SR, N, L, R, hz);
        bed::Params q; q.drift = 0; q.seed = 3;
        auto o0 = render (q, SR, L, R);
        q.drift = 1; q.driftRate = 0.3f;
        auto o1 = render (q, SR, L, R);
        double j0, c0, j1, c1;
        sineStats (o0, SR, hz, skip, j0, c0);
        sineStats (o1, SR, hz, skip, j1, c1);
        std::printf ("  %5.0f Hz: max jump drift 0 %.4f, drift 1 @0.3 Hz %.4f (x%.3f); pitch spread %.2f / %.2f cents\n", hz, j0, j1, j1 / j0, c0, c1);
        check (j1 / j0 < 1.25, "drift adds sample jumps (click)");
        check (c1 < 8.0, "drift pitch deviation > 8 cents");
    }

    // ---- seed change mid-run and parameter jumps ----
    std::printf ("Seed change / parameter jump mid-run (1 kHz sine)\n");
    {
        makeInput (Sine, SR, (int) SR * 4, L, R, 1000.0);
        bed::Engine e; bed::Params q; q.seed = 1; e.setParams (q); e.prepare (SR);
        Buf o (8, std::vector<float> (L.size()));
        float* ptr[8];
        const int blk = 256;
        for (int pos = 0; pos < (int) L.size(); pos += blk)
        {
            if (pos == (int) SR * 1) { q.seed = 2; e.setParams (q); }
            if (pos == (int) SR * 2) { q.sideWidth = 0; q.rearLevel = 2; q.depthDark = 1; q.master = 6; e.setParams (q); }
            if (pos == (int) SR * 3) { q.seed = 99; q.sideWidth = 1; e.setParams (q); }
            for (int k = 0; k < 8; ++k) ptr[k] = o[k].data() + pos;
            e.process (L.data() + pos, R.data() + pos, ptr, std::min (blk, (int) L.size() - pos));
        }
        double jStd = 0, jMax = 0;
        for (int k = 4; k < 8; ++k)
            for (size_t i = (size_t) skip + 1; i < o[k].size(); ++i)
            {
                const double j = std::fabs (o[k][i] - o[k][i - 1]);
                if (i < (size_t) SR) jStd = std::max (jStd, j); else jMax = std::max (jMax, j);
            }
        // steady-state jump of the loudest later state (master +6, rear level 2) bounds the allowed jump
        const double bound = jStd * 2.0 * 2.0 / 0.7 * 1.1;
        std::printf ("  max ring jump before %.4f, through seed swaps / jumps %.4f (bound %.4f)\n", jStd, jMax, bound);
        double pk; check (finite (o, pk), "NaN after seed change");
        check (jMax < bound, "click on seed change / parameter jump");
    }

    // ---- CPU ----
    std::printf ("CPU (stereo pink, 60 s of audio, block 512)\n");
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        makeInput (StereoPink, sr, (int) (sr * 60), L, R);
        double secs = 0;
        bed::Params q; q.drift = 1.0f; q.lfe = 0.5f;
        render (q, sr, L, R, 512, false, &secs);
        std::printf ("  %6.0f Hz: %.1f ms per second of audio (%.2f%% of one core)\n", sr, secs / 60 * 1000, secs / 60 * 100);
    }

    std::printf (failures ? "\n%d FAILURE(S)\n" : "\nALL PASS\n", failures);
    return failures ? 1 : 0;
}
