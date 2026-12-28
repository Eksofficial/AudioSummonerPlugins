#pragma once

// Conflux engine (plain C++, no JUCE): a Ritual of up to 12 Invocations on a ring plus a parallel
// lane of 3, Omens passed between them, 22 Bindings, 8 Sigils, 4 macros, an X/Y pad, a master row
// and one shared tempo clock.
//
//   Order     clockwise round the ring (place 1 first); an Invocation stands once (ring before lane).
//   Control   every kCtl samples: clock, macros / pad (smoothed), Sigils, bleed, Bindings, then
//             control() of the Invocations that stand (only those, for CPU). Omens read by Bindings,
//             Sigils and bleed are the previous tick's, so nothing can loop inside a tick.
//   Latency   the limiter's look-ahead, plus Gate's maximum look-ahead (2 ms) while Gate stands: the
//             path holding Gate is padded to that maximum, the other path and the dry path of the
//             master Mix are delayed by it, so every path is aligned to the reported latency.
// No allocation in process().

#include "ConfluxCommon.h"
#include "ConfluxView.h"
#include "InvCore.h"
#include "InvTime.h"
#include "InvMore.h"
#include <vector>

namespace cfx
{
    namespace detail
    {
        // seed() where an Invocation has one
        template <class T> auto seedIf (T& m, uint32_t s, int) -> decltype (m.seed (s), void()) { m.seed (s); }
        template <class T> void seedIf (T&, uint32_t, long) {}

        // a short stereo delay (fixed capacity, set in prepare)
        struct Delay2
        {
            std::vector<double> l, r;
            int pos = 0, cap = 1;
            void init (int n) { cap = std::max (1, n + 1); l.assign ((size_t) cap, 0.0); r.assign ((size_t) cap, 0.0); pos = 0; }
            void clear() { std::fill (l.begin(), l.end(), 0.0); std::fill (r.begin(), r.end(), 0.0); pos = 0; }
            inline void process (double& a, double& b, int d)
            {
                l[(size_t) pos] = a; r[(size_t) pos] = b;
                int rd = pos - std::min (std::max (d, 0), cap - 1); if (rd < 0) rd += cap;
                a = l[(size_t) rd]; b = r[(size_t) rd];
                if (++pos >= cap) pos = 0;
            }
        };

        // periodic Catmull-Rom through 8 points (x = 0..1 loops)
        inline double curveLoop (const double* c, double x)
        {
            const double u = (x - std::floor (x)) * 8.0;
            const int i = std::min (7, (int) u);
            const double f = u - i;
            const double p0 = c[(i + 7) & 7], p1 = c[i], p2 = c[(i + 1) & 7], p3 = c[(i + 2) & 7];
            const double y = p1 + 0.5 * f * (p2 - p0 + f * (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3 + f * (3.0 * (p1 - p2) + p3 - p0)));
            return clampd (y, 0.0, 1.0);
        }
        // the same 8 points as a transfer curve (x = 0..1, ends held)
        inline double curveMap (const double* c, double x)
        {
            const double u = clampd (x, 0.0, 1.0) * 7.0;
            const int i = std::min (6, (int) u);
            const double f = u - i;
            const double p0 = c[std::max (0, i - 1)], p1 = c[i], p2 = c[i + 1], p3 = c[std::min (7, i + 2)];
            const double y = p1 + 0.5 * f * (p2 - p0 + f * (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3 + f * (3.0 * (p1 - p2) + p3 - p0)));
            return clampd (y, 0.0, 1.0);
        }
    }

    //==========================================================================
    // Sigils: movers, value 0..1. Heartbeat, Hunger, Pact and Omen follow the sound (their shape and sync
    // are a post stage); Whisper, Eclipse, Tide and Scribe run on their own phase (free or on the beat).
    struct Sigil
    {
        enum { tHeartbeat = 0, tHunger, tWhisper, tEclipse, tPact, tTide, tOmen, tScribe };
        double v = 0.5, nat = 0.5, ph = 0.0, tgt = 0.5, timer = 0.0, hold = 0.5, walk = 0.5, lastPh = 0.0;
        sk::Rng rng;
        void reset (int i) { v = nat = tgt = hold = walk = 0.5; ph = lastPh = 0.17 * i; timer = 0.0; }

        static bool followsSound (int type) { return type == tHeartbeat || type == tHunger || type == tPact || type == tOmen; }
        static double freeHz (double rate) { return 0.02 * std::pow (1000.0, clampd (rate * 0.01, 0.0, 1.0)); }

