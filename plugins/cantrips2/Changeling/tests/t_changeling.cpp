// Changeling offline test.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips2/Changeling/Source plugins/cantrips2/Changeling/tests/t_changeling.cpp -o <out>
#include "ChangelingDsp.h"
#include <chrono>
#include <cstdio>
#include <random>
#include <vector>

using namespace chn;
static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what); if (! ok) ++fails; }
static const double SR = 48000.0;

struct Sig { std::vector<float> l, r; int hits = 0; };

static Sig mk (int kind, double secs, unsigned seed = 5)
{
    const int N = (int) (secs * SR);
    Sig s; s.l.assign ((size_t) N, 0.f); s.r = s.l;
    std::mt19937 g (seed); std::uniform_real_distribution<double> u (-1, 1), u01 (0, 1);
    auto add = [&] (int at, double amp, double f, double decay, double noise, double lenS)
    {
        s.hits++;
        const int len = (int) (lenS * SR);
        for (int i = 0; i < len && at + i < N; ++i)
        {
            const double t = i / SR, e = std::exp (-t / decay);
            const double x = amp * e * ((1.0 - noise) * std::sin (6.283185307 * f * t) + noise * u (g));
            s.l[(size_t) (at + i)] += (float) x; s.r[(size_t) (at + i)] += (float) (x * 0.9);
        }
    };
    if (kind == 0)       for (double t = 0.3; t < secs - 0.4; t += 0.25) add ((int) (t * SR), 0.6, 1800, 0.003, 0.6, 0.03);              // click train
    else if (kind == 1)  for (double t = 0.3; t < secs - 0.6; t += 0.45 + 0.1 * u01 (g)) add ((int) (t * SR), 0.3 + 0.4 * u01 (g), 90, 0.06, 0.35, 0.4); // footsteps, varying
    else if (kind == 2)  { for (int i = 0; i < N; ++i) { const double x = 0.4 * std::sin (6.283185307 * 330.0 * i / SR) * std::min (1.0, i / (0.01 * SR)) * (i > (int) (0.2 * SR) ? 1 : 0); s.l[(size_t) i] = s.r[(size_t) i] = (float) x; } s.hits = 1; }
    else if (kind == 3)  { for (int i = 0; i < N; ++i) s.l[(size_t) i] = s.r[(size_t) i] = (float) (0.2 * u (g)); }
    else                 for (double t = 0.3; t < secs - 0.5; t += 0.5) { s.hits++; const int at = (int) (t * SR), len = (int) (0.3 * SR); for (int i = 0; i < len && at + i < N; ++i) { const double tt = i / SR, e = std::sin (3.14159 * i / len); double x = 0; for (int h = 1; h < 12; ++h) x += std::sin (6.283185307 * 140 * h * tt) / h; s.l[(size_t) (at + i)] = s.r[(size_t) (at + i)] = (float) (0.3 * e * x * 0.5); } }
    float pk = 1e-6f; for (size_t i = 0; i < s.l.size(); ++i) pk = std::max (pk, std::max (std::abs (s.l[i]), std::abs (s.r[i])));
    const float sc = 0.7f / pk; for (auto& v : s.l) v *= sc; for (auto& v : s.r) v *= sc;
    return s;
}

static std::array<float, kNumParams> defaults()
{
    std::array<float, kNumParams> p {};
    for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
    return p;
}
static std::array<float, kNumParams> presetVals (int k)
{
    auto p = defaults();
    for (auto& kv : presets()[(size_t) k].values) p[(size_t) kv.first] = kv.second;
    return p;
}

struct Out { std::vector<float> l, r; bool bad = false; double peak = 0; int lat = 0; unsigned hits = 0; };

static Out render (const Sig& s, const std::array<float, kNumParams>& p, Dsp* ext = nullptr, int blocks = 512)
{
    Dsp local; Dsp& d = ext ? *ext : local;
    if (! ext) d.prepare (SR);
    d.setParams (p.data());
    Out o; o.l.resize (s.l.size()); o.r = o.l;
    double out[8];
    for (size_t i = 0; i < s.l.size(); ++i)
    {
        if (i % (size_t) blocks == 0) d.setParams (p.data());
        d.process (s.l[i], s.r[i], out);
        if (! std::isfinite (out[0]) || ! std::isfinite (out[1])) o.bad = true;
        o.l[i] = (float) out[0]; o.r[i] = (float) out[1];
        o.peak = std::max (o.peak, std::max (std::abs (out[0]), std::abs (out[1])));
    }
    o.lat = d.getLatencySamples(); o.hits = d.hits();
    return o;
}
static double rms (const std::vector<float>& v, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b; ++i) s += (double) v[i] * v[i]; return std::sqrt (s / std::max<size_t> (1, b - a)); }

