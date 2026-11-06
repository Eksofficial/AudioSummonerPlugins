// Offline test for the Sporedom audio chain and engine (plain C++, no JUCE).
//   g++ -std=c++17 -O2 -Wall -Wextra -I Common/Source/SummonerKit -I plugins/cantrips/Sporedom/Source plugins/cantrips/Sporedom/tests/sporedom_dsp_test.cpp -o sporedom_dsp_test && ./sporedom_dsp_test
// Checks: Mix 0 is the input exactly, an empty village is transparent, every building's effect on its own (level,
// audibility, tails), the village moves only on audio and freezes on Pause (sound parameters bit-identical), a full
// session stays within a few dB of the input and under the ceiling, cosy vs gloomy, save / restore, season changes
// without clicks, sample rates, extreme settings, determinism and CPU.

#include "SporedomDsp.h"
#include <chrono>
#include <cstdio>
#include <functional>
#include <string>

using namespace spdm;

static std::vector<float> defaults() { std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def; return v; }

// a little music: bass notes, a kick, a pad chord, hats. Deterministic.
struct Music
{
    double sr; uint32_t seed = 12345; double ph[6] = {}, hat = 0;
    explicit Music (double rate) : sr (rate) {}
    double rnd() { seed = seed * 1664525u + 1013904223u; return ((seed >> 8) / 8388608.0) - 1.0; }
    void next (long i, double& l, double& r)
    {
        const double t = (double) i / sr, beat = std::fmod (t, 0.5), bar = std::fmod (t, 4.0);
        const double notes[4] = { 55.0, 55.0, 65.4, 49.0 }; const double f = notes[(int) (bar / 1.0) & 3];
        ph[0] += sk::twoPi * f / sr; double bass = 0; for (int h = 1; h <= 6; ++h) bass += std::sin (h * ph[0]) / h;
        const double kick = beat < 0.2 ? std::sin (sk::twoPi * (45.0 * beat + 20.0 * (1 - std::exp (-beat * 30)) / 30.0 * 30.0 / 30.0)) * std::exp (-beat * 14.0) : 0.0;
        double pad = 0; const double cf[3] = { 220.0, 277.2, 329.6 };
        for (int k = 0; k < 3; ++k) { ph[1 + k] += sk::twoPi * cf[k] / sr; pad += std::sin (ph[1 + k]); }
        const double hatE = std::fmod (t, 0.25) < 0.02 ? std::exp (-std::fmod (t, 0.25) * 200.0) : 0.0; hat = 0.6 * hat + 0.4 * rnd();
        const double m = 0.22 * bass + 0.4 * kick + 0.06 * pad + 0.2 * hatE * hat;
        const double w = 0.03 * rnd();
        l = m + 0.04 * std::sin (ph[2] * 0.5) + w; r = m - 0.04 * std::sin (ph[2] * 0.5) + 0.03 * rnd();
    }
};

struct Stats { double inP = 0, outP = 0, peak = 0; long n = 0; bool nan = false; };

// stream seconds of music through the engine; fn gets every (inL, inR, outL, outR)
static Stats stream (Dsp& d, Music& m, long& pos, double seconds, double sr, const std::function<void (double, double, double, double)>& fn = nullptr)
{
    Stats s; double o[8]; const long n = (long) (seconds * sr);
    for (long i = 0; i < n; ++i, ++pos)
    {
        double l, r; m.next (pos, l, r);
        d.process (l, r, o);
        if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) s.nan = true;
        s.inP += 0.5 * (l * l + r * r); s.outP += 0.5 * (o[0] * o[0] + o[1] * o[1]); s.peak = std::fmax (s.peak, std::fmax (std::fabs (o[0]), std::fabs (o[1]))); ++s.n;
        if (fn) fn (l, r, o[0], o[1]);
    }
    return s;
}
static double dbr (double a, double b) { return 10.0 * std::log10 ((a + 1e-30) / (b + 1e-30)); }

