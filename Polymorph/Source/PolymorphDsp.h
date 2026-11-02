#pragma once

// Polymorph DSP: a magical zoo where your track gets turned into animals.
// Plain C++ (no JUCE). The paddock is a little game that plays the track:
//  - each animal is a voice; where it stands sets its pan (left/right) and loudness (front is louder)
//  - loud hits make animals call (stutter, octave drop, growl, swoosh, bleat, dive)
//  - a zapped animal takes the spotlight for two bars
//  - when one species is the majority, the herd bonus pushes its effect much harder
//  - the pond puts a voice underwater, the fairy ring plays it backwards
//  - the golden unicorn gives eight bars of octave-up shimmer
//  - WAND BACKFIRE: tape stop, scramble and a squawk, then a new flock

#include "SkDsp.h"
#include "SkSpatial.h"
#include "PolymorphParams.h"
#include <array>
#include <cmath>

namespace poly
{
    class Dsp
    {
    public:
        static constexpr int kMaxAnimals = 30;
        static constexpr int kCtl = 16;   // control-rate step, in samples

        struct Animal
        {
            int species = 0, zone = 0;   // zone: 0 grass, 1 pond, 2 fairy ring
            sk::Biquad f1L, f1R, f2L, f2R, sqL, sqR, wL, wR;
            sk::Shifter shL, shR;
            sk::Resonator res;
            sk::Lp1 lpL, lpR;
            sk::Env env;
            double lfo = 0, lfoInc = 0, mod = 1.0, drift = 0;
            double homeX = 120, homeY = 90, gL = 1, gR = 1, depth = 1;
            double callAge = 1e9, callLen = 1, cenv = 0, callPh = 0;
            double gain = 1.0, gainT = 1.0;

            void randomize (sk::Rng& rng, double sr, float mutate)
            {
                species = rng.below (6);
                const double m = mutate * 0.01;
                lfo = rng.uni();
                lfoInc = (6.0 + 1.0 * rng.bip() * m) * (sk::twoPi / sr);
                mod = 1.0 + rng.bip() * m * 0.3;
                drift = rng.uni();
                f1L.reset(); f1R.reset(); f2L.reset(); f2R.reset(); wL.reset(); wR.reset();
                shL.phi = shR.phi = rng.uni(); res.reset(); lpL.s = lpR.s = 0; env.v = 0;
                env.set (sr, 0.01, 0.2);
                callAge = 1e9; cenv = 0;
            }
        };

        struct View
        {
            int menagerie = 12, backfires = 0, zaps = 0, hits = 0, goldens = 0;
            std::array<int, kMaxAnimals> species {};
            std::array<float, kMaxAnimals> activity {};   // input envelope, for bobbing
            std::array<float, kMaxAnimals> call {};       // 0..1 while the animal is calling
            std::array<float, kMaxAnimals> homeX {}, homeY {};
            int spot = -1, herdSpecies = 0;
            float spotAmt = 0, herdAmt = 0;
            float golden = 0;      // fraction of the golden time left
            float backfire = -1;   // seconds into the backfire, -1 when none
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            for (auto& r : ring) r.init ((int) (1.3 * sr));
            for (auto& r : master) r.init ((int) (1.0 * sr));
            for (auto& r : shim) r.init ((int) (0.5 * sr));
            limiter.prepare (sr);
            spatial.prepare (sr);
            spatial.place (panL, -0.4, 0.0, 1.0, 0.0);
            spatial.place (panR, 0.4, 0.0, 0.0, 1.0);
            fast.set (sr, 0.001, 0.03);
            slow.set (sr, 0.03, 0.25);
            for (auto& s : gsh) s.setWindow (0.06 * sr), s.setCents (1200.0);
            for (auto& l : glp) l.c = sk::lpCoef (6500.0, sr);
            squawkBp.bandpass (sr, 1700.0, 1.5);
            for (auto& a : flock)
            {
                a.randomize (rng, sr, 45.0f);
                a.sqL.highpass (sr, 2000.0, 0.7); a.sqR.highpass (sr, 2000.0, 0.7);
            }
            placeHomes (rng);
            reset();
        }