        // rate: 0..100 (effective), shape: kSigilShapes, sync: kSyncNames index
        void update (int type, double dt, double rate, int shape, int sync, const Clock& clk,
                     double inEnv, double omenAvg, double omenSrc, const double* curve)
        {
            const double r01 = clampd (rate * 0.01, 0.0, 1.0);
            const bool synced = sync > 0;
            const double hz = clk.hz (sync, freeHz (rate));
            bool wrap = false;
            if (synced)
            {
                const double p = clk.phase (sync);
                wrap = p < lastPh;
                ph = lastPh = p;
            }
            else
            {
                ph += dt * hz;
                if (ph >= 1.0) { ph -= std::floor (ph); wrap = true; }
                lastPh = ph;
            }
            const double x = std::min (1.0, inEnv * 4.0);
            switch (type)
            {
                case tHeartbeat: nat += (x - nat) * (1.0 - std::exp (-dt * (2.0 + 8.0 * r01))); break;
                case tHunger:    { const bool quiet = inEnv < 0.01; nat = clampd (nat + dt * (0.02 + 0.2 * r01) * (quiet ? 1.0 : -4.0), 0.0, 1.0); break; }
                case tWhisper:
                    if (synced) { if (wrap) tgt = rng.uni(); }
                    else { timer -= dt; if (timer <= 0.0) { tgt = rng.uni(); timer = (0.3 + rng.uni() * 1.2) / (1.9 * hz); } }
                    nat += (tgt - nat) * (1.0 - std::exp (-dt * 3.16 * hz));
                    break;
                case tEclipse:   { const double s = 0.5 + 0.5 * std::sin (sk::twoPi * ph); nat = s * s * (3.0 - 2.0 * s); break; }
                case tPact:      nat += (0.7 * x + 0.3 * omenAvg - nat) * (1.0 - std::exp (-dt * (4.0 + 20.0 * r01))); break;
                case tTide:      nat = 0.5 + 0.5 * std::sin (sk::twoPi * ph); break;
                case tOmen:      nat += (omenSrc - nat) * (1.0 - std::exp (-dt * (1.0 + 30.0 * r01))); break;
                default:         nat = detail::curveLoop (curve, ph); break;          // Scribe
            }
            nat = clampd (nat, 0.0, 1.0);

            const bool follows = followsSound (type);
            switch (shape)
            {
                case 1:      // Random: a smoothed sample-and-hold walk, one step per cycle
                    if (wrap) { walk = clampd ((follows ? nat : walk) + rng.bip() * 0.45, 0.0, 1.0); hold = walk; }
                    v += (hold - v) * (1.0 - std::exp (-dt * 4.0 * hz));
                    break;
                case 2:      // Step: 8 levels (held per division when synced and following the sound)
                    if (follows && synced) { if (wrap) hold = nat; }
                    else hold = nat;
                    v = std::round (hold * 7.0) / 7.0;
                    break;
                case 3:      // Curve: the Scribe's points as the wave (or as a transfer curve for the followers)
                    v = follows ? detail::curveMap (curve, nat) : detail::curveLoop (curve, ph);
                    break;
                default:     // Smooth: the natural behaviour (followers held per division when synced)
                    if (follows && synced) { if (wrap) hold = nat; v += (hold - v) * (1.0 - std::exp (-dt * 8.0 * hz)); }
                    else v = nat;
                    break;
            }
            v = clampd (v, 0.0, 1.0);
        }
    };

