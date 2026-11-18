// Barrier Body offline test: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips2/Farcall/Source plugins/cantrips2/Farcall/tests/t_fcl_body.cpp
// Every barrier vs Open at the same settings: loudness within -3..+1 dB, 60-250 Hz not reduced (>= -1 dB), highs (>4 kHz) reduced, NaN-free, ceiling respected.
#include <memory>
#include "FarcallDsp.h"
#include <cstdio>
#include <vector>
struct Meas { double rms = 0, lo = 0, hi = 0, pk = 0; bool nan = false; };
static Meas run (const std::vector<float>& p, bool programme)
{
    const double sr = 48000;
    auto d = std::make_unique<fcl::Dsp>(); d->prepare (sr); d->setOutput (sk::OutMode::stereo, 0); d->setParams (p.data());
    sk::Rng r; r.seed (7);
    sk::Biquad hp1, hp2, lp1, lp2, hh1, hh2; hp1.highpass (sr, 60, 0.7071); hp2 = hp1; lp1.lowpass (sr, 250, 0.7071); lp2 = lp1; hh1.highpass (sr, 4000, 0.7071); hh2 = hh1;
    double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0, lps = 0;   // pink (Paul Kellet), then a 1 kHz one-pole: flat per octave to 1 kHz, -3 dB/oct above
    Meas m; double o[8]; int n = 0; const int lat = d->getLatencySamples();
    for (int i = 0; i < (int) (4 * sr); ++i)
    {
        double w = r.bip(), x = w;
        if (programme)
        {
            b0 = 0.99886 * b0 + w * 0.0555179; b1 = 0.99332 * b1 + w * 0.0750759; b2 = 0.96900 * b2 + w * 0.1538520; b3 = 0.86650 * b3 + w * 0.3104856;
            b4 = 0.55000 * b4 + w * 0.5329522; b5 = -0.7616 * b5 - w * 0.0168980;
            const double pk = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362; b6 = w * 0.115926;
            lps += (pk * 0.25 - lps) * 0.12; x = lps * 0.8;
        }
        x *= 0.35;
        d->process (x, x, o);
        if (i < lat || i < (int) (1.5 * sr)) continue;
        if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) m.nan = true;
        const double s = 0.5 * (o[0] + o[1]);
        m.rms += s * s; ++n; m.pk = std::max (m.pk, std::max (std::abs (o[0]), std::abs (o[1])));
        const double l = lp2.process (lp1.process (hp2.process (hp1.process (s)))), h = hh2.process (hh1.process (s));
        m.lo += l * l; m.hi += h * h;
    }
    m.rms /= n; m.lo /= n; m.hi /= n; return m;
}
static double db (double a, double b) { return 10.0 * std::log10 (std::max (1e-20, a) / std::max (1e-20, b)); }
int main()
{
    struct Cfg { const char* name; int dist, range, space, room, air, amount; };
    const Cfg cfgs[] = { { "near", 8, 30, 3, 40, 30, 70 }, { "mid", 30, 150, 0, 35, 50, 70 }, { "far", 80, 500, 2, 60, 50, 100 }, { "thick", 20, 60, 3, 40, 40, 100 }, { "thin", 25, 100, 1, 35, 50, 25 } };
    int bad = 0; double worstLo = 99, worstDn = 0, worstUp = -99;
        for (int prog = 1; prog >= 0; --prog)
    for (const auto& c : cfgs)
    {
        auto mk = [&] (int bar, float body)
        {
            std::vector<float> p (fcl::kNumParams); for (int i = 0; i < fcl::kNumParams; ++i) p[(size_t) i] = fcl::kParams[i].def; p[fcl::pMakeup] = 0;
            p[fcl::pDistance] = (float) c.dist; p[fcl::pRange] = (float) c.range; p[fcl::pSpace] = (float) c.space; p[fcl::pRoom] = (float) c.room; p[fcl::pAir] = (float) c.air;
            p[fcl::pAmount] = (float) c.amount; p[fcl::pBarrier] = (float) bar; p[fcl::pBody] = body; return p;
        };
        const Meas open = run (mk (0, 60), prog);
        for (int bar = 1; bar <= 5; ++bar)
        {
            const Meas old = run (mk (bar, 0), prog), nw = run (mk (bar, 60), prog);
            const double dOld = db (old.rms, open.rms) / 1.0, dNew = db (nw.rms, open.rms);
            const double loOld = db (old.lo, open.lo), loNew = db (nw.lo, open.lo), hiNew = db (nw.hi, open.hi), hiOld = db (old.hi, open.hi);
            const bool ceil = nw.pk <= std::pow (10.0, -1.0 / 20.0) * 1.02;
            const bool okLevel = dNew >= -3.0 && dNew <= 1.0, okLo = loNew >= -1.0, okHi = hiNew < -0.5, ok = okLevel && okLo && okHi && ceil && ! nw.nan && ! old.nan;
            if (prog) { worstLo = std::min (worstLo, loNew); worstDn = std::min (worstDn, dNew); worstUp = std::max (worstUp, dNew); }
            printf ("%s %-5s %-6s level %+6.1f -> %+5.1f dB | 60-250 Hz %+6.1f -> %+5.1f | >4k %+6.1f -> %+6.1f | pk %.2f %s\n", prog ? "prog" : "white", c.name, fcl::kBarriers[bar],
                    10 * std::log10 (old.rms / open.rms), dNew, loOld, loNew, hiOld, hiNew, nw.pk, prog ? (ok ? "ok" : "FAIL") : (ok ? "ok" : "(info)"));
            if (prog && ! ok) ++bad;
        }
    }
    // every factory preset that uses a barrier, against the same preset with Open
    int pn = 0; double pMin = 99, pMax = -99, pLo = 99;
    for (const auto& pr : fcl::presets())
    {
        std::vector<float> p (fcl::kNumParams); for (int i = 0; i < fcl::kNumParams; ++i) p[(size_t) i] = fcl::kParams[i].def; p[fcl::pMakeup] = 0;
        for (auto& kv : pr.values) p[(size_t) kv.first] = kv.second;
        if (p[fcl::pBarrier] < 0.5f || p[fcl::pHaunt] > 0.5f) continue;   // haunted presets add the haunt engine: covered by t_fcl_haunt
        auto q = p; q[fcl::pBarrier] = 0;
        const Meas o = run (q, 1), b = run (p, 1);
        const double dl = db (b.rms, o.rms), lo = db (b.lo, o.lo), hi = db (b.hi, o.hi);
        const bool ok = dl >= -3.0 && dl <= 1.0 && lo >= -1.0 && hi < -0.5 && ! b.nan && b.pk <= 0.9 * 1.02;
        printf ("preset %-20s level %+5.1f dB | 60-250 Hz %+5.1f | >4k %+6.1f %s\n", pr.name, dl, lo, hi, ok ? "ok" : "FAIL");
        pMin = std::min (pMin, dl); pMax = std::max (pMax, dl); pLo = std::min (pLo, lo); ++pn; if (! ok) ++bad;
    }
    printf ("presets with a barrier (%d): level %+.1f..%+.1f dB, low band worst %+.1f dB\n", pn, pMin, pMax, pLo);
    printf ("programme noise: level worst %+.1f..%+.1f dB, low band worst %+.1f dB\n%s\n", worstDn, worstUp, worstLo, bad ? "FAIL" : "all ok");
    return bad;
}