        void reset()
        {
            for (auto& r : ring) r.clear();
            for (auto& r : master) r.clear();
            for (auto& r : shim) r.clear();
            limiter.reset();
            for (auto& a : flock)
            {
                a.f1L.reset(); a.f1R.reset(); a.f2L.reset(); a.f2R.reset(); a.sqL.reset(); a.sqR.reset(); a.wL.reset(); a.wR.reset();
                a.res.reset(); a.lpL.s = a.lpR.s = 0; a.callAge = 1e9; a.cenv = 0;
            }
            fast.v = slow.v = 0; hitCool = 0; ctl = 0; inPow = wetPow = 0.0; guard = 1.0;
            spotLeft = 0; spotAmt = 0; goldenLeft = 0; gEnv = 0; gfb[0] = gfb[1] = 0; bfT = -1.0;
        }

        void setOutput (sk::OutMode mode, double lfe)
        {
            spatial.setLfe (lfe);
            if (mode != spatial.mode()) spatial.setMode (mode);
        }

        void setTransport (double hostBpm, double, bool) { bpm = sk::clampd (hostBpm, 40.0, 240.0); }

        void regenerate (uint32_t seed)
        {
            rng.seed (seed);
            if (flockKind > fkRandom) { layFlock (flockKind); return; }
            for (auto& a : flock) a.randomize (rng, sr, 45.0f);
            placeHomes (rng);
        }

        void command (int cmd)
        {
            if (cmd == cmdBackfire)
            {
                backfireHits++;
                const int herd = rng.below (6);   // most of the flock lands as one species: an instant herd
                for (auto& a : flock)
                {
                    a.randomize (rng, sr, mutate * 100.0f + 20.0f);
                    if (rng.chance (0.7)) a.species = herd;
                }
                bfT = 0.0; spotLeft = 0;
            }
        }

        void event (int ev, float a = 0.0f, float b = 0.0f, float c = 0.0f)
        {
            const int idx = (int) a;
            if (ev == evZap && idx >= 0 && idx < kMaxAnimals)
            {
                zapCount++;
                flock[idx].randomize (rng, sr, mutate * 100.0f);
                spot = idx;
                spotLeft = barsToSamples (2.0);
                startCall (flock[idx]);   // it announces itself
            }
            else if (ev == evMove && idx >= 0 && idx < kMaxAnimals)
            {
                flock[idx].homeX = sk::clampd (b, field::xMin, field::xMax);
                flock[idx].homeY = sk::clampd (c, field::yMin, field::yMax);
                placed (flock[idx]);
            }
            else if (ev == evGolden)
            {
                goldens++;
                goldenTotal = goldenLeft = barsToSamples (8.0);
            }
        }

        void setParams (const float* p)
        {
            menagerie = (int) std::lround (p[pMenagerie]);
            targetVocalize = p[pVocalize] * 0.01f;
            targetMutate = p[pMutate] * 0.01f;
            targetDry = p[pDry] * 0.01f;
            squeak = p[pSqueakMode] > 0.5f;
            const int fk = std::max (0, std::min ((int) kNumFlocks - 1, (int) std::lround (p[pFlock])));
            if (fk != flockKind)   // a new flock chosen (a preset, or the drawer): the creatures change with it
            {
                flockKind = fk;
                if (fk > fkRandom) layFlock (fk);
                else { for (auto& a : flock) a.randomize (rng, sr, 45.0f); placeHomes (rng); }
            }
            targetOutGain = sk::dbToLin (p[pOutput]);
            limiter.setCeiling (sk::dbToLin (p[pCeiling]));
        }