    //==========================================================================
    class Dsp
    {
    public:
        using View = cfx::View;

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            vd.prepare (sr); ec.prepare (sr); co.prepare (sr); mn.prepare (sr); ds.prepare (sr);
            dp.prepare (sr); vl.prepare (sr); fg.prepare (sr); sp.prepare (sr);
            ht.prepare (sr); st.prepare (sr); rd.prepare (sr); sl.prepare (sr);
            cl.prepare (sr); ae.prepare (sr); orb.prepare (sr); tr.prepare (sr); rs.prepare (sr); gt.prepare (sr);
            limiter.prepareBassSafe (sr);
            maxLook = std::max ((int) std::ceil (0.002 * sr), gt.maxLookSamples());
            gatePad.init (maxLook); otherPad.init (maxLook); dryPad.init (maxLook);
            inEnv.set (sr, 0.005, 0.2); outEnv.set (sr, 0.01, 0.2);
            static const double bandHz[8] = { 60.0, 150.0, 350.0, 800.0, 1800.0, 4000.0, 8000.0, 14000.0 };
            for (int i = 0; i < 8; ++i) { bandF[i].bandpass (sr, std::min (bandHz[i], sr * 0.42), 1.4); bandE[i].set (sr, 0.005, 0.15); }
            clk.sr = sr;
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = kParams[i].def;
            regenerate (seedNow);
            updateOrder();
            reset();
            control();
        }
        void reset()
        {
            vd.reset(); ec.reset(); co.reset(); mn.reset(); ds.reset(); dp.reset(); vl.reset(); fg.reset(); sp.reset();
            ht.reset(); st.reset(); rd.reset(); sl.reset(); cl.reset(); ae.reset(); orb.reset(); tr.reset(); rs.reset(); gt.reset();
            limiter.reset();
            gatePad.clear(); otherPad.clear(); dryPad.clear();
            for (int i = 0; i < kSigils; ++i) { sig[(size_t) i].reset (i); sigRateMod[i] = 0.0; }
            for (int i = 0; i < 6; ++i) { eqL[i].reset(); }
            for (int i = 0; i < 8; ++i) { bandF[i].reset(); bandE[i].v = 0.0; bandV[i] = 0.0; }
            inEnv.v = outEnv.v = 0.0; ctl = 0; matchIn = matchOut = 0.0; matchG = matchT = 1.0;
            for (int m = 0; m < kMacros; ++m) macroS[m] = prm[(size_t) macroParam (m)] * 0.01;
            padXS = prm[pPadX] * 0.01; padYS = prm[pPadY] * 0.01;
            smoothedInit = true;
            for (int i = 0; i < kNumInv; ++i) wasPresent[i] = present[i];
        }
        // the limiter's look-ahead, plus Gate's maximum look-ahead while Gate stands
        int getLatencySamples() const { return limiter.latency() + (gateWhere != 0 ? maxLook : 0); }
        int maxLatencySamples() const { return limiter.latency() + maxLook; }
        void setOutput (sk::OutMode, double) {}
        void regenerate (unsigned int seed)
        {
            seedNow = seed;
            for (int i = 0; i < kNumInv; ++i) seedInv (i);
            for (int i = 0; i < kSigils; ++i) sig[(size_t) i].rng.seed (seed + 11u * (unsigned) (i + 1));
        }
        void command (int c) { if (c == cmdPurify) co.purifyNow = true; }
        void setParams (const float* v)
        {
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            updateOrder();
        }
        void setTransport (double b, double p, bool playing)
        {
            hostBpm = b > 1.0 ? b : 120.0; hostPpq = p; hostPlaying = playing; sinceTransport = 0;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (--ctl <= 0) { ctl = kCtl; control(); }
            ++sinceTransport;
            const double mono = 0.5 * (inL + inR);
            inEnv.process (mono);
            for (int i = 0; i < 8; ++i) bandE[i].process (bandF[i].process (mono));
            double l = inL, r = inR;

            for (int k = 0; k < nOrder; ++k)
            {
                const int inv = order[k];
                const double il = l, ir = r;
                runInv (inv, l, r);
                if (suppTargeted && inv == suppInv)
                {
                    const double g = sp.step (std::max (std::abs (l), std::abs (r)));
                    l = il + (l - il) * g; r = ir + (r - ir) * g;
                }
            }
            if (nLane > 0)                       // the parallel lane hears the input and is added to the ring
            {
                double ll = inL, lr = inR;
                for (int k = 0; k < nLane; ++k)
                {
                    const int inv = laneOrder[k];
                    const double il = ll, ir = lr;
                    runInv (inv, ll, lr);
                    if (suppTargeted && inv == suppInv)
                    {
                        const double g = sp.step (std::max (std::abs (ll), std::abs (lr)));
                        ll = il + (ll - il) * g; lr = ir + (lr - ir) * g;
                    }
                }
                if (gateWhere == 1) otherPad.process (ll, lr, maxLook);      // align the path without Gate
                else if (gateWhere == 2) otherPad.process (l, r, maxLook);
                l += ll * laneLevel; r += lr * laneLevel;
            }

            // master row: three bands, pan, width
            if (eqOn[0]) { l = eqL[0].process (l); r = eqL[1].process (r); }
            if (eqOn[1]) { l = eqL[2].process (l); r = eqL[3].process (r); }
            if (eqOn[2]) { l = eqL[4].process (l); r = eqL[5].process (r); }
            if (panOn) { panGL += (panTL - panGL) * 0.002; panGR += (panTR - panGR) * 0.002; l *= panGL; r *= panGR; }
            if (widthOn) { widthG += (widthT - widthG) * 0.002; const double m = 0.5 * (l + r), s = 0.5 * (l - r) * widthG; l = m + s; r = m - s; }

            double dl = inL, dr = inR;
            if (gateWhere != 0) dryPad.process (dl, dr, maxLook);
            double ol = dl * (1.0 - mix) + l * mix, orr = dr * (1.0 - mix) + r * mix;
            // Match Loudness: the ring and lane lose level (reverbs, filters, compressors), so the output is brought back to the
            // loudness of the input, slowly (about 0.4 s to measure, 0.3 s to follow), by at most -24 / +15 dB; held while the input is silent
            if (matchOn && (nOrder + nLane) > 0 && mix > 0.0)
            {
                matchIn += (0.5 * (inL * inL + inR * inR) - matchIn) * matchK;   // 1.19.3: the same measure as the output (a mono sum read far too low for wide or out-of-phase input)
                const double o = 0.5 * (ol * ol + orr * orr);
                matchOut += (o - matchOut) * matchK;
                if (matchIn > 1.0e-6 && matchOut > 1.0e-9) matchT = std::clamp (std::sqrt (matchIn / matchOut), 0.0631, 5.6);   // -24 dB to +15 dB (was -6)
            }
            else matchT = 1.0;
            matchG += (matchT - matchG) * matchF;
            if (matchT == 1.0 && std::abs (matchG - 1.0) < 1.0e-6) matchG = 1.0;      // an empty ring, or Mix 0, stays exactly the input
            ol *= matchG; orr *= matchG;
            ol *= outGain; orr *= outGain;
            for (int i = 0; i < 8; ++i) out[i] = 0.0;
            limiter.process (ol, orr, out[0], out[1]);
            outEnv.process (std::max (std::abs (out[0]), std::abs (out[1])));
            peakL = std::max (peakL, std::abs (out[0])); peakR = std::max (peakR, std::abs (out[1]));
        }

