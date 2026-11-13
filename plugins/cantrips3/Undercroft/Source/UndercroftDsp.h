#pragma once

// Undercroft DSP: a liminal cult catacomb (plain C++).
//
//   The place    six chambers (Crypt, Nave, Cistern, Catacomb, Ossuary, The
//                Between): an Fdn8 hall with its own size, tail and walls, and a
//                cold drone (a few partials, brown air, a hum). Wrongness
//                wobbles the hall, detunes a beating partial against the drone,
//                and now and then lets the air go missing.
//   The presences  unseen happenings somewhere else in the dark, made from
//                scratch and placed by Nearness: footsteps on stone, a door
//                (creak, then a thud), something dragged, chanting through the
//                walls. Far ones are faint, dull and mostly echo; Creep walks
//                the nearness slowly up and lets it fall back, never quite
//                arriving.
//   The slip     Slip dives the sound under a swelling pressure, pops, and comes
//                up in the Slip To chamber (and back when switched off).
// Everything is seeded: the same seed and settings make the same happenings.
// No allocation in process().

#include "SkDsp.h"
#include "SkSpatial.h"
#include "UndercroftParams.h"
#include <array>
#include <cmath>

namespace ucr
{
    class Dsp
    {
    public:
        static constexpr int kEv = 8;

        struct View
        {
            float level = 0.0f, slipU = -1.0f, nearEff = 0.0f, wrong = 0.0f, creep = 0.0f, hum = 0.0f;
            int chamber = 0, there = 0, happenings = 0, lastKind = -1;
            float lastAge = 99.0f;
            std::array<int, kEv> kind {};
            std::array<float, kEv> az {}, nearV {}, u {};
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            fdn.prepare (sr, 2.2, 424242u);
            limiter.prepare (sr);
            spatial.prepare (sr);
            envOut.set (sr, 0.01, 0.15);
            decStep = std::exp (-1.0 / (0.07 * sr));
            decTick = std::exp (-1.0 / (0.006 * sr));
            decThud = std::exp (-1.0 / (0.22 * sr));
            inRing.init ((int) (0.2 * sr) + 64); revRing.init ((int) (4.2 * sr)); warpRing.init ((int) (0.2 * sr) + 64);
            for (auto& g : gh) g.setWindow (0.06 * sr);
            reset();
            rebuildPans();
        }

        void reset()
        {
            fdn.reset(); limiter.reset();
            for (auto& e : ev) e.on = false;
            for (auto& b : slipBq) b.reset();
            envOut.v = 0.0; outLvl = 0.0;
            ctl = 0; applied = -1;
            there = false; slipping = false; slipT = 0.0; popDone = false; popEnv = 0.0;
            slipG = slipGT = 1.0; slipC = 0.01; pressure = 0.0; hallBoost = 1.0;
            creepPh = 0.0; wetGate = gateT = 1.0; gateHold = 2.0;
            for (auto& p : dph) p = 0.0;
            brown = brownLp = droneLpL = droneLpR = 0.0;
            lastAge = 99.0; lastKind = -1; happenings = 0; nearEff = 0.0;
            reseed();
            slipLpHz = 18000.0;
            swG = 1.0; swTgt = 1.0; swPhase = 0; swPending = -1; hbNow = 1.0;
            inRing.clear(); revRing.clear(); warpRing.clear();
            warpPh = warpPh2 = 0.0; ghPh = 0.0; stuckT = 0.0; stuckHold = 3.0; stuckNow = 0.0;
            for (auto& g : gh) g.phi = 0.0;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode()) { spatial.setMode (m); rebuildPans(); }
        }

        void regenerate (unsigned int) { reseed(); }
        void command (int) {}
        void setTransport (double, double, bool) {}

