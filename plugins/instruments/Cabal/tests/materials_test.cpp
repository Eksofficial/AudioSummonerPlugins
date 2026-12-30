// Cabal, Flight: the nine materials (Source/CabalMaterials.h) on a fly-by. All play, nothing breaks, all are as loud as each other and none is like another. Under a minute.
// g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I .../Cabal/Source -I retired/Ashes/Source -I retired/Gurdy/Source -I .../Forged/Source .../tests/materials_test.cpp
// With a folder as its argument it writes the nine as WAV files there.
#include "rig.h"
#include "../Source/CabalVary.h"
#include "../Source/CabalMaterials.h"
#include <thread>
using namespace cnc; using vary::Sound; using vary::Clip;

// the page's own shapes: 0 Fly-by, 1 Swoop, 2 Circle
static void path (Flight& f, int k)
{
    f.on = true; f.n = 0; auto add = [&f] (float x, float y, float t) { f.p[(size_t) f.n++] = { x, y, t }; };
    if (k == 0) { add (-30, 2, 0); add (0, 2, 0.5f); add (30, 2, 1); f.seconds = 3; }
    else if (k == 1) { add (-20, 24, 0); add (-9, 11, 0.24f); add (0.8f, 1.6f, 0.5f); add (9, -5, 0.72f); add (24, -9, 1); f.seconds = 2.4f; }
    else { for (int i = 0; i <= 16; ++i) { const float t = (float) i / 16; add (4 * std::sin (6.2831853f * t), 4 * std::cos (6.2831853f * t), t); } f.seconds = 4; }
}
static Sound flying (int m, int shape, int l = 2)
{
    Sound s = vary::plain(); for (int i = 0; i < kLayers; ++i) s.st.set (layerS (i, sEngine), (float) eEmpty);
    s.st.flight.layers = (std::uint8_t) (1u << l); path (s.st.flight, shape); materials::put (m, l, s.st, [&s] (int c, float v) { s.host[(size_t) c] = v; }); return s;
}
// how much the level goes up and down faster than 5 times a second, in dB (after the slow swell is taken away)
static double flutter (const Clip& c)
{
    const int h = (int) (0.004 * c.sr); std::vector<double> e; for (size_t i = 0; i + (size_t) h <= c.size(); i += (size_t) h) { double q = 1e-12; for (int k = 0; k < h; ++k) q += (double) c.ch[0][i + (size_t) k] * c.ch[0][i + (size_t) k] + (double) c.ch[1][i + (size_t) k] * c.ch[1][i + (size_t) k]; e.push_back (10 * std::log10 (q)); }
    double s = 0; int n = 0; const int w = 25; const int N = (int) e.size(); double top = -200; for (double x : e) top = std::max (top, x); for (int i = w; i + w < N; ++i) { double m = 0; for (int k = -w; k <= w; ++k) m += e[(size_t) (i + k)]; m /= 2 * w + 1; if (m < top - 30) continue; s += (e[(size_t) i] - m) * (e[(size_t) i] - m); ++n; } return n ? std::sqrt (s / n) : 0;
}

