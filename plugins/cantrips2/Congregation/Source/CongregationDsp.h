#pragma once

// Congregation DSP: a murmuring cult, built from formant voices (plain C++).
//
// Up to 32 people. Each has a voice (a sawtooth and breath noise through three
// formant filters), a place around you, a distance, a pitch they chant on and
// a syllable rhythm they mutter in. Fervour moves every person, one by one,
// from a whisper (breath), through a murmur (unintelligible syllables) to a
// chant (a held note in the key and scale, with vibrato and drift). The whole
// crowd breathes together on the Cadence (Swell), a little out of step.
// Distance sets level, brightness, reverb send and how far around you they
// stand. Output is a stereo pair through the Summoner Kit's spatial renderer,
// so 5.1, 7.1 and binaural put them around you.
//
// It generates its own sound, so an offline render with no input gives a loop.
// No allocation in process().

#include "SkDsp.h"
#include "SkSpatial.h"
#include "CongregationParams.h"
#include <array>
#include <cmath>

namespace cng
{
    class Dsp
    {
    public:
        static constexpr int kMax = 32;

        struct MemberView { float az = 0.0f, rad = 0.0f, amp = 0.0f; float wW = 0.0f, wM = 0.0f, wC = 0.0f; };
        struct View
        {
            float level = 0.0f, cycle = 0.0f, swell = 0.0f, hush = 0.0f, root = 0.0f;
            int members = 12;
            std::array<MemberView, kMax> m {};
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            limiter.prepare (sr);
            spatial.prepare (sr);
            reverb.prepare (sr, 2.5, 41041u);
            envIn.set (sr, 0.01, 0.4);
            dcC = sk::lpCoef (18.0, sr);
            regenerate (1u);
            reset();
        }

        void reset()
        {
            for (auto& m : mem) { for (auto& f : m.f) f.reset(); m.lpS = 0.0; m.env = 0.0; m.amp = 0.0; }
            reverb.reset(); limiter.reset();
            envIn.v = 0.0; hush = 0.0; follow = 1.0; dcS.fill (0.0); outLvl = 0.0;
            snap = true; ctl = 0;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode()) { spatial.setMode (m); snap = true; }
        }

        void command (int) {}
        void event (int, float, float, float) {}

        void regenerate (unsigned int seed)
        {
            rng.seed (seed);
            for (int i = 0; i < kMax; ++i)
            {
                auto& m = mem[(size_t) i];
                m.rank = rng.uni();
                m.rank2 = rng.uni();
                m.size = 0.88 + 0.28 * rng.uni();
                m.speechF = 85.0 + 120.0 * rng.uni();
                m.detune = rng.bip();
                m.vibRate = 4.4 + 1.8 * rng.uni();
                m.vibPh = rng.uni(); m.vibDepth = 0.5 + 0.5 * rng.uni();
                m.ph = rng.uni();
                m.swellOff = rng.uni();
                m.azBase = sk::wrapPi ((double) i * 2.399963229728653 + rng.bip() * 0.2);
                m.degree = rng.below (6);
                m.octave = m.rank < 0.28 ? -12.0 : (m.rank > 0.86 ? 12.0 : 0.0);
                m.holdT = rng.range (2.0, 18.0);
                m.sylT = rng.range (0.0, 0.5); m.sylTarget = 0.0; m.sylEnv = 0.0;
                m.vowelA = rng.below (5); m.vowelB = rng.below (5); m.vowelMix = rng.uni();
                m.f0Speech = m.speechF;
                m.lead = rng.uni();
                m.noiseSeed = rng.next() | 1u;
                m.semiNow = m.semiTgt = 0.0;
                m.freshPitch = true;
            }
            snap = true;
        }

