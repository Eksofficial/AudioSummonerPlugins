#pragma once

// Vane DSP (plain C++, no JUCE): a surround filter. One Meridian (SkMeridian.h: OTA, Ladder, Comb, Formant; LP, HP, BP, Notch) on every channel of
// the track. Each channel's cutoff is the Cutoff times two to the power of its offset, in octaves:
//   offset = the speaker's own  +  Front/Back x (-cos a) / 2  +  Left/Right x (sin a) / 2  +  Orbit x cos (a - phase)
// where a is the speaker's angle from the front (clockwise) and the phase of the Orbit turns round the room (free in rpm, or with the song: one turn
// in 1, 2, 4 or 8 bars). The LFE is left alone unless "Filter the LFE" is on. Mix is dry to filtered. Output, then a look-ahead limiter on each pair
// of channels (1.5 ms: the plugin's latency).
// Headphone Preview folds the speakers to a stereo headphone mix (a simple head: the far ear hears the sound later (up to 0.66 ms), duller and quieter, a rear
// source is duller in both ears) in the output's first two slots. Your sound (a file, or ARM INPUT) can be passed through the Orbit offline (the editor's
// export): setOrbitPhase sets the Orbit's angle by hand so a render can make an exact number of turns.
// processMulti: in = 8 slots (L R C LFE Ls Rs Lsr Rsr), numIn = 1, 2, 6 or 8; out = the same slots.

