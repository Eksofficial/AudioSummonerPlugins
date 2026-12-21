#pragma once

// Conjure engine core (plain C++, no JUCE): the sound itself. See retired/Conjure/CONJURE.md.
// ConjureParams.h holds the parameter table, presets, macros and Era; ConjureDsp.h wraps this
// engine in the kit's Dsp contract.
//
// A Patch is one sound: four layers (Strike, Body, Tail, Texture), each with a generator,
// envelopes, a filter and 4 FX slots, plus master settings (tone, punch, space, width,
// occlusion, ceiling). The Engine plays up to 8 voices; every hit takes a seed, and the same
// seed gives the same sound.
//
// v2: Loop sounds (latched), a per-hit hook (the wrapper builds each hit's patch when it starts), live
// updates of held sounds, a chain per kit key, the Feed generator (your own sample) and a rear pair for
// surround (each layer's Depth sends part of it behind the listener).
//
// No allocation after prepare().

#include "SkDsp.h"
#include "SkInstrument.h"
#include <array>
#include <cstdint>

namespace conjure
{
    using sk::Rng;
    constexpr int kLayers = 4, kFx = 4, kVoices = 8, kEvents = 24, kKitSlots = 16, kChainSlot = 16, kChainMax = 5;

    //==========================================================================
    enum Gen
    {
        gOff = 0,
        // Strike
        gClick, gBurst, gThwack, gBlip, gCrack,
        // Body
        gOsc, gFm, gArp, gFormant,
        // Tail
        gWhoosh, gShimmer, gRumble,
        // Texture
        gDust, gSparkle, gFizz, gWind, gBubbles, gElectric,
        // your own sample (a Body source; never picked by Vary Swap, Evolve or names)
        gFeed,
        gCount
    };
    constexpr int gSynthCount = gFeed;      // the generators that can be picked at random
    enum Role { rStrike = 0, rBody, rTail, rTexture };
    inline Role roleOf (int g)
    {
        return g <= gCrack ? rStrike : (g <= gFormant || g == gFeed) ? rBody : g <= gRumble ? rTail : rTexture;
    }
    inline const char* genName (int g)
    {
        static const char* n[gCount] = { "Off", "Click", "Burst", "Thwack", "Blip", "Crack", "Osc", "FM", "Arp", "Formant",
                                         "Whoosh", "Shimmer", "Rumble", "Dust", "Sparkle", "Fizz", "Wind", "Bubbles", "Electric", "Feed" };
        return n[g < 0 || g >= gCount ? 0 : g];
    }

    enum FxType { fxOff = 0, fxDrive, fxCrush, fxRing, fxPitch, fxComb, fxChop, fxSmear, fxSlap, fxCount };
    inline const char* fxName (int t)
    {
        static const char* n[fxCount] = { "Off", "Drive", "Crush", "Ring", "Pitch", "Comb", "Chop", "Smear", "Slap" };
        return n[t < 0 || t >= fxCount ? 0 : t];
    }

    enum Event { evHit = 0, evPickup, evCast, evCreature, evUI, evDoor, evExplosion, evWhoosh, evPowerup, evFail, evCount };
    inline const char* eventName (int e)
    {
        static const char* n[evCount] = { "Hit", "Pickup", "Cast", "Creature", "UI", "Door", "Explosion", "Whoosh", "Power-up", "Fail" };
        return n[e < 0 || e >= evCount ? 0 : e];
    }

    // A sound that follows the main one (Chain): another patch slot, after a delay, shifted in pitch and level.
    // In Kit mode `slot` is the kit key (0..15) that follows.
    struct ChainStep { int slot = kChainSlot; float delayMs = 120, semis = 0, gainDb = 0, chance = 1.0f; };

    struct Fx { int type = fxOff; float a = 0.5f, b = 0.5f, mix = 1.0f; };

    struct Layer
    {
        int gen = gOff;
        float level = 0.8f;
        float delayMs = 0, lengthMs = 300, attackMs = 1, curve = 2.0f;   // amp: attack, then (1-t/len)^curve
        float pitch = 0, keyFollow = 1, penvSemis = 0, penvMs = 60;      // semitones from C4 (+ note if keyFollow)
        float p1 = 0.5f, p2 = 0.5f;                                      // generator controls 0..1
        int ftype = 0;                                                   // 0 off, 1 LP, 2 HP, 3 BP
        float cutoff = 8000, res = 0.3f, fenv = 0;                       // Hz, 0..1, octaves added at the envelope peak
        float pan = 0;
        float depth = 0;                                                 // surround: 0 in front .. 1 behind (ignored in stereo)
        Fx fx[kFx];
    };

    struct Patch
    {
        Layer layer[kLayers];
        float tilt = 0;               // dB: + warm, - bright
        float punch = 0;              // 0..1 transient shaper
        float space = 0, size = 0.5f, decay = 1.4f, damp = 6000.0f;   // shared reverb: send, size 0..1, rt60 s, damping Hz
        float width = 1.0f;           // 0 mono .. 1 as made .. 2 wide
        float occlude = 0;            // 0..1 (distance / behind a wall)
        float ceilingDb = -1.0f;
        float gainDb = 0;
        float grit = 0;               // 0..1 drive + bit crush on every layer (the Grit macro)
        int mbits = 16, mdiv = 1;     // master bit depth and sample-rate divider (Era)
        bool gate = false;            // hold until note-off, then decay over each layer's length
        bool loop = false;            // latched: a key starts it, the same key again stops it (note-off is ignored)
        int choke = 0;                // choke group (0 none)
        // variation (all 0..1)
        float vPitch = 0, vTime = 0, vTone = 0, vLevel = 0, vSwap = 0;
    };

    //==========================================================================
    namespace detail
    {
        inline double polyBlep (double t, double dt)
        {
            if (t < dt) { t /= dt; return t + t - t * t - 1.0; }
            if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
            return 0.0;
        }
        inline double c01 (double x) { return x < 0.0 ? 0.0 : (x > 1.0 ? 1.0 : x); }

        // ---------------------------------------------------------------- FX
        struct FxInst
        {
            sk::Ring r, r2;
            sk::Shifter sh;
            double ph = 0, held = 0, s = 0;
            int cnt = 0;

            void init (int ringLen, double sr)
            {
                r.init (ringLen); r2.init (ringLen);
                sh.setWindow (0.03 * sr);
                clear();
            }
            void clear() { r.clear(); r2.clear(); ph = held = s = 0; cnt = 0; sh.phi = 0; }

