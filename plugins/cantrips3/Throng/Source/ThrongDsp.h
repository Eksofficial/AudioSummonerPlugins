#pragma once

// Throng DSP (plain C++): one voice becomes a group of people.
//
// The voice is cleaned first (a plosive softener on its lows, a look-ahead de-esser on its highs, a high-pass at 60 Hz) so that sixteen
// copies do not hiss and pop sixteen times. The cleaned voice goes into one ring, and each of up to sixteen people reads it through
// a grain pitch shifter (Warband's, SkDsp.h) of their own:
//   - a timing of their own (a few ms to a few tens of ms, drifting slowly),
//   - a tuning of their own (cents, drifting) and a size of voice (a pitch step, so the formants move too),
//   - for a Choir a vibrato, for a Crowd a person who speaks a little to a quarter of a second late (the murmur),
//   - a tone (a low-pass), a breath (noise that follows the voice) and a level,
//   - a place in the room (SkPlace.h): along the front of a stereo field, or all round the listener on 5.1 and 7.1.
// Harmony is a fixed set of intervals (Octaves, Fifths, Major, Minor) given to a share of the people: nothing tracks your pitch,
// so it works on speech. Group fades people in one by one; the level of the group is matched to the level of the voice (the sum of
// the people is divided by its own power, and a slow RMS follower corrects what is left), so the group never gets louder with its
// size. Your own voice stays in the centre (Lead Voice); the room is an 8-line network after Warband's (Hall, Chapel, Open Air).
// Latency: look-ahead 1.5 ms + 45 ms of timing headroom + half a grain (17.5 ms), about 64 ms at 48 kHz.
// processMulti: in = 8 slots (L R C LFE Ls Rs Lsr Rsr), numIn 1, 2, 6 or 8; the voice is the centre of a 5.1 / 7.1 track, else the
// mean of L and R. out = the same slots (the LFE is silent). No allocation in process().

