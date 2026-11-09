// Offline test: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips2/Alembic/Source plugins/cantrips2/Alembic/tests/t_alembic.cpp -o <out>
#include <memory>
#include <cstdio>
#include <chrono>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include "AlembicDsp.h"
#include "AlembicRender.h"

using namespace alb;
static const double sr = 48000;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf ("  FAIL: "); printf (__VA_ARGS__); printf ("\n"); } } while (0)

static std::vector<float> defaults()
{
    std::vector<float> p ((size_t) kNumParams);
    for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
    return p;
}
static void applyPreset (std::vector<float>& p, int n)
{
    p = defaults();
    for (auto& v : presets()[(size_t) n].values) p[(size_t) v.first] = v.second;
}

static std::vector<float> source (int kind, double secs)
{
    const int n = (int) (secs * sr); std::vector<float> a ((size_t) n); sk::Rng r; r.seed (11);
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr; double v = 0;
        if (kind == 0) v = 0.4 * std::sin (6.2831853 * 220.0 * t);
        else if (kind == 1) v = r.bip() * 0.3;
        else if (kind == 2) { const double ph = std::fmod (t, 0.5); v = r.bip() * 0.6 * std::exp (-ph * 18.0) + 0.3 * std::sin (6.2831853 * 90.0 * ph) * std::exp (-ph * 10.0); }
        else v = 0.3 * std::sin (6.2831853 * (120 + 30 * std::sin (t * 3)) * t) * (0.5 + 0.5 * std::sin (t * 7));
        a[(size_t) i] = (float) v;
    }
    return a;
}

struct Out { std::vector<float> L, R; bool bad = false; double peak = 0; };

static Out run (const std::vector<float>& p, double secs, const std::vector<float>* in = nullptr, sk::OutMode m = sk::OutMode::stereo,
                const std::vector<float>* rec = nullptr, bool strike = false)
{
    auto d = std::make_unique<Dsp>();
    d->prepare (sr);
    if (rec)
    {
        auto& a = d->memAudio(); auto& mm = d->memMeta();
        const int n = std::min ((int) rec->size(), d->memSlotCap());
        float pk = 0; for (int i = 0; i < n; ++i) { a[(size_t) i] = (*rec)[(size_t) i]; pk = std::max (pk, std::abs (a[(size_t) i])); }
        mm[0] = (float) n; mm[1] = pk; mm[2] = 1.0f;
        d->memorySwapped();
    }
    d->setOutput (m, 0.0);
    d->setParams (p.data());
    Out o; const int n = (int) (secs * sr);
    o.L.resize ((size_t) n); o.R.resize ((size_t) n);
    double out[8];
    if (strike) d->command (cmdGo);
    for (int i = 0; i < n; ++i)
    {
        const double x = in ? (*in)[(size_t) (i % in->size())] : 0.0;
        d->process (x, x, out);
        for (int c = 0; c < 8; ++c) { if (! std::isfinite (out[c])) o.bad = true; o.peak = std::max (o.peak, std::abs (out[c])); }
        o.L[(size_t) i] = (float) out[0]; o.R[(size_t) i] = (float) out[1];
    }
    return o;
}

static double rms (const Out& o, int a = 0, int b = -1)
{
    if (b < 0) b = (int) o.L.size();
    double s = 0; for (int i = a; i < b; ++i) s += 0.5 * ((double) o.L[(size_t) i] * o.L[(size_t) i] + (double) o.R[(size_t) i] * o.R[(size_t) i]);
    return std::sqrt (s / std::max (1, b - a));
}
static double db (double x) { return 20.0 * std::log10 (std::max (x, 1.0e-9)); }

// energy in three bands (very simple one-pole splits)
static void bands (const Out& o, double& lo, double& mid, double& hi)
{
    double a = 0, b = 0; double sl = 0, sm = 0, sh = 0;
    const double c1 = std::exp (-6.2831853 * 400.0 / sr), c2 = std::exp (-6.2831853 * 3000.0 / sr);
    for (size_t i = 0; i < o.L.size(); ++i)
    {
        const double x = 0.5 * (o.L[i] + o.R[i]);
        a = c1 * a + (1 - c1) * x; b = c2 * b + (1 - c2) * x;
        const double l = a, m = b - a, h = x - b;
        sl += l * l; sm += m * m; sh += h * h;
    }
    const double n = (double) o.L.size();
    lo = db (std::sqrt (sl / n)); mid = db (std::sqrt (sm / n)); hi = db (std::sqrt (sh / n));
}

