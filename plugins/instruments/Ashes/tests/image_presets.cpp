// Afterimage's presets (offline): Ashes FX's on four made-up sounds, Ashes' own on its built-in pages. Levels, NaN, clipping, near-duplicates.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Ashes/Source plugins/instruments/Ashes/tests/image_presets.cpp -o /tmp/image_presets && /tmp/image_presets [folder for WAVs]
#include "AshesDsp.h"
#include <cstdio>
#include <fstream>
#include <memory>
#include <string>
#include <vector>
using namespace ash; using Vec = std::vector<float>;
static double rms (const Vec& x, size_t a, size_t b) { double e = 0; for (size_t i = a; i < b; ++i) e += (double) x[i] * x[i]; return std::sqrt (e / (double) (b - a)); }
static double db (double x) { return 20 * std::log10 (x + 1e-9); }
static void wav (const std::string& path, const Vec& L, const Vec& R)
{
    std::ofstream f (path, std::ios::binary); const std::uint32_t n = (std::uint32_t) L.size() * 4, r = 48000, br = r * 4, riff = 36 + n, sz = 16; const std::uint16_t pcm = 1, ch = 2, ba = 4, bits = 16;
    f.write ("RIFF", 4); f.write ((const char*) &riff, 4); f.write ("WAVEfmt ", 8); f.write ((const char*) &sz, 4); f.write ((const char*) &pcm, 2); f.write ((const char*) &ch, 2); f.write ((const char*) &r, 4); f.write ((const char*) &br, 4); f.write ((const char*) &ba, 2); f.write ((const char*) &bits, 2); f.write ("data", 4); f.write ((const char*) &n, 4);
    for (size_t i = 0; i < L.size(); ++i) for (float v : { L[i], R[i] }) { const auto s = (std::int16_t) std::lround (std::clamp (v, -1.f, 1.f) * 32767); f.write ((const char*) &s, 2); }
}
int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : ""; const double sr = 48000; const int N = (int) sr * 3, tail = (int) sr * 2; int bad = 0;
    Vec in[4]; const char* name[4] = { "voice", "drums", "chord", "wind" };
    { Dsp d; d.prepare (sr); Vec p; for (int i = 0; i < kNumParams; ++i) p.push_back (kParams[i].def); p[pLikeness] = 100; d.setParams (p.data()); d.midiEvent (1, 1, 50, 100); double o[8]; for (int i = 0; i < N; ++i) { d.process (0, 0, o); in[0].push_back ((float) o[0]); } }
    { sk::Rng r; r.seed (5); double lp = 0; for (int i = 0; i < N; ++i) { const double t = (i % 24000) / sr, u = ((i + 12000) % 24000) / sr, h = (i % 6000) / sr; lp += (r.bip() - lp) * 0.3; in[1].push_back ((float) (0.8 * std::exp (-t * 14) * std::sin (kTwoPi * (55 * t + 6 * (1 - std::exp (-t * 30)))) + 0.7 * std::exp (-u * 18) * (0.6 * r.bip() + 0.5 * std::sin (kTwoPi * 190 * u)) + 0.25 * std::exp (-h * 90) * (r.bip() - lp))); } }
    for (int i = 0; i < N; ++i) { double s = 0; const double t = i / sr; for (double f : { 146.8, 220.0, 293.7, 370.0 }) for (int k = 1; k < 9; ++k) s += std::sin (kTwoPi * f * k * t * (1 + 0.0007 * k)) / (k * (1 + t)); in[2].push_back ((float) s); }
    { sk::Rng r; r.seed (9); Bp a, b; a.set (420, 3, sr); b.set (1900, 6, sr); BpState x, y; for (int i = 0; i < N; ++i) { const double t = i / sr, g = 0.6 + 0.4 * std::sin (3 * t); if (i % 64 == 0) a.set (420 * (1 + 0.4 * std::sin (1.7 * t)), 3, sr); const float n = (float) r.bip(); in[3].push_back ((float) (g * (x.run (a, n) + 0.4 * y.run (b, n)))); } }
    for (auto& x : in) { const double g = 0.12 / rms (x, 0, x.size()); float pk = 0; for (auto& v : x) { v *= (float) g; pk = std::max (pk, std::abs (v)); } if (pk > 0.9f) for (auto& v : x) v *= 0.9f / pk; }
    std::vector<std::vector<double>> feat; double lo = 99, hi = -99;
    std::printf ("Ashes FX: level against the input (dB) per sound, the tail half a second after it stops, peak\n");
    const auto& fp = fxPresets();
    for (size_t k = 0; k < fp.size(); ++k)
    {
        std::printf ("%2zu %-23s", k, fp[k].name); std::vector<double> ft; double sum = 0, pk = 0; bool ok = true; std::string tails;
        for (int m = 0; m < 4; ++m)
        {
            auto d = std::make_unique<FxDsp>(); d->prepare (sr); auto v = sk::presetValues (fp[k], fxParams(), kNumParams); d->setParams (v.data()); d->reset(); Vec L, R; double o[8];
            const bool keys = v[pImgNotes] == inPlay;
            for (int i = 0; i < N + tail; ++i)
            {
                if (keys && i == 24000) for (int n : { 55, 60, 64 }) d->midiEvent (1, 1, n, 100); if (keys && i == N) d->midiEvent (3, 1, 0, 0);
                if (i % 64 == 0) { d->setTransport (120, i / sr * 2, true); d->setParams (v.data()); } const double x = i < N ? in[m][(size_t) i] : 0; d->process (x, x, o); L.push_back ((float) o[0]); R.push_back ((float) o[1]);
            }
            for (size_t i = 0; i < L.size(); ++i) { ok = ok && std::isfinite (L[i]) && std::isfinite (R[i]); pk = std::max ({ pk, (double) std::abs (L[i]), (double) std::abs (R[i]) }); }
            const double a = std::sqrt (0.5 * (std::pow (rms (L, 36000, (size_t) N), 2) + std::pow (rms (R, 36000, (size_t) N), 2))), rel = db (a / rms (in[m], 36000, (size_t) N)); sum += rel / 4; ft.push_back (rel);
            size_t zc = 0; for (size_t i = 1; i < L.size(); ++i) zc += (L[i] > 0) != (L[i - 1] > 0); ft.push_back (zc / 4000.0); char b[32]; const double tl = db (rms (L, (size_t) N + 24000, (size_t) N + 36000)); std::snprintf (b, 32, " %4.0f", tl); tails += b; ft.push_back (std::max (-70.0, tl) / 4);
            std::printf (" %s %+5.1f", name[m], rel); if (! dir.empty()) wav (dir + "/fx" + std::to_string (k) + "_" + name[m] + ".wav", L, R);
        }
        std::printf ("  mean %+5.1f  tail%s  peak %.2f%s\n", sum, tails.c_str(), pk, ok ? "" : " NONFINITE"); bad += ! ok || pk > 0.967; lo = std::min (lo, sum); hi = std::max (hi, sum); feat.push_back (ft);
    }
    std::printf ("spread of the means %.1f dB\n", hi - lo); bad += hi - lo > 6;
    for (size_t a = 0; a < feat.size(); ++a) for (size_t b = a + 1; b < feat.size(); ++b) { double d = 0; for (size_t i = 0; i < feat[a].size(); ++i) d += std::pow (feat[a][i] - feat[b][i], 2); if (std::sqrt (d / feat[a].size()) < 0.6) std::printf ("near: %s / %s\n", fp[a].name, fp[b].name); }
    std::printf ("Ashes: loudest half second of a held chord, then the tail 1 s after it\n"); lo = 99; hi = -99;
    for (size_t k = 24; k < presets().size(); ++k)
    {
        auto d = std::make_unique<Dsp>(); d->prepare (sr); auto v = sk::presetValues (presets()[k], kParams, kNumParams); d->setParams (v.data()); d->reset(); Vec L, R; double o[8];
        for (int i = 0; i < N + tail; ++i) { if (i == 0 || i == N) for (int n : { 52, 59, 64 }) d->midiEvent (i ? 2 : 1, 1, n, 100); if (i % 64 == 0) { d->setTransport (120, i / sr * 2, true); d->setParams (v.data()); } d->process (0, 0, o); L.push_back ((float) o[0]); R.push_back ((float) o[1]); }
        double m = 0, pk = 0; bool ok = true; for (int a = 0; a + 24000 <= N; a += 4800) m = std::max (m, std::sqrt (0.5 * (std::pow (rms (L, (size_t) a, (size_t) a + 24000), 2) + std::pow (rms (R, (size_t) a, (size_t) a + 24000), 2))));
        for (size_t i = 0; i < L.size(); ++i) { ok = ok && std::isfinite (L[i]); pk = std::max (pk, (double) std::abs (L[i])); } lo = std::min (lo, db (m)); hi = std::max (hi, db (m)); bad += ! ok;
        std::printf ("%2zu %-23s %6.1f dB  tail %6.1f  peak %.2f\n", k, presets()[k].name, db (m), db (rms (L, (size_t) N + 48000, (size_t) N + 72000)), pk); if (! dir.empty()) wav (dir + "/ashes" + std::to_string (k) + ".wav", L, R);
    }
    std::printf ("spread %.1f dB; %d problems\n", hi - lo, bad); return bad != 0;
}
