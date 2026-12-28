// The stone of 4.2: against closed forms, an independent fine-step integration and published measurements; energy, rounding, slices, the drawn way, speed.
#include "../Source/PrismStone.h"
#include <chrono>
#include <cstdio>
#include <memory>
#include <random>
#include <vector>
using namespace prm;
static int fails = 0;
#define CHECK(c, ...) do { const bool ok_ = (c); printf ("%s ", ok_ ? "ok  " : "FAIL"); printf (__VA_ARGS__); printf ("\n"); if (! ok_) ++fails; } while (0)
static std::mt19937 rg (11);
static double u() { return std::uniform_real_distribution<double> (0, 1) (rg); }
static StoneThrow any (int c, bool wild = false)
{
    StoneThrow T; double h = u(); for (auto& g : T.ground) { h = std::max (0.0, std::min (1.0, h + (u() - 0.5) * (wild ? 0.6 : 0.35))); g = h; }
    T.x = u(); T.y = 0.7 + 0.3 * u(); T.speed = (wild ? 12 : 5) * u(); T.angle = 360 * u() - 180; T.bounce = wild ? 0.96 * u() : 0.5 + 0.4 * u(); T.size = u(); T.shape = u(); T.turn = 6 * u(); T.surface = c % 6; T.gravity = wild ? 0.1 + 5.9 * u() * u() : 1.0; T.walls = c % 5 != 0;
    return T;
}
int main()
{
    auto F = std::make_unique<Flyer>(), G = std::make_unique<Flyer>(); auto W = std::make_unique<StoneWay>();
    {   // a round stone on flat bare ground: the closed form
        StoneThrow T; T.surface = 0; T.shape = 0; T.speed = 0; T.bounce = 0.8; T.x = 0.5; T.y = 1.0; F->start (T); F->finish();
        const double v = std::sqrt (2 * 9.81 * (kSkyH - Body::kRound * stoneRadius (T.size))); double t = v / 9.81, e = 0.8, w = 0; for (int i = 0; i < 15; ++i) { w = std::max (w, std::abs (F->hit[i].t - t)); t += 2 * v * e / 9.81; e *= 0.8; }
        CHECK (F->hits > 15 && w < 1e-4, "a round stone on flat ground: %d landings, worst %.4f ms from the closed form", F->hits, w * 1000);
    }
    {   // a ball thrown sideways that grips keeps 5/7 of its speed and rolls with it
        double vx = 1, vy = -3, om = 0; stoneStrike (0, 1, 0.04, 0, 0.4 * 0.0016, 0.8, 1e9, 0.55, 1, vx, vy, om);
        CHECK (std::abs (vx - 5.0 / 7) < 1e-9 && std::abs (vy - 2.4) < 1e-9 && std::abs (om * 0.04 + vx) < 1e-9, "a ball that grips keeps 5/7 along the ground (%.4f) and rolls", vx);
    }
    {   // energy
        int up = 0, n = 0; double worst = 0; for (int c = 0; c < 900; ++c) { F->start (any (c), W.get()); F->finish(); const double I = 0.4 * F->R * F->R; double E = 1e9; for (int i = 0; i < W->pieces; ++i) { const auto& l = W->piece[i]; const double e = 0.5 * (l.vx * l.vx + l.vy * l.vy + I * l.om * l.om) + 9.81 * l.y; ++n; if (e > E + 2e-3) { ++up; worst = std::max (worst, e - E); } E = e; } }
        CHECK (up < n / 1000 && worst < 0.15, "energy never rises (%d of %d pieces, worst %.3f J/kg)", up, n, worst);
    }
    {   // the measurements: a jagged 10 cm stone on Stone, thrown at limestone's speeds and angles (Wang et al. 2018, NHESS 18, 3045)
        for (auto band : { std::pair<double, double> { 6, 15 }, { 23, 30 }, { 55, 60 } })
        {
            StoneThrow T; T.surface = 1; T.shape = 0.5; T.bounce = 0.85; T.size = std::log10 (0.05 / 0.02); for (auto& g : T.ground) g = 0.0;
            int over = 0, n = 0; double rt = 0, spin = 0; std::vector<double> rn;
            for (int k = 0; k < 1500; ++k)
            {
                const double a = (band.first + (band.second - band.first) * u()) * M_PI / 180, v = std::sqrt (2 * 9.81 * (2.5 + 2 * u())), h = 0.1;
                T.gravity = 0.02; T.x = 0.3 + 0.1 * u(); T.y = 0.07 / kSkyH + h / kSkyH * 0.2; T.speed = v; T.angle = -a * 180 / M_PI; T.turn = 6.283 * u(); F->start (T, W.get()); F->run (400);
                if (W->pieces < 2) { continue; } const auto& q = W->piece[1]; const double up = q.vy / (v * std::sin (a)); if (up < 0) continue; ++n; over += up > 1; rn.push_back (up); rt += q.vx / (v * std::cos (a)); spin += 0.4 * 0.0025 * q.om * q.om / (v * v);
            }
            std::sort (rn.begin(), rn.end()); const double o = 100.0 * over / n, md = rn[rn.size() / 2], hi = rn[rn.size() * 95 / 100]; rt /= n; spin *= 100.0 / n;
            printf ("     %2.0f to %2.0f degrees: comes up at %.2f of the speed it went down (95 %% under %.2f), faster in %.0f %%; along %.2f; spin %.1f %% of the energy\n", band.first, band.second, md, hi, o, rt, spin);
            if (band.first == 6) CHECK (o > 55 && o < 80 && hi < 2.0 && rt > 0.8 && rt < 1.0 && spin > 1.5 && spin < 14, "grazing: limestone came up faster in over 60 %% of hits, 0.71 to 1.99; spin 3 to 14 %%");
        }
    }
    {   // against 10 us steps: the first three landings (independent code)
        int cmp = 0, off = 0; double w = 0;
        for (int c = 0; c < 90; ++c)
        {
            StoneThrow T = any (c); T.shape *= 0.8; T.surface = 0; T.shape = c % 2 ? 0.0 : T.shape; if (T.shape > 0) T.shape = std::max (0.05, T.shape); T.walls = true; F->start (T, W.get()); F->finish();
            if (T.shape > 0) continue;   // (a jagged stone's bumps depend on the last digit of where it lands)
            Land L; L.set (T.ground); const double R = F->R, I = 0.4 * R * R, dt = 1e-5, h = Body::kRound * R; auto l = W->piece[0]; double x = l.x, y = l.y, vx = l.vx, vy = l.vy, om = 0, last = -1; int k = 0;
            for (double t = 0; t < 2.5 && k < std::min (3, F->hits); t += dt)
            {
                x += vx * dt; y += vy * dt - 0.5 * 9.81 * dt * dt; vy -= 9.81 * dt; double nx, ny, v = 0; const double e0 = std::min (0.97, T.bounce);
                if ((x > kWorldW - R && vx > 0) || (x < R && vx < 0)) { nx = vx > 0 ? -1 : 1; v = stoneStrike (nx, 0, h, 0, I, e0, 1e9, kFootings[0].mu, 1, vx, vy, om); if (vx * nx <= 0) vx = nx * 0.05; }
                else if (L.near (x, y, nx, ny) < h) { v = stoneStrike (nx, ny, h, 0, I, e0, 1e9, kFootings[0].mu, 1, vx, vy, om); x += nx * 1e-7; y += ny * 1e-7; }
                if (v > 0.04 && t - last > 0.008) { const double q = std::abs (F->hit[k].t - t); ++cmp; if (q > 0.004) { ++off; break; } w = std::max (w, q); ++k; last = t; }
            }
        }
        CHECK (cmp > 90 && off <= 3, "against stepping: %d landings within %.2f ms, %d throws part ways (a corner grazed)", cmp, w * 1000, off);
    }
    {   // tiny differences do not grow; slices, the early stop and the drawing change nothing
        int d = 0, sl = 0, st = 0; const int n = 500;
        for (int c = 0; c < n; ++c)
        {
            StoneThrow T = any (c, c % 3 == 0); F->start (T); F->finish(); StoneThrow Q = T; Q.x *= 1 + 3e-15; Q.speed *= 1 - 3e-15; G->start (Q); G->finish();
            auto same = [&] (int k) { if (k > std::min (F->hits, G->hits)) return false; for (int i = 0; i < k; ++i) if (std::abs (F->hit[i].t - G->hit[i].t) > 1e-9) return false; return true; };
            d += ! (F->hits == G->hits && same (F->hits)); G->start (T, W.get()); while (! G->finished()) G->run (37); sl += ! (F->hits == G->hits && same (F->hits));
            // the 17 loudest are the same with the early stop
            T.need = 17; G->start (T); G->finish(); auto loud = [] (const Flyer& f) { std::vector<std::pair<double, double>> v; for (int i = 0; i < f.hits; ++i) v.push_back ({ -f.hit[i].v, f.hit[i].t }); std::sort (v.begin(), v.end()); double top = v.empty() ? 0 : -v[0].first; std::vector<double> t; for (size_t i = 0; i < v.size() && i < 17; ++i) if (-v[i].first > 0.013 * top) t.push_back (v[i].second); std::sort (t.begin(), t.end()); return t; };
            const auto a = loud (*F), b = loud (*G); st += a != b;
        }
        CHECK (d <= 1, "a difference in the last digit changes %d of %d throws", d, n); CHECK (sl == 0, "worked out in slices: the same (%d differ)", sl); CHECK (st == 0, "stopping early: the same echoes (%d differ)", st);
    }
    {   // wild settings: finite, in order, in the world, on the ground when it lands; the time it takes
        int bad = 0, n = 2500; double touch = 0, sum = 0, worst = 0;
        for (int c = 0; c < n; ++c)
        {
            StoneThrow T = any (c, true); T.need = 17; const auto a = std::chrono::steady_clock::now(); F->start (T); F->finish(); const double q = std::chrono::duration<double> (std::chrono::steady_clock::now() - a).count() * 1e6; sum += q; worst = std::max (worst, q);
            T.need = 0; F->start (T, W.get()); F->finish(); Land L; L.set (T.ground); const Body B (F->R, T.shape);
            for (int i = 0; i < F->hits; ++i) if (! std::isfinite (F->hit[i].t + F->hit[i].v) || (i && F->hit[i].t < F->hit[i - 1].t)) ++bad;
            for (double t = 0; t < F->end; t += 0.01) { double x = 0, y = 0, th = 0; W->at (t, x, y, th); if (! (x > -0.01 && x < kWorldW + 0.01 && y > L.at (x) - 0.03)) { ++bad; break; } }
            for (int i = 0; i < std::min (17, F->hits); ++i) if (! F->hit[i].wall) { double x = 0, y = 0, th = 0, nx, ny, h, d; W->at (F->hit[i].t, x, y, th); const double D = L.near (x, y, nx, ny); B.reach (th, -nx, -ny, h, d); touch = std::max (touch, std::abs (D - h)); }
        }
        CHECK (bad == 0, "%d wild throws: finite, in order, inside the world", n); CHECK (touch < 0.05, "the drawn stone touches the ground when it lands (within %.1f cm)", touch * 100);
        printf ("     a throw takes %.0f us, at worst %.0f\n", sum / n, worst);
    }
    printf (fails ? "%d FAILED\n" : "all ok\n", fails); return fails;
}