            inline double process (const Fx& f, double x, double sr)
            {
                double y = x;
                switch (f.type)
                {
                    case fxDrive:
                    {
                        const double g = 1.0 + f.a * f.a * 24.0;
                        const int shape = (int) (f.b * 2.99);
                        if (shape == 0)      y = sk::sat (x * g) * 0.9;
                        else if (shape == 1) y = std::sin (x * g * 1.5707963) * 0.9;
                        else                 y = (std::tanh (x * g + 0.25) - std::tanh (0.25)) * 0.85;
                        break;
                    }
                    case fxCrush:
                    {
                        const double q = std::exp2 (std::floor (16.0 - f.a * 14.0) - 1.0);
                        const int n = 1 + (int) (f.b * f.b * 40.0);
                        if (cnt <= 0) { held = std::round (x * q) / q; cnt = n; }
                        --cnt;
                        y = held;
                        break;
                    }
                    case fxRing:
                    {
                        ph += 50.0 * std::exp2 (f.a * 7.0) / sr;
                        if (ph >= 1.0) ph -= 1.0;
                        y = x * std::sin (sk::twoPi * ph);
                        break;
                    }
                    case fxPitch:
                    {
                        r.push (x);
                        sh.setCents ((f.a - 0.5) * 2400.0);
                        y = sh.process (r, 32.0);
                        break;
                    }
                    case fxComb:
                    {
                        const double d = std::max (2.0, sr / (80.0 * std::exp2 (f.a * 6.0)));
                        const double fb = f.b * 0.93;
                        y = x + fb * r.read (d - 1.0);
                        r.push (y);
                        y *= 1.0 - 0.5 * fb;
                        break;
                    }
                    case fxChop:
                    {
                        ph += 2.0 * std::exp2 (f.a * 4.5) / sr;
                        if (ph >= 1.0) ph -= 1.0;
                        const double g = 0.5 + 0.5 * std::max (-1.0, std::min (1.0, std::sin (sk::twoPi * ph) * 4.0));
                        s += (g - s) * 0.02;
                        y = x * (1.0 - f.b * (1.0 - s));
                        break;
                    }
                    case fxSmear:
                    {
                        const double d1 = (3.0 + f.a * 40.0) * 0.001 * sr, d2 = d1 * 1.37;
                        const double g = 0.3 + f.b * 0.5;
                        const double w1 = r.read (d1), v1 = x - g * w1;  r.push (v1);
                        const double a1 = w1 + g * v1;
                        const double w2 = r2.read (d2), v2 = a1 - g * w2; r2.push (v2);
                        y = w2 + g * v2;
                        break;
                    }
                    case fxSlap:
                    {
                        const double d = (15.0 + f.a * 75.0) * 0.001 * sr;
                        const double w = r.read (d);
                        r.push (x + w * f.b * 0.7);
                        y = x + w * 0.8;
                        break;
                    }
                    default: break;
                }
                return x + (y - x) * f.mix;
            }
        };

        // ---------------------------------------------------------------- layer runtime
        struct LayerRT
        {
            bool on = false;
            Layer L;                       // copy with variation applied
            double t = 0, delay = 0, len = 0.3, att = 0.001, relT = -1.0, endT = 0;
            double f0 = 261.63, gl = 1, gr = 1, sr = 48000;
            double tgl = 1, tgr = 1, fg = 1, rg = 0;            // gain targets (live updates glide to them), front / rear share
            double vdPitch = 0, vdTone = 0, vd1 = 0, vd2 = 0, vdLvl = 0, noteSemis = 0, intensity = 1;   // this hit's variation
            double ph = 0, ph2 = 0, ph3 = 0, x1 = 0, c = 0, auxT = 0;
            int ctr = 0, fctr = 0;
            Rng rng;
            sk::Pink pink; sk::Brown brown; sk::Drift drift; sk::Lp1 lp; sk::Resonator res;
            sk::Biquad bq[3], filt;
            double pf[6] = {}, pa[6] = {}, pd[6] = {}, pp[6] = {};
            FxInst fx[kFx];

            void init (double sampleRate, int ringLen)
            {
                sr = sampleRate;
                for (auto& f : fx) f.init (ringLen, sr);
            }

            void start (const Layer& src, uint32_t seed, int idx, double noteSemisIn, double intensityIn, const Patch& p)
            {
                L = src;
                rng.seed (seed * 2654435761u + (uint32_t) (idx + 1) * 0x9E3779B1u);
                if (L.gen == gOff || L.level <= 0.0f) { on = false; return; }

                // variation: the order of draws is fixed, so one seed is one sound
                const double vp = p.vPitch, vt = p.vTime, vo = p.vTone, vl = p.vLevel;
                const double dPitch = rng.bip() * vp * 2.0 + rng.bip() * vp * 0.3;
                const double dTime  = rng.uni() * vt * 15.0;
                const double dTone  = rng.bip() * vo;
                const double d1 = rng.bip() * vo * 0.15, d2 = rng.bip() * vo * 0.15;
                const double dLvl   = rng.bip() * vl * 3.0;
                const double swapR  = rng.uni();
                const int swapPick  = (int) (rng.uni() * 8.0);
                if (swapR < p.vSwap && L.gen < gSynthCount)
                {
                    const Role role = roleOf (L.gen);
                    int cand[8], n = 0;
                    for (int g = 1; g < gSynthCount; ++g) if (roleOf (g) == role && g != L.gen) cand[n++] = g;
                    if (n > 0) L.gen = cand[swapPick % n];
                }
                L.p1 = (float) c01 (L.p1 + d1);
                L.p2 = (float) c01 (L.p2 + d2);
                L.cutoff = (float) (L.cutoff * std::exp2 (dTone * 1.5));
                L.pitch = (float) (L.pitch + dPitch);
                L.delayMs += (float) dTime;
                vdPitch = dPitch; vdTone = dTone; vd1 = d1; vd2 = d2; vdLvl = dLvl;
                noteSemis = noteSemisIn; intensity = intensityIn;

                on = true;
                t = 0; relT = -1.0; auxT = 0; ctr = 0; fctr = 0;
                delay = L.delayMs * 0.001;
                len = std::max (0.004, L.lengthMs * 0.001);
                att = std::max (0.0002, L.attackMs * 0.001);
                endT = delay + len;
                const double semis = L.pitch + (L.keyFollow > 0.5f ? noteSemis : 0.0);
                f0 = 261.6256 * std::exp2 (semis / 12.0);
                const double lvl = sk::dbToLin (dLvl) * L.level * (0.35 + 0.65 * intensity);
                double l, r; sk::panGains (L.pan, l, r);
                gl = l * lvl; gr = r * lvl; tgl = gl; tgr = gr;
                fg = std::cos (c01 (L.depth) * 1.5707963); rg = std::sin (c01 (L.depth) * 1.5707963);
                ph = ph2 = ph3 = x1 = c = 0.0;
                if (L.gen == gFeed) c = rng.uni();          // where in the sample this hit starts (Scatter)
                for (int i = 0; i < 6; ++i) pf[i] = pa[i] = pd[i] = pp[i] = 0.0;
                pink = {}; brown = {}; lp = {}; filt.reset();
                for (auto& b : bq) b.reset();
                res.reset();
                drift = {}; drift.set (sr, 0.4);
                for (auto& f : fx) f.clear();
                prepareGen();
            }

            // A held sound follows its parameters (RTPC live, mods): everything but the generator, the FX types
            // and the start delay. This hit's variation offsets stay.
            void live (const Layer& src)
            {
                if (! on) return;
                Layer n = src;
                n.gen = L.gen; n.delayMs = L.delayMs;
                for (int k = 0; k < kFx; ++k) n.fx[k].type = L.fx[k].type;
                n.p1 = (float) c01 (src.p1 + vd1);
                n.p2 = (float) c01 (src.p2 + vd2);
                n.cutoff = (float) (src.cutoff * std::exp2 (vdTone * 1.5));
                n.pitch = (float) (src.pitch + vdPitch);
                const bool regen = n.p1 != L.p1 || n.p2 != L.p2 || n.pitch != L.pitch || n.keyFollow != L.keyFollow;
                L = n;
                len = std::max (0.004, L.lengthMs * 0.001);
                att = std::max (0.0002, L.attackMs * 0.001);
                const double semis = L.pitch + (L.keyFollow > 0.5f ? noteSemis : 0.0);
                f0 = 261.6256 * std::exp2 (semis / 12.0);
                const double lvl = (src.gen == gOff ? 0.0 : sk::dbToLin (vdLvl) * L.level * (0.35 + 0.65 * intensity));
                double l, r; sk::panGains (L.pan, l, r);
                tgl = l * lvl; tgr = r * lvl;
                fg = std::cos (c01 (L.depth) * 1.5707963); rg = std::sin (c01 (L.depth) * 1.5707963);
                if (regen) prepareGen();
            }

