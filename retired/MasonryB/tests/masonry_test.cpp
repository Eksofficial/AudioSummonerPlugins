// Offline test for MasonryDsp.h (no JUCE).
// g++ -std=c++17 -O2 -I plugins/standalones/Masonry/Source plugins/standalones/Masonry/tests/masonry_test.cpp -o /tmp/masonry_test && /tmp/masonry_test
#include "MasonryDsp.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <random>
#include <vector>

using namespace masonry;
using Buf = std::vector<std::vector<float>>;

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("  FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static const char* kOutName[8] = { "L", "R", "C", "LFE", "Ls", "Rs", "Lsr", "Rsr" };

using Gen = std::function<void (int64_t, float&, float&)>;  // sample index -> L, R

// Render n samples; params may be changed per block by `perBlock` (block start sample)
static Buf render (Engine& e, int n, const Gen& gen, int block = 512,
                   const std::function<void (int64_t)>& perBlock = nullptr,
                   std::mt19937* blockRng = nullptr)
{
    Buf out (8, std::vector<float> ((size_t) n, 0.f));
    std::vector<float> l ((size_t) block * 4), r ((size_t) block * 4);
    int64_t pos = 0;
    while (pos < n)
    {
        int b = block;
        if (blockRng) b = 1 + (int) ((*blockRng)() % (unsigned) block);
        b = (int) std::min<int64_t> (b, n - pos);
        if (perBlock) perBlock (pos);
        for (int i = 0; i < b; ++i) gen (pos + i, l[(size_t) i], r[(size_t) i]);
        float* o[8];
        for (int c = 0; c < 8; ++c) o[c] = out[(size_t) c].data() + pos;
        e.process (l.data(), r.data(), o, b);
        pos += b;
    }
    return out;
}

static Gen impulse() { return [] (int64_t i, float& l, float& r) { l = r = (i == 0) ? 1.f : 0.f; }; }
static Gen sine (double f, double sr, float amp = 0.5f)
{
    return [=] (int64_t i, float& l, float& r) { l = r = amp * (float) std::sin (2.0 * M_PI * f * (double) i / sr); };
}
static Gen noise (unsigned seed, int64_t untilSample = -1)
{
    auto rng = std::make_shared<std::mt19937> (seed);
    return [=] (int64_t i, float& l, float& r) {
        std::uniform_real_distribution<float> d (-0.5f, 0.5f);
        l = d (*rng); r = d (*rng);
        if (untilSample >= 0 && i >= untilSample) l = r = 0.f;
    };
}
static Gen silence() { return [] (int64_t, float& l, float& r) { l = r = 0.f; }; }

static bool allFinite (const Buf& b, int* subnormals = nullptr)
{
    bool ok = true; int sub = 0;
    for (auto& ch : b) for (float v : ch) { if (! std::isfinite (v)) ok = false; if (std::fpclassify (v) == FP_SUBNORMAL) ++sub; }
    if (subnormals) *subnormals = sub;
    return ok;
}
static float peakAbs (const Buf& b, int from = 0)
{
    float p = 0; for (auto& ch : b) for (size_t i = (size_t) from; i < ch.size(); ++i) p = std::max (p, std::fabs (ch[i])); return p;
}
// click factor: max |2nd difference| / (peak * w^2) over all channels after `from`. Pure sine = 1.
static double clickFactor (const Buf& b, double f, double sr, int from)
{
    const double w = 2.0 * M_PI * f / sr;
    double worst = 0;
    for (int c = 0; c < 8; ++c)
    {
        const auto& y = b[(size_t) c];
        double pk = 0, d2 = 0;
        for (size_t i = (size_t) from; i < y.size(); ++i) pk = std::max (pk, (double) std::fabs (y[i]));
        if (pk < 1e-4) continue;
        for (size_t i = (size_t) from + 2; i < y.size(); ++i)
            d2 = std::max (d2, std::fabs ((double) y[i] - 2.0 * y[i - 1] + y[i - 2]));
        worst = std::max (worst, d2 / (pk * w * w));
    }
    return worst;
}
// max |first difference| over all channels after `from`
static double maxStep (const Buf& b, int from)
{
    double m = 0;
    for (auto& y : b) for (size_t i = (size_t) from + 1; i < y.size(); ++i) m = std::max (m, (double) std::fabs (y[i] - y[i - 1]));
    return m;
}

static Params testRoom()
{
    Params p;
    p.roomW = 10; p.roomD = 7; p.roomH = 3.2f;
    p.srcX = 3; p.srcY = 2; p.srcZ = 1.6f;
    p.lisX = 6.5f; p.lisY = 4.5f; p.lisZ = 1.6f;
    for (int& m : p.material) m = MatStone;
    p.seed = 0; p.diffuse = 0; p.fadeOutMs = 3000; p.preDelayMs = 0; p.maxOrder = 1;
    p.physical = 0;   // these tests check the classic table's numbers
    return p;
}

static std::unique_ptr<Engine> makeEngine (const Params& p, double sr)
{
    auto e = std::make_unique<Engine>();
    e->setParams (p);
    e->prepare (sr, 512);
    e->setTransport (120.0, false);
    return e;
}

//==============================================================================
// Open air walls send back a faint, late echo (a far wall, trees, buildings); closed rooms are unchanged.
static void testOpenAirEcho()
{
    std::printf("[open air] a courtyard: faint echo from the far walls\n");
    const double sr = 48000;
    Params p = testRoom();
    p.maxOrder = 2;
    for (int w = 0; w < 4; ++w) p.material[w] = MatOpenAir;
    p.material[4] = MatFlagstone; p.material[5] = MatOpenAir;
    auto e = makeEngine (p, sr);
    Buf o = render (*e, (int) (sr * 0.6), impulse());
    double early = 0, late = 0; bool bad = false;
    for (int c = 0; c < 8; ++c)
        for (int i = 0; i < (int) o[(size_t) c].size(); ++i)
        {
            const double v = o[(size_t) c][(size_t) i];
            if (! std::isfinite (v)) bad = true;
            if (i < (int) (0.08 * sr)) early += v * v; else late += v * v;
        }
    std::printf("  energy before 80 ms %.3g, after %.3g\n", early, late);
    CHECK (! bad, "open air: non-finite");
    CHECK (late > 1e-5, "open air walls send no echo back");
    // a closed room is as before
    Params q = testRoom();
    auto e2 = makeEngine (q, sr);
    Buf o2 = render (*e2, (int) (sr * 0.1), impulse());
    double en = 0; for (auto& ch : o2) for (float v : ch) en += (double) v * v;
    CHECK (en > 0.0, "closed room is silent");
}

//==============================================================================
static void testGeometry()
{
    std::printf ("[geometry] first-order taps, room 10x7x3.2, src (3,2,1.6), lis (6.5,4.5,1.6)\n");
    const double sr = 48000;
    Params p = testRoom();
    auto e = makeEngine (p, sr);
    render (*e, 2048, silence());
    View v; e->fillView (v);
    CHECK (v.numTaps == 6, "expected 6 first-order taps, got %d", v.numTaps);
    const double s[3] = { 3, 2, 1.6 }, L[3] = { 6.5, 4.5, 1.6 }, dims[3] = { 10, 7, 3.2 };
    const double direct = std::sqrt (3.5 * 3.5 + 2.5 * 2.5);
    const char* names[6] = { "West", "East", "North", "South", "Floor", "Ceiling" };
    for (int w = 0; w < 6; ++w)
    {
        double img[3] = { s[0], s[1], s[2] };
        const int a = w / 2;
        img[a] = (w % 2 == 0) ? -s[a] : 2 * dims[a] - s[a];
        const double vx = img[0] - L[0], vy = img[1] - L[1], vz = img[2] - L[2];
        const double path = std::sqrt (vx * vx + vy * vy + vz * vz), h = std::hypot (vx, vy) / path;
        const double dMs = (path - direct) / 343.0 * 1000.0;
        const double lvl = 20 * std::log10 (direct / path * Engine::materialReflectance (MatStone) * (0.85 + 0.15 * h));
        const double az = std::atan2 (vx, -vy) * 180 / M_PI;
        const Tap* t = nullptr;
        for (int i = 0; i < v.numTaps; ++i) if (v.taps[i].surface == w) t = &v.taps[i];
        CHECK (t != nullptr, "no tap for %s", names[w]);
        if (! t) continue;
        std::printf ("  %-7s path %.4f m  delay %.4f ms (engine %.4f)  level %.3f dB (engine %.3f)  az %.1f (engine %.1f)\n",
                     names[w], path, dMs, t->delayMs, lvl, t->levelDb, az, t->angleDeg);
        CHECK (std::fabs (t->delayMs - dMs) < 0.005, "%s delay", names[w]);
        CHECK (std::fabs (t->levelDb - lvl) < 0.02, "%s level", names[w]);
        CHECK (std::fabs (t->angleDeg - az) < 0.05, "%s angle", names[w]);
    }
    // West-wall hand check: image (-3,2,1.6): path sqrt(9.5^2+2.5^2)=9.8234, excess 5.5222 m = 16.0997 ms
    std::printf ("  hand: West path 9.8234 m, excess 16.0997 ms, 1/r ratio %.4f (%.2f dB)\n", direct / 9.82344, 20 * std::log10 (direct / 9.82344));

    // rendered impulse: only the West wall reflects -> peak at 16.0997 ms, mostly on Ls then L
    for (int& m : p.material) m = MatOpenAir;
    p.material[West] = MatMetal;
    auto e2 = makeEngine (p, sr);
    Buf b = render (*e2, 4096, impulse());
    int best = 0; double bestE = 0; double chE[8] = {};
    for (int i = 0; i < 4096; ++i)
    {
        double en = 0;
        for (int c = 0; c < 8; ++c) { en += (double) b[c][i] * b[c][i]; chE[c] += (double) b[c][i] * b[c][i]; }
        if (en > bestE) { bestE = en; best = i; }
    }
    const double expS = 16.09968 * sr / 1000.0;
    std::printf ("  impulse West only: peak at sample %d, expected %.2f; energy Ls %.3g L %.3g others %.3g\n",
                 best, expS, chE[OutLs], chE[OutL], chE[OutR] + chE[OutC] + chE[OutRs] + chE[OutLsr] + chE[OutRsr]);
    CHECK (std::fabs (best - expS) <= 1.0, "impulse peak position");
    CHECK (chE[OutLs] > chE[OutL] && chE[OutL] > 0 && chE[OutR] + chE[OutC] + chE[OutRs] + chE[OutLsr] + chE[OutRsr] == 0.0, "West tap pan (az -75: Ls>L, nothing else)");
}

static void testSlap()
{
    std::printf ("[slapback] delay = 2d/c, sync 120 BPM 1/8 = 250 ms\n");
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        Params p; p.mode = 1; p.slapDistM = 34.3f; p.slapRepeats = 0; p.slapWidth = 0; p.slapLevelDb = 0;
        auto e = makeEngine (p, sr);
        Buf b = render (*e, (int) (0.4 * sr), impulse());
        int best = 0; float bv = 0;
        for (size_t i = 0; i < b[OutC].size(); ++i) if (std::fabs (b[OutC][i]) > bv) { bv = std::fabs (b[OutC][i]); best = (int) i; }
        const double exp = 2 * 34.3 / 343.0 * sr;
        std::printf ("  sr %.0f: d 34.3 m -> peak sample %d, expected %.2f (%.3f ms)\n", sr, best, exp, best * 1000.0 / sr);
        CHECK (std::fabs (best - exp) <= 1.0, "slap delay at %.0f", sr);

        p.slapSync = 1; p.slapNote = 4;
        auto e2 = makeEngine (p, sr);
        e2->setTransport (120.0, true);
        b = render (*e2, (int) (0.5 * sr), impulse());
        best = 0; bv = 0;
        for (size_t i = 0; i < b[OutC].size(); ++i) if (std::fabs (b[OutC][i]) > bv) { bv = std::fabs (b[OutC][i]); best = (int) i; }
        std::printf ("  sr %.0f: synced 1/8 @120 -> peak %.3f ms (expect 250)\n", sr, best * 1000.0 / sr);
        CHECK (std::fabs (best - 0.25 * sr) <= 1.0, "slap sync");
        View v; e2->fillView (v);
        CHECK (std::fabs (v.slapMs - 250.f) < 0.01f, "view slapMs %.3f", v.slapMs);
    }
    // repeats + second wall: count distinct echoes
    Params p; p.mode = 1; p.slapDistM = 34.3f; p.slapRepeats = 3; p.slapWidth = 1; p.slap2On = 1; p.slap2DistM = 85.75f;
    auto e = makeEngine (p, 48000);
    render (*e, 1024, silence());
    View v; e->fillView (v);
    std::printf ("  repeats 3 + wall 2: %d echoes:", v.numTaps);
    for (int i = 0; i < v.numTaps; ++i) std::printf (" %.0fms/%.1fdB/%.0fdeg", v.taps[i].delayMs, v.taps[i].levelDb, v.taps[i].angleDeg);
    std::printf ("\n");
    CHECK (v.numTaps >= 8, "expected >= 8 echoes");
}

