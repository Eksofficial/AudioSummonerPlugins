// 1.29.0: rooms and objects in the way outdoors, and the outdoor air. Synthetic signals only.
// g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/alternative/Atlas/Source plugins/alternative/Atlas/tests/rooms_block_test.cpp
#include "audit_common.h"
#include <cstring>
#include <string>
#include <thread>
static Scene scene (const char* n)
{
    Scene s; for (int i = 0; i < numParams(); ++i) s.p[(size_t) i] = params()[i].def;
    for (auto& p : presets()) if (! std::strcmp (p.name, n)) { s.apply (p.values); s.set (pKeepLevel, 0); return s; }
    std::printf ("no scene %s\n", n); std::exit (1);
}
static Scene forest (int wall = -1, float x = -3, float y = -8, float w = 6, float d = 5) { auto s = scene ("Forest Clearing"); if (wall >= 0) s.room (0, x, y, w, d, 3, wall, 5, 1); return s; }
static Out play (Scene s, double secs, const Gen& g, int in = 2, const Hook& h = nullptr, double sr = 48000, sk::OutMode m = sk::OutMode::stereo) { auto d = std::make_unique<Dsp>(); d->prepare (sr); return run (*d, s, sr, (long long) (secs * sr), in, g, m, h); }
static double band (const Out& o, double f) { double e = 0; const size_t N = 8192; for (size_t i = 24000; i + N <= o.y.size(); i += N) { auto p = spectrum (o, 0, i, N), q = spectrum (o, 1, i, N); for (size_t k = 0; k < p.size(); ++k) { const double x = k * o.sr / N; if (x > f / 1.414 && x < f * 1.414) e += p[k] + q[k]; } } return 10 * std::log10 (e + 1e-20); }
static double lvl (const Out& o) { return powDb (o, 0.5, (double) o.y.size() / o.sr); }
static geo::World world (const Scene& s) { geo::World w; w.read (s.p.data()); return w; }
static double db (double g) { return 20 * std::log10 (std::max (g, 1e-6)); }
// the loudest thing above 3 kHz that a 200 Hz tone does not hold (dB of the tone), and the biggest step between 20 ms windows
static double click (const Out& o, double a, double b) { double z[4] = {}, pk = 0; const double k = 1 - std::exp (-2 * M_PI * 3000 / o.sr); for (size_t i = 0; i < o.y.size(); ++i) { double x = o.y[i][0]; for (double& q : z) { q += (x - q) * k; x -= q; } if (i > a * o.sr && i < b * o.sr) pk = std::max (pk, std::abs (x)); } return 20 * std::log10 (pk / 0.2 + 1e-9); }
static double step (const Out& o, double a, double b) { double w = 0, last = 0; bool f = true; for (double t = a; t < b; t += 0.02) { const double x = powDb (o, t, t + 0.02); if (! f) w = std::max (w, std::abs (x - last)); last = x; f = false; } return w; }

