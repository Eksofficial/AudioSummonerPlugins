// Shared by Gradient's offline tests: synthetic layers and measures.
#pragma once
#include "GradientDsp.h"
#include <chrono>
#include <cstdio>
#include <string>

static int fails = 0, checks = 0;
#define CHECK(c) do { ++checks; if (! (c)) { ++fails; std::printf ("  FAIL line %d: %s\n", __LINE__, #c); } } while (0)
using namespace grd;

struct Tone { double hz, bright, noise, wobble; unsigned seed; double secs = 5, amp = 0.3; double centre = 0; };
// a harmonic sound with random phases, a tilt (or a resonance at `centre`), a wandering pitch and some noise; stereo differs a little
static Source tone (const Tone& t, double sr)
{
    Source s; const int n = (int) (t.secs * sr);
    s.L.resize ((size_t) n); s.R.resize ((size_t) n);
    sk::Rng r; r.seed (t.seed);
    const int H = std::min (160, (int) (0.45 * sr / t.hz));
    std::vector<double> ph, am, pr; double e = 0;
    for (int h = 1; h <= H; ++h)
    {
        const double f = h * t.hz;
        double a = t.centre > 0 ? std::exp (-std::pow (std::log2 (f / t.centre) / 0.7, 2.0)) + 0.01 / h : 1.0 / (1 + std::pow (f / t.bright, 1.6));
        ph.push_back (kTwoPi * r.uni()); pr.push_back (0.5 * r.bip()); am.push_back (a); e += a * a;
    }
    const double g = t.amp / std::sqrt (e);
    double p = r.uni(), w1 = r.uni(), w2 = r.uni(), lp = 0, lp2 = 0;
    for (int i = 0; i < n; ++i)
    {
        const double sec = i / sr, dev = t.wobble * (std::sin (kTwoPi * (0.7 * sec + w1)) + 0.5 * std::sin (kTwoPi * (2.3 * sec + w2)));
        p += t.hz * (1 + dev) / sr;
        double a = 0, b = 0;
        for (int h = 0; h < H; ++h) { const double q = kTwoPi * p * (h + 1) + ph[(size_t) h]; a += am[(size_t) h] * std::sin (q); if ((i & 0) == 0) b += am[(size_t) h] * std::sin (q + pr[(size_t) h]); }
        lp += 0.2 * (r.bip() - lp); lp2 += 0.2 * (r.bip() - lp2);
        s.L[(size_t) i] = (float) (g * a + t.noise * lp); s.R[(size_t) i] = (float) (g * b + t.noise * lp2);
    }
    s.rehash(); return s;
}
// noise with a colour (one-pole low cut and high cut) and slow swells
static Source noise (double lo, double hi, double amp, unsigned seed, double secs, double sr, double crackle = 0)
{
    Source s; const int n = (int) (secs * sr);
    s.L.resize ((size_t) n); s.R.resize ((size_t) n);
    sk::Rng r; r.seed (seed);
    double a[2] = {}, b[2] = {}, k[2] = {}; const double ca = 1 - std::exp (-kTwoPi * lo / sr), cb = 1 - std::exp (-kTwoPi * hi / sr);
    double e = 1e-9;
    for (int i = 0; i < n; ++i)
    {
        if (crackle > 0 && r.uni() < crackle / sr) k[0] = k[1] = 4 * r.uni();
        for (int c = 0; c < 2; ++c)
        {
            const double x = r.bip() * (1 + k[c]); k[c] *= 0.998;
            a[c] += ca * (x - a[c]); b[c] += cb * (x - a[c] - b[c]);
            const double v = b[c] * (1 + 0.15 * std::sin (kTwoPi * 0.4 * i / sr)); e += v * v;
            (c ? s.R : s.L)[(size_t) i] = (float) v;
        }
    }
    const float g = (float) (amp / std::sqrt (e / (2 * n)));
    for (auto* v : { &s.L, &s.R }) for (auto& x : *v) x *= g;
    s.rehash(); return s;
}
using Sources = std::array<Source, kLayers>;
static std::vector<float> defaults() { std::vector<float> p; for (auto& i : kParams) p.push_back (i.def); return p; }

// short-term levels (dB) of a signal, window and hop in samples
static std::vector<double> levels (const std::vector<float>& x, int win, int hop, int from = 0, int to = -1)
{
    std::vector<double> o; if (to < 0) to = (int) x.size();
    for (int i = from; i + win <= to; i += hop) { double e = 1e-12; for (int k = 0; k < win; ++k) e += (double) x[(size_t) (i + k)] * x[(size_t) (i + k)]; o.push_back (10 * std::log10 (e / win)); }
    return o;
}
inline double spread (const std::vector<double>& v) { double a = 1e9, b = -1e9; for (double x : v) { a = std::min (a, x); b = std::max (b, x); } return b - a; }
inline double mean (const std::vector<double>& v) { double s = 0; for (double x : v) s += x; return v.empty() ? 0 : s / v.size(); }
inline double db (double p) { return 10 * std::log10 (p + 1e-12); }

// An engine with these sounds in its memory and, once built, its set.
struct Rig
{
    Exchange ex; std::unique_ptr<Dsp> d = std::make_unique<Dsp>(); Builder b; std::shared_ptr<Set> set; std::vector<std::shared_ptr<Set>> keep; double sr;
    explicit Rig (double rate) : sr (rate) { d->attach (&ex); d->prepare (rate); d->setTransport (120, 0, false); }
    void load (const Sources& s)
    {
        const int cap = d->memSlotCap();
        for (int i = 0; i < kLayers; ++i)
        {
            const int n = std::min (cap, (int) s[(size_t) i].L.size());
            std::copy (s[(size_t) i].L.begin(), s[(size_t) i].L.begin() + n, d->memAudio().begin() + (long) (2 * i) * cap);
            std::copy (s[(size_t) i].R.begin(), s[(size_t) i].R.begin() + n, d->memAudio().begin() + (long) (2 * i + 1) * cap);
            for (int c = 0; c < 2; ++c) { d->memMeta()[(size_t) (i * 6 + c * 3)] = (float) n; d->memMeta()[(size_t) (i * 6 + c * 3 + 1)] = 1; d->memMeta()[(size_t) (i * 6 + c * 3 + 2)] = n > 0; }
        }
        d->memorySwapped();
    }
    double make (const Sources& s, const std::vector<float>& p, unsigned seed = 1)
    {
        const auto t0 = std::chrono::steady_clock::now();
        set = b.build (s, BuildSettings::from (p.data(), seed), sr); keep.push_back (set);
        ex.latest.store (set.get());
        return std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    }
    void run (const std::vector<float>& p, int n, std::vector<float>& L, std::vector<float>& R, int block = 256)
    {
        L.resize ((size_t) n); R.resize ((size_t) n);
        for (int i = 0; i < n; ++i) { if (i % block == 0) d->setParams (p.data()); double o[8]; d->process (0, 0, o); L[(size_t) i] = (float) o[0]; R[(size_t) i] = (float) o[1]; }
    }
};