static void testPanning()
{
    std::printf ("[panning] source hard right of the listener\n");
    Params p = testRoom();
    p.lisX = 5; p.lisY = 3.5f; p.srcX = 8; p.srcY = 3.5f;
    auto e = makeEngine (p, 48000);
    Buf b = render (*e, 4800, impulse());
    double en[8] = {};
    for (int c = 0; c < 8; ++c) for (float x : b[c]) en[c] += (double) x * x;
    double right = en[OutR] + en[OutRs] + en[OutRsr], left = en[OutL] + en[OutLs] + en[OutLsr];
    int maxc = 0; for (int c = 0; c < 8; ++c) if (en[c] > en[maxc]) maxc = c;
    std::printf ("  energy dB:"); for (int c = 0; c < 8; ++c) std::printf (" %s %.1f", kOutName[c], 10 * std::log10 (en[c] + 1e-20)); std::printf ("\n");
    std::printf ("  right/left = %.1f dB, loudest = %s\n", 10 * std::log10 (right / left), kOutName[maxc]);
    CHECK (10 * std::log10 (right / left) > 6.0, "right side should dominate");
    CHECK (maxc == OutRs, "Rs should be loudest");
    CHECK (en[OutLFE] == 0.0, "LFE silent by default");
}

static Params busyRoom (int mat = MatStone)
{
    Params p;
    for (int& m : p.material) m = mat;
    p.diffuse = 0.7f; p.seed = 3; p.maxOrder = 3; p.fadeOutMs = 800;
    return p;
}

