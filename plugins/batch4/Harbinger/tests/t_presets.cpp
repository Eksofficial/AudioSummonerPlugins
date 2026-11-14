// Harbinger preset test: renders every preset (stereo, fixed seed) and measures how different they are, how loud, how safe.
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch4/Harbinger/Source plugins/batch4/Harbinger/tests/t_presets.cpp -o presets
//   ./presets            diversity (pairwise distance), loudness spread, peaks, NaN, determinism; exits 1 on a failed check
//   ./presets calib      also prints the Output each preset needs to land on the reference loudness
//   ./presets matrix     also prints each preset's three nearest neighbours
//   ./presets recipe     also renders every engine layer alone and reports which sources make each preset (and how alike the recipes are)
// The features (per render): band shape (20 log bands, 40 Hz - 16 kHz) of the build, the impact (first 0.3 s) and the tail,
// the spectral centroid over the build and after the hit, the envelope over the build and after the hit, stereo width,
// flatness (noise vs tone), crest and attack of the impact, the build length and the tail's decay. Each feature is divided by a
// unit (6 dB, half an octave ...), the distance is the RMS over feature groups: 1.0 = presets differ by about one unit everywhere.
#include "HarbingerDsp.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
using namespace hrb;
static const double SR = 48000.0;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

// ---- the thresholds this test enforces
static const double kMinNearest = 0.75;      // every preset's nearest neighbour at least this far (all features)
static const double kMinTimbre = 0.45;       // ... and at least this far in timbre alone (no timing: band shapes, centroids, flatness, width, crest)
static const double kRefLufs = -16.0;        // the reference loudness (integrated, BS.1770 as in HarbingerLoud.h)
static const double kLufsTol = 2.0;          // every preset within +-2 dB of the median
static const int kMinPresets = 60;

static void fft (std::vector<double>& re, std::vector<double>& im)
{
    const int N = (int) re.size();
    for (int i = 1, j = 0; i < N; ++i) { int bit = N >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) { std::swap (re[(size_t) i], re[(size_t) j]); std::swap (im[(size_t) i], im[(size_t) j]); } }
    for (int len = 2; len <= N; len <<= 1)
    {
        const double ang = -6.283185307179586 / len;
        for (int i = 0; i < N; i += len)
            for (int k = 0; k < len / 2; ++k)
            {
                const double wr = std::cos (ang * k), wi = std::sin (ang * k);
                const size_t a = (size_t) (i + k), b = (size_t) (i + k + len / 2);
                const double vr = re[b] * wr - im[b] * wi, vi = re[b] * wi + im[b] * wr;
                re[b] = re[a] - vr; im[b] = im[a] - vi; re[a] += vr; im[a] += vi;
            }
    }
}

struct Frame { double band[20]; double rms, cent, flat, side; };
struct Feat { std::vector<std::vector<double>> g; std::vector<bool> timbre; };      // feature groups (already divided by their units); timbre: not about timing

static const int kN = 2048, kHop = 1024, kBands = 20;

static std::vector<Frame> frames (const std::vector<float>& L, const std::vector<float>& R)
{
    std::vector<Frame> out;
    std::vector<double> re (kN), im (kN), win (kN);
    for (int i = 0; i < kN; ++i) win[(size_t) i] = 0.5 - 0.5 * std::cos (6.283185307179586 * i / kN);
    double edges[kBands + 1];
    for (int b = 0; b <= kBands; ++b) edges[b] = 40.0 * std::pow (16000.0 / 40.0, (double) b / kBands);
    const int n = (int) L.size();
    for (int s0 = 0; s0 + kN <= n + kN / 2; s0 += kHop)
    {
        Frame f {};
        double sm = 0, ss = 0;
        for (int i = 0; i < kN; ++i)
        {
            const int k = s0 + i;
            const double l = k < n ? L[(size_t) k] : 0.0, r = k < n ? R[(size_t) k] : 0.0;
            const double m = 0.5 * (l + r), s = 0.5 * (l - r);
            sm += m * m; ss += s * s;
            re[(size_t) i] = m * win[(size_t) i]; im[(size_t) i] = 0.0;
        }
        fft (re, im);
        double tot = 0, cw = 0, lg = 0; int nb = 0;
        double be[kBands] = {};
        for (int i = 1; i < kN / 2; ++i)
        {
            const double hz = i * SR / kN, p = re[(size_t) i] * re[(size_t) i] + im[(size_t) i] * im[(size_t) i];
            tot += p; cw += p * hz;
            if (hz > 40.0 && hz < 16000.0) { lg += std::log (p + 1e-20); ++nb; }
            for (int b = 0; b < kBands; ++b) if (hz >= edges[b] && hz < edges[b + 1]) { be[b] += p; break; }
        }
        for (int b = 0; b < kBands; ++b) f.band[b] = be[b];
        f.rms = std::sqrt ((sm + ss) / kN);
        f.cent = tot > 1e-14 ? cw / tot : 0.0;
        f.flat = (tot > 1e-14 && nb > 0) ? std::exp (lg / nb) / (tot / (kN / 2)) : 0.0;
        f.side = sm > 1e-14 ? ss / sm : 0.0;
        out.push_back (f);
    }
    return out;
}

