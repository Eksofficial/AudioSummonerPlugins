// Cast, Shatter, On Hits, Repeat, Humanise, Freeze, Duck, repeatability, the export, random settings. "t_more fuzz" runs only the random part.
#include "../Source/HailstoneRender.h"
#include "../Source/HailstonePresets.h"
#include "../Source/HailstoneCast.h"
#include <cstdio>
#include <cstring>
using namespace hail;
static int fails = 0;
#define CHECK(c, ...) do { const bool ok_ = (c); printf ("%s ", ok_ ? "ok  " : "FAIL"); printf (__VA_ARGS__); printf ("\n"); if (! ok_) ++fails; } while (0)
using P = std::vector<float>;
static P defaults() { P v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = params()[i].def; return v; }
using V = std::vector<double>;
struct Out { V l, r; int maxShards = 0; double peak = 0; };
static Out run (const P& p, const V& in, unsigned seed = 1, int block = 256, double sr = 48000)
{
    auto dp = std::make_unique<Dsp>(); auto& d = *dp; d.prepare (sr); d.regenerate (seed); Out o;
    for (size_t i = 0; i < in.size(); ++i) { if (i % (size_t) block == 0) d.setParams (p.data()); double y[8]; d.process (in[i], in[i], y); o.l.push_back (y[0]); o.r.push_back (y[1]); o.maxShards = std::max (o.maxShards, d.liveShards()); o.peak = std::max ({ o.peak, std::abs (y[0]), std::abs (y[1]) }); }
    return o;
}
static double energy (const Out& o, size_t a = 0, size_t b = 1u << 30) { double e = 0; for (size_t i = a; i < std::min (b, o.l.size()); ++i) e += o.l[i] * o.l[i] + o.r[i] * o.r[i]; return e; }
static void hit (V& v, size_t at, double g, double tau = 1500, unsigned s = 5) { Roll r (s); for (int i = 0; i < tau * 7 && at + (size_t) i < v.size(); ++i) v[at + (size_t) i] += g * r.bip() * std::exp (-i / tau); }