int main (int argc, char** argv)
{
    using namespace materials; const char* out = argc > 1 ? argv[1] : nullptr; std::array<std::array<vary::Level, 3>, kCount> v; std::array<vary::Features, kCount> f; std::array<double, kCount> fl {}, len {};
    for (int m = 0; m < kCount; ++m) for (const auto& e : sound (m).errors) CHECK (false, "%s", e.c_str());
    for (int m = 0; m < kCount; ++m) { const int e = (int) sound (m).soft[sEngine]; CHECK (e != eRelic && e != eDust && e != eWitness && e < kEngines, "%s needs a recording", kAll[m].name); }

    std::atomic<int> next { 0 }; std::vector<std::thread> t; for (int w = 0; w < 2; ++w) t.emplace_back ([&]
    {
        vary::Renderer r; for (int i; (i = next++) < kCount * 3;)
        {
            const int m = i / 3, k = i % 3; const Sound s = flying (m, k); Clip c, d; vary::Setup u; const bool ok = r.render (s, vary::Score::play (s.st), u, c); CHECK (ok, "%s, shape %d: not a finite sound", kAll[m].name, k); if (! ok) continue;
            v[(size_t) m][(size_t) k] = vary::measure (c); if (k > 0) continue; f[(size_t) m] = vary::features (c, s); fl[(size_t) m] = flutter (c); len[(size_t) m] = c.seconds(); if (out) rig::wav (std::string (out) + "/" + std::to_string (m + 1) + " " + kAll[m].name + ".wav", c.ch[0], c.ch[1]);
            CHECK (c.hit > 0, "%s: no hit", kAll[m].name); r.render (s, vary::Score::play (s.st), u, d); CHECK (c.ch == d.ch, "%s: the same seed gave another sound", kAll[m].name);
        }
    }); for (auto& x : t) x.join();

    std::printf ("%-8s %7s %7s %7s   %7s %7s   %6s %6s %8s %6s\n", "", "LUFS", "0.4 s", "peak", "swoop", "circle", "centre", "noise", "flutter", "length");
    for (int m = 0; m < kCount; ++m) { const auto& a = v[(size_t) m]; const auto& x = f[(size_t) m]; std::printf ("%-8s %7.1f %7.1f %7.1f   %7.1f %7.1f   %4.0f Hz %6.2f %5.1f dB %5.2f s\n", kAll[m].name, a[0].lufs, a[0].moment, a[0].peak, a[1].lufs, a[2].lufs, 40 * std::pow (2.0, x.centre), x.noise, fl[(size_t) m], len[(size_t) m]); }
    for (int k = 0; k < 3; ++k) { float lo = 99, hi = -99; for (const auto& a : v) { const auto& q = a[(size_t) k]; lo = std::min (lo, q.lufs); hi = std::max (hi, q.lufs); CHECK (q.moment > -40, "silent"); CHECK (q.peak < -3, "peak %.1f dBFS", q.peak); } std::printf ("shape %d: %.1f LU between the quietest and the loudest\n", k, hi - lo); CHECK (hi - lo <= (k == 0 ? 2.0f : 3.0f), "loudness differs too much"); }
    // no two alike: by what Similar compares, together with the flutter
    float most = 0; for (int a = 0; a < kCount; ++a) for (int b = 0; b < a; ++b) { const float q = vary::alike (f[(size_t) a], f[(size_t) b]) * (float) std::exp (-0.12 * std::fabs (fl[(size_t) a] - fl[(size_t) b])); if (q > 0.6f) std::printf ("  %s and %s: %.2f\n", kAll[a].name, kAll[b].name, q); most = std::max (most, q); CHECK (q < 0.7f, "%s and %s are alike", kAll[a].name, kAll[b].name); }
    std::printf ("most alike: %.2f (1 is the same)\n", most);

    // one layer only, and back
    for (int m = 0; m < kCount; ++m)
    {
        const int l = m % kLayers; Sound s = vary::plain(); for (int i = 0; i < kLayers; ++i) { s.st.set (layerS (i, sEngine), (float) (i % 2 ? eIron : eFlame)); vary::defaultDials (s, i, s.engine (i)); s.host[(size_t) layerP (i, lLevel)] = -7; s.host[(size_t) layerP (i, lSolo)] = 1; s.st.set (layerS (i, sAzimuth), 40); } vary::setTie (s, 0, 0, 1, tExcite, 50); path (s.st.flight, 1);
        const Sound was = s; const auto text0 = text::write (s.st, true, s.host.data()); put (m, l, s.st, [&s] (int c, float x) { s.host[(size_t) c] = x; }); int outside = 0; for (int c = 0; c < kNumControls; ++c) if (s.get (c) != was.get (c)) outside += ! ((c >= layerP (l, 0) && c < layerP (l, kLayerP) && c != layerP (l, lSolo)) || (c >= layerS (l, 0) && c < layerS (l, sAzimuth)));
        CHECK (outside == 0, "%s moved %d controls that are not its own", kAll[m].name, outside); CHECK (text::write (s.st, true, s.host.data()) != text0, "%s changed nothing", kAll[m].name);
        auto part = [&] (const Sound& x) { Sound y = x; for (int c = layerP (l, 0); c < layerP (l, kLayerP); ++c) y.host[(size_t) c] = 0; for (int c = layerS (l, 0); c < layerS (l, kLayerS); ++c) y.st.set (c, 0); return text::write (y.st, true, y.host.data()); }; CHECK (part (s) == part (was), "%s moved the path, a tie or an effect", kAll[m].name);
        s.st = was.st; s.host = was.host; CHECK (text::write (s.st, true, s.host.data()) == text0, "%s: undo does not restore", kAll[m].name);
    }
    { State st; auto used = [] (int l) { return l < 4; }; st.flight.layers = 0b0110; CHECK (target (st, 2, used) == 2 && target (st, 0, used) == 1, "target"); st.flight.layers = 0b100000; CHECK (target (st, 3, used) == 3, "none flies: the selected one"); }
    std::printf ("%s\n", rig::fails ? "FAILED" : "materials: all good"); return rig::fails != 0;
}