#include "SkCapture.h"
#include "SkDsp.h"
#include "SkMeridian.h"
#include "SkPlace.h"
#include "SkSpatial.h"
#include "VaneParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace vne
{
    // a simple head: each speaker reaches the two ears with a delay, a level and a low-pass that depend on its angle
    class Binaural
    {
    public:
        void prepare (double sampleRate) { sr = sampleRate; reset(); }
        void reset() { for (auto& s : sp) { std::fill (std::begin (s.ring[0]), std::end (s.ring[0]), 0.0); std::fill (std::begin (s.ring[1]), std::end (s.ring[1]), 0.0); s.lp[0] = s.lp[1] = s.rr[0] = s.rr[1] = 0.0; } pos = 0; }
        // x: the eight speaker samples; slots: how many are in use (for the angles); the ears come back in l and r
        void process (const double* x, int slots, double& l, double& r)
        {
            pos = (pos + 1) & 255; l = r = 0.0;
            const int n = slots >= 8 ? 8 : (slots >= 6 ? 6 : std::max (1, std::min (2, slots)));
            for (int k = 0; k < n; ++k)
            {
                Spk& s = sp[(size_t) k];
                s.ring[0][pos] = s.ring[1][pos] = x[k];
                const double a = k == 3 ? 0.0 : angle (k, n), sn = std::sin (a), cs = std::cos (a), lat = std::abs (std::asin (std::clamp (sn, -1.0, 1.0)));
                const double itd = sr * 0.0875 / 343.0 * (lat + std::sin (lat));             // samples: the far ear is later
                const double lagL = sn > 0.0 ? itd : 0.0, lagR = sn < 0.0 ? itd : 0.0;
                for (int e = 0; e < 2; ++e)
                {
                    const double lag = e == 0 ? lagL : lagR, far = (e == 0 ? sn > 0.0 : sn < 0.0) ? std::abs (sn) : 0.0;
                    double d = s.ring[e][(pos - (int) lag) & 255] * (1.0 - (lag - (int) lag)) + s.ring[e][(pos - (int) lag - 1) & 255] * (lag - (int) lag);
                    const double fc = 16000.0 - 13500.0 * far, c = 1.0 - std::exp (-6.283185307179586 * fc / sr);
                    s.lp[e] += (d - s.lp[e]) * c; d = s.lp[e];
                    const double rear = cs < 0.0 ? -cs * 0.6 : 0.0, cr = 1.0 - std::exp (-6.283185307179586 * 6500.0 / sr);       // behind: duller
                    s.rr[e] += (d - s.rr[e]) * cr; d += rear * (s.rr[e] - d);
                    d *= 1.0 - 0.35 * far - 0.1 * rear;
                    (e == 0 ? l : r) += d;
                }
            }
            l *= 0.75; r *= 0.75;
        }
    private:
        static double angle (int slot, int n)
        {
            static const double deg[8] = { -30.0, 30.0, 0.0, 0.0, -110.0, 110.0, -150.0, 150.0 };
            double d = deg[slot]; if (n >= 8 && (slot == 4 || slot == 5)) d = slot == 4 ? -90.0 : 90.0; if (n == 1) d = 0.0;
            return d * 3.14159265358979323846 / 180.0;
        }
        struct Spk { double ring[2][256] = {};          // 1.18.0: 256 (was 64): the far ear's delay is 126 samples at 192 kHz
                     double lp[2] = {}, rr[2] = {}; };
        double sr = 48000.0; std::array<Spk, 8> sp; int pos = 0;
    };

    class Dsp
    {
    public:
        enum Command { cmdNone = 0 };
        static constexpr int SLOTS = 1;
        static constexpr double kMaxSeconds = 10.0;
        static constexpr double kFlyMaxSec = 5.6;            // the longest fly-by delay: (60 m / cos 85 - 60 m) / 343 m/s x Doppler 300 % is about 5.5 s
        struct View
        {
            std::array<float, 8> level {}, cutHz {};            // the peak of each slot (0..1) and the cutoff it has now
            float orbit = 0.0f;                                // the Orbit's phase, radians
            float spot = 0.0f;                                 // the angle of the bright spot on its path, radians from the front, clockwise (Circle: the phase itself)
            int slots = 2;                                      // how many channels are in use
            bool rears = false;                                 // 7.1 (side and rear pairs) rather than 5.1
            float inLevel = 0.0f, outLevel = 0.0f, env = 0.0f;
            bool anySolo = false;
            bool armed = false, recording = false; int captures = 0, memVersion = 0;
            std::array<float, 8> occW {}, flyK {};              // how much the wall covers each speaker now (0..1), and how much of the flying source each speaker gets
            float occNow = 0.0f, occCut = 20000.0f;             // the wall's strength now, and the cutoff behind it
            float flyPos = 0.0f, flyAngle = 0.0f, flyDist = 8.0f, flyGain = 1.0f, flyRatio = 1.0f, flyOn = 0.0f, flyTimeNow = 0.0f;   // where the source is, its angle, distance (m), level, pitch ratio, whether it flies
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            for (auto& f : filt) f.prepare (sr);
            for (auto& f : filtOld) f.prepare (sr);                                       // its delay lines too: the first change of Filter allocated them on the audio thread
            cap = (int) (kMaxSeconds * sr); mAudio.assign ((size_t) (SLOTS * cap), 0.0f); mMeta.assign ((size_t) (SLOTS * 3), 0.0f); capture.prepare (sr, 6.0); bin.prepare (sr);
            for (auto* l : { &lim[0], &lim[1], &lim[2], &lim[3] }) { l->prepare (sr, 1.5, 80.0, true); } pvLim.prepare (sr, 1.5, 80.0, true);
            for (int i = 0; i < kNumParams; ++i) pv[(size_t) i] = kParams[i].def;
            // 1.21.0: big enough for the longest delay the settings allow (Closest 60 m, Reach 85, Doppler 300 %: about 5.5 s); it was 2 s, so far flights were clamped
            flyBuf.assign ((size_t) (kFlyMaxSec * sr) + 8, 0.0f); flyBufLfe.assign (flyBuf.size(), 0.0f); flyW = 0;
            cached = false; gSnap = false; randK = at48 (0.002); flyFadeK = at48 (0.0008); spreadUp = at48 (0.0007); spreadDn = at48 (0.0005); peakK = 1.0 - at48 (0.0003); smK = 1.0 - sk::timeCoef (0.010, sr); soloK = 1.0 - std::exp (-1.0 / (0.005 * sr)); for (double& o : occAt) o = -1.0;
            reset();
        }
        void reset()
        {
            for (auto& f : filt) f.reset();
            for (auto& f : filtOld) f.reset();
            for (auto& l : lim) l.reset();
            pvLim.reset(); pvWarm = 0; snapped = false; flyInit = false; mixS = mix; outS = outG; rng = sk::Rng(); randT = randTgt = randAng = 0.0; envNow = folLevel = inPk = outPk = 0.0; sinceT = 0.0;   // a reset gives the same render again (the Random path, the follower)
            for (auto& v : peak) v = 0.0;
            tick = 0; phase = 0.0; capture.reset(); bin.reset();
            quietRun = 0; spreadG = 0.0; std::fill (flyBuf.begin(), flyBuf.end(), 0.0f); std::fill (flyBufLfe.begin(), flyBufLfe.end(), 0.0f); flyW = 0; surroundSeen = false; soloInit = false; pvG = preview ? 1.0 : 0.0; xfLeft = 0; flyPosS = flyPosS1 = flyPosP; flyPosInit = false; flyGainInit = false; flyRestartReq = false; flyXf = 0; flyGnStep = 0.0; for (auto& g : flyGainStep) g = 0.0; flyT = 0.0; flyRun = false; flyG = 0.0; flyLp = 0.0; flyDly = flyDlyT = flyDlyStep = 0.0; for (auto& o : occLp) o = 0.0; for (auto& o : occLp2) o = 0.0; for (auto& o : occS) o = 0.0; occNowS = 0.0;
        }
        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode, double) {}
        void command (int c) { if (c == 0) capture.toggle(); if (c == 1) flyRestartReq = true; }   // 1.21.1: FIRE starts the flight at the next update, crossfading from where the last one was (it jumped)
        // your sound (saved with the session) and the offline pass
        int memSlots() const { return SLOTS; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool b) { captureAllowed = b; }
        void memorySwapped()
        {
            if ((int) mAudio.size() < SLOTS * cap || (int) mMeta.size() < SLOTS * 3) { mAudio.assign ((size_t) (SLOTS * cap), 0.0f); mMeta.assign ((size_t) (SLOTS * 3), 0.0f); }
            ++memVersion;
        }
        void setOrbitPhase (double ph, bool on) { extPhase = on; phaseExt = ph; }
        void setTransport (double bpm_, double ppq_, bool playing_) { bpm = bpm_ > 1.0 && bpm_ < 1000.0 ? bpm_ : 120.0; ppq = std::isfinite (ppq_) ? ppq_ : 0.0; playing = playing_; sinceT = 0.0; }
        int getLatencySamples() const { return lim[0].latency(); }
        int maxLatencySamples() const { return getLatencySamples(); }

        void setParams (const float* v)
        {
            if (cached && std::memcmp (v, last, sizeof last) == 0) return;
            std::memcpy (last, v, sizeof last); cached = true;
            kind = std::clamp ((int) (v[pKind] + 0.5f), 0, 3); mode = std::clamp ((int) (v[pMode] + 0.5f), 0, 3);
            cut = v[pCut]; reso = v[pReso] * 0.01; drive = v[pDrive] * 0.01; phaseAmt = v[pPhase] * 0.01;
            fb = v[pFrontBack]; lr = v[pLeftRight]; orbit = v[pOrbit]; rate = v[pRate]; sync = v[pSync] > 0.5f; div = std::clamp ((int) (v[pDiv] + 0.5f), 0, 3);
            lfeOn = v[pLfe] > 0.5f; hold = v[pOrbHold] > 0.5f; holdAng = v[pOrbAngle] * 0.017453292519943295;
            for (int k = 0; k < 8; ++k) own[k] = v[pS0 + k];
            mix = v[pMix] * 0.01; outG = sk::dbToLin (v[pOutput]);
            if (! gSnap || ! snapped) { mixS = mix; outS = outG; gSnap = true; }
            path = std::clamp ((int) (v[pPath] + 0.5f), 0, 3); phaseSpread = v[pPhaseSpread] * 0.01; smoothMs = v[pSmooth]; resoFB = v[pResoFB] * 0.01; linkPairs = v[pLinkPairs] > 0.5f; lfeFollow = v[pLfeFollow] > 0.5f; lfeMute = v[pLfeMute] > 0.5f; stereoFirst = v[pStereo] > 0.5f; preview = v[pPreview] > 0.5f;
            folAmt = v[pFolAmt]; folAtk = sk::timeCoef (v[pFolAtk] * 0.001, sr); folRel = sk::timeCoef (v[pFolRel] * 0.001, sr); folWho = std::clamp ((int) (v[pFolWho] + 0.5f), 0, 2);
            soloMask = 0; for (int k = 0; k < 8; ++k) if (v[pSolo0 + k] > 0.5f) soloMask |= 1 << k;
            for (auto& l : lim) l.setCeiling (sk::dbToLin (v[pCeiling]));
            pvLim.setCeiling (sk::dbToLin (v[pCeiling]));
            occAmt = v[pOcc] * 0.01; occSide = v[pOccSide]; occWidth = v[pOccWidth]; occLeak = v[pOccLeak] * 0.01;
            flyOnP = v[pFly] > 0.5f; flyAuto = v[pFlyAuto] > 0.5f; if (flyRun && v[pFlyTime] != flyTime) flyT *= v[pFlyTime] / flyTime;    // a new Time during a flight goes on from the same place on the path (it jumped)
            flyTime = v[pFlyTime]; flyPosP = v[pFlyPos] * 0.01; flyAxis = v[pFlyAxis]; flyReach = v[pFlyReach]; flyDist = v[pFlyDist]; flyDopp = v[pFlyDopp] * 0.01; flyLoop = v[pFlyLoop] > 0.5f;
        }
        // for the offline export: the flight by hand (position 0..1 on the path, on or off)
        void setFlyPosition (double p, bool on) { extFly = on; extFlyPos = p; }

        void fillView (View& v) const
        {
            for (int k = 0; k < 8; ++k) { v.level[(size_t) k] = (float) std::min (1.0, peak[(size_t) k]); v.cutHz[(size_t) k] = (float) curHz[k]; }
            v.orbit = (float) std::fmod (phase, 6.283185307179586); v.spot = path == 2 && ! (hold && ! extPhase) ? (float) (1.2 * std::sin (phase)) : (path == 3 ? (float) randAng : v.orbit); v.slots = slotsUsed; v.rears = slotsUsed >= 8;
            v.armed = capture.armed; v.recording = capture.recording; v.captures = capture.captures; v.memVersion = memVersion;
            for (int k = 0; k < 8; ++k) v.occW[(size_t) k] = (float) occWt[k];
            for (int k = 0; k < 8; ++k) v.flyK[(size_t) k] = (float) (flyGains[k] * flyG);
            v.occNow = (float) occNowS; v.occCut = (float) occCutHz;
            v.flyPos = (float) flyPosNow; v.flyAngle = (float) flyAng; v.flyDist = (float) flyR; v.flyGain = (float) flyGn; v.flyRatio = (float) flyRatioNow; v.flyOn = (float) flyG; v.flyTimeNow = (float) flyT;
            v.inLevel = (float) std::min (1.0, inPk); v.outLevel = (float) std::min (1.0, outPk); v.env = (float) folLevel; v.anySolo = soloMask != 0;
        }

        // the angle of a slot from the front, clockwise, in radians
        static double angleOf (int slot, int slots)
        {
            static const double deg[8] = { -30.0, 30.0, 0.0, 0.0, -110.0, 110.0, -150.0, 150.0 };
            double d = deg[slot];
            if (slots >= 8 && (slot == 4 || slot == 5)) d = slot == 4 ? -90.0 : 90.0;     // 7.1: the side pair sits at 90
            if (slots == 1) d = 0.0;
            return d * 3.14159265358979323846 / 180.0;
        }
        // the octave offset of a slot now (for the window too)
        double offsetOf (int slot, int slots, double ph) const
        {
            if (stereoFirst && slot != 3) return slot == 2 ? 0.5 * (sideOffset (0, slot, ph) + sideOffset (1, slot, ph)) : sideOffset (slot & 1, slot, ph);
            const double a = angleOf (slot, slots);
            double ow = own[slot];
            if (linkPairs && slot != 2 && slot != 3) { const int mate = slot ^ 1; if (mate < slots) ow = 0.5 * (own[slot] + own[mate]); }
            if (slot == 3 && lfeFollow) { double t = 0.0; int c = 0; for (int k = 0; k < slots; ++k) if (k != 3) { t += own[k] + fb * (-std::cos (angleOf (k, slots))) * 0.5 + lr * std::sin (angleOf (k, slots)) * 0.5; ++c; } ow = c ? t / c : 0.0; return ow; }
            const double orb = orbAt (a, ph);
            double fol = 0.0;
            if (folAmt != 0.0 && (folWho == 0 || (folWho == 1 && slot >= 4) || (folWho == 2 && (slot < 4)))) fol = folAmt * folLevel;
            return ow + fb * (-std::cos (a)) * 0.5 + lr * std::sin (a) * 0.5 + orbit * orb + fol;
        }

        // the Orbit's bright spot at an angle a, for the phase ph
        double orbAt (double a, double ph) const
        {
            const double p = ph + phaseSpread * a;
            switch (path)
            {
                case 1:  return std::cos (2.0 * (a - p));                                             // a figure 8: two bright spots opposite each other
                case 2:  if (hold && ! extPhase) return std::cos (a - p);                              // held: the spot stands at the Orbit Angle (180, behind, lit the front)
                         return std::cos (a - 1.2 * std::sin (p));                                    // ping-pong: swings from side to side
                case 3:  return std::cos (a - randAng);                                               // random: wanders
                default: return std::cos (a - p);
            }
        }
        // Stereo First: the left (0) or right (1) side, as a pair sitting at 90 degrees either way; Front / Back does not count
        double sideOffset (int side, int slot, double ph) const
        {
            const double a = side ? 1.5707963267948966 : -1.5707963267948966;
            double ow = linkPairs ? 0.5 * (own[0] + own[1]) : own[side];
            if (slot == 2) ow = 0.0;
            double fol = 0.0; if (folAmt != 0.0) fol = folAmt * folLevel;
            return ow + lr * (side ? 0.5 : -0.5) + orbit * orbAt (a, ph) + fol;
        }

        void processMulti (const double* in, int numIn, double* out)
        {
            const int n = numIn >= 8 ? 8 : (numIn >= 6 ? 6 : std::max (1, std::min (2, numIn)));
            slotsUsed = n; sinceT += 1.0;
            if ((capture.armed || capture.recording) && capture.process (0.5 * (in[0] + (n >= 2 ? in[1] : in[0])), captureAllowed, mAudio.data(), mMeta.data(), cap)) ++memVersion;
            if ((tick++ & 7) == 0) update (n);
            // a stereo source on a surround track (or on a stereo track with BIN: virtual 7.1): the other speakers get no input at all, so the filter
            // would have nothing to move round the room. When they have been silent for half a second the left and right are fed to every speaker
            double x[8]; for (int k = 0; k < 8; ++k) x[k] = k < n && std::isfinite (in[k]) ? std::clamp (in[k], -1000.0, 1000.0) : 0.0;       // a broken sample (NaN, 1e30) must not stay in the filters or the follower
            if (n > 2)
            {
                // 1.21.0: once the centre or a surround has carried any sound, the source is a real surround mix and is never spread again (until the host resets);
                // it used to copy the front into them in every quiet half second of a real 5.1 mix
                double oth = 0.0; for (int k : { 2, 4, 5, 6, 7 }) if (k < n) oth = std::max (oth, std::abs (x[k]));
                if (oth >= 1.0e-4) surroundSeen = true;
                if (oth < 1.0e-4) { if (quietRun < 1000000) ++quietRun; } else quietRun = 0;
                const double tgt = ! surroundSeen && quietRun > (int) (0.5 * sr) ? 1.0 : 0.0;
                spreadG += (tgt - spreadG) * (tgt > spreadG ? spreadUp : spreadDn);
                if (spreadG < 1.0e-5 && tgt == 0.0) spreadG = 0.0;
                if (spreadG > 0.0)
                {
                    const double L = x[0], R = x[1];
                    for (int k = 2; k < n; ++k)
                    {
                        if (k == 3) continue;
                        const double s = k == 2 ? 0.5 * (L + R) : ((k & 1) ? R : L);
                        x[k] = x[k] * (1.0 - spreadG) + s * spreadG;
                    }
                }
            }
            else { quietRun = 0; spreadG = 0.0; }
            double wet[8] = {}, dry[8] = {};
            double ip = 0.0;
            { double mx = 0.0; for (int k = 0; k < n; ++k) if (std::isfinite (in[k])) mx = std::max (mx, std::min (8.0, std::abs (in[k]))); envNow = mx > envNow ? folAtk * envNow + (1.0 - folAtk) * mx : folRel * envNow + (1.0 - folRel) * mx; }
            // Drive is worked out here and not in Meridian, so it can fade in and out over 10 ms (0 to anything is a jump of 0.7 dB or more there); LFE Too and Mute fade as well
            driveW = drive > 0.01 ? std::min (1.0, driveW + fadeStep) : std::max (0.0, driveW - fadeStep);
            if (lfeOn && lfeW <= 0.0) filt[3].reset();
            lfeW = lfeOn ? std::min (1.0, lfeW + fadeStep) : std::max (0.0, lfeW - fadeStep);
            lfeCut = lfeMute ? std::min (1.0, lfeCut + fadeStep) : std::max (0.0, lfeCut - fadeStep);
            for (int k = 0; k < 8; ++k)
            {
                dry[k] = x[k];
                ip = std::max (ip, std::abs (dry[k]));
                if (k >= n) { wet[k] = 0.0; continue; }
                const bool thru = k == 3 && lfeW <= 0.0;
                double fx = dry[k];
                if (driveW > 0.0 && ! thru) { const double sat = std::tanh (fx * driveG) * driveC; fx = driveW >= 1.0 ? sat : fx + driveW * (sat - fx); }
                wet[k] = thru ? dry[k] : filt[(size_t) k].process (fx);
                if (xfLeft > 0 && ! thru)                                // 1.21.0: a change of Filter or Mode crossfades from the old filter over 10 ms (it jumped)
                {
                    const double g = (double) xfLeft / (double) xfLen, old = filtOld[(size_t) k].process (fx);
                    if (std::isfinite (old)) wet[k] = old * std::sin (g * 1.5707963267948966) + wet[k] * std::cos (g * 1.5707963267948966);
                }
                if (! std::isfinite (wet[k])) { wet[k] = 0.0; filt[(size_t) k].reset(); }
                if (k == 3 && lfeW > 0.0 && lfeW < 1.0) wet[k] = dry[k] + lfeW * (wet[k] - dry[k]);
            }
            if (xfLeft > 0) --xfLeft;
            double o[8];
            mixS += (mix - mixS) * smK; outS += (outG - outS) * smK;                   // 1.18.0: Mix and Output glide
            for (int k = 0; k < 8; ++k) o[k] = (dry[k] * (1.0 - mixS) + wet[k] * mixS) * outS;
            if (lfeCut > 0.0) o[3] *= 1.0 - lfeCut;
            occLeakS += (occLeak - occLeakS) * smK;
            // a wall between the source and some speakers: duller, quieter, with a little leaking through
            if (occNowS > 0.0005)
                for (int k = 0; k < n; ++k)
                {
                    const double x = o[k];
                    if (k == 3 || occS[k] < 0.0005) { occLp[k] = occLp2[k] = x; continue; }
                    const double e = occS[k], m = std::min (1.0, e * 8.0);
                    occLp[k] += (x - occLp[k]) * occA[k]; occLp2[k] += (occLp[k] - occLp2[k]) * occA[k];
                    const double blocked = (occLp2[k] * (1.0 - occLeakS) + x * occLeakS) * (1.0 - 0.5 * e * (1.0 - occLeakS));
                    o[k] = x * (1.0 - m) + blocked * m;
                }
            // a fly-by: the sound is a thing that passes you on a straight path
            flyG += ((flyActive ? 1.0 : 0.0) - flyG) * flyFadeK;
            {   // 1.21.0: the delay line always listens, so a flight starts with sound in it (it started empty: a drop-out for distance / 343 seconds)
                double src = 0.5 * (o[0] + (n >= 2 ? o[1] : o[0])); if (n >= 6 && surroundSeen) src += 0.7071 * (1.0 - spreadG) * o[2];     // a centre that is only the front copied into it (see above) is not added again: a flight got 4.6 dB louder after half a second
                flyBuf[(size_t) flyW] = (float) src; flyBufLfe[(size_t) flyW] = (float) (n >= 6 ? o[3] : 0.0); flyW = flyW + 1 >= (int) flyBuf.size() ? 0 : flyW + 1;
            }
            if (flyG > 0.0005)
            {
                flyDly += flyDlyStep;
                const double dd = std::clamp (flyDly + 1.0, 1.0, (double) flyBuf.size() - 3.0);
                double p = (double) flyW - dd; if (p < 0) p += (double) flyBuf.size();
                const int i0 = (int) p; const double fr = p - i0; const int i1 = i0 + 1 >= (int) flyBuf.size() ? 0 : i0 + 1;
                double y = flyBuf[(size_t) i0] * (1.0 - fr) + flyBuf[(size_t) i1] * fr;
                // 1.21.1: the place's level and pan move sample by sample between the 8-sample updates (they stepped: a fast move clicked)
                flyGnS += flyGnStep; for (int k = 0; k < 8; ++k) flyGainsS[k] += flyGainStep[k];
                flyLp += (y - flyLp) * flyLpA; y = flyLp * flyGnS;
                double yl = n >= 6 ? (flyBufLfe[(size_t) i0] * (1.0 - fr) + flyBufLfe[(size_t) i1] * fr) * flyGnS : 0.0;
                if (flyXf > 0)
                {   // 1.21.1: FIRE during a flight: the old flight, held where it was, fades out under the new one
                    const double od = std::clamp (flyOldDly + 1.0, 1.0, (double) flyBuf.size() - 3.0);
                    double q = (double) flyW - od; if (q < 0) q += (double) flyBuf.size();
                    const int j0 = (int) q; const double fq = q - j0; const int j1 = j0 + 1 >= (int) flyBuf.size() ? 0 : j0 + 1;
                    flyOldLp += (flyBuf[(size_t) j0] * (1.0 - fq) + flyBuf[(size_t) j1] * fq - flyOldLp) * flyOldLpA;
                    const double g = (double) flyXf / (double) flyXfLen, a = std::sin (g * 1.5707963267948966), b = std::cos (g * 1.5707963267948966);
                    const double yo = flyOldLp * flyOldGn;
                    for (int k = 0; k < n; ++k) if (k != 3) o[k] = o[k] * (1.0 - flyG) + (y * flyGainsS[k] * b + yo * flyOldG[k] * a) * flyG;
                    if (n >= 6) yl = yl * b + (flyBufLfe[(size_t) j0] * (1.0 - fq) + flyBufLfe[(size_t) j1] * fq) * flyOldGn * a;
                    --flyXf;
                }
                else
                    for (int k = 0; k < n; ++k) if (k != 3) o[k] = o[k] * (1.0 - flyG) + y * flyGainsS[k] * flyG;
                // 1.21.0: the LFE flies too: the same delay and distance level, no panning (it stayed as it was)
                if (n >= 6) o[3] = o[3] * (1.0 - flyG) + yl * flyG;
            }
            // 1.21.0: Solo and Preview fade over 5 ms (they switched at once)
            const double fk = soloK;
            for (int k = 0; k < 8; ++k)
            {
                const double t = (soloMask == 0 || (soloMask & (1u << k))) ? 1.0 : 0.0;
                if (! soloInit) soloG[k] = t; else soloG[k] += (t - soloG[k]) * fk;
            }
            soloInit = true;
            if (preview && pvG <= 0.0) { if (pvWarm++ == 0) { bin.reset(); pvLim.reset(); } } else pvWarm = 0;       // its delays fill (3 ms) before it is heard
            const bool pvOn = preview && (pvG > 0.0 || pvWarm > 2 * getLatencySamples());
            pvG += ((pvOn ? 1.0 : 0.0) - pvG) * fk; if (pvG < 1.0e-6 && ! preview) pvG = 0.0; if (pvG > 1.0 - 1.0e-6 && preview) pvG = 1.0;
            // the headphone fold has its own limiter, beside the speakers' (the same delay): eight limited speakers added up went 9 dB over the Ceiling
            double pl = 0.0, pr = 0.0;
            if (pvG > 0.0 || pvWarm > 0)
            {
                double f[8]; for (int k = 0; k < 8; ++k) f[k] = o[k] * soloG[k];
                bin.process (f, n, pl, pr); pvLim.process (pl, pr, pl, pr);
            }
            for (int p = 0; p < 4; ++p) lim[(size_t) p].process (o[p * 2], o[p * 2 + 1], o[p * 2], o[p * 2 + 1]);
            for (int k = 0; k < 8; ++k) o[k] *= soloG[k];
            if (pvG > 0.0) for (int k = 0; k < 8; ++k) o[k] = o[k] * (1.0 - pvG) + pvG * (k == 0 ? pl : (k == 1 ? pr : 0.0));
            double op = 0.0;
            for (int k = 0; k < 8; ++k)
            {
                out[k] = (k < n || (pvG > 0.0 && k < 2)) ? o[k] : 0.0;
                const double a = std::abs (out[k]); op = std::max (op, a);
                peak[(size_t) k] = std::max (peak[(size_t) k] * peakK, a);
            }
            inPk = std::max (inPk * peakK, ip); outPk = std::max (outPk * peakK, op);
        }
        // a stereo entry for tests and hosts without processMulti
        void process (double inL, double inR, double* out) { const double i2[2] = { inL, inR }; processMulti (i2, 2, out); }

    private:
        void update (int n)
        {
            // the Orbit's phase: free (rpm) or with the song
            const double step = 8.0 / sr;
            if (extPhase) phase = phaseExt;
            else if (hold) phase = std::fmod (holdAng + 6.283185307179586, 6.283185307179586);      // the Orbit by hand: the bright spot stands where it was put
            else if (sync && playing) phase = 6.283185307179586 * std::fmod ((ppq + sinceT * bpm / (60.0 * sr)) / kDivBeats[div], 1.0);     // the host tells the place once a block: count on from there (the cutoff moved in steps of a block)
            else phase += 6.283185307179586 * step * (sync ? bpm / 60.0 / kDivBeats[div] : rate / 60.0);
            if (phase > 1.0e6) phase = std::fmod (phase, 6.283185307179586);
            randT += step * (sync ? bpm / 60.0 / kDivBeats[div] : rate / 60.0) * 6.283185307179586; if (randT > 1.0) { randT = 0.0; randTgt = (rng.uni() * 2.0 - 1.0) * 3.14159265358979; }
            if (hold) randAng = std::fmod (holdAng + 9.42477796076938, 6.283185307179586) - 3.14159265358979; else randAng += (randTgt - randAng) * randK;
            folLevel = std::clamp ((20.0 * std::log10 (std::max (envNow, 1.0e-6)) + 60.0) / 60.0, 0.0, 1.0);
            // the wall: each speaker's cover by the wall's arc (a raised-cosine bump), smoothed
            {
                const double sm = 1.0 - std::exp (-step / 0.03); double mxe = 0.0;
                for (int k = 0; k < 8; ++k)
                {
                    double w = 0.0;
                    if (k < n && k != 3 && occAmt > 0.0)
                    {
                        double da = std::abs (std::fmod (angleOf (k, n) * 57.29577951308232 - occSide + 540.0, 360.0) - 180.0);       // degrees from the wall's centre
                        const double half = std::max (5.0, 0.5 * occWidth);
                        w = da >= half * 1.15 ? 0.0 : (da <= half * 0.6 ? 1.0 : 0.5 + 0.5 * std::cos (3.141592653589793 * (da - half * 0.6) / (half * 0.55)));
                    }
                    occWt[k] = w;
                    occS[k] += (occAmt * w - occS[k]) * sm; mxe = std::max (mxe, occS[k]);
                    if (occS[k] != occAt[k])                                                 // worked out again only when it moves
                    {
                        occAt[k] = occS[k]; const double fc = 20000.0 * std::pow (2.0, -5.0 * occS[k]);
                        occA[k] = 1.0 - std::exp (-6.283185307179586 * std::min (fc, 0.45 * sr) / sr);
                    }
                }
                occNowS = mxe; occCutHz = 20000.0 * std::pow (2.0, -5.0 * occAmt);
            }
            // the fly-by: the source's place on its path now, and what that does to angle, distance, level, dullness and delay
            {
                auto crossFrom = [this]
                {   // 1.21.1: the flight playing now fades out from where it is while the new one fades in from its start (10 ms; it jumped)
                    if (flyG <= 0.0005 || ! snapped) return;
                    flyOldDly = flyDly; flyOldLp = flyLp; flyOldGn = flyGnS; flyOldLpA = flyLpA;
                    for (int k = 0; k < 8; ++k) flyOldG[k] = flyGainsS[k];
                    flyXfLen = std::max (1, (int) (0.01 * sr)); flyXf = flyXfLen;
                    flyInit = false; flyGainInit = false;
                };
                if (flyRestartReq) { flyRestartReq = false; if (flyAuto) crossFrom(); flyT = 0.0; flyRun = true; }
                if (flyRun && flyAuto) { flyT += step; if (flyT >= flyTime) { if (flyLoop) { crossFrom(); flyT -= flyTime; } else { flyRun = false; flyT = flyTime; } } }
                flyActive = extFly ? true : (flyOnP && (flyAuto ? flyRun : true));
                // 1.21.0: Fly Position by hand (or from a game) glides over about 50 ms (a jump played the whole delay change in 8 samples)
                if (! flyPosInit || ! snapped) { flyPosS = flyPosS1 = flyPosP; flyPosInit = true; }
                else
                {   // 1.21.1: two gentle stages (about the same 50 ms), so the move starts and ends slowly: a jump no longer starts at full speed (a pitch kick)
                    const double g = 1.0 - std::exp (-step / kFlyGlide);
                    flyPosS1 += (flyPosP - flyPosS1) * g; flyPosS += (flyPosS1 - flyPosS) * g;
                }
                // Closest, Reach, Doppler and Pass Side glide like the position (they jumped); a change that would move the delay by more than 50 ms crossfades instead
                const double hT = flyReach * 0.017453292519943295, DT = std::max (1.0, flyDist);
                if (! snapped) { flyH = flyH1 = hT; flyD = flyD1 = DT; flyA = flyA1 = flyAxis; flyDp = flyDp1 = flyDopp; flyAutoWas = flyAuto; }
                else
                {
                    if (flyAuto != flyAutoWas) { flyAutoWas = flyAuto; crossFrom(); }
                    const double g = 1.0 - std::exp (-step / kFlyGlide);
                    const double farT = (DT / std::cos (hT) - DT) * flyDopp, farS = (flyD / std::cos (flyH) - flyD) * flyDp;
                    if (std::abs (farT - farS) > 0.05 * 343.0)
                    {
                        if (flyXf == 0) { crossFrom(); flyH = flyH1 = hT; flyD = flyD1 = DT; flyA = flyA1 = flyAxis; flyDp = flyDp1 = flyDopp; }
                    }
                    else
                    {
                        flyH1 += (hT - flyH1) * g; flyH += (flyH1 - flyH) * g; flyD1 += (DT - flyD1) * g; flyD += (flyD1 - flyD) * g; flyDp1 += (flyDopp - flyDp1) * g; flyDp += (flyDp1 - flyDp) * g;
                        flyA1 += sk::Place::wrap (flyAxis - flyA1) * g; flyA += sk::Place::wrap (flyA1 - flyA) * g;
                    }
                }
                const double pos = extFly ? extFlyPos : (flyAuto ? std::clamp (flyT / std::max (0.1, flyTime), 0.0, 1.0) : flyPosS);
                flyPosNow = pos;
                const double h = flyH, s = std::tan (h) * (2.0 * pos - 1.0), D = flyD;
                const double r = D * std::sqrt (1.0 + s * s), angDeg = flyA + std::atan (s) * 57.29577951308232;
                flyAng = sk::Place::wrap (angDeg); flyR = r; flyGn = std::min (2.0, D / r);
                sk::Place::gains (n, flyAng, 1.0, flyGains);
                if (! flyGainInit || ! snapped) { flyGnS = flyGn; for (int k = 0; k < 8; ++k) flyGainsS[k] = flyGains[k]; flyGainInit = true; }
                flyGnStep = (flyGn - flyGnS) / 8.0; for (int k = 0; k < 8; ++k) flyGainStep[k] = (flyGains[k] - flyGainsS[k]) / 8.0;
                const double dly = (r - D) / 343.0 * sr * flyDp;
                flyDlyT = dly; if (! flyInit) { flyDly = dly; flyInit = true; }
                flyDlyStep = (flyDlyT - flyDly) / 8.0;
                // the pitch ratio: 1 - d(delay)/dt (in seconds); from the speed of the source along the line
                const double v = 2.0 * D * std::tan (h) / std::max (0.1, flyTime), vr = v * (s / std::sqrt (1.0 + s * s));
                flyRatioNow = 1.0 - (flyAuto || extFly ? 1.0 : 0.0) * (flyActive ? vr / 343.0 * flyDp : 0.0);
                flyLpA = 1.0 - std::exp (-6.283185307179586 * std::min (0.45 * sr, 20000.0 / (1.0 + (r - D) / 12.0)) / sr);
            }
            if (! snapped)
            {
                kindCur = kind; modeCur = mode; phaseS = phaseAmt; driveS = drive; driveW = drive > 0.01 ? 1.0 : 0.0; lfeW = lfeOn ? 1.0 : 0.0; lfeCut = lfeMute ? 1.0 : 0.0;
                occLeakS = occLeak; flyG = flyActive ? 1.0 : 0.0;                    // a sound that starts in flight starts in flight: the plain sound was heard first, for 50 ms (in every fly-by export too)
            }
            else if (xfLeft == 0 && (kind != kindCur || mode != modeCur))             // a second change waits for the crossfade that is running (10 ms)
            {
                filtOld = filt; kindOld = kindCur; modeOld = modeCur; kindCur = kind; modeCur = mode;
                for (auto& f : filt) f.reset();
                xfLen = std::max (1, (int) (0.01 * sr)); xfLeft = xfLen;
            }
            phaseS += (phaseAmt - phaseS) * (1.0 - std::exp (-step / 0.02));          // 1.21.0: Phase glides (a jump clicked)
            if (drive > 0.01) driveS = driveW <= 0.0 ? drive : driveS + (drive - driveS) * (1.0 - std::exp (-step / 0.02));     // turned off: it fades out as it was
            driveG = 1.0 + driveS * 8.0; driveC = 0.5 / std::tanh (0.5 * driveG); fadeStep = 1.0 / (0.01 * sr);
            const double cutK = 1.0 - std::exp (-step / std::max (0.0005, smoothMs * 0.001)), resoK = 1.0 - std::exp (-step / 0.015);
            for (int k = 0; k < n; ++k)
            {
                const double want = cut * std::pow (2.0, std::clamp (offsetOf (k, n, phase), -8.0, 8.0));
                if (! snapped) curHz[k] = want;
                curHz[k] += (want - curHz[k]) * cutK;
                const double rT = std::clamp (reso + (stereoFirst ? 0.0 : resoFB * 0.5 * (-std::cos (angleOf (k, n)))), 0.0, 1.0);
                if (! snapped) resoS1[k] = resoS[k] = rT;
                resoS1[k] += (rT - resoS1[k]) * resoK; resoS[k] += (resoS1[k] - resoS[k]) * resoK;       // Reso glides (a jump clicked, loudest in Comb and Formant)
                const double norm = sk::Meridian::normOf (curHz[k]), rk = resoS[k];
                filt[(size_t) k].set (tuned (curHz[k], kindCur), norm, rk, kindCur, modeCur, 0.0, phaseS);
                if (xfLeft > 0) filtOld[(size_t) k].set (tuned (curHz[k], kindOld), norm, rk, kindOld, modeOld, 0.0, phaseS);
            }
            snapped = true;
        }

        // Meridian's comb reads its delay line one sample late (Ring::read (0) is the last sample pushed): ask for one sample less, so it rings at the cutoff at every
        // sample rate (5 kHz at 48 kHz rang 171 cents flat, at 192 kHz 45)
        double tuned (double hz, int kd) const { return kd == sk::Meridian::comb ? sr / std::max (3.0, sr / std::max (20.0, hz) - 1.0) : hz; }
        // a one-pole step chosen at 48 kHz, for the sample rate in use
        double at48 (double k) const { return sr == 48000.0 ? k : 1.0 - std::pow (1.0 - k, 48000.0 / sr); }

        // the wall and the fly-by
        double occAmt = 0.0, occSide = 90.0, occWidth = 140.0, occLeak = 0.15, occWt[8] {}, occS[8] {}, occA[8] {}, occLp[8] {}, occLp2[8] {}, occNowS = 0.0, occCutHz = 20000.0;
        bool flyOnP = false, flyLoop = false, flyAuto = true, flyRun = false, flyActive = false, extFly = false, flyInit = false; double extFlyPos = 0.0;
        double flyTime = 4.0, flyPosP = 0.0, flyAxis = 0.0, flyReach = 70.0, flyDist = 8.0, flyDopp = 1.0, flyT = 0.0, flyG = 0.0, flyLp = 0.0, flyLpA = 0.5, flyDly = 0.0, flyDlyT = 0.0, flyDlyStep = 0.0, flyPosNow = 0.0, flyAng = 0.0, flyR = 8.0, flyGn = 1.0, flyRatioNow = 1.0, flyGains[8] {};
        std::vector<float> flyBuf, flyBufLfe; int flyW = 0;
        // 1.21.0
        bool surroundSeen = false, soloInit = false, flyPosInit = false; double soloG[8] {}, pvG = 0.0, phaseS = 0.0, flyPosS = 0.0, flyPosS1 = 0.0;
        double kFlyGlide = 0.03;
        double flyGnS = 1.0, flyGnStep = 0.0, flyGainsS[8] {}, flyGainStep[8] {}; bool flyGainInit = false, flyRestartReq = false;
        double flyOldDly = 0.0, flyOldLp = 0.0, flyOldGn = 1.0, flyOldLpA = 0.5, flyOldG[8] {}; int flyXf = 0, flyXfLen = 1;
        int kindCur = 0, modeCur = 0, kindOld = 0, modeOld = 0, xfLeft = 0, xfLen = 480; std::array<sk::Meridian, 8> filtOld;
        // 1.24.0
        double driveS = 0.0, driveW = 0.0, driveG = 1.0, driveC = 1.0, fadeStep = 0.002, lfeW = 0.0, lfeCut = 0.0, occLeakS = 0.15, resoS[8] {}, resoS1[8] {}, randK = 0.002, flyFadeK = 0.0008, spreadUp = 0.0007, spreadDn = 0.0005, soloK = 0.004, occAt[8] {}, peakK = 0.9997;
        double flyH = 1.2, flyH1 = 1.2, flyD = 8.0, flyD1 = 8.0, flyA = 0.0, flyA1 = 0.0, flyDp = 1.0, flyDp1 = 1.0; bool flyAutoWas = true; double sinceT = 0.0; sk::Limiter pvLim; int pvWarm = 0;
        double mixS = 1.0, outS = 1.0, smK = 0.002; bool gSnap = false;
        double sr = 48000.0, cut = 1200.0, reso = 0.3, drive = 0.0, phaseAmt = 0.0, fb = 0.0, lr = 0.0, orbit = 0.0, rate = 12.0, mix = 1.0, outG = 1.0;
        int path = 0, folWho = 0; unsigned soloMask = 0; bool linkPairs = false, lfeFollow = false, lfeMute = false;
        double phaseSpread = 0.0, smoothMs = 6.0, resoFB = 0.0, folAmt = 0.0, folAtk = 0.99, folRel = 0.999, envNow = 0.0, folLevel = 0.0, randAng = 0.0, randTgt = 0.0, randT = 0.0; sk::Rng rng;
        double bpm = 120.0, ppq = 0.0, phase = 0.0, inPk = 0.0, outPk = 0.0, own[8] {}, curHz[8] {}, peak[8] {};
        int kind = 0, mode = 0, div = 2, tick = 0, slotsUsed = 2, quietRun = 0; double spreadG = 0.0;
        sk::Capture capture; Binaural bin; std::vector<float> mAudio, mMeta; int cap = 0, memVersion = 0; bool captureAllowed = true, preview = false, extPhase = false; double phaseExt = 0.0;
        bool hold = false; double holdAng = 0.0;
        bool stereoFirst = false, sync = false, lfeOn = false, playing = false, cached = false, snapped = false;
        float last[kNumParams] {};
        std::array<float, kNumParams> pv {};
        std::array<sk::Meridian, 8> filt;
        std::array<sk::Limiter, 4> lim;
    };
}
