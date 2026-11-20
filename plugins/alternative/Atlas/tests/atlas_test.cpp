// Offline test of the Atlas engine (plain C++, no JUCE).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Atlas/Source plugins/alternative/Atlas/tests/atlas_test.cpp -o /tmp/atlas_test && /tmp/atlas_test
// SYNTHETIC only (sines, noise, impulses): this shows the maths, the routing and the timing work, not how a scene sounds in a game or a film.
#include "AtlasDsp.h"
#include <chrono>
#include <functional>
#include <memory>
#include <cstdio>
#include <random>

using namespace atl;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
static const double SR = 48000.0;

struct Scene
{
    std::vector<float> p;
    Scene() { p.resize ((size_t) numParams()); for (int i = 0; i < numParams(); ++i) p[(size_t) i] = params()[i].def; }
    void apply (const Vals& v) { for (auto& kv : v) p[(size_t) kv.first] = kv.second; }
    void noRooms() { for (int r = 0; r < kRooms; ++r) p[(size_t) pRoom (r, rfOn)] = 0; }
    void room (int r, float x, float y, float w, float d, float h, int wall, int fl, int ce) { Vals v; atl::room (v, r, x, y, w, d, h, wall, fl, ce); apply (v); }
    void door (int q, float x, float y, float w, float open) { Vals v; atl::door (v, q, x, y, w, open); apply (v); }
    void src (int s, float x, float y, float z = 1.5f) { Vals v; atl::source (v, s, x, y, z); apply (v); }
    void only (int s) { for (int k = 0; k < kSources; ++k) p[(size_t) pSource (k, sfOn)] = (k == s) ? 1.f : 0.f; }
    void lis (float x, float y) { p[(size_t) pLisX] = x; p[(size_t) pLisY] = y; }
    void set (int i, float v) { p[(size_t) i] = v; }
};

struct Out { std::vector<std::array<double, 8>> y; double sr = SR; };
// numIn inputs from gen (a function of the sample index and the channel); per-block hook can change the parameters
using Gen = std::function<double (long long, int)>;
static Out run (Dsp& d, Scene& sc, long long n, int numIn, const Gen& gen, sk::OutMode mode = sk::OutMode::stereo, const std::function<void (long long, Scene&)>& hook = nullptr)
{
    d.setOutput (mode, 0.0); d.setParams (sc.p.data());
    Out o; o.y.resize ((size_t) n); double in[8], out[8];
    for (long long i = 0; i < n; ++i)
    {
        if (i % 256 == 0) { if (hook) hook (i, sc); d.setParams (sc.p.data()); }
        for (int c = 0; c < 8; ++c) in[c] = c < numIn ? gen (i, c) : 0.0;
        d.processMulti (in, numIn, out);
        for (int c = 0; c < 8; ++c) o.y[(size_t) i][(size_t) c] = out[c];
    }
    return o;
}
static double rmsDb (const Out& o, int ch, double a, double b)
{
    double s = 0; size_t n = 0; for (size_t i = (size_t) (a * SR); i < (size_t) (b * SR) && i < o.y.size(); ++i, ++n) s += o.y[i][(size_t) ch] * o.y[i][(size_t) ch];
    return 10 * std::log10 (s / std::max<size_t> (1, n) + 1e-20);
}
static double powDb (const Out& o, double a, double b) { double s = 0; for (int c = 0; c < 8; ++c) s += std::pow (10.0, rmsDb (o, c, a, b) / 10.0); return 10 * std::log10 (s + 1e-20); }
static bool finite (const Out& o) { for (auto& f : o.y) for (double v : f) if (! std::isfinite (v)) return false; return true; }
static Gen sineIn (double f, double amp, int onlyCh = 0) { return [=] (long long i, int c) { return c == onlyCh ? amp * std::sin (2 * M_PI * f * (double) i / SR) : 0.0; }; }
static Gen noiseIn (double amp, double len, unsigned seed = 1, int onlyCh = 0)
{ auto r = std::make_shared<std::mt19937> (seed); auto u = std::make_shared<std::uniform_real_distribution<double>> (-1, 1);
  return [=] (long long i, int c) { const double x = amp * (*u) (*r); return (c == onlyCh && (double) i < len * SR) ? x : 0.0; }; }
