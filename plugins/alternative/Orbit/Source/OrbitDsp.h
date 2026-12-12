#pragma once

// Orbit DSP (plain C++): first-order ambisonics (AmbiX: ACN order W Y Z X, SN3D) for a track with four or more channels.
//
//   Encode  - the speaker channels (L R C Ls Rs Lsr Rsr; the LFE goes into W only, at -3 dB) placed at their angles by the layout
//             (quad 45 / 135 degrees, 5.x 30 / 110, 7.1 30 / 90 / 150) become W Y Z X in the first four channels. No normalising: a
//             point source is W = s, so a round trip Encode -> Decode (Speakers) keeps the level of uncorrelated channels.
//   Object  - the first channel as one source at Azimuth (+ = right, 0 = front), Elevation, Distance (inverse distance, air above
//             a few metres) and Size (the first-order channels are turned down and W raised so that the power stays the same
//             through a max-rE decoder; 100 % = omni).
//   Rotate  - the scene turned by Yaw, Pitch, Roll and Spin (a rotation of X Y Z; W is untouched), in every mode.
//   Decode  - Speakers: on the horizontal plane (height is dropped), a decoder per layout: AllRAD (a regular ring of 360 virtual
//             speakers, each panned onto its two real neighbours) made energy-preserving (its columns orthonormalised), so a point
//             source has the same power from every direction; 5.x and 7.x use tables optimised offline instead (5.x: level within
//             0.3 dB, direction within about 19 degrees; 7.x: 0.03 dB, 1.6 degrees, the centre carries the front). Sharpness weights the first-order part (2D: in-phase 0.5
//             at 0 %, max-rE 0.707 at 37 %, basic 1 at 100 %). LFE from the low-passed W. Binaural: eight virtual speakers on a cube
//             through the kit's BinObj head model (3D weights: 1/3 .. 1, max-rE 0.577 at 37 %); Stereo: two virtual microphones.
//             Level-matched so that a point source keeps its power.
//   Channels are written by the kit slot of the host's channel (L R C LFE Ls Rs Lsr Rsr; `setLayoutMask`): channel k of the track
//   (the k-th set bit) carries ambisonic channel k. A track with fewer than four channels passes through (`needFour`).
//   Latency: the limiter's 1.5 ms, in every mode; it limits only in Decode (on four or more channels). No allocation in process().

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
            buildDecoder();
            needFour = nCh < 4;
            dirty = true;
            applyCeiling();
            updateNorm();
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
            applyCeiling();
            // the decoder's tilt for the binaural cube (3D): 0.333 (in-phase) .. 1 (basic); the default 37 % is max-rE (0.577)
            const double sh = sk::clampd (v[pSharp] * 0.01, 0.0, 1.0);
            g1 = 1.0 / 3.0 + (2.0 / 3.0) * sh;
            decodeNorm3d = binGain / std::sqrt (8.0 * (1.0 + 3.0 * g1 * g1));
            // the speakers (2D): 0.5 (in-phase) .. 0.707 (max-rE, at 37 %) .. 1 (basic)
            g2 = sh <= 0.37 ? 0.5 + (std::sqrt (0.5) - 0.5) * sh / 0.37 : std::sqrt (0.5) + (1.0 - std::sqrt (0.5)) * (sh - 0.37) / 0.63;
            updateNorm();
            tick = 0;
        }

        //======================================================================
        // in: kit slots (L R C LFE Ls Rs Lsr Rsr); out: kit slots
        inline void processMulti (const double* in, int numIn, double* out)
        {
            if (! maskSet) setLayoutMask (numIn <= 1 ? 0x01 : numIn == 2 ? 0x03 : numIn <= 6 ? 0x3F : 0xFF, false);
            for (int i = 0; i < sk::MaxOut; ++i) out[i] = 0.0;
            if (--tick <= 0) { tick = kTick; control(); }
            {
                // the turn, moved on every sample: from the matrix of the last tick to this tick's, across the 16 samples
                const double t = (double) (kTick - tick + 1) / (double) kTick;
                for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) m[r][c] = mFrom[r][c] + (mTo[r][c] - mFrom[r][c]) * t;
            }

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
                    const auto& d = dec[(size_t) i];
                    put (spkSlot[(size_t) i], decodeNorm2d * (d[0] * a[0] + g2 * (d[1] * a[3] + d[2] * a[1])));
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
        static constexpr int kTick = 16;
        static constexpr double kTurnTau = 0.0054;   // the turn's glide (s): 90 % of a jump in about 12 ms at any sample rate

        // Limits only in Decode on a track with four or more channels; otherwise the limiter is a plain delay (its latency stays).
        void applyCeiling()
        {
            limiter.setCeiling (mode == 3 && ! needFour ? sk::dbToLin (prm[pCeiling]) : 1.0e12);
        }

        // the mean power of a point source round the circle, sum d0^2 + g^2 / 2 sum (dx^2 + dy^2), made 1
        void updateNorm()
        {
            double e0 = 0.0, e1 = 0.0;
            for (int i = 0; i < nSpk; ++i) { const auto& d = dec[(size_t) i]; e0 += d[0] * d[0]; e1 += d[1] * d[1] + d[2] * d[2]; }
            decodeNorm2d = 1.0 / std::sqrt (std::max (1.0e-9, e0 + 0.5 * g2 * g2 * e1));
        }

        // The Speakers decoder for this layout: dec[i] = { W, X, Y } gains of speaker i before the Sharpness weight on X and Y.
        void buildDecoder()
        {
            const int n = nSpk;
            if (n <= 0) return;
            // AllRAD: a regular ring of virtual speakers, sampled (W + 2 X cos + 2 Y sin) / Nv, each panned (power-normalised) onto the
            // pair of real speakers either side of it
            std::array<int, 8> ord {}; for (int i = 0; i < n; ++i) ord[(size_t) i] = i;
            std::sort (ord.begin(), ord.begin() + n, [this] (int a, int b) { return spkAz[(size_t) a] < spkAz[(size_t) b]; });
            double E[8][3] = {};
            constexpr int Nv = 360;
            for (int j = 0; j < Nv; ++j)
            {
                const double p = sk::twoPi * j / Nv, cp = std::cos (p), sp = std::sin (p);
                double gv[8] = {};
                if (n == 1) gv[0] = 1.0;
                else
                    for (int k = 0; k < n; ++k)
                    {
                        const int i0 = ord[(size_t) k], i1 = ord[(size_t) ((k + 1) % n)];
                        const double a0 = spkAz[(size_t) i0], a1 = spkAz[(size_t) i1];
                        double gap = a1 - a0, dp = p - a0;
                        while (gap <= 0.0) gap += sk::twoPi;
                        while (dp < 0.0) dp += sk::twoPi;
                        while (dp >= sk::twoPi) dp -= sk::twoPi;
                        if (dp > gap + 1.0e-12) continue;
                        double x0 = 0.0, x1 = 0.0;
                        const double det = std::cos (a0) * std::sin (a1) - std::sin (a0) * std::cos (a1);
                        if (std::abs (det) > 1.0e-6)
                        {
                            x0 = std::max (0.0, (cp * std::sin (a1) - sp * std::cos (a1)) / det);
                            x1 = std::max (0.0, (std::cos (a0) * sp - std::sin (a0) * cp) / det);
                        }
                        if (x0 + x1 <= 1.0e-9) { if (dp < 0.5 * gap) x0 = 1.0; else x1 = 1.0; }   // a gap of 180 degrees or more
                        const double nn = std::sqrt (x0 * x0 + x1 * x1);
                        gv[i0] = x0 / nn; gv[i1] = x1 / nn;
                        break;
                    }
                for (int i = 0; i < n; ++i) { E[i][0] += gv[i] / Nv; E[i][1] += gv[i] * 2.0 * cp / Nv; E[i][2] += gv[i] * 2.0 * sp / Nv; }
            }
            // energy-preserving: Q = E (E^T E)^-1/2 has orthonormal columns, so every direction gets the same power
            double M[3][3] = {};
            for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) for (int i = 0; i < n; ++i) M[r][c] += E[i][r] * E[i][c];
            double V[3][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
            for (int sweep = 0; sweep < 30; ++sweep)   // Jacobi: M = V diag V^T
            {
                const double off = M[0][1] * M[0][1] + M[0][2] * M[0][2] + M[1][2] * M[1][2];
                if (off < 1.0e-30) break;
                for (int p = 0; p < 2; ++p)
                    for (int q = p + 1; q < 3; ++q)
                    {
                        if (std::abs (M[p][q]) < 1.0e-300) continue;
                        const double th = 0.5 * std::atan2 (2.0 * M[p][q], M[q][q] - M[p][p]), c = std::cos (th), s = std::sin (th);
                        for (int k = 0; k < 3; ++k) { const double mp = M[k][p], mq = M[k][q]; M[k][p] = c * mp - s * mq; M[k][q] = s * mp + c * mq; }
                        for (int k = 0; k < 3; ++k) { const double mp = M[p][k], mq = M[q][k]; M[p][k] = c * mp - s * mq; M[q][k] = s * mp + c * mq; }
                        for (int k = 0; k < 3; ++k) { const double vp = V[k][p], vq = V[k][q]; V[k][p] = c * vp - s * vq; V[k][q] = s * vp + c * vq; }
                    }
            }
            const double lmin = std::min ({ M[0][0], M[1][1], M[2][2] }), lmax = std::max ({ M[0][0], M[1][1], M[2][2] });
            if (n >= 3 && lmin > 1.0e-9 * lmax)
            {
                double S[3][3] = {};   // (E^T E)^-1/2
                for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) for (int k = 0; k < 3; ++k) S[r][c] += V[r][k] * V[c][k] / std::sqrt (M[k][k]);
                for (int i = 0; i < n; ++i)
                {
                    double q[3] = {};
                    for (int c = 0; c < 3; ++c) for (int k = 0; k < 3; ++k) q[c] += E[i][k] * S[k][c];
                    dec[(size_t) i] = { q[0], std::sqrt (2.0) * q[1], std::sqrt (2.0) * q[2] };   // a regular ring gives (W + 2 g (X cos + Y sin)) / sqrt N
                }
            }
            else
                for (int i = 0; i < n; ++i) dec[(size_t) i] = { 1.0, 2.0 * std::cos (spkAz[(size_t) i]), 2.0 * std::sin (spkAz[(size_t) i]) };   // a plain sampling decoder

            // 5.0 / 5.1 and 7.0 / 7.1: tables optimised offline (level, direction of the energy vector, spread, each speaker loudest for a
            // source at its own angle). 5.x: energy-preserving AllRAD still pulls a source 31 degrees, this table keeps a point source within
            // 0.3 dB and its direction within about 19 degrees at max-rE (a fully spread sound, Size 100 %, comes out 1.8 dB louder);
            // 7.x: within 0.03 dB and 1.6 degrees, and the centre carries a source in front (energy-preserving AllRAD gives it to L and R)
            const bool std5 = n == 5 && spkSlot[0] == 0 && spkSlot[1] == 1 && spkSlot[2] == 2 && spkSlot[3] == 4 && spkSlot[4] == 5
                              && std::abs (spkAz[3] - 110.0 * sk::pi / 180.0) < 1.0e-6;
            const bool std7 = n == 7 && spkSlot[0] == 0 && spkSlot[1] == 1 && spkSlot[2] == 2 && spkSlot[3] == 4 && spkSlot[4] == 5 && spkSlot[5] == 6 && spkSlot[6] == 7
                              && std::abs (spkAz[3] - 90.0 * sk::pi / 180.0) < 1.0e-6;
            static constexpr double t5[5][3] = { { 0.2710522, 0.3491288,  0.2464018 },    // L   (W, X, Y)
                                                 { 0.2710522, 0.3491288, -0.2464018 },    // R
                                                 { 0.2671391, 0.3701820,  0.0       },    // C
                                                 { 0.5167865, -0.2825282, 0.3788011 },    // Ls
                                                 { 0.5167865, -0.2825282, -0.3788011 } }; // Rs
            static constexpr double t7[7][3] = { { 0.2318059, 0.3427649,  0.3329662 },    // L
                                                 { 0.2318059, 0.3427649, -0.3329662 },    // R
                                                 { 0.2105597, 0.4715234,  0.0       },    // C
                                                 { 0.2962419, 0.0576712,  0.5237043 },    // Ls (90)
                                                 { 0.2962419, 0.0576712, -0.5237043 },    // Rs
                                                 { 0.2940835, -0.4972870, 0.3173824 },    // Lsr (150)
                                                 { 0.2940835, -0.4972870, -0.3173824 } }; // Rsr
            if (std5) for (int i = 0; i < 5; ++i) dec[(size_t) i] = { t5[i][0], t5[i][1], t5[i][2] };
            if (std7) for (int i = 0; i < 7; ++i) dec[(size_t) i] = { t7[i][0], t7[i][1], t7[i][2] };
        }

        void control()
        {
            const double dt = (double) kTick / sr;
            // the turn, smoothed
            spinPh += prm[pSpin] / 60.0 * sk::twoPi * dt;
            if (spinPh > sk::twoPi) spinPh -= sk::twoPi; else if (spinPh < -sk::twoPi) spinPh += sk::twoPi;
            const double yawT = -(prm[pYaw] * sk::pi / 180.0 + spinPh), pitT = -(double) prm[pPitch] * sk::pi / 180.0, rolT = -(double) prm[pRoll] * sk::pi / 180.0;
            auto approach = [] (double& c, double t, double k) { double d = t - c; while (d > sk::pi) d -= sk::twoPi; while (d < -sk::pi) d += sk::twoPi; c += d * k; };
            const double k = matReady ? 1.0 - std::exp (-dt / kTurnTau) : 1.0;
            approach (yawC, yawT, k); pitchC += (pitT - pitchC) * k; rollC += (rolT - rollC) * k;
            const bool first = ! matReady;
            matReady = true;
            for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) mFrom[r][c] = m[r][c];
            const double cy = std::cos (yawC), sy = std::sin (yawC), cp = std::cos (pitchC), sp = std::sin (pitchC), cr = std::cos (rollC), sr_ = std::sin (rollC);
            // R = Rz(yaw) * Ry(pitch) * Rx(roll), acting on (x front, y left, z up)
            mTo[0][0] = cy * cp; mTo[0][1] = cy * sp * sr_ - sy * cr; mTo[0][2] = cy * sp * cr + sy * sr_;
            mTo[1][0] = sy * cp; mTo[1][1] = sy * sp * sr_ + cy * cr; mTo[1][2] = sy * sp * cr - cy * sr_;
            mTo[2][0] = -sp;     mTo[2][1] = cp * sr_;                mTo[2][2] = cp * cr;
            if (first) for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) mFrom[r][c] = mTo[r][c];

            // the object's place
            const double az = -(double) prm[pAzimuth] * sk::pi / 180.0, el = (double) prm[pElevation] * sk::pi / 180.0;   // az: ambisonic (+ = left)
            const double d = std::max (0.5, (double) prm[pDistance]), size = prm[pSize] * 0.01;
            const double dg = std::min (2.0, 1.0 / d), g1o = 1.0 - size;
            gTar[0] = dg * std::sqrt (2.0 - g1o * g1o);   // W + first order keep W^2 + |XYZ|^2 = 2: the power through a max-rE decoder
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
        std::array<double, 8> spkAz {};
        std::array<std::array<double, 3>, 8> dec {};
        sk::Limiter limiter;
        Biquad lfeLp;
        std::array<sk::BinObj, 8> bin;
        std::array<double, 8> cubeAz {}, cubeEl {};
        double g1 = 0.577, g2 = 0.707, decodeNorm2d = 0.5, decodeNorm3d = 0.2, binGain = 0.42;
        double tOut = 1.0, outG = 1.0, cOut = 0.99;
        double yawC = 0, pitchC = 0, rollC = 0, spinPh = 0;
        double m[3][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } }, mFrom[3][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } }, mTo[3][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
        std::array<double, 4> gCur {}, gTar { 1, 0, 0, 0 };
        double airS = 0, airC = 0, airK = 0;
        double sWW = 0, sWX = 0, sWY = 0, sWZ = 0, dirF = 0, dirL = 0, dirU = 0, lvl = 0;

    };
}