        void setParams (const float* v)
        {
                        for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (--ctl <= 0) { ctl = kCtl; control(); }
            lastAge += 1.0 / sr;

            wetGate += (gateT - wetGate) * 0.0015;
            swG += (swTgt - swG) * (swTgt < swG ? 0.006 : 0.0008);
            hbNow += (hallBoost - hbNow) * 0.002;   // the hall ducks while a chamber changes, so nothing clicks
            slipG += (slipGT - slipG) * 0.01;

            // your sound through the slip's low-pass
            const double dL = slipBq[0].process (inL) * slipG, dR = slipBq[1].process (inR) * slipG;

            spatial.begin (bus);

            // the drone: cold air, a few partials, a beating partial against them
            double aL = 0.0, aR = 0.0;
            if (droneG > 1.0e-5)
            {
                const double fL = droneHz, fR = droneHz * 1.0007;
                const double amps[5] = { 1.0, 0.5, 0.22, 0.2, beatAmt };
                const double mult[5] = { 1.0, 2.0, 3.0, 1.5, 1.0 + beatRatio };
                for (int k = 0; k < 5; ++k)
                {
                    dph[(size_t) k] += fL * mult[k] / sr; dph[(size_t) k] -= std::floor (dph[(size_t) k]);
                    dph[(size_t) (5 + k)] += fR * mult[k] / sr; dph[(size_t) (5 + k)] -= std::floor (dph[(size_t) (5 + k)]);
                    const double a = amps[k] * (k == 1 ? humG : 1.0);
                    aL += std::sin (sk::twoPi * dph[(size_t) k]) * a;
                    aR += std::sin (sk::twoPi * dph[(size_t) (5 + k)]) * a;
                }
                const double n = rng.bip();
                brown = (brown + n * 0.02) * 0.998;
                brownLp += (brown - brownLp) * 0.05;
                aL = aL * 0.35 + brownLp * 2.0; aR = aR * 0.35 + brownLp * 2.0;
                droneLpL += (aL - droneLpL) * droneC; droneLpR += (aR - droneLpR) * droneC;
                const double g = droneG * wetGate * slipG * driftNow;
                aL = droneLpL * g; aR = droneLpR * g;
                const double mono = 0.5 * (aL + aR), w = 0.7;
                bus.add (mono + (aL - mono) * w, panBedL);
                bus.add (mono + (aR - mono) * w, panBedR);
            }

            // the presences
            double evSend = 0.0;
            for (auto& e : ev) if (e.on) tickEv (e, evSend);

            // the pressure of a slip, and its pop
            if (pressure > 1.0e-4 || popEnv > 1.0e-4)
            {
                pressPh += (28.0 + 26.0 * pressure) / sr; pressPh -= std::floor (pressPh);
                popPh += 70.0 / sr; popPh -= std::floor (popPh);
                pBrown = (pBrown + rng.bip() * 0.03) * 0.996;
                const double p = std::sin (sk::twoPi * pressPh) * pressure * 0.5 + pBrown * pressure * 3.0
                               + std::sin (sk::twoPi * popPh) * popEnv * 0.5;
                popEnv *= popDec;
                (void) p;   // no generated sounds: the slip is only the dive, the muffling and the new chamber
            }

            // the hall: your sound, the presences, a little of the drone
            // the weird ones: all zero leaves the feed exactly your sound
            const double inM = 0.5 * (dL + dR);
            double feedIn = inM, extra = 0.0;
            inRing.push (inM); revRing.push (inM); warpRing.push (inM);
            if (warpAmt > 0.001 || ghostAmt > 0.001 || backAmt > 0.001)
            {
                if (warpAmt > 0.001)
                {
                    warpPh += 0.11 / sr; warpPh -= std::floor (warpPh);
                    warpPh2 += 0.37 / sr; warpPh2 -= std::floor (warpPh2);
                    const double dly = (0.03 + warpAmt * (0.028 * std::sin (sk::twoPi * warpPh) + 0.014 * std::sin (sk::twoPi * warpPh2) + 0.04)) * sr;
                    warpD += (dly - warpD) * 0.0005;
                    feedIn = warpRing.read (warpD);
                }
                if (ghostAmt > 0.001)
                {
                    ghPh += 0.23 / sr; ghPh -= std::floor (ghPh);
                    gh[0].setCents (700.0 + 24.0 * std::sin (sk::twoPi * ghPh));
                    gh[1].setCents (-1200.0 + 38.0 * std::sin (sk::twoPi * (ghPh * 0.7 + 0.3)));
                    extra += (gh[0].process (inRing, 1.0) * 0.8 + gh[1].process (inRing, 1.0 + 0.011 * sr) * 0.9) * ghostAmt * 0.9;
                }
                if (backAmt > 0.001)
                {
                    // two heads reading backwards through the last 2 s, each under its own window
                    revPh += 1.0 / (1.5 * sr); revPh -= std::floor (revPh);
                    double rv = 0.0;
                    for (int h = 0; h < 2; ++h)
                    {
                        double ph = revPh + 0.5 * h; ph -= std::floor (ph);
                        const double w = std::sin (sk::pi * ph);
                        rv += revRing.read (64.0 + 2.0 * 1.5 * sr * ph) * w * w;
                    }
                    extra += rv * backAmt * 1.2;
                }
            }
            const double fin = ((feedIn + extra) * 1.8 + evSend * 1.4 + 0.5 * (aL + aR) * 0.6) * wetGate;
            double ro[8], rl = 0.0, rr = 0.0;
            fdn.processMulti (fin, ro, rl, rr);
            const double ho = hallOut * hbNow * swG;
            spatial.reverb (bus, ro, rl * ho, rr * ho);

            bus.dryL += dL * dryG;
            bus.dryR += dR * dryG;
            spatial.render (bus, out);
            for (int i = 0; i < spatial.outputs(); ++i) out[i] *= outGain;
            limiter.process (out, spatial.outputs());
            const double ol = std::abs (out[0]) + std::abs (out[1]);
            outLvl = std::max (outLvl * 0.9996, ol);
            envOut.process (ol);
        }