        void fillView (View& v) const
        {
            for (int i = 0; i < kSlots; ++i) { v.slot[i] = -1; v.omen[i][0] = v.omen[i][1] = 0.0f; }
            for (int k = 0; k < nOrder && k < kSlots; ++k)
            {
                const int inv = order[k];
                v.slot[k] = inv;
                v.omen[k][0] = (float) omenOf (inv, 0); v.omen[k][1] = (float) omenOf (inv, 1);
            }
            for (int i = 0; i < kLanes; ++i)
            {
                v.lane[i] = i < nLane ? laneOrder[i] : -1;
                v.laneOmen[i][0] = i < nLane ? (float) omenOf (laneOrder[i], 0) : 0.0f;
                v.laneOmen[i][1] = i < nLane ? (float) omenOf (laneOrder[i], 1) : 0.0f;
            }
            for (int s = 0; s < kSigils; ++s)
            {
                v.sig[s] = (float) sig[(size_t) s].v;
                for (int k = 0; k < 3; ++k)
                {
                    const int t = (int) std::lround (prm[(size_t) sigTargetParam (s, k)]);
                    v.sigTarget[s][k] = (t >= 1 && t <= kNumTargets) ? targetInv (t - 1) : -1;
                }
            }
            for (int b = 0; b < kBinds; ++b) v.bindOn[b] = bindActive[b];
            for (int i = 0; i < 8; ++i) v.bands[i] = (float) bandV[i];
            v.inLevel = (float) std::min (1.0, inEnv.v * 3.0);
            v.outLevel = (float) std::min (1.0, outEnv.v * 1.5);
            v.outL = (float) std::min (1.0, peakL); v.outR = (float) std::min (1.0, peakR);
            peakL = peakR = 0.0;
            v.rot = (float) co.omRot; v.gr = (float) sp.omWeight;
            v.suppTarget = suppTargeted ? suppInv : -1;
            v.beat = (float) (clk.beat - std::floor (clk.beat));
            v.bpm = (float) clk.bpm;
            v.playing = clk.playing;
            for (int m = 0; m < kMacros; ++m) v.macro[m] = (float) macroS[m];
            v.padX = (float) padXS; v.padY = (float) padYS;
            v.ticks = ticks;
        }

        // for tests and the editor
        bool isPresent (int inv) const { return present[inv]; }
        double omen (int inv, int k) const { return present[inv] ? omenOf (inv, k) : 0.0; }
        double effective (int p) const { return e[p]; }
        double sigilValue (int s) const { return sig[(size_t) s].v; }
        const Clock& clock() const { return clk; }

    private:
        //======================================================================
        inline void runInv (int inv, double& l, double& r)
        {
            switch (inv)
            {
                case iVoid:   vd.process (l, r); break;
                case iEcho:   ec.process (l, r); break;
                case iCorr:   co.process (l, r); break;
                case iMany:   mn.process (l, r); break;
                case iDist:   ds.process (l, r); break;
                case iDisp:   dp.process (l, r); break;
                case iVeil:   vl.process (l, r); break;
                case iFrag:   fg.process (l, r); break;
                case iSupp:   // Suppression acts on everything that passes it unless it is restraining one Invocation
                    if (! (suppTargeted && suppInRing)) { const double g = sp.step (std::max (std::abs (l), std::abs (r))); l *= g; r *= g; }
                    break;
                case iHalt:    ht.process (l, r); break;
                case iStammer: st.process (l, r); break;
                case iRend:    rd.process (l, r); break;
                case iStill:   sl.process (l, r); break;
                case iClang:   cl.process (l, r); break;
                case iAether:  ae.process (l, r); break;
                case iOrbit:   orb.process (l, r); break;
                case iTremor:  tr.process (l, r); break;
                case iReson:   rs.process (l, r); break;
                default:       gt.process (l, r); gatePad.process (l, r, gatePadLen); break;   // Gate, padded to the maximum look-ahead
            }
        }

        double omenOf (int inv, int k) const
        {
            switch (inv)
            {
                case iVoid:    return k ? vd.omHunger : vd.omHollow;
                case iEcho:    return k ? ec.omAge : ec.omGhosts;
                case iCorr:    return k ? co.omSpark : co.omRot;
                case iMany:    return k ? mn.omUnrest : mn.omCrowd;
                case iDist:    return k ? ds.omPull : ds.omBend;
                case iDisp:    return k ? dp.omDrift : dp.omPlane;
                case iVeil:    return k ? vl.omAperture : vl.omConcealed;
                case iFrag:    return k ? fg.omSpill : fg.omShards;
                case iSupp:    return k ? sp.omBreath : sp.omWeight;
                case iHalt:    return ht.om[k];
                case iStammer: return st.om[k];
                case iRend:    return rd.om[k];
                case iStill:   return sl.om[k];
                case iClang:   return cl.om[k];
                case iAether:  return ae.om[k];
                case iOrbit:   return orb.om[k];
                case iTremor:  return tr.om[k];
                case iReson:   return rs.om[k];
                default:       return gt.om[k];
            }
        }