            void prepareGen()
            {
                const double p1 = L.p1, p2 = L.p2;
                switch (L.gen)
                {
                    case gClick:   lp.c = sk::lpCoef (500.0 * std::exp2 (p1 * 5.0), sr); break;
                    case gDust:    res.set (sr, 2000.0 + p2 * 8000.0, 0.006, 1.0); break;
                    case gRumble:  lp.c = sk::lpCoef (std::min (400.0, std::max (30.0, f0 * 1.5)), sr); break;
                    case gFizz:    lp.c = sk::lpCoef (1500.0 * std::exp2 (p1 * 3.0), sr); break;
                    case gFormant:
                    {
                        static const double V[5][3] = { { 800, 1150, 2900 }, { 400, 1600, 2700 }, { 350, 1700, 2700 },
                                                         { 450, 800, 2830 }, { 325, 700, 2530 } };
                        const double pos = p1 * 3.999;
                        const int i = (int) pos; const double fr = pos - i;
                        static const double bw[3] = { 80, 90, 120 };
                        for (int k = 0; k < 3; ++k)
                        {
                            const double f = V[i][k] + (V[i + 1][k] - V[i][k]) * fr;
                            bq[k].bandpass (sr, f, f / bw[k]);
                        }
                        break;
                    }
                    default: break;
                }
            }

            // current frequency with the pitch envelope
            inline double freq() const
            {
                return f0 * std::exp2 (L.penvSemis * std::exp (-t / std::max (0.001, L.penvMs * 0.001)) / 12.0);
            }

