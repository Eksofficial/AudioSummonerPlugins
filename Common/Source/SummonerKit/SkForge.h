#pragma once

// SkForge.h (opt-in): builds an engine's sound banks from the incoming audio, live.
//
// Whatever plays into the plugin's track is kept in an 8 s ring and cut into
// events as they happen: a HIT (short, percussive), a VOICE (long, pitched) or a
// TEXTURE (long, noisy; also any steady sound that never has an onset). Each bank
// has a recipe that bends an event toward what the bank is for: a footstep (cut
// short, lowered, a little grit), a jingle of mail (the hit rings a cluster of
// metal modes, several times), a clash of steel (bright inharmonic modes, a
// clipped hit, a shield's thump), a drum or an impact (pitched down onto a low
// mode), a soldier's voice (pitched apart), a horn (a buzzing brass tone at the
// voice's own pitch), an arrow's flight (a swept band and a whistle), a hoof, a
// siege engine's boom, a crowd (layers at other pitches), camp life (a clank or a
// cloth flap), and endless beds: fire (crackles from your hits on a low roar),
// talk, beasts, air.
//
// The forged take is written into one of the bank's memory slots (meta flag 2)
// at three times real time, a sample at a time: no threads, no allocation in
// process. It never touches a slot you loaded (flag 1) nor one that is playing
// (the engine says which with `busy (slot)`). Empty slots fill first, from the
// newest event the bank wants (or again from an older one, rerolled); when every
// slot is full the oldest forged take is replaced now and then, so the army keeps
// following what you play. Plain C++ (no JUCE). Legion, Siegecraft.