        void seedInv (int inv)
        {
            const uint32_t s = seedNow + 97u * (uint32_t) inv;
            switch (inv)
            {
                case iVoid:    detail::seedIf (vd, s, 0); break;
                case iEcho:    detail::seedIf (ec, seedNow, 0); break;        // 1.1.1 seeding for the original four
                case iCorr:    detail::seedIf (co, seedNow + 1u, 0); break;
                case iMany:    detail::seedIf (mn, seedNow + 2u, 0); break;
                case iDist:    detail::seedIf (ds, s, 0); break;
                case iDisp:    detail::seedIf (dp, s, 0); break;
                case iVeil:    detail::seedIf (vl, s, 0); break;
                case iFrag:    detail::seedIf (fg, seedNow + 3u, 0); break;
                case iSupp:    detail::seedIf (sp, s, 0); break;
                case iHalt:    detail::seedIf (ht, s, 0); break;
                case iStammer: detail::seedIf (st, s, 0); break;
                case iRend:    detail::seedIf (rd, s, 0); break;
                case iStill:   detail::seedIf (sl, s, 0); break;
                case iClang:   detail::seedIf (cl, s, 0); break;
                case iAether:  detail::seedIf (ae, s, 0); break;
                case iOrbit:   detail::seedIf (orb, s, 0); break;
                case iTremor:  detail::seedIf (tr, s, 0); break;
                case iReson:   detail::seedIf (rs, s, 0); break;
                default:       detail::seedIf (gt, s, 0); break;
            }
        }
        void resetInv (int inv)
        {
            switch (inv)
            {
                case iVoid:    vd.reset(); break;
                case iEcho:    ec.reset(); break;
                case iCorr:    co.reset(); break;
                case iMany:    mn.reset(); break;
                case iDist:    ds.reset(); break;
                case iDisp:    dp.reset(); break;
                case iVeil:    vl.reset(); break;
                case iFrag:    fg.reset(); break;
                case iSupp:    sp.reset(); break;
                case iHalt:    ht.reset(); break;
                case iStammer: st.reset(); break;
                case iRend:    rd.reset(); break;
                case iStill:   sl.reset(); break;
                case iClang:   cl.reset(); break;
                case iAether:  ae.reset(); break;
                case iOrbit:   orb.reset(); break;
                case iTremor:  tr.reset(); break;
                case iReson:   rs.reset(); break;
                default:       gt.reset(); gatePad.clear(); break;
            }
            seedInv (inv);
        }
        void controlInv (int inv)
        {
            switch (inv)
            {
                case iVoid:    vd.control (e, clk); break;
                case iEcho:    ec.control (e, clk); break;
                case iCorr:    co.control (e, clk); break;
                case iMany:    mn.control (e, clk); break;
                case iDist:    ds.control (e, clk); break;
                case iDisp:    dp.control (e, clk); break;
                case iVeil:    vl.control (e, clk); break;
                case iFrag:    fg.control (e, clk); break;
                case iSupp:    sp.control (e, clk); break;
                case iHalt:    ht.control (e, clk); break;
                case iStammer: st.control (e, clk); break;
                case iRend:    rd.control (e, clk); break;
                case iStill:   sl.control (e, clk); break;
                case iClang:   cl.control (e, clk); break;
                case iAether:  ae.control (e, clk); break;
                case iOrbit:   orb.control (e, clk); break;
                case iTremor:  tr.control (e, clk); break;
                case iReson:   rs.control (e, clk); break;
                default:       gt.control (e, clk); break;
            }
        }

        // the ring and lane from the slot parameters (also called from setParams, so the latency is known at once)
        void updateOrder()
        {
            const int oldN = nOrder, oldL = nLane;
            int oldOrder[kSlots], oldLane[kLanes];
            std::copy (order, order + kSlots, oldOrder); std::copy (laneOrder, laneOrder + kLanes, oldLane);
            bool used[kNumInv] = {};
            nOrder = 0;
            for (int s = 0; s < kSlots; ++s)
            {
                const int v = (int) std::lround (prm[(size_t) (pSlot0 + s)]);
                if (v < 1 || v > kNumInv || used[v - 1]) continue;
                used[v - 1] = true; order[nOrder++] = v - 1;
            }
            const bool gateRing = used[iGate];
            nLane = 0;
            for (int s = 0; s < kLanes; ++s)
            {
                const int v = (int) std::lround (prm[(size_t) (pLane0 + s)]);
                if (v < 1 || v > kNumInv || used[v - 1]) continue;
                used[v - 1] = true; laneOrder[nLane++] = v - 1;
            }
            for (int i = 0; i < kNumInv; ++i) present[i] = used[i];
            suppInRing = false;
            for (int k = 0; k < nOrder; ++k) if (order[k] == iSupp) suppInRing = true;
            gateWhere = gateRing ? 1 : (used[iGate] ? 2 : 0);
            bool same = oldN == nOrder && oldL == nLane;
            for (int k = 0; same && k < nOrder; ++k) same = oldOrder[k] == order[k];
            for (int k = 0; same && k < nLane; ++k) same = oldLane[k] == laneOrder[k];
            if (! same) ctl = 0;             // a new Ritual: control at the next sample
        }

        static void addMod (double* e, int p, double amount)
        {
            const auto& I = kParams[p];
            e[p] = clampd (e[p] + amount, I.lo, I.hi);
        }
        static int targetParamOf (float value)
        {
            const int t = (int) std::lround (value);
            if (t < 1 || t > kNumTargets) return -1;
            const int p = kTargetParam[t - 1];
            return kParams[p].kind == 0 ? p : -1;          // only continuous controls are modulated
        }

