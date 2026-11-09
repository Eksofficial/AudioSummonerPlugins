#pragma once

// Alembic DSP: liquid and fire made of many small events.
//
//   Water  - every bubble is a decaying sine with an upward pitch glide (the
//            Minnaert resonance: radius sets pitch, size sets decay), with a
//            tiny splash tick. Drip: single drops. Brook: hundreds of small
//            bubbles, trickles and a thin moving body. Pour: a filling vessel
//            whose air column shortens, so its resonance climbs. Splash: an
//            impact thump, a body of spray, an entrained bubble and scattering
//            droplets. Boil: slow big blubs and bursts, simmer to rolling boil.
//   Fire   - every pop is an impulse (or a few micro-clicks, or a short spit)
//            through its own little resonators; most are faint, a few loud,
//            and they come in clusters. Campfire: pops over a flickering low
//            roar and a hiss. Torch: flutter and whoosh. Blaze: heavy roar and
//            many pops. Embers: sparse ticks and sighs.
//   Quench - hot metal into water: dunk, steam whoosh, a sizzle of tiny ticks
//            and hiss that fades.
//   Element - morphs a source into its counterpart in the other element.
//   Your recording (memory slot 0): its grains replace the small contacts.
//
// Everything random comes from the Seed parameter, so a seed and a set of
// settings always give the same sound (export variation N uses seed + N - 1).

#include "SkDsp.h"
#include "SkSpatial.h"
#include "AlembicParams.h"
#include <array>
#include <vector>

namespace alb
{
    constexpr int NL = 8;      // pan lanes
    constexpr int kCtl = 32;   // control rate: every 32 samples

    // The user's recording, seen by the layers.
    struct RecBank
    {
        const float* a = nullptr;
        int len = 0, nGood = 0;
        double norm = 1.0;
        const int* good = nullptr;
        inline double smp (double pos) const
        {
            if (len <= 0 || pos < 0.0 || pos >= len - 1) return 0.0;
            const int i = (int) pos;
            const double f = pos - i;
            return a[i] + (a[i + 1] - a[i]) * f;
        }
    };

    // Smoothed controls shared by the layers.
    struct Ctx
    {
        double sr = 48000.0, I = 0.6, D = 1.0, S = 0.0, B = 0.0, F = 0.45, W = 0.3;
        double act = 1.0, recMix = 0.0, width = 0.7;
    };

    inline double g3 (sk::Rng& r) { return (r.uni() + r.uni() + r.uni() - 1.5) * 2.0; }   // about N(0,1)

    // A resonator whose impulse response peaks at 'peak'.
    inline void setRes (sk::Resonator& r, double sr, double hz, double decayS, double peak)
    {
        const double rr = std::exp (-6.9078 / (std::max (decayS, 0.001) * sr));
        const double sw = std::sin (sk::twoPi * sk::clampd (hz, 20.0, sr * 0.45) / sr);   // a low resonance rings up to g / sin(w)
        r.set (sr, hz, decayS, peak * sw / (2.0 * (1.0 - rr)));
    }

    //==========================================================================
    class Layer
    {
    public:
        static constexpr int NB = 160, NP = 128, NW = 24, NR = 64;
        enum Bed { kRL = 0, kRM, kHS, kFL, kBD, kNumBeds };

        int src = -1;
        std::array<double, NL> lane {};
        double nL = 0, nR = 0, wL = 0, wR = 0;
        std::array<sk::Pan, NL> lanePan {};
        sk::Pan narrowL, narrowR, wideL, wideR;
        // for the picture and the tests
        int cBub = 0, cBig = 0, cPop = 0, cSnap = 0, cSplash = 0, cDunk = 0;
        double flame = 0, steam = 0;

        void prepare (double sampleRate, sk::Rng* r, const RecBank* rb)
        {
            sr = sampleRate; isr = 1.0 / sr; rng = r; rec = rb;
            for (auto* d : { &d1, &d2, &d3 }) d->set (sr, 1.0);
            d1.set (sr, 0.9); d2.set (sr, 0.16); d3.set (sr, 2.4);
            setSource (-1);
        }

        void setSource (int s)
        {
            src = s;
            for (auto& b : bub) b.on = false;
            for (auto& p : pop) p.on = false;
            for (auto& w : wsh) w.on = false;
            for (auto& r : rv) r.on = false;
            nBub = nPop = nWsh = nRec = 0;
            for (auto& b : bp) b.reset();
            for (auto& r : pourRes) r.reset();
            for (int k = 0; k < kNumBeds; ++k) cur[k] = tg[k] = 0.0;
            pinkA.b0 = pinkA.b1 = pinkA.b2 = 0; pinkB = pinkA;
            for (auto& t : tm) t = 0.05 + (rng ? rng->uni() * 0.4 : 0.1);
            z = 0; pourT = 0; stream = 0; lfo[0] = lfo[1] = lfo[2] = 0.0;
            flame = steam = 0;
        }

        static bool isFire (int s) { return s >= srcCrackle && s <= srcEmbers; }

        void updatePans (const sk::Spatial& sp, double width)
        {
            const bool fire = isFire (src);
            for (int l = 0; l < NL; ++l)
            {
                const double spread = -1.0 + 2.0 * l / (NL - 1);
                const double az = fire ? spread * (0.12 + 0.62 * width) : spread * (0.35 + 2.5 * width);
                const double pan = sk::clampd (fire ? spread * width * 0.55 : spread * width, -1.0, 1.0);
                sp.placePan (lanePan[(size_t) l], az, 0.0, pan);
            }
            const double na = 0.12 + 0.35 * width;
            sp.place (narrowL, -na, 0.0, 1.0, 0.3);
            sp.place (narrowR, na, 0.0, 0.3, 1.0);
            sp.bed (wideL, -1, 1.0, 0.0);
            sp.bed (wideR, 1, 0.0, 1.0);
        }

        bool busy() const
        {
            if (nBub > 0 || nPop > 0 || nWsh > 0 || nRec > 0) return true;
            for (int k = 0; k < kNumBeds; ++k) if (cur[k] > 1.0e-3 || tg[k] > 1.0e-3) return true;
            return z > 2.0e-3 || stream > 1.0e-3;
        }

