// Regression tests for the 1.17.1 engine audit fixes (synthetic signals only; quick: a few seconds).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Atlas/Source plugins/alternative/Atlas/tests/atlas_regress.cpp -o /tmp/atlas_regress && /tmp/atlas_regress
#include "audit_common.h"
static const double SR = 48000.0;

// the largest second difference after an event at 1.0 s, against that of a pure tone of the louder state
static double clickRatio (const std::function<void (Scene&)>& setup, const std::function<void (Scene&)>& ev)
{
    Scene sc; sc.only (0); sc.room (0, 10, 10, 8, 6, 3, 2, 5, 1); sc.room (1, 18, 10, 8, 6, 3, 2, 5, 1); sc.door (0, 18, 13.f, 1.0f, 100.f); sc.src (0, 23, 13.f, 1.5f); sc.lis (14, 13.f);
    sc.set (pCeiling, 0); sc.set (pReverb, -12); sc.set (pKeepLevel, 0); setup (sc);
    Dsp d; d.prepare (SR);
    const auto o = run (d, sc, SR, (long long) (SR * 1.6), 1, sineIn (400, 0.2, SR), sk::OutMode::stereo, [&] (long long i, Scene& s) { if (i == (long long) (SR * 1.0) / 256 * 256) ev (s); });
    double evm = 0, lv = 0;
    for (size_t i = (size_t) (1.0 * SR); i < (size_t) (1.3 * SR); ++i) for (int c = 0; c < 2; ++c) evm = std::max (evm, std::abs (o.y[i][(size_t) c] - 2 * o.y[i - 1][(size_t) c] + o.y[i - 2][(size_t) c]));
    for (size_t i = (size_t) (0.7 * SR); i < o.y.size(); ++i) lv = std::max (lv, std::abs (o.y[i][0]) + std::abs (o.y[i][1]));
    return evm / (lv * std::pow (2 * M_PI * 400 / SR, 2) * 1.2 + 1e-9);
}

int main()
{
    // 1. no zipper when the delay has to move far at once
    {
        const double a = clickRatio ([] (Scene& s) { s.set (pDoppler, 0); }, [] (Scene& s) { s.set (pDoppler, 1); });
        const double b = clickRatio ([] (Scene&) {}, [] (Scene& s) { s.lis (13.f, 13.f); });
        const double c = clickRatio ([] (Scene&) {}, [] (Scene& s) { s.lis (20.f, 13.f); });
        const double e = clickRatio ([] (Scene&) {}, [] (Scene& s) { s.src (0, 20.f, 13.f, 1.5f); });
        std::printf ("click ratio (second difference against a pure tone; 1 is clean): Doppler on %.1f, listener 1 m %.1f, listener into the other room %.1f, source 3 m %.1f\n", a, b, c, e);
        CHECK (a < 6.0, "Doppler switched on: %.1f", a); CHECK (b < 6.0, "1 m jump: %.1f", b); CHECK (c < 6.0, "room jump: %.1f", c); CHECK (e < 6.0, "source jump: %.1f", e);
    }
    // 2. the Doppler of an ordinary walk (and 100 m/s) is untouched by the rate limit
    {
        for (double v : { 3.0, 100.0 })
        {
            const double T = 4.0, y0 = 250.0, y1 = y0 - v * T;
            Scene sc; sc.noRooms(); sc.only (0); sc.dry(); sc.set (pRolloff, 0); sc.set (pMaxDist, 500); sc.set (pPathOn, 1); sc.set (pPathCount, 2); sc.set (pPathLoop, loopOnce);
            sc.set (pWay (0, 0), 100); sc.set (pWay (0, 1), (float) y0); sc.set (pWay (0, 2), 0); sc.set (pWay (1, 0), 100); sc.set (pWay (1, 1), (float) y1); sc.set (pWay (1, 2), (float) T); sc.src (0, 100, -100, 1.7f); sc.set (pLisZ, 1.7f);
            Dsp d; d.prepare (SR); const auto o = run (d, sc, SR, (long long) (SR * 4.0), 1, sineIn (1000, 0.1, SR));
            std::vector<double> zc; double prev = 0; for (long long i = (long long) (1.2 * SR); i < (long long) (3.2 * SR); ++i) { const double x = o.y[(size_t) i][0] + o.y[(size_t) i][1]; if (prev <= 0 && x > 0) zc.push_back ((double) i - x / (x - prev)); prev = x; }
            const double f = (double) (zc.size() - 1) * SR / (zc.back() - zc.front()), ex = 1000.0 * (1.0 + v / 343.0);
            CHECK (std::abs (f - ex) < 1.0, "Doppler at %.0f m/s: %.2f Hz against %.2f", v, f, ex);
        }
    }
    // 3. reset() brings back the head and the walk: after a walking run the output equals a fresh instance's, up to Hollow's own tail
    {
        Scene sc; sc.apply (presets()[2].values); sc.set (pKeepLevel, 1); sc.set (pReverb, -36);
        Out ref; { Dsp d; d.prepare (SR); ref = run (d, sc, SR, 24000, 2, noiseIn (0.1, 1.0, SR)); }
        Dsp d; d.prepare (SR); run (d, sc, SR, 40000, 2, noiseIn (0.1, 1.0, SR, 7)); d.reset();
        const auto o = run (d, sc, SR, 24000, 2, noiseIn (0.1, 1.0, SR));
        double e = 0, s = 0; for (size_t i = 0; i < o.y.size(); ++i) for (int c = 0; c < 2; ++c) { e += std::pow (o.y[i][(size_t) c] - ref.y[i][(size_t) c], 2); s += ref.y[i][(size_t) c] * ref.y[i][(size_t) c]; }
        std::printf ("reset against fresh: %.1f dB under the signal\n", 10 * std::log10 (e / s + 1e-30));
        CHECK (10 * std::log10 (e / s + 1e-30) < -35.0, "reset keeps the heading or the walk");
    }
    // 4. a NaN or infinite parameter does not poison the engine, and a restart cleans up
    {
        Scene sc; sc.apply (presets()[2].values); Dsp d; d.prepare (SR);
        Scene bad = sc; bad.set (pFace, NAN); bad.set (pLisX, INFINITY); bad.set (pSource (0, sfX), -INFINITY); bad.set (pRoom (0, rfW), NAN);
        auto o = run (d, bad, SR, 9600, 2, noiseIn (0.1, 1.0, SR)); CHECK (finite (o), "NaN parameters reached the output");
        o = run (d, sc, SR, 24000, 2, noiseIn (0.1, 1.0, SR)); CHECK (finite (o), "the engine did not recover");
        double p = 0; for (size_t i = 12000; i < o.y.size(); ++i) p += o.y[i][0] * o.y[i][0] + o.y[i][1] * o.y[i][1]; CHECK (p > 0, "silent after a NaN parameter");
        Dsp::View vw {}; d.fillView (vw); CHECK (std::isfinite (vw.heading) && std::isfinite (vw.lisX), "the view is not finite");
    }
    std::printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}
