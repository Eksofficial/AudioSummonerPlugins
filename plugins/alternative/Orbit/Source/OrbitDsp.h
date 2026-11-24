#pragma once

// Orbit DSP (plain C++): first-order ambisonics (AmbiX: ACN order W Y Z X, SN3D) for a track with four or more channels.
//
//   Encode  - the speaker channels (L R C Ls Rs Lsr Rsr; the LFE goes into W only, at -3 dB) placed at their angles by the layout
//             (quad 45 / 135 degrees, 5.x 30 / 110, 7.1 30 / 90 / 150) become W Y Z X in the first four channels. No normalising: a
//             point source is W = s, so a round trip Encode -> Decode (Speakers) keeps the level of uncorrelated channels.
//   Object  - the first channel as one source at Azimuth (+ = right, 0 = front), Elevation, Distance (inverse distance, air above
//             a few metres) and Size (the first-order channels are turned down, 100 % = omni).
//   Rotate  - the scene turned by Yaw, Pitch, Roll and Spin (a rotation of X Y Z; W is untouched), in every mode.
//   Decode  - Speakers: a sampling decoder with max-rE weights (Sharpness) and a weight per speaker for its share of the circle, on
//             the horizontal plane (height is dropped), LFE from the low-passed W; Binaural: eight virtual speakers on a cube through
//             the kit's BinObj head model; Stereo: two virtual microphones. Level-matched so that a point source keeps its power.
//   Channels are written by the kit slot of the host's channel (L R C LFE Ls Rs Lsr Rsr; `setLayoutMask`): channel k of the track
//   (the k-th set bit) carries ambisonic channel k. A track with fewer than four channels passes through (`needFour`).
//   Latency: the limiter's 1.5 ms, in every mode. No allocation in process().