        //----------------------------------------------------------------------
        void control (const Ctx& c)
        {
            if (src < 0) return;
            const double dt = kCtl * isr;
            const double act = c.act;
            const bool on = act > 0.05;
            for (int k = 0; k < kNumBeds; ++k) tg[k] = 0.0;
            const double v1 = d1.process (*rng, kCtl), v2 = d2.process (*rng, kCtl), v3 = d3.process (*rng, kCtl);
            const double I = c.I, F = c.F, W = c.W;
            const double flick = sk::clampd (1.0 + F * (1.6 * (v1 - 0.5) + 0.9 * (v2 - 0.5)), 0.15, 2.2);
            const double sz = std::pow (2.0, c.S), fs = std::pow (2.0, c.B * 0.5);
            const double Ia = I * (0.25 + 0.75 * act);

            switch (src)
            {
                case srcDrip:
                {
                    if (on) tm[0] -= dt;
                    if (tm[0] <= 0.0)
                    {
                        tm[0] += (0.45 + 1.1 * rng->uni()) / ((0.35 + 5.5 * std::pow (I, 1.5)) * c.D);
                        drip (c, 0.5 + 0.5 * rng->uni(), rng->below (NL), rng->below (kCtl));
                    }
                    wetWater (c, 0.3, 0.0);
                    tg[kBD] = c.W * 0.05 * act;
                    bodyFc = 900.0 * fs;
                    break;
                }
                case srcBrook:
                {
                    smallBubbles (c, (120.0 + 650.0 * std::pow (I, 1.2)) * c.D * act, 0.0009, 0.04, 0.22, 0.5, true);
                    const double gr = (2.0 + 10.0 * I) * c.D * act * dt;
                    for (int n = poisson (gr); n > 0; --n) bubble (c, 0.004 * sz * std::exp (0.4 * g3 (*rng)), 0.25 + 0.35 * rng->uni(), laneC(), rng->below (kCtl), 1.0, 0.12);
                    wetWater (c, 1.0, 0.0);
                    tg[kBD] = (0.05 + 0.07 * I + 0.08 * W) * act;
                    bodyFc = (1100.0 + 2200.0 * v1) * fs;
                    tg[kHS] = 0.012 * I * act; hissHz = 3500.0; hissLp = 11000.0 * fs;
                    break;
                }
                case srcPour:
                    controlPour (c, dt, sz, fs, v1);
                    break;
                case srcSplash:
                {
                    if (on) tm[0] -= dt;
                    if (tm[0] <= 0.0)
                    {
                        tm[0] += (0.4 + 1.2 * rng->uni()) * 2.6 / ((0.4 + 2.2 * I) * c.D);
                        splash (c, 0.45 + 0.55 * rng->uni(), rng->below (NL));
                    }
                    wetWater (c, 0.5, 0.0);
                    tg[kBD] = c.W * 0.03 * act;
                    bodyFc = 1500.0 * fs;
                    break;
                }
                case srcBoil:
                {
                    if (on) tm[0] -= dt;
                    if (tm[0] <= 0.0)
                    {
                        tm[0] += (0.4 + 1.2 * rng->uni()) / ((0.9 + 9.5 * std::pow (I, 1.3)) * c.D);
                        blub (c, 0.5 + 0.5 * rng->uni(), laneC(), rng->below (kCtl));
                    }
                    smallBubbles (c, (10.0 + 160.0 * std::pow (I, 1.2)) * c.D * act, 0.0008, 0.04, 0.2, 0.7, false);
                    wetWater (c, 0.4, 0.0);
                    tg[kHS] = (0.015 + 0.16 * std::pow (I, 1.6)) * act; hissHz = 3000.0; hissLp = 10000.0 * fs;
                    tg[kRL] = 0.05 * I * I * act; loFc = 150.0 / sz;
                    steam = (float) tg[kHS];
                    break;
                }
                case srcCrackle:
                    cluster (c, (4.0 + 22.0 * std::pow (I, 1.4)) * c.D * act, 2.6, 0.06 + 0.2 * I);
                    tg[kHS] = (0.0008 + 0.008 * W) * act; hissHz = 4500.0; hissLp = 12000.0;
                    break;
                case srcCampfire:
                    cluster (c, (2.5 + 12.0 * std::pow (I, 1.3)) * c.D * act, 2.4, 0.06 + 0.2 * I);
                    roarBeds (c, flick, v2, 0.07 + 0.11 * Ia, 0.040 * (0.4 + I) * Ia, 0.014 + 0.025 * I + 0.04 * W, 170.0 / std::pow (sz, 0.5), 520.0 * fs);
                    events (c, dt, 0.25 + 0.8 * F, 0.04 + 0.1 * F, 0.45, sz, false);
                    break;
                case srcTorch:
                    controlTorch (c, dt, flick, v1, v2, v3, sz, fs);
                    break;
                case srcBlaze:
                    cluster (c, (4.0 + 34.0 * std::pow (I, 1.3)) * c.D * act, 3.5, 0.12 + 0.3 * I);
                    roarBeds (c, flick, v2, 0.14 + 0.2 * Ia, 0.085 * (0.5 + I) * Ia, 0.03 + 0.06 * I + 0.05 * W, 130.0 / std::pow (sz, 0.6), 420.0 * fs);
                    events (c, dt, 0.5 + 2.0 * F, 0.1 + 0.3 * F * I, 0.9, sz, true);
                    break;
                case srcEmbers:
                {
                    cluster (c, (0.3 + 2.5 * I) * c.D * act, 1.4, 0.02, 0.5, 1.4);
                    if (on) tm[1] -= dt;
                    if (tm[1] <= 0.0)
                    {
                        tm[1] += (0.5 + rng->uni()) / ((0.12 + 0.5 * I * (0.4 + F)) * c.D);
                        const double bf = std::pow (2.0, c.B * 0.7);
                        startWsh (rng->below (kCtl), 1, 0, (600.0 + 500.0 * rng->uni()) * bf, (1100.0 + 900.0 * rng->uni()) * bf, 0.6,
                                  0.25 + 0.25 * rng->uni(), 0.4 + 0.5 * rng->uni(), 0.16 + 0.1 * rng->uni());
                    }
                    tg[kRL] = (0.006 + 0.016 * I) * act * flick; loFc = 280.0;
                    tg[kHS] = (0.003 + 0.012 * W) * act; hissHz = 5000.0; hissLp = 12000.0;
                    flame = 0.25f * (float) (flick * (0.3 + I));
                    break;
                }
                case srcQuench:
                    controlQuench (c, dt, sz, fs);
                    break;
                default: break;
            }

            // bed filters
            for (int k = 0; k < kNumBeds; ++k) if (tg[k] > 1.0e-5 || cur[k] > 1.0e-5) bedCoefs (k);
        }

        //----------------------------------------------------------------------
        // Something sets it off: one event (Input Hits, the Strike button).
        void hit (const Ctx& c, double s)
        {
            if (src < 0) return;
            const double sz = std::pow (2.0, c.S);
            switch (src)
            {
                case srcDrip: drip (c, 0.6 + 0.4 * s, rng->below (NL), 0); tm[0] = 0.2 + 0.4 * rng->uni(); break;
                case srcBrook: break;
                case srcPour: pourT = 0.0; break;
                case srcSplash: splash (c, s, rng->below (NL)); break;
                case srcBoil: blub (c, 1.0, laneC(), 0); blub (c, 0.7, laneC(), (int) (0.12 * sr)); break;
                case srcCrackle: burst (c, 6, 0.04, 0.0); break;
                case srcCampfire: case srcTorch: case srcBlaze:
                    startWsh (0, 1, 0, 150.0, 420.0, 0.6, 0.06, 0.4 * sz, 0.16 * s * (0.5 + c.I));
                    burst (c, src == srcBlaze ? 9 : 5, 0.05, 0.0);
                    if (src == srcBlaze) collapse (c, 0.8 * s);
                    break;
                case srcEmbers:
                    burst (c, 3, 0.2, 0.4);
                    startWsh (0, 1, 0, 700.0, 1300.0, 0.6, 0.3, 0.7, 0.2 * s);
                    break;
                case srcQuench: dunk (c, s); break;
                default: break;
            }
        }

