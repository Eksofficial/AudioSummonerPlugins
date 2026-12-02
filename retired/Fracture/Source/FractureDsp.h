#pragma once

// Fracture DSP (plain C++): an impact sound that remembers every hit. It only processes the sound it is given.
//
//   Hits    - a time-domain onset detector on the input (a fast peak follower against a slow average, as Aether's attack
//             pass-through). The hit is applied one frame later, when the sound reaches the output (the detune engine's latency).
//   State   - a grid of 5 x 5 cells (the object seen from the front), each 0 = whole to 1 = broken. A hit lands on the cell at
//             Strike X / Y (plus Scatter) and adds Wear x its strength to it and its neighbours (Radius). The damage the
//             sound shows is the struck cell's (with a share of the mean) plus the Damage dial: dEff.
//   Sound   - for dEff (0..1) and the Material:
//             Holes     notches in the spectrum (seeded by cell, seed and material), more and deeper as it grows;
//             Detune    a detuned copy mixed in (Aether's engine, Live quality, up to a few tens of cents; its attack stays sharp);
//             Brittle   a low-pass corner that falls, and an expander that shortens the ring;
//             Rattle    three short feedback combs fed from a band around the material's rattle frequency, riding the sound;
//             Debris    grains of the hit's own (pre-debris) sound scattered after it, denser with damage and fading in 0.4 s.
//   Collapse - a hit that takes dEff to 1 fires the collapse once: the body fades over 150 ms and a dense burst of grains falls
//             for 1.6 s. Then the object is Broken (it plays fully damaged) until REPAIR (or the song starts).
//   Latency  - the detune engine's frame (1024 samples at 48 kHz) + the limiter's 1.5 ms, the same at any setting.
// No allocation in process().