static void testMaterialsAndRates()
{
    std::printf ("[materials x modes x rates] noise 1 s + silence 1 s: NaN / subnormals\n");
    int bad = 0, totalSub = 0;
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (int mode = 0; mode < 2; ++mode)
            for (int m = 0; m < Engine::numMaterials(); ++m)
            {
                Params p = busyRoom (m); p.mode = mode; p.slapRepeats = 6; p.slap2On = 1; p.lfeSend = 0.5f; p.stereoSources = m & 1;
                auto e = makeEngine (p, sr);
                Buf b = render (*e, (int) (2 * sr), noise (11, (int64_t) sr));
                int sub = 0;
                const bool ok = allFinite (b, &sub);
                totalSub += sub;
                if (! ok || sub) { ++bad; std::printf ("  bad: sr %.0f mode %d mat %s finite %d subnormals %d\n", sr, mode, Engine::materialName (m), ok, sub); }
                if (sr == 48000 && mode == 0) std::printf ("  %-13s peak %.1f dBFS\n", Engine::materialName (m), 20 * std::log10 (peakAbs (b) + 1e-12));
            }
    CHECK (bad == 0, "%d renders had NaN/subnormals (%d subnormal samples)", bad, totalSub);
}

static void testSeeds()
{
    std::printf ("[seed] repeatability\n");
    Params p = busyRoom(); p.seed = 5; p.moveMode = MoveOrbit; p.moveSpeed = 5;
    auto a = makeEngine (p, 48000), b = makeEngine (p, 48000);
    Buf x = render (*a, 48000, noise (1)), y = render (*b, 48000, noise (1));
    bool same = true; for (int c = 0; c < 8; ++c) same &= std::memcmp (x[c].data(), y[c].data(), x[c].size() * 4) == 0;
    p.seed = 6;
    auto d = makeEngine (p, 48000);
    Buf z = render (*d, 48000, noise (1));
    double diff = 0; for (int c = 0; c < 8; ++c) for (size_t i = 0; i < z[c].size(); ++i) diff = std::max (diff, (double) std::fabs (z[c][i] - x[c][i]));
    std::printf ("  same seed bit-identical: %s; seed 5 vs 6 max diff %.4f\n", same ? "yes" : "NO", diff);
    CHECK (same, "same seed not bit-identical");
    CHECK (diff > 1e-3, "different seeds identical");

    // reset repeatability + block-size independence
    a->reset();
    Buf x2 = render (*a, 48000, noise (1));
    bool rs = true; for (int c = 0; c < 8; ++c) rs &= std::memcmp (x[c].data(), x2[c].data(), x[c].size() * 4) == 0;
    std::mt19937 brng (99);
    a->reset();
    Buf x3 = render (*a, 48000, noise (1), 700, nullptr, &brng);
    bool bs = true; for (int c = 0; c < 8; ++c) bs &= std::memcmp (x[c].data(), x3[c].data(), x[c].size() * 4) == 0;
    std::printf ("  reset repeat bit-identical: %s; random block sizes 1..700 bit-identical: %s\n", rs ? "yes" : "NO", bs ? "yes" : "NO");
    CHECK (rs, "reset repeatability");
    CHECK (bs, "block-size independence");
}

