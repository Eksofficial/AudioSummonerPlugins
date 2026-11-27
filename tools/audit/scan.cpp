// Offline quick scan of one kit plugin's engine (no JUCE). Measurement only.
//   g++ -std=c++17 -O2 -Wall -Wextra -Wshadow -DNS=bst -DHDR='"BeastiaryDsp.h"' -I Common/Source/SummonerKit -I plugins/<g>/<P>/Source tools/audit/scan.cpp -o scan
// NS = the plugin's namespace (needs kParams, kNumParams, presets(), Dsp). Synthetic input only: shows what the engine does with it, not how it sounds.
#include HDR
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

using namespace NS;
namespace
{
    template <class D> auto setTr (D& d, int) -> decltype (d.setTransport (120.0, 0.0, true), void()) { d.setTransport (120.0, 0.0, true); }
    template <class D> void setTr (D&, long) {}
    template <class D> auto proc (D& d, double x, double* o, int) -> decltype (d.process (x, x, o), void()) { d.process (x, x, o); }
    template <class D> void proc (D& d, double x, double* o, long) { double in[sk::MaxOut] = {}; in[0] = in[1] = x; d.processMulti (in, 2, o); }
    constexpr double SR = 48000.0;
    constexpr int BLK = 256;

    struct Rnd { uint64_t s = 12345; double bip() { s = s * 6364136223846793005ULL + 1442695040888963407ULL; return ((s >> 11) * (1.0 / 9007199254740992.0)) * 2.0 - 1.0; } };

    // input: 0 pink-ish bursts, 1 steady 220 Hz sine (-18 dB)
    double inSample (int kind, int i, Rnd& r, double& lp)
    {
        if (kind == 1) return 0.126 * std::sin (6.283185307 * 220.0 * i / SR);
        lp = 0.9 * lp + 0.1 * r.bip();
        const int per = (int) (0.5 * SR);
        return 1.5 * lp * std::exp (-((i % per) / SR) / 0.06);
    }

    struct Result { std::vector<float> l, r; bool nonFinite = false; uint64_t h8 = 1469598103934665603ULL; };

    // render n samples; if jump >= 0, params become `vb` from that sample on (block aligned); nanAt >= 0 injects a NaN / Inf input sample
    Result render (const std::vector<float>& va, const std::vector<float>* vb, int jump, int n, int kind, int nanAt = -1, double bad = NAN)
    {
        auto d = std::make_unique<Dsp>();
        d->prepare (SR); d->regenerate (1u); d->setOutput (sk::OutMode::stereo, 1.0); setTr (*d, 0);
        Result res; res.l.resize ((size_t) n); res.r.resize ((size_t) n);
        Rnd rn; double lp = 0; double out[sk::MaxOut];
        for (int b = 0; b < n; b += BLK)
        {
            d->setParams ((vb != nullptr && b >= jump) ? vb->data() : va.data());
            for (int i = b; i < b + BLK && i < n; ++i)
            {
                double x = inSample (kind, i, rn, lp);
                if (i == nanAt) x = bad;
                for (int c = 0; c < sk::MaxOut; ++c) out[c] = 0.0;
                proc (*d, x, out, 0);
                for (int c = 0; c < sk::MaxOut; ++c) { float f = (float) out[c]; uint32_t u; std::memcpy (&u, &f, 4); res.h8 = (res.h8 ^ u) * 1099511628211ULL; }
                res.l[(size_t) i] = (float) out[0]; res.r[(size_t) i] = (float) out[1];
                if (! std::isfinite (out[0]) || ! std::isfinite (out[1])) res.nonFinite = true;
            }
        }
        return res;
    }

    uint64_t hashOf (const Result& r) { uint64_t h = r.h8; for (size_t i = 0; i < r.l.size(); ++i) { uint32_t a, b; std::memcpy (&a, &r.l[i], 4); std::memcpy (&b, &r.r[i], 4); h = (h ^ a) * 1099511628211ULL; h = (h ^ b) * 1099511628211ULL; } return h; }
    double rmsDb (const Result& r) { double s = 0; for (size_t i = 0; i < r.l.size(); ++i) s += (double) r.l[i] * r.l[i] + (double) r.r[i] * r.r[i]; s /= 2.0 * (double) r.l.size(); return 10.0 * std::log10 (s + 1e-20); }
    double peakDb (const Result& r) { double p = 0; for (size_t i = 0; i < r.l.size(); ++i) p = std::fmax (p, std::fmax (std::fabs (r.l[i]), std::fabs (r.r[i]))); return 20.0 * std::log10 (p + 1e-10); }

