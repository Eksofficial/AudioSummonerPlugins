// Scour 0.8.0, any order: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Scour/Source plugins/cantrips3/Scour/tests/t_order.cpp -o /tmp/t_order && /tmp/t_order
// Synthetic signals only: that every order a drag can make runs, stays in line, loses nothing and changes without a jump.
#include "ScourDsp.h"
#include <chrono>
#include <cstdio>
#include <random>
#include <set>

using namespace scr;
static int fails = 0, checks = 0;
static void check (bool ok, const char* what, double a = 0, double b = 0) { ++checks; if (! ok) { ++fails; std::printf ("FAIL %s (%g, %g)\n", what, a, b); } }

struct Rig
{
    Dsp d; float v[kNumParams];
    explicit Rig (double sr = 48000.0, int mask = 3) { for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; d.setLayoutMask (mask); d.prepare (sr); }
    void apply() { d.setParams (v); }
    void order (const Chain& c) { const int o = orderOf (c); v[pOrder] = (float) o; if (o == kOwnOrder) v[pChain] = (float) chainToIndex (c); }
    void off() { for (int m = 0; m < kModules; ++m) v[modOn (m)] = 0.0f; }
    void all() { for (int m = 0; m < kModules; ++m) v[modOn (m)] = 1.0f; v[pHmCrackle] = 40.0f; }
};

