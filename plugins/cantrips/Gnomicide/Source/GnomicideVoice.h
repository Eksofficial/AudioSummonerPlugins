#pragma once

// A gnome's voice and way of talking: the syllables, moods, vowels and phrases. Plain C++, no JUCE, no allocation.
// Used by Gnomicide (GnomicideDsp.h) and by the Horde of Cabal's Dust layer (Cabal/Source/SpiritDust.h): a change here
// that alters the sound bumps both VERSION files.

#include "SkDsp.h"

namespace gnm
{
    namespace voice
    {
        enum Kind { kTalk = 0, kGiggle, kShriek, kGasp, kOw, kCheer };

        struct Mood
        {
            double sylLo, sylHi, gapLo, gapHi, pauseLo, pauseHi, jitter, giggle, shriek, drive, pitch, loud, question, density, cheer;
        };
        // Curious, Mischief, Panic, Fury, Joy
        inline const Mood& mood (int i)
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
            return m[i];
        }

        // a stable voice and place for each gnome
        inline double gnomeAz (int g, unsigned int seed) { sk::Rng r; r.seed ((unsigned) g * 2654435761u + seed); return r.range (-1.0, 1.0); }
        inline double gnomeSt (int g, unsigned int seed) { sk::Rng r; r.seed ((unsigned) g * 40503u + seed * 7u + 1u); return r.range (-2.5, 2.5); }

        // how far up a syllable is said, in semitones (jit: -1..1, a new one each syllable)
        inline double pitch (double baseSt, const Mood& M, double own, double jit, bool words, double mimic, int kind)
        {
            double st = baseSt + M.pitch + own + jit * M.jitter / 100.0 + (words ? 6.0 * mimic : 0.0);
            if (kind == kShriek) st += 5.0;
            if (kind == kOw) st -= 1.5;
            if (kind == kGasp) st += 1.0;
            return st;
        }

        inline int vowelFor (int kind, sk::Rng& rng) { return kind == kGasp ? 4 : (kind == kOw ? 3 : rng.below (6)); }

        struct Syllable
        {
            bool on = false;
            int n = 0, len = 1, kind = 0, pulses = 4;
            double delay = 0, rate = 1, rateEnd = 1, norm = 1, gain = 1, mixB = 0, ph = 0, f0 = 400, drive = 0, selfDrive = 0, plain = 0;
            sk::Biquad f1, f2;

            void begin (double sr, int kindNow, double st, double glide, double lenS, int pulsesNow)
            {
                rate = std::pow (2.0, st / 12.0);
                rateEnd = rate * glide;
                len = std::max (64, (int) (lenS * sr));
                n = 0;
                kind = kindNow;
                pulses = pulsesNow;
            }

            // samples of sound it needs behind it
            double need() const { return len * (std::max (rate, rateEnd) - 1.0) + 4.0; }

            // a little vowel in a small throat, and the babble's buzz
            void throat (double sr, const Mood& M, double st, double babble, double squeak, double inLvl, int vowel)
            {
                mixB = kind == kGasp ? 1.0 : babble;
                f0 = 210.0 * std::pow (2.0, (st - 3.0) / 12.0);
                ph = 0.0;
                selfDrive = inLvl < 0.003 ? 0.6 : 0.0;   // babble still talks when the track is quiet
                drive = M.drive + (kind == kShriek ? 1.0 : 0.0);
                static const double vow[6][2] = { { 800, 1200 }, { 400, 2000 }, { 300, 2400 }, { 500, 900 }, { 350, 800 }, { 600, 1700 } };
                const double th = 1.2 + 0.5 * squeak;
                f1.bandpass (sr, vow[vowel][0] * th, 4.0);
                f2.bandpass (sr, vow[vowel][1] * th, 5.0);
            }

            // One sample. read (delay) gives the sound that far back; bend multiplies the speed.
            template <class Read>
            double tick (double sr, double inLvl, sk::Rng& rng, double bend, Read&& read)
            {
                const double u = (double) n / len;
                double e;
                if (kind == kGiggle)
                {
                    const double k = std::fmod (u * pulses, 1.0);
                    e = std::sin (sk::pi * std::min (1.0, k * 1.6)) * (1.0 - 0.5 * u);
                }
                else e = std::min (1.0, n / (0.008 * sr)) * std::pow (std::sin (sk::pi * std::min (u, 0.999)), 0.6);

                const double speed = (rate + (rateEnd - rate) * u) * bend;
                // your sound, played fast from where it was
                double a = 0.0;
                if (mixB < 0.999)
                {
                    delay -= speed - 1.0;
                    a = read (delay) * norm;
                }
                // babble: a buzzing little voice
                double b = 0.0;
                if (mixB > 0.001)
                {
                    ph += f0 * speed / rate / sr;
                    if (ph >= 1.0) ph -= 1.0;
                    b = (ph < 0.35 ? 1.0 : -0.54) * (0.4 + 0.6 * std::min (1.0, inLvl * 30.0 + selfDrive));
                    if (kind == kGasp) b = rng.bip() * 0.8;   // breathy
                }
                double y = a * (1.0 - mixB) + b * mixB * 0.35;
                // through a tiny vowel, or (Mimic) left as your words, just very high
                const double vowel = f1.process (y) * 1.6 + f2.process (y) * 1.2 + y * 0.15;
                y = vowel * (1.0 - plain) + (a * (1.0 - mixB) * 0.9 + vowel * 0.25) * plain;
                if (drive > 0.0) y = std::tanh (y * (1.0 + drive)) / (1.0 + 0.3 * drive);
                y *= e * gain;
                if (++n >= len) on = false;
                return y;
            }
        };

        struct Speaker { double wait = 0, cursor = -1.0; int left = 0; };   // cursor: where in the sound its phrase is (Mimic)

        // A speaker's next move, once its wait is over: the next syllable of its phrase, or a pause and a new phrase.
        // say (kind, seconds, loudness, glide)
        template <class Say>
        void phrase (Speaker& s, const Mood& M, sk::Rng& rng, double pauseK, double sylK, Say&& say)
        {
            if (s.left <= 0)
            {
                s.left = 2 + rng.below (5);
                s.cursor = -1.0;   // a new phrase picks up your latest words
                s.wait = rng.range (M.pauseLo, M.pauseHi) * pauseK;
                return;
            }
            const double len = rng.range (M.sylLo, M.sylHi) * sylK;
            --s.left;
            if (s.left == 0 && rng.chance (M.cheer)) say (kCheer, len * 2.0, 0.9, 1.25);
            else if (rng.chance (M.giggle)) say (kGiggle, len * 3.0, 0.9, 0.8);
            else if (rng.chance (M.shriek)) say (kShriek, len * 1.2, 1.0, 1.25);
            else
            {
                const double gl = s.left == 0 && rng.chance (M.question) ? 1.18 : rng.range (0.94, 1.06);
                say (kTalk, len, 1.0, gl);
            }
            s.wait = len + rng.range (M.gapLo, M.gapHi);
        }
    }
}