        void process (double inL, double inR, double* out8)
        {
            vocalize += (targetVocalize - vocalize) * 0.02f;
            mutate += (targetMutate - mutate) * 0.02f;
            dry += (targetDry - dry) * 0.02f;
            outGain += (targetOutGain - outGain) * 0.02;
            const int count = std::max (1, std::min (menagerie, kMaxAnimals));
            if (--ctl <= 0) { ctl = kCtl; control (count); }

            ring[0].push (inL); ring[1].push (inR);
            const double in = 0.5 * (inL + inR);

            // loud hits make animals call
            fast.process (in); slow.process (in);
            if (hitCool > 0) --hitCool;
            else if (fast.v > slow.v * 1.7 + 0.01 && fast.v > 0.03)
            {
                hitCool = (int) (0.1 * sr);
                hits++;
                const int n = 1 + (vocalize > 0.5f ? 1 : 0) + (vocalize > 0.85f ? 1 : 0);
                for (int k = 0; k < n; ++k)
                    for (int tries = 0; tries < 4; ++tries)
                    {
                        auto& a = flock[(size_t) rng.below (count)];
                        if (a.callAge > a.callLen + 0.15 * sr) { startCall (a); break; }
                    }
            }

            // the fairy ring's backwards voice: two overlapping reverse grains
            double revL = 0, revR = 0;
            if (anyRing)
            {
                revPh += 1.0 / (0.25 * sr); if (revPh >= 1.0) revPh -= 1.0;
                const double p2 = revPh < 0.5 ? revPh + 0.5 : revPh - 0.5, g = 0.25 * sr * 2.0;
                const double w1 = sk::hann01 (revPh), w2 = sk::hann01 (p2);
                revL = ring[0].read (revPh * g) * w1 + ring[0].read (p2 * g) * w2;
                revR = ring[1].read (revPh * g) * w1 + ring[1].read (p2 * g) * w2;
            }

            double accL = 0, accR = 0;
            for (int i = 0; i < count; ++i)
            {
                auto& a = flock[(size_t) i];
                a.gain += (a.gainT - a.gain) * 0.003;
                a.env.process (in);
                double cenv = 0.0;
                if (a.callAge < a.callLen)
                {
                    a.callAge += 1.0;
                    const double t = a.callAge / a.callLen;
                    cenv = t < 0.05 ? t / 0.05 : (1.0 - t) / 0.95;
                    a.callPh += callInc[(size_t) a.species];
                }
                a.cenv = cenv;
                const bool rev = a.zone == 2;
                double xL = rev ? revL : inL, xR = rev ? revR : inR;
                const double h = a.species == herdSpecies ? herdAmt : 0.0;

                switch (a.species)
                {
                    case 0: // Sheep: bleating tremolo + band-pass, a fast bleat when calling
                    {
                        a.lfo += a.lfoInc; if (a.lfo > sk::twoPi) a.lfo -= sk::twoPi;
                        const double trem = 1.0 - (0.82 + 0.15 * h) * (0.5 + 0.5 * std::sin (a.lfo));
                        xL = a.f1L.process (xL * trem); xR = a.f1R.process (xR * trem);
                        if (cenv > 0.0) { const double b = 1.0 + cenv * 2.5 * (0.5 + 0.5 * std::sin (a.callPh)); xL *= b; xR *= b; }
                        break;
                    }
                    case 1: // Frog: deep low-pass + sub thump, drops an octave when calling
                    {
                        xL = a.f2L.process (a.f1L.process (xL));
                        xR = a.f2R.process (a.f1R.process (xR));
                        const double thump = a.res.process (in * 0.5);
                        xL += thump; xR += thump;
                        if (cenv > 0.0)
                        {
                            xL += cenv * 1.8 * a.shL.process (ring[0], 0.01 * sr);
                            xR += cenv * 1.8 * a.shR.process (ring[1], 0.01 * sr);
                        }
                        break;
                    }
                    case 2: // Chicken: grain stutter, repeats the hit when calling
                    {
                        xL = a.shL.process (ring[0], 0.01 * sr);
                        xR = a.shR.process (ring[1], 0.01 * sr);
                        xL = 0.5 * xL + 1.2 * a.f1L.process (xL); xR = 0.5 * xR + 1.2 * a.f1R.process (xR);   // a squawky throat
                        a.lfo += a.lfoInc * 2.2; if (a.lfo > sk::twoPi) a.lfo -= sk::twoPi;
                        const double gate = 0.3 + 0.7 * (0.5 + 0.5 * std::tanh (3.0 * std::sin (a.lfo)));   // bok-bok-bok: a quick stutter
                        xL *= gate; xR *= gate;
                        if (cenv > 0.0)
                        {
                            const double grain = 0.045 * sr;
                            const double d = std::min (a.callAge - std::fmod (a.callAge, grain) + 0.005 * sr, 1.2 * sr);
                            xL = xL * (1.0 - cenv) + ring[0].read (d) * cenv * 1.8;
                            xR = xR * (1.0 - cenv) + ring[1].read (d) * cenv * 1.8;
                        }
                        break;
                    }
                    case 3: // Snail: sludge slop, dives further when calling
                    {
                        xL = a.f1L.process (a.lpL.process (a.shL.process (ring[0], 0.05 * sr)));   // slurp: a wet low resonance
                        xR = a.f1R.process (a.lpR.process (a.shR.process (ring[1], 0.05 * sr)));
                        xL *= 1.0 + cenv; xR *= 1.0 + cenv;
                        break;
                    }
                    case 4: // Pig: saturation + snort filter, growls when calling
                    {
                        const double drive = 7.0 + 8.0 * h + 15.0 * cenv;
                        xL = a.f1L.process (sk::sat (xL * drive));
                        xR = a.f1R.process (sk::sat (xR * drive));
                        if (cenv > 0.0) { const double g = 1.0 + 0.7 * cenv * std::sin (a.callPh); xL *= g; xR *= g; }
                        break;
                    }
                    default: // Baby drake: crystalline shimmer, swooshes up when calling
                    {
                        xL = a.shL.process (ring[0], 0.02 * sr);
                        xR = a.shR.process (ring[1], 0.02 * sr);
                        const double sizzle = a.res.process (in * 0.2);
                        xL = (xL + sizzle) * (1.0 + cenv); xR = (xR + sizzle) * (1.0 + cenv);
                        break;
                    }
                }
                { const double mk = kMakeup[(size_t) a.species]; xL *= mk; xR *= mk; }   // each voice sits at about the same loudness
                if (rev && (a.species == 2 || a.species == 3 || a.species == 5)) { xL = 0.4 * xL + 0.8 * revL; xR = 0.4 * xR + 0.8 * revR; }
                if (squeak)
                {
                    xL = sk::sat (a.sqL.process (xL) * 2.0);
                    xR = sk::sat (a.sqR.process (xR) * 2.0);
                }
                if (a.zone == 1) { xL = a.wL.process (xL) * 1.6; xR = a.wR.process (xR) * 1.6; }
                accL += xL * a.gL * a.gain;
                accR += xR * a.gR * a.gain;
            }

            const double norm = 1.0 / std::sqrt ((double) count);
            // a slow level guard: a herd of frogs, a spotlight and a herd bonus add up, so the wet part
            // is held to about 3 dB over your track (it never makes quiet material louder)
            double wL = accL * norm * vocalize * kWetTrim, wR = accR * norm * vocalize * kWetTrim;
            inPow += (0.5 * (inL * inL + inR * inR) - inPow) * 0.0002;
            wetPow += (0.5 * (wL * wL + wR * wR) - wetPow) * 0.0002;
            const double want = std::min (1.0, std::sqrt (2.0 * (inPow + 1.0e-9) / (wetPow + 1.0e-9)));
            guard += (want - guard) * 0.0005;
            wL *= guard; wR *= guard;
            double mixL = inL * dry + wL;
            double mixR = inR * dry + wR;

            // the golden unicorn: octave-up shimmer feedback
            shim[0].push (inL + 0.55 * gfb[0]); shim[1].push (inR + 0.55 * gfb[1]);
            if (goldenLeft > 0) --goldenLeft;
            gEnv += ((goldenLeft > 0 ? 1.0 : 0.0) - gEnv) * 0.0005;
            if (gEnv > 1e-4)
            {
                gfb[0] = glp[0].process (gsh[0].process (shim[0], 0.16 * sr));
                gfb[1] = glp[1].process (gsh[1].process (shim[1], 0.16 * sr));
                mixL += gEnv * 0.9 * gfb[0]; mixR += gEnv * 0.9 * gfb[1];
            }
            else gfb[0] = gfb[1] = 0.0;

            master[0].push (mixL); master[1].push (mixR);
            if (bfT >= 0.0) backfire (mixL, mixR);

            spatial.begin (bus);
            bus.add (mixL, panL);
            bus.add (mixR, panR);
            bus.scaleAll (outGain);
            spatial.render (bus, out8);
            limiter.process (out8, spatial.outputs());
        }