        //----------------------------------------------------------------------
        inline void process()
        {
            for (auto& l : lane) l = 0.0;
            nL = nR = wL = wR = 0.0;
            if (src < 0) return;

            if (nBub > 0)
                for (auto& b : bub)
                {
                    if (! b.on) continue;
                    if (b.delay > 0) { --b.delay; continue; }
                    const double att = b.n < b.att ? (double) b.n / b.att : 1.0;
                    lane[(size_t) b.lane] += sk::sin01 (b.ph) * b.a * b.amp * att;
                    b.ph += b.f * isr; if (b.ph >= 1.0) b.ph -= 1.0;
                    b.f = std::min (sr * 0.45, std::max (30.0, b.f + b.df));
                    b.a *= b.dec;
                    if (++b.n >= b.len) { b.on = false; --nBub; }
                }

            if (nPop > 0)
                for (auto& p : pop)
                {
                    if (! p.on) continue;
                    if (p.delay > 0) { --p.delay; continue; }
                    double ex;
                    if (p.mode == 0) ex = p.n == 0 ? 1.0 : 0.0;
                    else if (p.mode == 1) { ex = rng->bip() * p.env; p.env *= p.dec; }
                    else { ex = rng->chance (p.clickP) ? rng->bip() * p.env * 3.0 : 0.0; p.env *= p.dec; }
                    double y = 0.0;
                    for (int i = 0; i < p.nr; ++i) y += p.r[(size_t) i].process (ex);
                    lane[(size_t) p.lane] += y * p.amp;
                    if (++p.n >= p.len) { p.on = false; --nPop; }
                }

            if (nWsh > 0)
                for (auto& w : wsh)
                {
                    if (! w.on) continue;
                    if (w.delay > 0) { --w.delay; continue; }
                    if ((w.n & 15) == 0)
                    {
                        const double u = (double) w.n / w.len;
                        const double f = w.f0 + (w.f1 - w.f0) * u;
                        w.bp.bandpass (sr, f, w.q);
                        if (w.route > 0) { w.bp2.b0 = w.bp.b0; w.bp2.b1 = w.bp.b1; w.bp2.b2 = w.bp.b2; w.bp2.a1 = w.bp.a1; w.bp2.a2 = w.bp.a2; }
                    }
                    double e;
                    if (w.n < w.att) e = 0.5 - 0.5 * std::cos (sk::pi * (double) w.n / w.att);
                    else { e = w.env; w.env *= w.dec; }
                    const double y = w.bp.process (rng->bip()) * e * w.amp;
                    if (w.route == 0) lane[(size_t) w.lane] += y;
                    else
                    {
                        const double y2 = w.bp2.process (rng->bip()) * e * w.amp;
                        if (w.route == 1) { nL += y; nR += y2; } else { wL += y; wR += y2; }
                    }
                    if (++w.n >= w.len) { w.on = false; --nWsh; }
                }

            if (nRec > 0)
                for (auto& r : rv)
                {
                    if (! r.on) continue;
                    if (r.delay > 0) { --r.delay; continue; }
                    const double u = (double) r.n / r.len;
                    const double w = std::min (1.0, r.n / (0.001 * sr)) * (u < 0.3 ? 1.0 : 0.5 + 0.5 * std::cos (sk::pi * (u - 0.3) / 0.7));
                    lane[(size_t) r.lane] += rec->smp (r.pos) * w * r.amp * rec->norm;
                    r.pos += r.inc;
                    if (++r.n >= r.len) { r.on = false; --nRec; }
                }

            // beds
            for (int k = 0; k < kNumBeds; ++k) cur[k] += (tg[k] - cur[k]) * 0.01;
            if (cur[kRL] > 1.0e-6)
            {
                nL += bp[0].process (rng->bip()) * cur[kRL]; nR += bp[1].process (rng->bip()) * cur[kRL];
            }
            if (cur[kRM] > 1.0e-6)
            {
                nL += bp[2].process (rng->bip()) * cur[kRM]; nR += bp[3].process (rng->bip()) * cur[kRM];
            }
            if (cur[kFL] > 1.0e-6)
            {
                nL += bp[4].process (rng->bip()) * cur[kFL]; nR += bp[5].process (rng->bip()) * cur[kFL];
            }
            if (cur[kHS] > 1.0e-6)
            {
                wL += bp[6].process (bp[8].process (rng->bip())) * cur[kHS]; wR += bp[7].process (bp[9].process (rng->bip())) * cur[kHS];
            }
            if (cur[kBD] > 1.0e-6)
            {
                const double a = bp[10].process (rng->bip()) * cur[kBD], b = bp[11].process (rng->bip()) * cur[kBD];
                nL += a; nR += b;
            }
            if (stream > 1.0e-6)
            {
                const double ex = rng->bip() * stream;
                double y = 0.0;
                for (auto& r : pourRes) y += r.process (ex);
                nL += y; nR += y;
            }
        }

    private:
        //======================================================================
        struct Bub { bool on = false; int delay = 0, lane = 0, n = 0, len = 1, att = 24; double ph = 0, f = 1000, df = 0, amp = 0, a = 1, dec = 0.999; };
        struct Pop { bool on = false; int delay = 0, lane = 0, n = 0, len = 1, mode = 0, nr = 1; double amp = 0, env = 1, dec = 0.9, clickP = 0; std::array<sk::Resonator, 3> r; };
        struct Wsh { bool on = false; int delay = 0, lane = 0, n = 0, att = 1, len = 1, route = 0; double amp = 0, env = 1, dec = 0.999, f0 = 1000, f1 = 1000, q = 0.7; sk::Biquad bp, bp2; };
        struct Rv { bool on = false; int delay = 0, lane = 0, n = 0, len = 1; double pos = 0, inc = 1, amp = 0; };

        int poisson (double lambda)
        {
            if (lambda < 1.0e-9) return 0;
            lambda = std::min (lambda, 25.0);
            int n = 0;
            const double L = std::exp (-lambda);
            double p = rng->uni();
            while (p > L && n < 40) { ++n; p *= rng->uni(); }
            return n;
        }
        int laneC() { const int l = (int) std::lround (3.5 + 1.9 * g3 (*rng)); return std::max (0, std::min (NL - 1, l)); }

        //---- voices --------------------------------------------------------
        void startBub (int delay, int lane, double f0, double amp, double dScale, double sigma, double maxS)
        {
            if (nBub >= NB - 1) return;
            f0 = sk::clampd (f0, 60.0, 12000.0);
            const double d = (0.043 * f0 + 0.0014 * std::pow (f0, 1.5)) * dScale;
            for (auto& b : bub)
                if (! b.on)
                {
                    b.on = true; ++nBub;
                    b.delay = delay; b.lane = lane; b.n = 0; b.ph = 0.0; b.f = f0; b.df = f0 * sigma * d * isr;
                    b.amp = amp; b.a = 1.0; b.dec = std::exp (-d * isr);
                    b.len = std::max (32, (int) std::min (maxS * sr, 6.9 / d * sr));
                    b.att = std::max (4, (int) (0.0003 * sr));
                    return;
                }
        }

        void startRec (int delay, int lane, double amp, double ratio, double lenS)
        {
            if (nRec >= NR - 1 || rec == nullptr || rec->len < 256 || rec->nGood == 0) return;
            for (auto& r : rv)
                if (! r.on)
                {
                    r.on = true; ++nRec;
                    r.delay = delay; r.lane = lane; r.n = 0; r.amp = amp;
                    r.pos = (double) rec->good[rng->below (rec->nGood)];
                    r.inc = sk::clampd (ratio, 0.3, 4.0);
                    r.len = std::max (64, std::min ((int) (lenS * sr), (int) ((rec->len - 2 - r.pos) / r.inc)));
                    return;
                }
        }
        bool useRec (const Ctx& c) { return c.recMix > 0.0 && rec != nullptr && rec->len >= 256 && rec->nGood > 0 && rng->chance (c.recMix); }

        void startWsh (int delay, int route, int lane, double f0, double f1, double q, double attS, double tauS, double amp)
        {
            if (nWsh >= NW - 1) return;
            for (auto& w : wsh)
                if (! w.on)
                {
                    w.on = true; ++nWsh;
                    w.delay = delay; w.route = route; w.lane = lane; w.n = 0; w.q = q; w.f0 = f0; w.f1 = f1;
                    w.att = std::max (8, (int) (attS * sr)); w.amp = amp;
                    w.env = 1.0; w.dec = std::exp (-isr / std::max (tauS, 0.002));
                    w.len = w.att + (int) (std::min (6.9 * tauS, 4.0) * sr);
                    w.bp.reset(); w.bp2.reset();
                    return;
                }
        }