        void fillView (View& v) const
        {
            v.level = (float) std::min (1.0, outLvl * 1.6);
            v.slipU = slipping ? (float) std::min (1.0, slipT / slipLen) : -1.0f;
            v.nearEff = (float) nearEff; v.wrong = (float) (prm[pWrong] * 0.01); v.creep = (float) creepShape;
            v.chamber = applied < 0 ? 0 : applied; v.there = there ? 1 : 0;
            v.happenings = happenings; v.lastKind = lastKind; v.lastAge = (float) lastAge;
            v.hum = (float) (droneG * 6.0);
            for (int k = 0; k < kEv; ++k)
            {
                const auto& e = ev[(size_t) k];
                v.kind[(size_t) k] = e.on ? e.kind : -1;
                v.az[(size_t) k] = (float) e.az; v.nearV[(size_t) k] = (float) e.nearV;
                v.u[(size_t) k] = e.on ? (float) std::min (1.0, e.t / e.len) : 0.0f;
            }
        }

    private:
        static constexpr int kCtl = 32;
        static constexpr double kTrim = 0.8;

        struct ChamberDef { double size, rt, damp, hz, bright, hum; };
        static const ChamberDef& chamberDef (int c)
        {
            static const ChamberDef d[kNumChambers] = {
                { 0.70, 3.2, 4200.0, 49.0, 600.0, 0.4 },     // crypt
                { 1.50, 6.5, 5000.0, 55.0, 800.0, 0.5 },     // nave
                { 1.10, 5.0, 2800.0, 41.0, 500.0, 0.3 },     // cistern
                { 0.90, 4.2, 3200.0, 62.0, 700.0, 0.5 },     // catacomb
                { 0.50, 2.2, 6000.0, 73.0, 1100.0, 0.6 },    // ossuary
                { 2.00, 9.0, 2200.0, 60.0, 1500.0, 2.2 },    // the between (a hum)
            };
            return d[c < 0 ? 0 : (c >= kNumChambers ? kNumChambers - 1 : c)];
        }

        struct Ev
        {
            bool on = false, thud = false;
            int kind = 0, stepsLeft = 0;
            double t = 0.0, len = 1.0, gain = 0.0, send = 0.0, lpC = 0.5, lp1 = 0.0, lp2 = 0.0, lp3 = 0.0;
            double a = 0.0, b = 0.0, ph = 0.0, stepT = 0.0, stepInt = 0.0, stepEnv = 0.0, nEnv = 0.0, thudEnv = 0.0, thudPh = 0.0;
            double rate[3] {}, phi[3] {}, fa[3] {}, fb[3] {};
            double az = 0.0, nearV = 0.0;
            sk::Biquad bq[6];
            sk::Pan pan;
        };