static void testMotion()
{
    std::printf ("[motion] sine 220 Hz, click factor (1 = pure sine) and max step; static reference first\n");
    const double sr = 48000, f = 220;
    const int n = (int) (8 * sr), from = (int) sr;
    const char* names[5] = { "Still", "Line", "Orbit", "Figure-8", "Path" };
    for (int dop = 0; dop < 2; ++dop)
        for (int mm = 0; mm < 5; ++mm)
            for (float speed : { 3.f, 40.f })
            {
                if (mm == 0 && speed > 3.f) continue;
                Params p = busyRoom(); p.moveMode = mm; p.moveSpeed = speed; p.doppler = dop; p.orbitRadius = 3; p.stereoSources = 1;
                p.lineAx = 1; p.lineAy = 1; p.lineBx = 11; p.lineBy = 8;
                auto e = makeEngine (p, sr);
                Buf b = render (*e, n, sine (f, sr));
                const double cf = clickFactor (b, f, sr, from);
                std::printf ("  doppler %d %-8s %4.0f m/s: click factor %.2f  max step %.4f  peak %.3f  finite %d\n",
                             dop, names[mm], speed, cf, maxStep (b, from), peakAbs (b, from), (int) allFinite (b));
                CHECK (allFinite (b), "NaN in motion");
                CHECK (cf < (dop ? 4.0 : 2.0), "click factor too high (%s, %.0f m/s, doppler %d): %.2f", names[mm], speed, dop, cf);
            }

    // loop checks: after exactly one expected period the source is back at its start
    std::printf ("[motion] loop period: position after one lap vs start (4 m/s)\n");
    for (int mm = 1; mm < 5; ++mm)
    {
        Params p = busyRoom(); p.moveMode = mm; p.moveSpeed = 4; p.orbitRadius = 2;
        p.lineAx = 2; p.lineAy = 3; p.lineBx = 10; p.lineBy = 3;
        double per = 0;   // path length of one lap
        if (mm == 1) per = 2 * 8.0;
        if (mm == 2) per = 2 * M_PI * 2;
        if (mm == 3) { double s = 0, px = 0, py = 0; for (int i = 1; i <= 4096; ++i) { double t = 2 * M_PI * i / 4096, x = std::sin (t), y = std::sin (t) * std::cos (t); s += std::hypot (x - px, y - py); px = x; py = y; } per = s * 2; }
        if (mm == 4)
        {
            auto pt = [&] (double th, double* o) { const double W = 12, D = 9, H = 4, ax = 0.8 * 0.45 * W, ay = 0.8 * 0.45 * D;
                o[0] = 0.5 * W + ax * (0.75 * std::sin (th) + 0.25 * std::sin (2 * th)); o[1] = 0.5 * D - ay * (0.7 * std::cos (th) + 0.3 * std::sin (3 * th)); o[2] = 1.6 + 0.15 * H * 0.8 * std::sin (th); };
            double a[3], b[3]; pt (0, a);
            for (int i = 1; i <= 256; ++i) { pt (2 * M_PI * i / 256, b); per += std::sqrt ((b[0]-a[0])*(b[0]-a[0]) + (b[1]-a[1])*(b[1]-a[1]) + (b[2]-a[2])*(b[2]-a[2])); std::memcpy (a, b, sizeof a); }
        }
        const double T = per / 4.0;
        const int lap = (int) std::lround (T * 48000);
        auto e = makeEngine (p, 48000);
        View v0, vh, v1; e->fillView (v0);
        render (*e, lap / 2, silence(), lap / 2); e->fillView (vh);
        render (*e, lap - lap / 2, silence(), lap - lap / 2); e->fillView (v1);
        auto dist = [] (const View& a, const View& b) { return std::sqrt ((a.srcX-b.srcX)*(a.srcX-b.srcX) + (a.srcY-b.srcY)*(a.srcY-b.srcY) + (a.srcZ-b.srcZ)*(a.srcZ-b.srcZ)); };
        std::printf ("  %-8s lap %.3f s: start (%.2f,%.2f) half-lap away %.2f m, after lap off by %.4f m\n", names[mm], T, v0.srcX, v0.srcY, dist (v0, vh), dist (v0, v1));
        CHECK (dist (v0, v1) < 0.02f, "%s does not return after a lap", names[mm]);
        CHECK (mm == 3 || dist (v0, vh) > 0.5f, "%s did not move", names[mm]);
        // loop off: stops
        p.moveLoop = 0;
        auto e2 = makeEngine (p, 48000);
        render (*e2, 48000 * 12, silence());
        View a, b2; e2->fillView (a); render (*e2, 48000, silence()); e2->fillView (b2);
        CHECK (a.srcX == b2.srcX && a.srcY == b2.srcY, "%s loop off should stop", names[mm]);
    }
}

