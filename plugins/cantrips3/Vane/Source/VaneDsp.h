#pragma once

// Vane DSP (plain C++, no JUCE): a surround filter. One Meridian (SkMeridian.h: OTA, Ladder, Comb, Formant; LP, HP, BP, Notch) on every channel of
// the track. Each channel's cutoff is the Cutoff times two to the power of its offset, in octaves:
//   offset = the speaker's own  +  Front/Back x (-cos a) / 2  +  Left/Right x (sin a) / 2  +  Orbit x cos (a - phase)
// where a is the speaker's angle from the front (clockwise) and the phase of the Orbit turns round the room (free in rpm, or with the song: one turn
// in 1, 2, 4 or 8 bars). The LFE is left alone unless "Filter the LFE" is on. Mix is dry to filtered. Output, then a look-ahead limiter on each pair
// of channels (1.5 ms: the plugin's latency).
// processMulti: in = 8 slots (L R C LFE Ls Rs Lsr Rsr), numIn = 1, 2, 6 or 8; out = the same slots.

#include "SkDsp.h"
#include "SkMeridian.h"
#include "SkSpatial.h"
#include "VaneParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace vne
{
    class Dsp
    {
    public:
        enum Command { cmdNone = 0 };
        struct View
        {
            std::array<float, 8> level {}, cutHz {};            // the peak of each slot (0..1) and the cutoff it has now
            float orbit = 0.0f;                                // the angle of the bright spot, radians from the front, clockwise
            int slots = 2;                                      // how many channels are in use
            bool rears = false;                                 // 7.1 (side and rear pairs) rather than 5.1
            float inLevel = 0.0f, outLevel = 0.0f;
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            for (auto& f : filt) f.prepare (sr);
            for (auto* l : { &lim[0], &lim[1], &lim[2], &lim[3] }) { l->prepare (sr, 1.5, 80.0, true); }
            for (int i = 0; i < kNumParams; ++i) pv[(size_t) i] = kParams[i].def;
            cached = false; snapped = false;
            reset();
        }
        void reset()
        {
            for (auto& f : filt) f.reset();
            for (auto& l : lim) l.reset();
            for (auto& v : peak) v = 0.0;
            tick = 0; phase = 0.0;
        }
        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode, double) {}
        void command (int) {}
        void setTransport (double bpm_, double ppq_, bool playing_) { bpm = bpm_ > 20.0 && bpm_ < 400.0 ? bpm_ : 120.0; ppq = ppq_; playing = playing_; }
        int getLatencySamples() const { return lim[0].latency(); }
        int maxLatencySamples() const { return getLatencySamples(); }

        void setParams (const float* v)
        {
            if (cached && std::memcmp (v, last, sizeof last) == 0) return;
            std::memcpy (last, v, sizeof last); cached = true;
            kind = std::clamp ((int) (v[pKind] + 0.5f), 0, 3); mode = std::clamp ((int) (v[pMode] + 0.5f), 0, 3);
            cut = v[pCut]; reso = v[pReso] * 0.01; drive = v[pDrive] * 0.01; phaseAmt = v[pPhase] * 0.01;
            fb = v[pFrontBack]; lr = v[pLeftRight]; orbit = v[pOrbit]; rate = v[pRate]; sync = v[pSync] > 0.5f; div = std::clamp ((int) (v[pDiv] + 0.5f), 0, 3);
            lfeOn = v[pLfe] > 0.5f;
            for (int k = 0; k < 8; ++k) own[k] = v[pS0 + k];
            mix = v[pMix] * 0.01; outG = sk::dbToLin (v[pOutput]);
            for (auto& l : lim) l.setCeiling (sk::dbToLin (v[pCeiling]));
        }

        void fillView (View& v) const
        {
            for (int k = 0; k < 8; ++k) { v.level[(size_t) k] = (float) std::min (1.0, peak[(size_t) k]); v.cutHz[(size_t) k] = (float) curHz[k]; }
            v.orbit = (float) std::fmod (phase, 6.283185307179586); v.slots = slotsUsed; v.rears = slotsUsed >= 8;
            v.inLevel = (float) std::min (1.0, inPk); v.outLevel = (float) std::min (1.0, outPk);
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
            const double a = angleOf (slot, slots);
            return own[slot] + fb * (-std::cos (a)) * 0.5 + lr * std::sin (a) * 0.5 + orbit * std::cos (a - ph);
        }

        void processMulti (const double* in, int numIn, double* out)
        {
            const int n = numIn >= 8 ? 8 : (numIn >= 6 ? 6 : std::max (1, std::min (2, numIn)));
            slotsUsed = n;
            if ((tick++ & 7) == 0) update (n);
            double wet[8] = {}, dry[8] = {};
            double ip = 0.0;
            for (int k = 0; k < 8; ++k)
            {
                dry[k] = k < n ? in[k] : 0.0;
                ip = std::max (ip, std::abs (dry[k]));
                if (k >= n) { wet[k] = 0.0; continue; }
                wet[k] = (k == 3 && ! lfeOn) ? dry[k] : filt[(size_t) k].process (dry[k]);
                if (! std::isfinite (wet[k])) { wet[k] = 0.0; filt[(size_t) k].reset(); }
            }
            double o[8];
            for (int k = 0; k < 8; ++k) o[k] = (dry[k] * (1.0 - mix) + wet[k] * mix) * outG;
            for (int pr = 0; pr < 4; ++pr) lim[(size_t) pr].process (o[pr * 2], o[pr * 2 + 1], o[pr * 2], o[pr * 2 + 1]);
            double op = 0.0;
            for (int k = 0; k < 8; ++k)
            {
                out[k] = k < n ? o[k] : 0.0;
                const double a = std::abs (out[k]); op = std::max (op, a);
                peak[(size_t) k] = std::max (peak[(size_t) k] * 0.9997, a);
            }
            inPk = std::max (inPk * 0.9997, ip); outPk = std::max (outPk * 0.9997, op);
        }
        // a stereo entry for tests and hosts without processMulti
        void process (double inL, double inR, double* out) { const double i2[2] = { inL, inR }; processMulti (i2, 2, out); }

    private:
        void update (int n)
        {
            // the Orbit's phase: free (rpm) or with the song
            const double step = 8.0 / sr;
            if (sync && playing) phase = 6.283185307179586 * std::fmod (ppq / kDivBeats[div] , 1.0);
            else phase += 6.283185307179586 * step * (sync ? bpm / 60.0 / kDivBeats[div] : rate / 60.0);
            if (phase > 1.0e6) phase = std::fmod (phase, 6.283185307179586);
            for (int k = 0; k < n; ++k)
            {
                const double want = cut * std::pow (2.0, std::clamp (offsetOf (k, n, phase), -8.0, 8.0));
                if (! snapped) curHz[k] = want;
                curHz[k] += (want - curHz[k]) * (1.0 - std::exp (-step / 0.006));
                filt[(size_t) k].set (curHz[k], sk::Meridian::normOf (curHz[k]), reso, kind, mode, drive, phaseAmt);
            }
            snapped = true;
        }

        double sr = 48000.0, cut = 1200.0, reso = 0.3, drive = 0.0, phaseAmt = 0.0, fb = 0.0, lr = 0.0, orbit = 0.0, rate = 12.0, mix = 1.0, outG = 1.0;
        double bpm = 120.0, ppq = 0.0, phase = 0.0, inPk = 0.0, outPk = 0.0, own[8] {}, curHz[8] {}, peak[8] {};
        int kind = 0, mode = 0, div = 2, tick = 0, slotsUsed = 2;
        bool sync = false, lfeOn = false, playing = false, cached = false, snapped = false;
        float last[kNumParams] {};
        std::array<float, kNumParams> pv {};
        std::array<sk::Meridian, 8> filt;
        std::array<sk::Limiter, 4> lim;
    };
}