        void reseed() { rng.seed (1u + (unsigned) 1 * 2654435761u); }

        void rebuildPans()
        {
            spatial.bed (panBedL, -1, 1.0, 0.0);
            spatial.bed (panBedR, +1, 0.0, 1.0);
            spatial.place (panCentre, 0.0, 0.0, 0.7071, 0.7071);
        }

        //----------------------------------------------------------------------
        void spawn (int kind)
        {
            Ev* e = nullptr;
            for (auto& q : ev) if (! q.on) { e = &q; break; }
            if (e == nullptr) return;
            *e = Ev{};
            e->on = true; e->kind = kind;
            const double width = 0.7;
            e->az = std::max (-1.4, std::min (1.4, rng.bip() * (0.3 + 1.0 * width)));
            e->nearV = std::max (0.02, std::min (0.9, nearEff * (0.85 + 0.3 * rng.uni())));
            spatial.placePan (e->pan, e->az, 0.0, std::sin (e->az));
            static const double kg[kNumKinds] = { 0.65, 0.7, 1.0, 0.7 };
            e->gain = 0.0 * (0.08 + 0.92 * std::pow (e->nearV, 1.4)) * kg[kind];
            e->lpC = sk::lpCoef ((kind == kMurmur ? 700.0 : 500.0) + 9000.0 * e->nearV, sr);
            e->send = 0.95 - 0.6 * e->nearV;
            ++happenings; lastKind = kind; lastAge = 0.0;
            switch (kind)
            {
                case kSteps:
                    e->stepsLeft = 3 + rng.below (6);
                    e->stepInt = (0.45 + 0.25 * rng.uni()) * sr;
                    e->len = e->stepsLeft * e->stepInt / sr + 1.0;
                    e->stepT = 1.0;
                    break;
                case kDoors:
                    e->len = 1.6 + 1.6 * rng.uni();
                    e->a = 170.0 + 110.0 * rng.uni();
                    break;
                case kDrag:
                    e->len = 1.8 + 2.4 * rng.uni();
                    e->a = 1.1 + 1.1 * rng.uni(); e->b = rng.uni() * 6.28;
                    e->bq[0].bandpass (sr, 330.0 + 350.0 * rng.uni(), 0.9);
                    break;
                default:
                    e->len = 3.0 + 4.0 * rng.uni();
                    for (int v = 0; v < 3; ++v)
                    {
                        e->rate[v] = 3.5 + 3.0 * rng.uni(); e->phi[v] = rng.uni() * 6.28;
                        e->fa[v] = (v == 0 ? 340.0 : (v == 1 ? 440.0 : 560.0)) * (0.8 + 0.5 * rng.uni());
                        e->fb[v] = e->fa[v] * (2.4 + 1.2 * rng.uni());
                        e->bq[2 * v].bandpass (sr, e->fa[v], 5.0); e->bq[2 * v + 1].bandpass (sr, e->fb[v], 6.0);
                    }
                    break;
            }
        }