            inline double genSample (const float* feed = nullptr, int feedN = 0)
            {
                const double dt = 1.0 / sr;
                const double p1 = L.p1, p2 = L.p2;
                const double f = freq();
                const double ta = t - delay;               // age since this layer began
                switch (L.gen)
                {
                    case gClick:
                    {
                        const double tau = 0.0003 + p2 * 0.003;
                        return lp.process (rng.bip()) * std::exp (-ta / tau) * 3.0;
                    }
                    case gBurst:
                    {
                        const double w = rng.bip();
                        return (brown.process (w) * (1.0 - p1) + w * p1) * 0.9;
                    }
                    case gThwack:
                    {
                        const double ff = f * (1.0 + p1 * 6.0 * std::exp (-ta / 0.012));
                        ph += ff * dt; ph -= std::floor (ph);
                        return std::sin (sk::twoPi * ph) + p2 * 0.5 * rng.bip() * std::exp (-ta / 0.004);
                    }
                    case gBlip:
                    {
                        const double jump = ta > 0.05 ? p2 * 12.0 : 0.0;
                        const double ff = f * std::exp2 (jump / 12.0);
                        ph += ff * dt; ph -= std::floor (ph);
                        return (ph < 0.125 + p1 * 0.375 ? 1.0 : -1.0) * 0.6;
                    }
                    case gCrack:
                    {
                        if (rng.uni() < 0.0005 + p1 * 0.05) c = rng.uni();
                        c *= 0.995 - p2 * 0.01;
                        return rng.bip() * c * 1.5;
                    }
                    case gOsc:
                    {
                        const double dt1 = f * dt;
                        ph += dt1; ph -= std::floor (ph);
                        ph2 += f * std::exp2 (p2 * 40.0 / 1200.0) * dt; ph2 -= std::floor (ph2);
                        auto shape = [&] (double p, double inc)
                        {
                            const double sn = std::sin (sk::twoPi * p);
                            const double tr = 1.0 - 4.0 * std::abs (p - 0.5) ;
                            const double sw = 2.0 * p - 1.0 - polyBlep (p, inc);
                            const double q2 = p + 0.5 - std::floor (p + 0.5);
                            const double sq = (p < 0.5 ? 1.0 : -1.0) + polyBlep (p, inc) - polyBlep (q2, inc);
                            const double pos = p1 * 3.0;
                            const double w0 = std::max (0.0, 1.0 - std::abs (pos - 0.0)), w1 = std::max (0.0, 1.0 - std::abs (pos - 1.0)),
                                         w2 = std::max (0.0, 1.0 - std::abs (pos - 2.0)), w3 = std::max (0.0, 1.0 - std::abs (pos - 3.0));
                            return sn * w0 + tr * w1 + sw * w2 * 0.7 + sq * w3 * 0.6;
                        };
                        return 0.5 * (shape (ph, dt1) + shape (ph2, f * dt));
                    }
                    case gFm:
                    {
                        static const double R[8] = { 0.5, 1.0, 1.5, 2.0, 3.0, 4.0, 5.0, 7.0 };
                        const double ratio = R[(int) (p1 * 7.99)];
                        ph += f * dt; ph -= std::floor (ph);
                        ph2 += f * ratio * dt; ph2 -= std::floor (ph2);
                        const double idx = p2 * 8.0 * std::exp (-ta / std::max (0.02, len * 0.5));
                        return std::sin (sk::twoPi * ph + idx * std::sin (sk::twoPi * ph2));
                    }
                    case gArp:
                    {
                        static const int CH[4][3] = { { 0, 4, 7 }, { 0, 3, 7 }, { 0, 7, 12 }, { 0, 12, 19 } };
                        const double step = 0.03 + (1.0 - p2) * 0.09;
                        const int ci = (int) (p1 * 3.99);
                        const int k = (int) (std::max (0.0, ta) / step) % 3;
                        ph += f * std::exp2 (CH[ci][k] / 12.0) * dt; ph -= std::floor (ph);
                        return (ph < 0.25 ? 1.0 : -1.0) * 0.5;
                    }
                    case gFormant:
                    {
                        const double inc = f * dt;
                        ph += inc; ph -= std::floor (ph);
                        const double glottal = 2.0 * ph - 1.0 - polyBlep (ph, inc);
                        ph2 += 35.0 * dt; ph2 -= std::floor (ph2);
                        const double growl = 1.0 - p2 * 0.7 * (0.5 + 0.5 * std::sin (sk::twoPi * ph2));
                        const double src = glottal * growl + rng.bip() * (0.05 + p2 * 0.25);
                        return (bq[0].process (src) + bq[1].process (src) * 0.7 + bq[2].process (src) * 0.4) * 0.8;
                    }
                    case gWhoosh:
                    {
                        if ((ctr++ & 15) == 0)
                        {
                            const double oct = (p1 - 0.5) * 6.0 * std::min (1.0, std::max (0.0, ta) / len);
                            bq[0].bandpass (sr, std::max (40.0, f * 2.0 * std::exp2 (oct)), 0.7 + p2 * 7.0);
                        }
                        return bq[0].process (pink.process (rng.bip())) * 5.0;
                    }
                    case gShimmer:
                    {
                        static const double RT[6] = { 1.0, 1.5, 2.0, 3.0, 4.0, 6.0 };
                        double s = 0.0;
                        const double spread = 0.002 * (1.0 + p1 * 5.0);
                        for (int i = 0; i < 6; ++i)
                        {
                            pp[i] += f * RT[i] * (1.0 + (i - 2.5) * spread) * dt; pp[i] -= std::floor (pp[i]);
                            s += std::sin (sk::twoPi * pp[i]) * std::pow (1.0 / (i + 1), 1.2 - p2);
                        }
                        ph2 += 5.0 * dt; ph2 -= std::floor (ph2);
                        return s * (0.45 + 0.1 * std::sin (sk::twoPi * ph2));
                    }
                    case gRumble:
                    {
                        const double b = lp.process (brown.process (rng.bip())) * 6.0;
                        ph2 += p2 * 40.0 * dt; ph2 -= std::floor (ph2);
                        return b * (1.0 - p1 + p1 * (0.5 + 0.5 * std::sin (sk::twoPi * ph2)));
                    }
                    case gDust:
                    {
                        const double rate = 20.0 * std::exp2 (p1 * 6.0);
                        const double imp = rng.uni() < rate * dt ? rng.bip() : 0.0;
                        return res.process (imp) * 14.0;
                    }
                    case gSparkle:
                    {
                        const double rate = 4.0 * std::exp2 (p1 * 5.0);
                        if (rng.uni() < rate * dt)
                        {
                            static const double PE[5] = { 1.0, 1.125, 1.25, 1.5, 1.6667 };
                            for (int i = 0; i < 6; ++i)
                                if (pa[i] < 1.0e-3)
                                {
                                    pf[i] = f * std::exp2 (1.0 + std::floor (rng.uni() * (1.0 + p2 * 3.0))) * PE[rng.below (5)];
                                    pa[i] = 0.5 + 0.5 * rng.uni(); pp[i] = 0.0; break;
                                }
                        }
                        double s = 0.0;
                        for (int i = 0; i < 6; ++i)
                            if (pa[i] > 1.0e-4)
                            {
                                pp[i] += pf[i] * dt; pp[i] -= std::floor (pp[i]);
                                s += std::sin (sk::twoPi * pp[i]) * pa[i];
                                pa[i] *= 0.9996 - (1.0 - p2) * 0.0002;
                            }
                        return s * 0.4;
                    }
                    case gFizz:
                    {
                        const double w = rng.bip();
                        const double hp = w - lp.process (w);
                        if (--ctr <= 0) { ctr = (int) (sr / (50.0 + rng.uni() * 350.0)); c = rng.uni(); }
                        return hp * (1.0 - p2 + p2 * c) * 1.4;
                    }
                    case gWind:
                    {
                        const double d = drift.process (rng);
                        if ((ctr++ & 31) == 0)
                            bq[0].bandpass (sr, (300.0 + p1 * 1700.0) * (0.5 + d * 1.5), 1.2);
                        return bq[0].process (pink.process (rng.bip())) * (0.7 + (d - 0.5) * p2 * 1.5) * 2.0;
                    }
                    case gBubbles:
                    {
                        const double rate = 3.0 * std::exp2 (p1 * 4.0);
                        if (rng.uni() < rate * dt)
                            for (int i = 0; i < 4; ++i)
                                if (pa[i] < 1.0e-3)
                                {
                                    pf[i] = 400.0 + rng.uni() * 800.0 * (1.0 - p2 * 0.7);
                                    pa[i] = 0.5 + 0.5 * rng.uni(); pp[i] = 0.0; break;
                                }
                        double s = 0.0;
                        for (int i = 0; i < 4; ++i)
                            if (pa[i] > 1.0e-4)
                            {
                                pf[i] *= 1.0 + 12.0 * dt;
                                pp[i] += pf[i] * dt; pp[i] -= std::floor (pp[i]);
                                s += std::sin (sk::twoPi * pp[i]) * pa[i];
                                pa[i] *= 0.9993;
                            }
                        return s * 0.5;
                    }
                    case gElectric:
                    {
                        if (rng.uni() < (0.0001 + p2 * 0.003)) c = 1.0;
                        c *= 0.998;
                        const double bf = 50.0 + p1 * 70.0;
                        ph += bf * dt; ph -= std::floor (ph);
                        return ((2.0 * ph - 1.0) * 0.4 + rng.bip() * 0.6) * c;
                    }
                    case gFeed:
                    {
                        // your own sample: Control 1 = where it starts, Control 2 = how far each hit strays from there
                        if (feed == nullptr || feedN < 64) return 0.0;
                        const double span = (double) (feedN - 1);
                        if (ctr == 0) { ctr = 1; auxT = span * std::min (0.98, p1 + c * p2 * (1.0 - p1)); }
                        auxT += f / 261.6256;
                        while (auxT >= span) auxT -= span;
                        const int i = (int) auxT;
                        const double fr = auxT - i;
                        const double edge = std::min (1.0, std::min (auxT, span - auxT) / 96.0);     // no click where it wraps
                        return ((double) feed[i] + ((double) feed[i + 1] - (double) feed[i]) * fr) * edge;
                    }
                    default: return 0.0;
                }
            }

            inline double ampEnv(bool gate, bool held) const
            {
                const double ta = t - delay;
                if (ta < 0.0) return 0.0;
                const double a = ta < att ? ta / att : 1.0;
                if (gate && held) return a;
                const double rel = relT >= 0.0 ? (t - relT) : ta;
                const double u = rel / len;
                return u >= 1.0 ? 0.0 : a * std::pow (1.0 - u, (double) L.curve);
            }
        };

        // ---------------------------------------------------------------- voice
        struct Voice
        {
            bool active = false, held = false;
            double time = 0, endT = 0, chokeG = 1.0, chokeC = 1.0;
            std::array<LayerRT, kLayers> lay;
            bool gate = false, loop = false;
            float gain = 1.0f, grit = 0.0f, gainT = 1.0f;
            // what started it (live updates rebuild its patch from this)
            int slot = 0, note = 60;
            double vel = 1.0;
            uint32_t seed = 0;
            float tagA = 0.0f, tagB = 0.0f;
            void init (double sr, int ringLen) { for (auto& l : lay) l.init (sr, ringLen); }
        };
    }

    // The wrapper builds each hit's patch when the hit starts (lanes, mods and switches as they are right then):
    // the engine calls this just before it reads the slot's patch. `follow` is true for a chain step.
    struct HitHook
    {
        virtual ~HitHook() = default;
        virtual void prepareHit (int slot, int note, double vel01, uint32_t seed, bool follow) = 0;
    };

    struct VoiceInfo { bool live = false; int slot = 0, note = 60; double vel = 1.0; uint32_t seed = 0; float tagA = 0, tagB = 0; };

    //==========================================================================
    class Engine
    {
    public:
        int soloLayer = -1;      // >= 0: only that layer sounds (the editor's per-layer play button); -1: all
        Engine() = default;

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            const int ringLen = std::max (1024, (int) (0.1 * sr));
            voices.assign ((size_t) kVoices, detail::Voice());
            for (auto& v : voices) v.init (sr, ringLen);
            fdn.prepare (sr, 2.5);
            fdnInit = fdn;                 // reset() returns to exactly this (reverb wobble phases included)
            lim.prepare (sr, 1.5);
            limRear.prepare (sr, 1.5);
            glide = 1.0 - sk::timeCoef (0.010, sr);
            masterApplied = false;
            reset();
        }