        void startPop (int delay, int lane, int mode, double amp, int lenSamples, double envDec, double clickP,
                       int nr, const double* hz, const double* decay, const double* peak)
        {
            if (nPop >= NP - 1) return;
            for (auto& p : pop)
                if (! p.on)
                {
                    p.on = true; ++nPop;
                    p.delay = delay; p.lane = lane; p.n = 0; p.mode = mode; p.amp = amp; p.env = 1.0; p.dec = envDec; p.clickP = clickP;
                    p.nr = nr; p.len = lenSamples;
                    for (int i = 0; i < nr; ++i) { p.r[(size_t) i].reset(); setRes (p.r[(size_t) i], sr, hz[i], decay[i], peak[i]); }
                    return;
                }
        }

        //---- water events ---------------------------------------------------
        // one bubble: radius in metres
        void bubble (const Ctx& c, double r, double amp, int ln, int delay, double dScale, double sigma, bool allowRec = true)
        {
            r = sk::clampd (r, 0.0004, 0.05);
            const double f0 = 3.26 / r * std::pow (2.0, c.B * 0.4);
            if (r > 0.006) { ++cBig; }
            ++cBub;
            if (allowRec && r < 0.007 && useRec (c)) { startRec (delay, ln, amp * 1.4, f0 / 1500.0, 0.14); return; }
            startBub (delay, ln, f0, amp * (0.6 + 0.4 * std::min (1.0, std::sqrt (r / 0.003))), dScale, sigma, 1.2);
        }

        void tick (int ln, int delay, double amp)
        {
            const double hz[1] = { 3500.0 + 5000.0 * rng->uni() }, dc[1] = { 0.002 }, pk[1] = { 1.0 };
            startPop (delay, ln, 1, amp * 0.05, (int) (0.003 * sr), std::exp (-6.9 / (0.002 * sr)), 0.0, 1, hz, dc, pk);
        }

        void smallBubbles (const Ctx& c, double rate, double r0, double aLo, double aHi, double spread, bool tick_)
        {
            const double sz = std::pow (2.0, c.S);
            for (int n = poisson (rate * kCtl * isr); n > 0; --n)
            {
                const double a = aLo + (aHi - aLo) * rng->uni() * rng->uni();
                const int ln = laneC();
                const int dl = rng->below (kCtl);
                bubble (c, r0 * sz * std::exp (spread * g3 (*rng)), a, ln, dl, 1.0, 0.1);
                if (tick_ && rng->chance (0.15)) tick (ln, dl, a);
            }
        }

        // trickles and ripples: tiny quick rising chirps
        void wetWater (const Ctx& c, double k, double)
        {
            const double w = c.W;
            if (w < 0.02) return;
            const double rate = std::pow (w, 1.3) * (20.0 + 120.0 * c.I) * k * c.D * c.act;
            for (int n = poisson (rate * kCtl * isr); n > 0; --n)
            {
                const double r = 0.00045 * std::pow (2.0, c.S) * std::exp (0.3 * g3 (*rng));
                bubble (c, r, 0.03 + 0.06 * rng->uni(), laneC(), rng->below (kCtl), 0.6, 0.5, false);
            }
        }

        void drip (const Ctx& c, double amp, int ln, int delay)
        {
            const double sz = std::pow (2.0, c.S);
            const double r = 0.0030 * sz * std::exp (0.4 * g3 (*rng));
            bubble (c, r, amp, ln, delay, 0.4, 0.1);
            if (rng->chance (0.5)) tick (ln, delay, amp);
            if (rng->chance (0.3))
                bubble (c, r * (0.5 + 0.2 * rng->uni()), amp * 0.5, ln, delay + (int) ((0.03 + 0.07 * rng->uni()) * sr), 0.4, 0.1);
            for (int n = (int) (c.W * 4.0 * rng->uni()); n > 0; --n)
                bubble (c, 0.0007 * sz * (0.7 + 0.6 * rng->uni()), amp * 0.12, ln, delay + (int) ((0.05 + 0.4 * rng->uni()) * sr), 0.8, 0.3, false);
        }

        void blub (const Ctx& c, double amp, int ln, int delay)
        {
            const double sz = std::pow (2.0, c.S);
            const double r = 0.014 * sz * std::exp (0.35 * g3 (*rng));
            ++cBig;
            bubble (c, r, 0.55 * amp, ln, delay, 0.6, 0.25, false);
            // the film bursts
            const double f = 450.0 * std::pow (2.0, c.B * 0.5);
            startWsh (delay + (int) (0.012 * sr), 0, ln, f, f * 2.5, 0.7, 0.002, 0.02, 0.22 * amp);
            if (rng->chance (0.4)) tick (ln, delay + (int) (0.012 * sr), amp * 2.0);
            for (int n = poisson (c.I * 2.0); n > 0; --n)
                bubble (c, 0.002 * sz * (0.5 + rng->uni()), 0.12 * amp, ln, delay + (int) ((0.02 + 0.2 * rng->uni()) * sr), 1.0, 0.1);
        }

        void splash (const Ctx& c, double s, int ln)
        {
            ++cSplash;
            const double sz = std::pow (2.0, c.S);
            const double I = c.I;
            // thump
            startBub (0, ln, sk::clampd (110.0 / std::pow (sz, 0.7), 45.0, 220.0), 0.9 * s, 3.0, -0.45, 0.6);
            // the body of the spray
            startWsh (0, 0, ln, 2800.0, 800.0, 0.8, 0.003, (0.04 + 0.07 * sz) * (0.6 + 0.6 * s), 0.55 * s);
            startWsh (0, 2, 0, 5500.0, 3500.0, 0.8, 0.002, 0.03, 0.14 * s);
            // an entrained bubble or two
            const int d1 = (int) ((0.012 + 0.03 * rng->uni()) * sr);
            bubble (c, 0.011 * sz * (0.8 + 0.4 * rng->uni()), 0.5 * s, ln, d1, 0.7, 0.2, false);
            if (rng->chance (0.6)) bubble (c, 0.0055 * sz, 0.3 * s, ln, d1 + (int) (0.04 * sr), 0.8, 0.2, false);
            // droplets scatter and fall back
            const int nd = (int) (4.0 + 30.0 * s * (0.3 + I) * std::min(2.0, sz));
            for (int k = 0; k < nd; ++k)
            {
                const double t = 0.03 + (-std::log (1.0 - 0.999 * rng->uni())) * 0.14 * std::sqrt (sz);
                const int dl = (int) (t * sr);
                const int l2 = std::max (0, std::min (NL - 1, ln + (int) std::lround (g3 (*rng) * 1.5)));
                const double a = 0.05 + 0.25 * rng->uni() * rng->uni();
                bubble (c, 0.0011 * sz * std::exp (0.45 * g3 (*rng)), a, l2, dl, 0.8, 0.12);
                if (rng->chance (0.4)) tick (l2, dl, a);
            }
            for (int n = (int) (c.W * 16.0 * s); n > 0; --n)
                bubble (c, 0.0006 * sz * (0.7 + 0.6 * rng->uni()), 0.04, ln, (int) ((0.1 + 1.0 * rng->uni()) * sr), 0.7, 0.4, false);
        }

