#pragma once

// Blinkstep DSP (plain C++): a stutter, or a rhythmic gate, that throws each repeat (or step) to a new place round the
// room. An effect only: silence in is silence out (a MIDI note or STUTTER NOW only starts a stutter of what comes in).
//
// Stutter: the input goes into a 4 s ring per channel. A trigger (Grid, Free, Hits, MIDI, Hand) starts a voice after the
// Tail; the voice plays the slice that starts there Repeats times. The first repeat is the sound as it comes in (read
// straight from the newest samples, so there is no latency); later repeats read the slice back with 4-point Hermite
// interpolation, each with raised-cosine edges, shorter with Roll (down to a buzz), stepped in pitch, quieter with Fade,
// sometimes backwards (Reverse), and coloured (Tape, Digital, Filter Step, Ring). Up to four voices: a new stutter fades
// the others out in 3 ms.
// Gate: a continuous step phase (locked to the host's song position when it can be) opens the steps of a pattern
// (Straight, Off-beat, Triplet, Gallop, Morse, Broken), each step with its own attack and release; Drop and Add flips
// steps by chance (seeded); Hits and MIDI restart the pattern on the sample of the hit.
// Build (0..1 over Build Time) and Follow (the input level, 0..1) move the slice, repeats, roll, rate and depth. Every
// repeat (or open step) moves the sound to the next place on the Path; Glide, Auto-Pan and Air (distance, rear and
// Doppler) work on the whole wet signal. Stereo keeps the input's stereo; binaural, 5.1 and 7.1 place it with SkSpatial.
// The only latency is the ceiling limiter's 1.5 ms look-ahead. No allocation in process().

