// A ray tracer as the judge of Atlas's reverb between rooms (2026-12-22): energy at the listener, 1 kHz octave, against what Atlas plays for the same scene.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Atlas/Source plugins/alternative/Atlas/tests/ray_test.cpp -o /tmp/ray && /tmp/ray
// The tracer: rays leave the source with equal energy, lose a surface's absorption at each hit, scatter by the material (Lambert), pass a doorway as if it were a hole
// (no diffraction), and leave energy in a sphere round the listener. SYNTHETIC: it shows energy against a model, not how a scene sounds.
#include "audit_common.h"
#include <chrono>
static const double SR = 48000.0;
static const double kWin[6] = { 0.0, 0.08, 0.3, 1.0, 2.0, 4.0 };
struct Field { double e[5] = {}; double left = 0, right = 0, front = 0, rear = 0; double ms = 0; long long bounces = 0; };   // energy re a unit direct sound at 1 m; the sides: after 80 ms

static Field trace (const Scene& sc, int rays, double secs, unsigned seed = 1)
{
    geo::World w; w.read (sc.p.data()); Field f;
    std::mt19937 rng (seed); std::uniform_real_distribution<double> U (0, 1);
    const double lx = sc.p[(size_t) pLisX], ly = sc.p[(size_t) pLisY], lz = sc.p[(size_t) pLisZ], R = 0.5, vol = 4.0 / 3.0 * M_PI * R * R * R;
    const double head = sc.p[(size_t) pFace] * M_PI / 180.0;
    const double sx = sc.p[(size_t) pSource (0, sfX)], sy = sc.p[(size_t) pSource (0, sfY)], sz = sc.p[(size_t) pSource (0, sfZ)];
    const int lroom = w.roomAt (lx, ly);
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < rays; ++i)
    {
        double p[3] = { sx, sy, sz }, d[3]; { const double z = 1 - 2 * (i + 0.5) / rays, a = 2 * M_PI * U (rng), s = std::sqrt (1 - z * z); d[0] = s * std::cos (a); d[1] = s * std::sin (a); d[2] = z; }
        double E = 4 * M_PI / rays, len = 0; int room = w.roomAt (sx, sy);
        while (room < kRooms && len < secs * geo::kSound)
        {
            const auto& r = w.room[room]; const double lo[3] = { r.x, r.y, 0 }, hi[3] = { r.x1(), r.y1(), r.h };
            double t = 1e9; int ax = 0; for (int a = 0; a < 3; ++a) if (std::abs (d[a]) > 1e-12) { const double q = ((d[a] > 0 ? hi[a] : lo[a]) - p[a]) / d[a]; if (q < t) { t = q; ax = a; } }
            t = std::max (t, 0.0); int obj = -1;
            for (int o = 0; o < kObstacles; ++o) if (w.obstacle[o].on)
            {
                const auto& O = w.obstacle[o]; const double l[2] = { O.x, O.y }, h[2] = { O.x1(), O.y1() }; double a0 = 1e-7, a1 = t; int hitAx = -1;
                for (int a = 0; a < 2; ++a) { if (std::abs (d[a]) < 1e-12) { if (p[a] < l[a] || p[a] > h[a]) a1 = -1; continue; } double q0 = (l[a] - p[a]) / d[a], q1 = (h[a] - p[a]) / d[a]; if (q0 > q1) std::swap (q0, q1); if (q0 > a0) { a0 = q0; hitAx = a; } a1 = std::min (a1, q1); }
                if (hitAx >= 0 && a0 < a1) { t = a0; ax = hitAx; obj = o; }
            }
            if (room == lroom)   // the chord through the listener's sphere
            {
                const double c[3] = { lx - p[0], ly - p[1], lz - p[2] }, b = c[0] * d[0] + c[1] * d[1] + c[2] * d[2], h2 = R * R - (c[0] * c[0] + c[1] * c[1] + c[2] * c[2] - b * b);
                if (h2 > 0) { const double h = std::sqrt (h2), a = std::max (0.0, b - h), z = std::min (t, b + h); if (z > a)
                {
                    const double T = (len + a) / geo::kSound, e = E * std::pow (10.0, -0.00047 * (len + a)) * (z - a) / vol;
                    for (int k = 0; k < 5; ++k) if (T >= kWin[k] && T < kWin[k + 1]) f.e[k] += e;
                    if (T > kWin[1]) { const double az = std::atan2 (-d[0], d[1]) - head, si = std::sin (az), co = std::cos (az); if (si < 0) f.left += e; else f.right += e; if (co > 0) f.front += e; else f.rear += e; }
                } }
            }
            for (int a = 0; a < 3; ++a) p[a] += d[a] * t;
            len += t; ++f.bounces;
            int mat = obj >= 0 ? w.obstacle[obj].mat : ax < 2 ? r.wall : (d[2] > 0 ? r.ceil : r.floor);
            if (obj < 0 && ax < 2)
            {
                bool through = false;
                for (int q = 0; q < kPortals; ++q)
                {
                    const auto& P = w.portal[q]; if (! P.on || P.warp || (P.a != room && P.b != room) || P.horizontal != (ax == 1) || std::abs ((ax == 0 ? P.x : P.y) - p[ax]) > 0.41) continue;
                    if (std::abs ((ax == 0 ? P.y : P.x) - p[1 - ax]) > 0.5 * P.width * P.open || p[2] > P.height) continue;
                    room = w.portalOtherSide (P, room); if (room < 0) room = kOutside; through = true;
                    if (room < kRooms) p[ax] = d[ax] > 0 ? w.room[room].x * (ax == 0) + w.room[room].y * (ax == 1) : (ax == 0 ? w.room[room].x1() : w.room[room].y1());
                    break;
                }
                if (through) continue;
            }
            E *= 1.0 - sk::room::materialAlpha7 (mat, 3);
            if (E < 1e-9 / rays) break;
            const double n = d[ax] > 0 ? -1 : 1;
            if (U (rng) < std::max (0.1, (double) kScatter[mat])) { const double u = U (rng), a = 2 * M_PI * U (rng), c = std::sqrt (u), s = std::sqrt (1 - u); d[ax] = n * c; d[(ax + 1) % 3] = s * std::cos (a); d[(ax + 2) % 3] = s * std::sin (a); }
            else d[ax] = -d[ax];
        }
    }
    f.ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
    return f;
}
struct Bp { double b, a1, a2, z1 = 0, z2 = 0; Bp() { const double w = 2 * M_PI * 1000 / SR, al = std::sin (w) / 2.8; b = al / (1 + al); a1 = -2 * std::cos (w) / (1 + al); a2 = (1 - al) / (1 + al); } double run (double x) { const double y = b * x + z1; z1 = -a1 * y + z2; z2 = -b * x - a2 * y; return y; } };
static Field atlas (Scene sc)
{
    sc.set (pKeepLevel, 0); sc.set (pCeiling, 0); sc.set (pRefDist, 1); sc.set (pRolloff, 1); sc.set (pMaxDist, 1000); sc.set (pOutput, 0);
    Dsp d; d.prepare (SR); const int at = 9600; const double amp = 0.05;
    const Out o = run (d, sc, SR, at + (long long) (4.0 * SR), 1, [=] (long long i, int c) { return c == 0 && i == at ? amp : 0.0; }, sk::OutMode::surround71);
    double ref = 0; { Bp a, b; for (int i = 0; i < 4800; ++i) { const double y = b.run (a.run (i == 0 ? amp : 0.0)); ref += y * y; } }
    Field f; const int lat = d.maxLatencySamples();
    for (int c = 0; c < 8; ++c) { if (c == 3) continue; Bp a, b; for (size_t i = 0; i < o.y.size(); ++i) { const double y = b.run (a.run (o.y[i][(size_t) c])), e = y * y / ref, T = ((double) i - at - lat) / SR; if (T < -0.01) continue;
        for (int k = 0; k < 5; ++k) if (T >= (k ? kWin[k] : -1) && T < kWin[k + 1]) f.e[k] += e;
        if (T > kWin[1]) { if (c == 0 || c == 4 || c == 6) f.left += e; if (c == 1 || c == 5 || c == 7) f.right += e; if (c < 3) f.front += e; if (c > 5) f.rear += e; } } }
    return f;
}
int main (int argc, char** argv)
{
    const int only = argc > 1 ? std::atoi (argv[1]) : -1;   // one case only
    using namespace sk::room;
    struct Case { const char* name; Scene sc; }; std::vector<Case> cs;
    auto base = [] { Scene s; s.noRooms(); s.set (pFace, 0); s.set (pFaceMode, 0); s.set (pPathOn, 0); s.set (pOutdoor, 0); s.set (pEchoOn, 0); s.only (0); for (int o = 0; o < kObstacles; ++o) s.set (pObstacle (o, ofOn), 0); for (int q = 0; q < kPortals; ++q) s.set (pPortal (q, qfOn), 0); return s; };
    { auto s = base(); s.room (0, 0, 0, 12, 9, 4, MatPlaster, MatFlagstone, MatWood); s.src (0, 4, 3); s.lis (8, 6); cs.push_back ({ "one hall, no doors", s }); }
    auto two = [&] (float sx, float sy, float lx, float ly) { auto s = base(); s.room (0, 0, 0, 5, 4, 2.6f, MatTapestry, MatCarpet, MatTapestry); s.room (1, 5, -8, 30, 20, 12, MatStone, MatFlagstone, MatVaultedStone); s.door (0, 5, 2, 1.8f, 100); s.src (0, sx, sy); s.lis (lx, ly); return s; };
    cs.push_back ({ "sound in the hall, you in the closet", two (20, 6, 1.5f, 1.2f) });
    cs.push_back ({ "sound and you in the closet, a hall next door", two (1.5f, 1.2f, 3.5f, 2.8f) });
    auto pair = [&] (int q, float lx) { auto s = base(); s.room (0, 0, 0, 10, 10, 4, MatPlaster, MatFlagstone, MatWood); s.room (1, 10, 0, 10, 10, 4, MatPlaster, MatFlagstone, MatWood); s.door (0, 10, 2, 1.5f, 100); if (q > 1) s.door (1, 10, 8, 1.5f, 100); s.src (0, 17, 5); s.lis (lx, 5); return s; };
    cs.push_back ({ "two like rooms, one door", pair (1, 5) }); cs.push_back ({ "two like rooms, two doors", pair (2, 5) });
    { auto s = base(); s.room (0, 0, 0, 20, 10, 5, MatStone, MatStone, MatStone); s.door (0, 0, 5, 3, 100, 3); s.src (0, 14, 3); s.lis (2, 5); cs.push_back ({ "a stone hall open to outside, you by the door", s }); }
    { auto s = base(); s.room (0, 0, 0, 20, 10, 5, MatStone, MatStone, MatStone); s.src (0, 16, 5); s.lis (4, 5); Vals v; object (v, 0, 9, 0.5f, 1, 9, MatTapestry); s.apply (v); cs.push_back ({ "a hall split by a tapestry screen", s }); s.src (0, 6, 8); s.lis (3, 3); cs.push_back ({ "the same, sound and you on one side of the screen", s }); }
    std::printf ("energy at the listener re the direct sound at 1 m, 1 kHz octave, dB, in windows of 0-80 ms, 80-300 ms, 0.3-1 s, 1-2 s, 2-4 s; then left/right and front/rear after 80 ms\n");
    auto show = [] (const char* n, const Field& f) { std::printf ("  %-26s", n); for (double e : f.e) std::printf (" %7.1f", 10 * std::log10 (e + 1e-12)); std::printf ("   L/R %+5.1f  F/R %+5.1f", 10 * std::log10 ((f.left + 1e-15) / (f.right + 1e-15)), 10 * std::log10 ((f.front + 1e-15) / (f.rear + 1e-15))); if (f.ms > 0) std::printf ("   %.0f ms, %.0f ns a bounce", f.ms, 1e6 * f.ms / (double) f.bounces); std::printf ("\n"); };
    for (auto& c : cs)
    {
        if (only >= 0 && &c != &cs[(size_t) only]) continue;
        std::printf ("%s\n", c.name); const Field ray = trace (c.sc, 20000, 4.0); show ("rays (20000)", ray);
        auto s = c.sc; show ("Atlas, all three off", atlas (s)); s.set (pCoupling, 100); const Field cp = atlas (s); show ("Coupling 100", cp);
        if (&c == &cs.back()) for (int k = 1; k < 4; ++k) CHECK (std::abs (10 * std::log10 (cp.e[k] / ray.e[k])) < 7.5, "%s: window %d is %.1f dB from the rays (an object absorbs the tail)", c.name, k, 10 * std::log10 (cp.e[k] / ray.e[k]));
        if (&c == &cs[1]) for (int k = 1; k < 5; ++k) CHECK (std::abs (10 * std::log10 (cp.e[k] / ray.e[k])) < 5.5, "%s: window %d is %.1f dB from the rays", c.name, k, 10 * std::log10 (cp.e[k] / ray.e[k])); s.set (pRoutes, 3); s.set (pTailPos, 100); show ("and Routes 3, Tail Pos 100", atlas (s));
    }
    if (only >= 0) return 0;
    // how few rays are enough
    std::printf ("spread between seeds (sound in the hall, you in the closet), dB, worst of 80-300 ms and 0.3-1 s:"); for (int n : { 500, 2000, 8000, 32000 }) { double lo[3] = { 1e9, 1e9, 1e9 }, hi[3] = {}, ms = 0; for (unsigned k = 1; k <= 6; ++k) { const auto f = trace (cs[1].sc, n, 1.0, k); ms += f.ms / 6; for (int i = 0; i < 3; ++i) { lo[i] = std::min (lo[i], f.e[i]); hi[i] = std::max (hi[i], f.e[i]); } } double w = 0; for (int i = 1; i < 3; ++i) w = std::max (w, 10 * std::log10 (hi[i] / lo[i])); std::printf ("  %d rays %.1f (%.1f ms)", n, w, ms); } std::printf ("\n");
    std::printf (fails ? "%d FAILED\n" : "all ok\n", fails); return fails != 0;
}
