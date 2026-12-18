// Offline test: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Vessel/Source plugins/alternative/Vessel/tests/t_vsl.cpp
#include <memory>
#include <cstdio>
#include <chrono>
#include <vector>
#include <cmath>
#include <initializer_list>
#include <utility>
#include <string>
#include "VesselDsp.h"

using namespace vsl;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; printf ("  FAIL: "); printf (__VA_ARGS__); printf ("\n"); } } while (0)
static const double sr = 48000;

// "neutral": every control at its no-op value
static std::vector<float> neutral()
{
    std::vector<float> p ((size_t) kNumParams);
    for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
    p[pAmount] = 0;
    return p;
}
static std::vector<float> with (std::initializer_list<std::pair<int, float>> kv, std::vector<float> p = neutral())
{
    for (auto& k : kv) p[(size_t) k.first] = k.second;
    return p;
}
static std::unique_ptr<Dsp> make (const std::vector<float>& p, double rate = sr)
{
    auto d = std::make_unique<Dsp>(); d->prepare (rate); d->setOutput (sk::OutMode::stereo, 0); d->setParams (p.data()); return d;
}
struct Pink
{
    sk::Rng r; double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    Pink (uint32_t s = 3) { r.seed (s); }
    double next()
    {
        const double w = r.bip();
        b0 = .99886 * b0 + w * .0555179; b1 = .99332 * b1 + w * .0750759; b2 = .969 * b2 + w * .153852;
        b3 = .8665 * b3 + w * .3104856; b4 = .55 * b4 + w * .5329522; b5 = -.7616 * b5 - w * .016898;
        const double y = (b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * .5362) * .11; b6 = w * .115926; return y;
    }
};
static double amp (const std::vector<double>& v, double f, double rate, int a, int b)
{
    double c = 0, s = 0;
    for (int i = a; i < b; ++i) { const double ph = 2 * M_PI * f * i / rate; c += v[(size_t) i] * std::cos (ph); s += v[(size_t) i] * std::sin (ph); }
    return 2.0 * std::sqrt (c * c + s * s) / (b - a);
}
static double dbOf (double x) { return 20.0 * std::log10 (std::max (x, 1e-12)); }
static double rmsOf (const std::vector<double>& v, int a, int b) { double s = 0; for (int i = a; i < b; ++i) s += v[(size_t) i] * v[(size_t) i]; return std::sqrt (s / std::max (1, b - a)); }

// Since 1.13.0 the output limiter looks ahead 8 ms, so the output is the input delayed by getLatencySamples().
// `Run::in` holds the input delayed by that many samples (zeros before), so in[i] and L[i] line up; `LAT` is that delay,
// for tests that read windows at fixed times of the output.
static int LAT = 0;
struct Run { std::vector<double> in, L; bool bad = false; double peak = 0; };
template <class G> static Run run (Dsp& d, int n, G gen)
{
    Run o; o.in.resize ((size_t) n); o.L.resize ((size_t) n); double b[8];
    const int lat = d.getLatencySamples(); LAT = lat;
    std::vector<double> raw ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const double x = gen (i); raw[(size_t) i] = x;
        o.in[(size_t) i] = i >= lat ? raw[(size_t) (i - lat)] : 0.0;
        d.process (x, x, b);
        o.L[(size_t) i] = b[0];
        for (int c = 0; c < 2; ++c) { if (! std::isfinite (b[c])) o.bad = true; o.peak = std::max (o.peak, std::abs (b[c])); }
    }
    return o;
}
static double gainDb (const Run& r, double f, int a, int b) { return dbOf (amp (r.L, f, sr, a, b) / std::max (1e-12, amp (r.in, f, sr, a, b))); }