        inline void tickEv (Ev& e, double& evSend)
        {
            e.t += 1.0 / sr;
            const double u = e.t / e.len, hump = u < 1.0 ? std::sin (sk::pi * u) : 0.0;
            double y = 0.0;
            switch (e.kind)
            {
                case kSteps:
                    e.stepT -= 1.0;
                    if (e.stepT <= 0.0 && e.stepsLeft > 0)
                    {
                        --e.stepsLeft; e.stepEnv = 1.0; e.nEnv = 1.0; e.ph = 0.0;
                        e.a = 120.0 + 150.0 * rng.uni();
                        e.stepT = e.stepInt * (1.0 + 0.1 * rng.bip());
                    }
                    if (e.stepEnv > 1.0e-4) { e.ph += e.a / sr; y += std::sin (sk::twoPi * e.ph) * e.stepEnv * 0.9; e.stepEnv *= decStep; }
                    if (e.nEnv > 1.0e-4) { y += rng.bip() * e.nEnv * 0.5; e.nEnv *= decTick; }
                    if (e.stepsLeft == 0 && e.stepEnv < 1.0e-4 && e.nEnv < 1.0e-4) e.on = false;
                    break;
                case kDoors:
                    if (e.t < 0.82 * e.len)
                    {
                        const double f = e.a * (1.0 + 0.9 * e.t / (0.82 * e.len));
                        e.ph += f / sr; e.ph -= std::floor (e.ph);
                        e.b += (rng.bip() - e.b) * 0.004;
                        const double s = std::sin (sk::twoPi * e.ph) + 0.5 * std::sin (2.0 * sk::twoPi * e.ph) + 0.3 * std::sin (3.0 * sk::twoPi * e.ph);
                        y += s * 0.22 * (0.7 + 2.0 * e.b) * std::sin (sk::pi * e.t / (0.82 * e.len));
                    }
                    else if (! e.thud) { e.thud = true; e.thudEnv = 1.0; }
                    if (e.thud)
                    {
                        e.thudPh += 52.0 / sr;
                        y += std::sin (sk::twoPi * e.thudPh) * e.thudEnv * 0.9 + rng.bip() * e.thudEnv * e.thudEnv * 0.3;
                        e.thudEnv *= decThud;
                        if (e.thudEnv < 1.0e-4) e.on = false;
                    }
                    break;
                case kDrag:
                    y = e.bq[0].process (rng.bip()) * (0.55 + 0.45 * std::sin (sk::twoPi * e.a * e.t + e.b)) * hump * 1.6;
                    if (e.t >= e.len) e.on = false;
                    break;
                default:
                    for (int v = 0; v < 3; ++v)
                    {
                        const double n = rng.bip(), a = std::sin (sk::twoPi * e.rate[v] * e.t + e.phi[v]);
                        y += (e.bq[2 * v].process (n) + 0.5 * e.bq[2 * v + 1].process (n)) * (a > 0.0 ? a * a : 0.0);
                    }
                    y *= hump * 2.4;
                    if (e.t >= e.len) e.on = false;
                    break;
            }
            // far is dull; the slip dulls it further
            e.lp1 += (y - e.lp1) * (1.0 - e.lpC);
            e.lp2 += (e.lp1 - e.lp2) * (1.0 - e.lpC);
            e.lp3 += (e.lp2 - e.lp3) * (1.0 - slipC);
            if (! (std::abs (e.lp3) < 16.0)) e.lp1 = e.lp2 = e.lp3 = 0.0;
            const double g = e.lp3 * e.gain * slipG;
            bus.add (g, e.pan);
            evSend += g * e.send;
        }

        //----------------------------------------------------------------------
        void applyChamber (int c)
        {
            applied = c;
            const auto& d = chamberDef (c);
            const double dim = dimS, w = wrongS;   // (smoothed in control(): the hall's damping and wobble never jump)
            fdn.set (d.size, d.rt * (1.0 + 7.0 * stuckNow * stuckAmt) + 24.0 * stuckNow * stuckAmt, d.damp * std::pow (0.25, dim), 1.0 + 6.0 * w + 3.0 * warpAmt);
            droneHz = d.hz;
            droneC = sk::lpCoef (d.bright * (1.3 - 0.8 * dim), sr);
            humG = d.hum;
        }

        // A chamber change: the hall output ducks (about 10 ms), the chamber is swapped while it is silent, and it comes back.
        void queueChamber (int c) { swPending = c; swPhase = 1; swTgt = 0.0; }
        void runSwitch()
        {
            if (swPhase == 1 && swG < 0.003) { applyChamber (swPending); fdn.reset(); swPhase = 2; swTgt = 1.0; }
            else if (swPhase == 2 && swG > 0.97) swPhase = 0;
        }

