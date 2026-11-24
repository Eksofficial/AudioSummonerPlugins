// Offline test for HollowDsp.h (no JUCE).
// g++ -std=c++17 -O2 -I plugins/standalones/Hollow/Source -I Common/Source/SummonerKit plugins/standalones/Hollow/tests/hollow_test.cpp -o /tmp/hollow_test && /tmp/hollow_test
#include "HollowDsp.h"

#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <random>
#include <vector>

using namespace hollow;
using Buf = std::vector<std::vector<float>>;

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("  FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static const int kSpkCh[7] = { 0, 1, 2, 4, 5, 6, 7 };
using Gen = std::function<void (int64_t, float&, float&)>;

static Buf render (Engine& e, int n, const Gen& gen, int block = 512,
                   const std::function<void (int64_t)>& perBlock = nullptr, std::mt19937* blockRng = nullptr, bool mono = false)
{
    Buf out (8, std::vector<float> ((size_t) n, 0.f));
    std::vector<float> l ((size_t) block), r ((size_t) block);
    int64_t pos = 0;
    while (pos < n)
    {
        int b = block;
        if (blockRng) b = 1 + (int) ((*blockRng)() % (unsigned) block);
        b = (int) std::min<int64_t> (b, n - pos);
        if (perBlock) perBlock (pos);
        for (int i = 0; i < b; ++i) gen (pos + i, l[(size_t) i], r[(size_t) i]);
        float* o[8];
        for (int c = 0; c < 8; ++c) o[c] = out[(size_t) c].data() + pos;
        e.process (l.data(), mono ? nullptr : r.data(), o, b);
        pos += b;
    }
    return out;
}

static Gen impulse() { return [] (int64_t i, float& l, float& r) { l = r = (i == 0) ? 1.f : 0.f; }; }
static Gen noise (unsigned seed, int64_t len = INT64_MAX)
{
    auto rng = std::make_shared<std::mt19937> (seed);
    return [rng, len] (int64_t i, float& l, float& r)
    {
        std::uniform_real_distribution<float> u (-0.5f, 0.5f);
        l = u (*rng); r = u (*rng);
        if (i >= len) l = r = 0.f;
    };
}

// Measurement band filters: cascades of Butterworth (Q 0.707) biquads, steep
// enough (8th order) that a slower neighbouring band cannot leak into the fit.
//   fc 125  -> low band:  LP 160 Hz x4 + HP 40 Hz x1
//   fc 1000 -> mid band:  HP 700 Hz x4 + LP 1400 Hz x4
//   fc 8000 -> high band: HP 6 kHz x4 + LP 12 kHz x1
//   other fc -> octave band-pass (2 x RBJ BPF, Q 1.41), used for spectra only
struct Bq { double b0, b1, b2, a1, a2, s1 = 0, s2 = 0;
    double run (double x) { const double y = b0 * x + s1; s1 = b1 * x - a1 * y + s2; s2 = b2 * x - a2 * y; return y; } };
static Bq mkBq (int type, double fc, double sr, double Q = 0.70710678)
{
    const double w = 2 * M_PI * fc / sr, c = std::cos (w), al = std::sin (w) / (2 * Q), a0 = 1 + al;
    Bq q;
    if (type == 0) { q.b0 = (1 - c) / 2 / a0; q.b1 = (1 - c) / a0; q.b2 = q.b0; }
    else if (type == 1) { q.b0 = (1 + c) / 2 / a0; q.b1 = -(1 + c) / a0; q.b2 = q.b0; }
    else { q.b0 = al / a0; q.b1 = 0; q.b2 = -al / a0; }
    q.a1 = -2 * c / a0; q.a2 = (1 - al) / a0;
    return q;
}
struct Bp
{
    std::vector<Bq> st;
    Bp (double fc, double sr)
    {
        auto add = [&] (int t, double f, int n, double Q = 0.70710678) { for (int i = 0; i < n; ++i) st.push_back (mkBq (t, f, sr, Q)); };
        if (fc == 125.0)       { add (0, 160, 4); add (1, 40, 1); }
        else if (fc == 1000.0) { add (1, 700, 4); add (0, 1400, 4); }
        else if (fc == 8000.0) { add (1, 6000, 4); add (0, 12000, 1); }
        else add (2, fc, 2, 1.414);
    }
    double run (double x) { for (auto& q : st) x = q.run (x); return x; }
};

// energy envelope (sum over the 7 speakers), optional band filter
static std::vector<double> energy (const Buf& o, double sr, double fc)
{
    const size_t n = o[0].size();
    std::vector<double> e (n, 0.0);
    for (int c : kSpkCh)
    {
        Bp f (fc > 0 ? fc : 1000, sr);
        for (size_t i = 0; i < n; ++i)
        {
            const double x = fc > 0 ? f.run (o[(size_t) c][i]) : o[(size_t) c][i];
            e[i] += x * x;
        }
    }
    return e;
}
static std::vector<double> schroederDb (const std::vector<double>& e)
{
    std::vector<double> d (e.size());
    double acc = 0;
    for (size_t i = e.size(); i-- > 0;) { acc += e[i]; d[i] = acc; }
    const double t = d[0] > 0 ? d[0] : 1;
    for (auto& x : d) x = 10 * std::log10 (std::max (x / t, 1e-30));
    return d;
}
// least-squares slope (dB/s) of the EDC between hi and lo dB
static double slope (const std::vector<double>& d, double sr, double hi, double lo, int minN = 10)
{
    double sx = 0, sy = 0, sxx = 0, sxy = 0; int n = 0;
    for (size_t i = 0; i < d.size(); ++i)
        if (d[i] <= hi && d[i] >= lo)
        {
            const double x = i / sr;
            sx += x; sy += d[i]; sxx += x * x; sxy += x * d[i]; ++n;
        }
    if (n < minN) return 0;
    return (n * sxy - sx * sy) / (n * sxx - sx * sx);
}
static double rt60 (const std::vector<double>& d, double sr) { const double s = slope (d, sr, -5, -35); return s < 0 ? -60.0 / s : 0; }

static bool finiteNoDenormal (const Buf& o, int& bad)
{
    bad = 0;
    for (auto& ch : o) for (float x : ch) if (! std::isfinite (x) || (x != 0.f && std::fabs (x) < FLT_MIN)) ++bad;
    return bad == 0;
}
static double chEnergy (const Buf& o, int c, size_t from = 0)
{
    double s = 0;
    for (size_t i = from; i < o[(size_t) c].size(); ++i) s += (double) o[(size_t) c][i] * o[(size_t) c][i];
    return s;
}
static bool identical (const Buf& a, const Buf& b)
{
    for (int c = 0; c < 8; ++c) if (std::memcmp (a[(size_t) c].data(), b[(size_t) c].data(), a[(size_t) c].size() * sizeof (float)) != 0) return false;
    return true;
}
static double maxStep (const Buf& o, size_t from)
{
    double m = 0;
    for (int c : kSpkCh) for (size_t i = from + 1; i < o[(size_t) c].size(); ++i) m = std::max (m, (double) std::fabs (o[(size_t) c][i] - o[(size_t) c][i - 1]));
    return m;
}

namespace R = sk::room;
struct NamedRoom { const char* name; Params p; };
static std::vector<NamedRoom> rooms()
{
    std::vector<NamedRoom> v;
    Params p;
    p.axisAmount = 0.f; p.onsetMs = 20.f; p.preDelayMs = 0.f;
    // closet: 1.5 x 1.2 x 2.4 (min dim 2 -> use size 0.6 on 2.5 x 2 x 4)
    p.roomW = 2.5f; p.roomD = 2.0f; p.roomH = 4.0f; p.sizeScale = 0.6f;
    for (int& m : p.material) m = R::MatPlaster;
    p.material[R::Floor] = R::MatWood; p.material[R::Ceiling] = R::MatPlaster;
    v.push_back ({ "closet", p });
    p.roomW = 10; p.roomD = 8; p.roomH = 3.5f; p.sizeScale = 1;
    for (int& m : p.material) m = R::MatWood;
    p.material[R::Floor] = R::MatFlagstone; p.material[R::West] = R::MatPlaster;
    v.push_back ({ "tavern", p });
    p.roomW = 25; p.roomD = 15; p.roomH = 10;
    for (int& m : p.material) m = R::MatStone;
    p.material[R::Floor] = R::MatFlagstone; p.material[R::Ceiling] = R::MatWood;
    v.push_back ({ "stone hall", p });
    p.roomW = 30; p.roomD = 60; p.roomH = 28; p.sizeScale = 1.3f;
    for (int& m : p.material) m = R::MatVaultedStone;
    p.material[R::Floor] = R::MatFlagstone; p.material[R::West] = R::MatGlass;
    v.push_back ({ "cathedral", p });
    return v;
}

int main (int argc, char** argv)
{
    auto want = [&] (const char* k) { return argc < 2 || std::strstr (argv[1], k) != nullptr; };
    std::printf ("Hollow engine test\n");
    const double sr = 48000.0;
    const double bandHz[3] = { 125.0, 1000.0, 8000.0 };
    const char* bandName[3] = { "low", "mid", "high" };
    const int kBi[3] = { 0, 3, 6 };   // the seven-band prediction at 125 Hz, 1 kHz and 8 kHz

    //---------------------------------------------------------------- RT60
    if (want ("RT60"))
    {
        std::printf ("\n[RT60: measured (Schroeder T30) vs predicted, 48 kHz]\n");
        double worstErr = 0;
        for (auto& nr : rooms())
        {
            Engine e; e.prepare (sr, 512); e.setParams (nr.p); e.reset();
            View v; e.fillView (v);
            const double maxRt = std::max ({ v.rt7[0], v.rt7[3], v.rt7[6] });
            const int n = (int) (sr * std::max (1.0, maxRt * 1.6));
            Buf o = render (e, n, impulse());
            std::printf ("  %-10s V=%.0f m3 mfp=%.2f m:", nr.name, v.volume, v.meanFreePath);
            for (int b = 0; b < 3; ++b)
            {
                const double m = rt60 (schroederDb (energy (o, sr, bandHz[b])), sr);
                const double err = (m - v.rt7[kBi[b]]) / v.rt7[kBi[b]];
                worstErr = std::max (worstErr, std::fabs (err));
                std::printf ("  %s %.2f/%.2f s (%+.0f%%)", bandName[b], m, v.rt7[kBi[b]], 100 * err);
                CHECK (std::fabs (err) < 0.30, "%s %s RT %.3f vs %.3f", nr.name, bandName[b], m, v.rt7[kBi[b]]);
            }
            std::printf ("\n");
        }
        std::printf ("  worst |error| %.1f %%\n", 100 * worstErr);
        for (double rate : { 44100.0, 96000.0 })
            for (int ri : { 0, 1, 3 })
            {
                auto nr = rooms()[(size_t) ri];
                Engine e; e.prepare (rate, 512); e.setParams (nr.p); e.reset();
                View v; e.fillView (v);
                const double maxRt = std::max ({ v.rt7[0], v.rt7[3], v.rt7[6] });
                Buf o = render (e, (int) (rate * std::max (1.0, maxRt * 1.6)), impulse());
                std::printf ("  %-10s %.1f kHz:", nr.name, rate / 1000);
                for (int b = 0; b < 3; ++b)
                {
                    const double m = rt60 (schroederDb (energy (o, rate, bandHz[b])), rate);
                    const double err = (m - v.rt7[kBi[b]]) / v.rt7[kBi[b]];
                    std::printf ("  %s %.2f/%.2f s (%+.0f%%)", bandName[b], m, v.rt7[kBi[b]], 100 * err);
                    CHECK (std::fabs (err) < 0.30, "%s %.0f %s RT %.3f vs %.3f", nr.name, rate, bandName[b], m, v.rt7[kBi[b]]);
                }
                std::printf ("\n");
            }
    }

    //---------------------------------------------------------------- coupled rooms
    if (want ("coupled"))
    {
        std::printf ("\n[Coupled chamber]\n");
        {
            auto run = [&] (float door, double& early, double& late, View& v)
            {
                Params p = rooms()[1].p;   // tavern
                p.chamberOn = 1; p.chamberSize = 4.f; p.chamberMaterial = R::MatStone; p.doorway = door;
                Engine e; e.prepare (sr, 512); e.setParams (p); e.reset();
                e.fillView (v);
                Buf o = render (e, (int) (sr * 14), impulse());
                auto d = schroederDb (energy (o, sr, 1000));
                early = -60.0 / slope (d, sr, -3, -15);
                late  = -60.0 / slope (d, sr, -35, -55);
                // modelled EDC slopes from the View
                double ve = 0, vl = 0;
                {
                    std::vector<double> vd (v.edc, v.edc + kEdcPoints);
                    const double vsr = (kEdcPoints - 1) / v.edcSeconds;
                    ve = -60.0 / slope (vd, vsr, -3, -15, 3);
                    vl = -60.0 / slope (vd, vsr, -35, -55, 3);
                }
                std::printf ("  doorway %.1f: main RT %.2f s, chamber RT %.2f s, door %.1f m2 | measured early T %.2f s, late T %.2f s, ratio %.2f | View EDC early %.2f late %.2f\n",
                             door, v.rt60[1], v.rtChamber, v.doorArea, early, late, late / early, ve, vl);
            };
            double e1, l1, e0, l0; View v;
            run (1.f, e1, l1, v);
            CHECK (l1 / e1 > 2.0, "double slope ratio %.2f", l1 / e1);
            run (0.f, e0, l0, v);
            CHECK (l0 / e0 < 1.35, "doorway 0 single slope ratio %.2f", l0 / e0);
            run (0.4f, e0, l0, v);
        }
    }

    //---------------------------------------------------------------- openness
    if (want ("openness"))
    {
        std::printf ("\n[Openness]\n");
        {
            double rtMeas[2], rtPred[2], extE[3];
            for (int k = 0; k < 2; ++k)
            {
                Params p = rooms()[1].p; p.openness = (float) k; p.outsideLevelDb = -60.f;
                Engine e; e.prepare (sr, 512); e.setParams (p); e.reset();
                View v; e.fillView (v);
                Buf o = render (e, (int) (sr * 3), impulse());
                rtMeas[k] = rt60 (schroederDb (energy (o, sr, 1000)), sr); rtPred[k] = v.rt7[3];
                std::printf ("  openness %d: open area %.1f m2, main mid RT measured %.2f s, predicted %.2f s\n", k, v.openArea, rtMeas[k], rtPred[k]);
            }
            CHECK (rtMeas[1] < 0.75 * rtMeas[0], "openness shortens RT");
            CHECK (std::fabs (rtMeas[1] - rtPred[1]) / rtPred[1] < 0.30, "open RT matches model");
            const float opens[3] = { 0.f, 0.25f, 1.f };
            for (int k = 0; k < 3; ++k)
            {
                Params p = rooms()[1].p; p.openness = opens[k]; p.tailLevelDb = -60.f; p.outsideType = OutsideCourtyard;
                Engine e; e.prepare (sr, 512); e.setParams (p); e.reset();
                Buf o = render (e, (int) (sr * 4), impulse());
                extE[k] = 0; for (int c : kSpkCh) extE[k] += chEnergy (o, c);
                View v; e.fillView (v);
                std::printf ("  exterior only, openness %.2f: energy %.3g (%.1f dB), View exteriorDb %.1f, rtExterior %.2f\n",
                             opens[k], extE[k], 10 * std::log10 (std::max (extE[k], 1e-30)), v.exteriorDb, v.rtExterior);
            }
            CHECK (extE[0] == 0.0 && extE[2] > extE[1] && extE[1] > 0.0, "exterior rises with openness");
            for (int t = 0; t < kNumOutsideTypes; ++t)
            {
                Params p = rooms()[1].p; p.openness = 1; p.tailLevelDb = -60.f; p.outsideType = t;
                Engine e; e.prepare (sr, 512); e.setParams (p); e.reset();
                Buf o = render (e, (int) (sr * 9), impulse());
                View v; e.fillView (v);
                const double m = rt60 (schroederDb (energy (o, sr, 1000)), sr);
                double en = 0; for (int c : kSpkCh) en += chEnergy (o, c);
                std::printf ("  outside %-9s: RT measured %.2f s (type %.2f), energy %.1f dB\n", Engine::outsideTypeName (t), m, v.rtExterior, 10 * std::log10 (en));
                CHECK (std::fabs (m - v.rtExterior) / v.rtExterior < 0.2, "outside RT %s", Engine::outsideTypeName (t));
            }
            // fast automation click test: 220 Hz sine in, openness toggled every 50 ms, openSpeed 0.05 s
            auto sine = [] (int64_t i, float& l, float& r) { l = r = 0.5f * (float) std::sin (2 * M_PI * 220.0 * i / 48000.0); };
            double stat = 0;
            for (int k = 0; k < 2; ++k)
            {
                Params p = rooms()[1].p; p.openness = (float) k; p.openSpeed = 0.05f;
                Engine e; e.prepare (sr, 512); e.setParams (p); e.reset();
                Buf o = render (e, (int) (sr * 3), sine);
                stat = std::max (stat, maxStep (o, (size_t) sr));
            }
            Params p = rooms()[1].p; p.openSpeed = 0.05f;
            Engine e; e.prepare (sr, 512); e.setParams (p); e.reset();
            Buf o = render (e, (int) (sr * 3), sine, 256, [&] (int64_t pos) { p.openness = ((pos / 2400) & 1) ? 1.f : 0.f; e.setParams (p); });
            const double aut = maxStep (o, (size_t) sr);
            std::printf ("  click test (sine 220 Hz): max sample step static %.4f, automated %.4f (x%.2f)\n", stat, aut, aut / stat);
            CHECK (aut < 1.25 * stat, "openness automation step %.4f vs %.4f", aut, stat);
            // every other parameter: toggled every 100 ms vs the static renders at both values
            const char* nm[] = { "material", "axisAmount", "occupancy", "tailLevel", "onset", "chamberOn", "preDelay", "size", "outsideType", "stereoIn", "decayMult" };
            for (int w = 0; w < 11; ++w)
            {
                auto setp = [&] (Params& q, int ph)
                {
                    q.outsideLevelDb = 0; q.openness = w == 8 ? 0.7f : 0.f; q.doorway = 1;
                    switch (w)
                    {
                        case 0: q.material[0] = (ph & 1) ? R::MatCarpet : R::MatMetal; q.material[3] = (ph & 1) ? R::MatTapestry : R::MatStone; break;
                        case 1: q.axisAmount = (ph & 1) ? 1.f : 0.f; break;
                        case 2: q.occupancy = (ph & 1) ? 1.f : 0.f; break;
                        case 3: q.tailLevelDb = (ph & 1) ? -6.f : 0.f; break;
                        case 4: q.onsetMs = (ph & 1) ? 300.f : 0.f; break;
                        case 5: q.chamberOn = ph & 1; break;
                        case 6: q.preDelayMs = (ph & 1) ? 200.f : 0.f; break;
                        case 7: q.sizeScale = (ph & 1) ? 2.f : 1.f; break;
                        case 8: q.outsideType = (ph & 1) ? OutsideCanyon : OutsideForest; break;
                        case 9: q.stereoIn = ph & 1; break;
                        case 10: q.lowDecayMult = (ph & 1) ? 4.f : 0.25f; q.highDecayMult = (ph & 1) ? 0.25f : 4.f; break;
                    }
                };
                double st2 = 0;
                for (int ph = 0; ph < 2; ++ph)
                {
                    Params q = rooms()[1].p; setp (q, ph);
                    Engine es; es.prepare (sr, 512); es.setParams (q); es.reset();
                    Buf os = render (es, (int) (sr * 3), sine);
                    st2 = std::max (st2, maxStep (os, (size_t) sr));
                }
                Params q = rooms()[1].p; setp (q, 0);
                Engine e2; e2.prepare (sr, 512); e2.setParams (q); e2.reset();
                Buf o2 = render (e2, (int) (sr * 3), sine, 256, [&] (int64_t pos) { setp (q, (int) (pos / 4800)); e2.setParams (q); });
                const double aut2 = maxStep (o2, (size_t) sr);
                std::printf ("  click test %-11s toggled every 100 ms: max step %.4f, static %.4f (x%.2f)\n", nm[w], aut2, st2, aut2 / st2);
                CHECK (aut2 < 1.8 * st2, "parameter jump %s step x%.2f", nm[w], aut2 / st2);
            }
        }
    }

    //---------------------------------------------------------------- anisotropy
    if (want ("anisotropy"))
    {
        std::printf ("\n[Anisotropy: tail energy front/back (C,Lsr,Rsr) vs left/right (Ls,Rs)]\n");
        {
            const float dims[2][3] = { { 3, 3, 3 }, { 3, 30, 3 } };
            double ratio[2][2], late[2][2];
            for (int r = 0; r < 2; ++r)
                for (int a = 0; a < 2; ++a)
                {
                    Params p; p.roomW = dims[r][0]; p.roomD = dims[r][1]; p.roomH = dims[r][2]; p.axisAmount = (float) a;
                    for (int& m : p.material) m = sk::room::MatStone;   // (1.6: the default plaster now rings less; these are tail-balance cases, so the walls stay reflective)
                    Engine e; e.prepare (sr, 512); e.setParams (p); e.reset();
                    View v; e.fillView (v);
                    Buf o = render (e, (int) (sr * 4), noise (5, (int64_t) sr));
                    double E[8], L[8]; for (int c = 0; c < 8; ++c) { E[c] = chEnergy (o, c); L[c] = chEnergy (o, c, (size_t) (1.5 * sr)); }
                    const double fb = (E[2] + E[6] + E[7]) / 3, lr = (E[4] + E[5]) / 2;
                    ratio[r][a] = 10 * std::log10 (fb / lr);
                    late[r][a] = 10 * std::log10 ((L[2] + L[6] + L[7]) / 3 / ((L[4] + L[5]) / 2));
                    std::printf ("  %2.0fx%2.0fx%2.0f axis %d: FB/LR total %+.1f dB, late tail (>0.5 s after input) %+.1f dB | rtAxis x %.2f y %.2f z %.2f | axisWeight %.2f %.2f %.2f | ch dB L %.1f R %.1f C %.1f Ls %.1f Rs %.1f Lsr %.1f Rsr %.1f\n",
                                 dims[r][0], dims[r][1], dims[r][2], a, ratio[r][a], late[r][a], v.rtAxis[0], v.rtAxis[1], v.rtAxis[2],
                                 v.axisWeight[0], v.axisWeight[1], v.axisWeight[2],
                                 10 * std::log10 (E[0]), 10 * std::log10 (E[1]), 10 * std::log10 (E[2]), 10 * std::log10 (E[4]),
                                 10 * std::log10 (E[5]), 10 * std::log10 (E[6]), 10 * std::log10 (E[7]));
                }
            CHECK (std::fabs (ratio[0][0]) < 1.0 && std::fabs (ratio[0][1]) < 1.5 && std::fabs (ratio[1][0]) < 1.0, "isotropic cases near 0 dB");
            CHECK (std::fabs (late[0][0]) < 2.5 && std::fabs (late[1][0]) < 2.5, "isotropic late tails near 0 dB");
            CHECK (ratio[1][1] > 1.2 && late[1][1] > 6.5, "corridor rings front/back: %.1f / %.1f dB", ratio[1][1], late[1][1]);
            Params p; p.roomW = 30; p.roomD = 3; p.roomH = 3; p.axisAmount = 1;
            Engine e; e.prepare (sr, 512); e.setParams (p); e.reset();
            Buf o = render (e, (int) (sr * 4), noise (5, (int64_t) sr));
            const double fb = (chEnergy (o, 2) + chEnergy (o, 6) + chEnergy (o, 7)) / 3, lr = (chEnergy (o, 4) + chEnergy (o, 5)) / 2;
            const size_t lt = (size_t) (1.5 * sr);
            const double fbL = (chEnergy (o, 2, lt) + chEnergy (o, 6, lt) + chEnergy (o, 7, lt)) / 3, lrL = (chEnergy (o, 4, lt) + chEnergy (o, 5, lt)) / 2;
            std::printf ("  30x 3x 3 axis 1: FB/LR total %+.1f dB, late tail %+.1f dB\n", 10 * std::log10 (fb / lr), 10 * std::log10 (fbL / lrL));
            CHECK (10 * std::log10 (fb / lr) < -1.5 && 10 * std::log10 (fbL / lrL) < -5.0, "wide room rings left/right");
        }
    }

    //---------------------------------------------------------------- occupancy
    if (want ("occupancy"))
    {
        std::printf ("\n[Occupancy]\n");
        {
            double m[2][3]; View vv[2];
            for (int k = 0; k < 2; ++k)
            {
                Params p = rooms()[2].p; p.occupancy = (float) k;   // stone hall
                Engine e; e.prepare (sr, 512); e.setParams (p); e.reset();
                e.fillView (vv[k]);
                Buf o = render (e, (int) (sr * 6), impulse());
                for (int b = 0; b < 3; ++b) m[k][b] = rt60 (schroederDb (energy (o, sr, bandHz[b])), sr);
                std::printf ("  occupancy %d: measured %.2f / %.2f / %.2f s, predicted %.2f / %.2f / %.2f s\n",
                             k, m[k][0], m[k][1], m[k][2], vv[k].rt60[0], vv[k].rt60[1], vv[k].rt60[2]);
            }
            for (int b = 0; b < 3; ++b)
            {
                CHECK (m[1][b] < m[0][b] && vv[1].rt60[b] < vv[0].rt60[b], "occupancy lowers %s", bandName[b]);
                CHECK (std::fabs (m[1][b] - vv[1].rt7[kBi[b]]) / vv[1].rt7[kBi[b]] < 0.30, "occupied RT %s", bandName[b]);
            }
        }
    }

    //---------------------------------------------------------------- decorrelation
    if (want ("decorrelation"))
    {
        std::printf ("\n[Decorrelation / spectral match]\n");
        for (float amt : { 0.f, 0.5f })
        {
            Params p = rooms()[1].p; p.axisAmount = amt;
            Engine e; e.prepare (sr, 512); e.setParams (p); e.reset();
            Buf o = render (e, (int) (sr * 6), noise (11));
            const size_t from = (size_t) sr;
            double maxRho = 0;
            for (int a = 0; a < 7; ++a)
                for (int b = a + 1; b < 7; ++b)
                {
                    double sab = 0, saa = 0, sbb = 0;
                    for (size_t i = from; i < o[0].size(); ++i)
                    {
                        const double x = o[(size_t) kSpkCh[a]][i], y = o[(size_t) kSpkCh[b]][i];
                        sab += x * y; saa += x * x; sbb += y * y;
                    }
                    maxRho = std::max (maxRho, std::fabs (sab / std::sqrt (saa * sbb)));
                }
            // octave bands 63 .. 8k, each channel's shape relative to the mean shape
            const double oct[8] = { 63, 125, 250, 500, 1000, 2000, 4000, 8000 };
            double band[7][8], tot[7];
            for (int s = 0; s < 7; ++s)
            {
                tot[s] = 0;
                for (int k = 0; k < 8; ++k)
                {
                    Bp f (oct[k], sr); double en = 0;
                    for (size_t i = from; i < o[0].size(); ++i) { const double x = f.run (o[(size_t) kSpkCh[s]][i]); en += x * x; }
                    band[s][k] = en; tot[s] += en;
                }
            }
            double worst = 0;
            for (int k = 0; k < 8; ++k)
            {
                double mean = 0;
                for (int s = 0; s < 7; ++s) mean += band[s][k] / tot[s] / 7;
                for (int s = 0; s < 7; ++s) worst = std::max (worst, std::fabs (10 * std::log10 (band[s][k] / tot[s] / mean)));
            }
            std::printf ("  axisAmount %.1f: max inter-channel |correlation| %.3f, octave-band spectral deviation max %.2f dB\n", amt, maxRho, worst);
            CHECK (maxRho < 0.2, "correlation %.3f", maxRho);
            // at axisAmount > 0 the channels differ by design (each axis has its own band RTs)
            if (amt == 0.f) CHECK (worst < 3.0, "spectral match %.2f dB", worst);
        }
    }

    //---------------------------------------------------------------- robustness
    if (want ("robustness"))
    {
        std::printf ("\n[NaN / denormal / jumps]\n");
        {
            int totalBad = 0;
            for (double rate : { 44100.0, 48000.0, 96000.0 })
            {
                for (int m = 0; m < R::kNumMaterials; ++m)
                {
                    Params p; for (int& x : p.material) x = m; p.chamberOn = 1; p.chamberMaterial = m; p.openness = 0.5f;
                    Engine e; e.prepare (rate, 512); e.setParams (p); e.reset();
                    Buf o = render (e, (int) (rate * 1.5), noise (m, (int64_t) (rate * 0.3)));
                    int bad; finiteNoDenormal (o, bad); totalBad += bad;
                }
                Engine e; e.prepare (rate, 512);
                std::mt19937 rng (99);
                std::uniform_real_distribution<float> u (0.f, 1.f);
                Params p;
                Buf o = render (e, (int) (rate * 12), noise (3, (int64_t) (rate * 10)), 512, [&] (int64_t)
                {
                    if (rng() % 4) return;
                    p.roomW = 2 + 58 * u (rng); p.roomD = 2 + 58 * u (rng); p.roomH = 2 + 28 * u (rng);
                    p.sizeScale = 0.25f + 3.75f * u (rng); p.seed = (int) (rng() % 5);
                    for (int& x : p.material) x = (int) (rng() % 12);
                    p.occupancy = u (rng); p.openness = u (rng); p.openSpeed = 0.05f + u (rng);
                    p.outsideType = (int) (rng() % 4); p.outsideLevelDb = -60 + 72 * u (rng);
                    p.chamberOn = (int) (rng() % 2); p.chamberSize = 0.05f + 3.95f * u (rng); p.chamberMaterial = (int) (rng() % 12);
                    p.chamberDecay = 0.25f + 3.75f * u (rng); p.doorway = u (rng); p.chamberLevelDb = -60 + 72 * u (rng);
                    p.axisAmount = u (rng); p.lowDecayMult = 0.25f + 3.75f * u (rng); p.highDecayMult = 0.25f + 3.75f * u (rng);
                    p.preDelayMs = 500 * u (rng); p.onsetMs = 300 * u (rng); p.stereoIn = (int) (rng() % 2);
                    p.tailLevelDb = -60 + 72 * u (rng); p.lfeSend = u (rng); p.trimDb = -24 + 36 * u (rng);
                    if (rng() % 10 == 0) p.roomW = NAN;
                    e.setParams (p);
                }, &rng);
                int bad; finiteNoDenormal (o, bad); totalBad += bad;
                float pk = 0; for (auto& ch : o) for (float x : ch) pk = std::max (pk, std::fabs (x));
                std::printf ("  %.1f kHz: random jumps peak %.2f, bad samples %d\n", rate / 1000, pk, bad);
                CHECK (pk < 50.f, "random jump peak %.2f", pk);
            }
            CHECK (totalBad == 0, "NaN/denormal samples: %d", totalBad);
            // hostile input
            Engine e; e.prepare (sr, 512); e.setParams (Params{}); e.reset();
            Buf o = render (e, 48000, [] (int64_t i, float& l, float& r) { l = (i % 100 == 0) ? NAN : (i % 101 == 0 ? INFINITY : 0.1f); r = l; });
            int bad; finiteNoDenormal (o, bad);
            CHECK (bad == 0, "NaN/inf input gives finite output (%d bad)", bad);
        }
    }

    //---------------------------------------------------------------- determinism
    if (want ("determinism"))
    {
        std::printf ("\n[Determinism]\n");
        {
            Params p = rooms()[1].p; p.chamberOn = 1; p.doorway = 0.6f; p.openness = 0.5f; p.stereoIn = 1; p.lfeSend = 0.5f; p.axisAmount = 0.7f;
            auto mk = [&] (int seed, int block, bool rnd)
            {
                Params q = p; q.seed = seed;
                Engine e; e.prepare (sr, 512); e.setParams (q); e.reset();
                std::mt19937 rng (17);
                return render (e, (int) (sr * 2), noise (4, (int64_t) (sr * 0.5)), block, nullptr, rnd ? &rng : nullptr);
            };
            Buf a = mk (7, 512, false), b = mk (7, 512, false), c = mk (8, 512, false), d = mk (7, 333, true), f = mk (7, 1, false);
            CHECK (identical (a, b), "same seed bit-identical");
            CHECK (! identical (a, c), "different seed differs");
            CHECK (identical (a, d), "random block sizes bit-identical");
            CHECK (identical (a, f), "block size 1 bit-identical");
            Engine e; e.prepare (sr, 512); Params q = p; q.seed = 7; e.setParams (q); e.reset();
            Buf r1 = render (e, (int) (sr * 2), noise (4, (int64_t) (sr * 0.5)));
            e.reset();
            Buf r2 = render (e, (int) (sr * 2), noise (4, (int64_t) (sr * 0.5)));
            CHECK (identical (r1, r2) && identical (r1, a), "reset repeatable");
            std::printf ("  same seed identical %d, different seed differs %d, block-size independent %d/%d, reset repeatable %d\n",
                         identical (a, b), ! identical (a, c), identical (a, d), identical (a, f), identical (r1, r2));
        }
    }

    //---------------------------------------------------------------- silence
    if (want ("silence"))
    {
        std::printf ("\n[Silence]\n");
        {
            Params p = rooms()[3].p; p.chamberOn = 1; p.openness = 1; p.lfeSend = 1;
            Engine e; e.prepare (sr, 512); e.setParams (p); e.reset();
            Buf o = render (e, (int) (sr * 2), [] (int64_t, float& l, float& r) { l = r = 0.f; });
            bool zero = true; for (auto& ch : o) for (float x : ch) zero &= x == 0.f;
            CHECK (zero, "silence in = exact zero out");
            Params q = rooms()[1].p; q.chamberOn = 1; q.doorway = 1; q.openness = 1;
            Engine e2; e2.prepare (sr, 512); e2.setParams (q); e2.reset();
            Buf o2 = render (e2, (int) (sr * 45), noise (2, (int64_t) (sr * 0.5)));
            int64_t lastNz = -1;
            for (auto& ch : o2) for (size_t i = 0; i < ch.size(); ++i) if (ch[i] != 0.f) lastNz = std::max<int64_t> (lastNz, (int64_t) i);
            std::printf ("  silence from reset: exact zero %d; after a 0.5 s burst the output is exactly zero from %.2f s\n", zero, lastNz / sr);
            // (1.14.3: less modulation, so the extreme stone-and-chamber room rings about 1.5 s longer to -60 dB; ordinary rooms are unchanged) (the 125 Hz band decays as slowly as the table says, so a stone room with a coupled chamber is below -120 dB after 40 s and exactly zero a little later)
            double lateMax = 0; for (auto& ch : o2) for (size_t i = (size_t) (sr * 40); i < ch.size(); ++i) lateMax = std::max (lateMax, (double) std::fabs (ch[i]));
            CHECK (lastNz > 0 && (lastNz < (int64_t) (sr * 44) || lateMax < 1.0e-4), "tail reaches exact zero (or under -80 dB after 40 s)");
        }
    }

    //---------------------------------------------------------------- CPU
    if (want ("CPU"))
    {
        std::printf ("\n[CPU]\n");
        {
            Params p = rooms()[2].p; p.chamberOn = 1; p.doorway = 0.7f; p.openness = 0.6f; p.stereoIn = 1; p.lfeSend = 0.3f; p.onsetMs = 40;
            for (int pass = 0; pass < 2; ++pass)
            {
                if (pass == 1) p.onsetMs = 300;
                Engine e; e.prepare (sr, 512); e.setParams (p); e.reset();
                const int n = (int) (sr * 10);
                std::vector<float> l (512), r (512);
                std::vector<std::vector<float>> o (8, std::vector<float> (512));
                float* op[8]; for (int c = 0; c < 8; ++c) op[c] = o[(size_t) c].data();
                std::mt19937 rng (1); std::uniform_real_distribution<float> u (-0.5f, 0.5f);
                double secs = 0;
                for (int pos = 0; pos < n; pos += 512)
                {
                    for (int i = 0; i < 512; ++i) { l[(size_t) i] = u (rng); r[(size_t) i] = u (rng); }
                    const auto t0 = std::chrono::steady_clock::now();
                    e.process (l.data(), r.data(), op, 512);
                    secs += std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
                }
                const double pct = 100.0 * secs / 10.0;
                std::printf ("  48 kHz, 16 + 8 chamber + 8 exterior lines, stereo in, onset %d ms: %.2f %% of one core\n", (int) p.onsetMs, pct);
                CHECK (pct < 8.0, "CPU %.2f %%", pct);
            }
        }
    }

    std::printf (failures == 0 ? "\nALL PASSED\n" : "\n%d FAILURES\n", failures);
    return failures == 0 ? 0 : 1;
}