// events: 2 ms rms blocks above thr, separated by a quiet gap
static int countEvents (const Out& o, double thr, std::vector<double>* peaks = nullptr)
{
    const int blk = (int) (0.002 * sr);
    int n = 0; bool in = false; int quiet = 0; double pk = 0;
    for (size_t i = 0; i + blk < o.L.size(); i += blk)
    {
        double e = 0; for (int k = 0; k < blk; ++k) { const double x = 0.5 * (o.L[i + k] + o.R[i + k]); e += x * x; }
        e = std::sqrt (e / blk);
        if (e > thr) { if (! in) { in = true; ++n; pk = 0; } quiet = 0; pk = std::max (pk, e); }
        else if (in && ++quiet > 3) { in = false; if (peaks) peaks->push_back (pk); }
    }
    return n;
}

int main()
{
    const char* srcNames[] = { "Drip", "Brook", "Pour", "Splash", "Boil", "Crackle", "Campfire", "Torch", "Blaze", "Embers", "Quench" };

    // ---- 1. every source, default settings, levels
    printf ("== sources (default settings, 20 s, stereo)\n");
    printf ("%-9s %8s %8s %7s %7s %7s %7s\n", "source", "rms dB", "peak", "lo dB", "mid dB", "hi dB", "crest");
    double srcRms[kNumSources];
    for (int s = 0; s < kNumSources; ++s)
    {
        auto p = defaults(); p[pSource] = (float) s; if (getenv ("RAW")) { p[pCeiling] = 0; p[pOutput] = -24; }
        auto o = run (p, 20.0);
        if (getenv ("RAW")) { for (auto& v : o.L) v *= 15.85f; for (auto& v : o.R) v *= 15.85f; o.peak *= 15.85; }
        double lo, mid, hi; bands (o, lo, mid, hi);
        srcRms[s] = rms (o, (int) (2 * sr));
        printf ("%-9s %8.1f %8.3f %7.1f %7.1f %7.1f %7.1f\n", srcNames[s], db (srcRms[s]), o.peak, lo, mid, hi, db (o.peak) - db (srcRms[s]));
        CHECK (! o.bad, "NaN in %s", srcNames[s]);
        CHECK (o.peak < 1.0, "peak %s", srcNames[s]);
        CHECK (db (srcRms[s]) > -45.0, "%s too quiet", srcNames[s]);
    }
    {
        double mn = 1e9, mx = -1e9;
        for (int s = 0; s < kNumSources; ++s) { mn = std::min (mn, db (srcRms[s])); mx = std::max (mx, db (srcRms[s])); }
        printf ("  level spread across sources: %.1f dB\n", mx - mn);
        CHECK (mx - mn < 4.5, "levels not matched (%.1f dB)", mx - mn);
    }

    if (getenv ("QUICK")) { printf (fails ? "FAILS\n" : "ok\n"); return 0; }

    // ---- 2. element sweep for every source
    printf ("== element sweep\n");
    for (int s = 0; s < kNumSources; ++s)
    {
        double mn = 1e9, mx = -1e9; bool bad = false; double pk = 0;
        for (int e = -100; e <= 100; e += 25)
        {
            auto p = defaults(); p[pSource] = (float) s; p[pElement] = (float) e;
            auto o = run (p, 6.0);
            bad |= o.bad; pk = std::max (pk, o.peak);
            const double r = db (rms (o, (int) (1 * sr)));
            mn = std::min (mn, r); mx = std::max (mx, r);
        }
        printf ("  %-9s rms range %.1f .. %.1f dB  peak %.3f\n", srcNames[s], mn, mx, pk);
        CHECK (! bad, "NaN in element sweep %s", srcNames[s]);
        CHECK (pk < 1.0, "element peak %s", srcNames[s]);
        CHECK (mx - mn < 8.5, "element sweep level jumps %s (%.1f)", srcNames[s], mx - mn);
    }

    // ---- 3. bubbles glide upward
    printf ("== bubble pitch glide\n");
    {
        int up = 0, tot = 0; double ratioSum = 0;
        for (int seed = 1; seed <= 24; ++seed)
        {
            auto p = defaults(); p[pSource] = srcDrip; p[pTrigger] = trigInput; p[pWetness] = 0; p[pDistance] = 0; p[pSeed] = (float) seed;
            p[pWidth] = 0; p[pDry] = 0; p[pSize] = (float) (seed % 3 * 40 - 40);
            std::vector<float> in ((size_t) sr, 0.0f); for (int k = 0; k < 150; ++k) in[(size_t) (2000 + k)] = 0.8f * (float) std::exp (-k / 40.0);
            auto o = run (p, 1.0, &in);
            // find the onset
            int on = -1; for (size_t i = 0; i < o.L.size(); ++i) if (std::abs (o.L[i]) + std::abs (o.R[i]) > 0.003f) { on = (int) i; break; }
            if (on < 0) continue;
            auto zc = [&] (double t0, double t1)
            {
                int a = on + (int) (t0 * sr), b = on + (int) (t1 * sr); int c = 0; double first = -1, last = -1;
                for (int i = a + 1; i < b; ++i) { const float x0 = o.L[(size_t) i - 1] + o.R[(size_t) i - 1], x1 = o.L[(size_t) i] + o.R[(size_t) i]; if (x0 < 0 && x1 >= 0) { const double t = i - 1 + (-x0) / (double) (x1 - x0); if (first < 0) first = t; last = t; ++c; } }
                return c >= 3 ? (c - 1) / ((last - first) / sr) : 0.0;
            };
            const double f1 = zc (0.004, 0.010), f2 = zc (0.014, 0.030);
            if (f1 > 0 && f2 > 0) { ++tot; if (f2 > f1) ++up; ratioSum += f2 / f1; }
        }
        printf ("  %d of %d drips rise in pitch, mean f(late)/f(early) = %.3f\n", up, tot, tot ? ratioSum / tot : 0.0);
        CHECK (tot >= 12 && up >= tot * 0.8, "bubbles do not glide up");
    }

    // ---- 4. crackle is sparse and heavy-tailed
    printf ("== crackle statistics\n");
    {
        auto p = defaults(); p[pSource] = srcCrackle; p[pDistance] = 0;
        auto o = run (p, 30.0);
        std::vector<double> pk; const int n = countEvents (o, 0.004, &pk);
        std::sort (pk.begin(), pk.end());
        const double med = pk[pk.size() / 2];
        int loud = 0; for (double v : pk) if (v > med * 2.5) ++loud;
        const int blk = (int) (0.005 * sr); int act = 0, nb = 0;
        for (size_t i = 0; i + blk < o.L.size(); i += blk) { double e = 0; for (int k = 0; k < blk; ++k) e += o.L[i + k] * o.L[i + k]; if (std::sqrt (e / blk) > 0.01) ++act; ++nb; }
        printf ("  %.1f events/s, median peak %.4f, %.0f%% of events above 2.5x median, active 5 ms blocks %.1f%%\n", n / 30.0, med, 100.0 * loud / pk.size(), 100.0 * act / nb);
        CHECK (n / 30.0 < 60.0 && n / 30.0 > 3.0, "event rate %.1f", n / 30.0);
        CHECK (100.0 * act / nb < 25.0, "not sparse");
        CHECK (loud > 0 && loud < (int) pk.size() * 0.3, "pop levels not heavy tailed");
        auto p2 = p; p2[pIntensity] = 15; p2[pDensity] = -40;
        auto o2 = run (p2, 30.0);
        printf ("  sparse setting: %.1f events/s\n", countEvents (o2, 0.004) / 30.0);
    }

    // ---- 5. loops are seamless
    printf ("== loops (Continuous export)\n");
    for (int s = 0; s < kNumSources; ++s)
    {
        auto p = defaults(); p[pSource] = (float) s; p[pLoopLength] = 6; p[pTrigger] = trigContinuous;
        std::vector<float> L, R; std::atomic<bool> cancel { false };
        renderVariation (p, sr, {}, {}, 0, cancel, L, R);
        const size_t n = L.size();
        std::vector<double> d; d.reserve (n);
        for (size_t i = 1; i < n; ++i) d.push_back (std::abs ((double) L[i] - L[i - 1]));
        std::vector<double> sd = d; std::sort (sd.begin(), sd.end());
        const double p999 = sd[(size_t) (sd.size() * 0.999)], wrap = std::abs ((double) L[0] - L[n - 1]);
        // level match of the ends
        double e0 = 0, e1 = 0; const int w = (int) (0.2 * sr);
        for (int i = 0; i < w; ++i) { e0 += L[(size_t) i] * L[(size_t) i]; e1 += L[n - 1 - (size_t) i] * L[n - 1 - (size_t) i]; }
        printf ("  %-9s wrap step %.5f vs 99.9%% step %.5f (x%.2f)  end/start energy %.1f dB\n", srcNames[s], wrap, p999, wrap / std::max (1e-9, p999), db (std::sqrt (e1 / std::max (1e-12, e0))));
        CHECK (wrap <= p999 * 2.0 + 1e-4, "loop wrap discontinuity %s", srcNames[s]);
    }

    // ---- 6. seeds repeat
    printf ("== seeds\n");
    {
        bool ok = true;
        for (int s = 0; s < kNumSources; ++s)
        {
            auto p = defaults(); p[pSource] = (float) s; p[pElement] = (s % 2) ? 30.0f : -30.0f;
            auto a = run (p, 4.0), b = run (p, 4.0);
            p[pSeed] = 2; auto c = run (p, 4.0);
            const bool same = a.L == b.L && a.R == b.R, diff = a.L != c.L;
            if (! same || ! diff) { ok = false; printf ("  %s same=%d differs=%d\n", srcNames[s], same, diff); }
        }
        CHECK (ok, "seed repeatability");
        printf ("  same seed repeats exactly, other seeds differ: %s\n", ok ? "yes" : "NO");
    }

    // ---- 7. every preset, every input, both trigger modes
    printf ("== presets\n");
    for (size_t n = 0; n < presets().size(); ++n)
    {
        double worstPk = 0, rmsC = 0; bool bad = false;
        for (int mode = 0; mode < 2; ++mode)
            for (int kind = 0; kind < 4; ++kind)
            {
                auto p = defaults(); applyPreset (p, (int) n); p[pTrigger] = (float) mode; p[pDry] = 0;
                auto in = source (kind, 4.0);
                auto o = run (p, 8.0, &in);
                bad |= o.bad; worstPk = std::max (worstPk, o.peak);
                if (mode == 0 && kind == 0) rmsC = rms (o, (int) (1 * sr));
            }
        printf ("  %-20s peak %.3f  rms %.1f dB%s\n", presets()[n].name, worstPk, db (rmsC), bad ? "  NaN!" : "");
        CHECK (! bad, "NaN preset %s", presets()[n].name);
        CHECK (worstPk < 1.0, "preset peak %s", presets()[n].name);
        CHECK (db (rmsC) > -50.0, "preset quiet %s", presets()[n].name);
    }

    // ---- 8. Input Hits: one event per hit; one-shot exports finish
    printf ("== input hits and one-shots\n");
    for (int s = 0; s < kNumSources; ++s)
    {
        auto p = defaults(); p[pSource] = (float) s; p[pTrigger] = trigInput; p[pLoopLength] = 6; p[pDry] = 0;
        std::vector<float> in ((size_t) (3 * sr), 0.0f); for (int k = 0; k < 150; ++k) in[(size_t) (0.5 * sr) + (size_t) k] = 0.8f * (float) std::exp (-k / 40.0);
        auto o = run (p, 3.0, &in);
        const double before = rms (o, 0, (int) (0.45 * sr)), after = rms (o, (int) (0.5 * sr), (int) (1.5 * sr)), late = rms (o, (int) (2.6 * sr));
        std::vector<float> L, R; std::atomic<bool> cancel { false };
        const bool ok = renderVariation (p, sr, {}, {}, 0, cancel, L, R);
        printf ("  %-9s silent before %.1f dB, hit %.1f dB, late %.1f dB; one-shot %.2f s %s\n", srcNames[s], db (before), db (after), db (late), L.size() / sr, ok ? "" : "EMPTY");
        CHECK (before < 1e-4 && after > before * 3, "input hit %s", srcNames[s]);
        CHECK (ok && L.size() / sr < 13.5, "one-shot %s", srcNames[s]);
    }

    // ---- 9. outputs, 5.1 / 7.1 / binaural
    printf ("== output modes\n");
    {
        const sk::OutMode modes[] = { sk::OutMode::binaural, sk::OutMode::surround51, sk::OutMode::surround71 };
        for (auto m : modes)
            for (int s : { 0, 3, 6, 8 })
            {
                auto p = defaults(); p[pSource] = (float) s; p[pElement] = 20;
                auto o = run (p, 4.0, nullptr, m);
                CHECK (! o.bad && o.peak < 1.0, "mode %d source %d", (int) m, s);
            }
        printf ("  ok\n");
    }

    // ---- 10. recording
    printf ("== recording\n");
    {
        std::vector<float> rec ((size_t) (0.5 * sr), 0.0f);
        for (int i = 0; i < 12000; ++i) rec[(size_t) (2000 + i)] = (float) (0.6 * std::sin (i * 0.15 * (1 + i / 24000.0)) * std::exp (-i / 2000.0));
        for (int s : { 0, 1, 3, 5, 6, 9, 10 })
        {
            auto p = defaults(); p[pSource] = (float) s;
            auto a = run (p, 5.0, nullptr, sk::OutMode::stereo, &rec);
            p[pRecording] = 0; auto b = run (p, 5.0, nullptr, sk::OutMode::stereo, &rec);
            CHECK (! a.bad && a.peak < 1.0 && rms (a) > 1e-4, "recording %s", srcNames[s]);
            CHECK (a.L != b.L, "recording has no effect %s", srcNames[s]);
        }
        printf ("  ok\n");
    }

    // ---- 11. parameter changes: no clicks on source switch
    printf ("== source / preset switching\n");
    {
        auto d = std::make_unique<Dsp>(); d->prepare (sr); d->setOutput (sk::OutMode::stereo, 0);
        auto p = defaults(); d->setParams (p.data());
        double out[8], prev = 0, worst = 0, ref = 0; int cnt = 0;
        for (int i = 0; i < (int) (14 * sr); ++i)
        {
            if (i % (int) (1.0 * sr) == (int) (0.5 * sr)) { p[pSource] = (float) ((i / (int) sr) % kNumSources); p[pElement] = (float) (((i / (int) sr) % 3 - 1) * 60); d->setParams (p.data()); }
            d->process (0, 0, out);
            if (i > sr) { const double st = std::abs (out[0] - prev); worst = std::max (worst, st); ref += st; ++cnt; }
            prev = out[0];
        }
        printf ("  largest sample step during 14 switches: %.3f (mean step %.5f)\n", worst, ref / cnt);
        CHECK (worst < 0.5, "switch click");
    }

    // ---- 12. CPU
    printf ("== CPU at 48k (percent of one core)\n");
    {
        double worst = 0;
        for (int s = 0; s < kNumSources; ++s)
            for (int el : { 0, 50 })
            {
                auto p = defaults(); p[pSource] = (float) s; p[pElement] = (float) el; p[pIntensity] = 90; p[pDensity] = 50;
                auto t0 = std::chrono::steady_clock::now();
                auto o = run (p, 10.0, nullptr, sk::OutMode::surround71);
                const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
                const double pct = 100.0 * secs / 10.0; worst = std::max (worst, pct);
                if (el == 50 || pct > 3.0) printf ("  %-9s element %2d: %.2f%% (7.1, intense)\n", srcNames[s], el, pct);
            }
        printf ("  worst %.2f%%\n", worst);
        CHECK (worst < 15.0, "CPU");
    }

    printf (fails ? "\n%d FAILURES\n" : "\nALL OK\n", fails);
    return fails ? 1 : 0;
}