        void controlPour (const Ctx& c, double dt, double sz, double fs, double v1)
        {
            const double sn = (c.S + 1.0) * 0.5;
            const double cycle = 5.5 + 5.0 * sn;
            if (c.act > 0.05) pourT += dt;
            double ph = pourT / cycle;
            if (ph >= 1.0) { pourT -= cycle; ph -= 1.0; }
            const double fill = 0.08 + 0.86 * ph;
            double gate = ph < 0.9 ? 1.0 : 1.0 - 0.75 * (ph - 0.9) / 0.1;
            gate *= std::min(1.0, ph / 0.03 + 0.15);
            const double H = 0.08 * std::pow (12.5, sn);
            const double L = std::max (0.015, H * (1.0 - fill));
            const double f1 = sk::clampd (343.0 / (4.0 * L) * fs, 60.0, 6500.0);
            const double lvl = (0.3 + 0.7 * c.I) * gate * c.act;
            const double dc[3] = { 0.03, 0.015, 0.008 }, pk[3] = { 1.0, 0.45, 0.2 };
            for (int i = 0; i < 3; ++i)
                setRes (pourRes[(size_t) i], sr, std::min (f1 * (2 * i + 1), sr * 0.4), dc[i] * (0.7 + 0.6 * sn), pk[i] * 0.55);
            stream = 0.05 * lvl + 0.0;
            // glugs and gurgle
            smallBubbles (c, (15.0 + 60.0 * c.I) * c.D * gate * c.act, 0.002, 0.04, 0.18, 0.4, true);
            const double gr = (1.5 + 6.0 * c.I) * (1.0 - fill) * c.D * gate * c.act * dt;
            for (int n = poisson (gr); n > 0; --n) bubble (c, 0.006 * sz * std::exp (0.3 * g3 (*rng)), 0.3 + 0.3 * rng->uni(), laneC(), rng->below (kCtl), 0.8, 0.2);
            wetWater (c, 0.4, 0.0);
            tg[kHS] = 0.05 * c.I * gate * c.act; hissHz = 2500.0; hissLp = 9000.0 * fs;
            tg[kBD] = (0.02 + 0.05 * c.W) * gate * c.act; bodyFc = (1200.0 + 1500.0 * v1) * fs;
        }

        //---- fire events ---------------------------------------------------
        // clusters of pops: sparse, mostly faint, now and then loud
        void cluster (const Ctx& c, double clusterRate, double meanN, double snapP, double ampScale = 1.0, double bright = 1.0)
        {
            for (int k = poisson (clusterRate / 3.0 * kCtl * isr); k > 0; --k)
            {
                int n = 1;
                while (n < 12 && rng->chance (1.0 - 1.0 / meanN)) ++n;
                burstN (c, n, snapP, rng->below (kCtl), ampScale, bright);
            }
        }
        void burst (const Ctx& c, int n, double gap, double) { burstN (c, n, 0.25, 0, 1.0, 1.0, gap); }
        void burstN (const Ctx& c, int n, double snapP, int delay, double ampScale = 1.0, double bright = 1.0, double gap = 0.03)
        {
            double t = 0.0;
            for (int i = 0; i < n; ++i)
            {
                popOne (c, delay + (int) (t * sr), snapP, ampScale, bright);
                t += -std::log (1.0 - 0.999 * rng->uni()) * gap;
            }
        }

        void popOne (const Ctx& c, int delay, double snapP, double ampScale, double bright)
        {
            const double a = (0.04 + 0.96 * std::pow (rng->uni(), 2.2)) * ampScale;
            const double bf = std::pow (2.0, c.B * 0.7) * std::pow (2.0, -0.5 * c.S) * bright;
            const int ln = laneC();
            const double u = rng->uni();
            ++cPop;
            const bool snap = a > 0.45 && rng->chance (snapP * 2.0);
            if (snap)
            {
                ++cSnap;
                if (useRec (c)) { startRec (delay, ln, a * 1.1, bf * (0.8 + 0.4 * rng->uni()), 0.09); return; }
                const double hz[3] = { (1800.0 + 2200.0 * rng->uni()) * bf, (600.0 + 900.0 * rng->uni()) * bf, 160.0 + 260.0 * rng->uni() / std::pow (2.0, c.S) };
                const double dc[3] = { 0.008, 0.014, 0.025 + 0.035 * rng->uni() };
                const double pk[3] = { 0.7, 0.6, 0.35 };
                startPop (delay, ln, 0, a * 0.8, (int) (0.09 * sr), 0.0, 0.0, 3, hz, dc, pk);
                return;
            }
            if (u < 0.12 + 0.3 * c.W)   // a spit: a short burst of noise
            {
                const double len = 0.008 + 0.017 * rng->uni();
                const double hz[1] = { (3000.0 + 4500.0 * rng->uni()) * bf }, dc[1] = { 0.003 }, pk[1] = { 1.0 };
                startPop (delay, ln, 1, a * 0.07, (int) (len * 3.0 * sr), std::exp (-6.9 / (len * sr)), 0.0, 1, hz, dc, pk);
                return;
            }
            if (u < 0.30 + 0.3 * c.W)   // a handful of micro-clicks
            {
                const double len = 0.006 + 0.02 * rng->uni();
                const double hz[2] = { (3000.0 + 3000.0 * rng->uni()) * bf, (1200.0 + 1300.0 * rng->uni()) * bf }, dc[2] = { 0.0015, 0.003 }, pk[2] = { 0.6, 0.5 };
                startPop (delay, ln, 2, a * 0.5, (int) (len * 2.0 * sr), std::exp (-6.9 / (len * sr)), 0.03 + 0.05 * rng->uni(), 2, hz, dc, pk);
                return;
            }
            if (useRec (c)) { startRec (delay, ln, a, bf * (0.8 + 0.5 * rng->uni()), 0.04); return; }
            const double hz[2] = { (2200.0 + 4500.0 * rng->uni()) * bf, (800.0 + 1400.0 * rng->uni()) * bf };
            const double dc[2] = { 0.0018 + 0.003 * rng->uni(), 0.004 + 0.006 * rng->uni() };
            const double pk[2] = { 0.9, 0.55 };
            startPop (delay, ln, 0, a, (int) (0.05 * sr), 0.0, 0.0, 2, hz, dc, pk);
        }

        void collapse (const Ctx& c, double s)
        {
            const double sz = std::pow (2.0, c.S);
            startBub (0, 3, sk::clampd (95.0 / sz, 45.0, 180.0), 0.5 * s, 3.0, -0.2, 0.5);
            startWsh (0, 1, 0, 300.0, 900.0, 0.6, 0.01, 0.12, 0.3 * s);
            burstN (c, 7, 0.3, 0, 1.0, 1.0, 0.04);
        }

        // whumps and collapses on top of a roar
        void events (const Ctx& c, double dt, double gustRate, double collapseRate, double gustAmp, double sz, bool heavy)
        {
            if (c.act < 0.05) return;
            tm[2] -= dt; tm[3] -= dt;
            if (tm[2] <= 0.0)
            {
                tm[2] += (0.5 + rng->uni()) / (gustRate * c.D);
                const double f = (heavy ? 160.0 : 220.0) / std::pow (sz, 0.4);
                startWsh (0, 1, 0, f, f * 3.0, 0.6, 0.05 + 0.1 * rng->uni(), 0.15 + 0.35 * rng->uni(), gustAmp * 0.1 * (0.3 + c.I) * (0.4 + rng->uni()));
            }
            if (tm[3] <= 0.0)
            {
                tm[3] += (0.5 + rng->uni()) / (collapseRate * c.D * 0.3 + 0.001);
                collapse (c, 0.4 + 0.6 * rng->uni());
            }
        }

        void roarBeds (const Ctx& c, double flick, double v2, double lo, double mid, double hiss, double loF, double midF)
        {
            const double act = c.act;
            tg[kRL] = lo * 0.5 * flick * act; loFc = loF;
            tg[kRM] = mid * (0.7 + 0.6 * v2) * (0.5 + 0.5 * flick) * act; midFc = midF;
            tg[kHS] = hiss * act; hissHz = 4000.0; hissLp = 11000.0 * std::pow (2.0, c.B * 0.5);
            flame = (float) std::min (1.5, flick * (0.3 + c.I));
        }