#include "SkDsp.h"
#include "SkSpatial.h"
#include "OrbitParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace orb
{
    using sk::Biquad;

    class Dsp
    {
    public:
        struct View
        {
            float dirFront = 0, dirLeft = 0, dirUp = 0, level = 0;   // where the sound is coming from (a vector as long as it is one place, shorter when spread)
            float yaw = 0, pitch = 0, roll = 0;                      // the turn now, in degrees
            bool needFour = false;
            int channels = 0, mode = 0;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            limiter.prepare (sr);
            lfeLp.lowpass (sr, 120.0, 0.7071);
            // eight virtual speakers on a cube (az 45, 135, -45, -135 at +/- 35.26 degrees); the BinObj convention is + = right
            int k = 0;
            for (int e = 0; e < 2; ++e)
                for (int a = 0; a < 4; ++a)
                {
                    const double azAmb = (a == 0 ? 45.0 : a == 1 ? 135.0 : a == 2 ? -45.0 : -135.0);
                    cubeAz[k] = azAmb * sk::pi / 180.0; cubeEl[k] = (e == 0 ? 35.26438968 : -35.26438968) * sk::pi / 180.0;
                    bin[(size_t) k].prepare (sr);
                    bin[(size_t) k].set (-cubeAz[k], cubeEl[k], 2.0);
                    ++k;
                }
            last.fill (-1.0e9f);
            dirty = true;
            reset();
            if (! maskSet) setLayoutMask (0x3F, false);
        }

        void reset()
        {
            limiter.reset(); lfeLp.reset();
            for (auto& b : bin) b.reset();
            for (auto& g : gCur) g = 0.0;
            gotGains = false; airS = 0.0; yawC = pitchC = rollC = 0.0; spinPh = 0.0; tick = 0; outG = tOut;
            sWW = sWX = sWY = sWZ = 0.0;
            matReady = false;
        }

        int getLatencySamples() const { return limiter.latency(); }
        int maxLatencySamples() const { return getLatencySamples(); }
        void setOutput (sk::OutMode, double) {}
        void regenerate (unsigned int) {}
        void command (int) {}

        // Which kit slots (L R C LFE Ls Rs Lsr Rsr = bits 0 to 7) the host has.
        void setLayoutMask (int mask, bool fromHost = true)
        {
            mask &= 0xFF;
            if (mask == 0) mask = 0x03;
            if (fromHost) maskSet = true;
            if (mask == layoutMask && nCh > 0) return;
            layoutMask = mask; nCh = 0;
            for (int k = 0; k < 8; ++k) if (mask & (1 << k)) chSlot[(size_t) nCh++] = k;
            const bool has71 = (mask & 0xC0) != 0, hasC = (mask & 0x04) != 0, quad = ! hasC && (mask & 0x30) != 0;
            nSpk = 0;
            for (int k = 0; k < 8; ++k)
            {
                if (k == 3 || ! (mask & (1 << k))) continue;
                double a = 0.0;
                switch (k)
                {
                    case 0: a = quad ? 45.0 : 30.0; break;
                    case 1: a = quad ? -45.0 : -30.0; break;
                    case 2: a = 0.0; break;
                    case 4: a = has71 ? 90.0 : (hasC ? 110.0 : 135.0); break;
                    case 5: a = -(has71 ? 90.0 : (hasC ? 110.0 : 135.0)); break;
                    case 6: a = 150.0; break;
                    default: a = -150.0; break;
                }
                spkSlot[(size_t) nSpk] = k; spkAz[(size_t) nSpk] = a * sk::pi / 180.0; ++nSpk;
            }
            // each speaker's share of the circle: half the gap to each neighbour
            std::array<int, 8> ord {}; for (int i = 0; i < nSpk; ++i) ord[(size_t) i] = i;
            std::sort (ord.begin(), ord.begin() + nSpk, [this] (int a, int b) { return spkAz[(size_t) a] < spkAz[(size_t) b]; });
            for (int i = 0; i < nSpk; ++i)
            {
                const double prev = spkAz[(size_t) ord[(size_t) ((i + nSpk - 1) % nSpk)]], cur = spkAz[(size_t) ord[(size_t) i]], next = spkAz[(size_t) ord[(size_t) ((i + 1) % nSpk)]];
                double gp = cur - prev, gn = next - cur;
                if (gp <= 0.0) gp += sk::twoPi;
                if (gn <= 0.0) gn += sk::twoPi;
                if (nSpk == 1) gp = gn = sk::twoPi;
                spkW[(size_t) ord[(size_t) i]] = 0.5 * (gp + gn) / sk::twoPi;
            }
            // soften the weights (a speaker among close neighbours is not made much quieter than the rest): w^e, scaled so N * w averages 1
            {
                double sum = 0.0;
                for (int i = 0; i < nSpk; ++i) { spkW[(size_t) i] = std::pow (std::max (1.0e-6, spkW[(size_t) i] * nSpk), kWeightExp); sum += spkW[(size_t) i]; }
                for (int i = 0; i < nSpk; ++i) spkW[(size_t) i] /= std::max (1.0e-9, sum);
            }
            needFour = nCh < 4;
            dirty = true;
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
            mode = std::clamp ((int) std::lround (v[pMode]), 0, 3);
            outKind = std::clamp ((int) std::lround (v[pOutput]), 0, 2);
            tOut = sk::dbToLin (v[pGain]);
            limiter.setCeiling (mode == 3 ? sk::dbToLin (v[pCeiling]) : sk::dbToLin (12.0));
            // the decoder's tilt: 0.333 (in-phase) .. 1 (basic); the default 37 % is max-rE (0.577)
            g1 = 1.0 / 3.0 + (2.0 / 3.0) * (v[pSharp] * 0.01);
            decodeNorm2d = 1.0 / std::sqrt (std::max (1.0, (double) nSpk) * (1.0 + 2.0 * g1 * g1));
            decodeNorm3d = binGain / std::sqrt (8.0 * (1.0 + 3.0 * g1 * g1));
            tick = 0;
        }

        //======================================================================
        // in: kit slots (L R C LFE Ls Rs Lsr Rsr); out: kit slots
        inline void processMulti (const double* in, int numIn, double* out)
        {
            if (! maskSet) setLayoutMask (numIn <= 1 ? 0x01 : numIn == 2 ? 0x03 : numIn <= 6 ? 0x3F : 0xFF, false);
            for (int i = 0; i < sk::MaxOut; ++i) out[i] = 0.0;
            if (--tick <= 0) { tick = kTick; control(); }

            double a[4] = { 0, 0, 0, 0 };   // W Y Z X
            bool pass = needFour;

            if (! pass)
            {
                if (mode == 0)   // Encode
                {
                    for (int i = 0; i < nSpk; ++i)
                    {
                        const double s = in[spkSlot[(size_t) i]], az = spkAz[(size_t) i];
                        a[0] += s; a[1] += s * std::sin (az); a[3] += s * std::cos (az);
                    }
                    if (layoutMask & 0x08) a[0] += 0.7071 * in[3];
                    rotate (a);
                }
                else if (mode == 1)   // Object
                {
                    double s = in[0];
                    // air: duller when far
                    airS = airC * airS + (1.0 - airC) * s;
                    s += airK * (airS - s);
                    for (int c = 0; c < 4; ++c) { gCur[(size_t) c] += (gTar[(size_t) c] - gCur[(size_t) c]) * 0.0025; a[c] = s * gCur[(size_t) c]; }
                    rotate (a);
                }
                else   // Rotate, Decode: the ambisonic channels come in on the first four channels of the track
                {
                    for (int c = 0; c < 4; ++c) a[c] = in[chSlot[(size_t) c]];
                    rotate (a);
                }
                meter (a);
            }

            double io[8] = {};   // by position in the track (not by slot)
            auto put = [&] (int slot, double x) { for (int c = 0; c < nCh; ++c) if (chSlot[(size_t) c] == slot) io[c] = x; };

            if (pass) { for (int c = 0; c < nCh; ++c) io[c] = in[chSlot[(size_t) c]]; }
            else if (mode != 3)
            {
                for (int c = 0; c < 4; ++c) io[c] = a[c];
            }
            else if (outKind == 0)   // speakers
            {
                for (int i = 0; i < nSpk; ++i)
                {
                    const double az = spkAz[(size_t) i];
                    put (spkSlot[(size_t) i], decodeNorm2d * (double) nSpk * spkW[(size_t) i] * (a[0] + 2.0 * g1 * (std::cos (az) * a[3] + std::sin (az) * a[1])));
                }
                if (layoutMask & 0x08) put (3, prm[pLfe] * 0.01 * lfeLp.process (a[0]));
            }
            else if (outKind == 1)   // binaural
            {
                double L = 0.0, R = 0.0;
                for (int k = 0; k < 8; ++k)
                {
                    const double ce = std::cos (cubeEl[k]);
                    const double u = std::cos (cubeAz[k]) * ce * a[3] + std::sin (cubeAz[k]) * ce * a[1] + std::sin (cubeEl[k]) * a[2];
                    bin[(size_t) k].process (a[0] + 3.0 * g1 * u, decodeNorm3d, L, R);
                }
                put (0, L); put (1, R);
            }
            else   // two virtual microphones, 110 degrees apart
            {
                const double th = 55.0 * sk::pi / 180.0, c = std::cos (th), s = std::sin (th);
                put (0, 0.5 * (a[0] + c * a[3] + s * a[1]));
                put (1, 0.5 * (a[0] + c * a[3] - s * a[1]));
            }

            outG += (tOut - outG) * (1.0 - cOut);
            for (int c = 0; c < nCh; ++c) io[c] *= outG;
            limiter.process (io, std::max (1, nCh));
            for (int c = 0; c < nCh; ++c) out[chSlot[(size_t) c]] = std::isfinite (io[c]) ? io[c] : 0.0;
        }

        void fillView (View& vw) const
        {
            vw.dirFront = (float) dirF; vw.dirLeft = (float) dirL; vw.dirUp = (float) dirU; vw.level = (float) lvl;
            vw.yaw = (float) (yawC * 180.0 / sk::pi); vw.pitch = (float) (pitchC * 180.0 / sk::pi); vw.roll = (float) (rollC * 180.0 / sk::pi);
            vw.needFour = needFour; vw.channels = nCh; vw.mode = mode;
        }

        int channelCount() const { return nCh; }
        // the level a point source should have at each ear when it is in front (calibrated by the offline test)
        void setBinGain (double g) { binGain = g; dirty = true; }

    private:
#ifndef ORB_WEXP
#define ORB_WEXP 0.0
#endif
        static constexpr double kWeightExp = ORB_WEXP;
        static constexpr int kTick = 16;

        void control()
        {
            const double dt = (double) kTick / sr;
            // the turn, smoothed
            spinPh += prm[pSpin] / 60.0 * sk::twoPi * dt;
            if (spinPh > sk::twoPi) spinPh -= sk::twoPi; else if (spinPh < -sk::twoPi) spinPh += sk::twoPi;
            const double yawT = -(prm[pYaw] * sk::pi / 180.0 + spinPh), pitT = -(double) prm[pPitch] * sk::pi / 180.0, rolT = -(double) prm[pRoll] * sk::pi / 180.0;
            auto approach = [] (double& c, double t, double k) { double d = t - c; while (d > sk::pi) d -= sk::twoPi; while (d < -sk::pi) d += sk::twoPi; c += d * k; };
            const double k = matReady ? 0.06 : 1.0;
            approach (yawC, yawT, k); pitchC += (pitT - pitchC) * k; rollC += (rolT - rollC) * k;
            matReady = true;
            const double cy = std::cos (yawC), sy = std::sin (yawC), cp = std::cos (pitchC), sp = std::sin (pitchC), cr = std::cos (rollC), sr_ = std::sin (rollC);
            // R = Rz(yaw) * Ry(pitch) * Rx(roll), acting on (x front, y left, z up)
            m[0][0] = cy * cp; m[0][1] = cy * sp * sr_ - sy * cr; m[0][2] = cy * sp * cr + sy * sr_;
            m[1][0] = sy * cp; m[1][1] = sy * sp * sr_ + cy * cr; m[1][2] = sy * sp * cr - cy * sr_;
            m[2][0] = -sp;     m[2][1] = cp * sr_;                m[2][2] = cp * cr;

            // the object's place
            const double az = -(double) prm[pAzimuth] * sk::pi / 180.0, el = (double) prm[pElevation] * sk::pi / 180.0;   // az: ambisonic (+ = left)
            const double d = std::max (0.5, (double) prm[pDistance]), size = prm[pSize] * 0.01;
            const double dg = std::min (2.0, 1.0 / d), g1o = 1.0 - size;
            gTar[0] = dg;
            gTar[1] = dg * g1o * std::cos (el) * std::sin (az);   // Y
            gTar[2] = dg * g1o * std::sin (el);                   // Z
            gTar[3] = dg * g1o * std::cos (el) * std::cos (az);   // X
            if (! gotGains) { for (int c = 0; c < 4; ++c) gCur[(size_t) c] = gTar[(size_t) c]; gotGains = true; }
            airC = sk::lpCoef (sk::clampd (sk::airCutoff (d), 400.0, 0.45 * sr), sr);
            airK = sk::clampd ((d - 2.0) / 6.0, 0.0, 1.0);
        }

        // turn X Y Z (a = W Y Z X)
        inline void rotate (double* a) const
        {
            const double x = a[3], y = a[1], z = a[2];
            a[3] = m[0][0] * x + m[0][1] * y + m[0][2] * z;
            a[1] = m[1][0] * x + m[1][1] * y + m[1][2] * z;
            a[2] = m[2][0] * x + m[2][1] * y + m[2][2] * z;
        }

        // where it comes from: the intensity vector over about 100 ms
        inline void meter (const double* a)
        {
            const double k = 1.0 - std::exp (-1.0 / (0.1 * sr));
            sWW += k * (a[0] * a[0] - sWW); sWX += k * (a[0] * a[3] - sWX); sWY += k * (a[0] * a[1] - sWY); sWZ += k * (a[0] * a[2] - sWZ);
            if (++metN >= 256)
            {
                metN = 0;
                const double den = std::max (sWW, 1.0e-12);
                dirF = std::clamp (sWX / den, -1.5, 1.5); dirL = std::clamp (sWY / den, -1.5, 1.5); dirU = std::clamp (sWZ / den, -1.5, 1.5);
                lvl = std::sqrt (sWW);
            }
        }

        double sr = 48000.0;
        float prm[kNumParams] = {};
        std::array<float, kNumParams> last {};
        bool dirty = true, maskSet = false, needFour = false, matReady = false, gotGains = false;
        int mode = 0, outKind = 1, layoutMask = 0, nCh = 0, nSpk = 0, tick = 0, metN = 0;
        std::array<int, 8> chSlot {}, spkSlot {};
        std::array<double, 8> spkAz {}, spkW {};
        sk::Limiter limiter;
        Biquad lfeLp;
        std::array<sk::BinObj, 8> bin;
        std::array<double, 8> cubeAz {}, cubeEl {};
        double g1 = 0.577, decodeNorm2d = 0.5, decodeNorm3d = 0.2, binGain = 0.42;
        double tOut = 1.0, outG = 1.0, cOut = 0.99;
        double yawC = 0, pitchC = 0, rollC = 0, spinPh = 0;
        double m[3][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
        std::array<double, 4> gCur {}, gTar { 1, 0, 0, 0 };
        double airS = 0, airC = 0, airK = 0;
        double sWW = 0, sWX = 0, sWY = 0, sWZ = 0, dirF = 0, dirL = 0, dirU = 0, lvl = 0;

    };
}
