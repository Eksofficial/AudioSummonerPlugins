#pragma once

// Chantry DSP (plain C++, no JUCE): chorus, flanger, comb filter, choir and reverb in one bank of delay lines.
//
//   Density runs the bank from one short line (Flange), through a few voices (Chorus) and a resonant pair (Comb) and six singing lines (Choir)
//   to sixteen lines mixed together (Room). The count of lines, every line's length, how much they feed back and how strongly they are mixed
//   into each other change smoothly with it (a line that has not arrived yet fades in).
//   Each line: input, then a delay (its length moved by a slow wave), a damping low-pass, and the feedback matrix: every line feeds itself
//   (Feedback, signed) at low Density and all of them feed each other through a Householder matrix (Decay, so the loop is a reverb) at high.
//   Tune: a line's length can be snapped to an integer number of periods of a note of the scale (root + step), so it rings at that note.
//   Spread places the lines round the circle (left and right, or round a 5.1 / 7.1 room). Freeze holds the loop. Mix, Output, a look-ahead limiter.
// processMulti: in = 8 slots (L R C LFE Ls Rs Lsr Rsr), numIn = 1, 2, 6 or 8; out = the same slots. The dry channels pass through unchanged.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkSpectrum.h"
#include "ChantryParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace chn
{
    class Dsp
    {
    public:
        enum Command { cmdNone = 0 };
        struct View
        {
            float density = 0.0f, lines = 1.0f, roomness = 0.0f;
            std::array<float, kLines> lengthMs {}, level {}, note {};      // per line: the length now, its peak (0..1), the pitch class it is tuned to (0..12, 12 = free)
            std::array<float, sk::SpecAnalyser::kCols> spec {};             // the live spectrum of the wet sound, as Matterize draws it (SkSpectrum.h)
            float inLevel = 0.0f, outLevel = 0.0f;
            int slots = 2;
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            const int n = (int) (1.0 * sr) + 16;                                            // up to a 1/2 note at 60 bpm
            const int pn = (int) (0.30 * sr) + 16;
            for (auto& r : pd) r.init (pn);
            for (int k = 0; k < kLines; ++k) { trim[k] = 1.0; panT[k] = 0.0; }
            fast.set (sr, 0.003, 0.12);
            for (auto& l : ln) { l.ring.init (n); l.lpState = 0.0; l.len = 0.0; l.level = 0.0; l.gain = 0.0; }
            for (auto& l : lim) l.prepare (sr, 1.5, 80.0, true);
            wetSpec.prepare (sr);
            for (int i = 0; i < kNumParams; ++i) pv[(size_t) i] = kParams[i].def;
            cached = false; snapped = false;
            reset();
        }
        void reset()
        {
            for (auto& l : ln) { l.ring.clear(); l.lpState = 0.0; }
            for (auto& l : lim) l.reset();
            wetSpec.reset(); for (auto& r : pd) r.clear(); for (auto& b : hp) b.reset(); for (auto& b : lp) b.reset(); duckSm = 1.0;
            tick = 0; lfoPhase = 0.0; dcIn = dcOut = 0.0; inPk = outPk = 0.0;
        }
        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode, double) {}
        void command (int) {}
        void setTransport (double bpm, double, bool) { if (bpm > 20.0 && bpm < 400.0 && bpm != hostBpm) { hostBpm = bpm; cached = false; } }
        int getLatencySamples() const { return lim[0].latency(); }
        int maxLatencySamples() const { return getLatencySamples(); }

        void setParams (const float* v)
        {
            if (cached && std::memcmp (v, last, sizeof last) == 0) return;
            std::memcpy (last, v, sizeof last); cached = true;
            density = v[pDensity]; size = v[pSize] * 0.01; feedback = v[pFeedback] * 0.01; decay = v[pDecay]; damping = v[pDamping] * 0.01;
            sync = v[pSync] > 0.5f; noteIx = std::clamp ((int) (v[pSizeNote] + 0.5f), 0, 9); modIx = std::clamp ((int) (v[pModNote] + 0.5f), 0, 5);
            preMs = v[pPreDelay]; lowCut = v[pLowCut]; highCut = v[pHighCut]; duck = v[pDuck] * 0.01;
            for (int k = 0; k < kLines; ++k) { trim[k] = sk::dbToLin (v[pLvl0 + k]); panT[k] = v[pPan0 + k] * 0.01; }
            modRate = v[pModRate]; modDepth = v[pModDepth] * 0.01; spread = v[pSpread] * 0.01;
            root = std::clamp ((int) (v[pRoot] + 0.5f), 0, 11); scale = std::clamp ((int) (v[pScale] + 0.5f), 0, 8); tune = v[pTune] * 0.01; freeze = v[pFreeze] > 0.5f;
            mix = v[pMix] * 0.01; outG = sk::dbToLin (v[pOutput]);
            for (auto& l : lim) l.setCeiling (sk::dbToLin (v[pCeiling]));
        }

        void fillView (View& v) const
        {
            v.density = (float) densSm; v.lines = (float) nAct; v.roomness = (float) room;
            for (int k = 0; k < kLines; ++k) { v.lengthMs[(size_t) k] = (float) (ln[(size_t) k].len * 1000.0 / sr); v.level[(size_t) k] = (float) std::min (1.0, ln[(size_t) k].level); v.note[(size_t) k] = (float) noteOf[k]; }
            v.spec = wetSpec.cols();
            v.inLevel = (float) std::min (1.0, inPk); v.outLevel = (float) std::min (1.0, outPk); v.slots = slotsUsed;
        }

        // ---- the axis (also used by the window)
        static double kf (double d, const double* v5)
        {
            const double x = std::clamp (d, 0.0, 100.0) * 0.04; const int i = std::min (3, (int) x); const double f = x - i;
            return v5[i] + (v5[i + 1] - v5[i]) * f;
        }
        static double kfLog (double d, const double* v5)
        {
            const double x = std::clamp (d, 0.0, 100.0) * 0.04; const int i = std::min (3, (int) x); const double f = x - i;
            return std::exp (std::log (v5[i]) + (std::log (v5[i + 1]) - std::log (v5[i])) * f);
        }
        // a line's untuned length in ms at Density d (before Size)
        static double baseMs (int k, double d)
        {
            static const double prime[16] = { 21.3, 27.7, 31.9, 38.9, 43.7, 49.3, 53.1, 59.9, 64.7, 71.3, 77.9, 83.3, 89.1, 93.7, 101.9, 109.1 };
            const double v5[5] = { 3.0 + 1.7 * k, 14.0 + 4.3 * k, 5.0 + 2.5 * k, 12.0 + 5.7 * k, prime[k] };
            return kfLog (d, v5);
        }
        // the frequency a line rings at: its step of the scale, climbing, from the root (C2 up)
        static double pitchHz (int k, int rootNote, int scaleIx, int* pitchClass = nullptr)
        {
            static const int steps[9][7] = { { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 7, -1, -1, -1, -1, -1 }, { 0, -1, -1, -1, -1, -1, -1 },
                                              { 0, 2, 4, 7, 9, -1, -1 }, { 0, 2, 4, 6, 8, 10, -1 }, { 0, 3, 6, 9, -1, -1, -1 }, { 0, 4, 7, 11, -1, -1, -1 }, { 0, 3, 7, 10, -1, -1, -1 } };
            int n = 0; while (n < 7 && steps[scaleIx][n] >= 0) ++n;
            const int semis = steps[scaleIx][k % n] + 12 * (k / n);
            const int midi = 36 + rootNote + semis;
            double f = 440.0 * std::pow (2.0, (double) (midi - 69) / 12.0);
            while (f > 1800.0) f *= 0.5;
            if (pitchClass) *pitchClass = (rootNote + steps[scaleIx][k % n]) % 12;
            return f;
        }

        void processMulti (const double* in, int numIn, double* out)
        {
            const int n = numIn >= 8 ? 8 : (numIn >= 6 ? 6 : std::max (1, std::min (2, numIn)));
            slotsUsed = n;
            if ((tick++ & 15) == 0) update (n);
            const double inL = in[0], inR = n >= 2 ? in[1] : in[0], mono = in[0];
            // the pre-delay: the lines hear the sound a little late
            pd[0].push (inL); pd[1].push (inR); pd[2].push (mono);
            preSm += (preMs * 0.001 * sr - preSm) * 0.002;
            double sL = inL, sR = inR, sM = mono;
            if (preSm > 1.0) { const double d = std::min (preSm, (double) pd[0].size - 8.0); sL = pd[0].read (d); sR = pd[1].read (d); sM = pd[2].read (d); }
            const double dkLvl = fast.process (mono);
            { const double x = std::min (1.0, dkLvl * 7.0), tg = 1.0 - duck * x; duckSm += (tg - duckSm) * (tg < duckSm ? 0.01 : 0.0012); }
            const int na = std::max (1, (int) std::ceil (nAct - 1.0e-9));
            // 1. what the lines say now
            double rd[kLines], sum = 0.0;
            for (int k = 0; k < na; ++k)
            {
                Line& l = ln[(size_t) k];
                l.len += (l.target - l.len) * lenK;
                const double lfo = std::sin (lfoPhase + 6.283185307179586 * (double) k / (double) na);
                double d = l.len + modSamples * lfo;
                d = std::clamp (d, 2.0, (double) l.ring.size - 8.0);
                rd[k] = readCubic (l.ring, d);
                sum += rd[k];
            }
            lfoPhase += 6.283185307179586 * modRateNow / sr; if (lfoPhase > 6.283185307179586) lfoPhase -= 6.283185307179586;
            // 2. the loop: each line feeds itself at low Density and all of them feed each other (a Householder matrix) at high
            double wet[8] = {};
            const double hh = 2.0 / (double) na;
            for (int k = 0; k < na; ++k)
            {
                Line& l = ln[(size_t) k];
                const double own = rd[k], mixed = rd[k] - hh * sum;
                double fbv = (1.0 - room) * l.fbSelf * own + room * l.fbRoom * mixed;                       // signed own feedback, then the room's matrix
                if (freeze) fbv = ((1.0 - room) * own + room * mixed);
                l.lpState = l.lpK * l.lpState + (1.0 - l.lpK) * fbv; double fbd = freeze ? fbv : l.lpState;
                fbd = softClip (fbd);
                const double src = n >= 2 ? (k & 1 ? sR : sL) : sM;
                l.ring.push ((freeze ? 0.0 : src * injG) + fbd);
                const double lv = rd[k] * l.gain * trim[k];
                l.level = std::max (l.level * 0.9997, std::abs (lv));
                // place the line round the room
                for (int c = 0; c < n; ++c) wet[c] += lv * l.pan[c];
            }
            for (int c = 0; c < n; ++c) wet[c] = lp[(size_t) c].process (hp[(size_t) c].process (wet[c]));          // Low Cut and High Cut: on the lines' sound only
            // the analyser hears the wet sound (before the mix)
            { double wm = 0.0; for (int c = 0; c < std::min (n, 2); ++c) wm += wet[c] * wetG; wetSpec.push (0.5 * wm); }
            // 3. mix, output, the limiter on each pair
            double o[8] = {};
            for (int c = 0; c < n; ++c)
            {
                const double w = std::isfinite (wet[c]) ? wet[c] * wetG * duckSm : 0.0;
                o[c] = (in[c] * (1.0 - mix) + w * mix) * outG;
            }
            for (int pr = 0; pr < 4; ++pr) lim[(size_t) pr].process (o[pr * 2], o[pr * 2 + 1], o[pr * 2], o[pr * 2 + 1]);
            double op = 0.0, ip = std::max (std::abs (inL), std::abs (inR));
            for (int k = 0; k < 8; ++k) { out[k] = k < n ? o[k] : 0.0; op = std::max (op, std::abs (out[k])); }
            if (! std::isfinite (op)) { for (int k = 0; k < 8; ++k) out[k] = 0.0; reset(); }
            inPk = std::max (inPk * 0.9997, ip); outPk = std::max (outPk * 0.9997, op);
        }
        void process (double inL, double inR, double* out) { const double i2[2] = { inL, inR }; processMulti (i2, 2, out); }

    private:
        struct Line
        {
            sk::Ring ring; double lpState = 0.0, len = 0.0, target = 0.0, level = 0.0, gain = 0.0, fbSelf = 0.0, fbRoom = 0.0, lpK = 0.0, pan[8] {};
        };
        // a four-point (Hermite) read: a fractional delay that keeps the highs, so a loop does not go dull as it goes round
        static double readCubic (const sk::Ring& r, double d)
        {
            double rp = (double) (r.pos - 1) - d;
            while (rp < 0.0) rp += r.size;
            const int i = (int) rp; const double f = rp - i;
            const double y0 = r.buf[(size_t) ((i - 1) & r.mask)], y1 = r.buf[(size_t) (i & r.mask)], y2 = r.buf[(size_t) ((i + 1) & r.mask)], y3 = r.buf[(size_t) ((i + 2) & r.mask)];
            const double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            return ((c3 * f + c2) * f + c1) * f + y1;
        }
        static double softClip (double x) { const double a = std::abs (x); return a <= 1.0 ? x : (x < 0 ? -1.0 : 1.0) * (1.0 + std::tanh (a - 1.0)); }

        void update (int n)
        {
            const double ds = 16.0 / sr;
            densSm += (density - densSm) * (1.0 - std::exp (-ds / 0.05)); if (! snapped) densSm = density;
            static const double nk[5] = { 1.0, 3.0, 2.0, 6.0, 16.0 };
            nAct = kf (densSm, nk);
            const double x = std::clamp ((densSm - 78.0) / 20.0, 0.0, 1.0); room = x * x * (3.0 - 2.0 * x);   // the lines join into a room only near the top of the axis
            double sizeF = 0.35 * std::pow (6.3, size);
            if (sync)                                                                   // the longest line is the note
            {
                const int nl = std::max (1, (int) std::ceil (nAct - 1.0e-9));
                sizeF = (kNoteBeats[noteIx] * 60000.0 / hostBpm) / baseMs (nl - 1, densSm);
            }
            modRateNow = sync ? hostBpm / 60.0 / kModBeats[modIx] : modRate;
            for (int c = 0; c < 8; ++c)
            {
                if (lowCut > 21.0) hp[(size_t) c].highpass (sr, lowCut, 0.707); else hp[(size_t) c].bypass();
                if (highCut < 19990.0) lp[(size_t) c].lowpass (sr, std::min (highCut, 0.45 * sr), 0.707); else lp[(size_t) c].bypass();
            }
            const double dk[5] = { 3.0, 4.0, 0.25, 1.5, 0.9 };
            modSamples = kf (densSm, dk) * modDepth * 0.001 * sr * 1.0;
            lenK = 1.0 - std::exp (-16.0 / (0.03 * sr));
            if (! snapped) lenK = 1.0;
            // the level into and out of the lines, kept even along the axis
            const double ik[5] = { 1.0, 0.8, 0.9, 0.55, 0.35 }, wk[5] = { 0.9, 0.85, 0.95, 1.1, 1.3 };
            injG = kf (densSm, ik); wetG = kf (densSm, wk) / std::sqrt (std::max (1.0, nAct * 0.5));
            const double dampHz = 18000.0 * std::pow (0.07, damping);
            const double lpk = std::exp (-6.283185307179586 * dampHz / sr);
            const int na = std::max (1, (int) std::ceil (nAct - 1.0e-9));
            for (int k = 0; k < kLines; ++k)
            {
                Line& l = ln[(size_t) k];
                double Ls = baseMs (k, densSm) * sizeF * 0.001 * sr;                         // untuned length, in samples
                int pc = 12;
                const double f = pitchHz (k, root, scale, &pc);
                const double period = sr / f;
                const double m = std::max (1.0, std::round (Ls / period));
                const double Lt = period * m;
                const double L = std::exp (std::log (Ls) + (std::log (Lt) - std::log (Ls)) * tune);
                l.target = std::clamp (L, 4.0, (double) l.ring.size - 40.0);
                if (! snapped) l.len = l.target;
                noteOf[k] = tune > 0.02 ? pc : 12;
                l.gain += ((k < na ? std::clamp (nAct - k, 0.0, 1.0) : 0.0) - l.gain) * 0.2; if (! snapped) l.gain = k < na ? std::clamp (nAct - k, 0.0, 1.0) : 0.0;
                // feedback: signed, own (Feedback); and the room's, from Decay (the time to fall by 60 dB)
                l.fbSelf = std::clamp (feedback, -1.0, 1.0) * 0.97 * l.gain;
                const double Lsec = l.len / sr;
                l.fbRoom = std::min (0.9995, std::pow (10.0, -3.0 * Lsec / std::max (0.05, decay))) * l.gain;
                l.lpK = lpk;
                // where the line sits: round the circle (a stereo pair, or the speakers)
                const double a = (k + 0.5) / (double) na * 6.283185307179586 + 0.6;
                for (int c = 0; c < 8; ++c) l.pan[c] = 0.0;
                placeLine (l, a + panT[k] * 1.5, n, panT[k]);
            }
            snapped = true;
        }
        void placeLine (Line& l, double a, int n, double panTrim)
        {
            if (n <= 2)
            {
                const double p = std::clamp (std::sin (a - panTrim * 1.5) * spread + panTrim * 2.0, -1.0, 1.0);                     // -1 left .. 1 right
                const double th = (p + 1.0) * 0.25 * 3.14159265358979323846;
                if (n == 1) l.pan[0] = 1.0; else { l.pan[0] = std::cos (th) * 1.4142; l.pan[1] = std::sin (th) * 1.4142; }
                return;
            }
            // a surround room: a cosine law over the speakers (not the LFE); Spread 0 is the front pair
            static const double deg[8] = { -30, 30, 0, 0, -110, 110, -150, 150 };
            double w[8] = {}, tot = 0.0;
            for (int c = 0; c < n; ++c)
            {
                if (c == 3) continue;
                double d = deg[c]; if (n >= 8 && (c == 4 || c == 5)) d = c == 4 ? -90.0 : 90.0;
                const double ang = a * spread + (1.0 - spread) * (c == 0 || c == 1 ? (c == 0 ? -0.52 : 0.52) : 0.0);
                const double v = std::max (0.0, std::cos (ang - d * 3.14159265358979323846 / 180.0));
                w[c] = v * v; tot += w[c] * w[c];
            }
            if (spread < 0.02) { w[0] = w[1] = 1.0; tot = 2.0; for (int c = 2; c < n; ++c) w[c] = 0.0; }
            const double norm = tot > 1.0e-9 ? 1.4142 / std::sqrt (tot) : 0.0;
            for (int c = 0; c < n; ++c) l.pan[c] = w[c] * norm;
        }

        double sr = 48000.0, density = 25.0, size = 0.5, feedback = 0.0, decay = 2.5, damping = 0.4, modRate = 0.6, modDepth = 0.4, spread = 0.7, tune = 0.0, mix = 0.4, outG = 1.0;
        double densSm = 25.0, nAct = 3.0, room = 0.0, modSamples = 0.0, lenK = 1.0, injG = 1.0, wetG = 1.0, lfoPhase = 0.0, dcIn = 0.0, dcOut = 0.0, inPk = 0.0, outPk = 0.0;
        int root = 0, scale = 0, tick = 0, slotsUsed = 2, noteOf[kLines] {};
        bool freeze = false, cached = false, snapped = false, sync = false;
        double hostBpm = 120.0, modRateNow = 0.6, preMs = 0.0, preSm = 0.0, lowCut = 20.0, highCut = 20000.0, duck = 0.0, duckSm = 1.0, trim[kLines] {}, panT[kLines] {};
        int noteIx = 4, modIx = 2;
        std::array<sk::Ring, 3> pd;
        std::array<sk::Biquad, 8> hp, lp;
        sk::Env fast;
        float last[kNumParams] {};
        std::array<float, kNumParams> pv {};
        std::array<Line, kLines> ln;
        std::array<sk::Limiter, 4> lim;
        sk::SpecAnalyser wetSpec;
    };
}