        void controlTorch (const Ctx& c, double dt, double flick, double v1, double v2, double v3, double sz, double fs)
        {
            const double F = c.F, I = c.I, act = c.act;
            const double fr = 6.0 + 14.0 * v2;
            lfo[0] += fr * dt; lfo[1] += (fr * 0.63 + 3.0) * dt; lfo[2] += (fr * 1.7 + 1.0) * dt;
            for (auto& l : lfo) if (l > 1.0e6) l -= 1.0e6;
            const double s = 0.5 * sk::sin01 (lfo[0]) + 0.35 * sk::sin01 (lfo[1]) + 0.25 * sk::sin01 (lfo[2]);
            const double depth = 0.25 + 0.7 * F;
            const double am = std::max (0.0, 1.0 - depth + depth * (0.5 + 0.7 * s)) * (0.7 + 0.6 * v1);
            tg[kFL] = (0.05 + 0.085 * I) * am * act; flutFc = (320.0 + 700.0 * v3) * fs / std::pow (sz, 0.3);
            tg[kRM] = (0.025 + 0.05 * I) * (0.5 + v1) * act; midFc = (700.0 + 900.0 * v3) * fs;
            tg[kRL] = (0.02 + 0.04 * I) * flick * act; loFc = 150.0 / std::pow (sz, 0.4);
            tg[kHS] = (0.006 + 0.012 * I + 0.035 * c.W) * act; hissHz = 4000.0; hissLp = 10000.0 * fs;
            cluster (c, (0.2 + 1.6 * I) * c.D * act, 2.0, 0.05, 0.5);
            if (act > 0.05)
            {
                tm[2] -= dt;
                if (tm[2] <= 0.0)
                {
                    tm[2] += (0.5 + rng->uni()) / ((0.25 + 1.2 * F) * c.D);
                    startWsh (0, 1, 0, 500.0 * fs, 1300.0 * fs, 0.6, 0.1 + 0.1 * rng->uni(), 0.3 + 0.3 * rng->uni(), (0.03 + 0.05 * I) * (0.5 + rng->uni()));
                }
            }
            flame = (float) std::min (1.5, (0.3 + am) * (0.3 + I));
        }

        //---- quench ---------------------------------------------------------
        void dunk (const Ctx& c, double s)
        {
            ++cDunk;
            const double sz = std::pow (2.0, c.S);
            startBub (0, 3, sk::clampd (90.0 / std::pow (sz, 0.6), 45.0, 200.0), 0.5 * s, 3.0, -0.3, 0.5);
            startWsh (0, 1, 0, 900.0, 2600.0, 0.7, 0.025, (0.45 + 0.35 * sz) * (0.6 + 0.4 * s), 0.3 * s);
            startWsh (0, 2, 0, 4500.0, 6000.0, 0.7, 0.04, 0.5 + 0.3 * sz, 0.12 * s);
            z = std::max(z, s);
            zTau = 0.9 + 0.9 * sz;
            for (int n = 0; n < 3; ++n)
                bubble (c, 0.008 * sz * (0.6 + 0.8 * rng->uni()), 0.3, laneC(), (int) ((0.02 + 0.3 * rng->uni()) * sr), 0.6, 0.25, false);
        }

        void controlQuench (const Ctx& c, double dt, double sz, double fs)
        {
            const double I = c.I, act = c.act;
            if (act > 0.05)
            {
                tm[0] -= dt;
                if (tm[0] <= 0.0)
                {
                    tm[0] += (0.6 + 0.8 * rng->uni()) * 4.5 / ((0.5 + 1.5 * I) * c.D);
                    dunk (c, 0.6 + 0.4 * rng->uni());
                }
            }
            z *= std::exp (-dt / zTau) * (z < 0.03 ? std::exp (-dt / 0.4) : 1.0);
            const double zf = (0.05 + 0.1 * I) * act;
            const double zz = std::max (z, zf);
            // sizzle: tiny ticks, tiny bubbles, hiss
            const double rate = (60.0 + 520.0 * I) * std::pow (zz, 1.2) * c.D;
            const double bf = std::pow (2.0, c.B * 0.5);
            for (int n = poisson (rate * dt); n > 0; --n)
            {
                const int dl = rng->below (kCtl), ln = laneC();
                const double a = (0.03 + 0.3 * rng->uni() * rng->uni()) * std::sqrt (zz);
                if (useRec (c) && rng->chance (0.3)) { startRec (dl, ln, a, (0.9 + 0.4 * rng->uni()) * bf, 0.03); continue; }
                const double hz[2] = { (4500.0 + 5500.0 * rng->uni()) * bf, (1800.0 + 1500.0 * rng->uni()) * bf }, dc[2] = { 0.001, 0.002 }, pk[2] = { 0.8, 0.4 };
                startPop (dl, ln, 0, a, (int) (0.02 * sr), 0.0, 0.0, 2, hz, dc, pk);
                ++cPop;
            }
            smallBubbles (c, (6.0 + 60.0 * I) * zz * c.D, 0.0015, 0.04, 0.16, 0.5, false);
            wetWater (c, 0.3, 0.0);
            tg[kHS] = 0.17 * std::pow (zz, 0.8) * (0.4 + 0.6 * I); hissHz = 2800.0; hissLp = 11000.0 * bf;
            steam = (float) tg[kHS];
            tg[kRL] = 0.012 * zz; loFc = 140.0;
        }

        //---- beds ----------------------------------------------------------
        // sets the filters of bed k, and folds the noise-bandwidth into the gain
        // so a gain is roughly the bed's RMS level
        void bedCoefs (int k)
        {
            const double nyq = sr * 0.5;
            auto lpN = [&] (double fc) { return 1.0 / (0.577 * std::sqrt(1.11 * fc / nyq)); };
            auto bpN = [&] (double fc, double q) { return 1.0 / (0.577 * std::sqrt(1.5708 * (fc / q) / nyq)); };
            switch (k)
            {
                case kRL:
                    bp[0].lowpass (sr, loFc, 0.7071); bp[1] = bp[0]; bp[1].z1 = bp[1].z2 = 0; normS[kRL] = lpN (loFc); break;
                case kRM:
                    bp[2].bandpass (sr, midFc, 0.6); bp[3].b0 = bp[2].b0; bp[3].b2 = bp[2].b2; bp[3].a1 = bp[2].a1; bp[3].a2 = bp[2].a2; normS[kRM] = bpN (midFc, 0.6); break;
                case kFL:
                    bp[4].bandpass (sr, flutFc, 0.9); bp[5].b0 = bp[4].b0; bp[5].b2 = bp[4].b2; bp[5].a1 = bp[4].a1; bp[5].a2 = bp[4].a2; normS[kFL] = bpN (flutFc, 0.9); break;
                case kBD:
                    bp[10].bandpass (sr, bodyFc, 1.2); bp[11].b0 = bp[10].b0; bp[11].b2 = bp[10].b2; bp[11].a1 = bp[10].a1; bp[11].a2 = bp[10].a2; normS[kBD] = bpN (bodyFc, 1.2); break;
                case kHS:
                    bp[6].highpass (sr, hissHz); bp[8].lowpass (sr, std::min (hissLp, nyq * 0.9)); bp[7] = bp[6]; bp[9] = bp[8];
                    bp[7].z1 = bp[7].z2 = bp[9].z1 = bp[9].z2 = 0; normS[kHS] = 1.0 / (0.577 * std::sqrt (std::max (0.02, (std::min (hissLp, nyq * 0.9) - hissHz) / nyq))); break;
                default: break;
            }
            tg[k] *= normS[k];
        }

