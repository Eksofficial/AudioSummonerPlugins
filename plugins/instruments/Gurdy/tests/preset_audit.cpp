// Gurdy preset audit (offline, synthetic): every factory preset on Free run for 24 s with its patterns loaded.
// Reports per preset: mean rms, loudest 0.5 s, sample peak, share of silent half-seconds, NaN; spread.
// (Near-duplicates are checked on the saved pattern text: GurdyDsp saveExtra() of every preset differs.)
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Gurdy/Source plugins/instruments/Gurdy/tests/preset_audit.cpp -o /tmp/gurdy_presets
#include "GurdyDsp.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <memory>
using namespace gdy;

int main (int argc, char** argv)
{
    // optional: preset index and Volume (%), to try a level change on one preset
    const int tryK = argc > 2 ? std::atoi (argv[1]) : -1; const float tryVol = argc > 2 ? (float) std::atof (argv[2]) : 0.0f;
    const auto& ps = presets(); const int n = (int) ps.size(); const double sr = 48000.0;
    std::vector<std::vector<double>> feat (n); std::vector<double> mean (n), loud (n);
    for (int k = 0; k < n; ++k)
    {
        auto d = std::make_unique<Dsp>(); d->prepare (sr); d->regenerate (7);
        std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def;
        for (auto& pv : ps[(size_t) k].values) v[(size_t) pv.first] = pv.second;
        if (k == tryK) v[pVolume] = tryVol;
        if (tryK >= 0 && k != tryK) continue;
        v[pSync] = 1;   // Free run
        d->presetApplied (k); d->setParams (v.data());
        const int N = (int) (sr * 24.0); std::vector<float> x; x.reserve ((size_t) N); double pk = 0; long bad = 0;
        for (int i = 0; i < N; i += 512)
        {
            d->setTransport (120, 0, false); d->setParams (v.data());
            for (int j = 0; j < 512; ++j) { double o[8] = {}; d->process (0, 0, o); for (int c = 0; c < 8; ++c) if (! std::isfinite (o[c])) ++bad; pk = std::max ({ pk, std::abs (o[0]), std::abs (o[1]) }); x.push_back ((float) o[0]); }
        }
        const size_t w = 24000; double e = 0, best = 0; int sil = 0, wins = 0;
        for (size_t a = 0; a + w <= x.size(); a += w)
        {
            double s = 0; for (size_t i = a; i < a + w; ++i) s += (double) x[i] * x[i]; s /= (double) w; e += s; ++wins; best = std::max (best, s);
            feat[(size_t) k].push_back (10 * std::log10 (s + 1e-10)); if (s < 1e-8) ++sil;
        }
        mean[(size_t) k] = 10 * std::log10 (e / wins + 1e-12); loud[(size_t) k] = 10 * std::log10 (best + 1e-12);
        std::printf ("%2d %-17s mean %6.1f dB loudest %6.1f peak %.3f silent-halfsecs %d/%d %s\n", k, ps[(size_t) k].name, mean[(size_t) k], loud[(size_t) k], pk, sil, wins, bad ? "NONFINITE" : "");
    }
    if (tryK >= 0) return 0;
    double mn = 1e9, mx = -1e9; for (int k = 0; k < n; ++k) { if (std::string (ps[(size_t) k].name) == "Empty") continue; mn = std::min (mn, mean[(size_t) k]); mx = std::max (mx, mean[(size_t) k]); }
    std::printf ("mean level spread %.1f dB (%.1f to %.1f), not counting Empty\n", mx - mn, mn, mx);
}