#include "SkDsp.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace sk
{
    class Forge
    {
    public:
        enum Kind { kHit = 1, kVoice = 2, kTexture = 4 };
        enum Recipe { rStep = 0, rJingle, rSteel, rThump, rVoice, rHorn, rFlight, rHoof, rBoom, rCrowd, rClank, rFire, rMurmur, rBeast, rAir };
        // a bank of slots and how to fill them: which events it takes (`accepts`, Kind bits)
        // and which it prefers (`primary`); a bed is refreshed only while it is silent
        struct Bank { int first = 0, count = 0, recipe = 0, accepts = 0, primary = 0; bool bed = false; };
        struct Status { float levelDb = -90.0f; int heard = 0, made = 0, lastKind = 0; };

        static constexpr int MaxBanks = 16, MaxSlots = 64, MaxLib = 16;

        void prepare (double sampleRate, int slotCapacity)
        {
            sr = sampleRate;
            cap = slotCapacity;
            ringLen = (int) (8.0 * sr);
            ring.assign ((size_t) ringLen, 0.0f);
            hpC = lpCoef (100.0, sr);
            zC = lpCoef (900.0, sr);
            aFast = 1.0 - std::exp (-1.0 / (0.0005 * sr)); rFast = 1.0 - std::exp (-1.0 / (0.025 * sr));
            aSlow = 1.0 - std::exp (-1.0 / (0.2 * sr));    rSlow = 1.0 - std::exp (-1.0 / (0.4 * sr));
            lvlK = 1.0 - std::exp (-1.0 / (0.3 * sr));
            reset();
        }

        void setBanks (const Bank* b, int n)
        {
            nBanks = std::min (n, MaxBanks);
            for (int i = 0; i < nBanks; ++i) banks[(size_t) i] = b[i];
        }

        void setOn (bool on) { if (! on) job.on = false; isOn = on; }
        bool on() const { return isOn; }
        void seed (uint32_t s) { rng.seed (s * 2246822519u + 7u); }

        void reset()
        {
            std::fill (ring.begin(), ring.end(), 0.0f);
            w = 0; clock = 0; hpS = zS = fast = slow = lvl = 0.0;
            inSeg = false; since = 0; nLib = 0; libHead = 0; idle = 0; refreshT = 0.0;
            job.on = false;
            stamp.fill (0);
            status = {};
        }

        // the engine's memory was swapped (a sound loaded, a restart): drop the take being forged
        void abort() { job.on = false; }

        const Status& getStatus() const { return status; }

        // One input sample; forges into `audio` / `meta` (the engine's memory). busy (slot) -> bool.
        template <class Busy>
        inline void process (double x, float* audio, float* meta, Busy&& busy)
        {
            if (! isOn) return;
            ring[(size_t) w] = (float) x;
            if (++w >= ringLen) w = 0;
            ++clock;
            detect (x);
            if (job.on)
            {
                for (int k = 0; k < 3 && job.on; ++k) jobStep (audio, meta);
            }
            else if (--idle <= 0)
            {
                idle = (int) (0.05 * sr);
                refreshT += 0.05;
                startNext (meta, busy);
            }
        }

    private:
        struct Ev { long long start = 0; int len = 0, kind = 0, uses = 0; double peak = 0, f0 = 0; };

        struct Job
        {
            bool on = false;
            int recipe = 0, slot = 0, kind = 0, i = 0, outLen = 0, len = 0, nEx = 0, nRes = 0;
            long long start = 0;
            double f0 = 0, peakIn = 0, pos = 0, rate = 1, peak = 0, ph = 0, ph2 = 0, noiseS = 0, env = 0, hz = 0;
            Biquad f[4];
            Resonator res[6];
            std::array<int, 6> exT {};
            std::array<double, 6> exG {}, lr {}, lo {}, lg {}, lph {}, lhz {};
            std::array<long long, 2> gs {};
            int crackLeft = 0; long long crackPos = 0; double crackG = 0;
        };

        // ---- listening ------------------------------------------------------------
        void detect (double x)
        {
            hpS = hpC * hpS + (1.0 - hpC) * x;
            const double h = x - hpS;
            const double a = std::abs (h);
            fast += (a - fast) * (a > fast ? aFast : rFast);
            slow += (a - slow) * (a > slow ? aSlow : rSlow);
            lvl += (a - lvl) * lvlK;
            if ((clock & 1023) == 0) status.levelDb = (float) (20.0 * std::log10 (std::max (lvl * 1.4, 1.0e-5)));
            zS = zC * zS + (1.0 - zC) * x;
            const bool hs = h >= 0.0, ls = zS >= 0.0;
            ++since;
            constexpr double thr = 0.003;   // about -50 dB
            if (! inSeg)
            {
                if (fast > thr && fast > 2.2 * slow && since > (long long) (0.06 * sr)) begin();
                else if (slow > thr && since > (long long) (2.5 * sr))
                {
                    // a steady sound with no onsets: its last two seconds are a texture
                    addLib (clock - (long long) (2.0 * sr), (int) (2.0 * sr), kTexture, slow * 3.0, 0.0);
                    since = 0;
                }
            }
            else
            {
                ++segLen;
                peak = std::max (peak, fast);
                if (fast > 0.3 * peak) ++body;
                if (hs != lastH) ++zc;
                if (ls != lastL) ++zcLow;
                quiet = fast < 0.08 * peak ? quiet + 1 : 0;
                if (quiet > (int) (0.04 * sr) || segLen > (int) (2.9 * sr)) finish();
                else if (segLen > (int) (0.12 * sr) && fast > thr && fast > 2.2 * slow && fast > 0.5 * peak) { finish(); begin(); }
            }
            lastH = hs; lastL = ls;
        }

        void begin()
        {
            inSeg = true;
            segStart = clock - (long long) (0.004 * sr);
            segLen = 0; peak = fast; body = 0; zc = 0; zcLow = 0; quiet = 0; since = 0;
        }

        void finish()
        {
            inSeg = false;
            const int len = std::max (16, segLen - quiet + (int) (0.034 * sr));
            const double secs = std::max (1.0e-3, segLen / sr);
            const double bodyS = body / sr;
            const int kind = bodyS < 0.15 ? kHit : (zc / secs < 3000.0 ? kVoice : kTexture);
            addLib (segStart, len, kind, peak, zcLow / (2.0 * secs));
        }

        void addLib (long long start, int len, int kind, double pk, double f0)
        {
            auto& e = lib[(size_t) libHead];
            e = { start, std::min (len, ringLen / 2), kind, 0, pk, f0 };
            libHead = (libHead + 1) % MaxLib;
            nLib = std::min (nLib + 1, MaxLib);
            ++status.heard;
            status.lastKind = kind;
        }

        bool libValid (const Ev& e) const { return e.len > 0 && e.start >= clock - ringLen + (long long) (3.0 * sr) && e.start + e.len < clock; }

        // ---- choosing what to forge -------------------------------------------------
        template <class Busy>
        void startNext (float* meta, Busy&& busy)
        {
            if (nLib == 0 || nBanks == 0) return;
            auto len = [&] (int s) { return meta[(size_t) (s * 3)]; };
            auto flag = [&] (int s) { return meta[(size_t) (s * 3 + 2)]; };

            // the newest event not used yet, or (to fill an empty slot, or refresh one) any still in the ring
            int fresh = -1;
            for (int k = 0; k < nLib; ++k)
            {
                const int idx = (libHead - 1 - k + MaxLib) % MaxLib;
                if (libValid (lib[(size_t) idx]) && lib[(size_t) idx].uses == 0) { fresh = idx; break; }
            }
            const bool refreshDue = refreshT > 0.8;

            // the bank: one with an empty slot that wants this kind (its favourite kind first), else a refresh
            for (int pass = 0; pass < 2; ++pass)
            {
                int pick = -1;
                if (pass == 0 && fresh < 0)
                {
                    // nothing new: reuse an older event, rerolled, but only to fill an empty slot
                    for (int tries = 0; tries < 6 && pick < 0; ++tries)
                    {
                        const int idx = (libHead - 1 - rng.below (nLib) + MaxLib) % MaxLib;
                        if (libValid (lib[(size_t) idx])) pick = idx;
                    }
                }
                else pick = fresh;
                if (pick < 0) continue;
                const auto& ev = lib[(size_t) pick];

                int bestBank = -1, bestSlot = -1;
                double bestScore = -1.0;
                for (int b = 0; b < nBanks; ++b)
                {
                    const auto& bk = banks[(size_t) b];
                    if ((bk.accepts & ev.kind) == 0) continue;
                    int slot = -1;
                    for (int k = 0; k < bk.count; ++k)
                    {
                        const int s = bk.first + k;
                        if (len (s) <= 64.0f && ! busy (s)) { slot = s; break; }   // empty (a loaded sound is never empty)
                    }
                    double score = 0.0;
                    if (slot >= 0) score = 100.0;
                    else if (pass == 1 && refreshDue && fresh >= 0)
                    {
                        // full: the oldest forged take that isn't playing
                        long long oldest = clock + 1;
                        for (int k = 0; k < bk.count; ++k)
                        {
                            const int s = bk.first + k;
                            if (flag (s) > 1.5f && ! busy (s) && stamp[(size_t) s] < oldest) { oldest = stamp[(size_t) s]; slot = s; }
                        }
                        if (slot < 0) continue;
                        score = 10.0;
                    }
                    else continue;
                    score += (bk.primary & ev.kind) ? 20.0 : 0.0;
                    score += rng.uni() * 5.0;
                    if (score > bestScore) { bestScore = score; bestBank = b; bestSlot = slot; }
                }
                if (bestBank < 0) continue;
                if (pass == 1) refreshT = 0.0;
                lib[(size_t) pick].uses++;
                start (banks[(size_t) bestBank].recipe, bestSlot, lib[(size_t) pick], meta);
                return;
            }
            if (fresh >= 0 && refreshDue) lib[(size_t) fresh].uses++;   // nothing wanted it
        }

        // ---- the recipes ---------------------------------------------------------------
        void start (int recipe, int slot, const Ev& ev, float* meta)
        {
            auto& j = job;
            j = Job {};
            j.on = true; j.recipe = recipe; j.slot = slot; j.kind = ev.kind;
            j.start = ev.start; j.len = ev.len; j.f0 = ev.f0; j.peakIn = std::max (ev.peak, 1.0e-4);
            meta[(size_t) (slot * 3)] = 0.0f; meta[(size_t) (slot * 3 + 1)] = 0.0f; meta[(size_t) (slot * 3 + 2)] = 0.0f;   // not playable while it is forged
            stamp[(size_t) slot] = clock;
            const int maxOut = cap - 4;
            auto secs = [&] (double s) { return std::min (maxOut, (int) (s * sr)); };
            switch (recipe)
            {
                case rStep:
                    j.rate = rng.range (0.72, 0.92); j.outLen = secs (0.2);
                    j.f[0].lowpass (sr, rng.range (1800.0, 3200.0)); j.f[1].lowShelf (sr, 180.0, 5.0); j.f[2].bandpass (sr, rng.range (1200.0, 2600.0), 0.8);
                    break;
                case rJingle:
                    j.outLen = secs (0.7); j.nEx = 3 + rng.below (4);
                    for (int k = 0; k < j.nEx; ++k) { j.exT[(size_t) k] = k == 0 ? 0 : j.exT[(size_t) (k - 1)] + (int) (rng.range (0.012, 0.06) * sr); j.exG[(size_t) k] = rng.range (0.4, 1.0); }
                    j.nRes = 6;
                    for (int k = 0; k < 6; ++k) j.res[k].set (sr, rng.range (2200.0, 7500.0), rng.range (0.06, 0.2));
                    j.f[0].highpass (sr, 2500.0);
                    break;
                case rSteel:
                {
                    j.outLen = secs (1.0); j.nRes = 6;
                    const double base = rng.range (900.0, 1600.0);
                    const double ratio[5] = { 1.0, 2.32, 3.71, 5.12, 6.9 }, dec[5] = { 0.6, 0.45, 0.35, 0.25, 0.18 };
                    for (int k = 0; k < 5; ++k) j.res[k].set (sr, base * ratio[k] * rng.range (0.98, 1.02), dec[k] * rng.range (0.7, 1.3));
                    j.res[5].set (sr, rng.range (150.0, 220.0), 0.12);
                    break;
                }
                case rThump:
                    j.rate = rng.range (0.45, 0.6); j.outLen = secs (0.9); j.nRes = 1;
                    j.res[0].set (sr, rng.range (65.0, 110.0), 0.35); j.f[0].lowpass (sr, 900.0);
                    break;
                case rVoice:
                    j.rate = std::pow (2.0, rng.range (-5.0, 3.0) / 12.0);
                    j.outLen = std::min (secs (2.6), (int) ((j.len - 1) / j.rate));
                    j.f[0].highpass (sr, 110.0);
                    j.f[1].bandpass (sr, rng.range (600.0, 800.0), 3.0); j.f[2].bandpass (sr, rng.range (1050.0, 1300.0), 4.0);
                    break;
                case rHorn:
                {
                    double f = j.f0 > 60.0 && j.f0 < 700.0 ? j.f0 : rng.range (100.0, 150.0);
                    while (f > 190.0) f *= 0.5;
                    while (f < 85.0) f *= 2.0;
                    j.hz = f; j.outLen = secs (rng.range (1.8, 2.6));
                    j.rate = (j.len - 1) / std::max (1.0, (double) j.outLen);   // the voice's own envelope, stretched over the call
                    j.f[0].bandpass (sr, rng.range (480.0, 620.0), 2.5); j.f[1].bandpass (sr, rng.range (1050.0, 1300.0), 3.5); j.f[2].lowpass (sr, 2600.0);
                    break;
                }
                case rFlight:
                    j.rate = rng.range (1.3, 1.8); j.outLen = secs (rng.range (0.7, 1.0)); j.hz = rng.range (1500.0, 2000.0);
                    break;
                case rHoof:
                    j.rate = rng.range (0.8, 1.0); j.outLen = secs (0.14); j.nRes = 1;
                    j.f[0].bandpass (sr, rng.range (350.0, 500.0), 1.2); j.res[0].set (sr, rng.range (220.0, 300.0), 0.05);
                    break;
                case rBoom:
                    j.rate = rng.range (0.28, 0.36); j.outLen = secs (2.8); j.nRes = 1;
                    j.f[0].lowpass (sr, 450.0); j.f[1].lowpass (sr, 250.0); j.res[0].set (sr, rng.range (40.0, 52.0), 0.9);
                    break;
                case rCrowd: case rMurmur:
                    j.outLen = secs (2.8);
                    for (int k = 0; k < 5; ++k)
                    {
                        j.lr[(size_t) k] = std::pow (2.0, (recipe == rMurmur ? rng.range (-3.0, 2.0) : rng.range (-4.0, 4.0)) / 12.0);
                        j.lo[(size_t) k] = rng.uni() * j.len; j.lg[(size_t) k] = rng.range (0.5, 1.0);
                        j.lph[(size_t) k] = rng.uni(); j.lhz[(size_t) k] = rng.range (0.3, 0.8);
                    }
                    j.f[0].lowpass (sr, recipe == rMurmur ? 1500.0 : 2600.0); j.f[1].highpass (sr, 150.0);
                    break;
                case rClank:
                    j.outLen = secs (0.6); j.nRes = rng.uni() < 0.5 ? 2 : 0;   // a clank, or a cloth flap
                    for (int k = 0; k < j.nRes; ++k) j.res[k].set (sr, rng.range (700.0, 2500.0), 0.12);
                    j.f[0].bandpass (sr, rng.range (700.0, 1100.0), 0.7);
                    break;
                case rFire:
                    j.outLen = secs (2.8); j.f[0].highpass (sr, 2000.0); j.f[1].lowpass (sr, 300.0);
                    break;
                case rBeast:
                    j.rate = rng.range (0.45, 0.6); j.outLen = secs (2.8); j.f[0].lowpass (sr, 900.0); j.hz = rng.range (0.25, 0.5);
                    break;
                default:   // rAir
                    j.outLen = secs (2.8); j.f[0].lowpass (sr, 1200.0); j.f[1].highpass (sr, 80.0);
                    j.gs = { j.start + (long long) (rng.uni() * j.len), j.start + (long long) (rng.uni() * j.len) };
                    break;
            }
            if (j.outLen < 64) j.on = false;
        }

        inline double rd (long long abs, double frac) const
        {
            const int i0 = (int) (((abs % ringLen) + ringLen) % ringLen);
            const int i1 = i0 + 1 >= ringLen ? 0 : i0 + 1;
            return ring[(size_t) i0] * (1.0 - frac) + ring[(size_t) i1] * frac;
        }
        // the event's sound at a position (0 outside it)
        inline double src (const Job& j, double pos) const
        {
            if (pos < 0.0 || pos >= j.len - 1) return 0.0;
            const double fl = std::floor (pos);
            return rd (j.start + (long long) fl, pos - fl);
        }
        // looped through the event, softened at the seam
        inline double srcLoop (const Job& j, double pos) const
        {
            const double L = std::max (2.0, (double) j.len - 1.0);
            pos = std::fmod (pos, L); if (pos < 0.0) pos += L;
            const double edge = std::min (1.0, std::min (pos, L - pos) / (0.015 * sr));
            return src (j, pos) * edge;
        }
        inline double hann (double u) const { return u <= 0.0 || u >= 1.0 ? 0.0 : 0.5 - 0.5 * std::cos (twoPi * u); }
        inline double noise() { return rng.bip(); }

        void jobStep (float* audio, float* meta)
        {
            auto& j = job;
            const double t = j.i / sr, T = j.outLen / sr;
            double y = 0.0;
            switch (j.recipe)
            {
                case rStep:
                {
                    const double x = src (j, j.pos) * std::exp (-t / 0.05);
                    j.pos += j.rate;
                    y = j.f[1].process (j.f[0].process (x)) + j.f[2].process (noise()) * std::exp (-t / 0.018) * 0.35 * j.peakIn;
                    break;
                }
                case rJingle:
                {
                    double exc = 0.0;
                    const int win = (int) (0.012 * sr);
                    for (int k = 0; k < j.nEx; ++k)
                    {
                        const int d = j.i - j.exT[(size_t) k];
                        if (d >= 0 && d < win) exc += src (j, d) * j.exG[(size_t) k] * hann ((double) d / win);
                    }
                    double r = 0.0;
                    for (int k = 0; k < j.nRes; ++k) r += j.res[k].process (exc);
                    y = 0.3 * r + 0.2 * j.f[0].process (exc);
                    break;
                }
                case rSteel:
                {
                    const double x = src (j, j.i);
                    const double exc = j.i < (int) (0.04 * sr) ? x * hann (0.5 + 0.5 * j.i / (0.04 * sr)) : 0.0;
                    double r = 0.0;
                    for (int k = 0; k < 5; ++k) r += j.res[k].process (exc);
                    const double hit = std::tanh (2.5 * x * std::exp (-t / 0.07) / j.peakIn) * j.peakIn;
                    y = 0.5 * r + 0.6 * hit + 0.4 * j.res[5].process (exc);
                    break;
                }
                case rThump:
                {
                    const double x = j.f[0].process (src (j, j.pos)) * std::exp (-t / 0.25);
                    j.pos += j.rate;
                    const double exc = j.i < (int) (0.02 * sr) ? src (j, j.i) : 0.0;
                    y = x + 0.8 * j.res[0].process (exc);
                    break;
                }
                case rVoice:
                {
                    double x = j.f[0].process (src (j, j.pos));
                    j.pos += j.rate;
                    if (j.kind != kVoice) x = j.f[1].process (x) + 0.7 * j.f[2].process (x);   // a texture, given vowels
                    y = x * std::min (1.0, t / 0.01);
                    break;
                }
                case rHorn:
                {
                    const double vib = 1.0 + 0.006 * std::sin (twoPi * 5.0 * t);
                    j.ph += j.hz * vib / sr; if (j.ph >= 1.0) j.ph -= 1.0;
                    const double saw = 2.0 * j.ph - 1.0;
                    const double s = std::abs (src (j, j.pos)); j.pos += j.rate;
                    j.env += (s - j.env) * 0.0005;
                    const double am = 0.6 + 0.4 * std::min (1.0, j.env / (0.3 * j.peakIn));
                    const double env = std::min (1.0, t / 0.12) * std::min (1.0, (T - t) / 0.35);
                    y = j.f[2].process (j.f[0].process (saw) + 0.6 * j.f[1].process (saw)) * env * am * j.peakIn;
                    break;
                }
                case rFlight:
                {
                    if ((j.i & 63) == 0) j.f[0].bandpass (sr, 2500.0 + 3000.0 * t / T, 2.5);
                    const double env = std::pow (std::sin (pi * t / T), 1.5);
                    j.ph += (j.hz - 300.0 * t / T) / sr; if (j.ph >= 1.0) j.ph -= 1.0;
                    const double x = srcLoop (j, j.pos); j.pos += j.rate;
                    y = (j.f[0].process (x) + 0.3 * j.peakIn * std::sin (twoPi * j.ph)) * env;
                    break;
                }
                case rHoof:
                {
                    const double x = src (j, j.pos); j.pos += j.rate;
                    const double exc = j.i < (int) (0.01 * sr) ? x : 0.0;
                    y = j.f[0].process (x) * std::exp (-t / 0.025) + 0.6 * j.res[0].process (exc);
                    break;
                }
                case rBoom:
                {
                    const double x = j.f[0].process (src (j, j.pos)) * std::exp (-t / 0.5); j.pos += j.rate;
                    j.noiseS = 0.995 * j.noiseS + 0.005 * noise();
                    const double tail = j.f[1].process (j.noiseS * 20.0) * std::exp (-t / 0.9) * j.peakIn;
                    const double exc = j.i < (int) (0.03 * sr) ? src (j, j.i) : 0.0;
                    y = x + 0.5 * tail + 0.7 * j.res[0].process (exc);
                    break;
                }
                case rCrowd: case rMurmur:
                {
                    double x = 0.0;
                    for (int k = 0; k < 5; ++k)
                    {
                        const double am = 0.6 + 0.4 * std::sin (twoPi * (j.lhz[(size_t) k] * t + j.lph[(size_t) k]));
                        x += srcLoop (j, j.lo[(size_t) k] + j.i * j.lr[(size_t) k]) * j.lg[(size_t) k] * am;
                    }
                    y = j.f[1].process (j.f[0].process (0.5 * x));
                    break;
                }
                case rClank:
                {
                    const double x = src (j, j.i);
                    if (j.nRes > 0)
                    {
                        const double exc = j.i < (int) (0.015 * sr) ? x : 0.0;
                        y = j.res[0].process (exc) + 0.7 * j.res[1].process (exc) + x * std::exp (-t / 0.03);
                    }
                    else y = j.f[0].process (noise()) * std::exp (-t / 0.06) * j.peakIn + 0.3 * x * std::exp (-t / 0.06);
                    break;
                }
                case rFire:
                {
                    // crackles: slivers of your sound, bright and sparse, over a low roar
                    if (j.crackLeft <= 0 && rng.uni() < 25.0 / sr)
                    {
                        j.crackLeft = (int) (rng.range (0.003, 0.008) * sr);
                        j.crackPos = (long long) (rng.uni() * std::max (1, j.len - j.crackLeft - 2));
                        j.crackG = rng.uni() * rng.uni();
                    }
                    double c = 0.0;
                    if (j.crackLeft > 0) { c = src (j, (double) j.crackPos++) * j.crackG / j.peakIn; --j.crackLeft; }
                    j.noiseS = 0.995 * j.noiseS + 0.005 * noise();
                    const double roar = j.f[1].process (j.noiseS * 20.0) * (0.7 + 0.3 * std::sin (twoPi * 0.4 * t));
                    y = (j.f[0].process (c) + 0.25 * roar) * j.peakIn;
                    break;
                }
                case rBeast:
                {
                    const double x = srcLoop (j, j.pos); j.pos += j.rate;
                    const double s = std::sin (twoPi * j.hz * t);
                    y = j.f[0].process (x) * (0.4 + 0.6 * s * s);
                    break;
                }
                default:   // rAir: overlapping grains of your sound from anywhere in it, dulled
                {
                    const int hop = std::max (16, (int) (0.03 * sr));
                    double x = 0.0;
                    for (int g = 0; g < 2; ++g)
                    {
                        const int local = (j.i + g * hop) % (2 * hop);
                        if (local == 0) j.gs[(size_t) g] = j.start + (long long) (rng.uni() * std::max (1, j.len - 2 * hop - 2));
                        x += rd (j.gs[(size_t) g] + local, 0.0) * hann ((double) local / (2 * hop));
                    }
                    y = j.f[1].process (j.f[0].process (x));
                    break;
                }
            }

            // every take fades out at its end (and a bed fades in)
            const double fadeOut = std::min (1.0, (j.outLen - j.i) / (0.005 * sr));
            const bool bed = j.recipe >= rFire || j.recipe == rCrowd;
            y *= fadeOut * (bed ? std::min (1.0, j.i / (0.005 * sr)) : 1.0);
            if (! std::isfinite (y)) y = 0.0;
            audio[(size_t) j.slot * (size_t) cap + (size_t) j.i] = (float) y;
            j.peak = std::max (j.peak, std::abs (y));
            if (++j.i >= j.outLen)
            {
                j.on = false;
                if (j.peak > 1.0e-5)
                {
                    meta[(size_t) (j.slot * 3)] = (float) j.outLen;
                    meta[(size_t) (j.slot * 3 + 1)] = (float) j.peak;
                    meta[(size_t) (j.slot * 3 + 2)] = 2.0f;   // forged from your input
                    ++status.made;
                }
            }
        }

        // ---- state ---------------------------------------------------------------------
        double sr = 48000.0;
        int cap = 0, ringLen = 1, w = 0;
        std::vector<float> ring;
        long long clock = 0, since = 0, segStart = 0;
        double hpC = 0, hpS = 0, zC = 0, zS = 0, fast = 0, slow = 0, lvl = 0, peak = 0;
        double aFast = 0, rFast = 0, aSlow = 0, rSlow = 0, lvlK = 0, refreshT = 0;
        bool inSeg = false, lastH = false, lastL = false, isOn = false;
        int segLen = 0, body = 0, zc = 0, zcLow = 0, quiet = 0, idle = 0;
        std::array<Ev, MaxLib> lib {};
        int nLib = 0, libHead = 0;
        std::array<Bank, MaxBanks> banks {};
        int nBanks = 0;
        std::array<long long, MaxSlots> stamp {};
        Job job;
        Rng rng;
        Status status;
    };
}