        void control()
        {
            ++ticks;
            const double dt = kCtl / sr;

            // Invocations that came back are fresh (no stale tails)
            for (int i = 0; i < kNumInv; ++i)
            {
                if (present[i] && ! wasPresent[i]) resetInv (i);
                wasPresent[i] = present[i];
            }

            // the clock
            const bool syncHost = prm[pSyncHost] > 0.5f;
            clk.sr = sr;
            if (syncHost && hostPlaying)
            {
                clk.bpm = hostBpm;
                clk.beat = hostPpq + (double) sinceTransport / sr * hostBpm / 60.0;
            }
            else
            {
                clk.bpm = syncHost ? hostBpm : clampd (prm[pBpm], 20.0, 400.0);
                clk.beat += dt * clk.bpm / 60.0;
                if (clk.beat > 1.0e7) clk.beat -= 1.0e7;
            }
            clk.playing = syncHost && hostPlaying;

            // macros and the pad, smoothed (the host sets them in steps)
            const double a = smoothedInit ? 1.0 : 1.0 - std::exp (-dt / 0.03);
            smoothedInit = false;
            for (int m = 0; m < kMacros; ++m) macroS[m] += (prm[(size_t) macroParam (m)] * 0.01 - macroS[m]) * a;
            padXS += (prm[pPadX] * 0.01 - padXS) * a;
            padYS += (prm[pPadY] * 0.01 - padYS) * a;

            for (int i = 0; i < kNumParams; ++i) e[i] = prm[(size_t) i];
            for (int m = 0; m < kMacros; ++m)
                for (int k = 0; k < 2; ++k)
                {
                    const int p = targetParamOf (prm[(size_t) macroTargetParam (m, k)]);
                    const double d = prm[(size_t) macroDepthParam (m, k)] * 0.01;
                    if (p >= 0 && d != 0.0) addMod (e, p, d * macroS[m] * (kParams[p].hi - kParams[p].lo));
                }
            for (int j = 0; j < kPadDest; ++j)
            {
                const int p = targetParamOf (prm[(size_t) padTargetParam (j)]);
                const double d = prm[(size_t) padDepthParam (j)] * 0.01;
                if (p < 0 || d == 0.0) continue;
                const int ax = (int) std::lround (prm[(size_t) padAxisParam (j)]);
                const double x = ax == 0 ? padXS : (ax == 1 ? padYS : 0.5 * (padXS + padYS));
                addMod (e, p, d * x * (kParams[p].hi - kParams[p].lo));
            }

            // the step Patterns: independent of any Invocation. One can lend its steps to the Stammer, the Halt or the Tremor
            // (replacing that effect's own sequence), or push any control up and down with its steps.
            {
                static const double kStepBeats[6] = { 1.0, 0.5, 0.25, 0.125, 1.0 / 3.0, 1.0 / 6.0 };
                for (int j = 0; j < kPatterns; ++j)
                {
                    const int drive = (int) std::lround (prm[(size_t) patParam (j, 1)]);
                    const int mask = (int) std::lround (prm[(size_t) patParam (j, 0)]) & 0xffff;
                    const double sb = kStepBeats[std::max (0, std::min (5, (int) std::lround (prm[(size_t) patParam (j, 4)])))];
                    const double pos = clk.beat / sb;
                    const long absStep = (long) std::floor (pos);
                    const int len = std::max (1, std::min (16, (int) std::lround (prm[(size_t) patExtraParam (j, 0)])));
                    const int rot = std::max (0, std::min (15, (int) std::lround (prm[(size_t) patExtraParam (j, 1)])));
                    const double chance = prm[(size_t) patExtraParam (j, 2)] * 0.01;
                    const int shape = std::max (0, std::min (3, (int) std::lround (prm[(size_t) patExtraParam (j, 3)])));
                    const int step = (int) (((absStep % len) + len) % len);
                    const int idx = (step + len - (rot % len)) % len;
                    double lit = ((mask >> idx) & 1) ? 1.0 : 0.0;
                    if (lit > 0.0 && chance < 0.9999)   // a fixed hash of the step number: a chance that repeats the same way each time the song plays
                    {
                        unsigned h = (unsigned) (absStep * 2654435761L) ^ (unsigned) (j * 40503 + 977);
                        h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
                        if ((double) (h & 0xffff) / 65536.0 >= chance) lit = 0.0;
                    }
                    const double u = pos - (double) absStep;
                    const double sh = shape == 0 ? 1.0 : (shape == 1 ? u : (shape == 2 ? 1.0 - u : (u < 0.25 ? 1.0 : 0.0)));
                    const double goal = lit * sh;
                    const double sm = prm[(size_t) patParam (j, 5)] * 0.01;
                    patS[j] += (goal - patS[j]) * (sm < 0.01 ? 1.0 : 1.0 - std::exp (-dt / (0.002 + 0.12 * sm)));
                    int lent = mask;   // (the Stammer, Halt and Tremor play 16 steps of their own: Length and Rotate reshape what is lent to them)
                    if (len < 16 || rot != 0)
                    {
                        lent = 0;
                        for (int s = 0; s < 16; ++s) if ((mask >> ((((s % len) + len) - (rot % len)) % len)) & 1) lent |= 1 << s;
                    }
                    if (drive == 1) { e[pStUseSeq] = 1.0; e[pStLen] = 0.0; e[pStSeq0] = lent; }
                    else if (drive == 2) { e[pHtUseSeq] = 1.0; e[pHtSeq] = lent; }
                    else if (drive == 3) { e[pTrUseSeq] = 1.0; e[pTrSeq] = lent; }
                    else if (drive == 4)
                    {
                        const int p = targetParamOf (prm[(size_t) patParam (j, 2)]);
                        const double d = prm[(size_t) patParam (j, 3)] * 0.01;
                        if (p >= 0 && d != 0.0) addMod (e, p, d * patS[j] * (kParams[p].hi - kParams[p].lo));
                    }
                }
            }

            // Sigils (their rate as modulated on the previous tick)
            double omenAvg = 0.0;
            for (int k = 0; k < nOrder; ++k) omenAvg += omenOf (order[k], 0);
            omenAvg = nOrder > 0 ? omenAvg / nOrder : 0.0;
            double omenSrc = 0.0;
            {
                const int src = (int) std::lround (prm[pSgOmenSrc]);
                if (src <= 0)
                {
                    int n = 0;
                    for (int i = 0; i < kNumInv; ++i) if (present[i]) { omenSrc += omenOf (i, 0); ++n; }
                    omenSrc = n > 0 ? omenSrc / n : 0.0;
                }
                else
                {
                    const int inv = (src - 1) / 2, k = (src - 1) % 2;
                    omenSrc = (inv < kNumInv && present[inv]) ? omenOf (inv, k) : 0.0;
                }
            }
            double curve[8];
            for (int i = 0; i < 8; ++i) curve[i] = clampd (prm[(size_t) (pSgCurve0 + i)] * 0.01, 0.0, 1.0);
            for (int s = 0; s < kSigils; ++s)
            {
                const int rp = sigRateParam (s);
                const double rate = clampd (e[rp] + sigRateMod[s], kParams[rp].lo, kParams[rp].hi);
                sig[(size_t) s].update (s, dt, rate, (int) std::lround (prm[(size_t) sigShapeParam (s)]),
                                        (int) std::lround (prm[(size_t) sigSyncParam (s)]), clk, inEnv.v, omenAvg, omenSrc, curve);
            }
            // the Eclipse opens and closes the other seven
            const double eclGate = prm[pEclGate] * 0.01;
            const double gateAmt = 1.0 - eclGate * (1.0 - sig[Sigil::tEclipse].v);
            double nextRateMod[kSigils] {};
            for (int s = 0; s < kSigils; ++s)
                for (int k = 0; k < 3; ++k)
                {
                    const int p = targetParamOf (prm[(size_t) sigTargetParam (s, k)]);
                    const double depth = prm[(size_t) sigDepthParam (s, k)] * 0.01 * (s == Sigil::tEclipse ? 1.0 : gateAmt);
                    if (p < 0 || depth == 0.0) continue;
                    const double amt = depth * (2.0 * sig[(size_t) s].v - 1.0) * 0.5 * (kParams[p].hi - kParams[p].lo);
                    bool isRate = false;
                    for (int q = 0; q < kSigils; ++q) if (p == sigRateParam (q)) { nextRateMod[q] += amt; isRate = true; }
                    if (! isRate) addMod (e, p, amt);
                }
            for (int s = 0; s < kSigils; ++s) sigRateMod[s] = nextRateMod[s];

            // neighbours on the ring stir each other's Omens in
            const double bleed = prm[pBleed] * 0.01;
            if (bleed > 0.0 && nOrder > 1)
                for (int k = 0; k < nOrder; ++k)
                {
                    double sum = 0.0; int n = 0;
                    if (k > 0) { sum += omenOf (order[k - 1], 0); ++n; }
                    if (k + 1 < nOrder) { sum += omenOf (order[k + 1], 0); ++n; }
                    const int p = bleedParam (order[k]);
                    addMod (e, p, (sum / n - 0.5) * bleed * 0.4 * (kParams[p].hi - kParams[p].lo));
                }

            // Bindings: both Invocations must stand in the ring or the lane
            for (int b = 0; b < kBinds; ++b)
                bindActive[b] = prm[(size_t) (pBind0 + b)] > 0.5f && present[kBindDefs[b].from] && present[kBindDefs[b].to];
            const bool* B = bindActive;
            vd.sendBoost   = B[0] ? 1.0 + 1.2 * ec.omAge : 1.0;
            vl.rotIn       = B[1] ? co.omRot : 0.0;
            mn.shardsIn    = B[2] ? fg.omShards : 0.0;
            vd.hungerAdd   = (B[3] ? 0.7 * sp.omWeight : 0.0) + (B[10] ? 0.5 * ht.om[0] : 0.0);
            fg.echoL       = B[4] ? &ec.ringL : nullptr;
            fg.echoR       = B[4] ? &ec.ringR : nullptr;
            ds.pullIn      = B[5] ? vd.omHollow : -1.0;
            ec.rotIn       = B[6] ? co.omRot : 0.0;
            dp.crowdIn     = B[7] ? mn.omCrowd : 0.0;
            sp.concealedIn = B[8] ? vl.omConcealed : 0.0;
            vd.widthSel    = B[9] ? dp.omPlane : 0.5;
            fg.densityAdd  = B[11] ? st.om[1] : 0.0;
            co.rotAdd      = B[12] ? rd.om[0] * std::min (1.0, inEnv.v * 8.0) : 0.0;   // a tear adds rot while sound passes (not in silence)
            cl.pitchIn     = B[13] ? ec.omGhosts : 0.0;
            ae.riseAdd     = std::min (1.0, (B[14] ? vd.omHollow : 0.0) + (B[20] ? sl.om[0] : 0.0));
            rs.exciteIn    = B[15] ? cl.ringOut : 0.0;
            orb.angleIn    = B[16] ? dp.omPlane : 0.0;
            gt.threshAdd   = B[17] ? 12.0 * sp.omWeight : 0.0;
            sl.holdIn      = B[18] ? ec.omGhosts : 0.0;
            orb.widthAdd   = B[19] ? mn.omCrowd : 0.0;
            tr.phaseIn     = B[21] ? orb.om[0] : 0.0;

            // Suppression's target: Void .. Fragmentation, only while Suppression stands in the ring
            const int t = (int) std::lround (e[pSpTarget]);
            suppInv = t - 1;
            suppTargeted = suppInRing && t >= 1 && suppInv >= 0 && suppInv < iSupp && present[suppInv];

            for (int i = 0; i < kNumInv; ++i) if (present[i]) controlInv (i);
            gatePadLen = std::max (0, maxLook - gt.lookSamples());

            // master row
            const double lo = e[pMasLow], mi = e[pMasMid], hi = e[pMasHigh], mf = e[pMasMidFreq];
            eqOn[0] = lo != 0.0; eqOn[1] = mi != 0.0; eqOn[2] = hi != 0.0;
            if (eqOn[0] && lo != lastEq[0]) { eqL[0].lowShelf (sr, 120.0, lo); copyCoef (eqL[1], eqL[0]); }
            if (eqOn[1] && (mi != lastEq[1] || mf != lastEq[3])) { eqL[2].peaking (sr, mf, 0.8, mi); copyCoef (eqL[3], eqL[2]); }
            if (eqOn[2] && hi != lastEq[2]) { eqL[4].highShelf (sr, 6000.0, hi); copyCoef (eqL[5], eqL[4]); }
            for (int b = 0; b < 3; ++b) if (! eqOn[b]) { eqL[2 * b].reset(); eqL[2 * b + 1].reset(); }
            lastEq[0] = eqOn[0] ? lo : 1.0e9; lastEq[1] = eqOn[1] ? mi : 1.0e9; lastEq[2] = eqOn[2] ? hi : 1.0e9; lastEq[3] = mf;
            const double pan = clampd (e[pMasPan] * 0.01, -1.0, 1.0);
            const double ang = (pan + 1.0) * sk::pi * 0.25;
            panTL = pan == 0.0 ? 1.0 : std::cos (ang) * std::sqrt (2.0);
            panTR = pan == 0.0 ? 1.0 : std::sin (ang) * std::sqrt (2.0);
            if (! panOn && pan != 0.0) { panOn = true; panGL = panGR = 1.0; }
            if (panOn && pan == 0.0 && std::abs (panGL - 1.0) < 1.0e-5 && std::abs (panGR - 1.0) < 1.0e-5) panOn = false;
            widthT = e[pMasWidth] * 0.01;
            if (! widthOn && widthT != 1.0) { widthOn = true; widthG = 1.0; }
            if (std::abs (widthT - widthG) < 1.0e-4) widthG = widthT;
            if (std::abs (panTL - panGL) < 1.0e-4 && std::abs (panTR - panGR) < 1.0e-4) { panGL = panTL; panGR = panTR; }
            if (widthOn && widthT == 1.0 && std::abs (widthG - 1.0) < 1.0e-5) widthOn = false;

            mix = nrm (e, pMix);
            laneLevel = nrm (e, pLaneLevel);
            outGain = dbToLin (e[pOutput]) * 0.9;
            matchOn = e[pMatch] > 0.5f;
            matchK = 1.0 - std::exp (-1.0 / (0.4 * sr)); matchF = 1.0 - std::exp (-1.0 / (0.3 * sr));
            limiter.setCeiling (dbToLin (e[pCeiling]));

            // the band analyser for the editor
            for (int i = 0; i < 8; ++i) bandV[i] += (std::min (1.0, bandE[i].v * 4.0) - bandV[i]) * 0.25;
        }
        static void copyCoef (sk::Biquad& d, const sk::Biquad& s) { d.b0 = s.b0; d.b1 = s.b1; d.b2 = s.b2; d.a1 = s.a1; d.a2 = s.a2; }