#include "SkDsp.h"
#include "SkPlace.h"
#include "SkSpatial.h"
#include "ThrongParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace thr
{
    constexpr int kN = 16, kCT = 32;

    inline double softLimit (double x)
    {
        const double a = std::abs (x);
        if (a < 0.9) return x;
        return (x < 0 ? -1.0 : 1.0) * (0.9 + 0.1 * std::tanh ((a - 0.9) / 0.1));
    }

    // van der Corput: 0.5, 0.25, 0.75, 0.125 ...: any first n people are spread evenly over the stage
    inline double vdc (int i)
    {
        double f = 0.5, r = 0.0;
        while (i > 0) { if (i & 1) r += f; i >>= 1; f *= 0.5; }
        return r;
    }

    struct StyleSet { double timeMs, detuneC, sizeSemi, vibC, gainSpread, lateP, lateMs, breath, driftMs; };
    inline const StyleSet kStyles[3] =
    {
        {  9.0, 14.0, 1.4, 9.0, 0.18, 0.0,   0.0, 0.015, 0.8 },     // Choir
        { 24.0,  8.0, 1.1, 0.0, 0.12, 0.0,   0.0, 0.030, 2.0 },     // Chant
        { 45.0, 22.0, 3.0, 0.0, 0.55, 0.5, 260.0, 0.070, 6.0 },     // Crowd
    };

    inline const int kIntervals[5][5] = { { 0, 0, 0, 0, 0 }, { -12, 12, -12, 12, 0 }, { 7, -5, 12, -12, 7 }, { 4, 7, -5, -8, 12 }, { 3, 7, -5, -9, 12 } };
    inline const int kIntervalCount[5] = { 1, 2, 5, 5, 5 };

    class Dsp
    {
    public:
        enum Command { cmdNone = 0 };

        struct View
        {
            int slots = 2, style = 0, harmony = 0;
            float group = 0.0f, inLevel = 0.0f, outLevel = 0.0f, autoGain = 1.0f, sibCut = 0.0f, plosiveCut = 0.0f;
            std::array<float, kN> ang {}, dist {}, weight {}, level {}, semis {};
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            lookS = std::max (8, (int) (0.0015 * sr));
            headS = (int) (0.045 * sr);
            winS = 0.035 * sr;
            dly.init (lookS + 16);
            src.init ((int) (0.8 * sr) + (int) winS + 64);
            for (auto& s : sh) s.setWindow (winS);
            room.prepare (sr, 2.0, 7777u);
            plLoDet.lowpass (sr, 140.0); plLoSig.lowpass (sr, 140.0);
            hiDet.highpass (sr, 5500.0); hiSig.highpass (sr, 5500.0);
            rumble.highpass (sr, 60.0);
            plFast.set (sr, 0.002, 0.03); plSlow.set (sr, 0.05, 0.4);
            sibEnv.set (sr, 0.0008, 0.03); fullEnv.set (sr, 0.0008, 0.03); leadEnv.set (sr, 0.01, 0.15);
            aSlow = 1.0 - std::exp (-1.0 / (0.25 * sr));
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = kParams[i].def;
            lastSeed = -1;
            derive();
            reset();
        }

        void reset()
        {
            dly.clear(); src.clear(); room.reset();
            plLoDet.reset(); plLoSig.reset(); hiDet.reset(); hiSig.reset(); rumble.reset();
            plFast.v = plSlow.v = sibEnv.v = fullEnv.v = leadEnv.v = 0.0;
            pgS = sgS = 1.0; inP = grpP = 0.0; autoG = 1.0; autoT = 1.0; tick = 0; clock = 0.0;
            noise.seed (0xC0FFEEu);
            for (int k = 0; k < kN; ++k)
            {
                wSm[k] = 0.0; bdCur[k] = (double) headS; bdStep[k] = 0.0; scCur[k] = 0.0; scStep[k] = 0.0; lvl[k] = 0.0;
                for (int s = 0; s < 8; ++s) { gCur[k][s] = 0.0; gStep[k][s] = 0.0; }
                lp[k].s = 0.0; bp[k].reset();
                sh[(size_t) k].phi = who[k].ph0;
            }
            lead01 = 1.0; inLvl = outLvl = 0.0; firstTick = true;
            outS = cfg.outG; roomS = roomAmt; leadG = cfg.lead + (1.0 - cfg.lead) * (1.0 - sGrp);
        }

        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode, double) {}
        void command (int) {}
        void setTransport (double, double, bool) {}
        int getLatencySamples() const { return lookS + headS + (int) (winS * 0.5); }
        int maxLatencySamples() const { return getLatencySamples(); }

        void setParams (const float* v)
        {
            if (std::memcmp (prm.data(), v, sizeof (float) * (size_t) kNumParams) == 0) return;
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            derive();
        }

        // in = 8 slots; numIn = 1, 2, 6 or 8
        inline void processMulti (const double* in, int numIn, double* out)
        {
            const int n = numIn >= 8 ? 8 : (numIn >= 6 ? 6 : 2);
            if (n != slots) { slots = n; firstTick = true; tick = 0; }
            double mono = numIn >= 6 ? in[2] : (numIn >= 2 ? 0.5 * (in[0] + in[1]) : in[0]);
            if (! std::isfinite (mono)) mono = 0.0;
            if (tick == 0) control();
            tick = (tick + 1) % kCT;

            // ---- the voice, cleaned (look-ahead: the detectors see the sound 1.5 ms before it is changed) ----
            dly.push (mono);
            double x = dly.readInt (lookS - 1);
            {
                // plosives: the lows are turned down when they jump far above their own average
                const double loD = plLoDet.process (mono), loX = plLoSig.process (x);
                const double ef = plFast.process (loD), es = plSlow.process (loD);
                const double r = ef / (es + 0.004);
                const double tg = (r > 2.2 && cfg.deess > 0.0) ? 1.0 - cfg.deess * 0.85 * (1.0 - 2.2 / r) : 1.0;
                pgS += (tg - pgS) * (tg < pgS ? 0.2 : 0.002);
                x = (x - loX) + loX * pgS;
                // sibilants: the highs are turned down when they are most of what is being said
                const double hiD = hiDet.process (mono), hiX = hiSig.process (x);
                const double sb = sibEnv.process (hiD), fl = fullEnv.process (mono);
                const double ratio = sb / (fl + 1.0e-4), thr = 0.7 - 0.4 * cfg.deess;
                const double tg2 = (cfg.deess > 0.0 && fl > 1.0e-3 && ratio > thr) ? std::max (0.2, thr / ratio) : 1.0;
                sgS += (tg2 - sgS) * (tg2 < sgS ? 0.25 : 0.004);
                x = (x - hiX) + hiX * sgS;
                x = rumble.process (x);
            }
            src.push (x);
            const double lead = src.readInt (headS + (int) (winS * 0.5));
            const double env = leadEnv.process (lead);
            inP += (lead * lead - inP) * aSlow;

            // ---- the people ----
            double grp[8] = {}, grpMono = 0.0;
            for (int k = 0; k < kN; ++k)
            {
                if (! active[k]) continue;
                bdCur[k] += bdStep[k];
                double y = sh[(size_t) k].process (src, bdCur[k]);
                y += bp[k].process (noise.bip() * env * breathAmt[k]);
                y = lp[k].process (y);
                scCur[k] += scStep[k];
                const double ys = y * scCur[k];
                grpMono += ys;
                for (int s = 0; s < slots; ++s) { gCur[k][s] += gStep[k][s]; grp[s] += y * gCur[k][s]; }
                lvl[k] = std::max (lvl[k] * 0.9995, std::abs (ys));
            }
            { double gp = 0.0; for (int s = 0; s < slots; ++s) gp += grp[s] * grp[s]; grpP += (gp - grpP) * aSlow; }

            // ---- mix: the group (levelled to the voice), your voice in the centre, the room ----
            const double gg = autoG * sGrp * mk, lg = leadG * mk;
            double o[8] = {};
            for (int s = 0; s < slots; ++s) o[s] = grp[s] * gg;
            if (slots == 2) { o[0] += lead * lg * 0.7071067811865476; o[1] += lead * lg * 0.7071067811865476; }
            else o[2] += lead * lg;
            if (roomS > 0.0005)
            {
                double l[8], rl = 0.0, rr = 0.0;
                room.processMulti ((grpMono * gg + lead * lg) * 0.5, l, rl, rr);
                const double w = roomS;
                o[0] += rl * w; o[1] += rr * w;
                if (slots >= 6)
                {
                    o[4] += (l[3] - l[6] + 0.5 * (l[0] - l[5])) * 0.55 * w;
                    o[5] += (l[4] - l[7] + 0.5 * (l[1] - l[6])) * 0.55 * w;
                    if (slots >= 8)
                    {
                        o[6] += (l[5] - l[0] + 0.5 * (l[2] - l[7])) * 0.55 * w;
                        o[7] += (l[6] - l[1] + 0.5 * (l[3] - l[4])) * 0.55 * w;
                    }
                }
            }
            outS += (cfg.outG - outS) * 0.002;   // Output glides (about 10 ms)
            double peak = 0.0;
            for (int s = 0; s < 8; ++s)
            {
                double v = s < slots && s != 3 ? softLimit (o[s] * outS) : 0.0;
                if (! std::isfinite (v)) v = 0.0;
                out[s] = v;
                peak = std::max (peak, std::abs (v));
            }
            inLvl = std::max (inLvl * 0.9997, std::abs (mono));
            outLvl = std::max (outLvl * 0.9997, peak);
        }

        void fillView (View& v) const
        {
            v.slots = slots; v.style = cfg.style; v.harmony = cfg.harmony;
            v.group = (float) cfg.group; v.inLevel = (float) std::min (1.0, inLvl * 1.5); v.outLevel = (float) std::min (1.0, outLvl * 1.5);
            v.autoGain = (float) autoG; v.sibCut = (float) (1.0 - sgS); v.plosiveCut = (float) (1.0 - pgS);
            for (int k = 0; k < kN; ++k)
            {
                v.ang[(size_t) k] = (float) angNow[k]; v.dist[(size_t) k] = (float) who[k].dist; v.weight[(size_t) k] = (float) wSm[k];
                v.level[(size_t) k] = (float) std::min (1.0, lvl[k] * 2.0); v.semis[(size_t) k] = (float) semiNow[k];
            }
        }

    private:
        struct Person
        {
            double uT = 0, uD = 0, uS = 0, uG = 0, uTone = 0, uBr = 0, uDist = 0, uJit = 0, uLate = 0, frac = 0.0, ph0 = 0.0;
            double lfoT = 0.1, lfoD = 0.2, vibHz = 5.5, pT = 0, pD = 0, pV = 0, bpHz = 3000.0;
            int hSlot = 0;
            double dist = 0.8;
        };

        struct Cfg
        {
            double group = 0.45, variety = 0.5, harmAmt = 0.4, spread = 0.6, room = 0.3, deess = 0.5, lead = 0.25, outG = 1.0;
            int style = 0, harmony = 0, space = 0;
        };

        void derive()
        {
            const auto& p = prm;
            cfg.group = p[pGroup] * 0.01; cfg.style = std::clamp ((int) std::lround (p[pStyle]), 0, 2);
            cfg.variety = p[pVariety] * 0.01; cfg.harmony = std::clamp ((int) std::lround (p[pHarmony]), 0, 4);
            cfg.harmAmt = p[pHarmAmt] * 0.01; cfg.spread = p[pSpread] * 0.01; cfg.room = p[pRoom] * 0.01;
            cfg.space = std::clamp ((int) std::lround (p[pSpace]), 0, 2);
            cfg.deess = p[pDeEss] * 0.01; cfg.lead = p[pLead] * 0.01; cfg.outG = std::pow (10.0, p[pOutput] / 20.0);
            const int seed = (int) std::lround (p[pSeed]);
            if (seed != lastSeed) { lastSeed = seed; roll (seed); }
            if (cfg.space != lastSpace)
            {
                lastSpace = cfg.space;
                if (cfg.space == 0) room.set (1.0, 1.7, 6500.0, 1.0);
                else if (cfg.space == 1) room.set (1.5, 3.4, 4200.0, 1.0);
                else room.set (1.8, 0.8, 3000.0, 1.2);
            }
            roomAmt = cfg.room * 0.55;
        }

        // who the people are: everything random about them, from the seed
        void roll (int seed)
        {
            sk::Rng r; r.seed ((uint32_t) seed * 2654435761u + 12345u);
            for (int k = 0; k < kN; ++k)
            {
                Person& q = who[k];
                q.uT = r.bip(); q.uD = r.bip(); q.uS = r.bip(); q.uG = r.uni(); q.uTone = r.uni(); q.uBr = r.uni();
                q.uDist = r.uni(); q.uJit = r.bip(); q.uLate = r.uni(); q.ph0 = r.uni();
                q.lfoT = 0.05 + 0.15 * r.uni(); q.lfoD = 0.07 + 0.28 * r.uni(); q.vibHz = 4.8 + 1.4 * r.uni();
                q.pT = r.uni() * 6.2831853; q.pD = r.uni() * 6.2831853; q.pV = r.uni() * 6.2831853;
                q.bpHz = 2200.0 + 2800.0 * r.uni();
                q.hSlot = r.below (5);
                q.dist = 0.55 + 0.45 * q.uDist;
                q.frac = k == 0 ? 2.0 : std::fmod ((double) k * 0.6180339887 + r.uni() * 0.0, 1.0);   // the first person never harmonises
                late01[k] = q.uLate;
                bp[k].bandpass (sr, q.bpHz, 0.8);
                sh[(size_t) k].phi = q.ph0;
            }
        }

        // every 32 samples: where each person is, how they are tuned and how loud
        void control()
        {
            const double nM = 1.0 + cfg.group * (double) (kN - 1);
            const double g01 = std::clamp (cfg.group / 0.1, 0.0, 1.0);
            sGrp += (g01 * g01 * (3.0 - 2.0 * g01) - sGrp) * 0.2;
            const double leadT = cfg.lead + (1.0 - cfg.lead) * (1.0 - sGrp);
            leadG += (leadT - leadG) * (firstTick ? 1.0 : 0.2);   // Lead Voice and Room glide: no click when automated
            roomS += (roomAmt - roomS) * (firstTick ? 1.0 : 0.2);
            mk = 1.0 / std::sqrt (std::max (1.0e-6, sGrp * sGrp + leadG * leadG));
            clock += (double) kCT / sr;
            const StyleSet& S = kStyles[cfg.style];
            const double ve = 0.12 + 0.88 * cfg.variety;
            const int hn = kIntervalCount[cfg.harmony];
            double pw = 0.0;
            double wT[kN];
            for (int k = 0; k < kN; ++k)
            {
                wT[k] = std::clamp (nM - (double) k, 0.0, 1.0);
                wSm[k] += (wT[k] - wSm[k]) * (firstTick ? 1.0 : 0.08);
                const Person& q = who[k];
                const bool on = wSm[k] > 1.0e-4;
                if (! on) { if (active[k]) { active[k] = false; scCur[k] = scStep[k] = 0.0; for (int s = 0; s < 8; ++s) gCur[k][s] = gStep[k][s] = 0.0; } continue; }
                active[k] = true;
                // timing
                const double driftMs = std::sin (clock * 6.2831853 * q.lfoT + q.pT) * S.driftMs * ve;
                double late = 0.0;
                if (S.lateP > 0.0 && q.uLate < S.lateP) late = (0.25 + 0.75 * q.uLate / S.lateP) * S.lateMs * (0.3 + 0.7 * cfg.variety);
                const double tMs = q.uT * S.timeMs * ve + driftMs + late;
                const double bdT = std::max (2.0, (double) headS + tMs * 0.001 * sr);
                bdStep[k] = firstTick ? 0.0 : (bdT - bdCur[k]) / (double) kCT;
                if (firstTick) bdCur[k] = bdT;
                // tuning
                const bool harm = cfg.harmony != 0 && q.frac < cfg.harmAmt;
                const int semi = harm ? kIntervals[cfg.harmony][(q.hSlot + k) % hn] : 0;
                semiNow[k] = semi;
                const double detune = q.uD * S.detuneC * ve + 3.0 * (q.uD >= 0 ? 1.0 : -1.0)
                                    + std::sin (clock * 6.2831853 * q.lfoD + q.pD) * (4.0 + 8.0 * cfg.variety)
                                    + std::sin (clock * 6.2831853 * q.vibHz + q.pV) * S.vibC * cfg.variety;
                const double cents = detune + q.uS * S.sizeSemi * 100.0 * ve + (double) semi * 100.0;
                sh[(size_t) k].setRatio (std::pow (2.0, cents / 1200.0));
                // tone and breath
                const double cut = (3800.0 + 7500.0 * q.uTone) * (1.0 - 0.45 * (1.0 - q.dist) * 2.0) * (semi != 0 ? 0.9 : 1.0);
                lp[k].c = sk::lpCoef (cut, sr);
                breathAmt[k] = S.breath * ve * (0.4 + 1.2 * q.uBr) * 2.0;
                // place
                const double fullAng = slots == 2 ? 70.0 : 180.0;
                const double ang = std::clamp ((vdc (k + 1) * 2.0 - 1.0) * fullAng * cfg.spread + q.uJit * 8.0 * cfg.spread * cfg.variety, -180.0, 180.0);
                angNow[k] = ang;
                double pg[8];
                sk::Place::gains (slots, ang, q.dist, pg);
                const double mg = (1.0 - S.gainSpread * ve * q.uG) * (semi != 0 ? 0.85 : 1.0);
                const double sc = wSm[k] * mg;
                scalarT[k] = sc;
                pw += sc * sc;
                for (int s = 0; s < 8; ++s) gT[k][s] = s < slots ? pg[s] * sc : 0.0;
            }
            // level: the group is divided by its own power, then a slow follower corrects what is left
            const double norm = 1.0 / std::sqrt (std::max (1.0e-6, pw));
            for (int k = 0; k < kN; ++k)
            {
                if (! active[k]) continue;
                const double sc = scalarT[k] * norm;
                scStep[k] = firstTick ? 0.0 : (sc - scCur[k]) / (double) kCT;
                if (firstTick) scCur[k] = sc;
                for (int s = 0; s < 8; ++s)
                {
                    const double gt = gT[k][s] * norm;
                    gStep[k][s] = firstTick ? 0.0 : (gt - gCur[k][s]) / (double) kCT;
                    if (firstTick) gCur[k][s] = gt;
                }
            }
            if (inP > 1.0e-8 && grpP > 1.0e-12) autoT = std::clamp (std::sqrt (inP / grpP), 0.25, 3.0);
            autoG += (autoT - autoG) * (firstTick ? 1.0 : 0.05);
            firstTick = false;
        }

        double sr = 48000.0, winS = 1680.0;
        int lookS = 72, headS = 2160, slots = 2, tick = 0, lastSeed = -1, lastSpace = -1;
        bool firstTick = true;
        double clock = 0.0, aSlow = 0.0001, inP = 0.0, grpP = 0.0, autoG = 1.0, autoT = 1.0, sGrp = 0.0, leadG = 1.0, mk = 1.0, roomAmt = 0.0, outS = 1.0, roomS = 0.0, pgS = 1.0, sgS = 1.0, lead01 = 1.0, inLvl = 0.0, outLvl = 0.0;
        std::array<float, kNumParams> prm {};
        Cfg cfg;
        std::array<Person, kN> who {};
        sk::Rng noise;
        sk::Ring dly, src;
        std::array<sk::Shifter, kN> sh {};
        std::array<sk::Lp1, kN> lp {};
        std::array<sk::Biquad, kN> bp {};
        sk::Fdn8 room;
        sk::Biquad plLoDet, plLoSig, hiDet, hiSig, rumble;
        sk::Env plFast, plSlow, sibEnv, fullEnv, leadEnv;
        std::array<bool, kN> active {};
        double wSm[kN] = {}, bdCur[kN] = {}, bdStep[kN] = {}, scCur[kN] = {}, scStep[kN] = {}, scalarT[kN] = {}, lvl[kN] = {}, breathAmt[kN] = {}, late01[kN] = {}, angNow[kN] = {}, semiNow[kN] = {};
        double gCur[kN][8] = {}, gStep[kN][8] = {}, gT[kN][8] = {};
    };
}
