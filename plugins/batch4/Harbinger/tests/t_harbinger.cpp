// Offline test: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch4/Harbinger/Source plugins/batch4/Harbinger/tests/t_harbinger.cpp
#include <cstdio>
#include <cstring>
#include <chrono>
#include <memory>
#include "HarbingerDsp.h"

using namespace hrb;
static const double SR = 48000.0;

static std::vector<float> defaults()
{
    std::vector<float> p (kNumParams);
    for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
    return p;
}

static double rms (const std::vector<float>& x, int a, int b)
{
    a = std::max (0, a); b = std::min ((int) x.size(), b);
    if (b <= a) return 0.0;
    double s = 0; for (int i = a; i < b; ++i) s += (double) x[(size_t) i] * x[(size_t) i];
    return std::sqrt (s / (b - a));
}
static double corr (const std::vector<float>& a, const std::vector<float>& b)
{
    double d = 0, ea = 0, eb = 0;
    for (size_t i = 0; i < a.size(); ++i) { d += (double) a[i] * b[i]; ea += (double) a[i] * a[i]; eb += (double) b[i] * b[i]; }
    return ea > 1e-12 && eb > 1e-12 ? d / std::sqrt (ea * eb) : 0.0;
}

// fraction of a signal's energy below 'hz' (Welch-style: Hann blocks of 8192, plain FFT)
static double lowFraction (const std::vector<float>& x, double sr, double hz)
{
    const int N = 8192; double lo = 0, all = 0;
    std::vector<double> re (N), im (N);
    for (int s0 = 0; s0 + N <= (int) x.size(); s0 += N / 2)
    {
        for (int i = 0; i < N; ++i) { re[(size_t) i] = x[(size_t) (s0 + i)] * (0.5 - 0.5 * std::cos (6.283185307 * i / N)); im[(size_t) i] = 0; }
        for (int i = 1, j = 0; i < N; ++i) { int bit = N >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (re[(size_t) i], re[(size_t) j]), std::swap (im[(size_t) i], im[(size_t) j]); }
        for (int len = 2; len <= N; len <<= 1)
        {
            const double ang = -6.283185307 / len;
            for (int i = 0; i < N; i += len)
                for (int k = 0; k < len / 2; ++k)
                {
                    const double wr = std::cos (ang * k), wi = std::sin (ang * k);
                    const double ur = re[(size_t) (i + k)], ui = im[(size_t) (i + k)];
                    const double vr = re[(size_t) (i + k + len / 2)] * wr - im[(size_t) (i + k + len / 2)] * wi, vi = re[(size_t) (i + k + len / 2)] * wi + im[(size_t) (i + k + len / 2)] * wr;
                    re[(size_t) (i + k)] = ur + vr; im[(size_t) (i + k)] = ui + vi; re[(size_t) (i + k + len / 2)] = ur - vr; im[(size_t) (i + k + len / 2)] = ui - vi;
                }
        }
        for (int i = 0; i < N / 2; ++i) { const double p = re[(size_t) i] * re[(size_t) i] + im[(size_t) i] * im[(size_t) i]; all += p; if (i * sr / N <= hz) lo += p; }
    }
    return all > 0 ? lo / all : 1.0;
}
static const char* nm (int nOut, int c)
{
    static const char* n71[8] = { "L", "R", "C", "LFE", "Lsr", "Rsr", "Lss", "Rss" };
    static const char* n51[6] = { "L", "R", "C", "LFE", "Ls", "Rs" };
    static const char* n2[2] = { "L", "R" };
    return nOut == 8 ? n71[c] : (nOut == 6 ? n51[c] : n2[c]);
}
static std::vector<float> ownSound (double sr)
{
    const int n = (int) (0.6 * sr); std::vector<float> a ((size_t) n); sk::Rng r; r.seed (3);
    for (int i = 0; i < n; ++i) { const double t = i / sr; a[(size_t) i] = (float) (0.6 * std::exp (-t * 7.0) * (r.bip() * 0.5 + std::sin (6.28318 * 140.0 * t))); }
    return a;
}