        //---- state -----------------------------------------------------------
        double sr = 48000.0, isr = 1.0 / 48000.0;
        sk::Rng* rng = nullptr;
        const RecBank* rec = nullptr;
        std::array<Bub, NB> bub {};
        std::array<Pop, NP> pop {};
        std::array<Wsh, NW> wsh {};
        std::array<Rv, NR> rv {};
        int nBub = 0, nPop = 0, nWsh = 0, nRec = 0;
        std::array<sk::Biquad, 12> bp {};
        std::array<sk::Resonator, 3> pourRes {};
        sk::Pink pinkA, pinkB;
        sk::Drift d1, d2, d3;
        double tm[4] = { 0.1, 0.1, 0.1, 0.1 };
        double tg[kNumBeds] = {}, cur[kNumBeds] = {}, normS[kNumBeds] = { 1, 1, 1, 1, 1 };
        double loFc = 150, midFc = 500, flutFc = 500, bodyFc = 1500, hissHz = 4000, hissLp = 11000;
        double z = 0, zTau = 1.5, pourT = 0, stream = 0;
        double lfo[3] = {};
    };

    //==========================================================================
    class Dsp
    {
    public:
        struct View
        {
            float level = 0, flame = 0, steam = 0, element = 0, intensity = 0;
            int source = 6, bubbles = 0, bigBubbles = 0, pops = 0, snaps = 0, splashes = 0, dunks = 0, triggers = 0;
            bool recording = false;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (12.5 * sr);
            mAudio.assign ((size_t) cap, 0.0f);
            mMeta.assign (3, 0.0f);
            reverb.prepare (sr, 1.3, 4242u);
            reverb.setDiffusion (0.6);
            limiter.prepare (sr);
            spatial.prepare (sr);
            fastEnv.set (sr, 0.0006, 0.02);
            slowEnv.set (sr, 0.02, 0.25);
            A.prepare (sr, &rng, &bank);
            B.prepare (sr, &rng, &bank);
            reset();
        }

        void reset()
        {
            reverb.reset(); limiter.reset();
            for (auto& l : lp) l.s = 0.0;
            for (auto& l : lp2) l.s = 0.0;
            hpL.reset(); hpR.reset();
            A.setSource (-1); B.setSource (-1);
            gA = gB = 0.0;
            holdoff = 0; ctl = 0; lastGo = false; hitT = 1.0e9; lvl = 0.0;
            dirty = true; panDirty = true;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfeAmt)
        {
            spatial.setLfe (lfeAmt);
            if (m != spatial.mode()) { spatial.setMode (m); panDirty = true; }
        }

        void regenerate (unsigned int) { reseed(); }
        void command (int c) { if (c == cmdGo) pendingGo = true; }

        // ---- memory: slot 0 is your drip / pop / ember recording ----
        int memSlots() const { return 1; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool) {}
        void memorySwapped()
        {
            if ((int) mAudio.size() < cap) mAudio.resize ((size_t) cap, 0.0f);
            if (mMeta.size() < 3) mMeta.resize (3, 0.0f);
            recLen = mMeta[0] >= 256.0f ? std::min (cap, (int) mMeta[0]) : 0;
            const double pk = mMeta[1] > 1.0e-4f ? (double) mMeta[1] : 1.0;
            nGood = 0;
            if (recLen > 0)
            {
                const int blk = std::max (16, (int) (0.005 * sr));
                const int nb = recLen / blk;
                double mx = 1.0e-9;
                for (int b = 0; b < nb; ++b) { double e = 0.0; for (int i = 0; i < blk; ++i) e += std::abs (mAudio[(size_t) (b * blk + i)]); mx = std::max (mx, e); }
                for (int b = 0; b < nb && nGood < (int) good.size(); ++b)
                {
                    double e = 0.0;
                    for (int i = 0; i < blk; ++i) e += std::abs (mAudio[(size_t) (b * blk + i)]);
                    if (e > mx * 0.1) good[(size_t) nGood++] = b * blk;
                }
            }
            bank.a = mAudio.data(); bank.len = recLen; bank.nGood = nGood; bank.good = good.data(); bank.norm = 0.8 / pk;
            A.setSource (A.src < 0 ? -1 : A.src);   // voices that played the old recording stop
            B.setSource (B.src < 0 ? -1 : B.src);
            gA = gB = 0.0;
        }

        bool finished() const
        {
            if (hitsMode && hitT < holdS + decayS + 0.05) return false;
            if (A.busy() || B.busy()) return false;
            return hitsMode;
        }

        //======================================================================
        void setParams (const float* p)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (p[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = p[i]; }
            const bool go = p[pGo] > 0.5f;
            if (go && ! lastGo) pendingGo = true;
            lastGo = go;
            if (! changed && ! dirty) return;

            const int newSeed = std::max (1, (int) std::lround (p[pSeed]));
            if (newSeed != seedParam) { seedParam = newSeed; reseed(); }

            source = std::max (0, std::min (kNumSources - 1, (int) std::lround (p[pSource])));
            tI = p[pIntensity] / 100.0;
            tD = std::pow (3.0, p[pDensity] / 100.0);
            tS = p[pSize] / 100.0;
            tB = p[pBrightness] / 100.0;
            tF = p[pFlicker] / 100.0;
            tW = p[pWetness] / 100.0;
            element = p[pElement] / 100.0;
            hitsMode = p[pTrigger] > 0.5f;
            hitThr = sk::dbToLin (-8.0 - 34.0 * p[pSensitivity] / 100.0);
            ctx.recMix = p[pRecording] / 100.0;
            const double nw = p[pWidth] / 100.0;
            if (std::abs (nw - ctx.width) > 1.0e-6) panDirty = true;
            ctx.width = nw;
            dist = p[pDistance] / 100.0;
            dryAmt = p[pDry] / 100.0;
            outGain = sk::dbToLin (p[pOutput]);
            limiter.setCeiling (sk::dbToLin (p[pCeiling]));
            distGain = 1.0 / (1.0 + 1.6 * dist);
            for (auto& l : lp) l.c = sk::lpCoef (17000.0 * std::pow (0.22, dist), sr);
            for (auto& l : lp2) l.c = lp[0].c;
            reverb.set (0.5 + 0.8 * dist, 0.5 + 1.1 * dist, 7000.0 - 2500.0 * dist, 0.6);
            hpL.highpass (sr, 35.0); hpR = hpL;
            if (first) { ctx.sr = sr; ctx.I = tI; ctx.D = tD; ctx.S = tS; ctx.B = tB; ctx.F = tF; ctx.W = tW; first = false; }
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (--ctl <= 0) { ctl = kCtl; control(); }
            if (hitsMode)
            {
                const double xin = 0.5 * (inL + inR);
                const double f = fastEnv.process (xin), s = slowEnv.process (xin);
                if (holdoff > 0) --holdoff;
                else if (f > hitThr && f > s * 1.6)
                {
                    trigger (std::min (1.3, 0.55 + 0.45 * f / hitThr * 0.5));
                    holdoff = (int) (0.1 * sr);
                }
            }
            if (pendingGo) { pendingGo = false; trigger (1.0); }

            gA += (tgA - gA) * 0.003;
            gB += (tgB - gB) * 0.003;

            spatial.begin (bus);
            double send = 0.0;
            if (A.src >= 0 && (gA > 1.0e-5))
            {
                A.process();
                for (int l = 0; l < NL; ++l)
                    if (A.lane[(size_t) l] != 0.0) { const double y = A.lane[(size_t) l] * gA * distGain; bus.add (y, A.lanePan[(size_t) l]); send += y; }
                bus.add (A.nL * gA * distGain, A.narrowL); bus.add (A.nR * gA * distGain, A.narrowR);
                bus.add (A.wL * gA * distGain, A.wideL); bus.add (A.wR * gA * distGain, A.wideR);
                send += (A.nL + A.nR) * gA * distGain * 0.35 + (A.wL + A.wR) * gA * distGain * 0.3;
            }
            if (B.src >= 0 && (gB > 1.0e-5))
            {
                B.process();
                for (int l = 0; l < NL; ++l)
                    if (B.lane[(size_t) l] != 0.0) { const double y = B.lane[(size_t) l] * gB * distGain; bus.add (y, B.lanePan[(size_t) l]); send += y; }
                bus.add (B.nL * gB * distGain, B.narrowL); bus.add (B.nR * gB * distGain, B.narrowR);
                bus.add (B.wL * gB * distGain, B.wideL); bus.add (B.wR * gB * distGain, B.wideR);
                send += (B.nL + B.nR) * gB * distGain * 0.35 + (B.wL + B.wR) * gB * distGain * 0.3;
            }

            double o[8], rl, rr;
            reverb.processMulti (send * (0.06 + 0.45 * dist), o, rl, rr);
            spatial.reverb (bus, o, rl, rr);
            for (int i = 0; i < bus.n; ++i) bus.v[i] = lp2[(size_t) i].process (lp[(size_t) i].process (bus.v[i]));
            if (bus.n == 2) { bus.v[0] = hpL.process (bus.v[0]); bus.v[1] = hpR.process (bus.v[1]); }

            bus.scaleAll (outGain);
            bus.dryL = inL * dryAmt;
            bus.dryR = inR * dryAmt;
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
            lvl = std::max (lvl * 0.9997, std::abs (out[0]) + std::abs (out[1]));
            hitT += 1.0 / sr;
        }

