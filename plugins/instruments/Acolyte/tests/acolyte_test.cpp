// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Acolyte/Source plugins/instruments/Acolyte/tests/acolyte_test.cpp -o /tmp/acolyte_test
#include "AcolyteDsp.h"
#include <cstdio>
#include <vector>
#include <cstdlib>

using namespace aco;
static int fails = 0;
#define CHECK(x, ...) do { if (! (x)) { ++fails; std::printf ("FAIL " __VA_ARGS__); std::printf ("\n"); } } while (0)

struct E { long long at; int s, a, b; };

// runs `secs` seconds in 256-sample blocks, then switches Play off and runs one more block
static std::vector<E> run (int style, double secs, unsigned seed, float space = 100, float len = 100, float vary = 30, int melody = 0)
{
    static Dsp d; d = Dsp();
    d.regenerate (seed); d.prepare (48000);
    float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
    v[pPlay] = 1; v[pStyle] = (float) style; v[pSpace] = space; v[pLength] = len; v[pVary] = vary; v[pMelody] = (float) melody;
    std::vector<E> out; long long t = 0;
    const int blocks = (int) (secs * 48000 / 256);
    for (int b = 0; b <= blocks; ++b)
    {
        if (b == blocks) v[pPlay] = 0;
        d.setParams (v);
        double o[8];
        for (int i = 0; i < 256; ++i) d.process (0.25, -0.5, o);
        CHECK (o[0] == 0.25 && o[1] == -0.5 && o[2] == 0, "audio not passed through");
        d.takeMidi ([&] (int at, int s, int a, int bb) { CHECK (at >= 0 && at < 256, "offset %d", at); out.push_back ({ t + at, s, a, bb }); });
        t += 256;
    }
    return out;
}

int main()
{
    for (int st = 0; st < kNumStyles; ++st)
        for (int variant = 0; variant < 3; ++variant)
        {
            const float space = variant == 1 ? 40.0f : 100.0f, len = variant == 1 ? 200.0f : 100.0f, vary = variant == 2 ? 100.0f : 30.0f;
            const auto a = run (st, 60, 7, space, len, vary), b = run (st, 60, 7, space, len, vary);
            int held[128] = {}, ons = 0, lo = 127, hi = 0, maxHeld = 0, n = 0, wheel = 0;
            for (const auto& e : a)
            {
                CHECK (e.a >= 0 && e.a < 128 && e.b >= 0 && e.b < 128, "%s: range", kStyleNames[st]);
                if (e.s == 0x90) { CHECK (! held[e.a], "%s: double on %d", kStyleNames[st], e.a); held[e.a] = 1; ++ons; ++n; lo = std::min (lo, e.a); hi = std::max (hi, e.a); CHECK (e.b >= 1, "vel 0"); }
                else if (e.s == 0x80) { CHECK (held[e.a], "%s: off without on %d", kStyleNames[st], e.a); held[e.a] = 0; --n; }
                else if (e.s == 0xb0) wheel = e.b;
                maxHeld = std::max (maxHeld, n);
            }
            CHECK (n == 0, "%s: %d keys left down after Play off", kStyleNames[st], n);
            CHECK (wheel == 0, "%s: wheel left up", kStyleNames[st]);
            CHECK (ons >= 4, "%s: only %d notes in 60 s", kStyleNames[st], ons);
            bool same = a.size() == b.size();
            for (size_t i = 0; same && i < a.size(); ++i) same = a[i].at == b[i].at && a[i].s == b[i].s && a[i].a == b[i].a && a[i].b == b[i].b;
            CHECK (same, "%s: the same seed did not repeat", kStyleNames[st]);
            if (variant == 0) std::printf ("%-17s %4d notes a minute, keys %3d..%3d, up to %d at once\n", kStyleNames[st], ons, lo, hi, maxHeld);
        }
    // every melody, and Cycle: keys struck once and all let go, no two choices of a style alike
    for (int st = 0; st < kNumStyles; ++st)
    {
        std::vector<std::vector<E>> all;
        for (int m = 0; m <= kMelodies; ++m)
        {
            const auto a = run (st, m == kMelodies ? 200 : 60, 7, 100, 100, 30, m);
            int held[128] = {}, n = 0, ons = 0;
            for (const auto& e : a)
                if (e.s == 0x90) { CHECK (! held[e.a], "%s %d: double", kStyleNames[st], m); held[e.a] = 1; ++n; ++ons; CHECK (e.a >= 24 && e.a <= 100, "%s %d: key %d", kStyleNames[st], m, e.a); }
                else if (e.s == 0x80) { CHECK (held[e.a], "%s %d: off alone", kStyleNames[st], m); held[e.a] = 0; --n; }
            CHECK (n == 0 && ons >= 6, "%s melody %d: %d down, %d notes", kStyleNames[st], m, n, ons);
            for (const auto& o : all)
            {
                bool same = o.size() == a.size();
                for (size_t i = 0; same && i < a.size(); ++i) same = o[i].at == a[i].at && o[i].a == a[i].a;
                CHECK (! same, "%s: choice %d repeats another", kStyleNames[st], m);
            }
            all.push_back (a);
        }
    }
    // Follow Host: Pads, Basses and Keys start on the host's bar lines, also from mid-bar and after a loop
    for (int st : { (int) sPads, (int) sBasses, (int) sKeys })
    {
        Dsp d; d.prepare (48000.0); d.regenerate (7);
        float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
        v[pStyle] = (float) st; v[pPlay] = 1; v[pFollow] = 1; v[pVary] = 0;
        const double bpm = 120.0, inc = bpm / 60.0 / 48000.0;
        double ppq = 1.5; long long t = 0; std::vector<std::pair<double, int>> ons;   // where in the song each note starts
        size_t moved = 0;
        for (int blk = 0; blk < 4000; ++blk)
        {
            if (blk == 2000) { ppq = 10.75; moved = ons.size(); }   // a locate, mid-bar
            d.setTransport (bpm, ppq, true); d.setParams (v);
            double o[8]; for (int i = 0; i < 256; ++i) d.process (0, 0, o);
            d.takeMidi ([&] (int at, int s, int a, int) { if (s == 0x90) ons.push_back ({ ppq + at * inc, a }); });
            ppq += 256 * inc; t += 256;
        }
        const double first = ons.empty() ? -1.0 : ons.front().first, again = moved < ons.size() ? ons[moved].first : -1.0;
        CHECK (first > 3.9 && first < 4.1, "%s: started mid-bar, the first note is at beat %g, not the next bar line", kStyleNames[st], first);
        CHECK (again > 11.9 && again < 12.1, "%s: after a locate the first note is at beat %g, not the next bar line", kStyleNames[st], again);
    }
    std::printf (fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