        void reset()
        {
            for (auto& v : voices) v.active = false;
            pool.reset();
            fdn = fdnInit; lim.reset(); limRear.reset();
            for (auto& b : tiltLo) b.reset();
            for (auto& b : tiltHi) b.reset();
            for (auto& o : occ) o.reset();
            fastE = slowE = 0.0; crushCnt = 0; hitCount = 0; histN = 0; seqPos = 0;
            for (auto& h : heldS) h = 0.0;
            takeCounter = 0; takeRng.seed (baseSeed); nPend = 0;
            chokeDecay = sk::timeCoef (0.004, sr);
            stopDecay = sk::timeCoef (0.006, sr);
            masterApplied = false;         // the reverb is back at its defaults: set it again at the next hit
        }

        void regenerate (uint32_t seed)
        {
            baseSeed = seed ? seed : 1u; takeCounter = 0;
            takeRng.seed (baseSeed); seqPos = 0; histN = 0;
        }

        // take modes: 0 Random, 1 No-repeat (not the last few), 2 Sequence, 3 Locked (take `lock`, 1-based)
        void setTakes (int mode, int count, int lock)
        {
            takeMode = std::max (0, std::min (3, mode));
            takes = std::max (1, std::min (32, count));
            lockTake = std::max (1, std::min (32, lock));
        }
        int lastTake() const { return lastTakeIdx + 1; }
        int takeCount() const { return takes; }
        uint32_t lastSeed() const { return lastSeedUsed; }
        int hits() const { return hitCount; }

        void setPatch (int slot, const Patch& p) { if (slot >= 0 && slot < kEvents) patches[(size_t) slot] = p; }
        const Patch& patch (int slot) const { return patches[(size_t) std::max (0, std::min (kEvents - 1, slot))]; }
        void setKitMode (bool on, sk::inst::KeyMap km = {}, int root = 60) { kit = on; keys = km; rootNote = root; }
        bool kitMode() const { return kit; }
        int latency() const { return lim.latency(); }
        int activeVoices() const { return pool.activeCount(); }

        // The Feed generator's sample (mono, at the engine's rate). The caller keeps it alive.
        void setFeed (const float* data, int length) { feed = length >= 64 ? data : nullptr; feedN = feed ? length : 0; }
        // Two numbers the wrapper wants back with VoiceInfo (stored with the next voice that starts).
        void setHitTag (float a, float b) { tagA = a; tagB = b; }

        // note on: voice start with an explicit seed (offline renders and tests use this)
        void trigger (int slot, int note, double vel01, uint32_t seed, bool withMaster = true, double extraSemis = 0.0)
        {
            slot = std::max (0, std::min (kEvents - 1, slot));
            const Patch& p = patches[(size_t) slot];
            const auto st = pool.noteOn (note, p.choke);
            for (int i = 0; i < kVoices; ++i)
                if (st.chokeMask & (1u << i)) voices[(size_t) i].chokeC = chokeDecay;
            auto& v = voices[(size_t) st.voice];
            v.active = true; v.held = true; v.loop = p.loop; v.gate = p.gate || p.loop; v.time = 0; v.chokeG = 1.0; v.chokeC = 1.0;
            v.gain = v.gainT = (float) sk::dbToLin (p.gainDb); v.grit = p.grit;
            v.slot = slot; v.note = note; v.vel = vel01; v.seed = seed; v.tagA = tagA; v.tagB = tagB;
            const double intensity = sk::inst::velToIntensity ((int) std::round (vel01 * 127.0), 0.7);
            // Kit mode: every key plays its sound as made (the key is a trigger, not a pitch)
            const double semis = (kit ? 0.0 : (double) (note - rootNote)) + extraSemis;
            double end = 0.0;
            bool tailFx = false;
            for (int i = 0; i < kLayers; ++i)
            {
                if (soloLayer >= 0 && i != soloLayer) { v.lay[(size_t) i].on = false; continue; }   // auditioning one layer alone
                v.lay[(size_t) i].start (p.layer[i], seed, i, semis, intensity, p);
                if (v.lay[(size_t) i].on)
                {
                    end = std::max (end, v.lay[(size_t) i].endT);
                    for (const auto& f : p.layer[i].fx)
                        if (f.type == fxPitch || f.type == fxComb || f.type == fxSmear || f.type == fxSlap) tailFx = true;
                }
            }
            v.endT = end + (tailFx ? 0.3 : 0.02);
            lastSeedUsed = seed; ++hitCount;
            if (withMaster) { setMaster (p); masterSlotIdx = slot; }
        }

        // a hit with its chain: the main sound now, the follow-ups after their delays
        void play (int slot, int note, double vel01, uint32_t seed, HitHook* hook = nullptr)
        {
            if (hook) hook->prepareHit (slot, note, vel01, seed, false);
            trigger (slot, note, vel01, seed);
            const ChainStep* cs = chain.data();
            int cn = chainN;
            if (kit)
            {
                if (slot < 0 || slot >= kKitSlots) return;
                cs = kitChain[(size_t) slot].data(); cn = kitChainN[(size_t) slot];
            }
            for (int i = 0; i < cn && nPend < kPend; ++i)
            {
                const auto& c = cs[i];
                if (takeRng.uni() > c.chance) continue;
                const int left = std::max (1, (int) std::lround (c.delayMs * 0.001 * sr));
                const double vel = std::min (1.0, vel01 * sk::dbToLin (c.gainDb));
                const uint32_t sd = seed + 0x85EBCA6Bu * (uint32_t) (i + 1);
                if (kit)
                {
                    const int ks = std::max (0, std::min (kKitSlots - 1, c.slot));
                    pend[nPend++] = { left, ks, keys.low + ks, vel, sd, (double) c.semis };
                }
                else
                    pend[nPend++] = { left, c.slot, note + (int) std::lround (c.semis), vel, sd, 0.0 };
            }
        }

        static uint32_t seedForTake (uint32_t base, int takeIndex) { return base + 0x9E3779B1u * (uint32_t) (takeIndex + 1); }

        void setChain (const ChainStep* steps, int n)
        {
            chainN = std::max (0, std::min (kChainMax, n));
            for (int i = 0; i < chainN; ++i) chain[(size_t) i] = steps[i];
        }
        // Kit mode: the chain of one kit key (each step's slot is the kit key that follows)
        void setKitChain (int key, const ChainStep* steps, int n)
        {
            if (key < 0 || key >= kKitSlots) return;
            kitChainN[(size_t) key] = std::max (0, std::min (kChainMax, n));
            for (int i = 0; i < kitChainN[(size_t) key]; ++i) kitChain[(size_t) key][(size_t) i] = steps[i];
        }

        // A key press with the next take's seed. False when the key plays nothing (outside the kit).
        bool hit (int note, double vel01, HitHook* hook = nullptr)
        {
            int slot = 0;
            if (kit) { slot = keys.slot (note); if (slot < 0) return false; }
            play (slot, note, vel01, nextSeed(), hook);
            return true;
        }