        // Stuck: now and then the tail refuses to die for a few seconds (reverb time goes up), then lets go.
        void runStuck (double dt)
        {
            if (stuckAmt <= 0.001) { stuckNow += (0.0 - stuckNow) * 0.05; stuckT = 0.0; }
            else
            {
                stuckHold -= dt;
                if (stuckT > 0.0) { stuckT -= dt; stuckNow += (1.0 - stuckNow) * 0.02; }
                else { stuckNow += (0.0 - stuckNow) * 0.02; }
                if (stuckT <= 0.0 && stuckHold <= 0.0)
                {
                    if (rng.uni() < 0.35 + 0.6 * stuckAmt) { stuckT = 1.2 + 2.6 * rng.uni() * (0.5 + stuckAmt); stuckHold = 2.0 + 3.0 * rng.uni(); }
                    else stuckHold = 1.0 + 2.0 * rng.uni();
                }
            }
        }

        void control()
        {
            const auto P = [this] (int k) { return (double) prm[(size_t) k]; };
            const double dt = (double) kCtl / sr;
            const int here = (int) std::lround (P (pChamber)), dest = (int) std::lround (P (pSlipTo));
            const double w = P (pWrong) * 0.01;
            if (applied < 0) { dimS = P (pDim) * 0.01; wrongS = w; }
            else { dimS += (P (pDim) * 0.01 - dimS) * 0.006; wrongS += (w - wrongS) * 0.006; }

            // the slip
            const bool want = P (pSlip) > 0.5;
            if (! slipping && want != there) { slipping = true; slipT = 0.0; popDone = false; slipLen = std::max (1.0, P (pSlipTime)); goingThere = want; }
            double lpHz = 18000.0;
            if (slipping)
            {
                slipT += dt;
                const double u = slipT / slipLen;
                if (u < 0.45)
                {
                    const double d = u / 0.45;
                    lpHz = 18000.0 * std::pow (160.0 / 18000.0, d);
                    slipGT = 1.0 - 0.82 * d; pressure = std::pow (d, 1.5);
                }
                else if (u < 0.52)
                {
                    if (! popDone)
                    {
                        popDone = true; there = goingThere;
                        queueChamber (there ? dest : here);   // (the hall ducks, changes, and comes back: no reset, so no click)
                        popEnv = 1.0; popPh = 0.0;
                        popDec = std::exp (-1.0 / (0.04 * sr));
                    }
                    lpHz = 160.0; slipGT = 0.0; pressure = 1.0 - 0.5 * (u - 0.45) / 0.07;
                }
                else if (u < 1.0)
                {
                    const double d = (u - 0.52) / 0.48;
                    lpHz = 160.0 * std::pow (18000.0 / 160.0, d);
                    slipGT = 0.18 + 0.82 * d; pressure = 0.5 * std::pow (1.0 - d, 1.2); hallBoost = 1.0 + 0.8 * (1.0 - d);
                }
                else { slipping = false; slipGT = 1.0; pressure = 0.0; hallBoost = 1.0; }
            }
            else
            {
                slipGT = 1.0; pressure = 0.0; hallBoost = 1.0;
                const int want2 = there ? dest : here;
                if (applied < 0) applyChamber (want2);
                else if (want2 != applied && swPhase == 0) queueChamber (want2);
            }
            slipLpHz = lpHz;
            for (auto& b : slipBq) b.lowpass (sr, lpHz, 0.8);
            slipC = sk::lpCoef (lpHz, sr);

            // keep the hall tracking Dim and Wrongness
            if (applied >= 0 && ! slipping && swPhase == 0) applyChamber (applied);
            runSwitch();

            hallOut = P (pHall) * 0.01 * 1.1;
            ghostAmt = P (pGhosts) * 0.01; backAmt = P (pBack) * 0.01; warpAmt = P (pWarp) * 0.01; stuckAmt = P (pStuck) * 0.01;
            runStuck (dt);
            dryG = P (pDry) * 0.01;
            droneG = 0.0;   // no generated sounds: this is only a place for your sound
            beatRatio = 0.006 + 0.03 * w + 0.008 * std::sin (clock * 0.21);
            beatAmt = (0.05 + 0.6 * w);
            driftNow = 0.8 + 0.2 * std::sin (clock * 0.45) + 0.1 * std::sin (clock * 1.3);
            clock += dt;
            outGain = sk::dbToLin (P (pOutput)) * kTrim;
            limiter.setCeiling (sk::dbToLin (P (pCeiling)));

            // the air goes missing now and then
            gateHold -= dt;
            if (gateHold <= 0.0)
            {
                if (gateT < 0.5) { gateT = 1.0; gateHold = 1.5 + 5.0 * rng.uni(); }
                else if (rng.uni() < w * 0.9) { gateT = 0.04; gateHold = 0.3 + 0.9 * rng.uni(); }
                else gateHold = 1.5 + 4.0 * rng.uni();
            }

            // nearness, and the creep that never arrives
            const double near = 0.0, creep = 0.0;
            if (creep > 0.0)
            {
                creepPh += dt / (150.0 - 130.0 * creep);
                if (creepPh >= 1.0) creepPh -= 1.0;
                creepShape = creepPh < 0.85 ? std::pow (creepPh / 0.85, 2.0) : 1.0 - (creepPh - 0.85) / 0.15;
            }
            else creepShape = 0.0;
            nearEff = near + (0.88 - near) * creepShape;

            // happenings
            const double pres = 0.0;
            if (pres > 0.01 && ! slipping)
            {
                const double wts[kNumKinds] = { 0, 0, 0, 0 };
                const double sum = wts[0] + wts[1] + wts[2] + wts[3];
                const double rate = 0.03 * (0.6 + nearEff);
                if (sum > 1.0 && rng.uni() < rate * dt)
                {
                    double r = rng.uni() * sum; int k = 0;
                    while (k < kNumKinds - 1 && r > wts[k]) { r -= wts[k]; ++k; }
                    spawn (k);
                }
            }
            // chanting drifts between vowels
            for (auto& e : ev)
                if (e.on && e.kind == kMurmur)
                    for (int v = 0; v < 3; ++v)
                    {
                        const double m = 1.0 + 0.2 * std::sin (sk::twoPi * 0.6 * e.t + v * 2.0);
                        e.bq[2 * v].bandpass (sr, e.fa[v] * m, 5.0);
                        e.bq[2 * v + 1].bandpass (sr, e.fb[v] * (2.0 - m), 6.0);
                    }
        }