    // coarse spectrum: 12 bands (octaves from 62 Hz), mean power via Goertzel-free DFT on 4096-pt Hann frames
    void fft (std::vector<std::complex<double>>& a)
    {
        const size_t n = a.size();
        for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (a[i], a[j]); }
        for (size_t len = 2; len <= n; len <<= 1)
        {
            const std::complex<double> w (std::cos (-6.283185307 / (double) len), std::sin (-6.283185307 / (double) len));
            for (size_t i = 0; i < n; i += len) { std::complex<double> c (1); for (size_t k = 0; k < len / 2; ++k) { auto u = a[i + k], v = a[i + k + len / 2] * c; a[i + k] = u + v; a[i + k + len / 2] = u - v; c *= w; } }
        }
    }
    std::vector<double> bands (const Result& r)
    {
        const int N = 4096; std::vector<double> acc (12, 0.0); int frames = 0;
        for (size_t s = 0; s + N <= r.l.size(); s += N)
        {
            std::vector<std::complex<double>> a ((size_t) N);
            for (int i = 0; i < N; ++i) a[(size_t) i] = 0.5 * ((double) r.l[s + (size_t) i] + r.r[s + (size_t) i]) * (0.5 - 0.5 * std::cos (6.283185307 * i / N));
            fft (a); ++frames;
            for (int k = 1; k < N / 2; ++k) { const double f = k * SR / N; int b = (int) std::floor (std::log2 (f / 62.5)); if (b < 0) b = 0; if (b > 11) b = 11; acc[(size_t) b] += std::norm (a[(size_t) k]); }
        }
        for (auto& v : acc) v = 10.0 * std::log10 (v / std::fmax (1, frames) + 1e-12);
        return acc;
    }
    double maxStep (const Result& r, int from, int to) { double m = 0; for (int i = std::max (1, from); i < to && i < (int) r.l.size(); ++i) m = std::fmax (m, std::fmax (std::fabs ((double) r.l[(size_t) i] - r.l[(size_t) i - 1]), std::fabs ((double) r.r[(size_t) i] - r.r[(size_t) i - 1]))); return m; }
}