int main()
{
    std::mt19937 rng (5); std::normal_distribution<double> nd (0.0, 1.0);
    auto randomChain = [&] { Chain c = kChainBase; std::shuffle (c.begin(), c.end(), rng); return c; };
    // 1. an order is one number and back, and that number survives a float (how a parameter is kept)
    {
        int bad = 0;
        for (int i = 0; i < kChains; ++i) { const Chain c = chainFromIndex (i); if (chainToIndex (c) != i || (int) std::lround ((float) i) != i) ++bad; }
        check (bad == 0, "every order is a number and back", bad);
        // through the host's 0 to 1 and back, as JUCE does it
        for (int i = 0; i < kChains; ++i) { const float p = (float) i / (float) (kChains - 1); if ((int) std::lround (p * (float) (kChains - 1)) != i) ++bad; }
        check (bad == 0, "and through 0 to 1", bad);
        for (int o = 0; o < kOldOrders; ++o) { check (orderOf (chainOf (o, 0)) == o, "a ready-made order keeps its place", o); check (latencyOf (chainOf (o, 0), 48000.0) == 3226, "at 67 ms", latencyOf (chainOf (o, 0), 48000.0)); }
        check (orderOf (chainFromIndex (12345)) == kOwnOrder, "any other is your own");
        int mx = 0, mn = 1 << 30, atMin = 0; Rig r; r.apply();
        for (int i = 0; i < kChains; ++i) { const int L = latencyOf (chainFromIndex (i), 48000.0); mx = std::max (mx, L); if (L < mn) { mn = L; atMin = 0; } atMin += L == mn; }
        check (mx == r.d.maxLatencySamples() && mn == 3226, "the longest is the one the kit is told", mx, r.d.maxLatencySamples());
        std::printf ("latency at 48 kHz: %.0f ms (%d orders) to %.0f ms\n", mn / 48.0, atMin, mx / 48.0);
    }
    // 2. every module off: any order gives the sound back exactly, as late as it says; every module on: scoured + what was removed = the sound (three rates)
    for (int t = 0; t < 36; ++t)
    {
        const double sr = t % 6 == 5 ? 96000.0 : (t % 6 == 4 ? 44100.0 : 48000.0);
        const Chain c = t == 0 ? Chain { mNoise, mClick, mReverb, mHum, mEss, mWind, mPlosive, mBleed, mClip } : randomChain();
        std::vector<double> l, r; for (int i = 0; i < 24000; ++i) { l.push_back (0.1 * nd (rng) + 0.2 * std::sin (i * 0.05)); r.push_back (0.1 * nd (rng) + (i % 3000 == 7 ? 0.7 : 0.0)); }
        for (int mode = 0; mode < 2; ++mode)
        {
            Rig a (sr), b (sr); if (mode == 0) { a.off(); b.off(); } else { a.all(); b.all(); for (int m = 0; m < kModules; ++m) b.v[modKeep (m)] = 1.0f; }
            a.order (c); b.order (c); a.apply(); b.apply(); a.d.reset(); b.d.reset();
            const int L = a.d.getLatencySamples(); double e = 0.0, moved = 0.0;
            for (int i = 0; i < 24000 + L; ++i)
            {
                double in[8] = { i < 24000 ? l[(size_t) i] : 0.0, i < 24000 ? r[(size_t) i] : 0.0 }, o1[8], o2[8] = {};
                a.d.processMulti (in, 2, o1); if (mode == 1) b.d.processMulti (in, 2, o2);
                if (i >= L) { e = std::max ({ e, std::abs (o1[0] + o2[0] - l[(size_t) (i - L)]), std::abs (o1[1] + o2[1] - r[(size_t) (i - L)]) }); moved = std::max (moved, std::abs (o2[0])); }
            }
            // (De-plosive and Wind split their band with a filter that turns the phase, so with those two on the parts do not add up to the sound itself: left out)
            if (mode == 0) check (e < 1.0e-9, "all off passes exactly", e, t);
        }
        // the parts add up with every module but the two band filters on
        {
            Rig a (sr), b (sr); a.all(); b.all(); for (int m : { mPlosive, mWind }) { a.v[modOn (m)] = b.v[modOn (m)] = 0.0f; } for (int m = 0; m < kModules; ++m) b.v[modKeep (m)] = 1.0f;
            a.order (c); b.order (c); a.apply(); b.apply(); a.d.reset(); b.d.reset();
            const int L = a.d.getLatencySamples(); double e = 0.0, moved = 0.0;
            for (int i = 0; i < 24000 + L; ++i)
            {
                double in[8] = { i < 24000 ? l[(size_t) i] : 0.0, i < 24000 ? r[(size_t) i] : 0.0 }, o1[8], o2[8];
                a.d.processMulti (in, 2, o1); b.d.processMulti (in, 2, o2);
                if (i >= L) { e = std::max ({ e, std::abs (o1[0] + o2[0] - l[(size_t) (i - L)]), std::abs (o1[1] + o2[1] - r[(size_t) (i - L)]) }); moved = std::max (moved, std::abs (o2[0])); }
            }
            check (e < 1.0e-9 && moved > 0.01, "scoured + Delta = the sound, in any order", e, moved);
        }
    }
    // 3. the order is the one that runs: each module's Delta in a chain equals the module's Delta when the ones before it are run by hand
    {
        // De-click before Denoise in one engine = De-click in one engine, then Denoise in a second (each with the rest off)
        for (int t = 0; t < 6; ++t)
        {
            const int pairs[6][2] = { { mClick, mNoise }, { mNoise, mClick }, { mReverb, mClip }, { mEss, mHum }, { mWind, mClip }, { mNoise, mPlosive } };
            const int A = pairs[t][0], B = pairs[t][1];
            Chain c {}; c[0] = A; c[1] = t == 1 || t == 2 ? mBleed : B; int n = 1; Chain rest = kChainBase;
            c[(size_t) n++] = B; for (int m : rest) if (m != A && m != B) c[(size_t) n++] = m;
            Rig both, one, two;
            for (auto* q : { &both, &one, &two }) { q->off(); q->order (c); q->v[pHmCrackle] = 40.0f; q->v[pNzSource] = 2.0f; }   // (a dropped print: the same noise for both, however late the second starts)
            both.v[modOn (A)] = both.v[modOn (B)] = 1.0f; one.v[modOn (A)] = 1.0f; two.v[modOn (B)] = 1.0f;
            for (auto* q : { &both, &one, &two }) { q->apply(); q->d.reset(); q->d.event (evPrintBegin, 48000.0f, 1025.0f, 0.0f); for (int k = 0; k < 1025; k += 2) q->d.event (evPrintData, (float) k, -28.0f, -28.0f); q->d.event (evPrintEnd, 0.0f, 0.0f, 0.0f); }
            const int L = one.d.getLatencySamples(); std::vector<double> x; double e = 0.0, d = 0.0, peak = 0.0;
            const int n2 = 48000 * 2;
            // (the spectral frames of the second engine start at another sample: it is fed so that they fall on the same ones)
            const int hop = 512, pad = (hop - L % hop) % hop;
            std::vector<double> y1, y2;
            for (int i = 0; i < n2 + 2 * L + hop; ++i)
            {
                const double s = i < n2 ? 0.05 * nd (rng) + 0.2 * std::sin (i * 0.06) + (i % 5000 == 9 ? 0.6 : 0.0) : 0.0;
                double in[8] = { s, 0.5 * s }, o[8]; both.d.processMulti (in, 2, o); y1.push_back (o[0]); x.push_back (s);
                double o1[8]; one.d.processMulti (in, 2, o1); static std::vector<double> q0, q1; if (i == 0) { q0.assign ((size_t) pad, 0.0); q1.assign ((size_t) pad, 0.0); }
                q0.push_back (o1[0]); q1.push_back (o1[1]); double in2[8] = { q0[(size_t) i], q1[(size_t) i] }, o2[8]; two.d.processMulti (in2, 2, o2); y2.push_back (o2[0]);
            }
            // the second engine also starts its followers L + pad later, so the last second is compared: they have settled on the same noise
            for (int i = n2 - 40000; i < n2; ++i) { const double a = y1[(size_t) (i + L)], b = y2[(size_t) (i + 2 * L + pad)]; e += (a - b) * (a - b); d += (a - x[(size_t) i]) * (a - x[(size_t) i]); peak += a * a; }
            const double er = 10.0 * std::log10 (e / peak + 1e-30), dr = 10.0 * std::log10 (d / peak + 1e-30);
            std::printf ("%s then %s: against two Scours in a row %.0f dB (what the two did: %.0f dB)\n", kModuleNames[A], kModuleNames[B], er, dr);
            check (er < -25.0 && er < dr - 6.0, "one engine in your order = two in a row", er, dr);
        }
    }
    // 4. orders dragged one after another, also before the last has settled: no jump, no NaN, never stuck silent, other channels in line
    for (int mode = 0; mode < 2; ++mode)   // every module off (the change itself is all there is to hear), then on
    {
        Rig r (48000.0, 0x3F); if (mode == 0) r.off(); else r.all(); r.apply(); double prev[6] = {}, jump = 0.0, base = 0.0; bool fin = true; double tail = 0.0, lfeE = 0.0;
        const int seg = 9000; int L = 0;
        for (int i = 0; i < 43 * seg; ++i)
        {
            if (i % (i < 20 * seg ? seg : seg / 5) == 0 && i > 0 && i < 38 * seg) { r.order (i / seg % 4 == 3 ? chainOf (i / seg % 8, 0) : randomChain()); r.apply(); L = r.d.getLatencySamples(); }
            const double s = 0.3 * std::sin (i * 0.01); double in[8] = { s, 0.8 * s, s, s, s, 0.6 * s }, o[8];
            r.d.processMulti (in, 6, o);
            for (int c = 0; c < 6; ++c) { if (! std::isfinite (o[c])) fin = false; if (i > 0) { if (i < seg) base = std::max (base, std::abs (o[c] - prev[c])); else jump = std::max (jump, std::abs (o[c] - prev[c])); } prev[c] = o[c]; }
            if (i > 42 * seg) { tail = std::max (tail, std::abs (o[0])); lfeE = std::max (lfeE, std::abs (o[3] - 0.3 * std::sin ((i - L) * 0.01))); }
        }
        check (fin, "always finite"); if (mode == 0) check (jump < 0.005, "no jump at a change", jump, base); check (tail > (mode == 0 ? 0.29 : 0.005), "never stuck silent", tail); check (lfeE < 1.0e-9, "the LFE stays in line", lfeE);
    }
    // 5. the noise print, the learned noise and the hum go with their modules
    {
        Rig r; r.off(); r.v[pNzOn] = 1.0f; r.v[pNzSource] = 1.0f; r.v[pNzLearn] = 1.0f; r.apply(); double in[8] = {}, o[8];
        for (int i = 0; i < 48000; ++i) { in[0] = 0.05 * nd (rng); in[1] = 0.05 * nd (rng); r.d.processMulti (in, 2, o); }
        r.v[pNzLearn] = 0.0f; r.apply(); for (int i = 0; i < 4000; ++i) { in[0] = in[1] = 0.0; r.d.processMulti (in, 2, o); }
        const auto saved = r.d.saveExtra();
        r.order (Chain { mReverb, mClick, mEss, mHum, mNoise, mClip, mBleed, mPlosive, mWind }); r.apply();
        for (int i = 0; i < 20000; ++i) r.d.processMulti (in, 2, o);
        double e = 0.0, x = 0.0; for (int i = 0; i < 48000; ++i) { in[0] = 0.05 * nd (rng); in[1] = 0.05 * nd (rng); r.d.processMulti (in, 2, o); if (i > 20000) { e += o[0] * o[0]; x += in[0] * in[0]; } }
        check (r.d.saveExtra() == saved, "the print is still the learned one"); check (10.0 * std::log10 (e / x) < -12.0, "and still removes the noise", 10.0 * std::log10 (e / x));
    }
    // 6. what the longest order costs
    for (double sr : { 48000.0, 96000.0 })
        for (int w = 0; w < 2; ++w)
        {
            Rig r (sr); r.all(); if (w) r.order (Chain { mNoise, mClick, mReverb, mHum, mEss, mWind, mPlosive, mBleed, mClip }); r.apply(); r.d.reset();
            double in[8] = {}, o[8], sum = 0.0; const auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < (int) (sr * 2); ++i) { in[0] = 0.1 * std::sin (i * 0.03) + ((i * 7919) % 101 - 50) * 0.001; in[1] = -in[0]; r.d.processMulti (in, 2, o); sum += o[0]; }
            const double el = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            std::printf ("CPU stereo at %.0f kHz, every module on, %s: %.3f x real time%s\n", sr / 1000.0, w ? "the longest order" : "the usual order", el / 2.0, sum == 1.0 ? "." : "");
        }
    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
