// AUTO PLACE: the crossovers from a listened spectrum, on synthetic sounds (not heard)
#include "AnvilDsp.h"
#include <cstdio>
static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what); if (! ok) ++fails; }
using namespace anv;
struct Rng { unsigned s = 777; double next() { s = s * 1664525u + 1013904223u; return ((s >> 8) & 0xffff) / 32768.0 - 1.0; } };
// noise limited to [f1, f2] by a pair of filters, level in linear
static std::vector<double> band (double sr, double secs, double f1, double f2, double lvl, unsigned seed = 1)
{
    Rng r; r.s = seed; sk::Biquad hp[2], lp[2]; for (auto& h : hp) h.highpass (sr, f1); for (auto& l : lp) l.lowpass (sr, f2);
    std::vector<double> y ((size_t) (secs * sr));
    for (auto& v : y) { double x = r.next(); for (auto& h : hp) x = h.process (x); for (auto& l : lp) x = l.process (x); v = x * lvl; }
    return y;
}
static std::vector<double> sum (std::vector<double> a, const std::vector<double>& b) { for (size_t i = 0; i < a.size(); ++i) a[i] += b[i]; return a; }
static Dsp::Placement listen (const std::vector<double>& x, double sr, Dsp::View* vw = nullptr, int numIn = 2)
{
    float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
    Dsp d; d.prepare (sr); d.setParams (v); d.command (Dsp::cmdAnalyse);
    double o[8], in[8] = {};
    for (double s : x) { for (int c = 0; c < numIn; ++c) in[c] = s; d.processMulti (in, numIn, o); }
    Dsp::View w; d.fillView (w); if (vw) *vw = w;
    return Dsp::autoPlace (w.spec.data());
}
int main()
{
    const double sr = 48000.0;
    // 1. a full-range sound: the crossovers come out ordered, inside the dial ranges, and spread over the spectrum
    {
        std::vector<double> x (6 * (size_t) sr, 0.0);
        const auto lo = band (sr, 6, 40, 160, 0.4, 2), mid = band (sr, 6, 300, 1200, 0.3, 3), hi = band (sr, 6, 2500, 9000, 0.2, 4);
        for (size_t i = 0; i < x.size(); ++i) x[i] = lo[i] + mid[i] + hi[i];
        Dsp::View vw; const auto p = listen (x, sr, &vw);
        check (p.ok, "a full-range sound is placed");
        check (p.x[0] >= 40 && p.x[0] <= 400 && p.x[1] >= 200 && p.x[1] <= 3000 && p.x[2] >= 1500 && p.x[2] <= 12000, "crossovers stay inside the dial ranges");
        check (p.x[1] >= p.x[0] * 1.25 - 1 && p.x[2] >= p.x[1] * 1.25 - 1, "crossovers are in order, at least 1.25 apart");
        check (vw.anaSec > 5.5f && vw.analysing, "the view reports the seconds heard and that it is listening");
        std::printf ("     full-range -> %g %g %g Hz\n", p.x[0], p.x[1], p.x[2]);
    }
    // 2. a gap in the spectrum: the middle crossover falls in the gap (400 to 1500 Hz is empty)
    {
        const auto a = band (sr, 6, 60, 300, 0.4, 5), b = band (sr, 6, 2000, 7000, 0.3, 6);
        const auto p = listen (sum (a, b), sr);
        std::printf ("     gap 300..2000 -> %g %g %g Hz\n", p.x[0], p.x[1], p.x[2]);
        check (p.ok && p.x[1] > 280 && p.x[1] < 2300, "with a gap between 300 Hz and 2 kHz the middle split sits in it");
    }
    // 3. bass only: all three crossovers move down compared with a bright sound
    {
        const auto lowOnly = listen (band (sr, 6, 30, 250, 0.4, 7), sr), bright = listen (band (sr, 6, 1000, 12000, 0.4, 8), sr);
        std::printf ("     bass -> %g %g %g, bright -> %g %g %g\n", lowOnly.x[0], lowOnly.x[1], lowOnly.x[2], bright.x[0], bright.x[1], bright.x[2]);
        check (lowOnly.ok && bright.ok && lowOnly.x[0] <= bright.x[0] && lowOnly.x[1] < bright.x[1] && lowOnly.x[2] <= bright.x[2], "a bass sound is split lower than a bright one");
    }
    // 4. silence: nothing heard, no placement
    {
        std::vector<double> z (3 * (size_t) sr, 0.0); Dsp::View vw; const auto p = listen (z, sr, &vw);
        check (! p.ok && vw.anaSec < 0.01f, "silence is not listened to and gives no placement");
    }
    // 5. listening never changes the sound, and Stop stops it
    {
        const auto x = band (sr, 2, 50, 8000, 0.4, 9);
        float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pAtk1] = 40; v[pDrv2] = 30;
        Dsp a, b; a.prepare (sr); b.prepare (sr); a.setParams (v); b.setParams (v); b.command (Dsp::cmdAnalyse);
        bool same = true; double oa[8], ob[8], in[2];
        for (size_t i = 0; i < x.size(); ++i) { in[0] = in[1] = x[i]; a.processMulti (in, 2, oa); b.processMulti (in, 2, ob); for (int c = 0; c < 8; ++c) same = same && oa[c] == ob[c]; }
        check (same, "output is bit for bit the same while it listens");
        Dsp::View v1; b.fillView (v1); b.command (Dsp::cmdStopAnalyse);
        for (size_t i = 0; i < 24000; ++i) { in[0] = in[1] = x[i]; b.processMulti (in, 2, ob); }
        Dsp::View v2; b.fillView (v2);
        check (! v2.analysing && v2.anaSec == v1.anaSec, "Stop ends the listening and keeps what was heard");
    }
    // 6. 5.1 and mono hosts listen too, and other sample rates
    {
        const auto x = band (sr, 4, 50, 8000, 0.4, 10);
        check (listen (x, sr, nullptr, 6).ok && listen (x, sr, nullptr, 8).ok && listen (x, sr, nullptr, 1).ok, "mono, 5.1 and 7.1 listen");
        const auto x2 = band (96000.0, 4, 50, 8000, 0.4, 11);
        check (listen (x2, 96000.0).ok, "96 kHz listens");
    }
    // 7. the placement function alone: a flat spectrum cuts the range into quarters
    {
        float e[Dsp::kSpecN]; for (auto& v : e) v = 1.0f;
        const auto p = Dsp::autoPlace (e);
        std::printf ("     flat -> %g %g %g Hz\n", p.x[0], p.x[1], p.x[2]);
        check (p.ok && p.x[0] < p.x[1] && p.x[1] < p.x[2], "a flat spectrum gives ordered crossovers");
        float z[Dsp::kSpecN] = {}; check (! Dsp::autoPlace (z).ok, "an empty spectrum gives no placement");
    }
    std::printf (fails ? "%d FAILED\n" : "all passed\n", fails); return fails ? 1 : 0;
}