static void blocked()
{
    const auto g = [] { return noiseIn (0.1, 3, 48000, 7, 0); };
    const auto open = play (forest(), 3, g(), 1); const double L0 = lvl (open);
    for (int m : { 0, 1, 2 })
    {
        const auto o = play (forest (m), 3, g(), 1); const double d = lvl (o) - L0, lo = band (o, 250) - band (open, 250), hi = band (o, 4000) - band (open, 4000);
        std::printf ("room of %-8s in the middle: %.1f dB (250 Hz %.1f, 4 kHz %.1f)\n", kMatNames[m], d, lo, hi);
        CHECK (d < -8 && d > -20 && hi < lo - 5, "the room does not muffle");
    }
    auto s = forest (1); s.door (0, 0, -8, 1, 100); s.door (1, 0, -3, 1, 100); const double thru = lvl (play (s, 3, g(), 1)) - L0; std::printf ("both doors open: %.1f dB\n", thru); CHECK (thru > -4, "through two open doors");
    s = forest (7); const double air = lvl (play (s, 3, g(), 1)) - L0; std::printf ("open-air walls: %.2f dB\n", air); CHECK (std::abs (air) < 0.1, "open-air walls block");
    // two rooms side by side, you and the sound on the line where they meet; a 20 cm gap; a 1 m gap
    for (float gap : { 0.0f, 0.2f, 1.0f }) { s = forest (1, -4, -8, 4, 5); s.room (1, gap, -8, 4, 5, 3, 1, 5, 1); s.src (0, gap / 2, -10); s.lis (gap / 2, 0); const double d = lvl (play (s, 3, g(), 1)) - L0; std::printf ("on the seam of two rooms, gap %.1f m: %.1f dB\n", gap, d); CHECK (gap < 0.5f ? d < -7 : d > -2, "seam"); }
    // a trunk must not carry the sound round the house
    s = forest (1); s.lis (-3.f, 3.5f); auto t = s; for (int o = 0; o < 4; ++o) t.set (pObstacle (o, ofOn), 0); const double tr = lvl (play (s, 3, g(), 1)) - lvl (play (t, 3, g(), 1)); std::printf ("trunks behind the house add %.1f dB\n", tr); CHECK (tr < 1.5, "trunk echo passes the house");
}
static void geometry()
{
    // rooms that overlap: the direct way in one room is what it was; a door between overlapping rooms too; doors off their wall
    double worst = 0;
    for (float ov : { 0.0f, 0.05f, 0.2f, 0.4f, 1.0f, 3.0f })
    {
        Scene s; s.room (0, 0, 0, 10, 8, 3, 2, 5, 1); s.src (0, 9.5f, 4); s.lis (2, 4); auto a = world (s); s.room (1, 10 - ov, 0, 8, 8, 3, 2, 5, 1); auto b = world (s); geo::Route x[2], y[2];
        geo::findRoutes (a, { 9.5, 1 }, 0, { 9.5, 7 }, 0, x, 1); geo::findRoutes (b, { 9.5, 1 }, 0, { 9.5, 7 }, 0, y, 1); worst = std::max (worst, std::abs (db (x[0].gain) - db (y[0].gain)));
        if (ov <= 0.4f) { s.door (0, 10 - ov / 2, 4, 1, 100); b = world (s); const int n = geo::findRoutes (b, { 5, 4 }, 0, { 15, 4 }, 1, y, 1); CHECK (n > 0 && y[0].gain > 0.95, "open door, rooms overlap %.2f m: gain %.3f", ov, n ? y[0].gain : 0.0); }
    }
    std::printf ("overlapping rooms move the direct sound by %.2f dB\n", worst); CHECK (worst < 0.01, "overlap");
    for (float off : { -0.35f, -0.2f, 0.0f, 0.2f, 0.35f }) { Scene s; s.room (0, 0, 0, 6, 5, 3, 1, 5, 1); s.door (0, 6 + off, 2.5f, 1, 100); auto w = world (s); geo::Route r[2]; const int n = geo::findRoutes (w, { 12, 2.5 }, kOutside, { 3, 2.5 }, 0, r, 1); CHECK (n > 0 && r[0].gain > 0.95, "door %.2f m off its wall: %.3f", off, n ? r[0].gain : 0.0); }
    // no jumps: heights, walks past one, two and four rooms, 1 or 2 cm at a time
    double hs = 0; { auto w = world (forest (1)); for (double zl : { 1.7, 2.9, 4.0 }) { double last = 0; for (double z = 0.5; z < 8; z += 0.01) { const auto r = geo::aroundRooms (w, kOutside, { 0, -10 }, { 0.3, 0 }, z, zl); const double x = db (r.gain); if (z > 0.5) hs = std::max (hs, std::abs (x - last)); last = x; } } }
    std::printf ("raising the source 1 cm at a time: biggest step %.2f dB\n", hs); CHECK (hs < 0.5, "height step");
    std::mt19937 g (5); std::uniform_real_distribution<double> u (0, 1);
    for (int rooms : { 1, 2, 4 })
    {
        double ws = 0, rec = 0, below = 1; int big = 0, nn = 0, badLen = 0;
        for (int k = 0; k < 400; ++k)
        {
            Scene s; s.noRooms(); for (int r = 0; r < rooms; ++r) s.room (r, (float) (-12 + 20 * u (g)), (float) (-12 + 20 * u (g)), (float) (2 + 7 * u (g)), (float) (2 + 7 * u (g)), 3, 1, 5, 1);
            auto w = world (s); const geo::V2 a { -14 + 28 * u (g), -14 }; geo::V2 b { -14, -14 + 28 * u (g) }; const double an = u (g) * 1.2 - 0.6; double last = 0; bool f = true;
            for (int i = 0; i < 1400; ++i)
            {
                b.x += 0.02 * std::cos (an); b.y += 0.02 * std::sin (an); if (w.roomAt (a.x, a.y) != kOutside || w.roomAt (b.x, b.y) != kOutside) { f = true; continue; }
                const auto r = geo::aroundRooms (w, kOutside, a, b, 1.5, 1.7); CHECK (std::isfinite (r.gain) && std::isfinite (r.ifc) && r.extra >= 0 && r.extra < 200 && std::isfinite (r.from.x), "not finite"); badLen += r.gain <= 0;
                const double x = db (r.gain); if (! f) { ws = std::max (ws, std::abs (x - last)); big += std::abs (x - last) > 1.5; ++nn; } last = x; f = false; below = std::min (below, r.gain);
                if (i % 50 == 0) rec = std::max (rec, std::abs (x - db (geo::aroundRooms (w, kOutside, b, a, 1.7, 1.5).gain)));
            }
        }
        std::printf ("%d room(s), 400 walks, 2 cm steps: biggest %.2f dB, over 1.5 dB in %d of %d, deepest %.1f dB, there and back %.3f dB\n", rooms, ws, big, nn, db (below), rec);
        CHECK (badLen == 0, "silent outdoors"); CHECK (rec < 0.01, "not the same both ways"); CHECK (rooms > 1 || ws < 2.0, "a jump past one room"); CHECK (big < nn / 1000, "jumps");
    }
    const geo::V2 who[3] = { { 0, 0 }, { 0, -10 }, { 1, -10 } }; const auto p = geo::clearSpot ({ -6, -9 }, 12, 9, who, 3); std::printf ("+ ROOM in Forest Clearing lands at y %.1f to %.1f\n", p.y, p.y + 9); CHECK (p.y > -9.9 && p.y + 9 < -0.1, "+ ROOM lands on somebody");
}
static void smooth()
{
    const auto g = [] { return sineIn (200, 0.2, 48000); };
    auto ev = [&] (const char* n, Scene s, const std::function<void (Scene&)>& e, double lim) { const double c = click (play (s, 2.5, g(), 1, [&] (long long i, Scene& q) { if (i == 48128) e (q); }), 0.98, 1.6); std::printf ("%-28s click %.0f dB\n", n, c); CHECK (c < lim, "%s clicks", n); };
    ev ("Forest to Canyon", forest(), [] (Scene& s) { s.set (pOutdoor, 2); }, -55); ev ("Outdoor Level -3 to -9", forest(), [] (Scene& s) { s.set (pOutdoorLevel, -9); }, -60); ev ("Forest to None", forest(), [] (Scene& s) { s.set (pOutdoor, 0); }, -60); ev ("None to Forest", [] { auto s = forest(); s.set (pOutdoor, 0); return s; }(), [] (Scene& s) { s.set (pOutdoor, 3); }, -50);
    ev ("a room appears", forest(), [] (Scene& s) { s.room (0, -3, -8, 6, 5, 3, 1, 5, 1); }, -50);
    // a room dragged across in 1 m snaps, and smoothly
    for (int sn : { 1, 0 }) { const auto o = play (forest (1, -14), 4, g(), 1, [sn] (long long i, Scene& s) { const float x = (float) (-14 + 6.0 * (double) i / 48000); s.set (pRoom (0, rfX), sn ? std::round (x) : x); }); const double c = click (o, 0.3, 3.9); std::printf ("dragging a room (%s): click %.0f dB\n", sn ? "1 m snaps" : "smooth", c); CHECK (c < -48, "drag clicks"); }
    // both doors automated open while you stand behind; and a walk behind the open house
    { auto s = forest (1); s.set (pDoppler, 1); s.door (0, 0, -8, 1, 0); s.door (1, 0, -3, 1, 0); const auto n = noiseIn (0.1, 6, 48000, 7, 0);
      const auto o = play (s, 5, sineIn (440, 0.2, 48000), 1, [] (long long i, Scene& q) { const float v = (float) std::clamp ((double) i / 48000 * 25 - 5, 0.0, 100.0); q.set (pPortal (0, qfOpen), v); q.set (pPortal (1, qfOpen), v); }); const double a = step (o, 0.3, 4.8);
      s = forest (1); s.door (0, 0, -8, 1, 100); s.door (1, 0, -3, 1, 100); const auto w = play (s, 5, sineIn (440, 0.2, 48000), 1, [] (long long i, Scene& q) { q.set (pLisX, (float) (-5 + 2.0 * (double) i / 48000)); }); const double b = step (w, 0.3, 4.8);
      std::printf ("doors opening: biggest 20 ms step %.1f dB; walking past the open house %.1f dB\n", a, b); CHECK (a < 3.0, "doors opening jumps"); CHECK (b < 3.0, "walk past open doors jumps"); (void) n; }
}
static void resets()
{
    auto s = forest (1); s.set (pDoppler, 1); auto d = std::make_unique<Dsp>(); d->prepare (48000); run (*d, s, 48000, 48000, 2, noiseIn (0.3, 1, 48000, 3, 0)); d->reset();
    const auto q = run (*d, s, 48000, 24000, 2, [] (long long, int) { return 0.0; }); CHECK (peakAbs (q) == 0.0, "the old tail plays after reset: %g", peakAbs (q));
    d->reset(); const auto a = run (*d, s, 48000, 48000, 2, noiseIn (0.3, 1, 48000, 3, 0)); auto e = std::make_unique<Dsp>(); e->prepare (48000); const auto b = run (*e, s, 48000, 48000, 2, noiseIn (0.3, 1, 48000, 3, 0));
    double w = 0; for (size_t i = 0; i < a.y.size(); ++i) for (int c = 0; c < 2; ++c) w = std::max (w, std::abs (a.y[i][(size_t) c] - b.y[i][(size_t) c])); std::printf ("a reset scene against a fresh one: %g\n", w); CHECK (w == 0.0, "reset is not fresh");
    s = forest(); auto f = play (s, 2, noiseIn (0.3, 0.5, 48000, 3, 0), 2, [] (long long i, Scene& z) { if (i == 24064) z.set (pOutdoor, 0); if (i == 48128) z.set (pOutdoor, 3); }); CHECK (powDb (f, 1.05, 1.9) < -120, "the old tail comes back when the air is switched on: %.1f", powDb (f, 1.05, 1.9));
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 }) for (auto m : { sk::OutMode::stereo, sk::OutMode::surround51, sk::OutMode::surround71, sk::OutMode::binaural })
    {
        const double x = powDb (play (forest(), 1, sineIn (500, 0.1, sr), 1, nullptr, sr, m), 0.5, 1.0), y = powDb (play (forest (1), 1, sineIn (500, 0.1, sr), 1, nullptr, sr, m), 0.5, 1.0); CHECK (y < x - 5 && y > x - 25, "%.0f Hz, mode %d: %.1f dB", sr, (int) m, y - x);
    }
}
static void tails()
{
    // the ring: does the fine shape of the spectrum stay the same from one stretch of the tail to the next (resonances) or not (a smooth tail)? 0 is none; Hollow's exterior gave 0.4 to 0.55
    static const char* const nm[4] = { "Courtyard", "Canyon", "Forest", "Open air" };
    for (int ty = 0; ty < 4; ++ty)
    {
        OutdoorAir air; air.prepare (48000); air.set (ty, 0); std::vector<float> y; float in[32], ch[8][32]; float* o[8]; for (int c = 0; c < 8; ++c) o[c] = ch[c];
        double e = 0, pk = 0; for (int b = 0; b < 1500 * 6; ++b) { for (int j = 0; j < 32; ++j) in[j] = b == 0 && j == 0 ? 1.0f : 0.0f; air.process (in, o, 32); for (int j = 0; j < 32; ++j) { y.push_back (ch[0][j]); e += ch[0][j] * ch[0][j]; pk = std::max (pk, (double) std::abs (ch[0][j])); } }
        auto shape = [&] (double t) { std::vector<std::complex<double>> z (16384); for (int i = 0; i < 12000; ++i) z[(size_t) i] = y[(size_t) (t * 48000) + (size_t) i] * (0.5 - 0.5 * std::cos (2 * M_PI * i / 12000)); fft (z); std::vector<double> l; for (int k = 100; k < 1370; ++k) l.push_back (10 * std::log10 (std::norm (z[(size_t) k]) + 1e-30)); std::vector<double> r; for (int k = 40; k + 40 < (int) l.size(); ++k) { double m = 0; for (int q = -40; q <= 40; ++q) m += l[(size_t) (k + q)] / 81; r.push_back (l[(size_t) k] - m); } return r; };
        const auto a = shape (0.12), b = shape (0.37); double ab = 0, aa = 0, bb = 0; for (size_t i = 0; i < a.size(); ++i) { ab += a[i] * b[i]; aa += a[i] * a[i]; bb += b[i] * b[i]; } const double r = ab / std::sqrt (aa * bb);
        double late = 0; for (size_t i = 48000 * 5; i < y.size(); ++i) late = std::max (late, (double) std::abs (y[i])); std::printf ("%-10s resonances that stay %.2f, energy %.1f dB, after 5 s %.0f dB\n", nm[ty], r, 10 * std::log10 (e), 20 * std::log10 (late + 1e-9)); CHECK (std::abs (r) < 0.2, "%s rings", nm[ty]); CHECK (late < 0.003, "does not die away");
    }
}
int main()
{
    std::thread a (blocked), b (geometry), c (resets); a.join(); b.join(); c.join(); smooth(); tails();
    std::printf (fails ? "%d FAILED\n" : "all ok\n", fails); return fails;
}