        int getLatencySamples() const { return limiter.latency(); }

        void fillView (View& v) const
        {
            v.menagerie = menagerie;
            v.backfires = backfireHits;
            v.zaps = zapCount;
            v.hits = hits;
            v.goldens = goldens;
            for (int i = 0; i < kMaxAnimals; ++i)
            {
                const auto& a = flock[(size_t) i];
                v.species[(size_t) i] = a.species;
                v.activity[(size_t) i] = (float) a.env.v;
                v.call[(size_t) i] = (float) a.cenv;
                v.homeX[(size_t) i] = (float) a.homeX;
                v.homeY[(size_t) i] = (float) a.homeY;
            }
            v.spot = spotAmt > 0.01 ? spot : -1;
            v.spotAmt = (float) spotAmt;
            v.herdSpecies = herdSpecies;
            v.herdAmt = (float) herdAmt;
            v.golden = goldenTotal > 0 ? (float) goldenLeft / (float) goldenTotal : 0.0f;
            v.backfire = (float) bfT;
        }

    private:
        static constexpr double kTapeStop = 0.9, kScramble = 0.6;
        static constexpr double kWetTrim = 0.5;
        static constexpr double kMakeup[6] = { 1.0, 1.0, 3.4, 2.6, 1.3, 0.45 };   // sheep, frog, chicken, snail, pig, drake   // the animals add up louder than the input