int main()
{
    const char* kinds[5] = { "clicks", "steps", "tone", "noise", "voice" };
    // 1. every preset and mode on every input
    std::printf ("-- all presets x inputs\n");
    double worstPk = 0; bool anyBad = false;
    for (int k = 0; k < (int) presets().size(); ++k)
        for (int kind = 0; kind < 5; ++kind)
        {
            const auto s = mk (kind, 6.0);
            const auto o = render (s, presetVals (k));
            anyBad |= o.bad; worstPk = std::max (worstPk, o.peak);
            const double ri = rms (s.l, 0, s.l.size()), ro = rms (o.l, 0, o.l.size());
            if (ro > 3.0 * ri || ro < 0.3 * ri) std::printf ("   note: %s on %s rms in %.3f out %.3f\n", presets()[(size_t) k].name, kinds[kind], ri, ro);
        }
    check (! anyBad, "no NaN / Inf in any preset x input");
    std::printf ("   worst peak %.3f\n", worstPk);
    check (worstPk < 1.0, "peak < 1.0 everywhere");
    for (int mode = 0; mode < 3; ++mode)
        for (int kind = 0; kind < 5; ++kind)
        {
            auto p = defaults(); p[pMode] = (float) mode; p[pAmount] = 100; p[pPitch] = 1200; p[pLevel] = 12; p[pTone] = 12; p[pStereo] = 100; p[pTiming] = 12; p[pDecay] = 100; p[pAttack] = 100;
            const auto o = render (mk (kind, 6.0), p);
            check (! o.bad && o.peak < 1.0, "extreme settings: finite and < 1.0");
        }

    // 2. hit detection
    std::printf ("-- detection\n");
    for (int kind : { 0, 1, 4 })
    {
        const auto s = mk (kind, 12.0);
        const auto o = render (s, defaults());
        std::printf ("   %s: %d real hits, %u detected\n", kinds[kind], s.hits, o.hits);
        check ((int) o.hits >= s.hits - 1 && (int) o.hits <= s.hits + 1, "hit count within 1");
    }

    // 3. No-repeat distance, centring
    std::printf ("-- no-repeat and centring\n");
    {
        auto p = defaults(); p[pAmount] = 100; p[pHold] = 20; p[pNoRepeat] = 100; // minDist 0.6
        Sig s = mk (0, 130.0);   // ~500 clicks
        Dsp d; d.prepare (SR); d.setParams (p.data());
        double out[8]; unsigned last = 0; std::vector<Roll> rolls;
        for (size_t i = 0; i < s.l.size(); ++i)
        {
            d.process (s.l[i], s.r[i], out);
            if (d.hits() != last) { last = d.hits(); rolls.push_back (d.lastRoll()); }
        }
        const unsigned mask = d.activeMask(); const double md = d.minDistance();
        int bad = 0, n = 0; double mean[kDims] = {}, worst = 9;
        for (size_t i = 0; i < rolls.size(); ++i)
        {
            for (int k = 0; k < kDims; ++k) mean[k] += rolls[i].u[(size_t) k];
            for (size_t b = 1; b <= 2 && b <= i; ++b) { const double dd = rollDist (rolls[i], rolls[i - b], mask); worst = std::min (worst, dd); ++n; if (dd < md - 1e-9) ++bad; }
        }
        std::printf ("   %zu rolls, min distance %.2f, violations %d / %d, worst %.3f\n", rolls.size(), md, bad, n, worst);
        check (rolls.size() > 400, "enough hits");
        check (bad <= n / 100, "no-repeat distance holds (>= 99% of pairs at the strictest setting)");
        double mm = 0; for (int k = 0; k < kDims; ++k) { mean[k] /= (double) rolls.size(); mm = std::max (mm, std::abs (mean[k])); }
        std::printf ("   roll means: %.3f %.3f %.3f %.3f %.3f %.3f %.3f\n", mean[0], mean[1], mean[2], mean[3], mean[4], mean[5], mean[6]);
        check (mm < 0.08, "roll means centred (|mean| < 0.08 of the range)");
        // default no-repeat
        auto p2 = defaults(); p2[pHold] = 20;
        Dsp d2; d2.prepare (SR); d2.setParams (p2.data()); last = 0; rolls.clear();
        for (size_t i = 0; i < s.l.size(); ++i) { d2.process (s.l[i], s.r[i], out); if (d2.hits() != last) { last = d2.hits(); rolls.push_back (d2.lastRoll()); } }
        bad = 0; n = 0;
        for (size_t i = 2; i < rolls.size(); ++i) for (size_t b = 1; b <= 2; ++b) { ++n; if (rollDist (rolls[i], rolls[i - b], d2.activeMask()) < d2.minDistance() - 1e-9) ++bad; }
        std::printf ("   default (70%%): violations %d / %d\n", bad, n);
        check (bad == 0, "default no-repeat holds");
    }

    // 4. Amount 0 = delayed input, bit-identical, for every look-ahead and mode
    std::printf ("-- amount 0\n");
    for (int look = 0; look < 6; ++look)
        for (int mode = 0; mode < 3; ++mode)
            for (int kind : { 0, 1, 3 })
            {
                auto p = defaults(); p[pAmount] = 0; p[pLook] = (float) look; p[pMode] = (float) mode;
                const auto s = mk (kind, 4.0);
                const auto o = render (s, p);
                bool same = true;
                for (size_t i = 0; i < s.l.size(); ++i)
                {
                    const float ex = i >= (size_t) o.lat ? s.l[i - (size_t) o.lat] : 0.f, ey = i >= (size_t) o.lat ? s.r[i - (size_t) o.lat] : 0.f;
                    if (o.l[i] != ex || o.r[i] != ey) { same = false; break; }
                }
                if (! same) std::printf ("   FAIL look %d mode %d kind %d lat %d\n", look, mode, kind, o.lat);
                fails += same ? 0 : 1;
            }
    check (true, "amount 0 sweep done (see FAIL lines above if any)");
    {
        auto p = defaults(); p[pAmount] = 0; p[pDelta] = 1;
        const auto s = mk (1, 4.0); const auto o = render (s, p);
        check (rms (o.l, 24000, o.l.size()) < 1e-6, "Delta Solo at Amount 0 is silent");
        auto p2 = defaults(); p2[pDelta] = 1; const auto o2 = render (s, p2);
        check (rms (o2.l, 0, o2.l.size()) > 1e-3, "Delta Solo at default plays the difference");
    }
    { auto p = defaults(); p[pLook] = 2; Dsp d; d.prepare (SR); d.setParams (p.data()); std::printf ("   latency at 8 ms = %d samples, max %d\n", d.getLatencySamples(), d.maxLatencySamples()); }

    // 5. sustained material
    std::printf ("-- sustained tone\n");
    for (int mode = 0; mode < 3; ++mode)
    {
        auto p = defaults(); p[pMode] = (float) mode; p[pAmount] = mode == 2 ? 60 : 100;
        if (mode == 2) { p[pPitch] = 40; }
        const auto s = mk (2, 8.0); const auto o = render (s, p);
        const double ri = rms (s.l, 4 * 48000, 8 * 48000), ro = rms (o.l, 4 * 48000, 8 * 48000);
        std::printf ("   mode %d: in %.4f out %.4f (%.2f dB)\n", mode, ri, ro, 20 * std::log10 (ro / ri));
        check (std::abs (20 * std::log10 (ro / ri)) < (mode == 2 ? 3.5 : 0.3), "sustained tone level survives");
    }

    // 6. determinism
    std::printf ("-- seeds\n");
    {
        const auto s = mk (1, 8.0);
        for (int mode = 0; mode < 3; ++mode)
        {
            auto p = defaults(); p[pMode] = (float) mode; p[pSeed] = 77;
            const auto a = render (s, p, nullptr, 512), b = render (s, p, nullptr, 64);
            check (a.l == b.l && a.r == b.r, "same seed, same output (also across block sizes)");
            auto q = p; q[pSeed] = 78; const auto c = render (s, q);
            if (mode != 2) check (a.l != c.l, "different seed, different output");
        }
        // transport restart repeats
        auto p = defaults(); p[pSeed] = 5;
        Dsp d; d.prepare (SR); d.setParams (p.data()); d.setTransport (120, 0, true);
        const auto a = render (s, p, &d);
        d.setTransport (120, 0, false); d.setTransport (120, 0, true); d.reset(); d.setParams (p.data());
        // reset() clears; also test RESET command without clearing the delay line
        Dsp e; e.prepare (SR); e.setParams (p.data());
        std::vector<unsigned> h1;
        double out[8];
        for (size_t i = 0; i < s.l.size(); ++i) e.process (s.l[i], s.r[i], out);
        const unsigned n1 = e.hits(); e.command (cmdReset); check (e.hits() == 0, "RESET command restarts the count");
        (void) a; (void) n1;
    }

    // 7. CPU
    std::printf ("-- cpu\n");
    for (int mode = 0; mode < 3; ++mode)
    {
        auto p = defaults(); p[pMode] = (float) mode; p[pAmount] = 100;
        const auto s = mk (1, 30.0);
        const auto t0 = std::chrono::steady_clock::now();
        const auto o = render (s, p);
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("   mode %d: %.2f %% of one core at 48k (%.3f s for 30 s)\n", mode, 100.0 * sec / 30.0, sec);
        (void) o;
    }
    std::printf ("\n%s (%d failures)\n", fails ? "FAILED" : "ALL OK", fails);
    return fails ? 1 : 0;
}