static void testAutomation()
{
    std::printf ("[automation] random jumps of every param each 512-sample block, 20 s, sine 220 Hz\n");
    const double sr = 48000, f = 220;
    for (int run = 0; run < 3; ++run)
    {
        std::mt19937 rng (1234 + run);
        auto U = [&] (float a, float b) { return std::uniform_real_distribution<float> (a, b) (rng); };
        auto I = [&] (int a, int b) { return std::uniform_int_distribution<int> (a, b) (rng); };
        Params p = busyRoom();
        auto e = makeEngine (p, sr);
        int blockNo = 0;
        Buf b = render (*e, (int) (20 * sr), sine (f, sr), 512, [&] (int64_t) {
            ++blockNo;
            if (run == 0 || (blockNo % 8) == 0)   // run 0: every block; others every 8th block (more realistic)
            {
                p.mode = run == 2 ? 0 : (I (0, 9) == 0 ? 1 - p.mode : p.mode);
                p.preDelayMs = U (0, 250); p.trimDb = U (-24, 12); p.lfeSend = U (0, 1); p.useCentre = I (0, 1);
                p.roomW = U (2, 60); p.roomD = U (2, 60); p.roomH = U (2, 30);
                p.srcX = U (0, p.roomW); p.srcY = U (0, p.roomD); p.srcZ = U (0, p.roomH);
                p.lisX = U (0, p.roomW); p.lisY = U (0, p.roomD); p.lisZ = U (0, p.roomH);
                p.sizeScale = U (0.25f, 4); p.distScale = U (0.25f, 4); p.fadeOutMs = U (10, 3000);
                p.reflectPct = U (0, 200); p.diffuse = U (0, 1); p.seed = I (0, 5);
                for (int& m : p.material) m = I (0, kNumMaterials - 1);
                p.maxOrder = I (1, 3); p.stereoSources = I (0, 1); p.moveMode = I (0, 4); p.moveSpeed = U (0.1f, 40);
                p.moveLoop = I (0, 1); p.orbitRadius = U (0.1f, 30); p.pathScale = U (0.1f, 1); p.doppler = I (0, 1);
                p.slapDistM = U (2, 170); p.slapSync = I (0, 1); p.slapNote = I (0, 11); p.slapLevelDb = U (-60, 6);
                p.slapRepeats = U (0, 6); p.slapToneHz = U (1000, 16000); p.slapWidth = U (0, 1);
                p.slap2On = I (0, 1); p.slap2DistM = U (2, 170); p.slap2LevelDb = U (-60, 6);
                e->setParams (p);
                e->setTransport (U (40, 240), true);
            }
        });
        int sub = 0;
        const bool ok = allFinite (b, &sub);
        const double cf = clickFactor (b, f, sr, (int) sr);
        // step factor: max |first difference| / (peak * w); 1 = pure sine at its peak level
        const double sf = maxStep (b, (int) sr) / (peakAbs (b, (int) sr) * 2 * M_PI * f / sr);
        std::printf ("  run %d: finite %d subnormals %d peak %.2f click factor %.2f step factor %.2f\n", run, (int) ok, sub, peakAbs (b), cf, sf);
        CHECK (sf < 2.0, "automation step factor %.2f", sf);
        CHECK (ok && sub == 0, "automation NaN/subnormal");
        CHECK (cf < 25.0, "automation click factor %.2f", cf);
    }
}