static Gen impulseIn (long long at, int onlyCh = 0) { return [=] (long long i, int c) { return (c == onlyCh && i == at) ? 1.0 : 0.0; }; }

int main()
{
    // 1. distance: 6 dB per doubling, no rooms, no air (doppler off so nothing moves)
    {
        double lv[3]; const double ds[3] = { 2.0, 4.0, 8.0 };
        for (int k = 0; k < 3; ++k)
        {
            Scene sc; sc.noRooms(); sc.only (0); sc.src (0, 100, 100, 1.7f); sc.lis (100, 100 - (float) ds[k]); sc.set (pAir, 0); sc.set (pDoppler, 0); sc.set (pCeiling, 0); sc.set (pRolloff, 1);
            Dsp d; d.prepare (SR); const auto o = run (d, sc, (long long) (SR * 1.0), 1, sineIn (1000, 0.1));
            lv[k] = powDb (o, 0.5, 1.0);
        }
        std::printf ("distance: 2 m %.1f dB, 4 m %.1f dB, 8 m %.1f dB (6 dB per doubling)\n", lv[0], lv[1], lv[2]);
        CHECK (std::abs ((lv[0] - lv[1]) - 6.0) < 0.5 && std::abs ((lv[1] - lv[2]) - 6.0) < 0.5, "6 dB per doubling");
        Scene sc; sc.noRooms(); sc.only (0); sc.src (0, 100, 100, 1.7f); sc.lis (100, 100 - 4.f); sc.set (pAir, 0); sc.set (pDoppler, 0); sc.set (pRolloff, 0);
        Dsp d; d.prepare (SR); const auto o = run (d, sc, (long long) (SR * 1.0), 1, sineIn (1000, 0.1)); std::printf ("rolloff 0 at 4 m: %.1f dB (the input is -23 dB RMS)\n", powDb (o, 0.5, 1.0));
        CHECK (powDb (o, 0.5, 1.0) > -26.0, "rolloff 0 keeps the level");
    }
    // 2. travel time with Doppler on: an impulse at 34.3 m is heard at 100 ms
    {
        Scene sc; sc.noRooms(); sc.only (0); sc.src (0, 100, 100, 1.7f); sc.lis (100, 100 - 34.3f); sc.set (pAir, 0); sc.set (pDoppler, 1); sc.set (pCeiling, 0); sc.set (pLisZ, 1.7f);
        Dsp d; d.prepare (SR); const auto o = run (d, sc, (long long) (SR * 0.3), 1, impulseIn (100));
        size_t pk = 0; double best = 0; for (size_t i = 0; i < o.y.size(); ++i) { const double a = std::abs (o.y[i][0]) + std::abs (o.y[i][1]); if (a > best) { best = a; pk = i; } }
        const double ms = ((double) pk - 100 - d.getLatencySamples()) / SR * 1000.0; std::printf ("travel time of 34.3 m: peak at %.2f ms after the input (ideal 100 ms)\n", ms);
        CHECK (std::abs (ms - 100.0) < 1.5, "travel time");
    }
    // 3. the reverb does not fall with distance: the tail 1 to 1.5 s after a burst, at 2 m and 8 m, in the hall
    {
        double t[2]; const double ds[2] = { 2.0, 8.0 };
        for (int k = 0; k < 2; ++k)
        {
            Scene sc; sc.only (0); sc.room (0, 10, 10, 20, 30, 4, sk::room::MatPlaster, sk::room::MatFlagstone, sk::room::MatWood); sc.src (0, 20, 14, 1.5f); sc.lis (20, 14 + (float) ds[k]);
            sc.set (pDoppler, 0); sc.set (pCeiling, 0);
            Dsp d; d.prepare (SR); const auto o = run (d, sc, (long long) (SR * 2.2), 1, noiseIn (0.3, 0.5)); t[k] = powDb (o, 1.1, 1.6);
        }
        std::printf ("hall tail (1.1 to 1.6 s) at 2 m %.1f dB, at 8 m %.1f dB\n", t[0], t[1]);
        CHECK (std::abs (t[0] - t[1]) < 1.5, "the tail follows the room and not the distance");
    }
    // 4. a door: a source in the next room, a listener facing north with the door to the east
    {
        auto build = [] (double open, Scene& sc)
        {
            sc.only (0); sc.room (0, 10, 10, 8, 6, 3, sk::room::MatPlaster, sk::room::MatCarpet, sk::room::MatPlaster); sc.room (1, 18, 10, 8, 6, 3, sk::room::MatPlaster, sk::room::MatCarpet, sk::room::MatPlaster);
            sc.set (pReverb, -36); sc.set (pEarly, -36); sc.set (pDoppler, 0); sc.set (pCeiling, 0); sc.set (pAir, 0);
            sc.src (0, 23, 13.5f, 1.7f); sc.lis (16, 13.5f);
            if (open >= 0) sc.door (0, 18, 13.5f, 1.0f, (float) open);
        };
        double lv[4]; double lr[2];
        const double opens[4] = { 100, 50, 0, -1 };
        for (int k = 0; k < 4; ++k)
        {
            Scene sc; build (opens[k], sc); Dsp d; d.prepare (SR); const auto o = run (d, sc, (long long) (SR * 1.5), 1, noiseIn (0.2, 1.4)); lv[k] = powDb (o, 0.8, 1.4);
            if (k == 0) { lr[0] = rmsDb (o, 0, 0.8, 1.4); lr[1] = rmsDb (o, 1, 0.8, 1.4); }
        }
        std::printf ("door open 100 %% %.1f dB, 50 %% %.1f dB, closed %.1f dB, no door (wall only) %.1f dB; open door: left %.1f dB, right %.1f dB\n", lv[0], lv[1], lv[2], lv[3], lr[0], lr[1]);
        CHECK (lv[0] > lv[1] + 0.5 && lv[1] > lv[2] + 3.0, "level follows how open the door is");
        CHECK (lv[2] > lv[3] + 3.0, "a closed door leaks more than a bare wall");
        CHECK (lv[3] < lv[0] - 12.0, "a wall stops most of the sound");
        CHECK (lr[1] > lr[0] + 6.0, "the sound comes from the door's side (east, on the right)");
    }
    // 5. walking through the door: no jumps in the level (100 ms windows), reverb included
    {
        Scene sc; sc.only (0); sc.room (0, 10, 10, 8, 6, 3, sk::room::MatPlaster, sk::room::MatCarpet, sk::room::MatPlaster); sc.room (1, 18, 10, 8, 6, 3, sk::room::MatStone, sk::room::MatFlagstone, sk::room::MatStone);
        sc.door (0, 18, 13.5f, 1.0f, 100.f); sc.src (0, 24, 13.5f, 1.5f); sc.set (pCeiling, 0); sc.set (pDoppler, 0);
        Vals w; way (w, 0, 11.f, 13.5f, 0.f); way (w, 1, 25.f, 13.5f, 14.f); walk (w, 2, loopOnce); sc.apply (w); sc.set (pFaceMode, faceFixed);
        Dsp d; d.prepare (SR); const auto o = run (d, sc, (long long) (SR * 15.0), 1, noiseIn (0.2, 15.0));
        double worst = 0, prev = 0; int worstAt = 0;
        for (int w100 = 5; w100 < 140; ++w100) { const double l = powDb (o, w100 * 0.1, w100 * 0.1 + 0.1); if (w100 > 5) { const double j = std::abs (l - prev); if (j > worst) { worst = j; worstAt = w100; } } prev = l; }
        if (getenv ("ATLAS_VERBOSE")) for (int w100 = 55; w100 < 90; ++w100) std::printf ("  %.1f s: %.1f dB (L %.1f R %.1f)\n", w100 * 0.1, powDb (o, w100 * 0.1, w100 * 0.1 + 0.1), rmsDb (o, 0, w100 * 0.1, w100 * 0.1 + 0.1), rmsDb (o, 1, w100 * 0.1, w100 * 0.1 + 0.1));
        std::printf ("walk through a door: the biggest jump between 100 ms windows %.1f dB (at %.1f s)\n", worst, worstAt * 0.1);
        CHECK (worst < 6.0, "level jumps while walking through a door");
    }
    // 6. the path: positions at times (once, loop, ping-pong) and the walking direction
    {
        Scene sc; sc.noRooms(); Vals w; way (w, 0, 0.f, 0.f, 0.f); way (w, 1, 10.f, 0.f, 10.f); way (w, 2, 10.f, 10.f, 20.f); walk (w, 3, loopOnce); sc.apply (w);
        Dsp d; d.prepare (SR); sc.only (0);
        auto at = [&] (double t, int loop, double speed = 1.0)
        {
            Scene s2 = sc; s2.set (pPathLoop, (float) loop); s2.set (pPathSpeed, (float) speed); Dsp dd; dd.prepare (SR);
            run (dd, s2, (long long) (t * SR), 1, [] (long long, int) { return 0.0; }); Dsp::View v; dd.fillView (v); return v;
        };
        auto v1 = at (5.0, loopOnce), v2 = at (15.0, loopOnce), v3 = at (30.0, loopOnce), v4 = at (25.0, loopLoop), v5 = at (25.0, loopPingPong), v6 = at (5.0, loopOnce, 2.0);
        std::printf ("path: 5 s (%.1f, %.1f), 15 s (%.1f, %.1f), 30 s once (%.1f, %.1f), 25 s loop (%.1f, %.1f), 25 s ping-pong (%.1f, %.1f), 5 s at x2 (%.1f, %.1f), heading at 15 s %.0f deg\n",
                     v1.lisX, v1.lisY, v2.lisX, v2.lisY, v3.lisX, v3.lisY, v4.lisX, v4.lisY, v5.lisX, v5.lisY, v6.lisX, v6.lisY, v2.heading * 180 / M_PI);
        CHECK (std::abs (v1.lisX - 5) < 0.3 && std::abs (v1.lisY) < 0.1, "5 s");
        CHECK (std::abs (v2.lisX - 10) < 0.3 && std::abs (v2.lisY - 5) < 0.3, "15 s");
        CHECK (std::abs (v3.lisX - 10) < 0.1 && std::abs (v3.lisY - 10) < 0.1, "once stops at the end");
        CHECK (std::abs (v4.lisX - 5) < 0.3 && std::abs (v4.lisY) < 0.3, "loop");
        CHECK (std::abs (v5.lisX - 10) < 0.3 && std::abs (v5.lisY - 5) < 0.4, "ping-pong comes back");
        CHECK (std::abs (v6.lisX - 10) < 0.3 && std::abs (v6.lisY) < 0.3, "twice the speed");
        CHECK (std::abs (v2.heading - M_PI) < 0.2 || std::abs (std::abs (v2.heading) - M_PI) < 0.2, "facing the walking direction (south)");
    }
    // 7. Doppler: a source driven toward the listener at 20 m/s shifts a 1 kHz tone up by about 58 Hz; with Doppler off it does not
    {
        for (int dop = 1; dop >= 0; --dop)
        {
            Scene sc; sc.noRooms(); sc.only (0); sc.set (pAir, 0); sc.set (pDoppler, (float) dop); sc.set (pCeiling, 0); sc.lis (200, 100);
            const double v = 20.0; const double x0 = 200.0 - 150.0;   // a head start of 150 m to the west, walking east at 20 m/s
            Dsp d; d.prepare (SR);
            const auto o = run (d, sc, (long long) (SR * 5.0), 1, sineIn (1000, 0.1), sk::OutMode::stereo, [&] (long long i, Scene& s) { s.src (0, (float) (x0 + v * (double) i / SR), 100.f, 1.7f); s.set (pCeiling, 0); });
            // frequency from zero crossings of the left channel over 3 to 4 s
            int zc = 0; double first = -1, last = -1;
            for (size_t i = (size_t) (3.0 * SR); i < (size_t) (4.0 * SR); ++i) if (o.y[i - 1][0] <= 0 && o.y[i][0] > 0) { if (first < 0) first = (double) i; last = (double) i; ++zc; }
            const double f = (zc - 1) * SR / (last - first);
            std::printf ("doppler %s: 1000 Hz tone heard at %.1f Hz (ideal %.1f Hz with the source approaching at %.0f m/s)\n", dop ? "on" : "off", f, dop ? 1000.0 / (1.0 - v / 343.0) : 1000.0, v);
            if (dop) CHECK (std::abs (f - 1000.0 / (1.0 - v / 343.0)) < 8.0, "doppler on"); else CHECK (std::abs (f - 1000.0) < 8.0, "doppler off keeps the pitch");
        }
    }
    // 8. the first echoes of a room: the floor reflection's excess delay and level, against the image source
    {
        Scene sc; sc.only (0); sc.room (0, 10, 10, 12, 9, 4, sk::room::MatStone, sk::room::MatStone, sk::room::MatStone); sc.src (0, 16, 13, 1.6f); sc.lis (16, 16); sc.set (pLisZ, 1.6f);
        sc.set (pDoppler, 0); sc.set (pReverb, -36); sc.set (pCeiling, 0); sc.set (pAir, 0);
        Dsp d; d.prepare (SR); const auto o = run (d, sc, (long long) (SR * 0.3), 1, impulseIn (100));
        // direct is at 0 delay (excess mode); the floor image is 2 x 1.6 m below: path sqrt (3^2 + 3.2^2) = 4.386 m vs 3 m
        const double ex = (std::sqrt (9.0 + 3.2 * 3.2) - 3.0) / 343 * 1000, exWall = (std::sqrt (std::pow (2 * 6.0 + 0.0, 2) + 0) ); (void) exWall;
        std::vector<std::pair<double, double>> pk;   // time ms, level
        for (size_t i = 120; i + 1 < o.y.size() && i < (size_t) (0.05 * SR); ++i) { const double a = std::abs (o.y[i][0]) + std::abs (o.y[i][1]); if (a > std::abs (o.y[i - 1][0]) + std::abs (o.y[i - 1][1]) && a >= std::abs (o.y[i + 1][0]) + std::abs (o.y[i + 1][1]) && a > 0.02) pk.push_back ({ ((double) i - 100 - d.getLatencySamples()) / SR * 1000.0, a }); }
        double firstMs = pk.empty() ? -1 : pk[0].first;
        std::printf ("first echoes: %zu peaks in 50 ms, the first after the direct sound at %.2f ms (the floor image: %.2f ms)\n", pk.size(), firstMs, ex);
        CHECK (pk.size() >= 4, "several early reflections");
        bool found = false; for (auto& p : pk) if (std::abs (p.first - ex) < 0.6) found = true;
        CHECK (found, "the floor reflection is where the image source puts it");
    }
    // 9. outdoor echoes: a wall 55 m to the east of a listener at the origin; the source 4 m north of the listener
    {
        Scene sc; sc.noRooms(); sc.only (0); sc.set (pEchoOn, 1); sc.set (pEchoAng, 90); sc.set (pEchoDist, 55); sc.set (pEchoDist + 1, 0); sc.set (pEchoDist + 2, 0); sc.src (0, 0, -4, 1.7f); sc.lis (0, 0); sc.set (pLisX, 0); sc.set (pLisY, 0);
        sc.set (pDoppler, 0); sc.set (pAir, 0); sc.set (pCeiling, 0); sc.set (pLisZ, 1.7f);
        Dsp d; d.prepare (SR); const auto o = run (d, sc, (long long) (SR * 0.6), 1, impulseIn (100));
        const double ex = (std::hypot (110.0, 4.0) - 4.0) / 343 * 1000;
        size_t pk = 0; double best = 0; for (size_t i = 3000; i < o.y.size(); ++i) { const double a = std::abs (o.y[i][0]) + std::abs (o.y[i][1]); if (a > best) { best = a; pk = i; } }
        const double ms = ((double) pk - 100 - d.getLatencySamples()) / SR * 1000.0; std::printf ("outdoor echo: at %.1f ms (ideal %.1f ms), level %.1f dB re the direct sound\n", ms, ex, 20 * std::log10 (best / 0.25));
        CHECK (std::abs (ms - ex) < 1.5, "echo time");
        // the echo comes from the east: more on the right
        double l = 0, r = 0; for (size_t i = pk - 20; i < pk + 20; ++i) { l += std::abs (o.y[i][0]); r += std::abs (o.y[i][1]); }
        CHECK (r > 2.0 * l, "the echo comes from the wall's side");
    }
    // 10. every output mode, every channel count, wild changes: finite, repeatable; CPU
    {
        const sk::OutMode modes[4] = { sk::OutMode::stereo, sk::OutMode::binaural, sk::OutMode::surround51, sk::OutMode::surround71 }; const int ins[4] = { 1, 2, 6, 8 };
        double worst = 0;
        for (int m = 0; m < 4; ++m)
        {
            Scene sc; Vals w; way (w, 0, 12.f, 15.f, 0.f); way (w, 1, 28.f, 15.f, 8.f); way (w, 2, 30.f, 20.f, 14.f); walk (w, 3); sc.apply (w);
            sc.apply (presets()[2].values); sc.set (pEchoOn, 1);
            Dsp d; d.prepare (SR); std::mt19937 rg (7 + m); std::uniform_real_distribution<double> U (0, 1);
            const auto t0 = std::chrono::steady_clock::now();
            const auto o = run (d, sc, (long long) (SR * 8.0), ins[m], noiseIn (0.1, 8.0, 3 + m), modes[m], [&] (long long i, Scene& s)
            { if (i % 24000 == 0 && i > 0) for (int k = 0; k < numParams(); ++k) if (U (rg) < 0.15 && k < pLisX) s.p[(size_t) k] = (float) (params()[k].lo + U (rg) * (params()[k].hi - params()[k].lo)); });
            worst = std::max (worst, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 8.0 * 100.0);
            CHECK (finite (o), "mode %d not finite", m);
            double pk = 0; for (auto& f : o.y) for (double v : f) pk = std::max (pk, std::abs (v)); CHECK (pk <= 1.0 + 1e-9, "mode %d peaks %.2f", m, pk);
        }
        std::printf ("all output modes and channel counts finite and under the ceiling; worst CPU %.1f %% of real time (scene with two rooms, walking, wild changes)\n", worst);
        Scene sc; sc.apply (presets()[2].values); Dsp a, b; a.prepare (SR); b.prepare (SR);
        const auto oa = run (a, sc, (long long) (SR * 2.0), 2, noiseIn (0.1, 2.0, 5)), ob = run (b, sc, (long long) (SR * 2.0), 2, noiseIn (0.1, 2.0, 5));
        bool same = true; for (size_t i = 0; i < oa.y.size(); ++i) if (oa.y[i] != ob.y[i]) { same = false; break; }
        CHECK (same, "not repeatable");
        // every preset renders
        for (size_t k = 0; k < presets().size(); ++k) { Scene s2; s2.apply (presets()[k].values); Dsp dd; dd.prepare (SR); const auto o2 = run (dd, s2, (long long) (SR * 1.0), 2, noiseIn (0.1, 1.0, 9)); CHECK (finite (o2), "preset %zu", k); }
    }
    std::printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}