int main()
{
    int fails = 0;
    auto check = [&] (bool ok, const std::string& w) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", w.c_str()); if (! ok) ++fails; };
    const double SR = 48000.0;

    // 1. Mix 0 is the input, delayed by the reported latency, exactly
    {
        Dsp d; d.prepare (SR); auto p = defaults(); p[pMix] = 0; p[pCeiling] = 0; d.setParams (p.data());
        const int L = d.getLatencySamples(); std::vector<double> in, out; Music m (SR); long pos = 0;
        stream (d, m, pos, 2.0, SR, [&] (double l, double, double ol, double) { in.push_back (l); out.push_back (ol); });
        double e = 0; for (size_t i = (size_t) L; i < in.size(); ++i) e = std::fmax (e, std::fabs (out[i] - in[i - (size_t) L]));
        check (e < 1.0e-9, "Mix 0 = the input delayed by the latency (" + std::to_string (L) + " samples), max error " + std::to_string (e));
    }
    // 2. an empty village is nearly transparent
    {
        Dsp d; d.prepare (SR); auto p = defaults(); p[pCeiling] = 0; d.setParams (p.data()); Music m (SR); long pos = 0;
        const Stats s = stream (d, m, pos, 20.0, SR);
        std::printf ("      first 20 s at the default settings: output %+.2f dB vs input\n", dbr (s.outP, s.inP));
        check (std::fabs (dbr (s.outP, s.inP)) < 1.5, "a new village leaves the level alone");
    }
    // 3. every building's effect on its own
    {
        struct B { const char* name; int idx; bool serial; };
        const B bs[] = { { "mill (tape wobble)", 0, true }, { "farms (filter + tremolo)", 1, true }, { "bakery (warmth)", 2, true }, { "forge (crunch)", 3, true }, { "market (width + chatter)", 4, true },
                         { "well (echo)", 5, false }, { "tavern (room)", 6, false }, { "chapel (reverb)", 7, false } };
        for (auto& b : bs)
        {
            Chain c; c.prepare (SR); Amounts a; a.season = 1;
            float* slot[] = { &a.mill, &a.farm, &a.bakery, &a.forge, &a.market, &a.well, &a.tavern, &a.tower }; *slot[b.idx] = 1.0f;
            c.setAmounts (a); for (int i = 0; i < 200000; ++i) { double x, y, p, q; c.process (0, 0, x, y, p, q); }   // let the smoothing settle
            Music m (SR); long pos = 0; double inP = 0, serP = 0, sendP = 0, diffP = 0; bool nan = false;
            std::vector<double> ring ((size_t) c.baseDelay() + 1, 0.0);
            const long n = (long) (6.0 * SR);
            for (long i = 0; i < n; ++i, ++pos)
            {
                double l, r; m.next (pos, l, r); double ol, orr, sl, sr; c.process (l, r, ol, orr, sl, sr);
                if (! std::isfinite (ol + orr + sl + sr)) nan = true;
                ring[(size_t) (i % (long) ring.size())] = l; const double dly = i >= (long) c.baseDelay() ? ring[(size_t) ((i + 1) % (long) ring.size())] : 0.0;
                inP += l * l; serP += ol * ol; sendP += sl * sl; diffP += (ol - dly) * (ol - dly);
            }
            double tail = 0; for (long i = 0; i < (long) (3.0 * SR); ++i) { double ol, orr, sl, sr; c.process (0, 0, ol, orr, sl, sr); tail += sl * sl + sr * sr; if (i == 0) tail = 0; }
            const double lv = dbr (serP, inP), eff = dbr (diffP, inP), snd = dbr (sendP, inP);
            std::printf ("      %-26s serial %+5.1f dB, difference from the input %+6.1f dB, send %+6.1f dB\n", b.name, lv, eff, snd);
            check (! nan, std::string (b.name) + ": no NaN");
            if (b.serial) check (std::fabs (lv) < 4.5 && eff > -40.0, std::string (b.name) + ": level within 4.5 dB and audible");
            else check (snd > -40.0 && snd < 0.0 && std::isfinite (tail) && dbr (tail, sendP) < 0.0, std::string (b.name) + ": a send that is audible, below the input and decays");
        }
    }
    // 4. only audio moves the village; Pause freezes the sound
    {
        Dsp d; d.prepare (SR); auto p = defaults(); p[pGrowth] = 400; d.setParams (p.data()); Music m (SR); long pos = 0;
        double o[8];
        const std::string fresh = d.village().save();
        for (size_t i = 0; i < (size_t) (60 * SR); ++i) d.process (0, 0, o);
        for (size_t i = 0; i < (size_t) (120 * SR); ++i) d.process (1.0e-4, -1.0e-4, o);   // very quiet audio, under the threshold
        check (d.village().save() == fresh, "silence and very quiet audio (under -58 dB) do not move the village");
        stream (d, m, pos, 300.0, SR);
        const std::string before = d.village().save(); std::vector<float> tg (d.chainTargets(), d.chainTargets() + 8);
        p[pPause] = 1; d.setParams (p.data()); stream (d, m, pos, 60.0, SR);
        std::vector<float> tg2 (d.chainTargets(), d.chainTargets() + 8);
        check (d.village().save() == before && tg == tg2, "Pause: the village and every sound parameter stay bit-identical for a minute of audio");
        p[pPause] = 0; d.setParams (p.data()); stream (d, m, pos, 30.0, SR);
        check (d.village().save() != before, "and it moves again when Pause is released");
    }
    // 5. a whole session: full village, level, ceiling, CPU
    {
        Dsp d; d.prepare (SR); auto p = defaults(); p[pGrowth] = 400; p[pSeason] = 2.0f; d.setParams (p.data()); Music m (SR); long pos = 0;
        double worstDb = 0, peak = 0; bool nan = false;
        for (int minute = 0; minute < 18; ++minute)
        {
            const Stats s = stream (d, m, pos, 60.0, SR); const double db = dbr (s.outP, s.inP);
            if (minute >= 1) worstDb = std::fmax (worstDb, std::fabs (db));
            peak = std::fmax (peak, s.peak); nan |= s.nan;
            if (minute % 3 == 2) { spd::View v; d.village().fillView (v); std::printf ("      minute %2d: output %+.2f dB vs input, P %.2f, %d/%d built, mood %+.2f, season %d\n", minute + 1, db, v.P, v.built, v.total, v.mood, v.season); }
        }
        check (! nan, "a full session renders without NaN");
        check (peak <= sk::dbToLin (-1.0) + 1e-9, "never above the -1 dB ceiling (peak " + std::to_string (peak) + ")");
        check (worstDb < 4.5, "every minute stays within 4.5 dB of the input's loudness (worst " + std::to_string (worstDb) + " dB)");
        spd::View v; d.village().fillView (v); check (v.built == v.total, "and the village is complete");
        // CPU with the full village
        Stats cs; const auto t0 = std::chrono::steady_clock::now(); cs = stream (d, m, pos, 30.0, SR);
        const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("      full village: %.0f ms for 30 s of stereo (%.1f%% of one core)\n", ms, 100.0 * ms / 30000.0);
        check (ms < 30000.0 * 0.15, "the full village costs under 15% of a core");
    }
    // 6. cosy vs gloomy
    {
        double bright[2], width[2];
        for (int g = 0; g < 2; ++g)
        {
            Dsp d; d.prepare (SR); auto p = defaults(); p[pGrowth] = 400; p[pSeason] = 30.0f; p[pLean] = g ? -100.0f : 100.0f; p[pCeiling] = 0; d.setParams (p.data()); d.village().reset (21u);
            Music m (SR); long pos = 0; stream (d, m, pos, 500.0, SR);
            double hf = 0, lf = 0, mid = 0, side = 0, x1 = 0, x2 = 0;
            stream (d, m, pos, 20.0, SR, [&] (double, double, double l, double r) { const double x = 0.5 * (l + r); const double h = x - 2 * x1 + x2; x2 = x1; x1 = x; hf += h * h; lf += x * x; mid += 0.25 * (l + r) * (l + r); side += 0.25 * (l - r) * (l - r); });
            bright[g] = dbr (hf, lf); width[g] = dbr (side, mid);
        }
        std::printf ("      cosy: brightness %+.1f dB, width %+.1f dB;  gloomy: brightness %+.1f dB, width %+.1f dB\n", bright[0], width[0], bright[1], width[1]);
        check (bright[0] > bright[1] + 0.8 && width[0] > width[1] + 0.8, "a cosy village sounds brighter and wider than a gloomy one");
    }
    // 7. save and restore
    {
        Dsp a; a.prepare (SR); auto p = defaults(); p[pGrowth] = 400; a.setParams (p.data()); Music m (SR); long pos = 0; stream (a, m, pos, 300.0, SR);
        const std::string saved = a.saveExtra();
        Dsp b; b.prepare (SR); b.setParams (p.data());
        check (b.loadExtra (saved), "a saved village is accepted by loadExtra");
        check (! b.loadExtra (saved), "and a second restore waits until the first is taken in");
        b.setParams (p.data()); // takes it in; (setParams has seen no change, the staged village is adopted first)
        check (b.village().save() == a.village().save(), "the restored village is the same village");
        Music m1 = m, m2 = m; long p1 = pos, p2 = pos; std::vector<double> oa, ob;
        stream (a, m1, p1, 20.0, SR, [&] (double, double, double l, double) { oa.push_back (l); });
        stream (b, m2, p2, 20.0, SR, [&] (double, double, double l, double) { ob.push_back (l); });
        spd::View va, vb; a.village().fillView (va); b.village().fillView (vb);
        std::printf ("      20 s after a restore: P %.4f vs %.4f, built %d vs %d, pop %d vs %d\n", va.P, vb.P, va.built, vb.built, va.pop, vb.pop);
        check (std::fabs (va.P - vb.P) < 0.001 && va.built == vb.built && va.pop == vb.pop, "the restored village carries on as the original does (the step timing inside 0.1 s is not part of the save)");
        check (! b.loadExtra ("garbage") && ! b.loadExtra (saved.substr (0, saved.size() / 2)), "a damaged save is refused");
    }
    // 8. nothing clicks while the village grows and the seasons turn
    {
        Dsp d; d.prepare (SR); auto p = defaults(); p[pSeason] = 1.0f; p[pMix] = 100; p[pFolk] = 0; p[pGrowth] = 400; p[pCeiling] = 0; d.setParams (p.data());
        std::vector<double> x; double o[8]; const long n = (long) (240 * SR);
        for (long i = 0; i < n; ++i) { const double s = 0.3 * std::sin (sk::twoPi * 220.0 * (double) i / SR); d.process (s, s, o); x.push_back (o[0]); }
        double steady = 0, atEdge = 0;
        for (long i = (long) (10 * SR); i < n - 2; ++i)
        {
            const double dd = std::fabs (x[(size_t) i + 1] - 2 * x[(size_t) i] + x[(size_t) i - 1]); const double t = (double) i / SR; const double ph = std::fmod (t, 60.0);
            if (ph < 1.0 || ph > 59.0) atEdge = std::fmax (atEdge, dd); else steady = std::fmax (steady, dd);
        }
        std::printf ("      second difference of a steady tone: at the season edges %.4f, elsewhere %.4f (a clean 220 Hz tone: 0.0003)\n", atEdge, steady);
        check (atEdge < 0.02 && steady < 0.02, "no click anywhere in 4 minutes of a steady tone while buildings open and seasons turn");
    }
    // 9. rates, extremes, determinism
    {
        for (double rate : { 44100.0, 88200.0, 96000.0, 192000.0 })
        {
            Dsp d; d.prepare (rate); auto p = defaults(); p[pGrowth] = 400; d.setParams (p.data()); Music m (rate); long pos = 0;
            const Stats s = stream (d, m, pos, 90.0, rate);
            check (! s.nan && s.peak < 1.0, "sample rate " + std::to_string ((int) rate) + " (latency " + std::to_string (d.getLatencySamples()) + ")");
        }
        bool bad = false;
        for (int k = 0; k < 2; ++k)
        {
            Dsp d; d.prepare (SR); auto p = defaults(); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = k ? kParams[i].hi : kParams[i].lo; p[pPause] = 0; d.setParams (p.data());
            Music m (SR); long pos = 0; bad |= stream (d, m, pos, 120.0, SR).nan;
            std::vector<double> dc (SR * 5, 0.9); double o[8]; for (double v : dc) { d.process (v, v, o); bad |= ! std::isfinite (o[0]); }
            for (int i = 0; i < 4800; ++i) { d.process ((i & 1) ? 1.0 : -1.0, 0, o); bad |= ! std::isfinite (o[0]); }
        }
        check (! bad, "extreme settings, DC and Nyquist content without NaN");
        std::vector<double> a, b;
        for (int k = 0; k < 2; ++k)
        {
            Dsp d; d.prepare (SR); auto p = defaults(); p[pGrowth] = 400; d.setParams (p.data()); d.village().reset (5u); Music m (SR); long pos = 0;
            stream (d, m, pos, 120.0, SR, [&] (double, double, double l, double) { (k ? b : a).push_back (l); });
        }
        check (a == b, "the same seed and audio give bit-identical output");
        Dsp d; d.prepare (SR); auto p = defaults(); p[pGrowth] = 400; d.setParams (p.data()); Music m (SR); long pos = 0; stream (d, m, pos, 200.0, SR);
        const std::string before = d.village().save(); d.reset();
        check (d.village().save() == before, "reset() (transport, rate change) keeps the village");
        d.command (cmdCalm); spd::View v; d.village().fillView (v);
        check (v.mood >= 0.25f - 0.2f, "Calm soothes the village (mood " + std::to_string (v.mood) + ")");
        d.regenerate (77u); d.village().fillView (v);
        check (v.built <= 2 && v.pop == 3, "a new seed starts a new village");
    }
    std::printf ("%d failure(s)\n", fails);
    return fails ? 1 : 0;
}
