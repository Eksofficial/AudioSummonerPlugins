// Ashes preset audit (offline, built-in sounds): renders every factory preset on a note and a chord, reports
// silence, non-finite output, peak over the ceiling, loudness spread and near-duplicate pairs.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Ashes/Source plugins/instruments/Ashes/tests/preset_audit.cpp -o /tmp/ashes_presets
#include "AshesDsp.h"
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>
using namespace ash;

struct R { std::vector<float> L, R; };
static R render (const std::vector<float>& p, int sound)
{
    auto d = std::make_unique<Dsp>(); const double sr = 48000.0;
    d->prepare (sr); d->regenerate (7); d->setParams (p.data());
    double out[8]; R r;
    const int notes[3] = { 52, 59, 64 };
    for (int n : notes) d->midiEvent (1, 1, n, 100);
    const int N = (int) (sr * 3.0), rel = (int) (sr * 2.0);
    for (int i = 0; i < N; ++i)
    {
        if (i == rel) for (int n : notes) d->midiEvent (2, 1, n, 0);
        if ((i & 63) == 0) d->setParams (p.data());
        d->process (0, 0, out); r.L.push_back ((float) out[0]); r.R.push_back ((float) out[1]);
    }
    (void) sound;
    return r;
}
static double rms (const std::vector<float>& x, size_t a, size_t b) { double e = 0; for (size_t i = a; i < b; ++i) e += (double) x[i] * x[i]; return std::sqrt (e / (double) (b - a)); }

int main (int argc, char** argv)
{
    const float outOff = argc > 1 ? (float) std::atof (argv[1]) : 0.0f;   // optional Output offset (dB) added to every preset, to see the level before the limiter
    const auto& ps = presets(); const int n = (int) ps.size();
    std::vector<std::vector<double>> feat (n); std::vector<double> lvl (n);
    for (int k = 0; k < n; ++k)
    {
        std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def;
        for (auto& pv : ps[(size_t) k].values) v[(size_t) pv.first] = pv.second;
        v[pOutput] += outOff;
        auto r = render (v, 0);
        float pk = 0; bool fin = true; for (size_t i = 0; i < r.L.size(); ++i) { pk = std::max ({ pk, std::abs (r.L[i]), std::abs (r.R[i]) }); if (! std::isfinite (r.L[i]) || ! std::isfinite (r.R[i])) fin = false; }
        double lv = 0; for (size_t a = 0; a + 24000 <= 96000; a += 4800) lv = std::max (lv, rms (r.L, a, a + 24000));   // loudest half second while held
        const double tail = rms (r.L, 140000, 144000);
        lvl[(size_t) k] = 20 * std::log10 (lv + 1e-12);
        // feature: 12 chunks of rms (dB) of the held part, for duplicate detection
        for (int c = 0; c < 20; ++c) feat[(size_t) k].push_back (20 * std::log10 (rms (r.L, (size_t) (c * 7200), (size_t) (c * 7200 + 7200)) + 1e-6));
        // spectral tilt feature: zero-crossing rate
        size_t zc = 0; for (size_t i = 1; i < 96000; ++i) zc += (r.L[i] > 0) != (r.L[i - 1] > 0);
        feat[(size_t) k].push_back (zc / 20.0);
        // stereo difference
        double dd = 0; for (size_t i = 0; i < 96000; ++i) dd += std::abs (r.L[i] - r.R[i]); feat[(size_t) k].push_back (dd / 96000 * 1000);
        std::printf ("%2d %-22s loud-0.5s %6.1f dB peak %.3f (%.1f dBFS) tail %.5f %s%s\n", k, ps[(size_t) k].name, lvl[(size_t) k], pk, 20 * std::log10 (pk + 1e-12), tail, fin ? "" : "NONFINITE ", lv < 0.003 ? "SILENT " : "");
    }
    double mn = 1e9, mx = -1e9; for (double l : lvl) { mn = std::min (mn, l); mx = std::max (mx, l); }
    std::printf ("level spread %.1f dB (%.1f to %.1f)\n", mx - mn, mn, mx);
    for (int a = 0; a < n; ++a) for (int b = a + 1; b < n; ++b)
    {
        double d = 0; for (size_t i = 0; i < feat[(size_t) a].size(); ++i) { const double x = feat[(size_t) a][i] - feat[(size_t) b][i]; d += x * x; }
        d = std::sqrt (d / (double) feat[(size_t) a].size());
        if (d < 2.0) std::printf ("near-duplicate: %s / %s (distance %.2f)\n", ps[(size_t) a].name, ps[(size_t) b].name, d);
    }
}