#include "BlinkstepAuto.h"
#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkCapture.h"
#include "BlinkstepParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace bks
{
    class Dsp
    {
    public:
        static constexpr int SLOTS = 1;
        static constexpr double kMaxSeconds = 10.0;   // the longest sound kept for the takes
        static constexpr int kVoices = 4;
        static constexpr int kEvents = 8;
        static constexpr int kMaxSteps = 32, kMaxPts = 8;
        enum Event { evStepLevel = 1, evPathPoint = 2, evPathCount = 3 };

        struct View
        {
            int mode = 0, active = 0, seq = 0, step = 0, steps = 16, events = 0;
            uint32_t mask = 0;                           // the gate's open steps in this cycle
            float az = 0, dist = 1, build = 0, gate = 0, level = 0, follow = 0, open = 0, bpm = 120;
            std::array<float, kEvents> evAz {}, evDist {};   // the last places the sound went (newest at (events - 1) % kEvents)
            std::array<std::uint8_t, kMaxSteps> stepLvl {};  // the drawn gate pattern (0..100 per step)
            int nPts = 0; std::array<float, kMaxPts> ptAz {}, ptDist {};   // the drawn path: places in degrees (0 ahead, + to the right) and distance (1 = the ring)
            bool armed = false, recording = false;
            int captures = 0, memVersion = 0;
            // Hands Off: what it chose, and what it heard
            bool autoOn = false, autoHeard = false, autoRise = false;
            int aTrig = 0, aSlice = 0, aRate = 0, aPath = 0, aPattern = 0, aEvery = 0;
            float aBusy = 0, aBuild = 0, aBuildT = 0, aBright = 0, aWidth = 0;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            int n = 1; while (n < (int) (4.0 * sr) + 8) n <<= 1;
            ringN = n; ringMask = n - 1;
            ringL.assign ((size_t) n, 0.0f); ringR.assign ((size_t) n, 0.0f);
            int m = 1; while (m < (int) (0.04 * sr) + 8) m <<= 1;
            airN = m; airMask = m - 1;
            airL.assign ((size_t) m, 0.0); airR.assign ((size_t) m, 0.0);
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            capture.prepare (sr, kMaxSeconds);
            spatial.prepare (sr); bus.n = spatial.channels();
            lim.prepare (sr, 1.5, 80.0, true);
            envFast.set (sr, 0.0008, 0.060); envSlow.set (sr, 0.040, 0.600); envFol.set (sr, 0.005, 0.150);
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = kParams[i].def;
            derive();
            reset();
        }

        void reset()
        {
            std::fill (ringL.begin(), ringL.end(), 0.0f); std::fill (ringR.begin(), ringR.end(), 0.0f);
            std::fill (airL.begin(), airL.end(), 0.0); std::fill (airR.begin(), airR.end(), 0.0);
            widx = 0; airW = 0;
            for (auto& v : voices) v = Voice();
            lim.reset(); capture.reset();
            rng.seed (seed * 2654435761u + 17u);
            pathOff = (int) (seed % 24u);
            envFast.v = envSlow.v = envFol.v = 0.0;
            holdoff = 0; pending = -1; pendingHold = false; freeLeft = 0; lastGrid = INT64_MIN;
            ppq = 0.0; buildT = 0.0; choke = 1.0; built = false;
            gph = 0.0; gOffset = 0.0; gLastStep = INT64_MIN; gCycle = INT64_MIN; gMask = 0; gEnv = 0.0;
            events = 0; panX = 0.0; panY = 1.0; tgtX = 0.0; tgtY = 1.0; apPh = 0.0; lpL = lpR = 0.0;
            dlyNow = dlyTgt = dlyStep = 0.0;
            openS = 0.0; folV = 0.0; tick = 0; holdWas = prm[pHold] > 0.5f; midiHeld = 0;
            modeX = mode == mGate ? 1.0 : 0.0;
            mixDry = dryT; mixWet = wetT; outS = outT; lvl = 0.0;
            curPan = sk::Pan(); haveCur = false;
            controlTick();
        }

        void regenerate (unsigned int s) { seed = s; rng.seed (seed * 2654435761u + 17u); pathOff = (int) (seed % 24u); }

        void setOutput (sk::OutMode m, double lfe)
        {
            if (m != outMode) { outMode = m; spatial.setMode (m); bus.n = spatial.channels(); haveCur = false; }
            spatial.setLfe (lfe);
        }

        void command (int c)
        {
            if (c == cmdArm) { capture.toggle(); return; }
            if (c == cmdStutter) trigger (true, false, true);
        }

        // MIDI (the trigger MIDI): a note starts a stutter, and a held note keeps it repeating; in Gate mode a note restarts the pattern
        void midiEvent (int type, int, int, int d2)
        {
            if (type == 1 && d2 > 0) { ++midiHeld; if (trig == tMidi) trigger (true, true, false); }
            else if (type == 2 || (type == 1 && d2 == 0)) { midiHeld = std::max (0, midiHeld - 1); if (midiHeld == 0) releaseHold(); }
            else if (type == 3) { midiHeld = 0; releaseHold(); }
        }

        int getLatencySamples() const { return lim.latency(); }
        int maxLatencySamples() const { return lim.latency(); }

        void setTransport (double bpm, double hostPpq, bool playing)
        {
            hostBpm = bpm > 20.0 ? bpm : 120.0;
            if (playing && ! wasPlaying) { buildStart(); gOffset = hostPpq / std::max (1.0e-6, gateBeats()); }
            if (playing) ppq = hostPpq;
            wasPlaying = playing;
        }

        void setParams (const float* v)
        {
            if (stagedPending) { stepLvl = stagedLvl; nPts = stagedN; ptAz = stagedAz; ptDist = stagedDist; stagedPending = false; }
            if (std::memcmp (user.data(), v, sizeof (float) * (size_t) kNumParams) == 0) return;
            const bool wasAuto = user[pAuto] > 0.5f;
            for (int i = 0; i < kNumParams; ++i) user[(size_t) i] = v[i];
            const bool isAuto = user[pAuto] > 0.5f;
            if (isAuto && ! wasAuto) { ls.prepare (sr); autoHave = false; autoPend = false; autoClock = 0; autoTick = 0; }
            if (! isAuto) autoHave = false;
            rebuildParams();
        }

        // ---- the sound the takes are rendered from (saved with the session) ----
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

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (! std::isfinite (inL)) inL = 0.0;
            if (! std::isfinite (inR)) inR = 0.0;
            ringL[(size_t) (widx & ringMask)] = (float) inL; ringR[(size_t) (widx & ringMask)] = (float) inR;
            ++widx;
            if ((capture.armed || capture.recording) && capture.process (0.5 * (inL + inR), captureAllowed, mAudio.data(), mMeta.data(), cap)) ++memVersion;

            const double m = 0.5 * (inL + inR);
            const double ef = envFast.process (m), es = envSlow.process (m);
            const double ea = envFol.process (std::max (std::abs (inL), std::abs (inR)));
            folV = sk::clampd ((20.0 * std::log10 (ea + 1.0e-9) + 50.0) / 50.0, 0.0, 1.0);

            if (autoOn)
            {
                ls.feed (inL, inR);
                if (--autoTick <= 0) { autoTick = std::max (1, (int) (0.25 * sr)); autoStep(); }
            }
            ppq += hostBpm / (60.0 * sr);
            buildT += 1.0 / sr;
            if (--tick <= 0) { tick = kTick; controlTick(); }

            // ---- triggers
            if (holdoff > 0) --holdoff;
            const bool holdNow = prm[pHold] > 0.5f;
            if (holdNow && ! holdWas) trigger (true, true, false);
            else if (! holdNow && holdWas && midiHeld == 0) releaseHold();
            holdWas = holdNow;
            if (trig == tGrid)
            {
                const int64_t g = (int64_t) std::floor (ppq / everyBeats + 1.0e-9);
                if (g != lastGrid) { if (lastGrid != INT64_MIN || std::fmod (ppq, everyBeats) < 0.02) trigger (false, false, false); lastGrid = g; }
            }
            else if (trig == tFree) { if (--freeLeft <= 0) { freeLeft = std::max (1, (int) (prm[pEveryMs] * 0.001 * sr)); trigger (false, false, false); } }
            else if (trig == tHits && holdoff == 0 && ef > 1.0e-4)
            {
                const double need = 1.0 + (3.2 - 2.8 * sens);
                if (ef > es * need + 1.0e-3 * (1.0 - sens)) { holdoff = std::max ((int) (0.08 * sr), hitHold); trigger (false, false, true); }
            }
            if (pending >= 0 && --pending < 0) startStutter (pendingHold);

            // ---- the build's end (Choke)
            const bool chokeNow = build > 0.0 && buildEnd == 1 && buildT >= buildTime;
            choke = chokeNow ? std::max (0.0, choke - 1.0 / (0.003 * sr)) : std::min (1.0, choke + 1.0 / (0.003 * sr));

            // ---- the two engines (both only while the 10 ms crossfade between them runs)
            const double xT = mode == mGate ? 1.0 : 0.0;
            if (modeX != xT) modeX = xT > modeX ? std::min (xT, modeX + 1.0 / (0.010 * sr)) : std::max (xT, modeX - 1.0 / (0.010 * sr));
            double sl = 0.0, sr2 = 0.0, rep = 0.0, gl = 0.0, gr = 0.0;
            if (modeX < 1.0) renderStutter (sl, sr2, rep);
            if (modeX > 0.0) { const double g = renderGate(); gl = inL * g; gr = inR * g; }
            double wl = sl * (1.0 - modeX) + gl * modeX, wr = sr2 * (1.0 - modeX) + gr * modeX;
            rep = rep * (1.0 - modeX) + modeX;

            // ---- Follow (Amount, Open)
            double eff = 1.0;
            if (followTo == fAmount || (followTo == fDepth && mode == mStutter)) eff = (1.0 - follow) + follow * folV;
            const double openT = followTo == fOpen && follow > 0.0 && folV < follow ? 1.0 : 0.0;
            openS += (openT - openS) * oCoef;
            eff *= 1.0 - openS;
            rep *= eff;

            // ---- the place: glide, Auto-Pan, Air
            for (auto* r : { &dlyNow }) (void) r;
            dlyNow += dlyStep;
            const double cx = panSmooth;
            panX += (tgtX - panX) * cx; panY += (tgtY - panY) * cx;
            if (air > 0.0)
            {
                airL[(size_t) (airW & airMask)] = wl; airR[(size_t) (airW & airMask)] = wr; ++airW;
                wl = hermAir (airL, dlyNow); wr = hermAir (airR, dlyNow);
                lpL += (1.0 - airLp) * (wl - lpL); lpR += (1.0 - airLp) * (wr - lpR);
                wl = lpL * airGain; wr = lpR * airGain;
            }

            mixDry += (dryT - mixDry) * 0.0033; mixWet += (wetT - mixWet) * 0.0033; outS += (outT - outS) * 0.0033;
            const double dryG = mixDry * (mixMode == 0 ? (1.0 - rep) : 1.0) * outS * choke;
            const double wetG = mixWet * eff * outS * choke;
            for (int k = 0; k < 8; ++k) out[k] = 0.0;
            const double p = sk::clampd (curX, -1.0, 1.0);
            if (outMode == sk::OutMode::stereo)
            {
                double a, b; sk::panGains (p, a, b);
                const double mm = 0.5 * (wl + wr), ss = 0.5 * (wl - wr), keep = 1.0 - std::abs (p);
                out[0] = inL * dryG + (mm * a + ss * keep) * wetG;
                out[1] = inR * dryG + (mm * b - ss * keep) * wetG;
            }
            else
            {
                if (! haveCur) { curPan = tgtPan; haveCur = true; }
                sk::approach (curPan, tgtPan, std::max (0.002, cx), bus.n);
                spatial.begin (bus);
                bus.add (0.5 * (wl + wr) * wetG, curPan);
                bus.dryL = inL * dryG; bus.dryR = inR * dryG;
                double o8[8]; spatial.render (bus, o8);
                for (int k = 0; k < 8; ++k) out[k] = o8[k];
            }
            for (int k = 0; k < 8; ++k) if (! std::isfinite (out[k])) out[k] = 0.0;
            lim.process (out, spatial.outputs());
            lvl = std::max (lvl * 0.9995, std::abs (wl) + std::abs (wr));
        }

        void fillView (View& v) const
        {
            v.mode = mode; v.seq = stutters; v.events = events; v.bpm = (float) hostBpm;
            int act = 0; for (auto& vc : voices) if (vc.on && ! vc.dying) ++act;
            v.active = act;
            v.step = (int) (gLastStep == INT64_MIN ? 0 : ((gLastStep % steps) + steps) % steps); v.steps = steps; v.mask = gMask;
            v.az = (float) std::atan2 (panX, panY); v.dist = (float) std::hypot (panX, panY);
            v.build = (float) (build > 0.0 ? buildCurve() : 0.0);
            v.gate = (float) gEnv; v.level = (float) std::min (1.0, lvl * 1.2); v.follow = (float) folV; v.open = (float) openS;
            v.evAz = evAz; v.evDist = evDist; v.stepLvl = stepLvl; v.nPts = nPts; v.ptAz = ptAz; v.ptDist = ptDist;
            v.autoOn = autoOn; v.autoHeard = autoHave; v.autoRise = lastRead.rising;
            v.aTrig = autoC.trigger; v.aSlice = autoC.slice; v.aRate = autoC.rateIx; v.aPath = autoC.path; v.aPattern = autoC.pattern; v.aEvery = autoC.every;
            v.aBusy = (float) lastRead.onsetRate; v.aBuild = autoC.build; v.aBuildT = autoC.buildTime; v.aBright = (float) lastRead.bright; v.aWidth = (float) lastRead.width;
            v.armed = capture.armed; v.recording = capture.recording; v.captures = capture.captures; v.memVersion = memVersion;
        }

        // the drawn pattern and path (from the window; applied in order on the audio thread)
        void event (int type, float a, float b, float c)
        {
            if (type == evStepLevel) { const int i = (int) a; if (i >= 0 && i < kMaxSteps) stepLvl[(size_t) i] = (std::uint8_t) std::clamp ((int) std::lround (b * 100.0f), 0, 100); }
            else if (type == evPathPoint)
            {
                const int i = (int) a;
                if (i >= 0 && i < kMaxPts) { ptAz[(size_t) i] = std::clamp (b, -180.0f, 180.0f); ptDist[(size_t) i] = std::clamp (c, 0.15f, 1.6f); nPts = std::max (nPts, i + 1); }
            }
            else if (type == evPathCount) nPts = std::clamp ((int) a, 0, kMaxPts);
        }

        // saved with the session: "bks1;" the 32 step levels, then the points as az:dist
        std::string saveExtra() const
        {
            const auto& l = stagedPending ? stagedLvl : stepLvl; const int n = stagedPending ? stagedN : nPts;
            const auto& az = stagedPending ? stagedAz : ptAz; const auto& di = stagedPending ? stagedDist : ptDist;
            std::string s = "bks1;";
            for (int i = 0; i < kMaxSteps; ++i) { s += std::to_string ((int) l[(size_t) i]); s += ','; }
            s += ';'; s += std::to_string (n); s += ';';
            for (int i = 0; i < n; ++i) { s += std::to_string ((int) std::lround (az[(size_t) i] * 10.0f)); s += ':'; s += std::to_string ((int) std::lround (di[(size_t) i] * 100.0f)); s += ','; }
            return s;
        }
        bool loadExtra (const std::string& s)
        {
            if (stagedPending) return false;
            stagedLvl.fill (100); stagedN = 0; stagedAz.fill (0.0f); stagedDist.fill (1.0f);
            if (s.rfind ("bks1;", 0) == 0)
            {
                size_t p = 5; int i = 0;
                auto num = [&] (char stop, bool& ok) { ok = false; size_t q = p; int v = 0, sg = 1; if (q < s.size() && s[q] == '-') { sg = -1; ++q; } while (q < s.size() && s[q] >= '0' && s[q] <= '9') { v = v * 10 + (s[q] - '0'); ++q; ok = true; } if (q < s.size() && s[q] == stop) ++q; else ok = false; p = q; return v * sg; };
                bool ok = true;
                for (; i < kMaxSteps && ok; ++i) { const int v = num (',', ok); if (ok) stagedLvl[(size_t) i] = (std::uint8_t) std::clamp (v, 0, 100); }
                if (p < s.size() && s[p] == ';') ++p;
                const int n = std::clamp (num (';', ok), 0, kMaxPts);
                if (ok) for (int k = 0; k < n; ++k)
                {
                    bool o1, o2; const int a = num (':', o1); const int d = num (',', o2);
                    if (! o1 || ! o2) break;
                    stagedAz[(size_t) k] = (float) a / 10.0f; stagedDist[(size_t) k] = (float) d / 100.0f; stagedN = k + 1;
                }
            }
            stagedPending = true;
            return true;
        }

        // for tests and the editor: is gate step i of a pattern open (before Drop and Add)?
        static bool patternOn (int pattern, int i, int nSteps, unsigned int sd)
        {
            static const int morse[16] = { 1, 0, 1, 0, 1, 0, 0, 0, 1, 1, 1, 0, 1, 1, 1, 0 };
            switch (pattern)
            {
                case gOffbeat: return (i & 1) == 1;
                case gTriplet: return i % 3 != 2;
                case gGallop:  return (i & 3) != 1;
                case gMorse:   return morse[i & 15] != 0;
                case gBroken:  { uint32_t h = (uint32_t) (i + 1) * 2654435761u ^ (sd * 40503u + 0x9e3779b9u); h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; return (i == 0) || (h % 100u) < 60u; }
                default:       (void) nSteps; return true;
            }
        }

    private:
        static constexpr int kTick = 16;

        struct Voice
        {
            bool on = false, dying = false, hold = false, rev = false, tape = false, last = false;
            int64_t start = 0;              // the slice's first sample (absolute index in the ring)
            int k = 0, n = 4;               // which repeat, of how many
            double pos = 0.0, len = 1.0;    // where in this repeat, and its length (output samples)
            double src = 0.0, rate = 1.0;   // the read offset into the slice, and its speed
            double gain = 1.0, die = 1.0, elapsed = 0.0, total = 1.0, pitch = 0.0;
            int colour = 0; double amt = 0.0;
            // colour state
            double lpL = 0, lpR = 0, holdL = 0, holdR = 0, holdAcc = 0, ringPh = 0, ringInc = 0, fc = 0, fq = 0;
            double s1L = 0, s2L = 0, s1R = 0, s2R = 0;
        };

        static double rc (double x) { return 0.5 - 0.5 * std::cos (sk::pi * sk::clampd (x, 0.0, 1.0)); }

        double readRing (const std::vector<float>& b, double absPos) const
        {
            const double newest = (double) (widx - 1), oldest = (double) (widx - ringN + 4);
            absPos = sk::clampd (absPos, oldest, newest);
            const double fl = std::floor (absPos);
            const int64_t i = (int64_t) fl; const double f = absPos - fl;
            const double y0 = b[(size_t) ((i - 1) & ringMask)], y1 = b[(size_t) (i & ringMask)];
            if (i + 1 > widx - 1) return y1 + (y1 - y0) * 0.0;   // the newest sample: nothing after it yet
            const double y2 = b[(size_t) ((i + 1) & ringMask)], y3 = i + 2 > widx - 1 ? y2 : (double) b[(size_t) ((i + 2) & ringMask)];
            const double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            return ((c3 * f + c2) * f + c1) * f + y1;
        }

        double hermAir (const std::vector<double>& b, double d) const
        {
            const double rp = (double) (airW - 1) - d;
            const double fl = std::floor (rp);
            const int64_t i = (int64_t) fl; const double f = rp - fl;
            const double y0 = b[(size_t) ((i - 1) & airMask)], y1 = b[(size_t) (i & airMask)], y2 = b[(size_t) ((i + 1) & airMask)], y3 = b[(size_t) ((i + 2) & airMask)];
            const double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            return ((c3 * f + c2) * f + c1) * f + y1;
        }

        double buildCurve() const { return build <= 0.0 ? 0.0 : std::pow (sk::clampd (buildT / buildTime, 0.0, 1.0), buildExp) * build; }
        double intensK() const { return (prm[pIntensity] - 50.0) / 50.0; }

        double gateBeats() const { return kRateBeats[std::clamp (rateIx, 0, 6)]; }

        void buildStart() { buildT = 0.0; }

        // A trigger: the chance (unless forced), Follow's Open, the Tail, then the stutter. In Gate mode, Hits and MIDI restart the pattern.
        void trigger (bool forced, bool hold, bool restartsBuild)
        {
            if (restartsBuild) buildStart();
            if (mode == mGate)
            {
                if (trig == tHits || trig == tMidi || forced) { gph = 0.0; gOffset = ppq / std::max (1.0e-6, gateBeats()); gLastStep = INT64_MIN; gCycle = INT64_MIN; }
                return;
            }
            if (! forced)
            {
                const double k = intensK();
                const double ch = sk::clampd (prm[pChance] * 0.01 * (1.0 + 0.6 * k) + 0.5 * buildCurve(), 0.0, 1.0);
                if (! rng.chance (ch)) { rng.next(); return; }
                if (openS > 0.5) return;
            }
            pending = (int) (prm[pTail] * 0.001 * sr);
            pendingHold = hold || prm[pHold] > 0.5f || midiHeld > 0;
            if (pending == 0) { pending = -1; startStutter (pendingHold); }
        }

        void releaseHold()
        {
            pendingHold = false;
            for (auto& v : voices) if (v.on && v.hold) { v.hold = false; v.last = true; }
        }

        double sliceSamples() const
        {
            double s = sliceIx >= 8 ? prm[pSliceMs] * 0.001 * sr : kSliceBeats[sliceIx] * 60.0 / hostBpm * sr;
            s *= std::pow (2.0, -0.8 * intensK());
            s *= std::pow (2.0, -3.0 * buildCurve());
            if (followTo == fRate) s *= std::pow (2.0, -2.0 * follow * folV);
            return sk::clampd (s, 0.001 * sr, 2.0 * sr);
        }

        int repeatsNow() const
        {
            const double r = prm[pRepeats] * (1.0 + 0.5 * intensK()) * (1.0 + 2.0 * buildCurve());
            return std::clamp ((int) std::lround (r), 2, 64);
        }

        double rollNow() const { return sk::clampd (prm[pRoll] * 0.01 + 0.3 * intensK() + 0.6 * buildCurve(), 0.0, 1.0); }

        void startStutter (bool hold)
        {
            // the other voices fade out in 3 ms; the oldest is taken if all four are busy
            int slot = -1;
            for (int i = 0; i < kVoices; ++i) { if (voices[(size_t) i].on) voices[(size_t) i].dying = true; else if (slot < 0) slot = i; }
            if (slot < 0)
            {
                double best = -1.0;
                for (int i = 0; i < kVoices; ++i) if (voices[(size_t) i].elapsed > best) { best = voices[(size_t) i].elapsed; slot = i; }
            }
            auto& v = voices[(size_t) slot];
            v = Voice();
            v.on = true; v.hold = hold; v.start = widx - 1; v.k = 0; v.n = repeatsNow();
            v.colour = colour; v.amt = sk::clampd (prm[pColourAmt] * 0.01 + 0.4 * intensK(), 0.0, 1.0);
            v.tape = prm[pPitchMode] > 0.5f; v.pitch = prm[pPitch];
            const double S = sliceSamples();
            v.total = S * v.n;
            v.ringInc = 0.0;
            setupRepeat (v, S);
            hitHold = (int) std::min (4.0 * sr, v.total);
            ++stutters;
        }

        // Each repeat: its length (Roll shortens them over the stutter, which keeps its length, so more repeats fit), its pitch, fade,
        // direction and colour. u is how far through the stutter this repeat starts (0..1).
        void setupRepeat (Voice& v, double S)
        {
            const double u = v.hold ? std::min (1.0, v.elapsed / v.total) : sk::clampd (v.elapsed / v.total, 0.0, 1.0);
            const double minLen = std::min (S, 0.002 * sr);
            double len = v.k == 0 ? S : S * std::pow (minLen / S, rollNow() * u);
            len = std::max (8.0, len);
            if (! v.hold)
            {
                const double left = v.total - v.elapsed;
                if (left < 1.5 * len) len = std::max (8.0, left);   // the last repeat ends where the stutter does
            }
            v.len = len;
            v.pos = 0.0; v.src = 0.0;
            const double steps = std::round (u * (v.n - 1));
            v.rate = v.k == 0 || v.tape ? 1.0 : sk::clampd (std::pow (2.0, v.pitch * steps / 12.0), 0.25, 4.0);
            v.rev = v.k > 0 && rng.chance (prm[pReverse] * 0.01);
            v.gain = std::pow (10.0, -1.5 * (prm[pFade] * 0.01) * u);
            if (v.colour == cFilter)
            {
                v.fc = std::min (0.45 * sr, 250.0 * std::pow (2.0, 5.8 * u) * (0.6 + 0.8 * v.amt));
                v.fq = 0.5 + 2.5 * v.amt;
            }
            if (v.colour == cRing) v.ringInc = sk::twoPi * (40.0 * std::pow (2.0, 4.5 * u) * (0.5 + v.amt)) / sr;
            v.last = ! v.hold && v.elapsed + v.len >= v.total - 0.5;
            panEvent (u);
        }

        void renderStutter (double& L, double& R, double& rep)
        {
            const double edge = std::max (1.0, prm[pEdge] * 0.001 * sr);
            const double dieStep = 1.0 / (0.003 * sr);
            for (auto& v : voices)
            {
                if (! v.on) continue;
                if (v.pos >= v.len)
                {
                    if (v.last) { v.on = false; continue; }
                    ++v.k;
                    setupRepeat (v, sliceSamples());
                }
                // where to read
                double rate = v.rate;
                if (v.tape && v.k > 0) rate = sk::clampd (std::pow (2.0, v.pitch * (v.n - 1) * std::min (1.0, v.elapsed / v.total) / 12.0), 0.25, 4.0);
                double off = v.rev ? (v.len * (v.k == 0 ? 1.0 : v.rate) - 1.0 - v.src) : v.src;
                if (v.colour == cTape && v.k > 0)
                {
                    const double t = v.elapsed / sr;
                    off -= v.amt * 0.0025 * sr * (1.0 + 0.6 * std::sin (sk::twoPi * 0.7 * t) + 0.4 * std::sin (sk::twoPi * 5.5 * t));
                }
                off = std::max (0.0, off);
                double a = readRing (ringL, (double) v.start + off), b = readRing (ringR, (double) v.start + off);
                v.src += rate; v.pos += 1.0; v.elapsed += 1.0;

                // the edges: in at the start of every repeat but the first, out at the end of every repeat
                const double j = v.pos - 1.0;
                double e = rc ((v.len - j) / edge);
                if (v.k > 0) e *= rc (j / edge);
                double pres = 1.0;
                if (v.k == 0) pres = rc (j / edge);
                if (v.last) pres = std::min (pres, rc ((v.len - j) / edge));
                colourise (v, a, b);
                if (v.dying) { v.die -= dieStep; if (v.die <= 0.0) { v.on = false; continue; } }
                const double g = v.gain * e * v.die;
                L += a * g; R += b * g;
                rep = std::max (rep, pres * v.die);
            }
            L = softClip (L); R = softClip (R);
        }

        void colourise (Voice& v, double& a, double& b)
        {
            const double amt = v.amt;
            if (amt <= 0.0) return;
            switch (v.colour)
            {
                case cTape:
                {
                    const double c = sk::lpCoef (18000.0 - 15000.0 * amt, sr);
                    v.lpL = c * v.lpL + (1.0 - c) * a; v.lpR = c * v.lpR + (1.0 - c) * b;
                    const double dr = 1.0 + 1.5 * amt;
                    a = std::tanh (v.lpL * dr) / dr; b = std::tanh (v.lpR * dr) / dr;
                    break;
                }
                case cDigital:
                {
                    v.holdAcc += 1.0;
                    const double hold = 1.0 + amt * 23.0;
                    if (v.holdAcc >= hold) { v.holdAcc -= hold; v.holdL = a; v.holdR = b; }
                    const double q = std::pow (2.0, 15.0 - 11.0 * amt);
                    a = std::round (v.holdL * q) / q; b = std::round (v.holdR * q) / q;
                    break;
                }
                case cFilter:
                {
                    // a state-variable band pass climbing with each repeat, mixed by Colour Amount
                    const double f = 2.0 * std::sin (sk::pi * std::min (v.fc, sr * 0.16) / sr), q = 1.0 / v.fq;
                    const double hL = a - v.s2L - q * v.s1L; v.s1L += f * hL; v.s2L += f * v.s1L;
                    const double hR = b - v.s2R - q * v.s1R; v.s1R += f * hR; v.s2R += f * v.s1R;
                    const double bpL = v.s1L * (1.0 + v.fq * 0.4), bpR = v.s1R * (1.0 + v.fq * 0.4);
                    a += amt * (bpL - a); b += amt * (bpR - b);
                    break;
                }
                case cRing:
                {
                    v.ringPh += v.ringInc; if (v.ringPh > sk::twoPi) v.ringPh -= sk::twoPi;
                    const double s = std::sin (v.ringPh);
                    a += amt * (a * s - a); b += amt * (b * s - b);
                    break;
                }
                default: break;
            }
        }

        // the gate value now, 0..1 (1 = open)
        double renderGate()
        {
            const double k = intensK();
            const double bc = buildCurve();
            double mult = 1.0;
            const bool free = rateIx >= 7;
            if (bc > 0.0) mult *= free ? std::pow (2.0, 3.0 * bc) : std::pow (2.0, std::floor (3.0 * bc + 1.0e-6));
            if (followTo == fRate && follow > 0.0) mult *= std::pow (2.0, 2.0 * follow * folV);
            if (! free && mult == 1.0 && wasPlaying) gph = ppq / gateBeats() - gOffset;
            else
            {
                const double stepsPerSec = free ? prm[pGateHz] : hostBpm / 60.0 / gateBeats();
                gph += stepsPerSec * mult / sr;
            }
            const int64_t s = (int64_t) std::floor (gph + 1.0e-9);
            const int64_t cyc = s >= 0 ? s / steps : -((-s + steps - 1) / steps);
            if (cyc != gCycle) { gCycle = cyc; newCycle(); }
            const int si = (int) (s - cyc * steps);
            const bool on = (gMask >> si) & 1u;
            const double stepLv = pattern == gDrawn ? (stepLvl[(size_t) (si & (kMaxSteps - 1))] > 3 ? stepLvl[(size_t) (si & (kMaxSteps - 1))] * 0.01 : 1.0) : 1.0;   // a step the chance turned on opens fully
            if (s != gLastStep)
            {
                gLastStep = s;
                if (on && stepPan) panEvent (steps > 1 ? (double) si / (double) (steps - 1) : 0.0);
            }
            const double frac = gph - std::floor (gph + 1.0e-9);
            const double tgt = on && frac < 0.55 ? stepLv : 0.0;
            const double atk = std::max (0.5, prm[pAttack] * (1.0 - 0.3 * std::max (0.0, k))) * 0.001 * sr, relS = prm[pRelease] * 0.001 * sr;
            gEnv = tgt > gEnv ? std::min (1.0, gEnv + 1.0 / atk) : std::max (0.0, gEnv - 1.0 / std::max (1.0, relS));
            double depth = sk::clampd (prm[pDepth] * 0.01 + 0.3 * k, 0.0, 1.0);
            depth += (1.0 - depth) * bc;
            if (followTo == fDepth && follow > 0.0) depth *= (1.0 - follow) + follow * folV;
            return 1.0 - depth * (1.0 - rc (gEnv));
        }

        void newCycle()
        {
            uint32_t mk = 0;
            sk::Rng r; r.seed (seed * 2654435761u ^ (uint32_t) (gCycle * 40503 + 7));
            const double ch = prm[pGateChance] * 0.005;
            for (int i = 0; i < steps && i < 32; ++i)
            {
                bool on = pattern == gDrawn ? stepLvl[(size_t) i] > 3 : patternOn (pattern, i, steps, seed);
                if (ch > 0.0 && r.chance (ch)) on = ! on;
                if (on) mk |= (1u << i);
            }
            gMask = mk;
        }

        // the sound moves to its next place (u: how far through the stutter, or the gate cycle, 0..1)
        void panEvent (double u)
        {
            const int e = events + pathOff;   // the seed picks where on the path a stutter starts
            double az = 0.0, d = 1.0;
            switch (path)
            {
                case aPingPong: az = (e & 1) ? 90.0 : -90.0; break;
                case aCircle:   az = -90.0 + 45.0 * (double) (e % 8); break;
                case aJump:     az = rng.range (-90.0, 90.0); break;
                case aScatter:  az = rng.range (-170.0, 170.0); d = rng.range (0.5, 1.6); break;
                case aSweep:    az = -90.0 + 180.0 * u; break;
                case aFlyBy:    az = -80.0 + 160.0 * u; d = 0.35 + 1.15 * std::abs (2.0 * u - 1.0); break;
                case aSpiral:   az = -90.0 + 60.0 * (double) (e % 6); d = 1.5 - 1.2 * u; break;
                case aDrawn:
                    if (nPts > 0) { const int k = e % nPts; az = (double) ptAz[(size_t) k]; d = (double) ptDist[(size_t) k]; }
                    else az = (e & 1) ? 90.0 : -90.0;
                    break;
                default: break;
            }
            if (path != aDrawn) az *= width;   // a drawn path is where you put it (Width 0 still keeps the sound in front)
            const double r = az * sk::pi / 180.0;
            tgtX = d * std::sin (r); tgtY = d * std::cos (r);
            if (width <= 0.0) { tgtX = 0.0; tgtY = 1.0; }
            evAz[(size_t) (events % kEvents)] = (float) r; evDist[(size_t) (events % kEvents)] = (float) d;
            ++events;
        }

        // the settings the engine runs on: yours, with the hands-off choice written over what it decides
        void rebuildParams()
        {
            prm = user;
            autoOn = user[pAuto] > 0.5f;
            if (autoOn && autoHave) autop::apply (autoC, prm.data(), (int) std::lround (user[pMode]));
            derive();
        }

        // every quarter second: listen, decide, and change the settings once the same choice has come twice (so it does not flicker)
        void autoStep()
        {
            autoClock += 0.25;
            if (ls.riseStarted()) buildStart();
            lastRead = ls.reading();
            if (lastRead.silent) return;
            const double V = user[pAutoVar] * 0.01, E = user[pAutoAmt] * 0.01;
            const double period = 6.0 + (1.0 - V) * 30.0;
            const unsigned int epoch = V > 0.05 ? (unsigned int) std::floor (autoClock / period) : 0u;
            const auto c = autop::decide (lastRead, E, V, (int) std::lround (user[pMode]), wasPlaying, false, seed * 31u + epoch);
            if (! autoHave) { autoC = c; autoHave = true; autoPend = false; rebuildParams(); return; }
            if (c == autoC) { autoPend = false; return; }
            if (autoPend && c == pendC) { autoC = c; autoPend = false; rebuildParams(); }
            else { pendC = c; autoPend = true; }
        }

        void derive()
        {

            mode = (int) std::lround (prm[pMode]);
            const int nt = (int) std::lround (prm[pTrigger]);
            if (nt != trig) { trig = nt; lastGrid = INT64_MIN; freeLeft = 0; }
            everyBeats = kEveryBeats[std::clamp ((int) std::lround (prm[pEvery]), 0, 4)];
            sens = prm[pSens] * 0.01;
            sliceIx = std::clamp ((int) std::lround (prm[pSlice]), 0, 8);
            colour = std::clamp ((int) std::lround (prm[pColour]), 0, kNumColours - 1);
            pattern = std::clamp ((int) std::lround (prm[pPattern]), 0, kNumPatterns - 1);
            const int ns = kStepsCount[std::clamp ((int) std::lround (prm[pSteps]), 0, 3)];
            if (ns != steps) { steps = ns; gCycle = INT64_MIN; }
            const int nr = std::clamp ((int) std::lround (prm[pGateRate]), 0, 7);
            if (nr != rateIx) { rateIx = nr; if (nr < 7) gOffset = ppq / gateBeats() - gph; }
            stepPan = prm[pStepPan] > 0.5f;
            buildExp = 1.5 * std::pow (2.0, (double) prm[pBuildCurve] / 50.0);
            build = prm[pBuild] * 0.01; buildTime = std::max (0.05, (double) prm[pBuildTime]); buildEnd = (int) std::lround (prm[pBuildEnd]);
            follow = prm[pFollow] * 0.01; followTo = std::clamp ((int) std::lround (prm[pFollowTo]), 0, 4);
            path = std::clamp ((int) std::lround (prm[pPath]), 0, kNumPaths - 1);
            width = prm[pWidth] * 0.01; air = prm[pAir] * 0.01;
            mixMode = (int) std::lround (prm[pMixMode]);
            dryT = prm[pDry] * 0.01; wetT = prm[pWet] * 0.01; outT = sk::dbToLin (prm[pOutput]);
            lim.setCeiling (sk::dbToLin (prm[pCeiling]));
            oCoef = 1.0 - sk::timeCoef (0.020, sr);
        }

        void controlTick()
        {
            const double k = intensK();
            // glide (faster with Intensity, and with Follow's Pan Speed)
            double gt = 0.0005 + std::pow (prm[pGlide] * 0.01, 2.0) * 0.3;
            gt *= std::pow (2.0, -k);
            if (followTo == fPanSpeed) gt *= 1.0 - 0.8 * follow * folV;
            panSmooth = 1.0 - sk::timeCoef (std::max (0.0003, gt), sr);
            // Auto-Pan on top of the path
            double x = panX, y = panY;
            const double ap = prm[pApDepth] * 0.01;
            if (ap > 0.0)
            {
                double rate = prm[pApRate] * std::pow (2.0, 0.5 * k);
                if (followTo == fPanSpeed) rate *= 1.0 + 3.0 * follow * folV;
                apPh += rate * kTick / sr; apPh -= std::floor (apPh);
                const double d = std::max (0.3, std::hypot (x, y));
                const double az = std::atan2 (x, y) + ap * (sk::pi * 0.5) * std::sin (sk::twoPi * apPh) * std::max (0.0, width);
                x = d * std::sin (az); y = d * std::cos (az);
            }
            curX = x; curY = y;
            const double d = std::max (0.3, std::hypot (x, y)), az = std::atan2 (x, y);
            // Air: far and rear places are darker and quieter; the distance is a delay (Doppler)
            if (air > 0.0)
            {
                const double rear = std::max (0.0, -y / d), far = sk::clampd ((d - 0.3) / 1.3, 0.0, 1.0);
                airGain = std::min (2.0, std::pow (1.0 / d, 0.8 * air)) * sk::dbToLin (-6.0 * air * rear);
                airLp = sk::lpCoef (std::max (1500.0, 20000.0 * (1.0 - air * (0.6 * far + 0.3 * rear))), sr);
                dlyTgt = 1.0 + air * d * 0.010 * sr;
            }
            else { airGain = 1.0; airLp = 0.0; dlyTgt = 1.0; }
            dlyStep = (dlyTgt - dlyNow) / (double) kTick;
            if (outMode != sk::OutMode::stereo)
            {
                double gl, gr; sk::panGains (sk::clampd (x, -1.0, 1.0), gl, gr);
                spatial.place (tgtPan, az, 0.0, gl, gr);
            }
        }

        static double softClip (double v) { const double a = std::abs (v); return a <= 1.0 ? v : (v < 0 ? -1.0 : 1.0) * (1.0 + std::tanh (a - 1.0)); }

        double sr = 48000.0;
        std::array<float, kNumParams> prm {}, user {};
        autop::Listener ls; autop::Choice autoC, pendC; autop::Reading lastRead; bool autoOn = false, autoHave = false, autoPend = false; double autoClock = 0.0; int autoTick = 0;
        std::vector<float> ringL, ringR;
        int ringN = 0; int64_t ringMask = 0, widx = 0;
        std::vector<double> airL, airR;
        int airN = 0; int64_t airMask = 0, airW = 0;
        std::array<Voice, kVoices> voices {};
        sk::Env envFast, envSlow, envFol;
        sk::Rng rng;
        sk::Limiter lim;
        sk::Spatial spatial; sk::Bus bus; sk::Pan tgtPan, curPan; bool haveCur = false;
        sk::OutMode outMode = sk::OutMode::stereo;
        sk::Capture capture;
        std::vector<float> mAudio, mMeta;
        int cap = 0, memVersion = 0; bool captureAllowed = true;
        unsigned int seed = 1;

        int mode = 0, trig = -1, sliceIx = 3, colour = 0, pattern = 0, steps = 16, rateIx = 3, buildEnd = 0, followTo = 0, path = 0, mixMode = 0;
        bool stepPan = true, wasPlaying = false, holdWas = false, pendingHold = false, built = false;
        double everyBeats = 4.0, sens = 0.55, buildExp = 1.5, build = 0.0, buildTime = 4.0, follow = 0.0, width = 0.7, air = 0.0;
        double dryT = 1.0, wetT = 1.0, outT = 1.0, mixDry = 1.0, mixWet = 1.0, outS = 1.0;
        double hostBpm = 120.0, ppq = 0.0, buildT = 0.0, choke = 1.0, modeX = 0.0, oCoef = 0.001;
        int pathOff = 0, holdoff = 0, pending = -1, freeLeft = 0, hitHold = 0, tick = 0, midiHeld = 0, stutters = 0, events = 0;
        int64_t lastGrid = INT64_MIN;
        double gph = 0.0, gOffset = 0.0, gEnv = 0.0; int64_t gLastStep = INT64_MIN, gCycle = INT64_MIN; uint32_t gMask = 0;
        double panX = 0.0, panY = 1.0, tgtX = 0.0, tgtY = 1.0, curX = 0.0, curY = 1.0, panSmooth = 0.01, apPh = 0.0;
        double airGain = 1.0, airLp = 0.0, lpL = 0.0, lpR = 0.0, dlyNow = 1.0, dlyTgt = 1.0, dlyStep = 0.0;
        double openS = 0.0, folV = 0.0, lvl = 0.0;
        std::array<float, kEvents> evAz {}, evDist {};
        std::array<std::uint8_t, kMaxSteps> stepLvl = [] { std::array<std::uint8_t, kMaxSteps> a {}; a.fill (100); return a; }();
        int nPts = 0; std::array<float, kMaxPts> ptAz {}, ptDist = [] { std::array<float, kMaxPts> a {}; a.fill (1.0f); return a; }();
        std::array<std::uint8_t, kMaxSteps> stagedLvl {}; int stagedN = 0; std::array<float, kMaxPts> stagedAz {}, stagedDist {}; bool stagedPending = false;
    };
}