static double db (double p) { return 10.0 * std::log10 (std::max (p, 1e-14)); }

static Feat features (const RenderOut& ro)
{
    const auto& L = ro.ch[0]; const auto& R = ro.ch[1];
    auto fr = frames (L, R);
    const int nf = (int) fr.size();
    const int hitF = std::max (0, std::min (nf - 1, ro.hit / kHop));
    const int impF = std::min (nf, hitF + (int) (0.3 * SR / kHop) + 1);
    double pkRms = 1e-9, pkBand = 1e-20;
    for (auto& f : fr) { pkRms = std::max (pkRms, f.rms); for (double b : f.band) pkBand = std::max (pkBand, b); }
    const double silent = pkRms * 0.001;          // -60 dB under the loudest frame
    Feat F;
    // band shape of a segment, relative to the file's loudest band (dB / 6, floor -72 dB)
    auto bandSeg = [&] (int a, int b)
    {
        std::vector<double> v ((size_t) kBands, -12.0);
        if (b <= a) return v;
        for (int k = 0; k < kBands; ++k) { double s = 0; for (int i = a; i < b; ++i) s += fr[(size_t) i].band[k]; v[(size_t) k] = std::max (-72.0, db (s / (b - a) / pkBand)) / 6.0; }
        return v;
    };
    F.g.push_back (bandSeg (0, hitF)); F.timbre.push_back (true);
    F.g.push_back (bandSeg (hitF, impF)); F.timbre.push_back (true);
    F.g.push_back (bandSeg (impF, nf)); F.timbre.push_back (true);
    // centroid (log2 Hz / 0.5, silence = 30 Hz) and envelope (dB / 6, floor -72) at fixed points
    auto at = [&] (int i, std::vector<double>& cen, std::vector<double>& env)
    {
        i = std::max (0, std::min (nf - 1, i));
        const auto& f = fr[(size_t) i];
        cen.push_back (std::log2 (f.rms > silent && f.cent > 30.0 ? f.cent : 30.0) / 0.5);
        env.push_back (std::max (-72.0, 20.0 * std::log10 (std::max (f.rms, 1e-12) / pkRms)) / 6.0);
    };
    std::vector<double> cb, eb, ca, ea;
    for (int k = 0; k < 10; ++k) at ((int) (hitF * (k + 0.5) / 10.0), cb, eb);
    for (double t : { 0.0, 0.03, 0.08, 0.15, 0.3, 0.6, 1.0, 1.6, 2.5, 4.0 }) at (hitF + (int) (t * SR / kHop), ca, ea);
    F.g.push_back (cb); F.g.push_back (eb); F.g.push_back (ca); F.g.push_back (ea);
    F.timbre.push_back (true); F.timbre.push_back (false); F.timbre.push_back (true); F.timbre.push_back (false);
    // scalars
    auto avg = [&] (int a, int b, int what)
    {
        double s = 0, w = 0;
        for (int i = std::max (0, a); i < std::min (nf, b); ++i) { const auto& f = fr[(size_t) i]; if (f.rms < silent) continue; const double x = what == 0 ? f.flat : f.side; s += x * f.rms; w += f.rms; }
        return w > 0 ? s / w : 0.0;
    };
    std::vector<double> sc, st;
    st.push_back (std::log2 (std::max (0.05, ro.hit / SR)) / 1.0);                                       // build length (octaves)
    sc.push_back (10.0 * std::log10 (avg (0, hitF, 1) + 1e-3) / 6.0);                                     // width of the build
    sc.push_back (10.0 * std::log10 (avg (hitF, nf, 1) + 1e-3) / 6.0);                                    // width after the hit
    sc.push_back (10.0 * std::log10 (avg (0, hitF, 0) + 1e-4) / 6.0);                                     // flatness of the build
    sc.push_back (10.0 * std::log10 (avg (hitF, nf, 0) + 1e-4) / 6.0);                                    // flatness after the hit
    {
        // impact crest (peak / RMS over 0.3 s) and attack (time to 90 % of the impact's peak)
        double pk = 0, ss = 0; int pkAt = 0; const int a = ro.hit, b = std::min ((int) L.size(), ro.hit + (int) (0.3 * SR));
        for (int i = a; i < b; ++i) { const double v = std::max (std::abs (L[(size_t) i]), std::abs (R[(size_t) i])); ss += v * v; if (v > pk) pk = v; }
        for (int i = a; i < b; ++i) if (std::max (std::abs (L[(size_t) i]), std::abs (R[(size_t) i])) >= 0.9 * pk) { pkAt = i - a; break; }
        const double r = b > a ? std::sqrt (ss / (b - a)) : 0.0;
        sc.push_back ((pk > 1e-6 ? 20.0 * std::log10 (pk / std::max (r, 1e-9)) : 0.0) / 3.0);
        st.push_back (std::log2 (1.0 + pkAt / SR * 1000.0) / 1.0);
    }
    {
        // tail decay: time from the hit until the envelope stays 30 dB under its post-hit peak (octaves of seconds)
        double pk = 1e-12; for (int i = hitF; i < nf; ++i) pk = std::max (pk, fr[(size_t) i].rms);
        int last = hitF; for (int i = hitF; i < nf; ++i) if (fr[(size_t) i].rms > pk * 0.0316) last = i;
        st.push_back (std::log2 (0.05 + (last - hitF) * (double) kHop / SR) / 1.0);
        // energy in the build vs after the hit
        double eb2 = 1e-12, ea2 = 1e-12; for (int i = 0; i < nf; ++i) (i < hitF ? eb2 : ea2) += fr[(size_t) i].rms * fr[(size_t) i].rms;
        st.push_back (10.0 * std::log10 (eb2 / ea2) / 6.0);
    }
    F.g.push_back (sc); F.timbre.push_back (true);
    F.g.push_back (st); F.timbre.push_back (false);
    return F;
}

