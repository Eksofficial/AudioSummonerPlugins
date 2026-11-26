// Clicks: a parameter jump (host automation, a stepped lane, a preset) must not make a click in the output.
// For each case a steady sine runs, one parameter changes at about 0.6 s (at a peak of the sine), and the largest sample-to-sample step in the first 0.15 s after
// the change (the output is delayed by the limiter's look-ahead, so the window starts there) is compared with the largest step the
// steady signal makes before and after (its own slope at the old and the new level). `ratio` = that excursion / that steady step.
//   g++ -std=c++17 -O2 -Wall -Wextra -I Common/Source/SummonerKit -I plugins/alternative/Vessel/Source plugins/alternative/Vessel/tests/t_click.cpp -o t_click
#include "VesselDsp.h"
#include <cstdio>
#include <vector>
using namespace vsl;
static int fails = 0;

struct Case
{
    const char* name; double freq, amp;
    std::vector<std::pair<int, float>> before, after;
    double limit;   // largest ratio allowed
};

static std::vector<float> make (const std::vector<std::pair<int, float>>& kv)
{
    std::vector<float> p ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
    p[(size_t) pAmount] = 0;
    for (auto& k : kv) p[(size_t) k.first] = k.second;
    return p;
}

int main()
{
    const double sr = 48000; const int n = (int) (1.6 * sr);
    const std::vector<Case> cases = {
        { "Output 0 -> +12 dB",          100,  0.2, { { pOutput, 0 } },  { { pOutput, 12 } }, 1.5 },
        { "Output 0 -> -24 dB",          100,  0.5, { { pOutput, 0 } },  { { pOutput, -24 } }, 1.5 },
        { "Mix 100 -> 0 (Heat 80)",      100,  0.5, { { pHeat, 80 }, { pMix, 100 } }, { { pHeat, 80 }, { pMix, 0 } }, 1.5 },
        { "Hear Change off -> on",       100,  0.3, { { pAmount, -100 }, { pFocus, 100 }, { pSpeed, 100 }, { pSquash, 60 }, { pDynThresh, -30 } },
                                                    { { pAmount, -100 }, { pFocus, 100 }, { pSpeed, 100 }, { pSquash, 60 }, { pDynThresh, -30 }, { pListen, 1 } }, 1.5 },
        { "Zone 1|2 100 -> 900 Hz",      1000, 0.3, { { pSquash, 100 }, { pDynThresh, -40 }, { pCross1, 100 } }, { { pSquash, 100 }, { pDynThresh, -40 }, { pCross1, 900 } }, 1.5 },
        { "Zone 2|3 1500 -> 8000 Hz",    3000, 0.3, { { pSquash, 100 }, { pDynThresh, -40 }, { pCross2, 1500 } }, { { pSquash, 100 }, { pDynThresh, -40 }, { pCross2, 8000 } }, 1.5 },
        { "Bands 32 -> 64 (tone active)", 200, 0.3, { { pAmount, -100 }, { pFocus, 100 }, { pSpeed, 100 }, { pRange, 18 } }, { { pAmount, -100 }, { pFocus, 100 }, { pSpeed, 100 }, { pRange, 18 }, { pBands, 1 } }, 2.0 },
        { "Ceiling -0.3 -> -12 dB",      100,  0.9, { { pCeiling, -0.3f } }, { { pCeiling, -12 } }, 2.0 },
        { "Liquid Font -> Quicksilver",  1000, 0.3, { { pSquash, 100 }, { pDynThresh, -30 }, { pLiquid, 0 } }, { { pSquash, 100 }, { pDynThresh, -30 }, { pLiquid, 3 } }, 2.0 },
        { "Heat style Ember -> Brand",   1000, 0.5, { { pHeat, 100 }, { pHeatStyle, 0 } }, { { pHeat, 100 }, { pHeatStyle, 1 } }, 1.5 },
        { "Heat style Brand -> Chalice", 1000, 0.5, { { pHeat, 100 }, { pHeatStyle, 1 } }, { { pHeat, 100 }, { pHeatStyle, 2 } }, 1.5 },
    };
    for (const auto& c : cases)
    {
        // the change comes at a peak of the sine (a gain jump at a zero crossing makes no step, whatever the jump)
        const int at = (int) std::lround (0.6 * sr + sr / (4.0 * c.freq));
        const auto a = make (c.before), b = make (c.after);
        Dsp d; d.prepare (sr); d.setParams (a.data());
        std::vector<double> y ((size_t) n); double o[sk::MaxOut];
        for (int i = 0; i < n; ++i)
        {
            if (i == at) d.setParams (b.data());
            const double x = c.amp * std::sin (2 * M_PI * c.freq * i / sr);
            d.process (x, x, o); y[(size_t) i] = o[0];
        }
        const int lat = d.getLatencySamples();
        auto maxStep = [&] (int s0, int s1) { double m = 0; for (int i = std::max (1, s0); i < s1; ++i) m = std::max (m, std::abs (y[(size_t) i] - y[(size_t) i - 1])); return m; };
        const double steadyBefore = maxStep (at - (int) (0.2 * sr), at), steadyAfter = maxStep (n - (int) (0.2 * sr), n);
        const double ref = std::max (steadyBefore, steadyAfter), exc = maxStep (at, at + lat + (int) (0.15 * sr));
        const double ratio = exc / std::max (ref, 1e-9);
        const bool ok = ratio <= c.limit;
        if (! ok) ++fails;
        printf ("%-32s steady step %.4f (before %.4f, after %.4f), excursion %.4f, ratio %5.2f (limit %.1f) %s\n", c.name, ref, steadyBefore, steadyAfter, exc, ratio, c.limit, ok ? "ok" : "FAIL");
    }
    printf (fails ? "\n%d FAILED\n" : "\nall passed\n", fails);
    return fails ? 1 : 0;
}