        double barsToSamples (double bars) const { return bars * 4.0 * 60.0 / bpm * sr; }

        void startCall (Animal& a)
        {
            a.callAge = 0.0; a.callPh = 0.0;
            a.callLen = (a.species == 3 ? 0.6 : a.species == 5 ? 0.45 : 0.32) * sr;
        }

        void placed (Animal& a)
        {
            const double pan = sk::clampd ((a.homeX - 125.0) / 90.0, -1.0, 1.0) * 0.85;
            sk::panGains (pan, a.gL, a.gR);
            a.depth = 0.45 + 0.55 * (a.homeY - field::yMin) / (field::yMax - field::yMin);
            const int was = a.zone;
            a.zone = field::inPond ((float) a.homeX, (float) a.homeY) ? 1 : field::inRing ((float) a.homeX, (float) a.homeY) ? 2 : 0;
            if (a.zone != was) { a.wL.reset(); a.wR.reset(); }
        }

        // A fixed flock: the same creatures in the same places every time (the seed is the flock itself).
        // Pasture is a balanced mix; the others are about three in four of one species, so the herd bonus is on.
        void layFlock (int kind)
        {
            static const int pasture[kMaxAnimals] = { 0, 2, 5, 1, 4, 0, 2, 5, 3, 0, 2, 5, 1, 4, 0, 2, 5, 0, 1, 2, 5, 4, 0, 2, 3, 5, 0, 2, 1, 5 };
            static const int mainSpecies[kNumFlocks] = { 0, 0, 1, 2, 0, 3, 4, 5 };
            sk::Rng r; r.seed (0x5eed0000u + (uint32_t) kind * 7919u);
            for (int i = 0; i < kMaxAnimals; ++i)
            {
                auto& a = flock[(size_t) i];
                a.randomize (r, sr, 45.0f);
                if (kind == fkPasture) a.species = pasture[i];
                else
                {
                    const int m = mainSpecies[kind];
                    a.species = (i % 4 == 3) ? (m + 1 + (i / 4) % 5) % 6 : m;
                }
            }
            placeHomes (r);
        }