        void fillView (View& vw) const
        {
            vw.level = (float) std::min (1.0, lvl);
            vw.source = source;
            vw.element = (float) element;
            vw.intensity = (float) ctx.I;
            vw.flame = A.flame * (float) gA + B.flame * (float) gB;
            vw.steam = A.steam * (float) gA + B.steam * (float) gB;
            vw.bubbles = A.cBub + B.cBub; vw.bigBubbles = A.cBig + B.cBig;
            vw.pops = A.cPop + B.cPop; vw.snaps = A.cSnap + B.cSnap;
            vw.splashes = A.cSplash + B.cSplash; vw.dunks = A.cDunk + B.cDunk;
            vw.triggers = triggerCount;
            vw.recording = recLen > 0;
        }

        // for the tests
        const Layer& layerA() const { return A; }

    private:
        static double hitHold (int s)
        {
            static const double h[kNumSources] = { 0.0, 0.4, 2.5, 0.0, 1.0, 0.3, 1.0, 1.0, 1.5, 1.2, 0.0 };
            return h[s];
        }
        static double hitDecay (int s)
        {
            static const double d[kNumSources] = { 0.5, 1.2, 1.0, 0.05, 1.0, 0.7, 1.5, 1.2, 1.8, 1.5, 0.15 };
            return d[s];
        }

        void reseed()
        {
            uint32_t h = (uint32_t) seedParam * 2654435761u ^ 0x5bd1e995u;
            h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12;
            rng.seed (h | 1u);
        }

        void trigger (double s)
        {
            ++triggerCount;
            hitT = 0.0;
            holdS = hitHold (source); decayS = hitDecay (source);
            updateAct();
            A.hit (ctx, s);
            if (B.src >= 0 && gB > 0.05) B.hit (ctx, s);
        }

        void updateAct()
        {
            if (! hitsMode) { ctx.act = 1.0; return; }
            ctx.act = hitT < holdS ? 1.0 : std::max (0.0, 1.0 - (hitT - holdS) / std::max (0.01, decayS));
        }

        // 0 = water side, 1 = fire side, -1 = quench
        static int home (int s) { return s == srcQuench ? 0 : (Layer::isFire (s) ? 1 : -1); }
        static int counterpart (int s, bool towardFire)
        {
            switch (s)
            {
                case srcDrip: return srcEmbers;
                case srcBrook: return srcCrackle;
                case srcPour: return srcTorch;
                case srcSplash: return srcBlaze;
                case srcBoil: return srcCampfire;
                case srcCrackle: return srcBrook;
                case srcCampfire: return srcBoil;
                case srcTorch: return srcPour;
                case srcBlaze: return srcSplash;
                case srcEmbers: return srcDrip;
                default: return towardFire ? srcCrackle : srcBoil;
            }
        }
        // level calibration per source (set from the offline test)
        static double cal (int s)
        {
            static const double k[kNumSources] = { 0.463, 0.359, 0.359, 0.639, 0.251, 1.518, 0.750, 0.501, 0.413, 1.839, 0.725 };
            return k[s];
        }

        void control()
        {
            updateAct();
            // smooth the settings (about 40 ms)
            const double k = 0.015;
            ctx.I += (tI - ctx.I) * k; ctx.S += (tS - ctx.S) * k; ctx.B += (tB - ctx.B) * k;
            ctx.F += (tF - ctx.F) * k; ctx.W += (tW - ctx.W) * k;
            ctx.D = std::exp (std::log (ctx.D) + (std::log (tD) - std::log (ctx.D)) * k);

            // the element: which layer plays, and how much
            const int h = home (source);
            const bool towardFire = element > 0.0;
            double m = 0.0, own = 0.0;
            if (h == -1) { m = towardFire ? element : 0.0; own = towardFire ? 0.0 : -element; }
            else if (h == 1) { m = towardFire ? 0.0 : -element; own = towardFire ? element : 0.0; }
            else m = std::abs (element);
            const int wantA = source;
            const int wantB = m > 0.003 ? counterpart (source, towardFire) : -1;
            Ctx cA = ctx;
            cA.D *= 1.0 + 0.7 * own;
            cA.I = std::min (1.0, cA.I * (1.0 + 0.25 * own));

            double wantGA = std::cos (m * sk::pi * 0.5) * cal (wantA), wantGB = wantB >= 0 ? std::sin (m * sk::pi * 0.5) * cal (wantB) : 0.0;
            const bool initial = A.src < 0;
            if (A.src != wantA)
            {
                wantGA = 0.0;
                if (gA < 0.004)
                {
                    A.setSource (wantA); panDirty = true;
                    if (initial) { gA = std::cos (m * sk::pi * 0.5) * cal (wantA); wantGA = gA; }   // the very first source starts at full level
                }
            }
            if (B.src != wantB)
            {
                wantGB = 0.0;
                if (gB < 0.004) { B.setSource (wantB); panDirty = true; }
            }
            tgA = wantGA; tgB = B.src >= 0 ? wantGB : 0.0;
            if (panDirty) { A.updatePans (spatial, ctx.width); B.updatePans (spatial, ctx.width); panDirty = false; }
            A.control (cA);
            if (B.src >= 0 && (tgB > 1.0e-4 || gB > 1.0e-4)) B.control (cA);
        }

        //======================================================================
        double sr = 48000.0;
        sk::Rng rng;
        int seedParam = -1;
        std::array<float, kNumParams> last = [] { std::array<float, kNumParams> a {}; a.fill (-1.0e30f); return a; }();
        bool dirty = true, panDirty = true, lastGo = false, pendingGo = false, hitsMode = false, first = true;

        int source = 6;
        double element = 0.0;
        double tI = 0.6, tD = 1.0, tS = 0.0, tB = 0.0, tF = 0.45, tW = 0.3;
        double hitThr = 0.1, dist = 0.15, dryAmt = 1.0, outGain = 1.0, distGain = 1.0;
        double hitT = 1.0e9, holdS = 0.0, decayS = 0.5;
        int triggerCount = 0;
        Ctx ctx;

        Layer A, B;
        double gA = 0.0, gB = 0.0, tgA = 0.0, tgB = 0.0;

        sk::Env fastEnv, slowEnv;
        int holdoff = 0, ctl = 0;
        sk::Fdn8 reverb;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Limiter limiter;
        std::array<sk::Lp1, sk::MaxV> lp {}, lp2 {};
        sk::Biquad hpL, hpR;
        double lvl = 0.0;

        // your recording
        std::vector<float> mAudio, mMeta;
        int cap = 600000, recLen = 0, nGood = 0;
        std::array<int, 2600> good {};
        RecBank bank;
    };
}