static double distance (const Feat& a, const Feat& b, bool timbreOnly = false)
{
    double tot = 0; int ng = 0;
    for (size_t g = 0; g < a.g.size(); ++g)
    {
        if (timbreOnly && ! a.timbre[g]) continue;
        double s = 0; const size_t n = a.g[g].size();
        for (size_t i = 0; i < n; ++i) { const double d = a.g[g][i] - b.g[g][i]; s += d * d; }
        tot += n ? s / n : 0.0; ++ng;
    }
    return std::sqrt (tot / std::max (1, ng));
}

static bool finite (const RenderOut& ro, double& pk)
{
    pk = 0;
    for (auto& c : ro.ch) for (float v : c) { if (! std::isfinite (v)) return false; pk = std::max (pk, (double) std::abs (v)); }
    return true;
}

int main (int argc, char** argv)
{
    const bool calib = argc > 1 && std::strcmp (argv[1], "calib") == 0;
    const bool matrix = argc > 1 && std::strcmp (argv[1], "matrix") == 0;
    const bool recipe = argc > 1 && std::strcmp (argv[1], "recipe") == 0;
    const auto& P = presets();
    const int n = (int) P.size();
    std::vector<Feat> F ((size_t) n);
    std::vector<double> lufs ((size_t) n), peak ((size_t) n), secs ((size_t) n);
    double renderSec = 0, audioSec = 0;
    for (int i = 0; i < n; ++i)
    {
        auto p = sk::presetValues (P[(size_t) i], kParams, kNumParams);
        p[pFormat] = 1;      // stereo
        RenderOut ro;
        const auto t0 = std::chrono::steady_clock::now();
        const bool ok = renderFile (p, 1234u, SR, 0, 120.0, {}, {}, nullptr, ro);
        const double el = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        CHECK (ok && ro.ch.size() == 2, "%s: render failed", P[(size_t) i].name);
        if (! ok) continue;
        renderSec += el; audioSec += ro.ch[0].size() / SR; secs[(size_t) i] = ro.ch[0].size() / SR;
        double pk = 0;
        CHECK (finite (ro, pk), "%s: NaN / inf", P[(size_t) i].name);
        peak[(size_t) i] = pk;
        lufs[(size_t) i] = loud::integrated (ro.ch, SR);
        CHECK (pk <= sk::dbToLin (p[pCeiling]) * 1.001, "%s: peak %.3f over the ceiling", P[(size_t) i].name, pk);
        F[(size_t) i] = features (ro);
    }
    // determinism: the same seed repeats, another seed differs
    {
        auto p = sk::presetValues (P[(size_t) (n - 1)], kParams, kNumParams); p[pFormat] = 1;
        RenderOut a, b, c; renderFile (p, 77u, SR, 0, 120.0, {}, {}, nullptr, a); renderFile (p, 77u, SR, 0, 120.0, {}, {}, nullptr, b); renderFile (p, 78u, SR, 0, 120.0, {}, {}, nullptr, c);
        CHECK (a.ch == b.ch, "same seed does not repeat");
        CHECK (a.ch != c.ch, "another seed gives the same render");
    }
    if (recipe)
    {
        // which engine layers carry each preset: energy of every layer alone, as a share of the sum
        std::vector<std::vector<double>> R ((size_t) n, std::vector<double> ((size_t) kLayers, 0.0));
        for (int i = 0; i < n; ++i)
        {
            auto p = sk::presetValues (P[(size_t) i], kParams, kNumParams); p[pFormat] = 1; p[pCeiling] = 0; p[pThick] = 0;
            double tot = 0;
            for (int l = 0; l < kLayers; ++l)
            {
                RenderOut ro; renderFile (p, 1234u, SR, 0, 120.0, {}, {}, nullptr, ro, 1u << l);
                double e = 0; for (auto& c : ro.ch) for (float v : c) e += (double) v * v;
                R[(size_t) i][(size_t) l] = e; tot += e;
            }
            std::printf ("%-40s", P[(size_t) i].name);
            for (int l = 0; l < kLayers; ++l) { R[(size_t) i][(size_t) l] /= std::max (1e-12, tot); if (R[(size_t) i][(size_t) l] > 0.03) std::printf (" %s %.0f%%", kLayerNames[l], 100 * R[(size_t) i][(size_t) l]); }
            std::printf ("\n");
        }
        double cs = 0; int np = 0;
        for (int i = 0; i < n; ++i) for (int j = i + 1; j < n; ++j)
        {
            double d = 0, a = 0, b = 0; for (int l = 0; l < kLayers; ++l) { d += R[(size_t) i][(size_t) l] * R[(size_t) j][(size_t) l]; a += R[(size_t) i][(size_t) l] * R[(size_t) i][(size_t) l]; b += R[(size_t) j][(size_t) l] * R[(size_t) j][(size_t) l]; }
            cs += d / std::sqrt (std::max (1e-12, a * b)); ++np;
        }
        std::printf ("recipe similarity (cosine of the layer-energy shares, 1 = the same sources in the same balance): mean %.2f over %d pairs\n\n", cs / std::max (1, np), np);
    }
    // pairwise distances
    std::vector<std::vector<double>> D ((size_t) n, std::vector<double> ((size_t) n, 0.0)), T = D;
    double sum = 0, mn = 1e9, tsum = 0, tmn = 1e9; int pairs = 0, ia = 0, ib = 0, ta = 0, tb = 0;
    for (int i = 0; i < n; ++i) for (int j = i + 1; j < n; ++j)
    {
        const double d = distance (F[(size_t) i], F[(size_t) j]); D[(size_t) i][(size_t) j] = D[(size_t) j][(size_t) i] = d;
        const double t = distance (F[(size_t) i], F[(size_t) j], true); T[(size_t) i][(size_t) j] = T[(size_t) j][(size_t) i] = t;
        sum += d; tsum += t; ++pairs; if (d < mn) { mn = d; ia = i; ib = j; } if (t < tmn) { tmn = t; ta = i; tb = j; }
    }
    std::vector<double> sorted (lufs); std::sort (sorted.begin(), sorted.end());
    const double med = sorted[(size_t) (n / 2)];
    int below = 0, tbelow = 0; double nnSum = 0, tnnSum = 0;
    for (int i = 0; i < n; ++i)
    {
        int nn = -1, tn = -1; double nd = 1e9, td = 1e9;
        for (int j = 0; j < n; ++j) if (j != i && D[(size_t) i][(size_t) j] < nd) { nd = D[(size_t) i][(size_t) j]; nn = j; }
        for (int j = 0; j < n; ++j) if (j != i && T[(size_t) i][(size_t) j] < td) { td = T[(size_t) i][(size_t) j]; tn = j; }
        nnSum += nd; if (nd < kMinNearest) ++below;
        tnnSum += td; if (td < kMinTimbre) ++tbelow;
        std::printf ("%-40s %5.1fs %6.1f LUFS pk %.2f  nearest %.2f (%s)  timbre %.2f (%s)\n", P[(size_t) i].name, secs[(size_t) i], lufs[(size_t) i], peak[(size_t) i], nd, nn >= 0 ? P[(size_t) nn].name : "-", td, tn >= 0 ? P[(size_t) tn].name : "-");
        CHECK (td >= kMinTimbre, "%s: timbre too close to %s (%.2f < %.2f)", P[(size_t) i].name, tn >= 0 ? P[(size_t) tn].name : "-", td, kMinTimbre);
        if (matrix)
        {
            std::vector<std::pair<double, int>> v; for (int j = 0; j < n; ++j) if (j != i) v.push_back ({ D[(size_t) i][(size_t) j], j });
            std::sort (v.begin(), v.end());
            for (int k = 0; k < 3 && k < (int) v.size(); ++k) std::printf ("      %.2f %s\n", v[(size_t) k].first, P[(size_t) v[(size_t) k].second].name);
        }
        if (calib) { auto pv = sk::presetValues (P[(size_t) i], kParams, kNumParams); std::printf ("      calib: Output %+.1f dB (now %+.1f) to land on %.0f LUFS\n", pv[pOutput] + kRefLufs - lufs[(size_t) i], pv[pOutput], kRefLufs); }
        CHECK (nd >= kMinNearest, "%s: too close to %s (%.2f < %.2f)", P[(size_t) i].name, nn >= 0 ? P[(size_t) nn].name : "-", nd, kMinNearest);
        CHECK (std::abs (lufs[(size_t) i] - med) <= kLufsTol, "%s: %.1f LUFS, more than %.0f dB from the median %.1f", P[(size_t) i].name, lufs[(size_t) i], kLufsTol, med);
    }
    CHECK (n >= kMinPresets, "only %d presets (want %d)", n, kMinPresets);
    std::printf ("\n%d presets. pairwise distance: mean %.2f, min %.2f (%s / %s); mean nearest neighbour %.2f; %d below %.2f\n",
                 n, sum / std::max (1, pairs), mn, P[(size_t) ia].name, P[(size_t) ib].name, nnSum / n, below, kMinNearest);
    std::printf ("timbre only: mean %.2f, min %.2f (%s / %s); mean nearest neighbour %.2f; %d below %.2f\n",
                 tsum / std::max (1, pairs), tmn, P[(size_t) ta].name, P[(size_t) tb].name, tnnSum / n, tbelow, kMinTimbre);
    std::printf ("loudness: median %.1f LUFS, range %.1f .. %.1f (spread %.1f dB)\n", med, sorted.front(), sorted.back(), sorted.back() - sorted.front());
    std::printf ("render speed: %.0fx real time (%.1f s of audio in %.2f s)\n", audioSec / std::max (1e-9, renderSec), audioSec, renderSec);
    CHECK (audioSec / std::max (1e-9, renderSec) > 20.0, "renders slower than 20x real time");
    std::printf ("%s (%d failed checks)\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}