        double sr = 48000.0;
        std::array<float, kNumParams> prm {};
        std::array<Ev, kEv> ev;
        sk::Rng rng;
        sk::Fdn8 fdn;
        sk::Limiter limiter;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Pan panBedL, panBedR, panCentre;
        sk::Biquad slipBq[2];
        sk::Env envOut;

        int ctl = 0, applied = -1, happenings = 0, lastKind = -1;
        bool there = false, slipping = false, popDone = false, goingThere = false;
        double slipT = 0.0, slipLen = 4.0, slipG = 1.0, slipGT = 1.0, slipC = 0.01, slipLpHz = 18000.0, pressure = 0.0, hallBoost = 1.0;
        double popEnv = 0.0, popPh = 0.0, popDec = 0.999, pressPh = 0.0, pBrown = 0.0;
        double decStep = 0.999, decTick = 0.99, decThud = 0.9999;
        double creepPh = 0.0, creepShape = 0.0, nearEff = 0.0, lastAge = 99.0, clock = 0.0;
        double wetGate = 1.0, gateT = 1.0, gateHold = 2.0;
        double dph[10] {}, brown = 0.0, brownLp = 0.0, droneLpL = 0.0, droneLpR = 0.0;
        double droneHz = 49.0, droneC = 0.05, humG = 0.4, droneG = 0.0, beatRatio = 0.01, beatAmt = 0.1, driftNow = 1.0;
        double hallOut = 0.6, dryG = 1.0, outGain = 0.8, outLvl = 0.0;
        // 1.5: click-free chamber changes and the weird ones
        double swG = 1.0, swTgt = 1.0, hbNow = 1.0, dimS = 0.4, wrongS = 0.15;
        int swPhase = 0, swPending = -1;
        sk::Ring inRing, revRing, warpRing;
        sk::Shifter gh[2];
        double ghostAmt = 0.0, backAmt = 0.0, warpAmt = 0.0, stuckAmt = 0.0;
        double warpPh = 0.0, warpPh2 = 0.0, warpD = 0.0, ghPh = 0.0, revPh = 0.0;
        double stuckT = 0.0, stuckHold = 3.0, stuckNow = 0.0;
    };
}
