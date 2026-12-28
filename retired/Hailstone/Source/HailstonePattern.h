#pragma once

// From the settings to 16 echoes: when, how loud, at what pitch, through which filter, from where. Plain C++, no allocation; the engine
// asks for it once per hit and when a setting changes, the window draws from the same function (Flight: the stone's way, terrain only).

#include "HailstoneParams.h"

namespace hail
{
    constexpr double kMinDelay = 0.005;   // the earliest echo: the engine needs 5 ms to know a hit has begun

    struct Echo
    {
        bool on = false;
        double t = 0, gain = 0, semis = 0, cut = 18000, res = 0.2, az = 0, el = 0, dist = 1, bright = 20000;   // seconds, linear, semitones, Hz, 0..1, radians, metres, Hz
        int type = 0;
    };

    struct Pattern
    {
        Echo e[kEchoes];
        double period = 1.0;      // the Repeat's: seconds
        double fly[kEchoes] = {};  // terrain: the moment of the flight each echo is (the drawn stone follows the sound through it)
        double fallSkipped = 0.0; // terrain: the time of the landing the sound itself stands for (to draw the stone)
    };

    inline double snapSemis (double s, int set)
    {
        static constexpr int nSet[9] = { 0, 12, 7, 7, 5, 6, 2, 3, 3 };
        static constexpr int steps[9][12] = { {}, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 }, { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 3, 5, 7, 10 }, { 0, 2, 4, 6, 8, 10 }, { 0, 7 }, { 0, 3, 7 }, { 0, 4, 7 } };
        if (set <= 0 || set > 8) return s;
        double best = 0, bd = 1e9;
        for (int o = -3; o <= 2; ++o) for (int k = 0; k < nSet[set]; ++k) { const double v = 12 * o + steps[set][k], d = std::abs (v - s); if (d < bd - 1e-9) { bd = d; best = v; } }
        return best;
    }

    inline double lengthSeconds (const float* p, double bpm)
    {
        const double s = p[pSync] > 0.5f ? kDivBeats[std::max (0, std::min (8, (int) (p[pDiv] + 0.5f)))] * 60.0 / std::max (20.0, bpm) : p[pLength] * 0.001;
        return std::max (0.03, std::min (kMaxSeconds, s));
    }

    inline double levelGain (double l) { return l <= 0.5 ? 0.0 : std::pow (10.0, (l - 100.0) * 0.4 / 20.0); }   // the Level lane: 40 dB from top to bottom, then off
    inline double gainLevel (double g) { return g <= 0.0 ? 0.0 : std::max (1.0, std::min (100.0, 100.0 + 20.0 * std::log10 (g) / 0.4)); }

    inline Throw throwOf (const float* p, Roll& r, double hum)
    {
        Throw th;
        for (int i = 0; i < kGround; ++i) th.ground[i] = p[pGround0 + i] * 0.01;
        th.x = std::max (0.0, std::min (1.0, p[pStartX] * 0.01 + 0.07 * hum * r.bip()));
        th.y = p[pStartY] * 0.01;
        th.speed = p[pLaunch] * (1.0 + 0.3 * hum * r.bip()) + 0.25 * hum * r.uni();
        th.angle = p[pAngle] + 14.0 * hum * r.bip();
        th.gravity = p[pGravity];
        th.bounce = std::max (0.0, std::min (0.96, p[pBounce] * 0.01 + 0.05 * hum * r.bip()));
        th.walls = p[pWalls] > 0.5f;
        return th;
    }

    // variation 0 is the pattern as set when Humanise is 0; with Humanise every variation is its own (the same seed and number: the same one)
    inline void makePattern (const float* p, double bpm, uint32_t seed, uint32_t variation, Pattern& out, Flight& f)
    {
        constexpr double rad = 3.14159265358979323846 / 180.0;
        const double hum = p[pHuman] * 0.01;
        Roll r (seed * 7919u + variation * 104729u + 17u);
        const int count = std::max (1, std::min (kEchoes, (int) (p[pCount] + 0.5f)));
        const double len = lengthSeconds (p, bpm), spread = p[pSpread] * 0.01, rot = p[pRotate] * rad, ds = p[pDistance] * 0.01;
        const double hard = p[pHard] * 0.01, size = p[pSize] * 0.01, base = 700.0 * std::pow (30.0, hard) * std::pow (2.0, -1.6 * (size - 0.35));
        const bool terrain = p[pSource] > 0.5f;
        f.hits = f.legs = 0; out.fallSkipped = 0.0; out.period = len;

        double t[kEchoes] = {}, vel[kEchoes]; bool on[kEchoes] = {};
        for (auto& v : vel) v = 1.0;
        if (terrain)
        {
            const Throw th = throwOf (p, r, hum);
            fly (th, f);
            const int first = p[pSkip] > 0.5f ? 1 : 0;
            if (first && f.hits > 0) out.fallSkipped = f.hit[0].t;
            double vmax = 1.0e-3; for (int i = 0; i < f.hits; ++i) vmax = std::max (vmax, f.hit[i].v);
            const double last = f.hits > first ? f.hit[f.hits - 1].t - out.fallSkipped : 0.0;
            const double k = p[pSync] > 0.5f && last > 0.0 ? len / last : 1.0;      // in sync: the last landing falls on the length
            for (int i = 0; i + first < f.hits && i < count; ++i)
            {
                const auto& h = f.hit[i + first];
                on[i] = true; out.fly[i] = h.t; t[i] = (h.t - out.fallSkipped) * k;
                auto& e = out.e[i];
                vel[i] = h.v / vmax;
                e.gain = std::max (0.012, std::pow (vel[i], 0.85));
                e.az = (h.x / kWorldW - 0.5) * 200.0 * rad;
                e.dist = 1.0 + 3.0 * std::abs (h.x / kWorldW - 0.5);
                e.el = 0.5 * h.y / kSkyH;
                e.bright = base * std::pow (std::max (0.05, h.v / 5.0), 0.45);
            }
            out.period = std::max (0.05, std::min (kMaxSeconds, last * k * 1.06));
        }
        else
            for (int i = 0; i < count; ++i)
            {
                auto& e = out.e[i];
                e.gain = levelGain (p[pLevel0 + i]); on[i] = e.gain > 0.0;
                t[i] = p[pTime0 + i] * 0.01 * len;
                e.az = p[pAz0 + i] * rad; e.dist = p[pDist0 + i]; e.el = 0.0; e.bright = base * 1.0;
            }

        const int grid = kGridSteps[std::max (0, std::min (7, (int) (p[pGrid] + 0.5f)))];
        const double q = grid > 0 ? out.period * (terrain ? 1.0 / 1.06 : 1.0) / grid : 0.0;
        const double tight = p[pTighten] * 0.01, per = 1.0 / std::max (20.0, (double) p[pTone]);
        // the order in time decides which tooth of the comb an echo becomes
        int rank[kEchoes]; for (int i = 0; i < kEchoes; ++i) { rank[i] = 0; for (int j = 0; j < kEchoes; ++j) if (on[j] && (t[j] < t[i] || (t[j] == t[i] && j < i))) ++rank[i]; }
        const int set = (int) (p[pSet] + 0.5f);
        for (int i = 0; i < kEchoes; ++i)
        {
            auto& e = out.e[i];
            e.on = on[i];
            const double r1 = r.bip(), r2 = r.bip(), r3 = r.bip(), r4 = r.bip(), r5 = r.uni();   // always drawn, so a setting does not shift the others' luck
            if (! e.on) { e.gain = 0.0; continue; }
            if (q > 0.0) t[i] = std::max (1.0, std::round (t[i] / q)) * q;
            if (! terrain) t[i] *= 1.0 + 0.14 * hum * r1; else (void) r1;
            t[i] = std::max (kMinDelay, std::min (kMaxSeconds, t[i]));
            if (tight > 0.0) t[i] = std::pow (t[i], 1.0 - tight) * std::pow (std::max (per, kMinDelay) + rank[i] * per, tight);
            e.t = std::max (kMinDelay, t[i]);
            e.gain *= std::pow (10.0, -9.0 * hum * r5 / 20.0) * (1.0 - 0.6 * tight * tight * tight);
            e.semis = std::max (-36.0, std::min (36.0, snapSemis (p[pSemi0 + i] * p[pPitchAmt] * 0.01, set) + p[pPitch] + (set == 0 ? 1.2 : 0.2) * hum * r2));
            e.type = (int) (p[pType0 + i] + 0.5f);
            e.cut = std::max (40.0, std::min (18000.0, p[pCut0 + i] * std::pow (2.0, (double) p[pFilter] + 0.7 * hum * r3 * (p[pCut0 + i] < 17900.0f ? 1.0 : 0.0))));
            if (e.type == 0 && p[pCut0 + i] >= 17900.0f && p[pFilter] >= 0.0f) e.cut = 18000.0;
            e.res = p[pRes0 + i] * 0.01;
            e.az = e.az * spread + rot + 0.45 * hum * r4 * std::min (1.0, spread);
            e.dist = std::max (0.3, 1.0 + (e.dist - 1.0) * ds);
            const double air = 20000.0 * std::exp (-(e.dist - 1.0) / 22.0);
            e.bright = std::max (150.0, std::min (e.bright, air));
        }
        int cnt = 0; for (bool b : on) cnt += b ? 1 : 0;
        if (tight > 0.0) out.period = std::pow (out.period, 1.0 - tight) * std::pow (std::max (1, cnt) * per, tight);
        out.period = std::max (0.012, std::min (kMaxSeconds, out.period));
    }
}