int main (int argc, char** argv)
{
    // `t_vsl` runs the quick set (check 16 at 48 kHz, default liquid); `t_vsl --full` runs every preset x liquid x band count x rate.
    bool full = false; for (int a = 1; a < argc; ++a) if (std::string (argv[a]) == "--full") full = true;
    const int N6 = (int) (6 * sr), last2 = N6 - (int) (2 * sr);
    auto sine = [] (double f, double a) { return [=] (int i) { return a * std::sin (2 * M_PI * f * i / sr); }; };

    // 1. neutral: with every control at no-op the output is the input, exactly
    {
        auto d = make (neutral()); Pink pk; auto r = run (*d, (int) (2 * sr), [&] (int) { return pk.next() * 0.5; });
        double md = 0; for (size_t i = 0; i < r.in.size(); ++i) md = std::max (md, std::abs (r.in[i] - r.L[i]));
        printf ("1. neutral: max diff %.3g (peak %.2f)\n", md, r.peak); CHECK (md < 1e-6, "neutral not transparent");
    }

    // 2. Tone: Tame / Emphasize on a tone sticking out of pink noise; quiet 4 kHz tone stays
    {
        for (int pass = 0; pass < 2; ++pass)
        {
            auto p = with ({ { pAmount, pass ? 100.0f : -100.0f }, { pFocus, 100 }, { pSpeed, 100 }, { pRange, 18 }, { pWalls, 0 } });
            auto d = make (p); Pink pk;
            // (input at 0.2 of the old level: since 1.13.0 the old one, boosted by up to 20 dB at 1 kHz, reached the output limiter,
            // which then turned the whole signal down, the quiet tone included. This check is about the tone EQ, so the limiter must stay out of it.)
            auto r = run (*d, N6, [&] (int i) { return 0.2 * (pk.next() * 0.5 + 0.1 * std::sin (2 * M_PI * 1000.0 * i / sr) + 0.01 * std::sin (2 * M_PI * 4000.0 * i / sr)); });
            const double g1 = gainDb (r, 1000, last2, N6), g4 = gainDb (r, 4000, last2, N6);
            printf ("2. %s: 1 kHz tone %+.1f dB, quiet 4 kHz tone %+.1f dB\n", pass ? "emphasize" : "tame", g1, g4);
            if (pass) CHECK (g1 > 4.0, "tone not emphasized (%.1f)", g1); else CHECK (g1 < -5.0, "tone not tamed (%.1f)", g1);
            CHECK (std::abs (g4) < 2.0, "quiet tone moved (%.1f)", g4); CHECK (! r.bad, "NaN");
            CHECK (r.peak < 0.9, "limiter engaged during the tone check (peak %.3f): lower the test level", r.peak);
        }
    }

    // 3. pink alone is even; 4. silence is silent; 5. Hear Change adds up
    {
        auto d = make (with ({ { pAmount, -100 }, { pFocus, 0 }, { pSpeed, 100 } })); Pink pk; auto r = run (*d, N6, [&] (int) { return pk.next(); });
        double si = 0, so = 0; for (int i = N6 / 2; i < N6; ++i) { si += r.in[(size_t) i] * r.in[(size_t) i]; so += r.L[(size_t) i] * r.L[(size_t) i]; }
        printf ("3. pink alone: %+.2f dB\n", 10 * std::log10 (so / si)); CHECK (std::abs (10 * std::log10 (so / si)) < 1.5, "even noise changed");
        auto d2 = make (with ({ { pAmount, -50 }, { pSquash, 50 }, { pSplash, 50 }, { pHush, 50 }, { pLoudness, 50 }, { pHeat, 50 }, { pStorm, 50 } }));
        auto r2 = run (*d2, (int) (3 * sr), [] (int) { return 0.0; }); double pk2 = 0; for (double v : r2.L) pk2 = std::max (pk2, std::abs (v));
        printf ("4. silence with everything on: peak %.3g\n", pk2); CHECK (pk2 == 0.0, "silence not silent");
        auto p = with ({ { pAmount, -100 }, { pFocus, 100 }, { pSpeed, 100 }, { pSquash, 60 }, { pLoudness, 40 }, { pSplash, 40 }, { pHeat, 25 } }); auto q = p; q[pListen] = 1;
        auto a = make (p), b = make (q); Pink x (3), y (3);
        auto ra = run (*a, (int) (3 * sr), [&] (int i) { return x.next() * 0.3 + 0.05 * std::sin (2 * M_PI * 1000.0 * i / sr); });
        auto rb = run (*b, (int) (3 * sr), [&] (int i) { return y.next() * 0.3 + 0.05 * std::sin (2 * M_PI * 1000.0 * i / sr); });
        double md = 0; for (size_t i = 0; i < ra.L.size(); ++i) md = std::max (md, std::abs (ra.L[i] - (rb.L[i] + rb.in[i])));
        printf ("5. hear change: max diff %.3g\n", md); CHECK (md < 1e-9, "delta does not add up");
    }

    // 6. walls: sealed keeps buckets apart, leaky trades
    for (int pass = 0; pass < 2; ++pass)
    {
        auto d = make (with ({ { pSpeed, 0 }, { pWallLeak, pass ? 100.0f : 0.0f } })); double o[8];
        for (int k = 0; k < 40; ++k) d->event (evPour, 0.53f, 0, 1);
        for (int i = 0; i < (int) (1.5 * sr); ++i) d->process (0, 0, o);
        Dsp::View v; d->fillView (v);
        double m1 = 0, m2 = 0; for (int i = 0; i < 35; ++i) m1 += v.h[i] / 35; for (int i = 36; i < 67; ++i) m2 += v.h[i] / 31;
        printf ("6.%d walls %s: low bucket %.3f, middle bucket %.3f\n", pass, pass ? "leaky" : "sealed", m1, m2);
        if (pass == 0) { CHECK (std::abs (m1 - 0.5) < 0.03, "sealed wall leaked"); CHECK (m2 > 0.58, "middle bucket lost its water"); }
        else CHECK (m1 > 0.51, "leaky wall did not trade");
    }

    // 7. Focus: a broad bass hump is balanced at Focus 0, left alone at Focus 100
    {
        double chg[2];
        for (int pass = 0; pass < 2; ++pass)
        {
            auto d = make (with ({ { pAmount, -100 }, { pFocus, pass ? 100.0f : 0.0f }, { pSpeed, 100 }, { pRange, 18 }, { pWalls, 0 } }));
            Pink pk; sk::Biquad hump, lp1, lp2; hump.peaking (sr, 100, 0.35, 12); lp1.lowpass (sr, 250); lp2.lowpass (sr, 250);
            double si = 0, so = 0, b[8];
            for (int i = 0; i < N6; ++i)
            {
                const double x = hump.process (pk.next() * 0.5); d->process (x, x, b);
                const double a = lp1.process (x), c = lp2.process (b[0]);
                if (i > N6 - (int) (2 * sr)) { si += a * a; so += c * c; }
            }
            chg[pass] = 10 * std::log10 (so / si);
        }
        printf ("7. bass hump: Focus 0 %+.1f dB, Focus 100 %+.1f dB\n", chg[0], chg[1]);
        CHECK (chg[0] < -3.0, "Focus 0 did not balance the hump"); CHECK (chg[1] > chg[0] + 2.0, "Focus 100 treated a broad hump like a spike");
    }

    // 8. three zones sum flat
    {
        auto d = make (with ({ { pSquash, 1 }, { pDynThresh, 0 } })); double worst = 0;
        for (double f : { 60.0, 100.0, 180.0, 250.0, 400.0, 1000.0, 2000.0, 2500.0, 3500.0, 8000.0, 16000.0 })
        {
            auto e = make (with ({ { pSquash, 1 }, { pDynThresh, 0 } }));
            auto r = run (*e, (int) (1.5 * sr), sine (f, 0.03)); const double g = gainDb (r, f, (int) sr, (int) (1.5 * sr));
            worst = std::max (worst, std::abs (g));
        }
        (void) d; printf ("8. zones summed: worst deviation %.2f dB\n", worst); CHECK (worst < 0.3, "crossover sum not flat (%.2f)", worst);
    }

    // 9. Squash alone: loud sine pressed down, quiet sine alone; zones act independently
    {
        auto p = with ({ { pSquash, 100 }, { pDynThresh, -20 } });
        auto dl = make (p), dq = make (p);
        auto rl = run (*dl, (int) (2 * sr), sine (1000, 0.5)), rq = run (*dq, (int) (2 * sr), sine (1000, 0.05));
        const double gl = gainDb (rl, 1000, (int) sr, (int) (2 * sr)), gq = gainDb (rq, 1000, (int) sr, (int) (2 * sr));
        auto dz = make (p);
        auto rz = run (*dz, (int) (2 * sr), [] (int i) { return 0.5 * std::sin (2 * M_PI * 100.0 * i / sr) + 0.02 * std::sin (2 * M_PI * 5000.0 * i / sr); });
        const double g100 = gainDb (rz, 100, (int) sr, (int) (2 * sr)), g5k = gainDb (rz, 5000, (int) sr, (int) (2 * sr));
        printf ("9. squash: loud %+.1f dB, quiet %+.1f dB; loud bass %+.1f dB with quiet 5 kHz %+.1f dB\n", gl, gq, g100, g5k);
        CHECK (gl < -6.0 && gl > -16.0, "loud sine reduction off (%.1f)", gl); CHECK (std::abs (gq) < 0.5, "quiet sine moved (%.1f)", gq);
        CHECK (g100 < -6.0, "bass not pressed"); CHECK (std::abs (g5k) < 0.7, "zones not independent (%.1f)", g5k);
    }

    // 10. Splash / Pool: a transient shaper that ignores steady tones
    {
        auto burst = [&] (Pink& pk) { return [&pk] (int i) { const int per = (int) (0.3 * sr); const double t = (i % per) / sr; return pk.next() * 1.2 * std::exp (-t / 0.03); }; };
        auto measure = [&] (std::vector<float> p)
        {
            auto d = make (p); Pink pk; auto r = run (*d, (int) (4 * sr), burst (pk));
            double a = 0, t = 0; int n = 0;
            for (int k = 4; k < 12; ++k) { const int s0 = (int) (k * 0.3 * sr) + LAT;
                a += rmsOf (r.L, s0, s0 + (int) (0.008 * sr)); t += rmsOf (r.L, s0 + (int) (0.06 * sr), s0 + (int) (0.11 * sr)); ++n; }
            return dbOf (a / t);
        };
        const double base = measure (neutral());
        const double sp = measure (with ({ { pSplash, 100 } })), sm = measure (with ({ { pSplash, -100 } }));
        const double pp = measure (with ({ { pPool, 100 } })), pm = measure (with ({ { pPool, -100 } }));
        auto ds = make (with ({ { pSplash, 100 }, { pPool, 100 } })); auto rs = run (*ds, (int) (2 * sr), sine (1000, 0.1));
        const double steady = gainDb (rs, 1000, (int) sr, (int) (2 * sr));
        printf ("10. attack/tail: base %.1f dB; Splash +%.1f, -%.1f; Pool +%.1f, -%.1f; steady tone %+.2f dB\n", base, sp, sm, pp, pm, steady);
        CHECK (sp > base + 2.0, "Splash up does not sharpen"); CHECK (sm < base - 2.0, "Splash down does not soften");
        CHECK (pp < base - 2.0, "Pool up does not lengthen"); CHECK (pm > base + 2.0, "Pool down does not tighten");
        CHECK (std::abs (steady) < 0.5, "steady tone moved (%.2f)", steady);
    }

    // 11. Hush: quiet debris drained, normal level untouched
    {
        auto quietNoise = [&] (double lvl) { auto d = make (with ({ { pHush, 100 } })); Pink pk; auto r = run (*d, (int) (3 * sr), [&] (int) { return pk.next() * lvl; });
            return dbOf (rmsOf (r.L, (int) (2 * sr), (int) (3 * sr)) / rmsOf (r.in, (int) (2 * sr), (int) (3 * sr))); };
        const double gq = quietNoise (0.0005), gl = quietNoise (0.1);
        printf ("11. hush: quiet %+.1f dB, loud %+.1f dB\n", gq, gl); CHECK (gq < -8.0, "quiet not drained"); CHECK (std::abs (gl) < 0.5, "loud moved");
    }

    // 12. Loudness: quiet pink gets much louder, peaks stay under the ceiling
    {
        auto d = make (with ({ { pLoudness, 100 } })); Pink pk; auto r = run (*d, N6, [&] (int) { return pk.next() * 0.1; });
        const double g = dbOf (rmsOf (r.L, last2, N6) / rmsOf (r.in, last2, N6));
        printf ("12. loudness 100: %+.1f dB rms, peak %.3f\n", g, r.peak); CHECK (g > 8.0, "not louder (%.1f)", g); CHECK (r.peak <= 1.0, "over the ceiling (%.3f)", r.peak);
    }

    // 13. Heat: three styles add harmonics without changing the level; Chalice adds even ones
    {
        auto harm = [&] (float heat, float style, double mult)
        {
            auto d = make (with ({ { pHeat, heat }, { pHeatStyle, style } })); auto r = run (*d, (int) (1.5 * sr), sine (440, 0.5));
            return dbOf (amp (r.L, 440 * mult, sr, (int) sr, (int) (1.5 * sr)) / amp (r.L, 440, sr, (int) sr, (int) (1.5 * sr)));
        };
        const double off3 = harm (0, 0, 3);
        printf ("13. heat off: 3rd %.0f dB\n", off3); CHECK (off3 < -80.0, "harmonics with heat off");
        double h2[3], h3[3];
        for (int st = 0; st < 3; ++st) { h2[st] = harm (100, (float) st, 2); h3[st] = harm (100, (float) st, 3); }
        printf ("13. heat 100 harmonics (2nd / 3rd): Ember %.0f / %.0f, Brand %.0f / %.0f, Chalice %.0f / %.0f dB\n", h2[0], h3[0], h2[1], h3[1], h2[2], h3[2]);
        CHECK (h3[0] > -30.0 && h3[1] > -30.0 && h3[2] > -30.0, "a style adds no grit");
        CHECK (h2[0] < -60.0 && h2[2] > h2[0] + 25.0, "Chalice has no even harmonics");
        // level: pink at about -15 dBFS rms
        for (int st = 0; st < 3; ++st)
        {
            Pink q; double s2 = 0; for (int i = 0; i < 100000; ++i) { const double v = q.next(); s2 += v * v; }
            const double sc = 0.178 / std::sqrt (s2 / 100000);
            auto d = make (with ({ { pHeat, 100 }, { pHeatStyle, (float) st } })); Pink pk; auto r = run (*d, N6, [&] (int) { return pk.next() * sc; });
            const double g = dbOf (rmsOf (r.L, last2, N6) / rmsOf (r.in, last2, N6));
            printf ("13. %s at Heat 100, -15 dBFS pink: level %+.1f dB\n", kHeatNames[st], g); CHECK (std::abs (g) < 1.0, "%s changes the level (%.1f)", kHeatNames[st], g);
        }
    }

    // 13b. Sizzle: harmonics only up top, the lows and the fundamental stay
    {
        auto two = [] (int i) { return 0.2 * std::sin (2 * M_PI * 5000.0 * i / sr) + 0.2 * std::sin (2 * M_PI * 500.0 * i / sr); };
        auto a = make (neutral()), b = make (with ({ { pSizzle, 100 } }));
        auto ra = run (*a, (int) (1.5 * sr), two), rb = run (*b, (int) (1.5 * sr), two);
        const int s0 = (int) sr, s1 = (int) (1.5 * sr);
        const double h15 = dbOf (amp (rb.L, 15000, sr, s0, s1)) - dbOf (amp (rb.L, 5000, sr, s0, s1));   // 3rd harmonic under the 5 kHz tone
        const double low = gainDb (rb, 500, s0, s1), mid = gainDb (rb, 5000, s0, s1);
        printf ("13b. sizzle 100: 15 kHz harmonic %.0f dB under the 5 kHz tone, 500 Hz %+.2f dB, 5 kHz %+.2f dB (off: %.0f dB)\n", h15, low, mid, dbOf (amp (ra.L, 15000, sr, s0, s1)) - dbOf (amp (ra.L, 5000, sr, s0, s1)));
        CHECK (h15 > -40.0, "no harmonics added"); CHECK (std::abs (low) < 0.3, "lows touched (%.2f)", low); CHECK (std::abs (mid) < 1.0, "fundamental moved (%.2f)", mid);
    }

    // 13c. the boost is capped: quiet pink with everything pushed up
    {
        Pink q; double s2 = 0; for (int i = 0; i < 100000; ++i) { const double v = q.next(); s2 += v * v; }
        const double sc = 0.003 / std::sqrt (s2 / 100000);       // about -50 dBFS rms
        double worst = -99;
        for (int combo = 0; combo < 3; ++combo)
        {
            auto p = with ({ { pLoudness, 100 }, { pHeat, 100 }, { pLow, 12 }, { pMid, 12 }, { pHigh, 12 }, { pSizzle, 100 }, { pStorm, combo == 2 ? 100.0f : 0.0f }, { pHeatStyle, (float) combo } });
            auto d = make (p); Pink pk; auto r = run (*d, N6, [&] (int) { return pk.next() * sc; });
            worst = std::max (worst, dbOf (rmsOf (r.L, last2, N6) / rmsOf (r.in, last2, N6)));
        }
        printf ("13c. everything pushed on -50 dBFS pink: %+.1f dB at most\n", worst); CHECK (worst < 30.0, "boost not capped (%.1f)", worst);   /* 2.11.0: Storm sloshes the curve by a few dB over a fully lifted one */
    }

    // 14. Liquids: the speed and bounce of the gain
    {
        double t90[kNumLiquids]; double over[kNumLiquids];
        for (int L = 0; L < kNumLiquids; ++L)
        {
            auto d = make (with ({ { pSquash, 100 }, { pDynThresh, -20 }, { pLiquid, (float) L } }));
            const int n = (int) (6 * sr); auto r = run (*d, n, [&] (int i) { return i < (int) (0.5 * sr) ? 0.0 : 0.5 * std::sin (2 * M_PI * 1000.0 * i / sr); });
            // gain in 1 ms steps after the onset
            const int w = (int) (sr * 0.001); std::vector<double> g;
            for (int s = (int) (0.5 * sr) + LAT; s + w < n; s += w) g.push_back (dbOf (rmsOf (r.L, s, s + w) / std::max (1e-9, rmsOf (r.in, s, s + w))));
            const double fin = g.back(), start = g[0];
            size_t k = 0; while (k < g.size() && std::abs (g[k] - start) < 0.9 * std::abs (fin - start)) ++k;   // first reaches 90% of the way
            t90[L] = (double) k; double mn = 99; for (size_t j = 0; j < g.size(); ++j) mn = std::min (mn, g[j]); over[L] = fin - mn;
        }
        printf ("14. gain reaches 90%% in ms (overshoot dB): "); for (int L = 0; L < kNumLiquids; ++L) printf ("%s %.0f (%.1f)  ", kLiquids[L].name, t90[L], over[L]); printf ("\n");
        CHECK (t90[3] < t90[0] && t90[0] < t90[1] && t90[1] < t90[2] && t90[2] < t90[6], "liquid speeds out of order");
    }

    // 15. Storm: a wilder, louder tank
    {
        double sd[2], lvl[2];
        for (int pass = 0; pass < 2; ++pass)
        {
            auto d = make (with ({ { pAmount, 10 }, { pStorm, pass ? 100.0f : 0.0f }, { pFocus, 40 } })); Pink pk; double b[8];
            std::vector<double> m; double sum = 0, n = 0, peak = 0;
            for (int i = 0; i < N6; ++i)
            {
                // a tone that hops every 0.4 s so the spectrum keeps changing
                const double f = 300.0 * std::pow(2.0, ((i / (int) (0.4 * sr)) * 5 % 7) * 0.5);
                const double x = pk.next() * 0.3 + 0.1 * std::sin (2 * M_PI * f * i / sr);
                d->process (x, x, b); peak = std::max (peak, std::abs (b[0]));
                if (i % 4800 == 0 && i > (int) sr) { Dsp::View v; d->fillView (v); for (int j = 0; j < Dsp::kN; ++j) { m.push_back (v.curveDb[j]); sum += v.curveDb[j]; ++n; } }
            }
            double mean = sum / n, var = 0; for (double v : m) var += (v - mean) * (v - mean);
            sd[pass] = std::sqrt (var / n); lvl[pass] = peak;
        }
        printf ("15. storm: curve spread %.2f dB -> %.2f dB, peak %.2f -> %.2f\n", sd[0], sd[1], lvl[0], lvl[1]);
        CHECK (sd[1] > sd[0] * 1.5, "storm not wilder"); CHECK (lvl[1] <= 1.0, "storm over ceiling");
    }

    // 15b. storm amount sweep (for tuning)
    for (int S : { 25, 50, 100 })
    {
        auto d = make (with ({ { pAmount, 10 }, { pStorm, (float) S }, { pFocus, 40 } })); Pink pk; double b[8], sum = 0, n = 0; std::vector<double> m;
        for (int i = 0; i < N6; ++i)
        {
            const double f = 300.0 * std::pow (2.0, ((i / (int) (0.4 * sr)) * 5 % 7) * 0.5);
            const double x = pk.next() * 0.3 + 0.1 * std::sin (2 * M_PI * f * i / sr); d->process (x, x, b);
            if (i % 4800 == 0 && i > (int) sr) { Dsp::View v; d->fillView (v); for (int j = 0; j < Dsp::kN; ++j) { m.push_back (v.curveDb[j]); sum += v.curveDb[j]; ++n; } }
        }
        double mean = sum / n, var = 0; for (double v : m) var += (v - mean) * (v - mean);
        printf ("15b. storm %d%%: curve spread %.2f dB\n", S, std::sqrt (var / n));
    }

    // 16. every preset x liquid, both band counts, three sample rates, nasty inputs
    {
        int n = 0;
        const std::vector<double> rates = full ? std::vector<double> { 44100.0, 48000.0, 96000.0 } : std::vector<double> { 48000.0 };
        for (double rate : rates)
            for (int bands = 0; bands < 2; ++bands)
                for (int L = 0; L < (full ? kNumLiquids : 1); ++L)
                    for (auto& pr : presets())
                    {
                        auto p = sk::presetValues (pr, kParams, kNumParams); p[pBands] = (float) bands; if (L % 2) p[pLiquid] = (float) L; if (L == 3) p[pStorm] = 100;
                        auto d = make (p, rate); Pink pk (9);
                        auto r = run (*d, (int) (0.5 * rate), [&] (int i) { return i == 100 ? 1.0 : pk.next(); });
                        auto r2 = run (*d, (int) (0.25 * rate), [] (int) { return 0.9; });
                        auto r3 = run (*d, (int) (0.25 * rate), [] (int i) { return (i & 1) ? 0.9 : -0.9; });
                        ++n; const double pkv = std::max ({ r.peak, r2.peak, r3.peak });
                        CHECK (! r.bad && ! r2.bad && ! r3.bad, "NaN: %s L%d %d bands @%g", pr.name, L, bands ? 64 : 32, rate);
                        CHECK (pkv < 3.0, "level: %s L%d %.1f", pr.name, L, pkv);
                    }
        printf ("16. %d render combinations finite and bounded (%s)\n", n, full ? "full" : "quick: 48 kHz, default liquid; --full for all");
    }

    // 17. repeats
    {
        auto p = with ({ { pFocus, 90 }, { pAmount, -60 }, { pSquash, 40 }, { pSplash, 30 }, { pHeat, 20 }, { pStorm, 40 } });
        auto d1 = make (p), d2 = make (p); Pink a (4), b (4);
        auto r1 = run (*d1, (int) (2 * sr), [&] (int i) { return a.next() * 0.4 + 0.05 * std::sin (i * 0.13); });
        auto r2 = run (*d2, (int) (2 * sr), [&] (int i) { return b.next() * 0.4 + 0.05 * std::sin (i * 0.13); });
        printf ("17. repeatable: %s\n", r1.L == r2.L ? "yes" : "NO"); CHECK (r1.L == r2.L, "not repeatable");
    }

    // 18. CPU
    for (int mode = 0; mode < 4; ++mode)
    {
        auto p = with ({ { pAmount, mode == 3 ? 0.0f : -50.0f }, { pBands, mode == 2 ? 1.0f : 0.0f } });
        if (mode == 3) p = with ({ { pSquash, 50 }, { pSplash, 30 }, { pLoudness, 30 }, { pHush, 20 }, { pHeat, 20 } }, p);   // dynamics only: the tone stays flat
        else if (mode) p = with ({ { pSquash, 50 }, { pSplash, 30 }, { pLoudness, 30 }, { pHush, 20 }, { pHeat, 20 }, { pStorm, 30 } }, p);
        auto d = make (p); Pink pk; double o[8];
        const int n = (int) (10 * sr); const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < n; ++i) d->process (pk.next(), pk.next(), o);
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        printf ("18. %s: %.2f%% of one core\n", mode == 0 ? "tone only, 32 bands" : mode == 1 ? "everything on, 32 bands" : mode == 2 ? "everything on, 64 bands" : "dynamics only, tone flat, 32 bands", 100.0 * s / 10.0);
    }

    printf (fails ? "\n%d FAILED\n" : "\nall passed\n", fails);
    return fails ? 1 : 0;
}
