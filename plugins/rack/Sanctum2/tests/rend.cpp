// Sanctum 2, measuring: every card at steps of its dial over a folder of sounds (raw 32-bit stereo at 48 kHz, 6 s, <name>.f32).
//   rend levels DIR            -> writes Source/Sanctum2Levels.h to stdout (K-weighted level each card adds, no level kept)
//   rend cards DIR OUT TSV [same 0/1]  -> renders for the strength measurement
#include "Sanctum2Dsp.h"
#include "Sanctum2Presets.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <memory>
#include <thread>
#include <atomic>
#include <functional>
using namespace snc; using V = std::vector<float>;
static const char* M[9] = { "speech", "singer", "drums", "music", "steps", "hits", "beast", "rain", "strings" };
static V load (const std::string& p) { FILE* f = fopen (p.c_str(), "rb"); if (! f) { perror (p.c_str()); exit (1); } fseek (f, 0, SEEK_END); V x ((size_t) ftell (f) / 4); rewind (f); if (fread (x.data(), 4, x.size(), f) != x.size()) exit (1); fclose (f); return x; }
static V base() { V v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def; return v; }
static V render (const V& v, const V& x, bool raw, float gain = 1.0f)
{
    auto d = std::make_unique<Dsp>(); d->rawLevels = raw; d->prepare (48000); d->regenerate (1234); d->setParams (v.data());
    const int L = d->getLatencySamples(), n = (int) x.size() / 2; V o (x.size()); double y[8] {}, in[2];
    for (int i = 0; i < n + L; ++i) { in[0] = i < n ? x[2 * i] * gain : 0; in[1] = i < n ? x[2 * i + 1] * gain : 0; d->processMulti (in, 2, y); if (i >= L) { o[2 * (i - L)] = (float) y[0]; o[2 * (i - L) + 1] = (float) y[1]; } }
    return o;
}
static double loud (const V& x) { an::Svf s, h; s.set (an::Svf::highShelf, 1681, .71, 4, 48000, false); h.set (an::Svf::highpass, 38, .5, 0, 48000, false); double q = 0; for (size_t i = 0; i < x.size(); ++i) { double y = h.process (s.process (x[i], i & 1), i & 1); q += y * y; } return 10 * std::log10 (q / x.size() + 1e-12); }
static void par (int n, const std::function<void (int)>& f) { std::atomic<int> j { 0 }; std::vector<std::thread> t; for (int k = 0; k < 4; ++k) t.emplace_back ([&] { int i; while ((i = j++) < n) f (i); }); for (auto& q : t) q.join(); }
int main (int c, char** a)
{
    const std::string mode = a[1], dir = a[2]; V X[9]; for (int i = 0; i < 9; ++i) X[i] = load (dir + "/" + M[i] + ".f32");
    struct J { int d, k, card; float x; }; std::vector<J> jobs;
    const bool lev = mode == "levels";
    for (int d = 0; d < kNumDials; ++d) for (int k = 0; k < (int) cardsOf (d).size(); ++k) for (int s = (twoWay (d) ? -4 : 1); s <= 4; ++s) if (s) jobs.push_back ({ d, k, cardsOf (d)[(size_t) k], s * 25.0f });
    if (const char* o = getenv ("ONLY")) { const std::string q = std::string (",") + o + ","; jobs.erase (std::remove_if (jobs.begin(), jobs.end(), [&] (const J& j) { return q.find (std::string (",") + kModule[j.card] + ",") == std::string::npos; }), jobs.end()); }
    auto set = [] (const J& j) { V v = base(); v[(size_t) (pDial0 + j.d)] = j.x; v[(size_t) (pCard0 + j.d)] = (float) j.k; return v; };
    if (lev)
    {
        std::vector<double> r (jobs.size() * 9); double L0[9]; for (int i = 0; i < 9; ++i) L0[i] = loud (X[i]);
        par ((int) r.size(), [&] (int i) { r[(size_t) i] = loud (render (set (jobs[(size_t) i / 9]), X[i % 9], true)) - L0[i % 9]; });
        float t[23][9] {}; for (size_t i = 0; i < jobs.size(); ++i) { std::vector<double> q (r.begin() + (long) i * 9, r.begin() + (long) i * 9 + 9); std::sort (q.begin(), q.end()); t[jobs[i].card][4 + (int) (jobs[i].x / 25)] = (float) q[4]; }
        printf ("#pragma once\n\n// Made by tests/rend.cpp levels: what each card does to the loudness (dB, the median of nine sounds) at -100, -75 .. +100 on its dial\nnamespace snc\n{\n    inline const float kLevel[23][9] =\n    {\n");
        for (int m = 0; m < 23; ++m) { printf ("        { "); for (int i = 0; i < 9; ++i) printf ("%.1ff%s", t[m][i], i < 8 ? ", " : " },"); printf ("   // %s\n", kModule[m]); } printf ("    };\n}\n");
        return 0;
    }
    if (mode == "presets")   // each preset on the sound it is for
    {
        const auto& P = presets(); const char* cat[] = { "Start", "Voice", "Creature", "Hit", "Steps", "Bed", "Music", "Ruin", "Movement" }; const int with[] = { 3, 0, 6, 5, 4, 7, 3, 2, 0 };
        std::vector<int> m (P.size()); for (size_t i = 0; i < P.size(); ++i) for (int k = 0; k < 9; ++k) if (std::string (P[i].name).rfind (cat[k], 0) == 0) m[i] = with[k];
        par ((int) P.size(), [&] (int i) { V v = base(); for (auto& q : P[(size_t) i].values) v[(size_t) q.first] = q.second; V o = render (v, X[m[(size_t) i]], false); FILE* f = fopen ((std::string (a[3]) + "/p" + std::to_string (i) + ".f32").c_str(), "wb"); fwrite (o.data(), 4, o.size(), f); fclose (f); });
        FILE* f = fopen (a[4], "w"); for (size_t i = 0; i < P.size(); ++i) fprintf (f, "%zu\t%s\t%s\n", i, M[m[i]], P[i].name); fclose (f); return 0;
    }
    const std::string out = a[3]; const bool same = c < 6 || a[5][0] != '0';
    par ((int) jobs.size() * 9, [&] (int i) { auto v = set (jobs[(size_t) i / 9]); v[pSame] = same; V o = render (v, X[i % 9], false); bool bad = false; for (float q : o) bad |= ! std::isfinite (q) || std::abs (q) > 30; if (bad) printf ("BAD %d\n", i); FILE* f = fopen ((out + "/n" + std::to_string (i / 9) + "_" + M[i % 9] + ".f32").c_str(), "wb"); fwrite (o.data(), 4, o.size(), f); fclose (f); });
    FILE* f = fopen (a[4], "w"); for (size_t i = 0; i < jobs.size(); ++i) fprintf (f, "n%zu\t%s\t%s\t%d\n", i, kDialName[jobs[i].d], kModule[jobs[i].card], (int) jobs[i].x); fclose (f);
}