static void testModeSwitch()
{
    std::printf ("[mode switch] toggle Room/Slapback every 150 ms, sine 220 Hz\n");
    const double sr = 48000, f = 220;
    Params p = busyRoom(); p.slapRepeats = 3; p.slap2On = 1;
    auto e = makeEngine (p, sr);
    // static reference (no switching)
    Buf ref = render (*e, (int) (4 * sr), sine (f, sr));
    e->reset();
    int64_t last = 0;
    Buf b = render (*e, (int) (4 * sr), sine (f, sr), 480, [&] (int64_t pos) {
        if (pos - last >= (int64_t) (0.15 * sr)) { last = pos; p.mode = 1 - p.mode; e->setParams (p); }
    });
    const double cfr = clickFactor (ref, f, sr, (int) sr), cf = clickFactor (b, f, sr, (int) sr);
    std::printf ("  click factor static %.2f, switching %.2f, max step static %.4f switching %.4f\n", cfr, cf, maxStep (ref, (int) sr), maxStep (b, (int) sr));
    CHECK (cf < 3.0, "mode switch clicks (%.2f)", cf);
}

static void testSilence()
{
    std::printf ("[silence] zero in -> exact zero out\n");
    bool allZero = true;
    for (int mode = 0; mode < 2; ++mode)
    {
        Params p = busyRoom(); p.mode = mode; p.moveMode = MovePath; p.stereoSources = 1; p.lfeSend = 1; p.slap2On = 1;
        auto e = makeEngine (p, 48000);
        Buf b = render (*e, 96000, silence());
        allZero &= peakAbs (b) == 0.f;
        // after signal: 0.5 s noise then silence; last 0.5 s of 7 s must be exactly 0
        auto e2 = makeEngine (p, 48000);
        Buf c = render (*e2, 48000 * 7, noise (3, 24000));
        const float tail = peakAbs (c, 48000 * 6 + 24000);
        std::printf ("  mode %d: fresh silence peak %.3g; tail after signal peak %.3g\n", mode, peakAbs (b), tail);
        allZero &= tail == 0.f;
    }
    CHECK (allZero, "silence not exact zero");
}