        void setParams (const float* v) { for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i]; }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (--ctl <= 0) { ctl = kCtl; control(); }

            const double e = envIn.process (0.5 * (inL + inR));
            const double eLvl = std::min (1.0, e * 8.0);
            hush += ((1.0 - reactAmt * eLvl) - hush) * 0.0008;
            follow += ((1.0 - followAmt + followAmt * eLvl) - follow) * 0.0015;

            spatial.begin (bus);
            const int nv = bus.n;
            double revIn = 0.0, sumOut = 0.0;

            for (int i = 0; i < kMax; ++i)
            {
                auto& m = mem[(size_t) i];
                m.act += ((i < members ? 1.0 : 0.0) - m.act) * 0.0006;
                if (m.act < 0.0005) { m.amp *= 0.99; continue; }

                // the source: a saw and breath
                m.ph += m.f0Now / sr; if (m.ph >= 1.0) m.ph -= 1.0;
                m.noiseSeed ^= m.noiseSeed << 13; m.noiseSeed ^= m.noiseSeed >> 17; m.noiseSeed ^= m.noiseSeed << 5;
                const double noise = ((m.noiseSeed >> 8) * (1.0 / 16777216.0)) * 2.0 - 1.0;
                const double saw = 2.0 * m.ph - 1.0;
                m.sylEnv += ((m.sylTarget) - m.sylEnv) * (m.sylTarget > m.sylEnv ? 0.0016 : 0.0007);
                m.env += (m.envT - m.env) * 0.0012;
                const double src = saw * m.av + noise * m.an;

                double y = m.f[0].process (src) + 0.7 * m.f[1].process (src) + 0.45 * m.f[2].process (src);
                y *= m.env * m.gain * m.act * hush * follow;
                m.lpS = m.lpC * m.lpS + (1.0 - m.lpC) * y;
                y = m.lpS;

                if (moving) sk::approach (m.pan, m.tgt, 0.003, nv);
                bus.add (y, m.pan);
                revIn += y * m.send;
                sumOut += y * y;
                m.amp = std::max (m.amp * 0.9997, std::abs (y) * 6.0);
            }
            levelNow = std::max (levelNow * 0.9997, std::sqrt (sumOut) * 3.0);

            // the room
            double rev[8], rL, rR;
            reverb.processMulti (revIn * 0.3, rev, rL, rR);
            const double rg = roomGain;
            for (auto& r : rev) r *= rg;
            spatial.reverb (bus, rev, rL * 0.5 * rg, rR * 0.5 * rg);

            bus.scaleAll (outGain);
            bus.dryL = inL * dryAmt;
            bus.dryR = inR * dryAmt;
            spatial.render (bus, out);
            for (int c = 0; c < 2; ++c) { dcS[(size_t) c] = dcC * dcS[(size_t) c] + (1.0 - dcC) * out[c]; out[c] -= dcS[(size_t) c]; }
            limiter.process (out, spatial.outputs());
            outLvl = std::max (outLvl * 0.9996, std::abs (out[0]) + std::abs (out[1]));
        }

        void fillView (View& v) const
        {
            v.level = (float) std::min (1.0, outLvl * 1.6);
            v.cycle = (float) cyc;
            v.swell = (float) swellNow;
            v.hush = (float) hush;
            v.root = (float) rootHz;
            v.members = members;
            for (int i = 0; i < kMax; ++i)
            {
                const auto& m = mem[(size_t) i];
                auto& o = v.m[(size_t) i];
                o.az = (float) m.az; o.rad = (float) m.radius;
                o.amp = (float) std::min (1.0, m.amp * m.act);
                o.wW = (float) m.wW; o.wM = (float) m.wM; o.wC = (float) m.wC;
            }
        }

    private:
        static constexpr int kCtl = 64;
        static constexpr double kTrim = 0.7;

        struct Member
        {
            double rank = 0, rank2 = 0, size = 1, speechF = 120, detune = 0, vibRate = 5, vibPh = 0, vibDepth = 1, ph = 0, swellOff = 0;
            double azBase = 0, az = 0, radius = 0.5, holdT = 8;
            int degree = 0;
            double octave = 0, semiNow = 0, semiTgt = 0;
            double sylT = 0, sylEnv = 0, sylTarget = 0, f0Speech = 120, vowelMix = 0, lead = 0;
            int vowelA = 0, vowelB = 0;
            std::array<sk::Biquad, 3> f;
            std::array<double, 3> ff { 700.0, 1100.0, 2500.0 };
            double f0Now = 120.0, av = 0, an = 0, env = 0, envT = 0, gain = 1.0, act = 0.0, amp = 0.0;
            double wW = 0, wM = 0, wC = 0;
            double lpC = 0.5, lpS = 0.0, send = 0.2;
            unsigned int noiseSeed = 1;
            bool freshPitch = true;
            sk::Pan pan, tgt;
        };

        // Formants (F1, F2, F3) of A, O, U, E, I.
        static void vowelFormants (double pos, double* f)
        {
            static const double tab[5][3] = { { 730, 1090, 2440 }, { 570, 840, 2410 }, { 300, 870, 2240 }, { 530, 1840, 2480 }, { 270, 2290, 3010 } };
            pos = sk::clampd (pos, 0.0, 4.0);
            const int i = std::min (3, (int) pos);
            const double t = pos - i;
            for (int k = 0; k < 3; ++k) f[k] = tab[i][k] + (tab[i + 1][k] - tab[i][k]) * t;
        }

        void control()
        {
            const auto P = [this] (int i) { return (double) prm[(size_t) i]; };
            members = std::max (1, std::min (kMax, (int) std::lround (P (pFaithful))));
            fervour = P (pFervour) * 0.01;
            dist = P (pDistance) * 0.01;
            discord = P (pDiscord) * 0.01;
            const int key = std::max (0, std::min (11, (int) std::lround (P (pKey))));
            scaleIdx = std::max (0, std::min (4, (int) std::lround (P (pScale))));
            vowelPos = P (pVowel) * 0.04;
            period = P (pCadence);
            swellAmt = P (pSwell) * 0.01;
            reactAmt = P (pReact) * 0.01;
            followAmt = P (pFollow) * 0.01;
            dryAmt = P (pDry) * 0.01;
            outGain = sk::dbToLin (P (pLevel)) * kTrim / std::sqrt ((double) members) * 4.2;
            limiter.setCeiling (sk::dbToLin (P (pCeiling)));
            rootHz = 440.0 * std::pow (2.0, (36.0 + key - 69.0) / 12.0);

            const double dt = (double) kCtl / sr;
            cyc += dt / std::max (1.0, period);
            cyc -= std::floor (cyc);
            swellNow = 0.5 - 0.5 * std::cos (sk::twoPi * cyc);

            // the room: far is bigger, longer and duller
            roomGain = 0.45 + 0.8 * dist;
            reverb.set (0.85 + 1.5 * dist, 1.5 + 4.8 * dist, 5200.0 - 3000.0 * dist, 1.0);

            static const double scales[5][6] = {
                { 0, 7, 12, 0, 7, -5 }, { 0, 3, 7, 10, 12, 5 }, { 0, 1, 3, 7, 8, 12 }, { 0, 2, 3, 7, 8, 11 }, { 0, 1, 2, 6, 7, 13 } };

            const double spreadAz = sk::pi * (1.0 - 0.62 * dist);
            bool placeAgain = snap || std::abs (dist - lastDist) > 1.0e-4;
            lastDist = dist;

            for (int i = 0; i < kMax; ++i)
            {
                auto& m = mem[(size_t) i];
                if (i >= members && m.act < 0.0005) continue;

                // fervour, member by member: 0 whisper, 1 murmur, 2 chant
                const double x = sk::clampd (fervour * 2.0 + (m.rank - 0.5) * 0.9, 0.0, 2.0);
                m.wW = std::max (0.0, 1.0 - x);
                m.wM = std::max (0.0, 1.0 - std::abs (x - 1.0));
                m.wC = std::max (0.0, x - 1.0);

                // chant pitch: a note of the scale, wandering slowly
                m.holdT -= dt;
                if (m.holdT <= 0.0)
                {
                    m.holdT = rng.range (0.6, 1.4) * std::max (4.0, period) * (0.5 + rng.uni());
                    m.degree = rng.below (6);
                    if (rng.chance (0.18 + 0.5 * discord)) m.degree = rng.below (6);
                }
                const double leak = discord * 1.6 * (m.detune);   // strays off the scale
                m.semiTgt = scales[scaleIdx][m.degree] + m.octave + (discord > 0.5 && m.rank2 > 0.75 ? leak : 0.0);
                if (m.freshPitch) { m.semiNow = m.semiTgt; m.freshPitch = false; }
                m.semiNow += (m.semiTgt - m.semiNow) * 0.02;
                m.vibPh += dt * m.vibRate; m.vibPh -= std::floor (m.vibPh);
                const double vib = m.vibDepth * (0.12 + 0.35 * fervour) * sk::sin01 (m.vibPh);
                const double cents = m.detune * (6.0 + 45.0 * discord);
                const double fChant = rootHz * std::pow (2.0, (m.semiNow + vib + cents * 0.01) / 12.0);

                // murmur: syllables
                m.sylT -= dt;
                if (m.sylT <= 0.0)
                {
                    const bool speak = m.sylTarget < 0.5 ? rng.chance (0.75) : rng.chance (0.12);
                    if (speak)
                    {
                        m.sylTarget = 1.0; m.sylT = rng.range (0.07, 0.24);
                        m.vowelA = rng.below (5); m.vowelB = rng.below (5); m.vowelMix = rng.uni();
                        m.f0Speech = m.speechF * rng.range (0.85, 1.25);
                    }
                    else { m.sylTarget = 0.0; m.sylT = rng.range (0.05, 0.55); }
                }

                // source mix
                const double chantFrac = m.wC;
                m.f0Now = std::exp (std::log (m.f0Speech) * (1.0 - chantFrac) + std::log (fChant) * chantFrac);
                m.av = m.wM * 0.85 + m.wC * 1.0;
                m.an = m.wW * 1.0 + m.wM * 0.28 + m.wC * 0.10;
                const double sw = std::pow (0.5 - 0.5 * std::cos (sk::twoPi * sk::frac (cyc + 0.3 * m.swellOff)), 1.25);
                const double sustain = (1.0 - swellAmt) + swellAmt * sw;
                m.envT = (m.wW * m.sylEnv * 1.0 + m.wM * m.sylEnv * 1.0 + m.wC * sustain) * (0.35 + 0.65 * (0.4 + 0.6 * (m.wC + m.wM * 0.5 + m.wW * 0.3)));
                m.gain = (m.wW * 1.7 + m.wM * 1.1 + m.wC * 1.0);

                // distance of this person
                const double r = sk::clampd (dist * (0.55 + 0.9 * m.rank2), 0.0, 1.0);
                m.radius = r;
                const double dg = std::pow (1.0 - 0.82 * r, 1.25);
                m.gain *= dg;
                m.lpC = sk::lpCoef (17000.0 - 15500.0 * r, sr);
                m.send = 0.10 + 0.9 * r;

                // formants: the chosen vowel for chant, a random pair for speech
                double fa[3], fb[3], fv[3];
                vowelFormants (vowelPos + (m.size - 1.0) * 0.2, fa);
                vowelFormants ((double) m.vowelA, fb);
                double fc[3]; vowelFormants ((double) m.vowelB, fc);
                for (int k = 0; k < 3; ++k)
                {
                    const double speech = fb[k] + (fc[k] - fb[k]) * m.vowelMix;
                    fv[k] = (speech * (1.0 - chantFrac) + fa[k] * chantFrac) * m.size;
                    m.ff[(size_t) k] += (fv[k] - m.ff[(size_t) k]) * 0.35;
                }
                const double q = 10.0 - 6.0 * m.wW;
                m.f[0].bandpass (sr, m.ff[0], q);
                m.f[1].bandpass (sr, m.ff[1], q * 1.2);
                m.f[2].bandpass (sr, m.ff[2], q * 1.4);

                // where they stand
                if (placeAgain || snap || moving)
                {
                    m.az = sk::wrapPi (m.azBase * spreadAz / sk::pi);
                    const double stereoPan = std::sin (m.az) * (1.0 - 0.3 * dist);
                    spatial.placePan (m.tgt, m.az, 0.0, stereoPan);
                    if (snap) m.pan = m.tgt;
                }
            }
            moving = placeAgain || moveTicks > 0;
            moveTicks = placeAgain ? 120 : std::max (0, moveTicks - 1);
            snap = false;
        }

        //======================================================================
        double sr = 48000.0;
        int ctl = 0, members = 12, scaleIdx = 0, moveTicks = 0;
        bool snap = true, moving = false;
        std::array<float, kNumParams> prm {};
        std::array<Member, kMax> mem;
        double fervour = 0.55, dist = 0.35, discord = 0.25, vowelPos = 1.0, period = 14.0, swellAmt = 0.55, reactAmt = 0.0, followAmt = 0.0, follow = 1.0;
        double dryAmt = 1.0, outGain = 0.5, rootHz = 73.4, roomGain = 0.6, cyc = 0.0, swellNow = 0.0, lastDist = -1.0;
        double hush = 1.0, levelNow = 0.0, outLvl = 0.0, dcC = 0.999;
        std::array<double, 2> dcS {};
        sk::Env envIn;
        sk::Fdn8 reverb;
        sk::Limiter limiter;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Rng rng;
    };
}
