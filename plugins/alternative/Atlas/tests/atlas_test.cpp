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
    Scene() { p.resize ((size_t) numParams()); for (int i = 0; i < numParams(); ++i) p[(size_t) i] = params()[i].def; p[(size_t) pKeepLevel] = 0.f; }
    void apply (const Vals& v) { for (auto& kv : v) p[(size_t) kv.first] = kv.second; }
    void noRooms() { for (int r = 0; r < kRooms; ++r) p[(size_t) pRoom (r, rfOn)] = 0; }
    void room (int r, float x, float y, float w, float d, float h, int wall, int fl, int ce) { Vals v; atl::room (v, r, x, y, w, d, h, wall, fl, ce); apply (v); }
    void door (int q, float x, float y, float w, float open, float h = 2.1f) { Vals v; atl::door (v, q, x, y, w, open, h); apply (v); }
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
    // 0. impossible doors (1.5.0): a door that leads to a room it does not touch
    {
        auto build = [&] (bool impossible, bool exitWest)
        {
            Scene sc; sc.noRooms(); sc.only (0); sc.set (pAir, 0); sc.set (pCeiling, 0); sc.set (pRolloff, 1); sc.set (pRefDist, 1); sc.set (pReverb, -60);
            if (impossible) { sc.room (0, 0, 0, 8, 8, 3, 2, 5, 1); sc.room (1, 100, 100, 8, 8, 3, 2, 5, 1); }
            else { sc.room (0, 0, 0, 8, 8, 3, 2, 5, 1); sc.room (1, 8, 0, 8, 8, 3, 2, 5, 1); }
            sc.door (0, 8, 4, 1.2f, 100.f);
            if (impossible) { sc.set (pTwist (0, twTo), 2.f); sc.set (pTwist (0, twX), exitWest ? -3.f : 3.f); sc.set (pTwist (0, twY), 0.f); }
            sc.src (0, 4, 4, 1.5f);
            if (impossible) sc.lis (104.f, 104.f); else sc.lis (11.f, 4.f);
            return sc;
        };
        auto firstArrival = [&] (const Out& o, int ch) { double pk = 0; for (auto& f : o.y) pk = std::max (pk, std::abs (f[(size_t) ch])); for (size_t i = 0; i < o.y.size(); ++i) if (std::abs (o.y[i][(size_t) ch]) > 0.3 * pk) return (double) i / SR; return -1.0; };
        double t[3], lvl[3]; Out oo[3];
        for (int k = 0; k < 3; ++k)
        {
            Scene sc = k == 0 ? build (false, true) : build (true, k == 1);
            if (k == 2) sc.set (pTwist (0, twTo), 0.f);   // the same far rooms, the door as built
            Dsp d; d.prepare (SR);
            oo[k] = run (d, sc, (long long) (SR * 0.6), 1, impulseIn (2000));
            const double peakA = firstArrival (oo[k], 0), peakB = firstArrival (oo[k], 1);
            t[k] = peakA < 0 ? peakB : (peakB < 0 ? peakA : std::min (peakA, peakB)) - 2000.0 / SR; lvl[k] = powDb (oo[k], 0.0, 0.5);
        }
        std::printf ("impossible door: arrival %.2f ms (real neighbour %.2f ms; 7 m = %.2f ms), level %.1f dB (neighbour %.1f dB), door as built between far rooms %.1f dB\n", 1000 * t[1], 1000 * t[0], 7.0 / 343.0 * 1000, lvl[1], lvl[0], lvl[2]);
        CHECK (std::abs (t[1] - t[0]) < 0.0005, "an impossible door: only the 7 m either side counted, the same arrival as through a real door (the 150 m between the rooms is not)");
        CHECK (std::abs (lvl[1] - lvl[0]) < 3.0, "an impossible door: as loud as the same way through a real door");
        CHECK (lvl[2] < lvl[1] - 30.0, "the door as built between far rooms: almost nothing arrives");
        const double lw = rmsDb (oo[1], 0, 0.0, 0.1), rw = rmsDb (oo[1], 1, 0.0, 0.1);
        std::printf ("exit west of you: left %.1f dB, right %.1f dB\n", lw, rw);
        CHECK (lw > rw + 3.0, "the sound arrives from the exit's side (west: left)");
        Scene se = build (true, false); Dsp d2; d2.prepare (SR); const auto oe = run (d2, se, (long long) (SR * 0.6), 1, impulseIn (2000));
        CHECK (rmsDb (oe, 1, 0.0, 0.1) > rmsDb (oe, 0, 0.0, 0.1) + 3.0, "exit east: right");
        CHECK (finite (oo[1]) && finite (oe), "no NaN");
        // swapping source and listener: the way back through the door (entered at the exit, left at the door)
        Scene sb = build (true, true); sb.src (0, 104, 104, 1.5f); sb.lis (4.f, 4.f); sb.set (pSource (0, sfX), 104.f);
        Dsp d3; d3.prepare (SR); const auto ob = run (d3, sb, (long long) (SR * 0.6), 1, impulseIn (2000));
        const double tb = std::min (firstArrival (ob, 0), firstArrival (ob, 1)) - 2000.0 / SR;
        std::printf ("the way back: %.2f ms\n", 1000 * tb);
        CHECK (std::abs (tb - t[0]) < 0.0008, "an impossible door works both ways: the way back is also 7 m");
    }
    // 1. distance: 6 dB per doubling, no rooms, no air (doppler off so nothing moves)
    {
        double lv[3]; const double ds[3] = { 2.0, 4.0, 8.0 };
        for (int k = 0; k < 3; ++k)
        {
            Scene sc; sc.noRooms(); sc.only (0); sc.src (0, 100, 100, 1.7f); sc.lis (100, 100 - (float) ds[k]); sc.set (pAir, 0); sc.set (pDoppler, 0); sc.set (pCeiling, 0); sc.set (pRolloff, 1); sc.set (pRefDist, 1);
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
    // ===== the reverb audit's fixes =====
    // 11. an opening: the straight line through it loses nothing, a line that misses it goes round the jamb (quieter, darker)
    {
        auto build = [] (Scene& sc, double lisY)
        {
            sc.only (0); sc.room (0, 10, 10, 8, 10, 3, sk::room::MatPlaster, sk::room::MatCarpet, sk::room::MatPlaster); sc.room (1, 18, 10, 8, 10, 3, sk::room::MatPlaster, sk::room::MatCarpet, sk::room::MatPlaster);
            sc.set (pReverb, -36); sc.set (pEarly, -36); sc.set (pDoppler, 0); sc.set (pCeiling, 0); sc.set (pAir, 0); sc.set (pOutdoor, 0);
            sc.door (0, 18, 15.f, 1.0f, 100.f); sc.src (0, 24, 15.f, 1.7f); sc.lis (14.f, (float) lisY);
        };
        double lv[3], hf[3]; const double ys[3] = { 15.0, 15.4, 19.5 };   // on the axis, still inside the opening's line, well off it
        for (int k = 0; k < 3; ++k)
        {
            Scene sc; build (sc, ys[k]); Dsp d; d.prepare (SR); const auto o = run (d, sc, (long long) (SR * 1.5), 1, noiseIn (0.2, 1.4)); lv[k] = powDb (o, 0.8, 1.4);
            // the highs against the lows: a darker sound has less
            Scene s2; build (s2, ys[k]); Dsp d2; d2.prepare (SR);
            const auto o2 = run (d2, s2, (long long) (SR * 1.5), 1, [&] (long long i, int c) { return c == 0 ? 0.1 * std::sin (2 * M_PI * 6000.0 * (double) i / SR) : 0.0; }); hf[k] = powDb (o2, 0.8, 1.4);
        }
        std::printf("opening 1 m wide at y 15: listener on the axis %.1f dB, 0.4 m off (still through the opening) %.1f dB, 2.5 m off (round the jamb) %.1f dB; the 6 kHz level %.1f / %.1f / %.1f dB\n", lv[0], lv[1], lv[2], hf[0], hf[1], hf[2]);
        CHECK (std::abs (lv[1] - lv[0]) < 1.0, "off the axis but still in line with the opening costs nothing but distance");
        CHECK (lv[2] < lv[0] - 2.0, "round the jamb is quieter");
        CHECK ((hf[2] - lv[2]) < (hf[0] - lv[0]) - 1.0, "round the jamb is darker");
    }
    // 12. two doors to one room: one closing while the other stays open does not jump; the second route is used when the first closes
    {
        Scene sc; sc.only (0); sc.room (0, 10, 10, 8, 12, 3, sk::room::MatPlaster, sk::room::MatCarpet, sk::room::MatPlaster); sc.room (1, 18, 10, 8, 12, 3, sk::room::MatPlaster, sk::room::MatCarpet, sk::room::MatPlaster);
        sc.door (0, 18, 13.f, 1.0f, 100.f); sc.door (1, 18, 17.f, 1.0f, 100.f);
        sc.set (pReverb, -36); sc.set (pEarly, -36); sc.set (pDoppler, 0); sc.set (pCeiling, 0); sc.set (pAir, 0); sc.src (0, 24, 15.f, 1.7f); sc.lis (14.f, 15.f);
        Dsp d; d.prepare (SR);
        const auto o = run (d, sc, (long long) (SR * 6.0), 1, noiseIn (0.2, 6.0), sk::OutMode::stereo, [] (long long i, Scene& s) { const double t = (double) i / SR; s.set (pPortal (0, qfOpen), (float) std::clamp (100.0 * (1.0 - (t - 1.0) / 2.0), 0.0, 100.0)); s.set (pPortal (1, qfOpen), (float) std::clamp (100.0 * ((t - 3.5) / 2.0), 0.0, 100.0) * 0.0 + 100.0); });
        double worst = 0, prev = 0; for (int w = 2; w < 58; ++w) { const double l = powDb (o, w * 0.1, w * 0.1 + 0.1); if (w > 2) worst = std::max (worst, std::abs (l - prev)); prev = l; }
        std::printf("door 1 closing over 2 s with door 2 open: the biggest change between 100 ms windows %.1f dB\n", worst);
        CHECK (worst < 2.5, "closing one of two doors is smooth");
    }
    // 13. an object in the way: quieter than without it, and a source stepping out from behind it grows smoothly
    {
        Scene sc; sc.noRooms(); sc.only (0); sc.set (pDoppler, 0); sc.set (pAir, 0); sc.set (pCeiling, 0); sc.set (pOutdoor, 0); sc.src (0, 100, 90, 1.7f); sc.lis (100, 100);
        double lv[2];
        for (int k = 0; k < 2; ++k)
        {
            Scene s2 = sc; if (k == 1) { s2.set (pObstacle (0, ofOn), 1); s2.set (pObstacle (0, ofX), 99.f); s2.set (pObstacle (0, ofY), 94.f); s2.set (pObstacle (0, ofW), 2.f); s2.set (pObstacle (0, ofD), 2.f); s2.set (pObstacle (0, ofMat), (float) sk::room::MatStone); }
            Dsp d; d.prepare (SR); const auto o = run (d, s2, (long long) (SR * 1.0), 1, sineIn (1000, 0.1)); lv[k] = powDb (o, 0.5, 1.0);
        }
        std::printf("a 2 m stone object between a source and you: %.1f dB without, %.1f dB with\n", lv[0], lv[1]);
        CHECK (lv[1] < lv[0] - 3.0 && lv[1] > lv[0] - 30.0, "an object takes some of the sound and not all");
        Scene s3 = sc; s3.set (pObstacle (0, ofOn), 1); s3.set (pObstacle (0, ofX), 99.f); s3.set (pObstacle (0, ofY), 94.f); s3.set (pObstacle (0, ofW), 2.f); s3.set (pObstacle (0, ofD), 2.f);
        Dsp d; d.prepare (SR);
        const auto o = run (d, s3, (long long) (SR * 4.0), 1, noiseIn (0.2, 4.0), sk::OutMode::stereo, [] (long long i, Scene& s) { s.src (0, (float) (100.0 + 3.0 * ((double) i / SR - 1.0)), 90.f, 1.7f); s.set (pCeiling, 0); });
        double worst = 0, prev = 0; for (int w = 2; w < 38; ++w) { const double l = powDb (o, w * 0.1, w * 0.1 + 0.1); if (w > 2) worst = std::max (worst, std::abs (l - prev)); prev = l; }
        std::printf("a source walking past the object's edge: the biggest change between 100 ms windows %.1f dB\n", worst);
        CHECK (worst < 8.0, "stepping out from behind an object is smooth (the shadow edge is steep: 6 dB in 0.3 m at 1 kHz)");
    }
    // 13b. an object in a room: a free-standing one dims the direct sound, one from wall to wall (nothing to go round) all but stops it
    {
        auto level = [] (int kind)
        {
            Scene sc; sc.only (0); sc.room (0, 10, 10, 12, 9, 3, sk::room::MatPlaster, sk::room::MatCarpet, sk::room::MatPlaster);
            sc.set (pDoppler, 0); sc.set (pAir, 0); sc.set (pCeiling, 0); sc.set (pEarly, -90); sc.set (pReverb, -90); sc.src (0, 13, 14.5f, 1.7f); sc.lis (19, 14.5f);
            if (kind == 1) { sc.set (pObstacle (0, ofOn), 1); sc.set (pObstacle (0, ofX), 15.f); sc.set (pObstacle (0, ofY), 13.5f); sc.set (pObstacle (0, ofW), 2.f); sc.set (pObstacle (0, ofD), 2.f); sc.set (pObstacle (0, ofMat), (float) sk::room::MatStone); }
            if (kind == 2) { sc.set (pObstacle (0, ofOn), 1); sc.set (pObstacle (0, ofX), 15.f); sc.set (pObstacle (0, ofY), 10.f); sc.set (pObstacle (0, ofW), 2.f); sc.set (pObstacle (0, ofD), 9.f); sc.set (pObstacle (0, ofMat), (float) sk::room::MatStone); }
            if (kind == 3) { sc.set (pObstacle (0, ofOn), 1); sc.set (pObstacle (0, ofX), 15.f); sc.set (pObstacle (0, ofY), 10.f); sc.set (pObstacle (0, ofW), 2.f); sc.set (pObstacle (0, ofD), 8.7f); sc.set (pObstacle (0, ofMat), (float) sk::room::MatStone); }   // a 30 cm gap by the wall
            Dsp d; d.prepare (SR); const auto o = run (d, sc, (long long) (SR * 1.0), 1, sineIn (1000, 0.1)); return powDb (o, 0.5, 1.0);
        };
        const double none = level (0), pillar = level (1), full = level (2), gap = level (3);
        std::printf ("in a room, direct sound: no object %.1f dB, a 2 m stone block %.1f dB, a block from wall to wall %.1f dB, a block with a 30 cm gap %.1f dB\n", none, pillar, full, gap);
        CHECK (pillar < none - 3.0, "a free-standing block dims the sound");
        CHECK (full < none - 20.0, "a block from wall to wall stops the sound (it was %.1f dB down)", none - full);
        CHECK (gap < none - 6.0 && gap > full - 1.0, "a narrow gap lets a little round");
    }
    // 13c. rooms side by side with no door: the one wall between them lets some through (it is counted once, not once for each room)
    {
        auto level = [] (int wallMat, bool rooms)
        {
            Scene sc; sc.only (0);
            if (rooms) { sc.room (0, 10, 10, 8, 8, 3, wallMat, sk::room::MatCarpet, sk::room::MatPlaster); sc.room (1, 18, 10, 8, 8, 3, wallMat, sk::room::MatCarpet, sk::room::MatPlaster); }
            else sc.noRooms();
            sc.set (pOutdoor, 0); sc.set (pDoppler, 0); sc.set (pAir, 0); sc.set (pCeiling, 0); sc.set (pEarly, -90); sc.set (pReverb, -90); sc.src (0, 16, 14.f, 1.7f); sc.lis (20, 14.f);
            Dsp d; d.prepare (SR); const auto o = run (d, sc, (long long) (SR * 1.0), 1, sineIn (1000, 0.1)); return powDb (o, 0.5, 1.0);
        };
        const double open = level (0, false), plaster = level (sk::room::MatPlaster, true), wood = level (sk::room::MatWood, true), stone = level (sk::room::MatStone, true);
        std::printf ("through the wall between two rooms, 4 m apart: open air %.1f dB, plaster %.1f dB (%.1f down), wood %.1f dB (%.1f down), stone %.1f dB (%.1f down)\n", open, plaster, open - plaster, wood, open - wood, stone, open - stone);
        CHECK (open - plaster < 40.0 && open - plaster > 15.0, "plaster: a heard, muffled sound (%.1f dB down)", open - plaster);
        CHECK (open - wood < open - plaster, "wood lets more through than plaster");
        CHECK (open - stone < 55.0, "even stone lets a trace through (%.1f dB down)", open - stone);
    }
    // 14. timing follows the room: a big room's tail starts later than a small one's
    {
        double t10[2];
        for (int k = 0; k < 2; ++k)
        {
            Scene sc; sc.only (0); if (k == 0) sc.room (0, 10, 10, 4, 3, 2.5f, sk::room::MatPlaster, sk::room::MatCarpet, sk::room::MatPlaster); else sc.room (0, 10, 10, 40, 16, 20, sk::room::MatVaultedStone, sk::room::MatFlagstone, sk::room::MatVaultedStone);
            sc.set (pDoppler, 0); sc.set (pCeiling, 0); sc.set (pEarly, -36); sc.set (pAutoTime, 1); sc.src (0, k == 0 ? 11.f : 20.f, k == 0 ? 11.f : 14.f, 1.5f); sc.lis (k == 0 ? 12.f : 22.f, k == 0 ? 11.f : 14.f); sc.set (pOutdoor, 0);
            Dsp d; d.prepare (SR); const auto o = run (d, sc, (long long) (SR * 1.5), 1, impulseIn (100));
            // the time at which a tenth of the tail's energy (after the first 3 ms) has come
            double tot = 0; for (size_t i = (size_t) (0.006 * SR); i < o.y.size(); ++i) for (int c = 0; c < 8; ++c) tot += o.y[i][(size_t) c] * o.y[i][(size_t) c];
            double acc = 0; t10[k] = -1; for (size_t i = (size_t) (0.006 * SR); i < o.y.size() && t10[k] < 0; ++i) { for (int c = 0; c < 8; ++c) acc += o.y[i][(size_t) c] * o.y[i][(size_t) c]; if (acc > 0.1 * tot) t10[k] = (double) i / SR * 1000.0; }
        }
        std::printf("auto timing: a tenth of the tail's energy is in by %.0f ms in a small room and %.0f ms in a cathedral\n", t10[0], t10[1]);
        CHECK (t10[1] > t10[0] + 5.0, "a big room's tail builds up later");
    }
    // 15. the reverb through a door has width: the left and right channels are not the same signal
    {
        Scene sc; sc.only (0); sc.room (0, 10, 10, 10, 8, 4, sk::room::MatStone, sk::room::MatFlagstone, sk::room::MatStone); sc.door (0, 20, 14.f, 1.5f, 100.f);
        sc.set (pDoppler, 0); sc.set (pCeiling, 0); sc.set (pEarly, -36); sc.src (0, 13, 14, 1.5f); sc.lis (24, 14); sc.set (pOutdoor, 0); sc.set (pFace, -90);   // looking at the door (west)
        Dsp d; d.prepare (SR); const auto o = run (d, sc, (long long) (SR * 4.0), 1, noiseIn (0.3, 0.6), sk::OutMode::stereo);
        double ll = 0, rr = 0, lr = 0; for (size_t i = (size_t) (1.5 * SR); i < (size_t) (3.5 * SR); ++i) { ll += o.y[i][0] * o.y[i][0]; rr += o.y[i][1] * o.y[i][1]; lr += o.y[i][0] * o.y[i][1]; }
        const double corr = lr / std::sqrt (ll * rr + 1e-30);
        std::printf("the tail heard through a door: left/right correlation %.2f (level %.1f dB)\n", corr, 10 * std::log10 (ll / (2.0 * SR) + 1e-20));
        CHECK (corr < 0.9 && corr > -0.5, "the tail through a door is not one mono signal");
    }
    // 16. outdoor air: a courtyard tail that is there outdoors, and a window height that changes what leaks out
    {
        double e[2];
        for (int k = 0; k < 2; ++k)
        {
            Scene sc; sc.noRooms(); sc.only (0); sc.set (pDoppler, 0); sc.set (pCeiling, 0); sc.set (pOutdoor, (float) (k == 0 ? 0 : 1)); sc.set (pOutdoorLevel, 0); sc.src (0, 0, -3, 1.5f); sc.lis (0, 0);
            Dsp d; d.prepare (SR); const auto o = run (d, sc, (long long) (SR * 3.0), 1, noiseIn (0.3, 0.4)); e[k] = powDb (o, 1.0, 2.0);
        }
        std::printf("outdoor air: tail level 1 to 2 s after a burst, off %.1f dB, courtyard %.1f dB\n", e[0], e[1]);
        CHECK (e[1] > e[0] + 20.0, "the courtyard air is there");
        double h[2];
        for (int k = 0; k < 2; ++k)
        {
            Scene sc; sc.only (0); sc.room (0, 10, 10, 10, 8, 4, sk::room::MatStone, sk::room::MatFlagstone, sk::room::MatStone); sc.door (0, 20, 14.f, 1.5f, 100.f, k == 0 ? 2.1f : 0.4f);
            sc.set (pDoppler, 0); sc.set (pCeiling, 0); sc.set (pEarly, -36); sc.src (0, 13, 14, 1.5f); sc.lis (23, 14); sc.set (pOutdoor, 0);
            Dsp d; d.prepare (SR); const auto o = run (d, sc, (long long) (SR * 4.0), 1, noiseIn (0.3, 0.6)); h[k] = powDb (o, 1.5, 3.5);
        }
        std::printf("the room's tail through a 1.5 m opening 2.1 m high %.1f dB, 0.4 m high %.1f dB\n", h[0], h[1]);
        CHECK (h[1] < h[0] - 1.5, "a low opening lets less of the reverb out");
    }
    // 17. smoothing: a door that is suddenly opened is faster with a short Smoothing time than with a long one
    {
        double step[2]; const float sm[2] = { 10.f, 250.f };
        for (int k = 0; k < 2; ++k)
        {
            Scene sc; sc.only (0); sc.room (0, 10, 10, 8, 6, 3, sk::room::MatPlaster, sk::room::MatCarpet, sk::room::MatPlaster); sc.room (1, 18, 10, 8, 6, 3, sk::room::MatPlaster, sk::room::MatCarpet, sk::room::MatPlaster);
            sc.door (0, 18, 13.5f, 1.0f, 0.f); sc.src (0, 23, 13.5f, 1.7f); sc.lis (16, 13.5f); sc.set (pSmooth, sm[k]); sc.set (pCeiling, 0); sc.set (pDoppler, 0); sc.set (pReverb, -36); sc.set (pEarly, -36);
            Dsp d; d.prepare (SR); const auto o = run (d, sc, (long long) (SR * 2.0), 1, sineIn (500, 0.1), sk::OutMode::stereo, [] (long long i, Scene& s) { s.set (pPortal (0, qfOpen), i > (long long) SR ? 100.f : 0.f); });
            // the time the level takes to rise 6 dB after the step (1.6.0: the wall and the closed door leak more, so the whole step is smaller)
            const double base = powDb (o, 0.8, 0.95); step[k] = -1;
            for (int w = 0; w < 100 && step[k] < 0; ++w) if (powDb (o, 1.0 + w * 0.01, 1.01 + w * 0.01) > base + 6.0) step[k] = w * 10.0;
        }
        std::printf("smoothing: a door opened at once takes %.0f ms to rise 6 dB with Smoothing 10 ms and %.0f ms with 250 ms\n", step[0], step[1]);
        CHECK (step[0] >= 0 && step[1] > step[0] + 30.0, "the smoothing time is felt");
    }
    // 18. the scenes (1.6.0: 25 more): rooms do not overlap, every door stands on a wall or between two rooms, and each scene is heard (a level well
    //     above silence) from where you start, in the first seconds
    {
        int bad = 0; double lo = 0; int loAt = -1;
        for (size_t k = 0; k < presets().size(); ++k)
        {
            Scene sc; sc.apply (presets()[k].values);
            geo::World w; w.read (sc.p.data());
            for (int a = 0; a < kRooms; ++a) for (int b = a + 1; b < kRooms; ++b)
                if (w.room[a].on && w.room[b].on && w.room[a].x < w.room[b].x1() - 0.01 && w.room[b].x < w.room[a].x1() - 0.01 && w.room[a].y < w.room[b].y1() - 0.01 && w.room[b].y < w.room[a].y1() - 0.01)
                { std::printf ("  scene %zu (%s): rooms %d and %d overlap\n", k, presets()[k].name, a + 1, b + 1); ++bad; }
            for (int q = 0; q < kPortals; ++q)
            {
                if (! w.portal[q].on) continue;
                const auto& P = w.portal[q];
                if (P.a == P.b || (P.a < 0 && P.b < 0)) { std::printf ("  scene %zu (%s): door %d is not on a wall\n", k, presets()[k].name, q + 1); ++bad; }
            }
            if (k < 10) continue;   // the older scenes are heard in their own checks
            Dsp d; d.prepare (SR); const auto o = run (d, sc, (long long) (SR * 2.0), 2, noiseIn (0.1, 2.0, 9));
            const double db = powDb (o, 0.5, 2.0);
            std::printf ("  scene %2zu %-26s %.1f dB\n", k, presets()[k].name, db);
            if (loAt < 0 || db < lo) { lo = db; loAt = (int) k; }
            if (db < -100.0) { std::printf ("  scene %zu (%s) is silent\n", k, presets()[k].name); ++bad; }
        }
        CHECK (bad == 0, "%d scene problems", bad);
    }
    // 19. Mix (1.18.0): 0 is the track itself, in time and at its level, in every layout; 100 does not touch it; in between it does not comb, with
    //     Doppler on or off; crossing 100 (which takes the travel time out) makes no click
    {
        for (int m = 0; m < 4; ++m)
        {
            const auto mode = (sk::OutMode) m; const int n = mode == sk::OutMode::surround71 ? 8 : (mode == sk::OutMode::surround51 ? 6 : 2);
            Scene sc; sc.set (pMix, 0.f); sc.set (pCeiling, 0.f);
            Dsp d; d.prepare (SR); const Gen g = [] (long long i, int c) { return 0.1 * std::sin (2 * M_PI * (200.0 + 130.0 * c) * (double) i / SR); };
            const auto o = run (d, sc, (long long) SR, n, g, mode);
            double worst = 0.0; const int lat = d.getLatencySamples() + 1;
            for (long long i = 24000; i < 47000; ++i) for (int c = 0; c < n; ++c) worst = std::max (worst, std::abs (o.y[(size_t) i][(size_t) c] - g (i - lat, c)));
            std::printf ("  Mix 0, mode %d: worst difference from the track %.2e (one sample after the latency)\n", m, worst);
            CHECK (worst < 1e-6, "Mix 0 is not the track (mode %d)", m);
        }
        // no rooms, one source 6.6 m ahead: at Mix 50 every tone keeps its level (a comb would take some of them away)
        for (int dop = 0; dop < 2; ++dop)
        {
            double lo = 1e9, hi = -1e9;
            for (double f = 200.0; f < 3000.0; f *= 1.13)
            {
                Scene sc; sc.noRooms(); sc.only (0); sc.src (0, 0, -6.6f, 1.7f); sc.lis (0, 0); sc.set (pRefDist, 10); sc.set (pAir, 0); sc.set (pMix, 50); sc.set (pDoppler, (float) dop); sc.set (pCeiling, 0);
                Dsp d; d.prepare (SR); const auto o = run (d, sc, (long long) (SR * 0.6), 1, sineIn (f, 0.2)); const double db = rmsDb (o, 0, 0.3, 0.6); lo = std::min (lo, db); hi = std::max (hi, db);
            }
            std::printf ("  Mix 50, Doppler %s: tones from 200 to 3000 Hz within %.2f dB\n", dop ? "on" : "off", hi - lo);
            CHECK (hi - lo < 0.5, "Mix 50 combs: %.2f dB", hi - lo);
        }
        Scene sc; sc.set (pReverb, -36); sc.set (pEarly, -36); sc.src (0, 16, 8, 1.7f); sc.only (0);
        double jump[2] = {};
        for (int k = 0; k < 2; ++k)
        {
            Dsp d; d.prepare (SR); const auto o = run (d, sc, (long long) (SR * 2.0), 1, sineIn (300.0, 0.2), sk::OutMode::stereo, [&] (long long i, Scene& s) { s.set (pMix, k == 1 && ((i / 9600) % 2) ? 98.f : 100.f); });
            for (size_t i = 9600; i < o.y.size(); ++i) jump[k] = std::max (jump[k], std::abs (o.y[i][0] - 2.0 * o.y[i - 1][0] + o.y[i - 2][0]));
        }
        std::printf ("  crossing Mix 100 five times a second: sharpest bend %.5f, steady %.5f\n", jump[1], jump[0]);
        CHECK (jump[1] < 4.0 * jump[0], "crossing Mix 100 clicks");
        // and the travel time is there again at 100
        Scene s2; s2.noRooms(); s2.only (0); s2.src (0, 0, -34.3f, 1.7f); s2.lis (0, 0); s2.set (pRefDist, 10); s2.set (pAir, 0);
        Dsp d; d.prepare (SR); const auto o = run (d, s2, (long long) (SR * 1.5), 1, impulseIn (48000), sk::OutMode::stereo, [] (long long i, Scene& s) { s.set (pMix, i < 24000 ? 50.f : 100.f); });
        size_t at = 0; for (size_t i = 0; i < o.y.size(); ++i) if (std::abs (o.y[i][0]) > std::abs (o.y[at][0])) at = i;
        std::printf ("  back at Mix 100: 34.3 m is heard after %.2f ms\n", ((double) at - 48000.0 - d.getLatencySamples()) / SR * 1000.0);
        CHECK (std::abs ((double) at - 48000.0 - d.getLatencySamples() - 4800.0) < 4.0, "the travel time did not come back");
    }

    // 20. aimed sources (1.18.0)
    {
        // outdoors: on the axis nothing changes, behind it is 12 dB down and dull, and the same to either side
        auto level = [&] (double f, float focus, float aim, bool track)
        {
            Scene sc; sc.noRooms(); sc.only (0); sc.src (0, 0, -5, 1.7f); sc.lis (0, 0); sc.set (pAir, 0); sc.set (pDoppler, 0); sc.set (pAim (0, afFocus), focus); sc.set (pAim (0, afAim), aim); sc.set (pAim (0, afTrack), track ? 1.f : 0.f);
            Dsp d; d.prepare (SR); return rmsDb (run (d, sc, (long long) (SR * 0.6), 1, sineIn (f, 0.2)), 0, 0.3, 0.6);
        };
        const double ref = level (200, 0, 0, false), refHi = level (6000, 0, 0, false);
        const double on = level (200, 100, 180, false) - ref, tr = level (200, 100, 0, true) - ref, back = level (200, 100, 0, false) - ref, backHi = level (6000, 100, 0, false) - refHi;
        const double e = level (1000, 100, 90, false), w = level (1000, 100, -90, false), none = level (1000, 0, 45, false) - level (1000, 0, 180, true);
        std::printf ("  Focus 100: on the axis %.2f dB, at you %.2f, behind %.1f (200 Hz) and %.1f (6 kHz), east / west %.2f / %.2f\n", on, tr, back, backHi, e, w);
        CHECK (std::abs (on) < 0.05 && std::abs (tr) < 0.05, "the axis is not at the source's level");
        CHECK (back < -11.0 && back > -14.0 && backHi < back - 15.0, "behind: %.1f and %.1f dB", back, backHi);
        CHECK (std::abs (e - w) < 0.01 && std::abs (none) < 1e-6, "sides differ, or Aim is heard at Focus 0");
        // in the hall: turned away, the direct sound falls and the reverb stays, so the room is louder against it
        auto hall = [&] (float aim)
        {
            Scene sc; sc.only (0); sc.src (0, 16, 11, 1.7f); sc.lis (16, 15); sc.set (pAim (0, afFocus), 100); sc.set (pAim (0, afAim), aim); sc.set (pAim (0, afTrack), 0);
            Dsp d; d.prepare (SR); const auto o = run (d, sc, (long long) (SR * 1.6), 1, noiseIn (0.2, 0.6, 4)); return std::pair<double, double> { powDb (o, 0.3, 0.6), powDb (o, 0.75, 1.3) };
        };
        const auto to = hall (180), away = hall (0);
        std::printf ("  hall, at you / away: sound %.1f / %.1f dB, tail %.1f / %.1f dB\n", to.first, away.first, to.second, away.second);
        CHECK (to.first - away.first > 3.0 && std::abs (to.second - away.second) < 0.5, "turning away does not make it roomier");
        // the first echo leaves the right way: a source in front of a wall, pointing at it, keeps that wall's echo and loses the direct sound
        auto wallEcho = [&] (float aim)
        {
            Scene sc; sc.noRooms(); sc.room (0, 0, 0, 20, 20, 10, sk::room::MatStone, sk::room::MatStone, sk::room::MatStone); sc.only (0); sc.src (0, 10, 3, 5); sc.lis (10, 9); sc.set (pLisZ, 5); sc.set (pReverb, -36); sc.set (pScatter, 0); sc.set (pEarlyOrder, 1); sc.set (pAir, 0); sc.set (pRefDist, 1);
            sc.set (pAim (0, afFocus), 100); sc.set (pAim (0, afAim), aim); sc.set (pAim (0, afTrack), 0);
            Dsp d; d.prepare (SR); const auto o = run (d, sc, (long long) (SR * 1.2), 1, impulseIn (48000)); const long long base = 48000 + d.getLatencySamples();
            auto peak = [&] (double m) { const long long c = base + (long long) (m / 343.0 * SR); double p = 0; for (long long i = c - 12; i < c + 40; ++i) p = std::max (p, std::abs (o.y[(size_t) i][0])); return 20 * std::log10 (p + 1e-12); };
            return std::pair<double, double> { peak (6.0), peak (12.0) };   // the direct way 6 m; by the north wall 3 + 9 = 12 m
        };
        const auto n = wallEcho (0), so = wallEcho (180);
        std::printf ("  a wall behind the source: aimed at the wall direct %.1f, echo %.1f dB; aimed at you direct %.1f, echo %.1f dB\n", n.first, n.second, so.first, so.second);
        CHECK (n.first < so.first - 10.0 && n.second > so.second + 10.0, "the wall echo does not follow the aim");
        // walking round and through an aimed source: no jump
        Scene sc; sc.noRooms(); sc.only (0); sc.src (0, 0, 0, 1.7f); sc.set (pAim (0, afFocus), 100); sc.set (pAim (0, afTrack), 0); sc.set (pAim (0, afAim), 90); sc.set (pDoppler, 0);
        Dsp d; d.prepare (SR); const auto o = run (d, sc, (long long) (SR * 4.0), 1, sineIn (400, 0.2), sk::OutMode::stereo, [] (long long i, Scene& s) { s.lis (-4.f + 2.f * (float) i / 48000.f, 0.02f); });
        double worst = 0; for (double t = 0.2; t < 3.9; t += 0.02) worst = std::max (worst, std::abs (powDb (o, t, t + 0.02) - powDb (o, t + 0.02, t + 0.04)));
        std::printf ("  walking through an aimed source at 2 m/s: biggest step between 20 ms windows %.1f dB\n", worst);
        CHECK (worst < 3.0, "a jump of %.1f dB", worst);
    }

    // 21. all of it at once, wildly, in every layout, the headphone switch included: finite, under the ceiling, repeatable
    {
        for (int nIn : { 1, 2, 6, 8 })
        {
            double sum[2] = {}, pk = 0; bool ok = true;
            for (int rep = 0; rep < 2; ++rep)
            {
                std::mt19937 r (77); std::uniform_real_distribution<float> u (0, 1); Dsp d; d.prepare (SR); Scene sc; double in[8], out[8]; std::mt19937 nr (5); std::uniform_real_distribution<double> un (-0.5, 0.5);
                for (long long i = 0; i < 48000 * 3; ++i)
                {
                    if (i % 2400 == 0) { sc.set (pMix, u (r) < 0.4f ? 100.f : 100.f * u (r)); sc.set (pDoppler, u (r) < 0.7f ? 1.f : 0.f); sc.lis (10 + 12 * u (r), 10 + 9 * u (r));
                                         for (int s = 0; s < kSources; ++s) { sc.set (pAim (s, afFocus), u (r) < 0.3f ? 0.f : 100.f * u (r)); sc.set (pAim (s, afAim), 360.f * u (r) - 180.f); sc.set (pAim (s, afTrack), u (r) < 0.5f ? 1.f : 0.f); } }
                    if (i % 12000 == 0) d.setOutput (nIn == 6 ? sk::OutMode::surround51 : nIn == 8 ? sk::OutMode::surround71 : (i / 12000) % 2 ? sk::OutMode::binaural : sk::OutMode::stereo, 0.3);
                    if (i % 256 == 0) d.setParams (sc.p.data());
                    for (int c = 0; c < 8; ++c) in[c] = c < nIn ? un (nr) : 0.0;
                    d.processMulti (in, nIn, out);
                    for (double v : out) { ok = ok && std::isfinite (v); pk = std::max (pk, std::abs (v)); sum[rep] += v * v; }
                }
            }
            std::printf ("  wild, %d in: peak %.2f dBFS\n", nIn, 20 * std::log10 (pk));
            CHECK (ok && pk <= std::pow (10.0, -1.0 / 20.0) + 1e-6 && sum[0] == sum[1], "wild changes, %d channels", nIn);
        }
    }

    std::printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}
