// Offline test: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch4/Harbinger/Source plugins/batch4/Harbinger/tests/t_harbinger.cpp
#include <cstdio>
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
    printf ("\n%s (%d failures)\n", fails ? "FAILED" : "ALL OK", fails);
    return fails ? 1 : 0;
}