        // Stops the Loop sounds a key started. True if there was one.
        bool stopLoop (int note)
        {
            bool any = false;
            for (auto& v : voices)
                if (v.active && v.held && v.loop && v.note == note) { release (v); any = true; }
            return any;
        }
        bool loopHeld() const
        {
            for (const auto& v : voices) if (v.active && v.held && v.loop) return true;
            return false;
        }
        // Lets go of every Loop sound (the host stopped): they end the way a note-off ends a Gate sound.
        void stopLoops()
        {
            for (auto& v : voices) if (v.active && v.held && v.loop) release (v);
        }
        // STOP: everything that sounds fades out in a few milliseconds (Loop and Gate sounds, one-shots and their tails
        // in the voices), and chain steps still waiting are dropped. The shared reverb tail is left to ring out.
        void stopAll()
        {
            nPend = 0;
            pool.releaseAll();
            for (auto& v : voices)
                if (v.active) { v.held = false; v.chokeC = std::min (v.chokeC, stopDecay); }
        }
        // PANIC: as STOP, but at once, and the reverb is cleared too.
        void panic()
        {
            stopAll();
            for (auto& v : voices) v.active = false;
            pool.reset();
            fdn = fdnInit;
            masterApplied = false;      // set again at the next hit, as after reset()
        }

        // kit contract (see SkInstrument.h)
        void midiEvent (int type, int /*channel*/, int d1, int d2, HitHook* hook = nullptr)
        {
            if (type == sk::inst::noteOn)
            {
                if (stopLoop (d1)) { pool.noteOff (d1); return; }     // the same key again ends a Loop sound
                hit (d1, d2 / 127.0, hook);
            }
            else if (type == sk::inst::noteOff)
            {
                const auto m = pool.noteOff (d1);
                for (int i = 0; i < kVoices; ++i) if ((m & (1u << i)) && ! voices[(size_t) i].loop) release (voices[(size_t) i]);
            }
            else if (type == sk::inst::allOff)
            {
                pool.releaseAll();
                for (auto& v : voices) if (v.active && v.held) release (v);
            }
        }

        //----------------------------------------------------------------------
        // Held sounds (Gate, Loop) can follow their parameters while they play.
        VoiceInfo voiceInfo (int i) const
        {
            const auto& v = voices[(size_t) i];
            return { v.active && v.gate && v.held, v.slot, v.note, v.vel, v.seed, v.tagA, v.tagB };
        }
        void liveUpdate (int i, const Patch& p)
        {
            auto& v = voices[(size_t) i];
            if (! v.active) return;
            v.gainT = (float) sk::dbToLin (p.gainDb); v.grit = p.grit;
            for (int l = 0; l < kLayers; ++l) v.lay[(size_t) l].live (p.layer[l]);
        }
        // The slot whose master settings (tone, room, width...) are in use: the last main hit's.
        int masterSlot() const { return masterSlotIdx; }

        // Master settings (only what changed is recomputed). Called at each main hit; the wrapper also calls it
        // when a parameter moves, so the master follows the controls between hits.
        void setMaster (const Patch& p)
        {
            const bool all = ! masterApplied;
            if ((all || p.tilt != master.tilt) && p.tilt != 0.0f)
                for (int c = 0; c < 4; ++c) { tiltLo[c].lowShelf (sr, 250.0, p.tilt); tiltHi[c].highShelf (sr, 4000.0, -p.tilt); }
            if (all || p.occlude != master.occlude) for (auto& o : occ) o.set (sr, p.occlude);
            if (all || p.size != master.size || p.decay != master.decay || p.damp != master.damp)
                fdn.set (0.4 + p.size * 1.8, p.decay, p.damp, 1.0);
            if (all || p.ceilingDb != master.ceilingDb)
            {
                lim.setCeiling (sk::dbToLin (p.ceilingDb));
                limRear.setCeiling (sk::dbToLin (p.ceilingDb));
            }
            master = p;
            masterApplied = true;
        }

        //----------------------------------------------------------------------
        // process = processPre (voices and master built-ins) then processPost (the limiter). The Rack sits between them.
        void process (double& outL, double& outR)
        {
            processPre (outL, outR);
            processPost (outL, outR);
        }

        void processPost (double& l, double& r)
        {
            double a, b;
            lim.process (l, r, a, b);
            l = a; r = b;
        }
        // the rear pair's own limiter (same delay as the front)
        void processPostRear (double& l, double& r)
        {
            double a, b;
            limRear.process (l, r, a, b);
            l = a; r = b;
        }