int main (int argc, char** argv)
{
    const auto t0 = std::chrono::steady_clock::now();
    const int P = kNumParams; const auto* info = kParams; const auto& pre = presets();
    const int N = (int) (3.0 * SR);
    std::vector<std::string> names; std::vector<std::vector<float>> vals;
    { std::vector<float> d ((size_t) P); for (int i = 0; i < P; ++i) d[(size_t) i] = info[i].def; names.push_back ("(defaults)"); vals.push_back (d); }
    for (auto& p : pre) { names.push_back (p.name); vals.push_back (sk::presetValues (p, info, P)); }
    const int NP = (int) names.size();

    struct Row { double rms, pk; uint64_t h; bool bad; std::vector<double> bd; int atLimit; std::string limits; };
    std::vector<Row> rows;
    for (int k = 0; k < NP; ++k)
    {
        auto r = render (vals[(size_t) k], nullptr, -1, N, 0);
        Row w { rmsDb (r), peakDb (r), hashOf (r), r.nonFinite, bands (r), 0, "" };
        if (k > 0) for (int i = 0; i < P; ++i)
        {
            if (info[i].kind != 0) continue;
            const float v = vals[(size_t) k][(size_t) i];
            if ((v <= info[i].lo || v >= info[i].hi) && info[i].def > info[i].lo && info[i].def < info[i].hi) { ++w.atLimit; if (w.limits.size() < 60) w.limits += std::string (info[i].id) + (v <= info[i].lo ? "=lo " : "=hi "); }
        }
        rows.push_back (w);
    }

    if (argc > 1 && std::strcmp (argv[1], "--hashes") == 0) { for (int k = 0; k < NP; ++k) std::printf ("%s %016llx\n", names[(size_t) k].c_str(), (unsigned long long) rows[(size_t) k].h); return 0; }

    // ---- preset report
    std::vector<double> rm; for (auto& w : rows) rm.push_back (w.rms);
    std::vector<double> srt = rm; std::sort (srt.begin(), srt.end()); const double med = srt[srt.size() / 2];
    int nNF = 0, nClip = 0, nSilent = 0, nOut1 = 0, nLim = 0, nLimPresets = 0, nSame = 0, nNear = 0; std::string worstOut, worstLim, nearEx, sameEx, nfEx, clipEx; double worstDev = 0;
    for (int k = 0; k < NP; ++k)
    {
        auto& w = rows[(size_t) k];
        if (w.bad) { ++nNF; if (nfEx.empty()) nfEx = names[(size_t) k]; }
        if (w.pk > 0.0) { ++nClip; if (clipEx.empty()) clipEx = names[(size_t) k] + " " + std::to_string (w.pk).substr (0, 5) + " dBFS"; }
        if (w.rms < -90) ++nSilent;
        const double dev = w.rms - med; if (std::fabs (dev) > 6.0) { ++nOut1; if (std::fabs (dev) > worstDev) { worstDev = std::fabs (dev); worstOut = names[(size_t) k] + " " + std::to_string (dev).substr (0, 5) + " dB"; } }
        if (w.atLimit) { ++nLimPresets; nLim += w.atLimit; if (worstLim.empty()) worstLim = names[(size_t) k] + ": " + w.limits; }
        for (int j = 0; j < k; ++j)
        {
            if (rows[(size_t) j].h == w.h) { ++nSame; if (sameEx.empty()) sameEx = names[(size_t) k] + " == " + names[(size_t) j]; continue; }
            double dist = 0; for (int b = 0; b < 12; ++b) dist = std::fmax (dist, std::fabs (w.bd[(size_t) b] - rows[(size_t) j].bd[(size_t) b]));
            if (dist < 0.5 && std::fabs (w.rms - rows[(size_t) j].rms) < 0.5) { ++nNear; if (nearEx.empty()) nearEx = names[(size_t) k] + " ~ " + names[(size_t) j] + " (" + std::to_string (dist).substr (0, 4) + " dB)"; }
        }
    }
    std::printf ("PRESETS %d (+defaults)  median rms %.1f dB\n", NP - 1, med);
    std::printf ("  same hash: %d %s\n  near-dup (<0.5 dB all bands and level): %d %s\n", nSame, sameEx.c_str(), nNear, nearEx.c_str());
    std::printf ("  level >6 dB from median (no per-preset target exists; proxy): %d %s\n", nOut1, worstOut.c_str());
    std::printf ("  peak above 0 dBFS: %d %s\n  NaN/Inf: %d %s\n  silent (< -90 dB rms on bursts): %d\n", nClip, clipEx.c_str(), nNF, nfEx.c_str(), nSilent);
    std::printf ("  controls at a range limit: %d in %d presets, e.g. %s\n", nLim, nLimPresets, worstLim.c_str());

    // ---- NaN / Inf input at engine level (the processor's kSanitizeInput guard sits above this)
    for (double bad : { (double) NAN, (double) INFINITY })
    {
        auto r = render (vals[0], nullptr, -1, (int) SR, 0, 5000, bad);
        auto tail = Result{}; bool late = false; for (size_t i = (size_t) SR - 2048; i < r.l.size(); ++i) if (! std::isfinite (r.l[i]) || ! std::isfinite (r.r[i])) late = true;
        std::printf ("INPUT %s at sample 5000 (engine only): output non-finite at any time %s, still non-finite at 1 s: %s\n", std::isnan (bad) ? "NaN" : "Inf", r.nonFinite ? "yes" : "no", late ? "YES" : "no");
    }

    // ---- click scan + no-effect scan on every parameter, from the defaults preset
    std::string clicks, dead; int nClick = 0;
    const auto& base = vals[0];
    const int J = (int) (1.5 * SR) / BLK * BLK;
    auto ctrl = render (base, nullptr, -1, N, 1);
    auto ctrlP = render (base, nullptr, -1, N, 0);
    for (int i = 0; i < P; ++i)
    {
        const auto& pi = info[i];
        float alt;
        if (pi.kind == 1) alt = base[(size_t) i] > 0.5f ? 0.0f : 1.0f;
        else if (pi.kind == 2) alt = base[(size_t) i] + 1.0f > pi.hi ? pi.lo : base[(size_t) i] + 1.0f;
        else alt = (pi.hi - base[(size_t) i]) > (base[(size_t) i] - pi.lo) ? pi.lo + 0.9f * (pi.hi - pi.lo) : pi.lo + 0.1f * (pi.hi - pi.lo);
        auto v2 = base; v2[(size_t) i] = alt;
        auto a = render (base, &v2, J, N, 1);
        const double before = maxStep (a, J - 2400, J), after = maxStep (a, J, J + 240), cb = maxStep (ctrl, J, J + 240);
        auto st = render (v2, nullptr, -1, N, 1);
        const double ratio = after / std::fmax (std::fmax (std::fmax (before, cb), maxStep (st, J, J + 240)), 1e-9);
        if (ratio > 2.0 && after > 1e-4) { ++nClick; if (clicks.size() < 400) { char b[96]; std::snprintf (b, sizeof b, "%s x%.1f; ", pi.id, ratio); clicks += b; } }
        auto s = render (v2, nullptr, -1, N, 0);
        if (hashOf (s) == hashOf (ctrlP) && pi.automatable) { if (dead.size() < 500) dead += std::string (pi.id) + " "; }
    }
    std::printf ("CLICKS (steady 220 Hz, param jumps mid-stream; 5 ms max step after the jump over the larger of: before it, no jump, same value held all along; >2 only): %d  %s\n", nClick, clicks.c_str());
    std::printf ("NO EFFECT on burst render (param moved far from default, output bit-identical; suspects only): %s\n", dead.empty() ? "none" : dead.c_str());
    std::printf ("SCAN TIME %.1f s, %d params, %d presets\n", std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), P, NP - 1);
    return 0;
}