        void placeHomes (sk::Rng& rng)
        {
            for (auto& a : flock)
            {
                for (int tries = 0; tries < 8; ++tries)
                {
                    a.homeX = rng.range (field::xMin + 6.0, field::xMax - 6.0);
                    a.homeY = rng.range (field::yMin + 4.0, field::yMax - 2.0);
                    if (! field::inPond ((float) a.homeX, (float) a.homeY, 6.0f) && ! field::inRing ((float) a.homeX, (float) a.homeY, 4.0f)) break;
                }
                placed (a);
            }
        }

        void control (int count)
        {
            ctlTime += kCtl / sr;
            for (int s = 0; s < 6; ++s) callInc[(size_t) s] = sk::twoPi * (s == 4 ? 40.0 : 11.0) / sr;

            // herd bonus: one species holding the majority
            std::array<int, 6> n {};
            anyRing = false;
            for (int i = 0; i < count; ++i) { n[(size_t) flock[(size_t) i].species]++; anyRing = anyRing || flock[(size_t) i].zone == 2; }
            int best = 0;
            for (int s = 1; s < 6; ++s) if (n[(size_t) s] > n[(size_t) best]) best = s;
            const double frac = (double) n[(size_t) best] / count;
            const double target = count >= 4 ? sk::clampd ((frac - 0.3) / 0.3, 0.0, 1.0) : 0.0;
            if (best != herdSpecies && herdAmt < 0.05) herdSpecies = best;
            herdAmt += ((best == herdSpecies ? target : 0.0) - herdAmt) * 0.01;

            // spotlight after a zap
            if (spotLeft > 0) spotLeft -= kCtl;
            spotAmt += ((spotLeft > 0 ? 1.0 : 0.0) - spotAmt) * 0.02;

            const double m = mutate;
            for (int i = 0; i < count; ++i)
            {
                auto& a = flock[(size_t) i];
                const double h = a.species == herdSpecies ? herdAmt : 0.0;
                const bool calling = a.cenv > 0.0;
                const double prog = calling ? a.callAge / a.callLen : 0.0;
                switch (a.species)
                {
                    case 0: a.f1L.bandpass (sr, (800.0 + 500.0 * a.cenv) * a.mod, 2.0); copy (a.f1R, a.f1L); break;
                    case 1:
                    {
                        const double f = 250.0 * a.mod * (0.5 + 0.5 * a.env.v);
                        a.f1L.lowpass (sr, f, 2.0); copy (a.f1R, a.f1L); copy (a.f2L, a.f1L); copy (a.f2R, a.f1L);
                        a.res.set (sr, 60.0 * a.mod, 0.1, 2.0 * (1.0 + 3.0 * h));
                        if (calling) { a.shL.setWindow (0.04 * sr); a.shL.setCents (-1200.0); a.shR.win = a.shL.win; a.shR.inc = a.shL.inc; }
                        break;
                    }
                    case 2: a.f1L.bandpass (sr, 1800.0 * a.mod, 1.5); copy (a.f1R, a.f1L);
                            a.shL.setWindow (0.02 * sr * a.mod); a.shL.setCents (1000.0 + 500.0 * m * (0.5 + 0.5 * std::sin (a.lfo)) + 400.0 * h); a.shR.win = a.shL.win; a.shR.inc = a.shL.inc; break;
                    case 3:
                        a.shL.setWindow (0.12 * sr * a.mod); a.shL.setCents (-2100.0 + 300.0 * m - 600.0 * h - 1200.0 * a.cenv);
                        a.shR.win = a.shL.win; a.shR.inc = a.shL.inc;
                        a.lpL.c = a.lpR.c = sk::lpCoef (800.0 * a.mod, sr);
                        a.f1L.peaking (sr, 330.0 * a.mod * (1.0 + 0.4 * std::sin (sk::twoPi * 0.5 * ctlTime + i)), 3.0, 10.0); copy (a.f1R, a.f1L);
                        break;
                    case 4: a.f1L.peaking (sr, 1200.0 * a.mod * (0.3 + 0.7 * a.env.v) * (1.0 + 0.5 * a.cenv), 2.0, 18.0); copy (a.f1R, a.f1L); break;
                    default:
                        a.shL.setWindow (0.05 * sr); a.shL.setCents (1200.0 * a.mod + 1900.0 * prog); a.shR.win = a.shL.win; a.shR.inc = a.shL.inc;
                        a.res.set (sr, 6000.0 * a.mod, 0.05, 1.0 * (1.0 + 3.0 * h));
                        break;
                }
                if (a.zone == 1)
                {
                    const double wob = 0.5 + 0.5 * std::sin (sk::twoPi * 0.7 * ctlTime + i);
                    a.wL.lowpass (sr, 300.0 + 350.0 * wob, 3.0); copy (a.wR, a.wL);
                }
                const double s = spotAmt * (spot == i ? 3.0 : -0.65);
                a.gainT = a.depth * (1.0 + s) * (1.0 + 1.2 * h);
            }
        }