// engine-only timing: pre-generated input, 512-sample blocks, best of 3 runs of 10 s
static double cpuPercent (const Params& p, double sr)
{
    const int B = 512, nb = (int) (10 * sr / B);
    std::vector<float> l ((size_t) B * 64), r ((size_t) B * 64);
    std::mt19937 g (5);
    for (size_t i = 0; i < l.size(); ++i) { l[i] = (float) (g() % 2001) / 2000.f - 0.5f; r[i] = (float) (g() % 2001) / 2000.f - 0.5f; }
    std::vector<std::vector<float>> o (8, std::vector<float> ((size_t) B));
    float* op[8]; for (int c = 0; c < 8; ++c) op[c] = o[(size_t) c].data();
    double best = 1e9;
    for (int rep = 0; rep < 3; ++rep)
    {
        auto e = makeEngine (p, sr);
        auto t0 = std::chrono::steady_clock::now();
        for (int b = 0; b < nb; ++b) e->process (l.data() + (size_t) (b % 64) * B, r.data() + (size_t) (b % 64) * B, op, B);
        best = std::min (best, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count());
    }
    return 100.0 * best / 10.0;
}

static void testCpu()
{
    std::printf ("[cpu] engine only, best of 3. Worst case: stereo sources (124 candidates -> 64 taps) + diffuse 1 (micro-reads) + orbit 10 m/s\n");
    for (double sr : { 48000.0, 96000.0 })
        for (int dop = 0; dop < 2; ++dop)
        {
            Params p = busyRoom(); p.diffuse = 1; p.stereoSources = 1; p.moveMode = MoveOrbit; p.moveSpeed = 10; p.doppler = dop; p.fadeOutMs = 3000;
            const double c = cpuPercent (p, sr);
            std::printf ("  %.0f Hz doppler %d: %.2f%% of one core\n", sr, dop, c);
            if (sr == 48000) CHECK (c < 5.0, "CPU over 5%% at 48k");
        }
    Params d; std::printf ("  defaults (mono, diffuse 0.3, still) 48k: %.2f%%\n", cpuPercent (d, 48000));
    Params p = busyRoom(); p.mode = 1; p.slapRepeats = 6; p.slap2On = 1;
    std::printf ("  slapback 14 echoes 48k: %.2f%%\n", cpuPercent (p, 48000));
}

int main()
{
    testGeometry();
    testOpenAirEcho();
    testSlap();
    testPanning();
    testMaterialsAndRates();
    testSeeds();
    testMotion();
    testAutomation();
    testModeSwitch();
    testSilence();
    testCpu();
    std::printf (failures ? "\n%d FAILURE(S)\n" : "\nALL PASS\n", failures);
    return failures ? 1 : 0;
}