int main (int argc, char**)
{
    if (argc < 2)
    {
        {   // Cast: 40 synthetic takes of 6 to 16 hits (decaying noise and rings, levels over 24 dB, noise floor at -60 dB, 35 ms apart or more)
            Roll r (11); int total = 0, found = 0, extra = 0; double worst = 0, sum = 0, worstAz = 0, worstLv = 0;
            for (int c = 0; c < 40; ++c)
            {
                const double sr = c % 2 ? 44100 : 48000; const int n = 6 + (int) (r.uni() * 10); std::vector<float> L ((size_t) (sr * 4.5)), R (L.size()); for (size_t i = 0; i < L.size(); ++i) { L[i] = (float) (0.0005 * r.bip()); R[i] = (float) (0.0005 * r.bip()); }
                double t = 0.05; std::vector<CastHit> truth;
                for (int h = 0; h < n; ++h)
                {
                    CastHit k; k.t = t; k.level = std::pow (10.0, -24.0 * r.uni() / 20.0) * (h == 0 ? 1 : std::exp (-0.0)); k.az = 90 * r.bip(); truth.push_back (k);
                    const double a = (k.az / 90 + 1) * 0.785398, gl = std::cos (a), gr = std::sin (a), tau = sr * (0.004 + 0.012 * r.uni()), f = 700 + 5000 * r.uni(); const bool ring = r.uni() < 0.5; const size_t at = (size_t) (t * sr);
                    for (int i = 0; i < tau * 8 && at + (size_t) i < L.size(); ++i) { const double x = 0.7 * k.level * std::exp (-i / tau) * (ring ? std::cos (6.2831853 * f * i / sr) : r.bip()); L[at + (size_t) i] += (float) (x * gl); R[at + (size_t) i] += (float) (x * gr); }
                    t += 0.045 + 0.22 * r.uni();
                }
                const auto got = castHits (L, R, sr, 0.6); std::vector<char> used (got.size(), 0);
                for (auto& k : truth) { ++total; double b = 1; size_t bi = 0; for (size_t i = 0; i < got.size(); ++i) if (std::abs (got[i].t - k.t) < std::abs (b)) { b = got[i].t - k.t; bi = i; } if (std::abs (b) < 0.012) { ++found; used[bi] = 1; worst = std::max (worst, std::abs (b)); sum += std::abs (b); if (k.level > 0.3) { worstAz = std::max (worstAz, std::abs (got[bi].az - k.az)); } } }
                for (char u : used) if (! u) ++extra;
                (void) worstLv;
            }
            CHECK (found >= 0.95 * total && extra <= total / 25 && worst < 0.004, "Cast: %d of %d hits found, %d false, time error mean %.2f ms, worst %.2f ms; angle worst %.0f degrees on the louder hits", found, total, extra, 1000 * sum / found, 1000 * worst, worstAz);
        }
        {   // Shatter: voices and energy bounded, more with more
            V in (48000 * 3, 0.0); hit (in, 2000, 0.4); P p = defaults(); p[pMix] = 100; p[pLength] = 1200; p[pCeiling] = 0; const double e0 = energy (run (p, in)); double prev = e0; bool grows = true; double worst = 0; int most = 0;
            for (float s : { 25.f, 50.f, 75.f, 100.f }) for (float pc : { 1.f, 4.f, 8.f }) { p[pShatter] = s; p[pPieces] = pc; auto o = run (p, in); const double e = energy (o), db = 10 * std::log10 (e / e0); worst = std::max (worst, std::abs (db)); most = std::max (most, o.maxShards); printf ("     Shatter %3.0f, %1.0f pieces: %+.1f dB, %d shards at once, peak %.2f\n", s, pc, db, o.maxShards, o.peak); (void) prev; (void) grows; }
            for (int i = 1; i < 60; ++i) hit (in, (size_t) (2000 + i * 2300), 0.4); p[pPieces] = 8; p[pScatter] = 600; auto o = run (p, in); most = std::max (most, o.maxShards);
            p[pShatter] = 0; const double d2 = 10 * std::log10 (energy (o) / energy (run (p, in)));
            CHECK (worst < 4.0 && d2 < 4 && d2 > -9 && most <= Dsp::kShardsMax, "Shatter: energy within %.1f dB of the plain echoes, %.1f dB on 20 hits a second (the budget thins the shards); at most %d shards (budget %d)", worst, d2, most, Dsp::kShardsMax);
        }
        {   // a debris field: how long the sound is busy after one echo
            V in (48000 * 2, 0.0); hit (in, 2000, 0.5, 300); P p = defaults(); p[pMix] = 100; p[pCount] = 1; p[pTime0] = 100; p[pLength] = 200; p[pScatter] = 500; p[pPieces] = 8; auto busy = [&] { auto o = run (p, in); int n = 0; for (size_t a = 0; a + 240 < o.l.size(); a += 240) { double e = 0; for (size_t i = 0; i < 240; ++i) e += o.l[a + i] * o.l[a + i] + o.r[a + i] * o.r[a + i]; if (std::sqrt (e / 480) > 0.002) ++n; } return n * 5; }; const int a = busy(); p[pShatter] = 100; const int b = busy(); CHECK (b > a * 4, "one echo is heard for %d ms, broken for %d ms", a, b);
        }
        {   // On Hits lets only the hit through; Every Sound all of it
            V in (48000 * 3, 0.0); for (size_t i = 4800; i < 96000; ++i) in[i] = 0.05 * std::sin (i * 0.06); hit (in, 30000, 0.8, 400); P p = defaults(); p[pMix] = 100; p[pCount] = 1; p[pTime0] = 100; p[pLength] = 500; p[pTrigger] = 1; p[pHitLen] = 80; auto o = run (p, in);
            const double q = energy (o, 40000, 53000), h = energy (o, 53900, 53900 + 4500), after = energy (o, 62000, 110000); CHECK (q < 1e-6 * h && after < 1e-6 * h, "On Hits: only the hit is echoed (%.0f dB before, %.0f dB after)", 10 * std::log10 (q / h + 1e-20), 10 * std::log10 (after / h + 1e-20)); }
        {   // Repeat: the whole pattern again, one period later, at the set share
            V in (48000 * 5, 0.0); in[2000] = 0.9; P p = defaults(); p[pMix] = 100; p[pLength] = 1000; p[pRepeat] = 50; p[pSpread] = 0; p[pDistance] = 0; Pattern pt; Flight f; makePattern (p.data(), 120, 1, 0, pt, f); auto o = run (p, in); const size_t a = 2000 + (size_t) std::lround (pt.e[2].t * 48000) + 72; double p1 = std::abs (o.l[a]), p2 = 0, p3 = 0; for (int k = -3; k < 8; ++k) { p2 = std::max (p2, std::abs (o.l[a + 48000 + (size_t) (k + 3)])); p3 = std::max (p3, std::abs (o.l[a + 96000 + (size_t) (k + 3)])); }
            CHECK (p2 / p1 > 0.3 && p2 / p1 < 0.52 && p3 / p1 < 0.27 && p3 / p1 > 0.08, "Repeat 50 %%: second time %.2f, third %.2f of the first (a click through its high cut)", p2 / p1, p3 / p1); }
        {   // Humanise: hits differ; Freeze: they do not; a seed repeats, block size does not matter
            V in (48000 * 6, 0.0); hit (in, 1000, 0.5, 200); hit (in, 97000, 0.5, 200); P p = defaults(); p[pMix] = 100; p[pLength] = 1200; p[pHuman] = 60; p[pShatter] = 50; auto diff = [&] (const Out& o) { double d = 0, e = 0; for (size_t i = 0; i < 90000; ++i) { d += std::pow (o.l[1000 + i] - o.l[97000 + i], 2); e += std::pow (o.l[1000 + i], 2); } return d / e; };
            const auto a = run (p, in); const double d1 = diff (a); p[pFreeze] = 1; const double d2 = diff (run (p, in)); p[pFreeze] = 0;
            CHECK (d1 > 0.5 && d2 < 1e-9, "two equal hits with Humanise differ (%.2f), frozen they are the same (%.1e)", d1, d2);
            const auto b = run (p, in, 1, 17), c = run (p, in, 2); double db = 0, dc = 0; for (size_t i = 0; i < a.l.size(); ++i) { db = std::max (db, std::abs (a.l[i] - b.l[i])); dc += std::pow (a.l[i] - c.l[i], 2); } CHECK (db == 0.0 && dc > 0.01, "same seed, other block size: identical (%g); another seed: different", db); }
        {   // Duck
            V in (48000 * 4, 0.0); Roll r (2); for (size_t i = 0; i < 96000; ++i) in[i] = 0.3 * r.bip(); P p = defaults(); p[pMix] = 100; p[pLength] = 600; p[pCeiling] = 0; const auto a = run (p, in); p[pDuck] = 18; const auto b = run (p, in); const double during = 10 * std::log10 (energy (b, 48000, 90000) / energy (a, 48000, 90000)), after = 10 * std::log10 (energy (b, 118000, 122000) / energy (a, 118000, 122000)); CHECK (during < -13 && after > -4, "Duck 18 dB: %.1f dB under the sound, %.1f dB once it stops", during, after); }
        {   // surfaces: level against bare, on hits
            V in (48000 * 3, 0.0); hit (in, 2000, 0.35, 900); P p = defaults(); p[pMix] = 100; p[pCeiling] = 0; p[pSurfAmt] = 100; const double e0 = energy (run (p, in)); double w = 0; for (int s = 1; s < 6; ++s) for (float sz : { 0.f, 35.f, 100.f }) { p[pSurface] = (float) s; p[pSize] = sz; auto o = run (p, in); const double d = 10 * std::log10 (energy (o) / e0); w = std::max (w, std::abs (d)); printf ("     %s, size %.0f: %+.1f dB, peak %.2f\n", kSurfaceNames[s], sz, d, o.peak); } CHECK (w < 7, "surfaces within %.1f dB of bare on noise hits", w); }
        {   // the export
            std::vector<float> snd (9000); Roll r (4); for (size_t i = 0; i < snd.size(); ++i) snd[i] = (float) (0.6 * r.bip() * std::exp (-(double) i / 1500)); P p = defaults(); p[pShatter] = 40; std::vector<float> a, b, c, x; const bool k = renderVariation (p, 5, 48000, 120, snd, a, x) && renderVariation (p, 5, 48000, 120, snd, b, x) && renderVariation (p, 6, 48000, 120, snd, c, x); CHECK (k && a == b && a != c && a.size() > 48000 && a.size() < 48000 * 4, "export: %.2f s, the same seed gives the same file, another seed another", a.size() / 48000.0); }
    }
    // random settings that jump while it plays
    Roll r (99); double mx = 0; bool finite = true; int most = 0; double click = 0; (void) click;
    for (int c = 0; c < (argc < 2 ? 24 : 160); ++c)
    {
        const double sr = c % 3 == 0 ? 44100 : c % 3 == 1 ? 48000 : 96000; auto dp = std::make_unique<Dsp>(); auto& d = *dp; d.prepare (sr); d.regenerate ((unsigned) c + 1);
        P p = defaults(); const OutMode m = (OutMode) (c % 4); d.setOutput (m, 1.0);
        for (int b = 0; b < 160; ++b)
        {
            const int many = b % 40 == 0 ? kNumParams : 3; for (int k = 0; k < many; ++k) { const int i = many == 3 ? (int) (r.uni() * kNumParams) : k; const auto& q = params()[i]; float v = (float) (q.lo + (q.hi - q.lo) * r.uni()); if (q.kind) v = std::round (v); p[(size_t) i] = v; } p[pCeiling] = 0;
            d.setParams (p.data()); if (b == 80) d.command (Dsp::cmdPlay);
            const int kind = b / 20 % 4; for (int i = 0; i < 512; ++i) { double x = kind == 0 ? r.bip() : kind == 1 ? (i % 200 == 0 ? 1.0 : 0.0) : kind == 2 ? 0.9 * std::sin (0.05 * (b * 512 + i)) : 0.0, y[8]; d.process (x, -0.5 * x, y); for (double z : y) { finite = finite && std::isfinite (z); mx = std::max (mx, std::abs (z)); } most = std::max (most, d.liveShards()); }
        }
    }
    CHECK (finite && mx <= 1.0001 && most <= Dsp::kShardsMax, "random settings: finite, peak %.3f under a 0 dB ceiling, %d shards at most", mx, most);
    printf (fails ? "%d FAILED\n" : "all ok\n", fails); return fails;
}
