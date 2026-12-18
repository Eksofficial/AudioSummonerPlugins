#pragma once

// Blinkstep, hands off (plain C++, so the tests can run it). A Listener hears the input (live) or a whole sound (for the game
// takes) and writes down what it is like (a Reading: how busy, how bright, how wide, whether it is rising). decide() turns a
// Reading, an Energy dial and a Variety dial into a Choice: the timing, rate, repeats, build and place the stutter or the gate
// should use. apply() writes the Choice into a parameter array. Nothing here is heard until the first build: every threshold
// is a first guess from synthetic sounds.

#include "BlinkstepParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace bks::autop
{
    struct Reading
    {
        double onsetRate = 0.0;     // hits per second
        double ioi = 0.8;           // the usual gap between hits, seconds
        double level = -90.0;       // dB, 300 ms power
        double trend = 0.0;         // dB per second over the last 3 s (live) or the whole sound (offline)
        double bright = 0.3;        // 0 dull .. 1 hissy
        double width = 0.2;         // 0 mono .. 1 wide
        double seconds = 0.0;
        int onsets = 0;
        bool silent = true, rising = false;
        double riseSecs = 0.0;
    };

    struct Choice
    {
        int trigger = tGrid, every = 2, slice = 3, pattern = 0, rateIx = 3, path = 0, colour = 0, tail = 0;
        float everyMs = 1000.0f, repeats = 4.0f, roll = 0.0f, build = 0.0f, buildTime = 4.0f, buildCurve = 0.0f, width = 70.0f, depth = 100.0f;
        float sliceMs = 0.0f;   // > 0: a Free slice of this many ms (the takes)
        bool operator== (const Choice& o) const
        {
            return trigger == o.trigger && every == o.every && slice == o.slice && pattern == o.pattern && rateIx == o.rateIx && path == o.path
                && colour == o.colour && tail == o.tail && std::abs (everyMs - o.everyMs) < 40.0f && std::abs (repeats - o.repeats) < 0.6f
                && std::abs (roll - o.roll) < 6.0f && std::abs (build - o.build) < 1.0f && std::abs (buildTime - o.buildTime) < 0.6f
                && std::abs (width - o.width) < 6.0f && std::abs (depth - o.depth) < 6.0f && std::abs (sliceMs - o.sliceMs) < 2.0f
                && std::abs (buildCurve - o.buildCurve) < 6.0f;
        }
        bool operator!= (const Choice& o) const { return ! (*this == o); }
    };

    //==========================================================================
    class Listener
    {
    public:
        void prepare (double sampleRate) { sr = sampleRate; reset(); }

        void reset()
        {
            ef = es = rm2 = sd2 = hf2 = hpLp = 0.0; t = 0; holdoff = 0; slot = 0;
            cAtk = 1.0 - std::exp (-1.0 / (0.002 * sr)); cRel = 1.0 - std::exp (-1.0 / (0.040 * sr));
            cSlow = 1.0 - std::exp (-1.0 / (0.250 * sr)); cRms = 1.0 - std::exp (-1.0 / (0.300 * sr));
            cHp = 1.0 - std::exp (-6.283185307179586 * 3000.0 / sr);
            slotLen = std::max (1, (int) (0.1 * sr));
            onsets.clear(); hist.clear(); lvlAll.clear(); sumBright = sumWidth = 0.0; nSum = 0;
            risingNow = false; riseStart = false; riseSlots = 0; armed = true; peakHold = -120.0;
        }

        inline void feed (double l, double r)
        {
            const double m = 0.5 * (l + r), s = 0.5 * (l - r), a = std::abs (m);
            ef += (a - ef) * (a > ef ? cAtk : cRel);
            es += (a - es) * cSlow;
            rm2 += (m * m - rm2) * cRms; sd2 += (s * s - sd2) * cRms;
            hpLp += (m - hpLp) * cHp; const double h = m - hpLp; hf2 += (h * h - hf2) * cRms;
            ++t;
            if (! armed && ef < es * 1.15 + 2.0e-4) armed = true;   // it must fall back before the next hit counts
            if (holdoff > 0) --holdoff;
            else if (armed && ef > 2.0e-3 && ef > es * 1.9 + 3.0e-4)
            {
                armed = false;
                holdoff = (int) (0.08 * sr);
                onsets.push_back ((double) t / sr);
                if (onsets.size() > 4096) onsets.erase (onsets.begin(), onsets.begin() + 1024);
            }
            if (++slot >= slotLen) { slot = 0; slotTick(); }
        }

        // true once, when a rise has just begun (the build starts there)
        bool riseStarted() { const bool r = riseStart; riseStart = false; return r; }

        Reading reading() const
        {
            Reading r;
            r.seconds = (double) t / sr;
            r.level = 10.0 * std::log10 (rm2 + 1.0e-12);
            r.silent = r.level < -62.0;
            const double now = r.seconds, win = std::min (4.0, std::max (0.5, now));
            std::vector<double> g; int n = 0; double prev = -1.0;
            for (auto it = onsets.rbegin(); it != onsets.rend(); ++it)
            {
                if (now - *it > win) break;
                ++n; if (prev >= 0.0) g.push_back (prev - *it);
                prev = *it;
            }
            r.onsets = n; r.onsetRate = n / win;
            g.erase (std::remove_if (g.begin(), g.end(), [] (double x) { return x < 0.06 || x > 2.5; }), g.end());
            if (! g.empty()) { std::sort (g.begin(), g.end()); r.ioi = g[g.size() / 2]; }
            r.bright = std::clamp (std::sqrt (hf2 / (rm2 + 1.0e-12)) * 1.6, 0.0, 1.0);
            r.width = std::clamp (2.0 * std::sqrt (sd2) / (std::sqrt (sd2) + std::sqrt (rm2) + 1.0e-9), 0.0, 1.0);
            r.trend = slope (hist, 30);
            r.rising = risingNow; r.riseSecs = riseSlots * 0.1;
            return r;
        }

        // The whole of what was fed (the takes): the same measures over the entire sound.
        Reading whole() const
        {
            Reading r = reading();
            r.seconds = (double) t / sr;
            r.onsets = (int) onsets.size();
            r.onsetRate = r.seconds > 0.0 ? r.onsets / r.seconds : 0.0;
            std::vector<double> g;
            for (size_t i = 1; i < onsets.size(); ++i) g.push_back (onsets[i] - onsets[i - 1]);
            g.erase (std::remove_if (g.begin(), g.end(), [] (double x) { return x < 0.06 || x > 2.5; }), g.end());
            if (! g.empty()) { std::sort (g.begin(), g.end()); r.ioi = g[g.size() / 2]; }
            if (nSum > 0) { r.bright = sumBright / nSum; r.width = sumWidth / nSum; }
            r.trend = slope (lvlAll, (int) lvlAll.size());
            double mx = -120.0; size_t at = 0;
            for (size_t i = 0; i < lvlAll.size(); ++i) if (lvlAll[i] > mx) { mx = lvlAll[i]; at = i; }
            peakAt = lvlAll.empty() ? 0.0 : (double) at / (double) lvlAll.size();
            r.level = mx; r.silent = mx < -62.0;
            r.rising = lvlAll.size() > 8 && r.trend > 0.8 && peakAt > 0.55;
            return r;
        }
        mutable double peakAt = 0.0;   // where in the sound (0..1) the loudest point is, after whole()

    private:
        void slotTick()
        {
            const double lv = 10.0 * std::log10 (rm2 + 1.0e-12);
            hist.push_back (lv); if (hist.size() > 60) hist.erase (hist.begin());
            lvlAll.push_back (lv); if (lvlAll.size() > 4000) lvlAll.erase (lvlAll.begin(), lvlAll.begin() + 1000);
            sumBright += std::clamp (std::sqrt (hf2 / (rm2 + 1.0e-12)) * 1.6, 0.0, 1.0);
            sumWidth += std::clamp (2.0 * std::sqrt (sd2) / (std::sqrt (sd2) + std::sqrt (rm2) + 1.0e-9), 0.0, 1.0);
            ++nSum;
            const double tr = slope (hist, 30);
            peakHold = std::max (peakHold - 0.15, lv);   // a slow-falling peak: a drop of 8 dB under it ends a rise
            const bool want = tr > 1.2 && lv > -52.0;
            const bool dropped = lv < peakHold - 8.0;
            if (! risingNow && want && hist.size() >= 12) { risingNow = true; riseStart = true; riseSlots = 0; }
            else if (risingNow && (dropped || (tr < 0.2 && riseSlots > 10))) { risingNow = false; riseSlots = 0; peakHold = lv; }
            if (risingNow) ++riseSlots;
        }

        static double slope (const std::vector<double>& h, int n)   // dB per second, by regression over the last n slots (0.1 s each)
        {
            const int m = std::min ((int) h.size(), n);
            if (m < 6) return 0.0;
            double sx = 0, sy = 0, sxx = 0, sxy = 0;
            for (int i = 0; i < m; ++i) { const double x = i * 0.1, y = h[h.size() - (size_t) m + (size_t) i]; sx += x; sy += y; sxx += x * x; sxy += x * y; }
            const double d = m * sxx - sx * sx;
            return std::abs (d) < 1.0e-12 ? 0.0 : (m * sxy - sx * sy) / d;
        }

        double sr = 48000.0, ef = 0, es = 0, rm2 = 0, sd2 = 0, hf2 = 0, hpLp = 0;
        double cAtk = 0, cRel = 0, cSlow = 0, cRms = 0, cHp = 0, peakHold = -120.0;
        int64_t t = 0; int holdoff = 0, slot = 0, slotLen = 4800, riseSlots = 0;
        std::vector<double> onsets, hist, lvlAll;
        double sumBright = 0, sumWidth = 0; int nSum = 0;
        bool risingNow = false, riseStart = false, armed = true;
    };

    //==========================================================================
    // A number in 0..1 from a seed and a slot (the same seed gives the same choice, so a take repeats)
    inline double roll (unsigned int seed, int k)
    {
        uint32_t h = seed * 2654435761u + (uint32_t) k * 40503u + 12345u;
        h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16;
        return (double) (h & 0xffffff) / 16777216.0;
    }

    // E: Energy 0..1, V: Variety 0..1. playing: the host transport runs (so the stutter can sit on the song's grid).
    // offline: a take of a kept sound (the whole sound is known; the slice is a time, not a note).
    inline Choice decide (const Reading& r, double E, double V, int mode, bool playing, bool offline, unsigned int vseed)
    {
        Choice c;
        const double busy = r.onsetRate;
        const bool rise = r.rising;
        auto pick = [&] (int k, double p) { return roll (vseed, k) < p; };

        // ---- when
        if (offline) c.trigger = r.onsets >= 1 ? tHits : tHand;
        else if (playing) c.trigger = tGrid;
        else c.trigger = r.onsets >= 2 ? tHits : tFree;
        c.every = busy < 0.7 ? 2 : (busy < 2.0 ? 1 : 0);
        if (E > 0.75 || rise) c.every = std::max (0, c.every - 1);
        c.everyMs = (float) std::clamp (r.ioi * 1000.0 * (E > 0.5 ? 1.0 : 2.0), 250.0, 3000.0);
        c.tail = c.trigger == tHits ? 30 : 0;

        // ---- how fast
        int sl = busy > 5.0 ? 1 : (busy > 3.0 ? 2 : (busy > 1.2 ? 3 : 5));
        if (E > 0.7) --sl; else if (E < 0.3) ++sl;
        if (pick (1, V * 0.6)) sl += roll (vseed, 2) < 0.5 ? -1 : 1;
        c.slice = std::clamp (sl, 0, 6);
        if (offline)
        {
            // the slice is a fraction of the sound: a short sound gets short slices
            const double dur = std::max (0.05, r.seconds);
            double ms = std::clamp (dur * 1000.0 / (10.0 + 14.0 * E), 12.0, 140.0);
            ms *= std::pow (2.0, (roll (vseed, 2) - 0.5) * 1.6 * V);
            c.slice = 8; c.sliceMs = (float) std::clamp (ms, 6.0, 250.0);
        }
        c.repeats = (float) std::clamp (3.0 + 9.0 * E + (rise ? 4.0 : 0.0) + (roll (vseed, 3) - 0.5) * 5.0 * V, 2.0, 32.0);
        c.roll = (float) std::clamp ((E < 0.3 && ! rise ? 0.0 : 15.0 + 60.0 * E) + (rise ? 25.0 : 0.0), 0.0, 100.0);

        // ---- the build: it begins where a rise begins and lasts as long as the rise is likely to
        if (rise)
        {
            c.build = 100.0f;
            c.buildTime = (float) std::clamp (std::round (14.0 / std::max (0.5, r.trend) * 2.0) / 2.0, 1.5, 12.0);
        }
        if (offline && rise)
        {
            c.build = 100.0f; c.buildTime = (float) std::clamp (r.seconds, 0.25, 30.0);
            c.buildCurve = r.trend > 2.5 ? -30.0f : 40.0f;
        }

        // ---- where
        int p;
        if (rise) p = aSpiral;
        else if (r.bright > 0.45 && busy > 2.0) p = aScatter;
        else if (busy > 2.0) p = pick (4, 0.5) ? aJump : aPingPong;
        else if (r.width > 0.3) p = aFlyBy;
        else if (busy < 0.5) p = aCircle;
        else p = aSweep;
        if (pick (5, V * 0.5)) { static const int alt[5] = { aPingPong, aCircle, aSweep, aScatter, aFlyBy }; p = alt[(int) (roll (vseed, 6) * 5.0) % 5]; }
        c.path = p;
        c.width = (float) std::clamp (50.0 + 50.0 * E, 30.0, 100.0);

        // ---- the colour: only when asked to vary
        c.colour = cClean;
        if (V > 0.25 && pick (7, V))
            c.colour = r.bright > 0.5 ? cDigital : (rise ? cFilter : cTape);

        // ---- the gate
        if (mode == mGate)
        {
            int rate = busy > 5.0 ? 5 : (busy > 2.5 ? 3 : (busy > 0.8 ? 1 : 0));
            if (E > 0.7) rate = std::min (6, rate + 2 - (rate >= 5 ? 1 : 0)); else if (E < 0.3) rate = std::max (0, rate - 1);
            if (rate == 2 || rate == 4) rate += 1;
            c.rateIx = std::clamp (rate, 0, 6);
            c.pattern = gStraight;
            if (! rise && pick (8, 0.2 + V * 0.8))
            {
                static const int pat[5] = { gOffbeat, gTriplet, gGallop, gMorse, gBroken };
                c.pattern = pat[(int) (roll (vseed, 9) * 5.0) % 5];
            }
            c.depth = (float) std::clamp (55.0 + 45.0 * E, 40.0, 100.0);
        }
        return c;
    }

    // Writes the choice into a parameter array (what is hands off: the timing, the rate, the build, the place)
    inline void apply (const Choice& c, float* p, int mode)
    {
        p[pTrigger] = (float) c.trigger; p[pEvery] = (float) c.every; p[pEveryMs] = c.everyMs; p[pTail] = (float) c.tail;
        p[pPath] = (float) c.path; p[pWidth] = c.width; p[pColour] = (float) c.colour;
        p[pBuild] = c.build; p[pBuildTime] = c.buildTime; p[pBuildCurve] = c.buildCurve; p[pBuildEnd] = 0.0f;
        if (mode == mGate)
        {
            p[pGateRate] = (float) c.rateIx; p[pPattern] = (float) c.pattern; p[pDepth] = c.depth;
        }
        else
        {
            p[pSlice] = (float) c.slice; if (c.sliceMs > 0.0f) p[pSliceMs] = c.sliceMs;
            p[pRepeats] = c.repeats; p[pRoll] = c.roll;
        }
    }

    // The takes: read the whole kept sound (mono) and choose for take number k.
    inline Choice choiceForTake (const std::vector<float>& src, double rate, const float* params, unsigned int vseed, double* seconds = nullptr)
    {
        Listener ls; ls.prepare (rate);
        for (float x : src) ls.feed (x, x);
        const Reading r = ls.whole();
        if (seconds) *seconds = r.seconds;
        const int mode = (int) std::lround (params[pMode]);
        return decide (r, params[pAutoAmt] * 0.01, params[pAutoVar] * 0.01, mode, true, true, vseed);
    }
}