        // `rear` (two values: rear left, rear right) is filled when given: surround. Each layer's Depth moves
        // it from the front pair to the rear pair; the stereo path is the same either way when Depth is 0.
        void processPre (double& outL, double& outR, HitHook* hook = nullptr, double* rear = nullptr)
        {
            for (int i = 0; i < nPend;)
            {
                if (--pend[i].left <= 0)
                {
                    const Pend q = pend[i];
                    pend[i] = pend[--nPend];
                    if (hook) hook->prepareHit (q.slot, q.note, q.vel, q.seed, true);
                    trigger (q.slot, q.note, q.vel, q.seed, false, q.semis);
                }
                else ++i;
            }
            double L = 0.0, R = 0.0, RL = 0.0, RR = 0.0;
            for (int vi = 0; vi < kVoices; ++vi)
            {
                auto& v = voices[(size_t) vi];
                if (! v.active) continue;
                const double dt = 1.0 / sr;
                double vl = 0.0, vr = 0.0, bl = 0.0, br = 0.0;
                for (auto& ly : v.lay)
                {
                    if (! ly.on) continue;
                    ly.t = v.time;
                    if (ly.t < ly.delay) continue;
                    const double e = ly.ampEnv (v.gate, v.held);
                    if (e <= 0.0 && (! v.gate || ! v.held) && ly.t >= ly.endT) { ly.on = false; continue; }
                    double s = ly.genSample (feed, feedN) * e;
                    if (ly.L.ftype != 0)
                    {
                        if ((ly.fctr++ & 15) == 0)
                        {
                            const double fc = std::max (20.0, std::min (0.45 * sr, ly.L.cutoff * std::exp2 (ly.L.fenv * e)));
                            const double q = 0.5 + ly.L.res * 8.0;
                            if (ly.L.ftype == 1) ly.filt.lowpass (sr, fc, q);
                            else if (ly.L.ftype == 2) ly.filt.highpass (sr, fc, q);
                            else ly.filt.bandpass (sr, fc, q);
                        }
                        s = ly.filt.process (s);
                    }
                    for (int k = 0; k < kFx; ++k)
                        if (ly.L.fx[k].type != fxOff) s = ly.fx[k].process (ly.L.fx[k], s, sr);
                    if (v.grit > 0.0f)
                    {
                        const double g = v.grit;
                        s += (sk::sat (s * (1.0 + g * 12.0)) * 0.9 - s) * std::min (1.0, g * 1.5);
                        if (g > 0.5) { const double q = std::exp2 (std::floor (14.0 - (g - 0.5) * 16.0)); s = std::round (s * q) / q; }
                    }
                    ly.gl += (ly.tgl - ly.gl) * glide; ly.gr += (ly.tgr - ly.gr) * glide;
                    if (rear != nullptr)
                    {
                        vl += s * ly.gl * ly.fg; vr += s * ly.gr * ly.fg;
                        bl += s * ly.gl * ly.rg; br += s * ly.gr * ly.rg;
                    }
                    else { vl += s * ly.gl; vr += s * ly.gr; }
                }
                v.time += dt;
                if (v.chokeC < 1.0) { v.chokeG *= v.chokeC; if (v.chokeG < 1.0e-4) { v.active = false; pool.voiceDone (vi); continue; } }
                v.gain += (v.gainT - v.gain) * (float) glide;
                const double g = v.gain * v.chokeG;
                L += vl * g; R += vr * g; RL += bl * g; RR += br * g;
                const bool alive = v.gate && v.held ? true : (v.time < v.endT);
                if (! alive) { v.active = false; pool.voiceDone (vi); }
            }

            // master
            const Patch& m = master;
            if (m.space > 0.0001f)
            {
                double wl = 0.0, wr = 0.0;
                if (rear != nullptr)
                {
                    double o[8];
                    fdn.processMulti (0.5 * (L + R + RL + RR) * m.space, o, wl, wr);
                    RL += (o[0] + o[2] - o[4] - o[6]) * 0.4;
                    RR += (o[1] + o[3] - o[5] - o[7]) * 0.4;
                }
                else fdn.process (0.5 * (L + R) * m.space, wl, wr);
                L += wl; R += wr;
            }
            if (m.tilt != 0.0f)
            {
                L = tiltHi[0].process (tiltLo[0].process (L));
                R = tiltHi[1].process (tiltLo[1].process (R));
                if (rear != nullptr) { RL = tiltHi[2].process (tiltLo[2].process (RL)); RR = tiltHi[3].process (tiltLo[3].process (RR)); }
            }
            if (m.punch > 0.0001f)
            {
                const double d = std::abs (L) + std::abs (R) + std::abs (RL) + std::abs (RR);
                fastE += (d - fastE) * (d > fastE ? 0.2 : 0.01);
                slowE += (d - slowE) * (d > slowE ? 0.01 : 0.001);
                const double g = std::min (3.0, std::max (0.5, std::pow ((fastE + 1.0e-4) / (slowE + 1.0e-4), m.punch * 0.5)));
                L *= g; R *= g; RL *= g; RR *= g;
            }
            if (m.width != 1.0f)
            {
                const double M = 0.5 * (L + R), S = 0.5 * (L - R) * m.width;
                L = M + S; R = M - S;
            }
            if (m.mdiv > 1 || m.mbits < 16)
            {
                if (--crushCnt <= 0)
                {
                    const double q = std::exp2 ((double) std::max (2, m.mbits) - 1.0);
                    heldS[0] = std::round (L * q) / q; heldS[1] = std::round (R * q) / q;
                    heldS[2] = std::round (RL * q) / q; heldS[3] = std::round (RR * q) / q;
                    crushCnt = std::max (1, m.mdiv);
                }
                L = heldS[0]; R = heldS[1]; RL = heldS[2]; RR = heldS[3];
            }
            if (m.occlude > 0.0001f)
            {
                const double og = 1.0 - 0.35 * m.occlude;
                L = occ[0].process (L) * og; R = occ[1].process (R) * og;
                if (rear != nullptr) { RL = occ[2].process (RL) * og; RR = occ[3].process (RR) * og; }
            }
            outL = L; outR = R;
            if (rear != nullptr) { rear[0] = RL; rear[1] = RR; }
        }

    private:
        void release (detail::Voice& v)
        {
            if (! v.gate || ! v.held) return;   // one-shots ignore note-off
            v.held = false;
            for (auto& ly : v.lay) if (ly.on) { ly.relT = v.time; ly.endT = v.time + ly.len; }
            double e = v.time;
            for (auto& ly : v.lay) if (ly.on) e = std::max (e, ly.endT);
            v.endT = e + 0.3;
        }

        uint32_t nextSeed()
        {
            int idx = 0;
            const int K = takes;
            switch (takeMode)
            {
                case 1:
                {
                    const int avoid = std::min (std::min (4, K - 1), histN);
                    for (int tries = 0; tries < 16; ++tries)
                    {
                        idx = takeRng.below (K);
                        bool seen = false;
                        for (int i = 0; i < avoid; ++i) if (hist[i] == idx) seen = true;
                        if (! seen) break;
                    }
                    break;
                }
                case 2: idx = seqPos++ % K; break;
                case 3: idx = std::min (K, lockTake) - 1; break;
                default: idx = takeRng.below (K); break;
            }
            for (int i = 7; i > 0; --i) hist[i] = hist[i - 1];
            hist[0] = idx; histN = std::min(8, histN + 1);
            lastTakeIdx = idx;
            ++takeCounter;
            return seedForTake (baseSeed, idx);
        }