#include "SkDsp.h"
#include "SkCapture.h"
#include "SkSpatial.h"
#include "FractureParams.h"
#include "../../../alternative/Aether/Source/AetherEngine.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace frc
{
    struct Mat
    {
        int nHoles; float fLo, fHi, holeQ, holeDb;     // the spectrum's holes: how many, where, how narrow, how deep
        float detuneCents;                              // the sour copy, at full damage
        float dullHz, expand;                           // the low-pass corner at full damage; how much the ring is shortened
        float rattleHz, rattleFb;                       // where it rattles, how hard
        float grainMs, grainHp, grainRate, pitchLo, pitchHi;   // its fragments: length, high-pass, per second at full damage, speed range
    };
    inline const Mat kMats[7] =
    {
        /* Wood    */ { 4,  150, 1500, 4.0f, 20, 25, 1800, 0.6f,  900, 0.30f, 40,  200,  40, 0.7f, 1.1f },
        /* Ceramic */ { 8,  800, 6000, 8.0f, 24, 45, 2600, 0.5f, 4000, 0.40f,  8, 1500,  70, 0.9f, 1.8f },
        /* Metal   */ { 6,  300, 5000, 10.f, 26, 90, 6000, 0.2f, 2200, 0.55f, 15,  800,  50, 0.8f, 1.6f },
        /* Stone   */ { 5,  200, 3000, 5.0f, 22, 20, 2200, 0.8f, 1200, 0.25f, 60,  300,  30, 0.6f, 1.0f },
        /* Ice     */ { 8, 1000, 8000, 9.0f, 22, 60, 3800, 0.4f, 5500, 0.35f,  6, 2500,  90, 1.0f, 2.0f },
        /* Bone    */ { 6,  300, 4000, 6.0f, 20, 40, 2800, 0.5f, 1800, 0.30f, 25,  600,  45, 0.8f, 1.4f },
        /* Plastic */ { 3,  200, 3000, 3.0f, 16, 15, 2500, 0.5f, 1500, 0.20f, 20,  300,  35, 0.8f, 1.2f },
    };

    class Dsp
    {
    public:
        static constexpr int SLOTS = 1;
        static constexpr double kMaxSeconds = 10.0;
        static constexpr int kMaxHoles = 8, kGrains = 24;

        struct View
        {
            std::array<float, kCells> cell {};   // 0 whole .. 1 broken
            float damage = 0;                    // the damage the sound shows now
            int hits = 0, strike = -1;           // hits so far; the cell struck last
            float hitStrength = 0, shatter = 0;  // the last hit's strength; 0..1 progress of a collapse in play (0 = none)
            bool broken = false, armed = false, recording = false;
            int captures = 0, memVersion = 0;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            capture.prepare (sr, 6.0);
            rates();
            eng.prepare (sr);
            { aether::Params p; p.quality = 0; p.tonalityHz = 20000.0f; p.link = true; eng.set (p); }
            aeLat = eng.latency();
            dryN = aeLat + 8;
            dryL.assign ((size_t) dryN, 0.0); dryR.assign ((size_t) dryN, 0.0);
            histN = 1; while (histN < (int) (3.0 * sr)) histN <<= 1;
            histL.assign ((size_t) histN, 0.0f); histR.assign ((size_t) histN, 0.0f);
            combN = (int) (0.006 * sr) + 8;
            for (auto& c : comb) c.assign ((size_t) combN, 0.0);
            limiter.prepare (sr);
            cOut = sk::timeCoef (0.010, sr);
            cD = sk::timeCoef (0.004, sr);
            last.fill (-1.0e9f);
            dirty = true;
            reset();
        }

        void reset()
        {
            std::fill (dryL.begin(), dryL.end(), 0.0); std::fill (dryR.begin(), dryR.end(), 0.0);
            std::fill (histL.begin(), histL.end(), 0.0f); std::fill (histR.begin(), histR.end(), 0.0f);
            for (auto& c : comb) std::fill (c.begin(), c.end(), 0.0);
            for (auto& g : grain) g = Grain();
            for (auto& ch : notch) for (auto& b : ch) b.reset();
            for (auto& b : lp) b.reset();
            for (auto& b : rbp) b.reset();
            for (auto& b : ghp) b.reset();
            eng.reset(); limiter.reset(); capture.reset();
            wp = 0; dp = 0; pendN = 0; combW = 0;
            fast = 0.0; slow = 0.0; dead = 0; win = 0; winPeak = 0.0;
            expE = expP = 0.0;
            outG = tOut; gMain = 1.0; shatterT = -1.0; debrisUntil = -1.0; hitPos = 0;
            repair();
            strikePos = -1; playPos = -1; tick = 0;
        }

        int getLatencySamples() const { return aeLat + limiter.latency(); }
        int maxLatencySamples() const { return getLatencySamples(); }
        void setOutput (sk::OutMode, double) {}
        void regenerate (unsigned int) {}
        void command (int c)
        {
            if (c == cmdArm) capture.toggle();
            else if (c == cmdStrike) { if (mMeta[2] > 1.0f) playPos = 0; }
            else if (c == cmdRepair) repair();
        }
        void setTransport (double, double, bool playing)
        {
            if (playing && ! wasPlaying && autoReset) repair();
            wasPlaying = playing;
        }

        // ---- the sound the stages are rendered from, and STRIKE plays (saved with the session) ----
        int memSlots() const { return SLOTS; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool b) { captureAllowed = b; }
        void memorySwapped()
        {
            if ((int) mAudio.size() < SLOTS * cap || (int) mMeta.size() < SLOTS * 3)
            {
                mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
                mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            }
            ++memVersion;
        }

        // the object whole again
        void repair()
        {
            cell.fill (0.0f); local = 0.0f; broken = false; dTarget = 0.0; dSm = 0.0; hits = 0;
            gMain = 1.0; shatterT = -1.0; debrisUntil = -1.0;
        }

        //======================================================================
        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;
            dirty = false;
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            mat = std::clamp ((int) std::lround (v[pMaterial]), 0, 6);
            autoReset = v[pAutoReset] > 0.5f;
            mix = v[pMix] * 0.01;
            tOut = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            sensK = 3.6 - 2.2 * v[pSens] * 0.01;   // how far above its own average a hit must jump: 3.6 (cold) to 1.4 (hot)
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            // STRIKE: your sound is played through it as if it came in on the track
            if (playPos >= 0)
            {
                const int n = (int) mMeta[2];
                if (playPos < n && playPos < cap) { const double s = mAudio[(size_t) playPos++]; inL += s; inR += s; }
                else playPos = -1;
            }
            if ((capture.armed || capture.recording) && capture.process (0.5 * (inL + inR), captureAllowed, mAudio.data(), mMeta.data(), cap))
                ++memVersion;

            // the dry sound, delayed by the engine's latency (for Mix)
            const double dl = dryL[(size_t) dp], dr = dryR[(size_t) dp];
            dryL[(size_t) dp] = inL; dryR[(size_t) dp] = inR;
            if (++dp >= aeLat) dp = 0;

            detect (0.5 * (inL + inR));
            applyPending();
            if (--tick <= 0) { tick = kTick; control(); }
            dSm = dTarget + (dSm - dTarget) * cD;

            // the detune engine (also the delay that lines everything up)
            float eL, eR;
            eng.process ((float) inL, (float) inR, eL, eR);
            double l = eL, r = eR;

            // holes and dullness
            for (int k = 0; k < nHolesOn; ++k) { l = notch[0][(size_t) k].process (l); r = notch[1][(size_t) k].process (r); }
            if (lpOn) { l = lp[0].process (l); r = lp[1].process (r); }

            // the ring dies sooner: an expander against the sound's own held peak
            if (expandK > 0.0)
            {
                const double e = std::max (std::abs (l), std::abs (r));
                expE += (e > expE ? 0.2 : 0.004) * (e - expE);
                expP = std::max (expE, expP * expDecay);
                const double ratio = (expE + 1.0e-6) / (expP + 1.0e-6);
                const double g = std::max (0.05, std::pow (std::min (1.0, ratio), expandK));
                l *= g; r *= g;
            }

            // the rattle: three short feedback combs fed from a band round the material's rattle frequency
            if (rattleAmt > 0.001)
            {
                const double x = rbp[0].process (0.5 * (l + r));
                double y = 0.0;
                for (int k = 0; k < 3; ++k)
                {
                    auto& c = comb[(size_t) k];
                    const int rp = (combW - combD[(size_t) k] + combN) % combN;
                    const double fb = std::tanh (1.4 * c[(size_t) rp]) / 1.4;
                    c[(size_t) combW] = x + combFb * fb;
                    y += fb;
                }
                if (++combW >= combN) combW = 0;
                l += rattleAmt * y * 0.4; r += rattleAmt * y * 0.4;
            }

            // the history the debris is cut from (before the debris itself and the collapse's fade)
            histL[(size_t) (wp & (histN - 1))] = (float) l; histR[(size_t) (wp & (histN - 1))] = (float) r;

            // the collapse: the body gives way
            if (shatterT >= 0.0)
            {
                shatterT += 1.0 / sr;
                gMain = shatterT < 0.015 ? 1.0 : std::max (0.0, 1.0 - (shatterT - 0.015) / 0.15);
                if (shatterT > 1.8) { shatterT = -1.0; }
            }
            else gMain += (1.0 - gMain) * 0.01;
            l *= gMain; r *= gMain;

            // the debris: grains of the history
            emitGrains();
            double gl = 0.0, gr = 0.0;
            for (auto& g : grain)
            {
                if (g.len <= 0) continue;
                const double u = (double) g.age / (double) g.len;
                const double w = 0.5 - 0.5 * std::cos (2.0 * 3.14159265358979 * u);
                const double rp = g.pos + g.inc * (double) g.age;
                const double fl = std::floor (rp); const int i0 = (int) fl; const double f = rp - fl;
                const size_t a = (size_t) i0 & (size_t) (histN - 1), b = (size_t) (i0 + 1) & (size_t) (histN - 1);
                const double sl = histL[a] + f * (histL[b] - histL[a]), sright = histR[a] + f * (histR[b] - histR[a]);
                const double s = 0.5 * (sl + sright) * w * g.gain;
                gl += s * g.panL; gr += s * g.panR;
                if (++g.age >= g.len) g.len = 0;
            }
            if (debrisHp) { gl = ghp[0].process (gl); gr = ghp[1].process (gr); }
            l += gl; r += gr;
            ++wp;

            const double zl = (1.0 - mix) * dl + mix * l, zr = (1.0 - mix) * dr + mix * r;
            outG += (tOut - outG) * (1.0 - cOut);
            double io[2] = { zl * outG, zr * outG };
            limiter.process (io, 2);
            out[0] = std::isfinite (io[0]) ? io[0] : 0.0; out[1] = std::isfinite (io[1]) ? io[1] : 0.0;
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;
        }

        void fillView (View& vw) const
        {
            for (int k = 0; k < kCells; ++k) vw.cell[(size_t) k] = cell[(size_t) k];
            vw.damage = (float) dSm; vw.hits = hits; vw.strike = strikePos; vw.hitStrength = (float) hitStr;
            vw.shatter = shatterT >= 0.0 ? (float) std::min (1.0, shatterT / 1.8) : 0.0f;
            vw.broken = broken;
            vw.armed = capture.armed; vw.recording = capture.recording;
            vw.captures = capture.captures; vw.memVersion = memVersion;
        }

    private:
        static constexpr int kTick = 32;
        struct Grain { double pos = 0.0, inc = 1.0, gain = 0.0, panL = 0.7, panR = 0.7; int age = 0, len = 0; };
        struct Pending { int64_t t = 0; double strength = 0.0; };

        // ---- random numbers: a hash, so a seed gives the same cracks every time ----
        static uint32_t hash (uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
        static double unit (uint32_t x) { return (double) (hash (x) >> 8) * (1.0 / 16777216.0); }
        double rnd() { rng = rng * 1664525u + 1013904223u; return (double) (rng >> 8) * (1.0 / 16777216.0); }

        // ---- the hit detector (input side) ----
        void detect (double m)
        {
            const double a = std::abs (m);
            fast = std::max (a, fast * fastDecay);
            if (win > 0)
            {   // a hit was found: its strength is the loudest the follower gets in the next 4 ms
                winPeak = std::max (winPeak, fast);
                if (--win == 0 && pendN < kPend) pend[pendN++] = { (int64_t) wp - (int64_t) (0.004 * sr) + (int64_t) aeLat, std::clamp (winPeak / 0.6, 0.08, 1.0) };
            }
            const bool hit = fast > sensK * slow + 0.004;
            slow += (fast - slow) * (fast > slow ? slowUp : slowDown);
            if (dead > 0) { --dead; return; }
            if (hit && win == 0) { dead = (int) (0.07 * sr); win = std::max (1, (int) (0.004 * sr)); winPeak = fast; }
        }

        // ---- a hit reaches the output: the object takes it ----
        void applyPending()
        {
            while (pendN > 0 && pend[0].t <= (int64_t) wp)
            {
                const double s = pend[0].strength;
                for (int i = 1; i < pendN; ++i) pend[i - 1] = pend[i];
                --pendN;
                hit (s);
            }
        }

        void hit (double s)
        {
            ++hits; hitStr = s;
            rng = hash ((uint32_t) prm[pSeed] * 7919u + (uint32_t) hits * 104729u + 17u);
            // where it lands
            const double sc = prm[pScatter] * 0.01;
            const double px = std::clamp (prm[pPosX] * 0.01 + sc * 0.5 * (rnd() * 2.0 - 1.0), 0.0, 0.999);
            const double py = std::clamp (prm[pPosY] * 0.01 + sc * 0.5 * (rnd() * 2.0 - 1.0), 0.0, 0.999);
            const int cx = (int) (px * kGrid), cy = (int) (py * kGrid);
            strikePos = cy * kGrid + cx;
            // the damage: the struck cell and its neighbours
            const double inc = prm[pWear] * 0.01 * (0.25 + 0.75 * s) * 0.38;
            const double rad = 0.45 + prm[pRadius] * 0.027;
            for (int y = 0; y < kGrid; ++y)
                for (int x = 0; x < kGrid; ++x)
                {
                    const double d = std::hypot ((double) (x - cx), (double) (y - cy));
                    const double w = std::max (0.0, 1.0 - d / rad);
                    cell[(size_t) (y * kGrid + x)] = (float) std::min (1.0, (double) cell[(size_t) (y * kGrid + x)] + inc * w * w);
                }
            local = cell[(size_t) strikePos];
            // this hit's holes, detune and rattle (the same cell and seed give the same ones)
            pickShape (strikePos);
            hitPos = wp;
            debrisUntil = (double) wp / sr + 1.4;
            debrisT0 = (double) wp / sr;
            dTarget = combine();
            // the collapse: this hit takes it all the way (once)
            if (prm[pCollapse] > 0.5f && ! broken && dTarget >= 0.999) { shatterT = 0.0; broken = true; debrisT0 = (double) wp / sr; debrisUntil = debrisT0 + 1.8; }
            else if (dTarget >= 0.999) broken = true;
        }

        double combine() const
        {
            double mean = 0.0; for (float c : cell) mean += c; mean /= (double) kCells;
            const double d = (double) local + 0.5 * mean * (1.0 - (double) local);
            return std::clamp (d + prm[pDamage] * 0.01 * (1.0 - d), 0.0, 1.0);
        }

        // the seeded shape of this hit's damage: where the holes are, how the copy is detuned, how the rattle sounds
        void pickShape (int c)
        {
            const Mat& M = kMats[mat];
            const uint32_t base = (uint32_t) prm[pSeed] * 2654435761u + (uint32_t) mat * 40503u + (uint32_t) c * 97u;
            for (int i = 0; i < kMaxHoles; ++i)
            {
                holeF[(size_t) i] = M.fLo * std::pow ((double) M.fHi / M.fLo, unit (base + 11u * (uint32_t) i + 3u));
                holeG[(size_t) i] = 0.6 + 0.4 * unit (base + 11u * (uint32_t) i + 7u);
            }
            detSign = unit (base + 991u) < 0.5 ? -1.0 : 1.0;
            detFrac = 0.6 + 0.4 * unit (base + 993u);
            for (int k = 0; k < 3; ++k) combD[(size_t) k] = std::max (2, (int) ((0.0004 + 0.0036 * unit (base + 1201u + 3u * (uint32_t) k)) * sr));
        }

        // ---- every 32 samples: the filters follow the damage ----
        void control()
        {
            const Mat& M = kMats[mat];
            dTarget = combine();
            const double d = dSm;
            // holes
            const int N = std::min (kMaxHoles, M.nHoles);
            const double holes = prm[pHoles] * 0.01;
            nHolesOn = 0;
            if (holes > 0.0 && d > 0.002)
                for (int i = 0; i < N; ++i)
                {
                    const double act = std::clamp (d * (double) (N + 1) - (double) i, 0.0, 1.0);
                    if (act <= 0.0) break;
                    const double db = -M.holeDb * holes * act * holeG[(size_t) i];
                    for (int ch = 0; ch < 2; ++ch) notch[(size_t) ch][(size_t) i].peaking (sr, holeF[(size_t) i], M.holeQ, db);
                    nHolesOn = i + 1;
                }
            // dull
            const double brit = prm[pBrittle] * 0.01;
            const double corner = 16000.0 * std::pow ((double) M.dullHz / 16000.0, d * brit);
            lpOn = corner < 15000.0;
            if (lpOn) for (int ch = 0; ch < 2; ++ch) lp[(size_t) ch].lowpass (sr, corner, 0.7071);
            expandK = M.expand * d * brit * 1.2;
            expDecay = std::exp (-1.0 / (1.2 * sr));
            // rattle
            rattleAmt = d * prm[pRattle] * 0.01 * 0.7;
            combFb = M.rattleFb * (0.4 + 0.6 * d);
            rbp[0].bandpass (sr, M.rattleHz, 1.2);
            // the detuned copy
            aether::Params p;
            p.semitones = (float) (detSign * M.detuneCents * 0.01 * detFrac * std::min (1.0, d * 1.6));
            p.quality = 0; p.tonalityHz = 20000.0f; p.transient = 0.7f; p.attack = 1.0f; p.link = true;
            p.mix = (float) std::min (0.55, d * prm[pDetune] * 0.01 * 0.6);
            eng.set (p);
            // the fragments' high-pass
            debrisHp = true;
            for (int ch = 0; ch < 2; ++ch) ghp[(size_t) ch].highpass (sr, M.grainHp, 0.7071);
        }

        // ---- debris: grains of the history, at a rate that follows the damage and dies away after the hit ----
        void emitGrains()
        {
            const double now = (double) wp / sr;
            if (now > debrisUntil) return;
            const Mat& M = kMats[mat];
            const bool collapsing = shatterT >= 0.0;
            const double t = now - debrisT0;
            double rate;
            if (collapsing) rate = 230.0 * (0.3 + 0.7 * prm[pDebris] * 0.01) * std::exp (-t / 0.55);
            else rate = (double) M.grainRate * dSm * prm[pDebris] * 0.01 * 0.35 * std::exp (-t / 0.4);
            if (rate <= 0.01 || rnd() > rate / sr) return;
            for (auto& g : grain)
            {
                if (g.len > 0) continue;
                const double lenMs = (double) M.grainMs * (0.5 + rnd()) * (collapsing ? 1.4 : 1.0);
                g.len = std::max (16, (int) (lenMs * 0.001 * sr));
                g.inc = (double) M.pitchLo + ((double) M.pitchHi - M.pitchLo) * rnd();
                const double span = std::min (0.28 * sr, (double) wp - (double) hitPos);
                double start = (double) hitPos + rnd() * std::max (0.0, span);
                const double needed = (double) g.len * g.inc + 4.0;
                start = std::min (start, (double) wp - needed);
                g.pos = std::max (start, (double) wp - 2.5 * sr);
                g.age = 0;
                g.gain = (0.35 + 0.65 * rnd()) * (0.5 + 0.5 * hitStr) * (collapsing ? 1.7 : 0.9) * (0.4 + 0.6 * dSm);
                const double pan = rnd(); g.panL = std::cos (pan * 1.5707963267949); g.panR = std::sin (pan * 1.5707963267949);
                break;
            }
        }

        // ------------------------------------------------------------------------------------------------------
        static constexpr int kPend = 8;
        double sr = 48000.0;
        std::array<float, kNumParams> prm {}, last {};
        bool dirty = true, autoReset = true, wasPlaying = false;
        int mat = 0;
        double mix = 1.0, tOut = 1.0, outG = 1.0, cOut = 0.99, cD = 0.99, sensK = 2.5;
        aether::Engine eng;
        int aeLat = 1024, dryN = 1032, dp = 0, histN = 1, combN = 1, combW = 0, tick = 0;
        std::vector<double> dryL, dryR;
        std::vector<float> histL, histR;
        std::array<std::vector<double>, 3> comb;
        std::array<int, 3> combD { 20, 77, 130 };
        std::array<std::array<sk::Biquad, kMaxHoles>, 2> notch;
        std::array<sk::Biquad, 2> lp, ghp;
        std::array<sk::Biquad, 1> rbp;
        sk::Limiter limiter;
        sk::Capture capture;
        bool captureAllowed = true;
        std::vector<float> mAudio, mMeta;
        int memVersion = 0, cap = 480000, playPos = -1;
        // the object
        std::array<float, kCells> cell {};
        float local = 0.0f;
        bool broken = false, lpOn = false, debrisHp = false;
        int hits = 0, strikePos = -1, nHolesOn = 0;
        double hitStr = 0.0, dTarget = 0.0, dSm = 0.0, detSign = 1.0, detFrac = 1.0;
        std::array<double, kMaxHoles> holeF {}, holeG {};
        double expandK = 0.0, expE = 0.0, expP = 0.0, expDecay = 0.9999, rattleAmt = 0.0, combFb = 0.3;
        // hits
        uint32_t rng = 1u;
        int64_t wp = 0, hitPos = 0;
        std::array<Pending, kPend> pend {};
        int pendN = 0, dead = 0, win = 0;
        double fast = 0.0, slow = 0.0, winPeak = 0.0;
        double fastDecay = 0.9995, slowUp = 0.0005, slowDown = 0.0003;
        double shatterT = -1.0, gMain = 1.0, debrisUntil = -1.0, debrisT0 = 0.0;
        std::array<Grain, kGrains> grain {};

    public:
        // the constants that depend on the sample rate
        void rates() { fastDecay = std::exp (-1.0 / (0.004 * sr)); slowUp = 1.0 - std::exp (-1.0 / (0.040 * sr)); slowDown = 1.0 - std::exp (-1.0 / (0.060 * sr)); }
    };
}
