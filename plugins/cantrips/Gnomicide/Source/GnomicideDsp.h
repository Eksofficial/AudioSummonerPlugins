#pragma once

// Gnomicide DSP: a horde of tiny gnomes made of your sound.
//
//   The horde - every gnome syllable is a grain of your track played back
//               fast (higher, with a tiny throat) through a random vowel, or
//               gnome babble (a buzzing little voice through the same vowels)
//               that follows your track's rhythm. Babble crossfades between
//               them: your sound for voices, babble for drums and music.
//               Each gnome has its own voice and place; small hordes talk in
//               phrases, big ones become a crowd. Mood sets how they talk:
//               Curious (slow, questions), Mischief (giggles), Panic (fast,
//               squeaky), Fury (lower, shouting) or Joy (giggles and cheers).
//   Mimic     - the gnomes say what your track says: each one takes your
//               last phrase and plays it back in pieces, tiny and very high.
//   Moods     - with Moods Change on, the mood follows what happens: peaks
//               make them panic, a smash makes a big mob furious (a small one
//               panics), clicking a gnome makes them happy, a long silence
//               makes them curious; then they settle back to their temper.
//   React     - only a peak of your track scares them: a beat late they all
//               shriek, run outward, go silent... and someone says "ow".
//   SMASH     - a squeak, the hit (hammer, boot, cart, anvil or catapult), the
//               shards, the gasps, and last of all the hat lands with its
//               little bell. Sometimes the gnome survives and complains.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "GnomicideParams.h"
#include <array>

namespace gnm
{
    class Dsp
    {
    public:
        static constexpr int NV = 24, NR = 20, NN = 6, NSPK = 8;

        struct View
        {
            float level = 0, chatter = 0, inLevel = 0;
            int scatters = 0, smashes = 0, hit = 0, mood = 1, horde = 40, survivors = 0, happies = 0, happyGnome = -1;
            float sinceScatter = 99, sinceSmash = 99, quiet = 0;
            std::array<float, NSPK> speaking {};
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            inRing.init ((int) (2.6 * sr));
            reverb.prepare (sr, 1.4, 777u);
            reverb.setDiffusion (0.55);
            limiter.prepare (sr);
            spatial.prepare (sr);
            fastEnv.set (sr, 0.0008, 0.03);
            slowEnv.set (sr, 0.03, 0.35);
            lvlEnv.set (sr, 0.01, 0.25);
            reset();
        }

        void reset()
        {
            inRing.clear(); reverb.reset(); limiter.reset();
            for (auto& v : syl) v.on = false;
            for (auto& r : res) { r.r.reset(); r.live = 0; }
            for (auto& n : noise) n.on = false;
            for (auto& s : spk) { s.wait = 0; s.left = 0; s.cursor = -1.0; }
            smashT = -1; holdoff = 0; ctl = 0; quietT = 0; duck = 1.0; owT = -1; lastSmashParam = false;
            moodNow = 1; moodHold = 0.0; afterMood = -1; silentFor = 0.0; inCount = 0; anger = 0.0;
            for (auto& l : lp) l.s = 0.0;
            dirty = true;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode()) { spatial.setMode (m); dirty = true; }
        }

        void regenerate (unsigned int newSeed) { rng.seed (newSeed); seed = newSeed; }

        void command (int c)
        {
            if (c == cmdSmash) startSmash();
            else if (c == cmdScatter) scatter (1.0, 0.03);
        }

        // From the garden: a click on a gnome makes it (and them) happy.
        void event (int type, float a, float, float)
        {
            if (type != evHappy) return;
            const int g = std::max (0, std::min (horde - 1, (int) a));
            const int spkI = g < NSPK ? g : -1;
            say (g, kGiggle, rng.range (0.3, 0.5), 1.2, 1.15, spkI, 0.6);
            const int n = std::min (4, 1 + horde / 10);
            for (int k = 0; k < n; ++k)
            {
                const int o = rng.below (horde);
                say (o, rng.chance (0.5) ? kGiggle : kCheer, rng.range (0.15, 0.3), 0.6, 1.2, -1, 1.0);
            }
            anger = std::max (0.0, anger - 3.0);
            setMood (4, 4.0 + 2.0 * rng.uni(), -1);
            ++happies; happyGnome = g;
        }