        double sr = 48000.0;
        std::vector<detail::Voice> voices;
        sk::inst::VoicePool<kVoices> pool;
        std::array<Patch, kEvents> patches {};
        Patch master {};
        bool masterApplied = false;
        int masterSlotIdx = 0;
        bool kit = false; sk::inst::KeyMap keys {}; int rootNote = 60;
        uint32_t baseSeed = 1u, takeCounter = 0;
        double chokeDecay = 0.99, stopDecay = 0.99, glide = 0.002;
        sk::Fdn8 fdn, fdnInit;
        sk::Limiter lim, limRear;
        sk::Biquad tiltLo[4], tiltHi[4];
        sk::Occluder occ[4];
        static constexpr int kPend = 16;
        struct Pend { int left; int slot; int note; double vel; uint32_t seed; double semis; };
        Pend pend[kPend] {};
        int nPend = 0, chainN = 0;
        std::array<ChainStep, kChainMax> chain {};
        std::array<std::array<ChainStep, kChainMax>, kKitSlots> kitChain {};
        std::array<int, kKitSlots> kitChainN {};
        const float* feed = nullptr;
        int feedN = 0;
        float tagA = 0.0f, tagB = 0.0f;
        double fastE = 0.0, slowE = 0.0, heldS[4] = {};
        int crushCnt = 0;
        // takes: which of K variations of the sound plays next
        int takeMode = 0, takes = 8, lockTake = 1, seqPos = 0, hist[8] = {}, histN = 0, lastTakeIdx = 0, hitCount = 0;
        uint32_t lastSeedUsed = 0;
        Rng takeRng;
    };

    //==========================================================================
    // Event templates: starting points for the ten events (presets build on these in step 3).
    inline Layer mk (int gen, float level, float delayMs, float lengthMs, float curve, float pitch, float penvSemis,
                     float penvMs, float p1, float p2)
    {
        Layer l; l.gen = gen; l.level = level; l.delayMs = delayMs; l.lengthMs = lengthMs; l.curve = curve;
        l.pitch = pitch; l.penvSemis = penvSemis; l.penvMs = penvMs; l.p1 = p1; l.p2 = p2;
        return l;
    }

    inline Patch makeEvent (int e)
    {
        Patch p;
        switch (e)
        {
            case evHit:
                p.layer[0] = mk (gClick, 0.9f, 0, 25, 2, 0, 0, 60, 0.7f, 0.4f);
                p.layer[1] = mk (gOsc, 0.9f, 0, 240, 3, -24, 18, 70, 0.0f, 0.1f); p.layer[1].keyFollow = 0;
                p.layer[2] = mk (gRumble, 0.6f, 0, 380, 2, -24, 0, 60, 0.2f, 0.3f); p.layer[2].keyFollow = 0;
                p.layer[3] = mk (gDust, 0.4f, 0, 160, 2, 0, 0, 60, 0.7f, 0.6f);
                p.space = 0.12f; p.punch = 0.4f; break;
            case evPickup:
                p.layer[0] = mk (gBlip, 0.6f, 0, 200, 2, 12, 0, 60, 0.3f, 1.0f);
                p.layer[1] = mk (gOsc, 0.4f, 0, 300, 2.5f, 12, 0, 60, 0.0f, 0.2f);
                p.layer[2] = mk (gShimmer, 0.4f, 20, 600, 2, 12, 0, 60, 0.4f, 0.4f);
                p.layer[3] = mk (gSparkle, 0.4f, 30, 500, 2, 12, 0, 60, 0.6f, 0.5f);
                p.space = 0.25f; break;
            case evCast:
                p.layer[0] = mk (gBurst, 0.5f, 0, 90, 2, 0, 0, 60, 0.5f, 0.5f);
                p.layer[1] = mk (gFm, 0.7f, 0, 800, 1.5f, -5, 12, 250, 0.4f, 0.4f);
                p.layer[2] = mk (gWhoosh, 0.7f, 0, 1000, 1.2f, 0, 0, 60, 0.9f, 0.4f);
                p.layer[3] = mk (gSparkle, 0.5f, 100, 1000, 1.5f, 12, 0, 60, 0.7f, 0.6f);
                p.layer[1].attackMs = 30; p.layer[2].attackMs = 200;
                p.space = 0.4f; p.decay = 2.2f; break;
            case evCreature:
                p.layer[0] = mk (gBurst, 0.35f, 0, 70, 2, 0, 0, 60, 0.4f, 0.5f);
                p.layer[1] = mk (gFormant, 0.9f, 0, 1200, 1.2f, -17, -5, 500, 0.15f, 0.7f); p.layer[1].attackMs = 60;
                p.layer[2] = mk (gRumble, 0.5f, 0, 1100, 1.5f, -30, 0, 60, 0.3f, 0.2f); p.layer[2].keyFollow = 0;
                p.layer[3] = mk (gFizz, 0.2f, 0, 900, 1.5f, 0, 0, 60, 0.4f, 0.8f);
                p.layer[1].fx[0].type = fxDrive; p.layer[1].fx[0].a = 0.4f; p.layer[1].fx[0].b = 0.7f;
                p.space = 0.2f; break;
            case evUI:
                p.layer[0] = mk (gClick, 0.5f, 0, 15, 2, 0, 0, 60, 0.9f, 0.2f);
                p.layer[1] = mk (gOsc, 0.7f, 0, 110, 3, 12, 0, 60, 0.0f, 0.0f);
                p.layer[1].fx[0].type = fxCrush; p.layer[1].fx[0].a = 0.4f; p.layer[1].fx[0].b = 0.2f; break;
            case evDoor:
                p.layer[0] = mk (gClick, 0.8f, 0, 30, 2, 0, 0, 60, 0.3f, 0.7f);
                p.layer[1] = mk (gOsc, 0.7f, 20, 900, 1.2f, -17, -7, 700, 0.66f, 0.8f); p.layer[1].keyFollow = 0; p.layer[1].attackMs = 80;
                p.layer[1].ftype = 1; p.layer[1].cutoff = 900; p.layer[1].res = 0.5f;
                p.layer[1].fx[0].type = fxComb; p.layer[1].fx[0].a = 0.35f; p.layer[1].fx[0].b = 0.7f;
                p.layer[2] = mk (gRumble, 0.4f, 0, 700, 2, -24, 0, 60, 0.5f, 0.3f); p.layer[2].keyFollow = 0;
                p.layer[3] = mk (gDust, 0.4f, 0, 600, 1.5f, 0, 0, 60, 0.5f, 0.3f);
                p.space = 0.1f; break;
            case evExplosion:
                p.layer[0] = mk (gBurst, 1.0f, 0, 140, 2, 0, 0, 60, 0.8f, 0.5f);
                p.layer[1] = mk (gOsc, 1.0f, 0, 1100, 2.5f, -36, 24, 150, 0.0f, 0.1f); p.layer[1].keyFollow = 0;
                p.layer[2] = mk (gRumble, 0.9f, 0, 2800, 1.6f, -30, 0, 60, 0.4f, 0.3f); p.layer[2].keyFollow = 0;
                p.layer[3] = mk (gCrack, 0.5f, 40, 1800, 1.8f, 0, 0, 60, 0.4f, 0.4f);
                p.layer[1].fx[0].type = fxDrive; p.layer[1].fx[0].a = 0.5f; p.layer[1].fx[0].b = 0.2f;
                p.space = 0.5f; p.size = 0.8f; p.decay = 2.8f; p.punch = 0.5f; p.tilt = 2.0f; break;
            case evWhoosh:
                p.layer[2] = mk (gWhoosh, 0.9f, 0, 800, 1.0f, 0, 0, 60, 0.95f, 0.45f); p.layer[2].attackMs = 250;
                p.layer[3] = mk (gWind, 0.5f, 0, 900, 1.2f, 0, 0, 60, 0.5f, 0.5f); p.layer[3].attackMs = 200;
                p.space = 0.15f; p.width = 1.4f; break;
            case evPowerup:
                p.layer[1] = mk (gArp, 0.6f, 0, 800, 1.5f, 0, 0, 60, 0.0f, 0.6f);
                p.layer[1].penvSemis = -12; p.layer[1].penvMs = 400;     // starts low, settles up
                p.layer[2] = mk (gShimmer, 0.4f, 100, 900, 1.5f, 12, 0, 60, 0.5f, 0.5f);
                p.layer[3] = mk (gSparkle, 0.5f, 200, 900, 1.5f, 12, 0, 60, 0.8f, 0.6f);
                p.space = 0.3f; break;
            case evFail:
                p.layer[0] = mk (gThwack, 0.6f, 0, 60, 2, -12, 0, 60, 0.4f, 0.5f);
                p.layer[1] = mk (gOsc, 0.8f, 0, 800, 1.5f, -12, -12, 600, 0.66f, 0.7f);
                p.layer[1].fx[0].type = fxCrush; p.layer[1].fx[0].a = 0.5f; p.layer[1].fx[0].b = 0.3f;
                p.layer[3] = mk (gElectric, 0.35f, 0, 700, 1.5f, 0, 0, 60, 0.4f, 0.5f);
                p.space = 0.1f; break;
            default: break;
        }
        return p;
    }

    //==========================================================================
    // Offline helper: one hit rendered to a buffer (stereo interleaved), until it is silent
    // or maxSeconds. For tests, Evolve previews and the batch renderer.
    inline std::vector<float> renderHit (Engine& eng, int slot, int note, double vel01, uint32_t seed,
                                         double sr, double maxSeconds, bool trimSilence = true)
    {
        std::vector<float> out;
        eng.trigger (slot, note, vel01, seed);
        const int n = (int) (maxSeconds * sr);
        out.reserve ((size_t) n * 2);
        int quiet = 0;
        for (int i = 0; i < n; ++i)
        {
            double l, r;
            eng.process (l, r);
            out.push_back ((float) l); out.push_back ((float) r);
            quiet = (std::abs (l) + std::abs (r) < 1.0e-5) ? quiet + 1 : 0;
            if (trimSilence && eng.activeVoices() == 0 && quiet > (int) (0.25 * sr)) break;
        }
        return out;
    }
}
