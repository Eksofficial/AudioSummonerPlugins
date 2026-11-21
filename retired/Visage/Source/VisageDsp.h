#pragma once

// Visage DSP: your voice spoken through a worn object (a helmet, a porcelain mask, an iron cage, a hollow
// statue, a rusted pipe, a barrel, a skull). Plain C++, no JUCE.
//
//   Wall    - what gets through the object: a low-pass (Closed moves its cutoff between "open" and "sealed"),
//             a peaking cut or boost for the enclosure, and a short feedback comb (the cavity) whose delay follows Size.
//   Body    - the object's own modes (four to six two-pole resonators per object, unit gain at their peak) excited by
//             the voice; Size scales their pitch, Rust detunes them slowly and unevenly.
//   Breath  - the voice's high band, and breath noise that follows its level, leaking out through the gap (a band-pass
//             at the object's slit or mouth).
//   Rattle  - loose parts: when the voice starts a word or a hard sound (an onset), a few short, ringing, tuned ticks are
//             thrown out, each in its own place, shorter and duller with Rust.
//   Rust    - detunes the modes, flutters the wall level, adds a scrape (band noise that follows the voice).
//   Output  - Dry + object, Tone (a high shelf on the object), Output, a look-ahead limiter at the Ceiling.
// The seed (regenerate) decides which parts rattle and how the rust drifts; the same seed repeats exactly.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "VisageParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace vsg
{
    constexpr int kMaxModes = 6, kMaxRat = 4, kEvents = 24, kCtl = 32;

    struct ObjectDef
    {
        int nModes;  double modeHz[kMaxModes], modeDecay[kMaxModes], modeGain[kMaxModes];
        double wallOpen, wallShut;          // low-pass cutoff (Hz) when open / sealed
        double dipHz, dipDb;                // enclosure peaking at full Closed
        double combMs, combG;               // cavity comb at Size 50 %, feedback
        double leakHz, leakQ;               // where breath leaks out
        int nRat;    double ratHz[kMaxRat], ratDecay[kMaxRat];
        double ratBase;                     // rattle ticks per onset at full Rattle
        double makeup;                      // calibrated in tests/t_vsg.cpp
    };

    // Hand-picked first numbers (unauditioned).
    inline const ObjectDef kObjects[7] =
    {
        // Helmet: a boomy iron dome with a visor slit
        { 4, { 220, 480, 910, 1700 }, { 0.09, 0.07, 0.05, 0.04 }, { 1.0, 0.8, 0.6, 0.4 },  9000, 1800,  2800, -5.0,  2.2, 0.35,  3500, 1.5,  3, { 2400, 3300, 4700 }, { 0.05, 0.04, 0.03 }, 2.0, 0.513 },
        // Mask: porcelain, open at the mouth
        { 4, { 700, 1500, 2600, 4100 }, { 0.05, 0.04, 0.03, 0.02 }, { 1.0, 0.8, 0.6, 0.4 }, 12000, 3500, 1000, -3.0,  0.6, 0.15,  5000, 1.0,  2, { 5200, 6900 }, { 0.03, 0.025 }, 0.8, 0.417 },
        // Cage: iron bars, long ringing
        { 4, { 330, 530, 890, 1320 }, { 0.35, 0.30, 0.22, 0.15 }, { 1.0, 0.8, 0.7, 0.5 }, 14000, 8000, 1000, 0.0,  0.0, 0.0,  4000, 0.7,  3, { 620, 1480, 2900 }, { 0.12, 0.15, 0.18 }, 3.0, 0.300 },
        // Statue: hollow stone
        { 4, { 95, 170, 310, 560 }, { 0.25, 0.20, 0.15, 0.10 }, { 1.0, 0.9, 0.7, 0.5 }, 5000, 900, 600, 3.0, 5.0, 0.40, 1800, 1.0,  2, { 900, 1500 }, { 0.02, 0.02 }, 1.0, 0.484 },
        // Pipe: a tube (odd harmonics) with a strong cavity
        { 4, { 160, 480, 800, 1120 }, { 0.40, 0.30, 0.25, 0.20 }, { 1.0, 0.8, 0.7, 0.6 }, 10000, 3000, 1000, 0.0, 1.8, 0.50, 2500, 1.0,  2, { 3800, 5200 }, { 0.04, 0.03 }, 1.0, 0.479 },
        // Barrel: wood and iron hoops
        { 4, { 140, 260, 430, 780 }, { 0.12, 0.10, 0.07, 0.05 }, { 1.0, 0.9, 0.7, 0.5 }, 7000, 1500, 1400, -4.0, 3.5, 0.30, 2200, 1.0,  3, { 1800, 2600, 3900 }, { 0.06, 0.05, 0.04 }, 2.0, 0.531 },
        // Skull: bone, a rattling jaw
        { 4, { 400, 900, 1800, 3100 }, { 0.06, 0.05, 0.035, 0.025 }, { 1.0, 0.8, 0.6, 0.4 }, 11000, 2500, 3500, -3.0, 0.8, 0.20, 4500, 1.0,  4, { 1300, 2100, 3000, 4200 }, { 0.02, 0.02, 0.015, 0.012 }, 2.0, 0.432 },
    };

    // A two-pole resonator with unit gain at its own frequency.
    struct Mode
    {
        double c1 = 0, c2 = 0, g = 0, y1 = 0, y2 = 0;
        void set (double sr, double hz, double decayS, double gain)
        {
            hz = sk::clampd (hz, 40.0, sr * 0.45);
            const double r = std::exp (-6.9078 / (std::max (decayS, 0.001) * sr)), w = sk::twoPi * hz / sr;
            c1 = 2.0 * r * std::cos (w); c2 = -r * r;
            const double dre = 1.0 - c1 * std::cos (w) - c2 * std::cos (2.0 * w), dim = c1 * std::sin (w) + c2 * std::sin (2.0 * w);
            g = gain * std::sqrt (dre * dre + dim * dim);   // |H(w0)| = g / |d|  ->  gain
        }
        void reset() { y1 = y2 = 0; }
        inline double process (double x) { const double y = g * x + c1 * y1 + c2 * y2; y2 = y1; y1 = y; return y; }
        bool quiet() const { return std::abs (y1) + std::abs (y2) < 1.0e-6; }
    };

    class Dsp
    {
    public:
        struct View
        {
            int   object = 0;
            float body = 0, rattle = 0, breath = 0, level = 0;   // 0..1, smoothed
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            comb.init ((int) (0.02 * sr) + 8);
            envF.set (sr, 0.001, 0.040); envS.set (sr, 0.030, 0.250);
            envV.set (sr, 0.010, 0.120);
            limiter.prepare (sr);
            cOut = sk::timeCoef (0.010, sr);
            lpFlut = sk::timeCoef (0.05, sr);
            cSm = 1.0 - std::exp (-1.0 / (0.05 * sr / kCtl));   // control smoothing per control tick (50 ms)
            dirty = true;
            regenerate (seedV);
            reset();
        }

        void reset()
        {
            wallLp.reset(); wallDip.reset(); sideLp.reset(); preLp.reset(); toneSh.reset(); leakBp.reset(); leakBn.reset(); scrBp.reset();
            for (auto& m : modes) m.reset();
            for (auto& e : evs) { e.on = false; e.m.reset(); }
            comb.clear(); combLp = 0.0;
            envF.v = envS.v = envV.v = 0.0;
            rng.seed (seedV * 2654435761u + 91u);
            for (int k = 0; k < kMaxModes; ++k) { drift[(size_t) k] = 0.0; driftT[(size_t) k] = rng.bip(); }
            flut = 0.0; flutT = 0.0; cool = 0; ctl = 0; fltL = fltR = 0.0;
            sizeS = size; closedS = closed;
            applyControl();
            limiter.reset();
            outG = tOut; vBody = vRat = vBreath = vLevel = 0.0;
        }

        int getLatencySamples() const { return limiter.latency(); }
        int maxLatencySamples() const { return limiter.latency(); }
        void setOutput (sk::OutMode, double) {}
        void command (int) {}

        void regenerate (unsigned int seed) { seedV = seed; rng.seed (seed * 2654435761u + 91u); }

        //======================================================================
        void setParams (const float* p)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (p[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = p[i]; }
            if (! changed && ! dirty) return;
            dirty = false;
            obj = std::max (0, std::min (6, (int) std::lround (p[pObject])));
            size = p[pSize] * 0.01; closed = p[pClosed] * 0.01;
            body = p[pBody] * 0.01; rattle = p[pRattle] * 0.01; rust = p[pRust] * 0.01;
            breath = p[pBreath] * 0.01; tone = p[pTone] * 0.01;
            dryAmt = p[pDry] * 0.01;
            tOut = sk::dbToLin (p[pOutput]);
            limiter.setCeiling (sk::dbToLin (p[pCeiling]));
            toneSh.highShelf (sr, 2500.0, (tone - 0.5) * 18.0);
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (ctl-- <= 0) { ctl = kCtl - 1; controlTick(); }
            const auto& O = kObjects[(size_t) obj];
            const double mid = 0.5 * (inL + inR), side = 0.5 * (inL - inR);
            const double a = std::abs (mid);
            const double ef = envF.process (mid), es = envS.process (mid), ev = envV.process (mid);

            // wall: low-pass, enclosure dip, the cavity's comb
            double w = wallDip.process (wallLp.process (mid));
            if (rust > 0.0) w *= 1.0 - 0.22 * rust * flut;
            {
                const double d = std::max (2.0, combD);
                const double fbk = combLp;
                const double y = w + combG * fbk;
                comb.push (y);
                const double rd = comb.read (d);
                combLp += (rd - combLp) * 0.55;
                w = y;
            }

            // body: the object's modes, excited by the low band of the voice
            const double lowIn = preLp.process (mid);
            double mo = 0.0;
            for (int k = 0; k < O.nModes; ++k) mo += modes[(size_t) k].process (lowIn);
            const double bodyOut = body * 2.2 * mo / std::sqrt ((double) O.nModes) * 1.6;

            // breath: the high band and breath noise that follows the level
            double lk = 0.0;
            if (breath > 0.0)
            {
                lk = leakBp.process (mid) + leakBn.process (rng.bip() * 1.7320508) * std::min (1.0, ev * 6.0) * 0.8;
                lk *= breath * 1.4;
            }
            // rust: a scrape that follows the voice
            double scr = 0.0;
            if (rust > 0.0) scr = scrBp.process (rng.bip() * 1.7320508) * std::min (1.0, ev * 5.0) * rust * 0.5;

            // rattle: onsets throw out short ticks
            const double onset = ef - es * 1.25;
            if (--cool <= 0 && onset > 0.004 && rattle > 0.0 && ef > 0.01)
            {
                cool = (int) (0.030 * sr);
                spawn (std::min (1.0, onset * 9.0));
            }
            double rl = 0.0, rr = 0.0, act = 0.0;
            for (auto& e : evs)
            {
                if (! e.on) continue;
                if (e.wait > 0) { --e.wait; continue; }
                const double y = e.m.process (e.kick);
                e.kick = 0.0;
                rl += y * e.pl; rr += y * e.pr;
                act += std::abs (y);
                if (e.m.quiet() && e.life-- <= 0) e.on = false;
            }

            double wet = (w * 1.0 + bodyOut + lk + scr) * O.makeup;
            wet = toneSh.process (wet);
            const double sd = sideLp.process (side) * 0.9;
            const double ratScale = rattle * 1.6;
            double L = wet + sd + rl * ratScale, R = wet - sd + rr * ratScale;

            outG += (tOut - outG) * (1.0 - cOut);
            double io[2] = { (inL * dryAmt + L) * outG, (inR * dryAmt + R) * outG };
            limiter.process (io, 2);
            out[0] = io[0]; out[1] = io[1];
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;

            vBody += (std::min (1.0, std::abs (bodyOut) * 8.0) - vBody) * 0.0008;
            vRat += (std::min (1.0, act * rattle * 12.0) - vRat) * 0.004;
            vBreath += (std::min (1.0, std::abs (lk) * 8.0) - vBreath) * 0.0008;
            vLevel += (std::min (1.0, a * 4.0) - vLevel) * 0.0008;
        }

        void fillView (View& v) const
        {
            v.object = obj;
            v.body = (float) vBody; v.rattle = (float) vRat; v.breath = (float) vBreath; v.level = (float) vLevel;
        }

    private:
        struct Event { bool on = false; int wait = 0, life = 0; double kick = 0.0, pl = 0.7071, pr = 0.7071; Mode m; };

        void spawn (double strength)
        {
            const auto& O = kObjects[(size_t) obj];
            const int n = std::max (1, (int) std::lround (O.ratBase * (0.4 + strength) * (0.4 + 0.6 * rattle) * (0.6 + 0.8 * rng.uni())));
            for (int i = 0; i < n; ++i)
            {
                Event* f = nullptr;
                for (auto& e : evs) if (! e.on) { f = &e; break; }
                if (! f) return;
                const int k = rng.below (O.nRat);
                const double fm = std::pow (2.0, (0.5 - size) * 1.2);      // loose parts follow the size a little
                const double hz = O.ratHz[k] * fm * (1.0 + rust * 0.25 * rng.bip());
                const double dec = O.ratDecay[k] * (0.7 + 0.6 * rng.uni()) * (1.0 - 0.45 * rust);
                f->m.set (sr, hz, dec, 1.0); f->m.reset();
                f->kick = strength * (0.35 + 0.65 * rng.uni()) * 0.12 / std::max (f->m.g, 1.0e-4);   // 'peak' of the tick: 0.12 x its strength (the resonator's own gain is small)
                f->wait = (int) (rng.uni() * 0.025 * sr);
                f->life = (int) (0.01 * sr);
                const double th = (0.5 + 0.5 * rng.bip()) * 0.5 * sk::pi;
                f->pl = std::cos (th); f->pr = std::sin (th);
                f->on = true;
            }
        }

        // every kCtl samples: follow Size and Closed, drift the rust, set the filters and modes
        void controlTick()
        {
            sizeS += (size - sizeS) * cSm; closedS += (closed - closedS) * cSm;
            for (int k = 0; k < kMaxModes; ++k)
            {
                if (rng.chance (0.0015)) driftT[(size_t) k] = rng.bip();
                drift[(size_t) k] += (driftT[(size_t) k] - drift[(size_t) k]) * 0.01;
            }
            if (rng.chance (0.02)) flutT = rng.uni();
            flut += (flutT - flut) * 0.05;
            applyControl();
        }

        void applyControl()
        {
            const auto& O = kObjects[(size_t) obj];
            const double cut = O.wallOpen * std::pow (O.wallShut / O.wallOpen, closedS);
            wallLp.lowpass (sr, cut, 0.75);
            sideLp.lowpass (sr, cut, 0.7071);
            wallDip.peaking (sr, O.dipHz, 0.9, O.dipDb * std::min (1.0, closedS * 1.6));
            preLp.lowpass (sr, 3500.0, 0.7071);
            const double fm = std::pow (2.0, (0.5 - sizeS) * 2.4);
            for (int k = 0; k < O.nModes; ++k)
                modes[(size_t) k].set (sr, O.modeHz[k] * fm * (1.0 + rust * 0.05 * drift[(size_t) k]), O.modeDecay[k] * (1.0 - 0.35 * rust), O.modeGain[k]);
            combD = O.combMs * 0.001 * sr * (0.5 + sizeS);
            combD = std::min (combD, 0.019 * sr);
            combG = std::min(0.7, O.combG * (0.4 + 0.6 * closedS));
            leakBp.bandpass (sr, O.leakHz, O.leakQ);
            leakBn.bandpass (sr, O.leakHz, O.leakQ);
            scrBp.bandpass (sr, 2600.0, 0.9);
        }

        double sr = 48000.0;
        std::array<float, kNumParams> last {};
        bool dirty = true;
        int obj = 0;
        double size = 0.5, closed = 0.7, body = 0.6, rattle = 0.5, rust = 0.3, breath = 0.4, tone = 0.5, dryAmt = 0.0;
        double tOut = 1.0, outG = 1.0, cOut = 0.99;
        double sizeS = 0.5, closedS = 0.7, cSm = 0.05, lpFlut = 0.9;
        sk::Biquad wallLp, wallDip, sideLp, preLp, toneSh, leakBp, leakBn, scrBp;
        std::array<Mode, kMaxModes> modes {};
        std::array<Event, kEvents> evs {};
        sk::Ring comb; double combD = 100.0, combG = 0.0, combLp = 0.0;
        sk::Env envF, envS, envV;
        sk::Rng rng; unsigned int seedV = 1;
        std::array<double, kMaxModes> drift {}, driftT {};
        double flut = 0.0, flutT = 0.0, fltL = 0.0, fltR = 0.0;
        int cool = 0, ctl = 0;
        sk::Limiter limiter;
        double vBody = 0, vRat = 0, vBreath = 0, vLevel = 0;
    };
}