        //======================================================================
        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            // an automated SMASH: it smashes when the switch turns on
            const bool sm = v[pSmash] > 0.5f;
            if (sm && ! lastSmashParam) startSmash();
            lastSmashParam = sm;
            if (! changed && ! dirty) return;

            horde    = std::max (1, (int) std::lround (v[pHorde]));
            const int newMood = std::max (0, std::min (4, (int) std::lround (v[pMood])));
            if (newMood != mood || moodHold <= 0.0) moodNow = newMood;
            mood     = newMood;
            mimic    = v[pMimic] / 100.0;
            swing    = v[pMoodSwing] > 0.5f;
            if (! swing) { moodNow = mood; moodHold = 0.0; afterMood = -1; }
            squeak   = v[pSqueak] / 100.0;
            chatter  = v[pChatter] / 100.0;
            babble   = v[pBabble] / 100.0;
            react    = v[pReact] / 100.0;
            peakThr  = sk::dbToLin (-1.0 - 8.0 * react);
            dist     = v[pDistance] / 100.0;
            hit      = 0;
            smashLv  = v[pSmashLevel] / 100.0;
            { const double m = v[pMix] / 100.0; dryAmt = std::min (1.0, 2.0 * (1.0 - m)); wetAmt = std::min (1.0, 2.0 * m); }
            outGain  = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));

            baseSt = 5.0 + 12.0 * squeak;
            distGain = 1.0 / (1.0 + 2.5 * dist);
            for (auto& l : lp) l.c = sk::lpCoef (13000.0 * std::pow (0.2, dist), sr);
            reverb.set (0.9 + 0.8 * dist, 0.8 + 0.8 * dist, 6500.0, 0.5);
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            const double x = 0.5 * (inL + inR);
            inRing.push (x);
            ++inCount;
            const double f = fastEnv.process (x), s = slowEnv.process (x);
            inLvl = lvlEnv.process (x);
            if (holdoff > 0) --holdoff;
            // only a sharp sudden peak scares them (React sets threshold)
            if (react > 0.01 && holdoff == 0 && f > peakThr * 1.15 && f > s * 2.2)
            {
                scatter (react, std::min (1.0, f));
                holdoff = (int) (1.2 * sr);
            }

            if (--ctl <= 0) { ctl = kCtl; control(); }
            if (smashT >= 0) smashStep();

            spatial.begin (bus);
            double send = 0.0;
            // ---- the gnome voices ----
            double talk = 0.0;
            for (auto& v : syl)
            {
                if (! v.on) continue;
                const double u = (double) v.n / v.len;
                double e;
                if (v.kind == kGiggle)
                {
                    const double k = std::fmod (u * v.pulses, 1.0);
                    e = std::sin (sk::pi * std::min (1.0, k * 1.6)) * (1.0 - 0.5 * u);
                }
                else e = std::min (1.0, v.n / (0.008 * sr)) * std::pow (std::sin (sk::pi * std::min (u, 0.999)), 0.6);

                const double rate = v.rate + (v.rateEnd - v.rate) * u;
                // your sound, played fast from where it was
                double a = 0.0;
                if (v.mixB < 0.999)
                {
                    v.delay -= rate - 1.0;
                    a = inRing.read (std::max (1.0, v.delay)) * v.norm;
                }
                // babble: a buzzing little voice
                double b = 0.0;
                if (v.mixB > 0.001)
                {
                    v.ph += v.f0 * rate / v.rate / sr;
                    if (v.ph >= 1.0) v.ph -= 1.0;
                    b = (v.ph < 0.35 ? 1.0 : -0.54) * (0.4 + 0.6 * std::min (1.0, inLvl * 30.0 + v.selfDrive));
                    if (v.kind == kGasp) b = rng.bip() * 0.8;   // breathy
                }
                double y = a * (1.0 - v.mixB) + b * v.mixB * 0.35;
                // through a tiny vowel, or (Mimic) left as your words, just very high
                const double vowel = v.f1.process (y) * 1.6 + v.f2.process (y) * 1.2 + y * 0.15;
                y = vowel * (1.0 - v.plain) + (a * (1.0 - v.mixB) * 0.9 + vowel * 0.25) * v.plain;
                if (v.drive > 0.0) y = std::tanh (y * (1.0 + v.drive)) / (1.0 + 0.3 * v.drive);
                y *= e * v.gain;
                bus.add (y, v.pan);
                send += y;
                talk += std::abs (y);
                if (v.spk >= 0) spkLevel[(size_t) v.spk] = std::max (spkLevel[(size_t) v.spk] * 0.9995, std::abs (y) * 4.0);
                if (++v.n >= v.len) v.on = false;
            }
            chatNow = std::max (chatNow * 0.9997, talk);

            // ---- smash: resonators and noises ----
            for (auto& r : res)
            {
                if (r.live <= 0) continue;
                const double y = r.r.process (r.kick) * r.amp;
                r.kick = 0.0;
                bus.add (y, r.pan);
                send += y * r.wet;
                if (--r.live <= 0) r.r.reset();
            }
            for (auto& n : noise)
            {
                if (! n.on) continue;
                if (n.wait > 0) { --n.wait; continue; }
                const double t = n.n / sr;
                double e = n.att > 0.0 && t < n.att ? t / n.att : std::exp (-(t - n.att) / n.dec);
                if (n.am > 0.0) e *= 1.0 - n.amDepth * (0.5 + 0.5 * sk::sin01 (t * n.am));
                if (n.sweepT > 0.0)
                {
                    const double k = std::min (1.0, t / n.sweepT);
                    const double hz = k < 0.5 ? n.f0 + (n.f1 - n.f0) * k * 2.0 : n.f1 + (n.f2 - n.f1) * (k - 0.5) * 2.0;
                    if ((n.n & 31) == 0) n.bp.bandpass (sr, hz, n.q);
                }
                double y = n.bp.process (rng.bip()) * e * n.amp;
                y = n.lp2.process (y);
                bus.add (y, n.pan);
                send += y * n.wet;
                if (++n.n >= n.len) n.on = false;
            }

            // the garden around them
            double o[8], rl, rr;
            reverb.processMulti (send * (0.12 + 0.6 * dist), o, rl, rr);
            spatial.reverb (bus, o, rl, rr);
            for (int i = 0; i < bus.n; ++i) bus.v[i] = lp[(size_t) i].process (bus.v[i]);

            bus.scaleAll (outGain * wetAmt);
            bus.dryL = inL * dryAmt;
            bus.dryR = inR * dryAmt;
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
            lvl = std::max (lvl * 0.9997, std::abs (out[0]) + std::abs (out[1]));
        }

        void fillView (View& vw) const
        {
            vw.level = (float) std::min (1.0, lvl);
            vw.chatter = (float) std::min (1.0, chatNow * 3.0);
            vw.inLevel = (float) std::min (1.0, inLvl * 10.0);
            vw.scatters = scatters; vw.smashes = smashes; vw.hit = smashHit; vw.mood = moodNow; vw.horde = horde;
            vw.happies = happies; vw.happyGnome = happyGnome;
            vw.survivors = survivors;
            vw.sinceScatter = (float) (sinceScatter / sr);
            vw.sinceSmash = (float) (sinceSmash / sr);
            vw.quiet = (float) (1.0 - duck);
            for (int i = 0; i < NSPK; ++i) vw.speaking[(size_t) i] = (float) std::min (1.0, spkLevel[(size_t) i]);
        }

    private:
        static constexpr int kCtl = 64;
        enum Kind { kTalk = 0, kGiggle, kShriek, kGasp, kOw, kCheer };

        struct Mood
        {
            double sylLo, sylHi, gapLo, gapHi, pauseLo, pauseHi, jitter, giggle, shriek, drive, pitch, loud, question, density, cheer;
        };
        const Mood& md() const
        {
            static const Mood m[5] =
            {
                //  syllable s      gap s         pause s       jitter ct giggle shriek drive pitch loud question density cheer
                { 0.11, 0.18,   0.03, 0.08,   0.6, 1.6,   90.0,  0.02, 0.00, 0.0,  0.0, 0.9, 0.7, 0.8, 0.00 },   // Curious
                { 0.07, 0.13,   0.02, 0.06,   0.3, 0.9,  140.0,  0.35, 0.02, 0.0,  1.0, 1.0, 0.2, 1.0, 0.00 },   // Mischief
                { 0.05, 0.09,   0.01, 0.03,  0.05, 0.25, 320.0,  0.02, 0.22, 0.0,  3.0, 1.1, 0.0, 1.8, 0.00 },   // Panic
                { 0.09, 0.16,   0.02, 0.05,  0.15, 0.5,  110.0,  0.04, 0.05, 2.5, -3.0, 1.3, 0.0, 1.3, 0.00 },   // Fury
                { 0.07, 0.12,   0.02, 0.05,  0.25, 0.7,  160.0,  0.45, 0.00, 0.0,  2.0, 1.05, 0.35, 1.1, 0.15 },  // Joy
            };
            return m[moodNow];
        }

        // A mood for a while (seconds), then 'after' (or their temper).
        void setMood (int m, double holdS, int after)
        {
            if (! swing) return;
            moodNow = m; moodHold = holdS; afterMood = after;
        }

        void updateMood (double dt)
        {
            // Autonomous mood simulation
            silentFor = inLvl < 0.002 ? silentFor + dt : 0.0;

            // Agitation / anger builds up from sustained loud music or repeated attacks
            if (inLvl > 0.035) anger = std::min (10.0, anger + dt * 2.2);
            else anger = std::max (0.0, anger - dt * 0.8);

            if (moodHold > 0.0)
            {
                moodHold -= dt;
                if (moodHold <= 0.0)
                {
                    if (afterMood >= 0) { moodNow = afterMood; moodHold = 4.0; afterMood = -1; }
                    else if (anger > 2.5) { moodNow = 3; moodHold = 5.0; } // stay furious while agitated
                    else if (silentFor > 5.0) moodNow = 0;
                    else moodNow = 1;
                }
            }
            else
            {
                if (anger > 2.6)
                {
                    // Aggressive audio makes them furious
                    moodNow = 3;
                    moodHold = 4.0 + 2.0 * rng.uni();
                }
                else if (silentFor > 5.0)
                {
                    moodNow = 0; // Curious in silence
                }
                else
                {
                    moodNow = 1; // Mischief by default
                }
            }
        }

        struct Syl
        {
            bool on = false;
            int n = 0, len = 1, kind = 0, spk = -1, pulses = 4;
            double delay = 0, rate = 1, rateEnd = 1, norm = 1, gain = 1, mixB = 0, ph = 0, f0 = 400, drive = 0, selfDrive = 0, plain = 0;
            sk::Biquad f1, f2;
            sk::Pan pan;
        };
        struct Res { sk::Resonator r; double kick = 0, amp = 1, wet = 0.3; int live = 0; sk::Pan pan; };
        struct Noise
        {
            bool on = false;
            int n = 0, len = 1, wait = 0;
            double att = 0, dec = 0.05, amp = 1, am = 0, amDepth = 0, sweepT = 0, f0 = 1000, f1 = 1000, f2 = 1000, q = 1, wet = 0.3;
            sk::Biquad bp; sk::Lp1 lp2; sk::Pan pan;
        };
        struct Speaker { double wait = 0, cursor = -1.0; int left = 0; };   // cursor: where in your track its phrase is (Mimic)

        // a stable voice and place for each gnome
        double gnomeAz (int g) const { sk::Rng r; r.seed ((unsigned) g * 2654435761u + seed); return r.range (-1.0, 1.0); }
        double gnomeSt (int g) const { sk::Rng r; r.seed ((unsigned) g * 40503u + seed * 7u + 1u); return r.range (-2.5, 2.5); }

        void placeAt (sk::Pan& p, double pan01, double spread = 1.0)
        {
            const double pan = sk::clampd (pan01 * spread, -1.0, 1.0);
            spatial.placePan (p, pan * (0.6 + 1.6 * spread) * (spatial.stereo() ? 1.0 : 1.4), 0.0, pan * 0.9);
        }

        Syl* freeVoice()
        {
            for (auto& v : syl) if (! v.on) return &v;
            Syl* q = &syl[0];   // steal the oldest
            for (auto& v : syl) if ((double) v.n / v.len > (double) q->n / q->len) q = &v;
            return q;
        }

        // one syllable from gnome g
        void say (int g, int kind, double lenS, double gainK, double glide = 1.0, int speaker = -1, double spread = 1.0)
        {
            auto* v = freeVoice();
            const auto& M = md();
            // Mimic: talking gnomes say your words, much higher
            const bool words = mimic > 0.001 && (kind == kTalk || kind == kGiggle) && slowPeak > 0.004;
            double st = baseSt + M.pitch + gnomeSt (g) + rng.bip() * M.jitter / 100.0 + (words ? 6.0 * mimic : 0.0);
            if (kind == kShriek) st += 5.0;
            if (kind == kOw) st -= 1.5;
            if (kind == kGasp) st += 1.0;
            v->rate = std::pow (2.0, st / 12.0);
            v->rateEnd = v->rate * glide;
            v->len = std::max (64, (int) (lenS * sr));
            v->n = 0;
            v->kind = kind;
            v->spk = speaker;
            v->pulses = 3 + rng.below (4);
            const double need = v->len * (std::max (v->rate, v->rateEnd) - 1.0) + 4.0;
            v->delay = std::min ((double) inRing.size - 8.0, need + rng.uni() * std::max (0.0, std::min (1.2 * sr, inRing.size - need - 8.0)));
            v->plain = 0.0;
            if (words)
            {
                // a speaker carries on through your phrase; others take a recent piece of it
                double pos = (double) inCount - rng.range (0.05, 0.6) * sr;
                if (speaker >= 0)
                {
                    auto& s = spk[(size_t) speaker];
                    if (s.cursor < 0.0 || (double) inCount - s.cursor > 2.0 * sr) s.cursor = (double) inCount - rng.range (0.4, 1.0) * sr;
                    pos = s.cursor;
                    s.cursor += v->len * 0.5 * (v->rate + v->rateEnd);
                }
                const double d = (double) inCount - pos;
                v->delay = sk::clampd (std::max (d, need), need, (double) inRing.size - 8.0);
                v->plain = mimic;
            }
            v->norm = 1.0 / std::max (0.02, slowPeak * 3.0);
            v->mixB = kind == kGasp ? 1.0 : babble;
            v->f0 = 210.0 * std::pow (2.0, (st - 3.0) / 12.0);
            v->ph = 0.0;
            v->selfDrive = inLvl < 0.003 ? 0.6 : 0.0;   // babble still talks when the track is quiet
            v->drive = M.drive + (kind == kShriek ? 1.0 : 0.0);
            // a random little vowel, in a small throat
            static const double vow[6][2] = { { 800, 1200 }, { 400, 2000 }, { 300, 2400 }, { 500, 900 }, { 350, 800 }, { 600, 1700 } };
            const int vi = kind == kGasp ? 4 : (kind == kOw ? 3 : rng.below (6));
            const double th = 1.2 + 0.5 * squeak;
            v->f1.bandpass (sr, vow[vi][0] * th, 4.0);
            v->f2.bandpass (sr, vow[vi][1] * th, 5.0);
            v->gain = gainK * chatter * distGain * 2.5 * M.loud;
            placeAt (v->pan, gnomeAz (g), spread);
            v->on = true;
        }

        void control()
        {
            const double dt = kCtl / sr;
            const auto& M = md();
            sinceScatter += kCtl; sinceSmash += kCtl;
            for (auto& l : spkLevel) l *= 0.97;   // (a gnome that has stopped talking closes its mouth)
            if (pendingScream > 0) { pendingScream -= kCtl; if (pendingScream <= 0) scream(); }
            slowPeak = std::max (slowPeak * std::pow (0.5, dt / 2.0), std::abs (inRing.readInt (0)));
            slowPeak = std::max (slowPeak, inLvl * 1.4);

            // silence after a fright, then it comes back
            if (quietT > 0.0) { quietT -= dt; duck += (0.05 - duck) * 0.2; }
            else duck += (1.0 - duck) * dt / 1.5;
            if (owT > 0.0) { owT -= dt; if (owT <= 0.0) say (rng.below (horde), kOw, 0.35, 1.3, 0.75, -1, 0.4); }
            updateMood (dt);

            if (chatter < 0.001) return;
            const double drive = (0.35 + 1.6 * std::min (1.0, inLvl * 25.0)) * duck;

            // the speakers we can see: each talks in phrases
            const int nspk = std::min (horde, NSPK);
            for (int i = 0; i < nspk; ++i)
            {
                auto& s = spk[(size_t) i];
                s.wait -= dt * drive;
                if (s.wait > 0.0) continue;
                if (s.left <= 0)
                {
                    s.left = 2 + rng.below (5);
                    s.cursor = -1.0;   // a new phrase picks up your latest words
                    s.wait = rng.range (M.pauseLo, M.pauseHi) * (horde <= 2 ? 1.0 : 1.0 + 0.15 * nspk);
                    continue;
                }
                const double len = rng.range (M.sylLo, M.sylHi);
                --s.left;
                if (s.left == 0 && rng.chance (M.cheer)) say (i, kCheer, len * 2.0, 0.9, 1.25, i);
                else if (rng.chance (M.giggle)) say (i, kGiggle, len * 3.0, 0.9, 0.8, i);
                else if (rng.chance (M.shriek)) say (i, kShriek, len * 1.2, 1.0, 1.25, i);
                else
                {
                    const double gl = s.left == 0 && rng.chance (M.question) ? 1.18 : rng.range (0.94, 1.06);
                    say (i, kTalk, len, 1.0, gl, i);
                }
                s.wait = len + rng.range (M.gapLo, M.gapHi);
            }
            // the rest of the horde: a crowd
            if (horde > NSPK)
            {
                const double rate = (horde - NSPK) * 0.25 * M.density * drive;
                if (rng.chance (rate * dt))
                    say (NSPK + rng.below (horde - NSPK), rng.chance (M.giggle * 0.5) ? kGiggle : kTalk, rng.range (M.sylLo, M.sylHi),
                         (0.55 + 0.25 * rng.uni()) * std::min (1.0, std::sqrt (24.0 / horde)), rng.range (0.92, 1.08));
            }
        }

        // a fright: a beat late they all shriek, then hush
        void scatter (double amount, double strength)
        {
            if (smashT >= 0 && smashT < (int) (2.0 * sr)) return;
            pendingScream = (int) (rng.range (0.08, 0.22) * sr);
            screamAmt = amount * (0.5 + 0.5 * strength);
            anger += 1.2; // agitation builds
            setMood (2, 2.0 + 1.2 * rng.uni(), anger > 2.5 ? 3 : 0);   // short panic, then fury if agitated
            ++scatters;
            sinceScatter = 0;
        }

        void scream()
        {
            const int n = std::min (NV - 4, 3 + (int) (horde * 0.12 * screamAmt));
            for (int k = 0; k < n; ++k) say (rng.below (horde), kShriek, rng.range (0.1, 0.22), 1.1 * screamAmt, rng.range (1.05, 1.3), -1, 1.4);
            quietT = rng.range (0.7, 1.4);
            if (rng.chance (0.5)) owT = quietT + rng.range (0.1, 0.4);
        }

        //======================================================================
        // SMASH
        void startSmash()
        {
            smashT = 0;
            smashHit = hit;
            anger += 3.5;
            // a mob gets furious quickly now (even 8 gnomes, or if already agitated)
            setMood (horde >= 8 || anger > 2.0 ? 3 : 2, 7.5, anger > 2.0 ? 3 : 0);
            ++smashes;
            sinceSmash = 0;
            victim = rng.below (std::max (1, std::min (horde, NSPK)));
            victimPan = gnomeAz (victim) * 0.5;
            impactAt = (int) ((smashHit == 4 ? 0.6 : (smashHit == 2 ? 0.25 : 0.07)) * sr);   // (the cart rolls in first)
            say (victim, kShriek, smashHit == 4 ? 0.5 : 0.09, 1.3, smashHit == 4 ? 0.7 : 1.2, -1, 0.5);   // (a catapulted gnome screams all the way)
            if (smashHit == 4) noiseAt (0.0, 0.15, 0.35, 0.6, 400.0, 2200.0, 500.0, 2.0, 0.55, victimPan, 0.3, 0.0, 0.0);   // the whoosh
            if (smashHit == 2) noiseAt (0.0, 0.12, 0.2, 0.3, 240.0, 260.0, 260.0, 0.8, smashLv * distGain * 0.55, victimPan - 0.5, 0.3, 9.0, 0.6);   // the cart rolling in
            nextTink = 0.0;
        }

        void smashStep()
        {
            const int t = smashT++;
            const double ts = t / sr, ti = (t - impactAt) / sr;
            const double L = smashLv * distGain * 1.0;
            if (t == impactAt) impact (L);
            // shards
            if (ti > 0.02 && ti < 1.1)
            {
                nextTink -= 1.0 / sr;
                if (nextTink <= 0.0)
                {
                    const double rate = 45.0 * std::exp (-ti * 3.5);
                    nextTink = rng.range (0.3, 1.7) / std::max (1.0, rate);
                    const double hz = smashHit == 3 ? rng.range (1800.0, 4200.0) : rng.range (2400.0, 7800.0);
                    ping (hz, rng.range (0.05, 0.18), L * rng.range (0.08, 0.25), victimPan + rng.bip() * 0.6, 0.4);
                }
            }
            // the gasp (or a cheer from a furious mob)
            if (t == impactAt + (int) (0.28 * sr))
            {
                const int n = std::min (8, 2 + horde / 12);
                for (int k = 0; k < n; ++k)
                {
                    const int g = rng.below (horde);
                    if (moodNow == 3) say (g, kCheer, rng.range (0.18, 0.3), 0.9, 1.25, -1, 1.2);
                    else say (g, kGasp, rng.range (0.25, 0.4), 0.8, 0.85, -1, 1.2);
                }
                quietT = 1.6;
            }
            // the hat lands last, with its little bell
            for (int k = 0; k < 3; ++k)
            {
                static const double when[3] = { 0.8, 1.0, 1.12 }, amt[3] = { 0.35, 0.14, 0.05 };
                if (t == impactAt + (int) (when[k] * sr))
                {
                    const double p = victimPan + 0.35;
                    ping (2620.0, 0.5, L * amt[k], p, 0.25);
                    ping (6930.0, 0.22, L * amt[k] * 0.6, p, 0.25);
                    ping (420.0, 0.04, L * amt[k] * 0.5, p, 0.2);   // the hat's soft bump
                }
            }
            // sometimes the gnome survives, and complains
            if (t == impactAt + (int) (2.6 * sr))
            {
                if (rng.chance (0.3)) { say (victim, kOw, 0.45, 1.2, 0.7, -1, 0.4); ++survivors; }
                smashT = -1;
            }
            (void) ts;
        }

        void impact (double L)
        {
            const double p = victimPan;
            switch (smashHit)
            {
                case 0:   // hammer: a knock and a clay crack
                    ping (180.0, 0.12, L * 0.9, p, 0.3); ping (1900.0, 0.05, L * 0.5, p, 0.3); ping (3100.0, 0.03, L * 0.3, p, 0.3);
                    noiseAt (0.0, 0.0, 0.025, 0.06, 2600.0, 2600.0, 2600.0, 1.2, L * 1.2, p, 0.3, 0.0, 0.0);
                    break;
                case 1:   // boot: a thud and a squish
                    ping (85.0, 0.18, L * 1.2, p, 0.2); ping (160.0, 0.1, L * 0.6, p, 0.2);
                    noiseAt (0.0, 0.01, 0.12, 0.3, 700.0, 500.0, 350.0, 0.9, L * 0.9, p, 0.2, 13.0, 0.7);
                    break;
                case 2:   // cart: rolling wood, then a crunch
                    noiseAt (0.0, 0.05, 0.25, 0.7, 260.0, 260.0, 220.0, 0.8, L * 0.8, p - 0.4, 0.3, 9.0, 0.6);
                    ping (420.0, 0.1, L * 0.5, p, 0.3); ping (880.0, 0.07, L * 0.35, p, 0.3);
                    for (int k = 0; k < 3; ++k) noiseAt (0.04 * k, 0.0, 0.02, 0.05, 3000.0, 3000.0, 3000.0, 1.5, L * 0.8, p, 0.3, 0.0, 0.0);
                    break;
                case 3:   // anvil: a clang that rings
                {
                    const double hz[5] = { 520.0, 1340.0, 2210.0, 3480.0, 4630.0 }, dc[5] = { 1.6, 1.1, 0.8, 0.6, 0.4 };
                    for (int k = 0; k < 5; ++k) ping (hz[k], dc[k], L * (0.5 - 0.07 * k), p, 0.35);
                    ping (70.0, 0.25, L * 1.1, p, 0.2);
                    break;
                }
                default:  // catapult: far away, then the landing
                    ping (60.0, 0.3, L * 0.9, p + 0.3, 0.6); ping (240.0, 0.08, L * 0.4, p + 0.3, 0.6);
                    noiseAt (0.0, 0.0, 0.04, 0.1, 1800.0, 1800.0, 1800.0, 1.0, L * 0.7, p + 0.3, 0.6, 0.0, 0.0);
                    break;
            }
        }

        void ping (double hz, double decay, double amp, double pan, double wet)
        {
            Res* r = &res[0];
            for (auto& q : res) if (q.live <= 0) { r = &q; break; }
            r->r.reset();
            r->r.set (sr, hz, decay, 1.0);
            r->kick = std::sin (sk::twoPi * std::min (hz, sr * 0.45) / sr) / std::max (1.0e-9, r->r.g);
            r->amp = amp;
            r->wet = wet;
            r->live = (int) (decay * 1.5 * sr) + 64;
            placeAt (r->pan, sk::clampd (pan, -1.0, 1.0), 0.8);
        }

        // a filtered noise burst (delay s, attack s, decay s, length s, sweep from/mid/to Hz, Q, amp, pan, wet, AM Hz, AM depth)
        void noiseAt (double delay, double att, double dec, double lenS, double f0, double f1, double f2, double q, double amp, double pan,
                      double wet, double am, double amDepth)
        {
            Noise* n = &noise[0];
            for (auto& z : noise) if (! z.on) { n = &z; break; }
            n->n = 0;
            n->wait = (int) (delay * sr);
            n->len = (int) (lenS * sr);
            n->att = att; n->dec = std::max (0.002, dec); n->amp = amp; n->am = am; n->amDepth = amDepth;
            n->f0 = f0; n->f1 = f1; n->f2 = f2; n->q = q; n->wet = wet;
            n->sweepT = (f0 != f1 || f1 != f2) ? lenS : 0.0;
            n->bp.reset(); n->bp.bandpass (sr, f0, q);
            n->lp2.c = sk::lpCoef (9000.0, sr);
            placeAt (n->pan, sk::clampd (pan, -1.0, 1.0), 0.8);
            n->on = true;
        }

        //======================================================================
        double sr = 48000.0;
        sk::Rng rng;
        unsigned int seed = 1;
        std::array<float, kNumParams> last {};
        bool dirty = true, lastSmashParam = false;
        int ctl = 0, holdoff = 0, horde = 40, mood = 1, hit = 0;
        double squeak = 0.6, chatter = 0.7, babble = 0.35, react = 0.6, dist = 0.3, smashLv = 0.8, dryAmt = 1, wetAmt = 1, outGain = 1;
        double mimic = 0.6, moodHold = 0, silentFor = 0, peakThr = 0.5, anger = 0.0;
        int moodNow = 1, afterMood = -1, happies = 0, happyGnome = -1;
        bool swing = true;
        long long inCount = 0;
        double baseSt = 12, distGain = 1;

        sk::Ring inRing;
        sk::Env fastEnv, slowEnv, lvlEnv;
        double inLvl = 0, slowPeak = 0.1, lvl = 0, chatNow = 0;
        std::array<Syl, NV> syl;
        std::array<Speaker, NSPK> spk {};
        std::array<double, NSPK> spkLevel {};
        std::array<Res, NR> res;
        std::array<Noise, NN> noise;

        double quietT = 0, duck = 1, owT = -1, screamAmt = 1, nextTink = 0, victimPan = 0;
        int pendingScream = 0, scatters = 0, smashes = 0, survivors = 0, smashT = -1, impactAt = 0, smashHit = 0, victim = 0;
        long long sinceScatter = 1 << 24, sinceSmash = 1 << 24;

        std::array<sk::Lp1, sk::MaxV> lp;
        sk::Fdn8 reverb;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Limiter limiter;
    };
}