        double sr = 48000.0, mix = 1.0, outGain = 0.9, laneLevel = 0.7;
        double matchIn = 0.0, matchOut = 0.0, matchG = 1.0, matchT = 1.0, matchK = 0.0001, matchF = 0.0001;
        bool matchOn = true;
        double hostBpm = 120.0, hostPpq = 0.0;
        bool hostPlaying = false;
        long long sinceTransport = 0, ticks = 0;
        unsigned int seedNow = 12345u;
        std::array<float, kNumParams> prm {};
        double e[kNumParams] {};
        int order[kSlots] {}, laneOrder[kLanes] {};
        int nLane = 0, nOrder = 0, ctl = 0, suppInv = -1, gateWhere = 0, maxLook = 96, gatePadLen = 96;
        bool present[kNumInv] {}, wasPresent[kNumInv] {}, bindActive[kBinds] {}, suppTargeted = false, suppInRing = false;
        Clock clk;
        VoidInv vd; EchoInv ec; CorrInv co; ManyInv mn; DistInv ds; DispInv dp; VeilInv vl; FragInv fg; SuppInv sp;
        HaltInv ht; StammerInv st; RendInv rd; StillInv sl; ClangInv cl; AetherInv ae; OrbitInv orb; TremorInv tr; ResonInv rs; GateInv gt;
        std::array<Sigil, kSigils> sig;
        double sigRateMod[kSigils] {};
        double macroS[kMacros] {}, padXS = 0.5, padYS = 0.5, patS[kPatterns] {};
        bool smoothedInit = true;
        sk::Biquad eqL[6];
        bool eqOn[3] {}, panOn = false, widthOn = false;
        double lastEq[4] { 1.0e9, 1.0e9, 1.0e9, 0.0 };
        double panTL = 1.0, panTR = 1.0, panGL = 1.0, panGR = 1.0, widthT = 1.0, widthG = 1.0;
        detail::Delay2 gatePad, otherPad, dryPad;
        sk::Biquad bandF[8];
        sk::Env bandE[8];
        double bandV[8] {};
        sk::Env inEnv, outEnv;
        mutable double peakL = 0.0, peakR = 0.0;
        sk::Limiter limiter;
    };
}