        static void copy (sk::Biquad& d, const sk::Biquad& s) { d.b0 = s.b0; d.b1 = s.b1; d.b2 = s.b2; d.a1 = s.a1; d.a2 = s.a2; }

        // WAND BACKFIRE on the whole mix: tape stop, a scramble of chunks, a squawk, then back
        void backfire (double& l, double& r)
        {
            const double t = bfT;
            bfT += 1.0 / sr;
            if (t < kTapeStop)
            {
                const double d = sr * t * t / (2.0 * kTapeStop), g = 1.0 - std::pow (t / kTapeStop, 4.0);
                l = master[0].read (d) * g; r = master[1].read (d) * g;
            }
            else if (t < kTapeStop + kScramble)
            {
                if (grainPos >= grainLen) { grainPos = 0.0; grainLen = 0.07 * sr; grainDelay = rng.range (0.05, 0.6) * sr; }
                const double w = sk::hann01 (grainPos / grainLen);
                grainPos += 1.0;
                double sl = master[0].read (grainDelay) * w, sr2 = master[1].read (grainDelay) * w;
                const double s = t - kTapeStop, within = std::fmod (s, 0.17);
                if (s < 0.51 && within < 0.12)
                {
                    sqPh += (650.0 + 900.0 * within / 0.12 + 120.0 * std::sin (sk::twoPi * 30.0 * s)) / sr;
                    sqPh -= std::floor (sqPh);
                    const double q = squawkBp.process (2.0 * sqPh - 1.0) * std::sin (sk::pi * within / 0.12) * 0.9;
                    sl += q; sr2 += q;
                }
                const double k = sk::clampd ((t - kTapeStop - kScramble + 0.06) / 0.06, 0.0, 1.0);   // fade back in
                l = sl * (1.0 - k) + l * k; r = sr2 * (1.0 - k) + r * k;
            }
            else bfT = -1.0;
        }

        double sr = 44100.0, bpm = 120.0, ctlTime = 0.0;
        int menagerie = 12, ctl = 0, hitCool = 0;
        float vocalize = 0.65f, mutate = 0.45f, dry = 1.0f;
        float targetVocalize = 0.65f, targetMutate = 0.45f, targetDry = 1.0f;
        bool squeak = false, anyRing = false;
        int flockKind = -1;
        double outGain = 1.0, targetOutGain = 1.0, inPow = 0.0, wetPow = 0.0, guard = 1.0;
        int backfireHits = 0, zapCount = 0, hits = 0, goldens = 0;
        int spot = -1, herdSpecies = 0;
        double spotLeft = 0, spotAmt = 0, herdAmt = 0, revPh = 0;
        double goldenLeft = 0, goldenTotal = 0, gEnv = 0, gfb[2] {};
        double bfT = -1.0, grainPos = 1e9, grainLen = 1.0, grainDelay = 0, sqPh = 0;
        std::array<double, 6> callInc {};
        sk::Env fast, slow;
        sk::Rng rng;
        sk::Limiter limiter;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Pan panL, panR;
        sk::Ring ring[2], master[2], shim[2];
        sk::Shifter gsh[2];
        sk::Lp1 glp[2];
        sk::Biquad squawkBp;
        std::array<Animal, kMaxAnimals> flock;
    };
}