int main()
{
    gLegacyShapes = true;   // the 1.0.0 hashes are for the original Character builds; the new shapes are checked in t_shapes and t_golden
    int fails = 0;
    auto fail = [&] (const char* what, const char* ctx) { printf ("  FAIL %s  [%s]\n", what, ctx); ++fails; };
    const char* modeNames[] = { "stereo", "binaural", "5.1", "7.1" };

    // ---- 1. every Character x several lengths x layouts: NaN, peak, hit position, gap, LFE, fold-down, correlation
    const double lens[] = { 0.5, 3.0, 12.0, 30.0 };
    for (int mi = 0; mi < 3; ++mi)
    {
        const int fmt = mi == 0 ? 4 : (mi == 1 ? 3 : 1);  // 7.1, 5.1, stereo
        for (int chr = 0; chr < 6; ++chr)
            for (int li = 0; li < 4; ++li)
            {
                if (li == 3 && chr > 0) continue;   // 30 s only once per layout
                auto p = defaults();
                p[pCharacter] = (float) chr; p[pSeconds] = (float) lens[li]; p[pFormat] = (float) fmt;
                p[pGap] = li == 0 ? 0.1f : 0.35f; p[pTail] = 3.0f;
                RenderOut ro; char ctx[96];
                snprintf (ctx, sizeof ctx, "%s %s len %.1f", modeNames[fmt == 4 ? 3 : (fmt == 3 ? 2 : 0)], kCharacters[chr], lens[li]);
                auto t0 = std::chrono::steady_clock::now();
                renderFile (p, 1234, SR, 0, 120.0, {}, {}, nullptr, ro);
                const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
                const int nOut = (int) ro.ch.size();
                double pk = 0; bool bad = false;
                for (auto& c : ro.ch) for (float v : c) { if (! std::isfinite (v)) bad = true; pk = std::max (pk, (double) std::abs (v)); }
                const int N = (int) ro.ch[0].size();
                const int expect = (int) std::lround (lens[li] * SR) + (int) std::lround (3.0 * SR);
                if (bad) fail ("NaN/Inf", ctx);
                if (pk >= 1.0) fail ("peak >= 1", ctx);
                if (N != expect) fail ("length", ctx);
                if (ro.hit != (int) std::lround (lens[li] * SR)) fail ("hit position", ctx);

                // hit lands at Length: with a gap, the last 2 ms before are silent and the hit starts right on the sample
                double preMax = 0, postMax = 0; int first = -1;
                for (int i = ro.hit - (int) (0.002 * SR); i < ro.hit; ++i) for (int c = 0; c < nOut; ++c) if (c != 3) preMax = std::max (preMax, (double) std::abs (ro.ch[(size_t) c][(size_t) i]));
                for (int i = ro.hit; i < ro.hit + (int) (0.02 * SR); ++i) for (int c = 0; c < nOut; ++c) if (c != 3) postMax = std::max (postMax, (double) std::abs (ro.ch[(size_t) c][(size_t) i]));
                if (ro.gap > (int) (0.02 * SR))
                {
                    if (preMax > 1.0e-4) fail ("gap not silent before the hit", ctx);
                    for (int i = ro.hit - 8; i < ro.hit + 400 && first < 0; ++i)
                    { double m = 0; for (int c = 0; c < nOut; ++c) if (c != 3) m = std::max (m, (double) std::abs (ro.ch[(size_t) c][(size_t) i])); if (m > 1e-4) first = i; }
                    if (std::abs (first - ro.hit) > 1) fail ("hit onset not at Length (+-1 sample)", ctx);
                }
                else if (postMax < 1.5 * preMax) fail ("no step at the hit (no gap)", ctx);
                // gap: energy of the build before gap start vs inside the gap's silent part
                // LFE: low content only
                if (nOut > 2 && mi < 2)
                {
                    double eAll = 0; for (float v : ro.ch[3]) eAll += (double) v * v;
                    const double lf = lowFraction (ro.ch[3], SR, 150.0);
                    if (eAll > 1e-9 && lf < 0.99) { char m[64]; snprintf (m, sizeof m, "LFE below 150 Hz = %.1f%%", 100 * lf); fail (m, ctx); }
                    else if (eAll < 1e-9) fail ("LFE empty", ctx);
                }
                // fold-down to stereo, mono compatibility
                std::vector<float> fl ((size_t) N), fr ((size_t) N);
                for (int i = 0; i < N; ++i)
                {
                    auto g = [&] (int c) { return nOut > c ? ro.ch[(size_t) c][(size_t) i] : 0.0f; };
                    if (nOut == 2) { fl[(size_t) i] = g (0); fr[(size_t) i] = g (1); }
                    else if (nOut == 6) { fl[(size_t) i] = g (0) + 0.7071f * g (2) + 0.7071f * g (4); fr[(size_t) i] = g (1) + 0.7071f * g (2) + 0.7071f * g (5); }
                    else { fl[(size_t) i] = g (0) + 0.7071f * g (2) + 0.7071f * g (6) + 0.5f * g (4); fr[(size_t) i] = g (1) + 0.7071f * g (2) + 0.7071f * g (7) + 0.5f * g (5); }
                }
                std::vector<float> mono ((size_t) N);
                for (int i = 0; i < N; ++i) mono[(size_t) i] = (fl[(size_t) i] + fr[(size_t) i]) * 0.70710678f;
                const double sRms = std::sqrt (0.5 * (std::pow (rms (fl, 0, N), 2) + std::pow (rms (fr, 0, N), 2)));
                const double mRms = rms (mono, 0, N);
                const double dB = 20 * std::log10 (std::max (1e-9, mRms) / std::max (1e-9, sRms));
                if (std::abs (dB) > 3.0) { char m[64]; snprintf (m, sizeof m, "mono vs stereo %.1f dB", dB); fail (m, ctx); }

                // correlation of non-LFE channels
                double maxC = 0; int ca = 0, cb = 0;
                for (int a = 0; a < nOut; ++a) for (int b = a + 1; b < nOut; ++b)
                { if (a == 3 || b == 3) continue; const double c = corr (ro.ch[(size_t) a], ro.ch[(size_t) b]); if (std::abs (c) > maxC) { maxC = std::abs (c); ca = a; cb = b; } }
                if (nOut > 2 && maxC > 0.85) { char m[96]; snprintf (m, sizeof m, "corr %s-%s = %.2f", nm (nOut, ca), nm (nOut, cb), maxC); fail (m, ctx); }
                printf ("%-34s peak %.3f  fold %+.1f dB  maxcorr %.2f (%s-%s)  %.0f ms (%.1fx realtime)\n", ctx, pk, dB, maxC, nm (nOut, ca), nm (nOut, cb), ms, (N / SR * 1000.0) / ms);
            }
    }

    // ---- 2. per-channel energy per phase and correlation matrix (Cinematic default, 8 s, 7.1 and 5.1)
    for (int fmt : { 4, 3, 1 })
    {
        auto p = defaults(); p[pFormat] = (float) fmt;
        RenderOut ro; renderFile (p, 1234, SR, 0, 120.0, {}, {}, nullptr, ro);
        const int nOut = (int) ro.ch.size();
        const int b0 = 0, b1 = ro.build, h0 = ro.hit, h1 = ro.hit + (int) (0.4 * SR), t0 = h1, t1 = (int) ro.ch[0].size();
        printf ("\nPer-channel RMS (dBFS) by phase, Cinematic 8 s, %s\n %-6s", fmt == 4 ? "7.1" : (fmt == 3 ? "5.1" : "stereo"), "");
        for (int c = 0; c < nOut; ++c) printf ("%7s", nm (nOut, c));
        const char* ph[3] = { "Build", "Hit", "Tail" }; const int ra[3] = { b0, h0, t0 }, rb[3] = { b1, h1, t1 };
        for (int k = 0; k < 3; ++k)
        {
            printf ("\n %-6s", ph[k]);
            for (int c = 0; c < nOut; ++c) printf ("%7.1f", 20 * std::log10 (std::max (1e-6, rms (ro.ch[(size_t) c], ra[k], rb[k]))));
        }
        printf ("\nCorrelation matrix (whole render, non-LFE)\n %-6s", "");
        for (int c = 0; c < nOut; ++c) if (c != 3) printf ("%7s", nm (nOut, c));
        for (int a = 0; a < nOut; ++a)
        {
            if (a == 3) continue;
            printf ("\n %-6s", nm (nOut, a));
            for (int b = 0; b < nOut; ++b) if (b != 3) printf ("%7.2f", corr (ro.ch[(size_t) a], ro.ch[(size_t) b]));
        }
        printf ("\n");
    }

    // ---- 3. every preset in every layout, binaural too; with and without an own sound; layer solo levels
    {
        const auto& pr = presets();
        auto own = ownSound (SR);
        std::vector<float> meta { (float) SR, 1.0f, (float) own.size(), 0.6f, 0.6f };
        for (size_t k = 0; k < pr.size(); ++k)
            for (int fmt : { 1, 2, 3, 4 })
            {
                auto p = sk::presetValues (pr[k], kParams, kNumParams);
                p[pFormat] = (float) fmt;
                RenderOut ro;
                const bool withOwn = (k & 1) != 0;
                renderFile (p, 99 + (unsigned) k, SR, 0, 100.0, withOwn ? own : std::vector<float>(), withOwn ? meta : std::vector<float>(), nullptr, ro);
                double pk = 0, r = 0; bool bad = false; size_t cnt = 0;
                for (auto& c : ro.ch) for (float v : c) { if (! std::isfinite (v)) bad = true; pk = std::max (pk, (double) std::abs (v)); r += (double) v * v; ++cnt; }
                r = std::sqrt (r / std::max<size_t> (1, cnt));
                const double lenEff = p[pLenMode] > 0.5f ? std::round (p[pBars]) * 4 * 60.0 / 100.0 : p[pSeconds];
                if (bad || pk >= 1.0 || ro.hit != (int) std::lround (std::max (0.5, std::min (30.0, lenEff)) * SR)) { printf ("  FAIL preset %s fmt %d pk %.3f hit %d\n", pr[k].name, fmt, pk, ro.hit); ++fails; }
                if (fmt == 4) printf ("preset %-18s 7.1 peak %.3f rms %.1f dB%s\n", pr[k].name, pk, 20 * std::log10 (std::max (1e-9, r)), withOwn ? "  (own sound)" : "");
            }
        // layer solo levels (Cinematic, 7.1): peak per layer
        { auto p = defaults(); p[pFormat] = 4; p[pOutput] = -12.0f; p[pCeiling] = 0.0f; RenderOut ro; renderFile (p, 1234, SR, 0, 120.0, own, meta, nullptr, ro);
          double pk = 0; for (auto& c : ro.ch) for (float v : c) pk = std::max (pk, (double) std::abs (v));
          printf ("\nfull mix (Cinematic 8 s, 7.1, own sound) un-limited peak ~ %.2f\n", pk / 0.2512); }
        printf ("\nLayer solo peak (Cinematic 8 s, 7.1):\n");
        auto p = defaults(); p[pFormat] = 4; p[pOutput] = -12.0f; p[pCeiling] = 0.0f;
        for (int l = 0; l < kLayers; ++l)
        {
            RenderOut ro; renderFile (p, 1234, SR, 0, 120.0, own, meta, nullptr, ro, 1u << l);
            double pk = 0, e = 0; size_t cnt = 0;
            for (int c = 0; c < (int) ro.ch.size(); ++c) if (c != 3) for (float v : ro.ch[(size_t) c]) { pk = std::max (pk, (double) std::abs (v)); e += (double) v * v; ++cnt; }
            printf ("  %-14s peak %.3f  rms %.1f dB\n", kLayerNames[l], pk / 0.2512, 20 * std::log10 (std::max (1e-9, std::sqrt (e / cnt)) / 0.2512));
        }
    }

    // ---- 4. seeds repeat, differ; other sample rates
    {
        auto p = defaults(); p[pFormat] = 4; p[pSeconds] = 3.0f;
        RenderOut a, b, c, d;
        renderFile (p, 77, SR, 0, 120.0, {}, {}, nullptr, a);
        renderFile (p, 77, SR, 0, 120.0, {}, {}, nullptr, b);
        renderFile (p, 78, SR, 0, 120.0, {}, {}, nullptr, c);
        bool same = a.ch == b.ch, diff = a.ch != c.ch;
        printf ("\nseed repeats: %s   different seed differs: %s\n", same ? "yes" : "NO", diff ? "yes" : "NO");
        if (! same || ! diff) ++fails;
        for (double sr : { 44100.0, 96000.0 })
        {
            renderFile (p, 77, sr, 0, 120.0, {}, {}, nullptr, d);
            bool bad = false; double pk = 0; for (auto& ch : d.ch) for (float v : ch) { if (! std::isfinite (v)) bad = true; pk = std::max (pk, (double) std::abs (v)); }
            printf ("sample rate %.0f: %s peak %.3f hit %d\n", sr, bad ? "NaN" : "ok", pk, d.hit);
            if (bad || pk >= 1.0) ++fails;
        }
    }

    // ---- 5. the live engine: trigger, slices, finish, CPU, stop is click-free
    {
        auto d = std::make_unique<Dsp>(); d->prepare (SR);
        for (int mode : { 0, 2, 3 })
        {
            d->setOutput ((sk::OutMode) (mode == 0 ? 0 : mode), 0.3);
            std::vector<float> p = defaults(); p[pSeconds] = 4.0f; p[pTail] = 2.0f;
            d->setParams (p.data());
            d->command (cmdPlay);
            double o[8]; double pk = 0; bool bad = false; int active = 0;
            const int total = (int) (7.0 * SR);
            auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < total; ++i)
            {
                d->process (0, 0, o);
                for (int c = 0; c < 8; ++c) { if (! std::isfinite (o[c])) bad = true; pk = std::max (pk, std::abs (o[c])); }
                if (std::abs (o[0]) > 1e-6) ++active;
            }
            const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            Dsp::View v; d->fillView (v);
            printf ("live %-6s peak %.3f  active %.1f s  CPU %.1f%% of one core   %s\n", mode == 0 ? "stereo" : (mode == 2 ? "5.1" : "7.1"), pk, active / SR, 100.0 * s / (total / SR), bad ? "NaN" : "ok");
            if (bad || pk >= 1.0 || active < (int) (3 * SR)) { puts ("  FAIL live"); ++fails; }
        }
        // stop mid-way: no step bigger than the signal's own
        d->setOutput (sk::OutMode::stereo, 0.3);
        std::vector<float> p = defaults(); p[pSeconds] = 6.0f; d->setParams (p.data()); d->command (cmdPlay);
        double o[8], last = 0, maxStep = 0;
        for (int i = 0; i < (int) (2 * SR); ++i) { d->process (0, 0, o); }
        d->command (cmdStop);
        for (int i = 0; i < (int) (0.1 * SR); ++i) { d->process (0, 0, o); maxStep = std::max (maxStep, std::abs (o[0] - last)); last = o[0]; }
        printf ("stop mid-build: max sample step %.4f (last %.5f)\n", maxStep, last);
        if (maxStep > 0.2 || std::abs (last) > 1e-3) { puts ("  FAIL stop click"); ++fails; }
        // follow host + bars
        p[pLenMode] = 1; p[pBars] = 2; p[pFollow] = 1; d->setParams (p.data());
        d->setTransport (120.0, 0.0, false); d->setTransport (120.0, 0.0, true);
        int act = 0; for (int i = 0; i < (int) (2 * SR); ++i) { d->process (0, 0, o); if (std::abs (o[0]) > 1e-6) ++act; }
        printf ("follow host starts the sound: %s\n", act > 1000 ? "yes" : "NO");
        if (act <= 1000) ++fails;
    }

    // ---- 6. regression: at default routes every render is bit-identical to the 1.0.0 engine (checksums taken from a copy of the 1.0.0 code)
    {
        static const unsigned long long expected[24] = {
            0x3bbae3f78e978e11ull,
            0x7a2119a670827ddfull,
            0x9d57fc36e43861aeull,
            0x7110de7ed0225945ull,
            0x8a5a023723f2a943ull,
            0x67af5ca3edff4fb3ull,
            0xe8cbb14ab6624eb4ull,
            0xc414b726c90670bbull,
            0xeefb85606de790f9ull,
            0xc3635c5a003f2279ull,
            0x21c44674424c7229ull,
            0x117747a6dd0ba635ull,
            0x7b4853dc9a953fa0ull,
            0x9245491b6cd5cb2dull,
            0x2456a23681edf04full,
            0x526932b837aefb45ull,
            0x76e544d9f1533a7dull,
            0x9ea8c207578cab7eull,
            0x89e8c7326b6fd2c1ull,
            0x000e5bca9ff72cfeull,
            0x5b86f8dc7094a7f5ull,
            0xedcb5b92ac58a6d9ull,
            0x9f2eac0cf232412eull,
            0x3073f69d282fc743ull,
        };
        auto fnv = [] (const RenderOut& ro)
        {
            unsigned long long h = 1469598103934665603ull;
            for (auto& c : ro.ch) for (float v : c) { unsigned char b[4]; std::memcpy (b, &v, 4); for (int i = 0; i < 4; ++i) { h ^= b[i]; h *= 1099511628211ull; } }
            return h;
        };
        auto own = ownSound (SR);
        std::vector<float> meta { (float) SR, 1.0f, (float) own.size(), 0.6f, 0.6f };
        int k = 0, bad = 0;
        for (int fmt = 1; fmt <= 4; ++fmt)
            for (int chr = 0; chr < 6; ++chr, ++k)
            {
                auto p = defaults();
                p[pCharacter] = (float) chr; p[pSeconds] = chr == 0 ? 3.0f : 2.0f; p[pTail] = 2.0f; p[pFormat] = (float) fmt;
                if (chr == 1) p[pSpread] = 30;
                if (chr == 2) { p[pBright] = 40; p[pWeight] = 90; }
                if (chr == 3) p[pGap] = 0.0f;
                RenderOut ro; renderFile (p, 1000u + (unsigned) chr, SR, 0, 120.0, chr & 1 ? own : std::vector<float>(), chr & 1 ? meta : std::vector<float>(), nullptr, ro);
                if (fnv (ro) != expected[k]) { printf ("  FAIL regression: fmt %d char %d differs from 1.0.0\n", fmt, chr); ++bad; }
            }
        printf ("\nregression vs 1.0.0 at default routes: %d of 24 renders differ\n", bad);
        fails += bad;
    }

    // ---- 7. editing a route moves the sound
    {
        auto setRoute = [] (std::vector<float>& p, int r, int motion, float sAz, float eAz, float sD, float eD, float w)
        {
            p[(size_t) routeParam (r, fMotion)] = (float) motion; p[(size_t) routeParam (r, fStartAz)] = sAz; p[(size_t) routeParam (r, fEndAz)] = eAz;
            p[(size_t) routeParam (r, fStartDist)] = sD; p[(size_t) routeParam (r, fEndDist)] = eD; p[(size_t) routeParam (r, fWidth)] = w;
        };
        // 7.1 file order: L R C LFE Lsr Rsr Lss Rss
        auto side = [&] (const RenderOut& ro, int a, int b, double& L, double& R, double& F, double& B)
        {
            auto ch = [&] (int c) { double e = 0; for (int i = a; i < b && i < (int) ro.ch[(size_t) c].size(); ++i) e += (double) ro.ch[(size_t) c][(size_t) i] * ro.ch[(size_t) c][(size_t) i]; return e; };
            L = ch (0) + ch (4) + ch (6); R = ch (1) + ch (5) + ch (7); F = ch (0) + ch (1) + ch (2); B = ch (4) + ch (5);
        };
        const int layerOf[kRoutes] = { LNoise, LShep, LPulse, LRev, LScrape, LCrack, LBody, LTail };
        printf ("\nRoute edits (Cinematic 4 s, 7.1, layer solo): energy by side\n");
        for (int r = 0; r < kRoutes; ++r)
        {
            double Lt[2], Rt[2], Ft[2], Bt[2];
            RenderOut ref;
            { auto p = defaults(); p[pFormat] = 4; p[pSeconds] = 4.0f; p[pTail] = 3.0f; renderFile (p, 5, SR, 0, 120.0, {}, {}, nullptr, ref, 1u << layerOf[r]); }
            const bool hitLayer = r >= rtCrack;
            for (int s = 0; s < 2; ++s)
            {
                auto p = defaults(); p[pFormat] = 4; p[pSeconds] = 4.0f; p[pTail] = 3.0f;
                setRoute (p, r, mStatic, s == 0 ? -90.0f : 90.0f, 0, 100, 100, 0);
                RenderOut ro; renderFile (p, 5, SR, 0, 120.0, {}, {}, nullptr, ro, 1u << layerOf[r]);
                const int a = hitLayer ? ro.hit : 0, b = hitLayer ? (int) ro.ch[0].size() : ro.build;
                side (ro, a, b, Lt[s], Rt[s], Ft[s], Bt[s]);
                bool bad = false; for (auto& c : ro.ch) for (float v : c) if (! std::isfinite (v)) bad = true;
                if (bad) { printf ("  FAIL NaN in route %s\n", kRouteNames[r]); ++fails; }
                if (ro.hit != ref.hit) { printf ("  FAIL hit moved by route %s\n", kRouteNames[r]); ++fails; }
            }
            const bool ok = Lt[0] > 2.0 * Rt[0] && Rt[1] > 2.0 * Lt[1];
            printf ("  %-14s left route: L %.4f R %.4f   right route: L %.4f R %.4f   %s\n", kRouteNames[r], Lt[0], Rt[0], Lt[1], Rt[1], ok ? "ok" : "FAIL");
            if (! ok) ++fails;
            RenderOut fr, rr; double l1, r1, f1, b1, l2, r2, f2, b2;
            { auto p = defaults(); p[pFormat] = 4; p[pSeconds] = 4.0f; p[pTail] = 3.0f; setRoute (p, r, mStatic, 0, 0, 100, 100, 0); renderFile (p, 5, SR, 0, 120.0, {}, {}, nullptr, fr, 1u << layerOf[r]); }
            { auto p = defaults(); p[pFormat] = 4; p[pSeconds] = 4.0f; p[pTail] = 3.0f; setRoute (p, r, mStatic, 180, 180, 100, 100, 0); renderFile (p, 5, SR, 0, 120.0, {}, {}, nullptr, rr, 1u << layerOf[r]); }
            const int a = hitLayer ? fr.hit : 0, b = hitLayer ? (int) fr.ch[0].size() : fr.build;
            side (fr, a, b, l1, r1, f1, b1); side (rr, a, b, l2, r2, f2, b2);
            const bool ok2 = (b2 / std::max (1e-12, f2)) > 2.0 * (b1 / std::max (1e-12, f1));
            printf ("  %-14s rear/front energy: front route %.3f, rear route %.3f   %s\n", kRouteNames[r], b1 / std::max (1e-12, f1), b2 / std::max (1e-12, f2), ok2 ? "ok" : "FAIL");
            if (! ok2) ++fails;
            RenderOut dd; double l3, r3, f3, b3;
            { auto p = defaults(); p[pFormat] = 4; p[pSeconds] = 4.0f; p[pTail] = 3.0f; setRoute (p, r, mStatic, -90, -90, 0, 0, 0); renderFile (p, 5, SR, 0, 120.0, {}, {}, nullptr, dd, 1u << layerOf[r]); }
            side (dd, a, b, l3, r3, f3, b3);
            const double ratio = l3 / std::max (1e-12, r3);
            const bool ok3 = ratio < Lt[0] / std::max (1e-12, Rt[0]) / 3.0 && ratio < 10.0 && ratio > 0.25;
            printf ("  %-14s distance 0 L/R energy %.2f (was %.1f at the ring)   %s\n", kRouteNames[r], ratio, Lt[0] / std::max (1e-12, Rt[0]), ok3 ? "ok" : "FAIL");
            if (! ok3) ++fails;
        }
        {
            RenderOut w1, w0;
            { auto p = defaults(); p[pFormat] = 4; renderFile (p, 5, SR, 0, 120.0, {}, {}, nullptr, w1, (1u << LBoom) | (1u << LSub)); }
            { auto p = defaults(); p[pFormat] = 4; p[pBoomWidth] = 0; p[pSubWidth] = 0; renderFile (p, 5, SR, 0, 120.0, {}, {}, nullptr, w0, (1u << LBoom) | (1u << LSub)); }
            auto en = [] (const RenderOut& r, int c) { double e = 0; for (float v : r.ch[(size_t) c]) e += (double) v * v; return e; };
            const bool ok = en (w0, 2) > 5.0 * en (w1, 2) && std::abs (en (w0, 3) / en (w1, 3) - 1.0) < 0.2;
            printf ("  sub/boom width 0: centre energy x%.0f, LFE energy x%.2f   %s\n", en (w0, 2) / std::max (1e-12, en (w1, 2)), en (w0, 3) / en (w1, 3), ok ? "ok" : "FAIL");
            if (! ok) ++fails;
        }
        {
            RenderOut a, b; double l1, r1, f1, b1, l2, r2, f2, b2;
            { auto p = defaults(); p[pFormat] = 4; renderFile (p, 5, SR, 0, 120.0, {}, {}, nullptr, a, 1u << LShep); }
            { auto p = defaults(); p[pFormat] = 4; p[routeParam (rtShep, fWidth)] = 20; renderFile (p, 5, SR, 0, 120.0, {}, {}, nullptr, b, 1u << LShep); }
            side (a, 0, a.build, l1, r1, f1, b1); side (b, 0, b.build, l2, r2, f2, b2);
            const bool ok = f2 / (l2 + r2) > f1 / (l1 + r1);
            printf ("  Shepard width 20 %% (Auto): front share %.2f -> %.2f   %s\n", f1 / (l1 + r1), f2 / (l2 + r2), ok ? "ok" : "FAIL");
            if (! ok) ++fails;
        }
    }

    // ---- 8. edited routes everywhere: every Character, three layouts. No NaN, hit unchanged, no cancelling, no two channels glued together
    {
        auto setRoute = [] (std::vector<float>& p, int r, int motion, float sAz, float eAz, float sD, float eD, float w)
        {
            p[(size_t) routeParam (r, fMotion)] = (float) motion; p[(size_t) routeParam (r, fStartAz)] = sAz; p[(size_t) routeParam (r, fEndAz)] = eAz;
            p[(size_t) routeParam (r, fStartDist)] = sD; p[(size_t) routeParam (r, fEndDist)] = eD; p[(size_t) routeParam (r, fWidth)] = w;
        };
        const char* setNames[4] = { "mixed motions", "all Static at the back", "all Static at the left, narrow", "orbit ccw, diverge, near" };
        for (int set = 0; set < 4; ++set)
            for (int fmt : { 4, 3, 1 })
                for (int chr = 0; chr < 6; ++chr)
                {
                    auto p = defaults();
                    p[pCharacter] = (float) chr; p[pSeconds] = 6.0f; p[pTail] = 3.0f; p[pFormat] = (float) fmt;
                    for (int r = 0; r < kRoutes; ++r)
                    {
                        if (set == 0) { static const int mo[kRoutes] = { mOrbitCcw, mConverge, mBackToFront, mStatic, mOrbitCw, mFrontToBack, mDiverge, mDiverge };
                                        setRoute (p, r, mo[r], (float) (-120 + 50 * r), (float) (150 - 40 * r), 100.0f, 60.0f, 80.0f); }
                        else if (set == 1) setRoute (p, r, mStatic, 180, 180, 100, 100, 100);
                        else if (set == 2) setRoute (p, r, mStatic, -90, -90, 100, 100, 10);
                        else setRoute (p, r, r & 1 ? mDiverge : mOrbitCcw, 20, -40, 30, 10, 100);
                    }
                    if (set == 3) { p[pSubWidth] = 30; p[pBoomWidth] = 60; }
                    RenderOut ro, base; char ctx[120];
                    snprintf (ctx, sizeof ctx, "%s | %s | %s", setNames[set], fmt == 4 ? "7.1" : (fmt == 3 ? "5.1" : "stereo"), kCharacters[chr]);
                    renderFile (p, 321, SR, 0, 120.0, {}, {}, nullptr, ro);
                    { auto q = p; for (int r = 0; r < kRoutes; ++r) q[(size_t) routeParam (r, fMotion)] = 0; renderFile (q, 321, SR, 0, 120.0, {}, {}, nullptr, base); }
                    const int nOut = (int) ro.ch.size();
                    double pk = 0; bool bad = false;
                    for (auto& c : ro.ch) for (float v : c) { if (! std::isfinite (v)) bad = true; pk = std::max (pk, (double) std::abs (v)); }
                    if (bad) fail ("NaN/Inf", ctx);
                    if (pk >= 1.0) fail ("peak >= 1", ctx);
                    if (ro.hit != base.hit || ro.ch[0].size() != base.ch[0].size()) fail ("hit/length moved", ctx);
                    auto onset = [&] (const RenderOut& r) { for (int i = r.hit - 8; i < r.hit + 400; ++i) { double m = 0; for (int c = 0; c < (int) r.ch.size(); ++c) if (c != 3) m = std::max (m, (double) std::abs (r.ch[(size_t) c][(size_t) i])); if (m > 1e-4) return i; } return -1; };
                    if (std::abs (onset (ro) - onset (base)) > 1) fail ("hit onset moved", ctx);
                    double pre = 0; for (int i = ro.hit - (int) (0.002 * SR); i < ro.hit; ++i) for (int c = 0; c < nOut; ++c) if (c != 3) pre = std::max (pre, (double) std::abs (ro.ch[(size_t) c][(size_t) i]));
                    if (ro.gap > (int) (0.02 * SR) && pre > 1.0e-4) fail ("gap not silent", ctx);
                    const int N = (int) ro.ch[0].size();
                    std::vector<float> fl ((size_t) N), fr ((size_t) N), mono ((size_t) N);
                    for (int i = 0; i < N; ++i)
                    {
                        auto g = [&] (int c) { return nOut > c ? ro.ch[(size_t) c][(size_t) i] : 0.0f; };
                        if (nOut == 2) { fl[(size_t) i] = g (0); fr[(size_t) i] = g (1); }
                        else if (nOut == 6) { fl[(size_t) i] = g (0) + 0.7071f * g (2) + 0.7071f * g (4); fr[(size_t) i] = g (1) + 0.7071f * g (2) + 0.7071f * g (5); }
                        else { fl[(size_t) i] = g (0) + 0.7071f * g (2) + 0.7071f * g (6) + 0.5f * g (4); fr[(size_t) i] = g (1) + 0.7071f * g (2) + 0.7071f * g (7) + 0.5f * g (5); }
                        mono[(size_t) i] = (fl[(size_t) i] + fr[(size_t) i]) * 0.70710678f;
                    }
                    const double sRms = std::sqrt (0.5 * (std::pow (rms (fl, 0, N), 2) + std::pow (rms (fr, 0, N), 2)));
                    const double dB = 20 * std::log10 (std::max (1e-9, rms (mono, 0, N)) / std::max (1e-9, sRms));
                    if (std::abs (dB) > 3.0) { char m[64]; snprintf (m, sizeof m, "mono vs stereo %.1f dB", dB); fail (m, ctx); }
                    double maxC = 0; int ca = 0, cb = 0;
                    for (int a = 0; a < nOut; ++a) for (int b = a + 1; b < nOut; ++b)
                    { if (a == 3 || b == 3) continue; const double c = corr (ro.ch[(size_t) a], ro.ch[(size_t) b]); if (std::abs (c) > maxC) { maxC = std::abs (c); ca = a; cb = b; } }
                    if (nOut > 2 && maxC > 0.85) { char m[96]; snprintf (m, sizeof m, "corr %s-%s = %.2f", nm (nOut, ca), nm (nOut, cb), maxC); fail (m, ctx); }
                    if (chr == 0) printf ("%-52s peak %.3f  fold %+.1f dB  maxcorr %.2f\n", ctx, pk, dB, maxC);
                }
    }

    // ---- 9. edited routes repeat with the seed, and a reused engine (live audition) renders the same as a fresh one (file)
    {
        auto p = defaults(); p[pFormat] = 4; p[pSeconds] = 3.0f; p[pTail] = 2.0f;
        for (int r = 0; r < kRoutes; ++r) { p[(size_t) routeParam (r, fMotion)] = (float) (2 + r % 4); p[(size_t) routeParam (r, fStartAz)] = (float) (-100 + 30 * r); p[(size_t) routeParam (r, fEndAz)] = (float) (90 - 20 * r); p[(size_t) routeParam (r, fEndDist)] = 50; }
        RenderOut a, b, c;
        renderFile (p, 11, SR, 0, 120.0, {}, {}, nullptr, a); renderFile (p, 11, SR, 0, 120.0, {}, {}, nullptr, b); renderFile (p, 12, SR, 0, 120.0, {}, {}, nullptr, c);
        const bool ok = a.ch == b.ch && a.ch != c.ch;
        printf ("\nedited routes: seed repeats %s, other seed differs %s\n", a.ch == b.ch ? "yes" : "NO", a.ch != c.ch ? "yes" : "NO");
        if (! ok) ++fails;
        auto render = [&] (Core& core, const std::vector<float>& q, std::vector<double>& out)
        {
            const Spec s = specFromParams (q.data(), 120.0, 11, 0.5);
            core.setMode (sk::OutMode::surround71);
            core.beginPrep (s); while (! core.stepPrep (1 << 16)) {}
            core.start (s, nullptr, 0, 1.0f);
            double o[8]; out.clear();
            while (core.running()) { core.process (o); for (int k = 0; k < 8; ++k) out.push_back (o[k]); }
        };
        std::vector<double> fresh, reused, junk;
        { auto core = std::make_unique<Core>(); core->prepare (SR); render (*core, p, fresh); }
        { auto core = std::make_unique<Core>(); core->prepare (SR); auto q = defaults(); q[pCharacter] = 3; q[pSeconds] = 2.0f; q[pSpread] = 40; render (*core, q, junk); render (*core, p, reused); }
        printf ("live (reused engine) == file (fresh engine): %s\n", fresh == reused ? "yes" : "NO");
        if (fresh != reused) ++fails;
    }

    printf ("\n%s (%d failures)\n", fails ? "FAILED" : "ALL OK", fails);
    return fails ? 1 : 0;
}
