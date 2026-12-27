#pragma once

// Blinkstep DSP (plain C++, 0.7.0): a playback buffer that fails. The input goes into a ring; a disc of 16 sectors turns
// over it (locked to the song, free, or restarted by hits), and each sector may be bad. An effect only: silence in is
// silence out, and at Damage 0 the output is the input to the bit (after the limiter's 1.5 ms).
//
// THE PLAN. Every sector has a rank (1 of 16, by the seed: fills and off-beats go bad first, the downbeat last). Damage is
// how many ranks are bad, so turning it up keeps the glitches you hear and adds more; how far Damage is past a sector's
// rank is its severity (longer, finer, further, deeper). The plan is a pure function of the seed, the sector and the turn:
// the same bar always breaks the same way, whatever the block size. Vary swaps some sectors from turn to turn (little on
// turns 2 and 3, all of it on turn 4); Keep holds one turn.
//
// THREE LANES, in this order:
//   head     Skip (Stuck, Ratchet, Jump, Crawl) and Drag (Tape Stop, Slew, Intervals, Reverse, Scrub): where the read head
//            is, as a function of the time in the glitch. Any jump in it is found by looking, crossfaded over the Ticks
//            time, and ticks (a short ring as loud as the sound itself).
//   corrupt  Crush, Scramble, Wrong Law, Frames: the quality, with the loudness held to what went in.
//   drop     Dead, Chop, Held, Packets: gaps and hanging frames.
// A sector has one failure; over Damage 45 the other lanes join in, which is what makes 100 a collapse.
//
// THROW. Each jump goes to another place: a pan in stereo (the input's stereo kept in the middle), round the listener in
// binaural, 5.1 and 7.1 (SkSpatial). No allocation in process().

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkCapture.h"
#include "BlinkstepParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace bks
{
    enum HeadMode { hStuck = 0, hRatchet, hJump, hCrawl, hStop, hSlew, hTones, hReverse, hScrub, kNumHead };
    enum DropMode { dDead = 0, dChop, dHeld, dPackets, kNumDrop };
    enum CorMode  { xCrush = 0, xScramble, xLaw, xFrames, kNumCor };
    inline const char* const kHeadNames[kNumHead] = { "Stuck", "Ratchet", "Jump", "Crawl", "Tape stop", "Slew", "Intervals", "Reverse", "Scrub" };
    inline const char* const kDropNames[kNumDrop] = { "Dead", "Chop", "Held", "Packets" };
    inline const char* const kCorNames[kNumCor]   = { "Crush", "Scramble", "Wrong law", "Frames" };

    class Dsp
    {
    public:
        static constexpr int SLOTS = 1;
        static constexpr double kMaxSeconds = 10.0;   // the longest sound kept for the takes
        static constexpr int kBins = 256;             // the disc's picture: 16 per sector

        struct View
        {
            std::array<std::uint8_t, kBins> level {}, fam {};   // what came out, bin by bin round the disc, and what broke it (bits: 1 skip, 2 drag, 4 drop, 8 corrupt)
            std::array<std::uint8_t, kSteps> plan {}, sev {};   // the sectors that will break this turn, and how badly (0..100)
            float phase = 0, head = 0;                          // the disc's position and the read head's, in turns (0..1; the head may be anywhere)
            float az = 0, thrown = 0;                           // where the sound is (radians, 0 ahead, + right) and how far off the middle (0..1)
            float level01 = 0, activity = 0, bpm = 120;
            int headMode = -1, dropMode = -1, corMode = -1;     // what is happening now
            int piece = 0, div = 1, jumps = 0, turn = 0;
            bool frozen = false, kept = false, forced = false, open = true;
            bool armed = false, recording = false;
            int captures = 0, memVersion = 0;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            int n = 1; while (n < (int) (5.0 * sr)) n <<= 1;
            ringN = n; ringMask = n - 1;
            ringL.assign ((size_t) n, 0.0f); ringR.assign ((size_t) n, 0.0f);
            int m = 1; while (m < (int) (0.3 * sr)) m <<= 1;
            outMask = m - 1;
            outL.assign ((size_t) m, 0.0f); outR.assign ((size_t) m, 0.0f);
            frL.assign ((size_t) (0.06 * sr) + 64, 0.0f); frR = frL;
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            capture.prepare (sr, kMaxSeconds); capture.setTidy (true);
            spatial.prepare (sr); bus.n = spatial.channels();
            lim.prepare (sr, 1.5, 80.0, true);
            envFast.set (sr, 0.0008, 0.060); envSlow.set (sr, 0.040, 0.600);
            levEnv.set (sr, 0.001, 0.250);
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = kParams[i].def;
            derive();
            reset();
        }

        void reset()
        {
            std::fill (ringL.begin(), ringL.end(), 0.0f); std::fill (ringR.begin(), ringR.end(), 0.0f);
            std::fill (outL.begin(), outL.end(), 0.0f); std::fill (outR.begin(), outR.end(), 0.0f);
            widx = 0; ow = 0;
            head = Ev(); drop = Ev(); cor = Ev();
            lim.reset(); capture.reset(); spatial.reset();
            envFast.v = envSlow.v = levEnv.v = 0.0;
            ppq = 0.0; stepPos = 0.0; stepNo = 0; lastStep = INT64_MIN; openSteps = 0; hits = 0; holdoff = 0; presses = 0;
            midiHeld = 0; midiFam = -1; glitchWas = false; forcing = false;
            frozen = false; fzStart = 0; fzLen = 1; fzT = 0; fzMore = 0; heard = -1;
            lastPos = 0.0; lastRate = 1.0; prevPos = 0.0; prevRate = 1.0; fadeLeft = 0; prevGain = headGain = wasGain = 1.0; headRes.clear(); holdRes.clear(); headL = headR = heldL = heldR = 0.0; holdFade = 0; sinceJump = 1 << 20; primed = false;
            tk1 = tk2 = tkGain = 0.0;
            gate = 1.0; hx = 0.0; qx = 0.0; dSeen = -1; holdT = 0; corClear();
            panP = 0.0; panT = 0.0; azT = 0.0; surX = 0.0; surT = 0.0; wasPlace = -1; haveCur = false; tgtPan = curPan = sk::Pan();
            mixS = mixT; outS = outT; act = 0.0; lvl = 0.0; jumps = 0;
            stepPeak.fill (0.0f); peakNow = 0.0f;
            binLevel.fill (0); binFam.fill (0); binNow = -1; binPk = 0.0f; binF = 0;
            plansFor = INT64_MIN;
            keptLatch = -1;
        }

        void regenerate (unsigned int s) { seed = s; plansFor = INT64_MIN; }

        void setOutput (sk::OutMode m, double lfe)
        {
            if (m != outMode) { outMode = m; spatial.setMode (m); bus.n = spatial.channels(); haveCur = false; }
            spatial.setLfe (lfe);
        }

        void command (int c) { if (c == cmdArm) capture.toggle(); }

        // A held note is GLITCH held down; its name picks the failure (C to D skip, D# to F drag, F# to G# drop, A to B corrupt)
        void midiEvent (int type, int, int d1, int d2)
        {
            if (type == 1 && d2 > 0) { ++midiHeld; midiFam = std::clamp ((d1 % 12) / 3, 0, 3); midiSev = 0.35 + 0.65 * d2 / 127.0; pressNow = true; }
            else if (type == 2 || (type == 1 && d2 == 0)) midiHeld = std::max (0, midiHeld - 1);
            else if (type == 3) midiHeld = 0;
        }

        int getLatencySamples() const { return lim.latency(); }
        int maxLatencySamples() const { return lim.latency(); }

        void setTransport (double bpm, double hostPpq, bool playing)
        {
            hostBpm = std::isfinite (bpm) && bpm > 20.0 ? std::min (bpm, 999.0) : 120.0;
            if (playing && std::isfinite (hostPpq)) ppq = hostPpq;
            if (playing && ! wasPlaying) { lastStep = INT64_MIN; if (clockIx >= 6 || startOn == sHits) { stepPos = 0.0; stepNo = 0; } }
            wasPlaying = playing;
            sectorLen();
        }

        void setParams (const float* v)
        {
            if (std::memcmp (prm.data(), v, sizeof (float) * (size_t) kNumParams) == 0) return;
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            derive();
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
            if (capture.process (0.5 * (inL + inR), captureAllowed, mAudio.data(), mMeta.data(), cap)) ++memVersion;

            // ---- the buffer: recording, or (Freeze) the last few sectors going round
            // (a Freeze that is on already, in a session opened again or a bounce, waits until it has a full length of sound to catch)
            if (heard < 0 && std::max (std::abs (inL), std::abs (inR)) > 1.0e-3) heard = widx;
            if (freezeT != frozen && (! freezeT || (heard >= 0 && widx - heard >= freezeLength()))) setFrozen (freezeT);
            if (! frozen || fzMore > 0)   // (a moment more after the freeze, so the seam of the loop has sound to fade into)
            {
                if (frozen) --fzMore;
                ringL[(size_t) (widx & ringMask)] = (float) inL; ringR[(size_t) (widx & ringMask)] = (float) inR;
                ++widx;
            }
            const double base = frozen ? (double) (fzStart + fzT) : (double) (widx - 1);

            // ---- the clock, the hits, the hand
            const double m = 0.5 * (inL + inR);
            const double ef = envFast.process (m), es = envSlow.process (m);
            if (holdoff > 0) --holdoff;
            bool hit = false;
            if (startOn == sHits && holdoff == 0 && ef > 2.0e-4 && ef > es * (4.2 - 2.8 * sens) + 1.0e-3 * (1.0 - sens)) { hit = true; holdoff = (int) (0.07 * sr); }
            tickClock (base, hit);
            const bool gl = glitchT || midiHeld > 0;
            if ((glitchT && ! glitchWas) || pressNow) press (base);
            glitchWas = glitchT; pressNow = false; forcing = gl;

            // ---- the read head
            double L, R;
            const double pos = headAt (base);
            if (! primed) { lastPos = pos; lastRate = 1.0; primed = true; }
            const double want = lastPos + lastRate;
            if (std::abs (pos - want) > 8.0)
            {
                if (fadeLeft > 0) headRes.start = true;   // (a jump in the middle of a fade: what was playing is a mixture, so the step is carried too)
                prevPos = want; prevRate = sk::clampd (lastRate, -2.0, 2.0); prevGain = wasGain; fadeLeft = fadeLen;
                fireTick(); sinceJump = 0; ++jumps; lastRate = 1.0;
            }
            else { ++sinceJump; lastRate = pos - lastPos; if (sinceJump == 1) lastRate = sk::clampd (lastRate, -4.0, 4.0); }
            lastPos = pos;
            if (! head.on) headGain = 1.0;
            wasGain = headGain;
            const bool clean = ! head.on && ! frozen && fadeLeft == 0;
            if (clean) { L = inL; R = inR; }
            else
            {
                read (pos, L, R); L *= headGain; R *= headGain;
                if (fadeLeft > 0)
                {
                    double a, b; read (prevPos, a, b); prevPos += prevRate;
                    const double x = rc ((double) fadeLeft / (double) fadeLen);
                    L += (a * prevGain - L) * x; R += (b * prevGain - R) * x;
                    headRes.run (L, R, headL, headR, x);
                    --fadeLeft;
                }
            }
            headL = L; headR = R;
            const double lev = levEnv.process (std::max (std::abs (L), std::abs (R)));
            if (tkGain > 1.0e-6)
            {
                const double y = tkA * tk1 - tkB * tk2; tk2 = tk1; tk1 = y; tkGain *= tkQ;
                L += y; R += y;
                if (tkGain <= 1.0e-6) tk1 = tk2 = 0.0;
            }
            if (frozen && ++fzT >= fzLen) fzT = 0;

            // ---- a hanging frame, bad data, gaps
            outL[(size_t) (ow & outMask)] = (float) L; outR[(size_t) (ow & outMask)] = (float) R; ++ow;
            double gT = 1.0;
            if (drop.on) gT = dropLane (L, R);
            else { hold (false, L, R); dSeen = -1; }
            if (cor.on || qx > 0.0) corruptLane (L, R, lev);
            const double gs = 1.0 / (double) fadeLen;
            gate = gT > gate ? std::min (gT, gate + gs) : std::max (gT, gate - gs);
            if (gate < 1.0) { const double g = rc (gate); L *= g; R *= g; }

            // ---- the place
            const bool busy = head.on || drop.on || cor.on || fadeLeft > 0 || qx > 0.0 || hx > 0.0 || gate < 1.0;
            place (busy);
            panP += (panT - panP) * panC; if (std::abs (panT - panP) < 1.0e-5) panP = panT;
            mixS += (mixT - mixS) * 0.0033; if (std::abs (mixT - mixS) < 1.0e-6) mixS = mixT;
            outS += (outT - outS) * 0.0033; if (std::abs (outT - outS) < 1.0e-7) outS = outT;
            for (int k = 0; k < 8; ++k) out[k] = 0.0;
            const bool still = ! busy && ! frozen;
            if (outMode == sk::OutMode::stereo)
            {
                if (still && panP == 0.0) { out[0] = inL * outS; out[1] = inR * outS; }
                else
                {
                    double wl = L, wr = R;
                    if (panP != 0.0)
                    {
                        double a, b; sk::panGains (panP, a, b);
                        const double mm = 0.5 * (L + R), ss = 0.5 * (L - R) * (1.0 - std::abs (panP));
                        wl = mm * a + ss; wr = mm * b - ss;
                    }
                    out[0] = (inL + (wl - inL) * mixS) * outS; out[1] = (inR + (wr - inR) * mixS) * outS;
                }
            }
            else
            {
                surX += (surT - surX) * panC; if (std::abs (surT - surX) < 1.0e-5) surX = surT;
                if (! haveCur) { curPan = tgtPan; haveCur = true; }
                spatial.begin (bus);
                if (still && surX == 0.0) { bus.dryL = inL * outS; bus.dryR = inR * outS; }
                else
                {
                    sk::approach (curPan, tgtPan, panC, bus.n);
                    bus.add (0.5 * (L + R) * surX * mixS * outS, curPan);
                    const double k = 1.0 - surX;
                    bus.dryL = (inL * (1.0 - mixS) + L * k * mixS) * outS; bus.dryR = (inR * (1.0 - mixS) + R * k * mixS) * outS;
                }
                double o8[8]; spatial.render (bus, o8);
                for (int k = 0; k < 8; ++k) out[k] = o8[k];
            }
            for (int k = 0; k < 8; ++k) if (! std::isfinite (out[k])) out[k] = 0.0;
            const float pk = (float) std::max (std::abs (L), std::abs (R));
            lim.process (out, spatial.outputs());

            // ---- the picture
            peakNow = std::max (peakNow, (float) std::max (std::abs (inL), std::abs (inR)));
            const bool bad = head.on || drop.on || cor.on;
            act += ((bad ? 1.0 : 0.0) - act) * actC;
            lvl = std::max (lvl * levRel, (double) pk);
            const int bin = binOf();
            if (bin != binNow) { flushBin(); binNow = bin; binPk = 0.0f; binF = 0; }
            binPk = std::max (binPk, pk); binF |= famNow();

            // ---- time
            ppq += beatInc;
            if (clockIx >= 6 || startOn == sHits) stepPos += 1.0 / secLen;
        }

        void fillView (View& v) const
        {
            v.level = binLevel; v.fam = binFam;
            for (int i = 0; i < kSteps; ++i)
            {
                const auto& p = plans[(size_t) i];
                const bool on = plansFor != INT64_MIN && willBreak (p);
                v.plan[(size_t) i] = on ? famBits (p, severity (p)) : (std::uint8_t) 0; v.sev[(size_t) i] = on ? (std::uint8_t) std::lround (100.0 * severity (p)) : (std::uint8_t) 0;
            }
            const double ph = phase16();
            v.phase = (float) (ph / kSteps);
            const double base = frozen ? (double) (fzStart + fzT) : (double) (widx - 1);
            v.head = (float) ((ph - (base - lastPos) / secLen) / kSteps);
            v.az = (float) azT; v.thrown = (float) (outMode == sk::OutMode::stereo ? std::abs (panP) : surX * thr);
            v.level01 = (float) std::min (1.0, lvl); v.activity = (float) act; v.bpm = (float) hostBpm;
            v.headMode = head.on ? head.mode : -1; v.dropMode = drop.on ? drop.mode : -1; v.corMode = cor.on ? cor.mode : -1;
            v.piece = head.on ? head.piece : (drop.on ? drop.piece : 0); v.div = head.on ? head.div : (drop.on ? drop.div : 1); v.jumps = jumps;
            v.turn = turnNow(); v.frozen = frozen; v.kept = keepOn; v.forced = forcing; v.open = startOn == sClock || (startOn == sHits && openSteps > 0);
            v.armed = capture.armed; v.recording = capture.recording; v.captures = capture.captures; v.memVersion = memVersion;
        }

        // For the takes and the tests: the rank of a sector (0 breaks first, 15 last) in turn 0 of this seed, and whether it breaks now
        int rankOf (int64_t step) { makePlans (step >= 0 ? step / kSteps : -((-step + kSteps - 1) / kSteps)); return plans[(size_t) (step & (kSteps - 1))].rank; }
        bool breaksAt (int64_t step) { rankOf (step); return willBreak (plans[(size_t) (step & (kSteps - 1))]); }
        double sectorSamples() const { return secLen; }
        double activityNow() const { return act; }
        bool badNow() const { return head.on || drop.on || cor.on; }
        // the tests: every sector is this one failure (lane 0 head, 1 drop, 2 corrupt; lane -1 = off)
        void testOnly (int lane, int mode) { tLane = lane; tMode = mode; }

    private:
        struct Plan
        {
            int rank = 0; double t = 1.0;            // breaks when the density is over t
            int fam = 0; uint32_t h = 1;             // its failure, and the die for everything else in it
            int hMode = 0, dMode = 0, cMode = 0; double t2h = 1, t2d = 1, t2c = 1; int hFam = 0;
        };
        struct Ev
        {
            bool on = false, forced = false; int mode = 0, div = 1, piece = 0, k1 = 1, k2 = 1, n = 1;
            double t = 0.0, T = 1.0, S = 1.0, start = 0.0, sev = 0.5, u = 0.5; uint32_t h = 1;
            std::array<double, 4> rate { 1.0, 1.0, 1.0, 1.0 };
        };

        static uint32_t mixH (uint32_t a, uint32_t b)
        {
            uint32_t h = a * 2654435761u ^ (b + 0x9e3779b9u + (a << 6) + (a >> 2));
            h ^= h >> 16; h *= 0x7feb352du; h ^= h >> 15; h *= 0x846ca68bu; h ^= h >> 16;
            return h;
        }
        static double u01 (uint32_t h, uint32_t salt) { return (double) (mixH (h, salt) >> 8) * (1.0 / 16777216.0); }
        static double rc (double x) { return x <= 0.0 ? 0.0 : (x >= 1.0 ? 1.0 : x * x * (3.0 - 2.0 * x)); }

        // The step left over when something jumps from a mixture: it starts as what was playing and dies away with the fade
        struct Residue
        {
            double l = 0.0, r = 0.0; bool start = false;
            void run (double& L, double& R, double wasL, double wasR, double x)
            {
                if (start) { l = wasL - L; r = wasR - R; start = false; }
                L += l * x; R += r * x;
                if (x <= 0.0) l = r = 0.0;
            }
            void clear() { l = r = 0.0; start = false; }
        };

        //---------------------------------------------------------------------- the hand-shaped curves of Damage
        double density() const { return dens; }
        double severity (const Plan& p) const { return sk::clampd (0.55 * std::pow (dmg, 1.4) + 0.6 * std::max (0.0, dens - p.t) + 0.08, 0.0, 1.0); }
        double second() const { return dmg <= 0.45 ? 0.0 : 0.9 * std::pow ((dmg - 0.45) / 0.55, 1.4); }
        bool willBreak (const Plan& p) const { return p.t < dens; }

        std::uint8_t famBits (const Plan& p, double) const
        {
            int b = 1 << p.fam;
            const double d2 = second();
            if (p.fam >= fDrop && p.t2h < d2 && p.hFam >= 0) b |= 1 << p.hFam;
            if (p.fam != fDrop && p.t2d < d2 * wgt[fDrop]) b |= 1 << fDrop;
            if (p.fam != fCorrupt && p.t2c < d2 * wgt[fCorrupt]) b |= 1 << fCorrupt;
            return (std::uint8_t) b;
        }

        // The 16 sectors of one turn. A sector's die is the seed's, or (Vary) the seed's and the turn's.
        void makePlans (int64_t turnRaw)
        {
            const int turn = keepOn ? keptTurn (turnRaw) : (int) (((turnRaw % kMaxKept) + kMaxKept) % kMaxKept);
            const int64_t key = (int64_t) turn;
            if (key == plansFor) return;
            plansFor = key;
            static const double prio[kSteps] = { 0.95, 0.45, 0.55, 0.30, 0.75, 0.42, 0.34, 0.14, 0.85, 0.44, 0.50, 0.24, 0.62, 0.30, 0.18, 0.04 };   // low = breaks first
            static const double swing[4] = { 0.0, 0.35, 0.15, 1.0 };
            const uint32_t s0 = mixH (seed, 0x51ed27u);
            const double mut = vary * swing[turn & 3];
            std::array<std::pair<double, int>, kSteps> order;
            // the seed's own order first: neighbours in it get failures spread over the weights, so a few glitches are never all of one kind
            std::array<int, kSteps> own {}; std::array<bool, kSteps> swapped {};
            for (int i = 0; i < kSteps; ++i) { plans[(size_t) i].h = mixH (s0, (uint32_t) i + 11u); order[(size_t) i] = { 0.55 * prio[i] + 0.45 * u01 (plans[(size_t) i].h, 1), i }; }
            std::sort (order.begin(), order.end());
            for (int r = 0; r < kSteps; ++r) own[(size_t) order[(size_t) r].second] = r;
            for (int i = 0; i < kSteps; ++i)
            {
                auto& p = plans[(size_t) i];
                if (u01 (p.h, 77u + (uint32_t) turn * 13u) < mut) { p.h = mixH (p.h, 0x7000u + (uint32_t) turn); swapped[(size_t) i] = true; }
                order[(size_t) i] = { 0.55 * prio[i] + 0.45 * u01 (p.h, 1), i };
            }
            std::sort (order.begin(), order.end());
            for (int r = 0; r < kSteps; ++r)
            {
                auto& p = plans[(size_t) order[(size_t) r].second];
                p.rank = r; p.t = (r + 0.5) / kSteps;
                // the first to go comes and goes by itself at the bottom of the dial: one turn in five at 2 %, every turn from about 8 %
                if (r == 0) p.t = std::max (1.0e-4, sk::frac (0.618034 * turn + u01 (s0, 3)) / kSteps);
                const int at = order[(size_t) r].second, o = own[(size_t) at];
                const double spread = swapped[(size_t) at] ? u01 (p.h, 2) : sk::frac (u01 (s0, 5) + 0.618034 * o), kind = swapped[(size_t) at] ? u01 (p.h, 6) : sk::frac (u01 (s0, 6) + 0.754878 * o);
                p.fam = pickFam (spread);
                p.hFam = p.fam <= fDrag ? p.fam : (wgt[fSkip] + wgt[fDrag] <= 0.0 ? -1 : (u01 (p.h, 5) * (wgt[fSkip] + wgt[fDrag]) < wgt[fSkip] ? fSkip : fDrag));
                p.hMode = pickHead (p.hFam, kind);
                p.dMode = pickDrop (kind);
                p.cMode = pickCor (sk::frac (kind + 0.5));
                p.t2h = p.hFam < 0 ? 2.0 : u01 (p.h, 9) / std::max (0.05, wgt[(size_t) p.hFam]); p.t2d = u01 (p.h, 10); p.t2c = u01 (p.h, 12);
            }
        }
        int pickFam (double u) const
        {
            double sum = 0; for (double w : wgt) sum += w;
            if (sum <= 0.0) return fSkip;
            u *= sum;
            for (int f = 0; f < 3; ++f) { if (u < wgt[(size_t) f]) return f; u -= wgt[(size_t) f]; }
            return wgt[3] > 0.0 ? 3 : (wgt[2] > 0.0 ? 2 : (wgt[1] > 0.0 ? 1 : 0));
        }
        static int pickHead (int fam, double u)
        {
            if (fam == fDrag) return u < 0.26 ? hStop : u < 0.46 ? hSlew : u < 0.72 ? hTones : u < 0.90 ? hReverse : hScrub;
            return u < 0.32 ? hStuck : u < 0.58 ? hRatchet : u < 0.82 ? hJump : hCrawl;
        }
        static int pickDrop (double u) { return u < 0.22 ? dDead : u < 0.52 ? dChop : u < 0.74 ? dHeld : dPackets; }
        static int pickCor (double u) { return u < 0.36 ? xCrush : u < 0.60 ? xScramble : u < 0.80 ? xLaw : xFrames; }

        int keptTurn (int64_t turnRaw)
        {
            const int stored = (int) std::lround (prm[pKept]);
            if (stored > 0) return stored - 1;
            if (keptLatch < 0) keptLatch = (int) (((turnRaw % kMaxKept) + kMaxKept) % kMaxKept);
            return keptLatch;
        }
        int turnNow() const { return plansFor == INT64_MIN ? 0 : (int) plansFor; }

        //---------------------------------------------------------------------- the clock
        double phase16() const
        {
            if (clockIx < 6 && startOn != sHits) { const double s = ppq / kClockBeats[clockIx]; const double q = s - 16.0 * std::floor (s / 16.0); return q; }
            return (double) (((stepNo % kSteps) + kSteps) % kSteps) + std::min (0.999, stepPos);
        }
        int binOf() const { return std::clamp ((int) (phase16() * (kBins / kSteps)), 0, kBins - 1); }
        void sectorLen()
        {
            double s = clockIx >= 6 ? prm[pClockMs] * 0.001 * sr : kClockBeats[clockIx] * 60.0 / hostBpm * sr;
            secLen = sk::clampd (s, 0.02 * sr, 0.25 * (double) ringN);
            beatInc = hostBpm / (60.0 * sr);
        }

        void tickClock (double base, bool hit)
        {
            int64_t s; double fr;
            if (clockIx < 6 && startOn != sHits)
            {
                const double x = ppq / kClockBeats[clockIx], f = std::floor (x + 1.0e-7);
                s = (int64_t) f; fr = x - f;
            }
            else
            {
                if (hit) { ++stepNo; stepPos = 0.0; ++hits; openHit(); }
                else if (stepPos >= 1.0 - 1.0e-9) { stepPos = std::max (0.0, stepPos - 1.0); if (stepPos > 1.0) stepPos = 0.0; ++stepNo; }
                s = stepNo; fr = stepPos;
                if (hit) lastStep = s - 1;
            }
            if (s == lastStep) return;
            const bool onGrid = fr * secLen < 1.5;   // (a locate into the middle of a sector waits for the next one)
            lastStep = s;
            std::rotate (stepPeak.rbegin(), stepPeak.rbegin() + 1, stepPeak.rend()); stepPeak[0] = peakNow; peakNow = 0.0f;
            makePlans (s >= 0 ? s / kSteps : -((-s + kSteps - 1) / kSteps));
            const bool first = hitOpened; hitOpened = false;
            if (! onGrid) return;
            const auto& p = plans[(size_t) (((s % kSteps) + kSteps) % kSteps)];
            const bool windowOpen = startOn == sClock || (startOn == sHits && openSteps > 0);
            if (openSteps > 0) --openSteps;
            const bool hold = forcing || midiHeld > 0 || glitchT;
            if (hold) { startPlan (p, std::max (severity (p), midiHeld > 0 ? midiSev : 0.5), midiHeld > 0 ? midiFam : -1, base); return; }
            if (windowOpen && wsum > 0.0 && dens > 0.0 && (first || willBreak (p))) startPlan (p, severity (p), -1, base);
        }

        // Start On Hits: whether this hit breaks (a spread-out draw, so the count follows Damage), and for how many sectors
        void openHit()
        {
            uint32_t b = (uint32_t) hits + (seed & 15u); double x = 0.0, f = 0.5;
            for (; b > 0; b >>= 1, f *= 0.5) if (b & 1u) x += f;
            openSteps = 0; hitOpened = false;
            if (dens > 0.0 && x < std::min (1.0, 1.25 * dens)) { openSteps = 1 + (int) std::lround (3.0 * dmg * dmg + u01 (mixH (seed, (uint32_t) hits), 4)); hitOpened = true; }
        }

        // GLITCH or a note: a glitch starts on this sample
        void press (double base)
        {
            Plan p; ++presses;
            p.h = mixH (seed ^ 0x3c6ef372u, (uint32_t) presses);
            p.fam = pickFam (u01 (p.h, 2));
            p.hFam = p.fam <= fDrag ? p.fam : fSkip;
            p.hMode = pickHead (p.hFam, u01 (p.h, 6)); p.dMode = pickDrop (u01 (p.h, 7)); p.cMode = pickCor (u01 (p.h, 8));
            p.t2h = 2.0; p.t2d = u01 (p.h, 10); p.t2c = u01 (p.h, 12); p.t = 0.5;
            const bool midi = midiHeld > 0 && ! (glitchT && ! glitchWas);
            startPlan (p, std::max (0.5, midi ? midiSev : dmg), midi ? midiFam : -1, base);
        }

        void startPlan (const Plan& p, double sev, int famForced, double base)
        {
            int fam = famForced >= 0 ? famForced : p.fam;
            const double d2 = second();
            int headFam = -1, hMode = p.hMode; bool doDrop = false, doCor = false;
            if (fam <= fDrag) { headFam = fam; if (famForced >= 0 && famForced != p.hFam) hMode = pickHead (fam, u01 (p.h, 6)); }
            else if (p.t2h < d2) headFam = p.hFam;
            doDrop = fam == fDrop || p.t2d < d2 * wgt[fDrop];
            doCor = fam == fCorrupt || p.t2c < d2 * wgt[fCorrupt];
            if (tLane > -2) { headFam = tLane == 0 ? (tMode >= hStop ? fDrag : fSkip) : -1; doDrop = tLane == 1; doCor = tLane == 2; if (tLane == 0) hMode = tMode; }
            const double S = secLen;
            if (headFam >= 0) startHead (p, hMode, sev, S, base);
            if (doDrop) startDrop (p, sev, S);
            if (doCor) startCor (p, sev, S);
            const bool f = forcing || glitchT || midiHeld > 0;   // (GLITCH works at Damage 0 too: these finish by themselves)
            if (headFam >= 0) head.forced = f;
            if (doDrop) drop.forced = f;
            if (doCor) cor.forced = f;
        }

        static int stepOf (double x) { static const int d[9] = { 1, 2, 4, 4, 6, 8, 12, 16, 24 }; return d[std::clamp ((int) std::floor (x), 0, 8)]; }
        // even parts of a sector: finer with Cuts and with severity, never shorter than 6 ms
        int cutsOf (uint32_t h, double sev, double S, double lean) const
        {
            int d = stepOf (1.0 + lean + 1.6 * u01 (h, 21) + 1.8 * sev + 5.0 * (cuts - 0.5));
            while (d > 1 && S / d < 0.006 * sr) d = d > 4 ? d / 2 : d - 1;
            return std::max (1, d);
        }
        int lengthOf (uint32_t h, double sev, double S) const
        {
            const double u = u01 (h, 22), sec = S / sr;
            int n = u < 0.25 + 0.45 * sev ? 1 : 0;
            n = 1 + n * (u01 (h, 23) < 0.35 && sec < 0.2 ? 3 : 1);
            if (sec < 0.09) n *= 2;                            // very short sectors: a glitch lasts long enough to be heard as one
            if (sec > 0.45) n = 1;
            return std::max (1, std::min (n, (int) (0.4 * ringN / S)));
        }

        void startHead (const Plan& p, int mode, double sev, double S, double base)
        {
            auto& e = head; e = Ev();
            e.on = true; e.mode = mode; e.sev = sev; e.h = p.h; e.S = S; e.start = base; e.u = u01 (p.h, 24);
            e.T = S * lengthOf (p.h, sev, S);
            e.div = std::max (mode == hStuck || mode == hCrawl ? 2 : 1, cutsOf (p.h, sev, S, 0.6));
            if (mode == hRatchet) e.div = std::clamp (e.div / 4, 1, 4);
            if (mode == hJump)
            {
                // back to a sector with something in it (whole sectors, so it stays in time)
                static const int back[6] = { 1, 2, 3, 4, 6, 8 };
                const int most = std::max (1, std::min ((int) (0.7 * ringN / S), 12));
                auto pick = [&] (uint32_t salt)
                {
                    int k = std::min (most, back[std::min (5, (int) (u01 (p.h, salt) * (3.0 + 3.0 * sev)))]);
                    float loud = 0.0f; for (int i = 0; i < 8 && i < most; ++i) loud = std::max (loud, stepPeak[(size_t) i]);
                    for (int i = 0; i < 8 && stepPeak[(size_t) (k - 1)] < 0.3f * loud; ++i) k = k % std::min (8, most) + 1;
                    return k;
                };
                e.k1 = pick (31); e.k2 = pick (32);
                e.n = sev > 0.4 ? 2 : 1;
                if (e.n == 2 && e.k1 == e.k2) e.k2 = std::max (1, e.k1 - 1);
            }
            if (mode == hTones || mode == hReverse) e.n = std::clamp ((int) std::lround (0.6 + 1.2 * u01 (p.h, 33) + 1.8 * sev + 2.0 * (cuts - 0.5)), 1, 4);
            if (mode == hScrub) e.n = std::clamp ((int) std::lround (1.0 + 2.0 * sev + 3.0 * (cuts - 0.3)), 1, 6);
            if (mode == hTones || mode == hStuck || mode == hRatchet)
                for (int i = 0; i < 4; ++i) e.rate[(size_t) i] = std::pow (2.0, toneOf (p.h, i, sev) / 12.0);
        }

        double toneOf (uint32_t h, int i, double sev) const
        {
            static const double oct[4]   = { -12, 12, -24, 12 };
            static const double fifth[6] = { -5, 7, -12, 12, -17, 19 };
            static const double minor[6] = { 3, -4, 7, -5, 10, -12 };
            const double u = u01 (h, 40u + (uint32_t) i);
            switch (tones)
            {
                case toOct:   return oct[(int) (u * (sev > 0.6 ? 3.99 : 1.99))];
                case toFifth: return fifth[(int) (u * (sev > 0.6 ? 5.99 : 3.99))];
                case toMinor: return minor[(int) (u * 5.99)];
                default:      return std::round (-14.0 + 28.0 * u);
            }
        }

        // Where the read head is now. The position is a function of the time in the glitch, so nothing drifts.
        double headAt (double base)
        {
            auto& e = head;
            if (! e.on) return base;
            if (e.t >= e.T - 0.5) { e.on = false; headGain = 1.0; return base; }
            const double t = e.t; e.t += 1.0;
            double pos = e.start + t, g = 1.0;
            switch (e.mode)
            {
                case hStuck:
                {
                    const double s = e.S / e.div; const int j = (int) std::floor (t / s + 1.0e-9); double o = t - j * s;
                    e.piece = j;
                    if (e.sev > 0.62 && j > 0 && (e.h & 3u) == 0u) o = s - 1.0 - o;                                        // the slice turns round on itself
                    pos = e.start + o;
                    break;
                }
                case hRatchet:
                {
                    // each quarter repeats twice as fast as the one before
                    const double q = e.T * 0.25; const int qi = std::min (3, (int) std::floor (t / q + 1.0e-9));
                    double s = q / (double) (e.div << qi); while (s < 0.0035 * sr) s *= 2.0;
                    const double tq = t - qi * q; const int j = (int) std::floor (tq / s + 1.0e-9);
                    e.piece = qi * 16 + j;
                    const double r = e.sev > 0.5 && qi >= 2 && (e.h & 1u) ? std::min (2.0, std::max (1.0, e.rate[0])) : 1.0;    // and may climb
                    pos = e.start + (tq - j * s) * r;
                    break;
                }
                case hJump:
                {
                    const int j = e.n == 2 && t >= 0.5 * e.T ? 1 : 0; e.piece = j;
                    pos = e.start + t - (j ? e.k2 : e.k1) * e.S;
                    break;
                }
                case hCrawl:
                {
                    const double s = e.S / e.div; const int j = (int) std::floor (t / s + 1.0e-9); e.piece = j;
                    pos = e.start + j * s * 0.5 + (t - j * s);
                    break;
                }
                case hStop:
                {
                    const double T1 = 0.88 * e.T, x = std::min (1.0, t / T1), c = 1.0 + 1.8 * e.u;
                    pos = e.start + T1 * (x - std::pow (x, c + 1.0) / (c + 1.0));
                    g = std::min (1.0, 3.5 * (1.0 - std::pow (x, c)));
                    break;
                }
                case hSlew:
                {
                    const double x = t / e.T, a = e.T / sk::pi * (0.55 + 0.44 * e.sev), s = std::sin (sk::pi * x);
                    pos = e.start + t - a * s * s;
                    break;
                }
                case hTones:
                {
                    const double l = e.T / e.n; const int j = std::min (e.n - 1, (int) std::floor (t / l + 1.0e-9)); e.piece = j;
                    const double tt = t - j * l, r = e.rate[(size_t) j];
                    pos = e.start + j * l + r * tt - (r > 1.0 ? (r - 1.0) * l : 0.0);
                    break;
                }
                case hReverse:
                {
                    const double l = e.T / e.n; const int j = std::min (e.n - 1, (int) std::floor (t / l + 1.0e-9)); e.piece = j;
                    pos = e.start + j * l - (t - j * l);
                    break;
                }
                case hScrub:
                {
                    const double a = 1.8 * e.T / (sk::pi * e.n) * (0.6 + 0.4 * e.sev);
                    e.piece = (int) (t / e.T * e.n);
                    pos = e.start + t - a * 0.5 * (1.0 - std::cos (sk::twoPi * e.n * t / e.T));
                    break;
                }
                default: break;
            }
            headGain = g;
            return frozen ? wrapFrozen (pos) : pos;
        }

        double wrapFrozen (double p) const { const double d = p - (double) fzStart; return (double) fzStart + d - (double) fzLen * std::floor (d / (double) fzLen); }

        int64_t freezeLength() const
        {
            int64_t n = (int64_t) std::llround (secLen * (1 << freezeIx));
            while (n > (int64_t) (0.8 * ringN)) n /= 2;
            return std::max<int64_t> (64, n);
        }
        void setFrozen (bool on)
        {
            frozen = on; head.on = false; headGain = 1.0;
            if (on)
            {
                const int64_t room = std::min<int64_t> (widx, (int64_t) ringN - 64);
                fzLen = std::max<int64_t> (64, std::min (freezeLength(), std::max<int64_t> (64, room)));
                fzStart = widx - fzLen; fzT = 0; fzMore = (int) (0.006 * sr);
            }
        }

        inline void read (double p, double& l, double& r) const
        {
            const double newest = (double) (widx - 1), oldest = (double) (widx - ringN + 4);
            p = sk::clampd (p, oldest, newest);
            const double fl = std::floor (p); const int64_t i = (int64_t) fl; const double f = p - fl;
            const size_t i1 = (size_t) (i & ringMask);
            if (f < 1.0e-9 || i + 1 > widx - 1) { l = ringL[i1]; r = ringR[i1]; return; }
            const size_t i0 = (size_t) ((i - 1) & ringMask), i2 = (size_t) ((i + 1) & ringMask), i3 = i + 2 > widx - 1 ? i2 : (size_t) ((i + 2) & ringMask);
            l = herm (ringL[i0], ringL[i1], ringL[i2], ringL[i3], f); r = herm (ringR[i0], ringR[i1], ringR[i2], ringR[i3], f);
        }
        static double herm (double y0, double y1, double y2, double y3, double f)
        {
            const double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            return ((c3 * f + c2) * f + c1) * f + y1;
        }

        void fireTick()
        {
            if (tickAmt <= 0.0) return;
            // a short ring, as loud as the sound (none in silence), softer when jumps come fast
            const double f = 2300.0 + 1900.0 * u01 (mixH (seed, (uint32_t) jumps), 50), q = std::exp (-1.0 / (0.0011 * sr));
            const double a = levEnv.v * tickAmt * 0.75 * sk::clampd (sinceJump / (0.045 * sr), 0.12, 1.0);
            const double w = sk::twoPi * std::min (f, 0.4 * sr) / sr;
            tkA = 2.0 * q * std::cos (w); tkB = q * q; tkQ = q;
            tk1 = 0.0; tk2 = -a * std::sin (w) / tkB * q; tkGain = a + 1.0e-5;
        }

        //---------------------------------------------------------------------- gaps and hanging frames
        void startDrop (const Plan& p, double sev, double S)
        {
            auto& e = drop; e = Ev();
            e.on = true; e.mode = tLane == 1 ? tMode : p.dMode; e.sev = sev; e.h = p.h; e.S = S; e.u = u01 (p.h, 25);
            if (e.mode == dDead && dmg > 0.8 && tLane < 0) e.mode = dChop;                  // a collapse is not a silence
            e.T = S * (e.mode == dDead ? 1 : lengthOf (mixH (p.h, 3), sev, S));
            e.div = std::max (2, cutsOf (mixH (p.h, 5), sev, S, 1.4));
            if (e.mode == dPackets) e.div = std::clamp (e.div * 2, 6, std::max (6, (int) (S / (0.009 * sr))));
            if (e.mode == dDead) { e.div = 1; if (S > 0.3 * sr) e.T = S * (e.u < 0.5 ? 0.5 : 0.75); }
            dSeen = -1;
        }

        double dropLane (double& L, double& R)
        {
            auto& e = drop;
            if (e.t >= e.T - 0.5) { e.on = false; hold (false, L, R); return 1.0; }
            const double t = e.t; e.t += 1.0;
            const double s = e.S / e.div; const int j = (int) std::floor (t / s + 1.0e-9);
            double g = 1.0; bool held = false;
            switch (e.mode)
            {
                case dDead: g = 0.0; e.piece = 0; break;
                case dChop:
                {
                    // a cut-up pattern that lets at least every other part through
                    e.piece = j;
                    const bool on = (j & 1) == (int) ((e.h >> 5) & 1u) || u01 (e.h, 60u + (uint32_t) (j % e.div)) < 0.35 - 0.2 * e.sev;
                    g = on && (t - j * s) < 0.86 * s ? 1.0 : 0.0;
                    break;
                }
                case dHeld:
                {
                    if (dSeen != 0) { dSeen = 0; catchFrame ((int) (sr * (0.008 + 0.022 * (1.0 - cuts) + 0.016 * e.u))); }
                    held = true; e.piece = (int) (t / std::max (1.0, 0.25 * e.T));
                    g = 1.0;
                    holdGain = std::pow (10.0, -0.55 * t / e.T);
                    break;
                }
                default:   // packets: some arrive, some are lost, some are covered up with the last one
                {
                    const double u = u01 (e.h, 80u + (uint32_t) (j & 63));
                    const double lost = 0.18 + 0.12 * e.sev, cov = 0.30 + 0.25 * e.sev;
                    e.piece = j;
                    if (u < lost) g = 0.0;
                    else if (u < lost + cov)
                    {
                        if (dSeen != j) { dSeen = j; catchFrame (std::max (32, std::min ((int) s, (int) (0.030 * sr)))); holdGain = 1.0; }
                        held = true;
                    }
                    break;
                }
            }
            hold (held, L, R);
            return g;
        }

        // keeps the last n samples that went out (and the few before them, for the seam)
        void catchFrame (int n)
        {
            frameLen = std::min (n, (int) (0.05 * sr)); holdT = 0;
            const int pre = std::min ((int) frL.size() - frameLen, fadeLen + 2);
            for (int i = -pre; i < frameLen; ++i) { frL[(size_t) (i + pre)] = (float) outAt (outL, ow - 1 - frameLen + i); frR[(size_t) (i + pre)] = (float) outAt (outR, ow - 1 - frameLen + i); }
            framePre = pre;
            if (hx > 0.0) { holdRes.start = true; holdFade = std::min (fadeLen, 96); holdFadeN = holdFade; }   // from one hanging frame straight to another
        }
        // the frame that hangs: a loop of what has just gone out, faded over its own seam
        void hold (bool on, double& L, double& R)
        {
            const double st = 1.0 / (double) std::min (fadeLen, 96);
            hx = on ? std::min (1.0, hx + st) : std::max (0.0, hx - st);
            if (hx <= 0.0) return;
            const int xf = std::clamp (std::min (fadeLen, framePre), 1, std::max (1, frameLen / 3));
            const int m = holdT; if (++holdT >= frameLen) holdT = 0;
            double a = frL[(size_t) (framePre + m)], b = frR[(size_t) (framePre + m)];
            if (m >= frameLen - xf)
            {
                const double x = rc ((double) (m - (frameLen - xf)) / (double) xf);
                a += (frL[(size_t) (framePre + m - frameLen)] - a) * x; b += (frR[(size_t) (framePre + m - frameLen)] - b) * x;
            }
            a *= holdGain; b *= holdGain;
            if (holdFade > 0) { holdRes.run (a, b, heldL, heldR, rc ((double) holdFade / holdFadeN)); --holdFade; }
            heldL = a; heldR = b;
            L += (a - L) * hx; R += (b - R) * hx;
        }
        double outAt (const std::vector<float>& v, int64_t i) const { return v[(size_t) (i & outMask)]; }

        //---------------------------------------------------------------------- bad data
        void corClear() { shAcc = 1.0; shL = shR = 0.0; flip = 1.0; lpL = lpR = 0.0; ePre = ePost = 0.0; corStep = -1; corHold = 1.0; corBits = 8.0; frDelay = 0; }

        void startCor (const Plan& p, double sev, double S)
        {
            auto& e = cor; e = Ev();
            if (qx <= 0.0) { corClear(); ePre = ePost = levEnv.v * levEnv.v; }
            e.on = true; e.mode = tLane == 2 ? tMode : p.cMode; e.sev = sev; e.h = p.h; e.S = S; e.u = u01 (p.h, 26);
            e.T = S * lengthOf (mixH (p.h, 4), sev, S);
            e.div = std::max (1, cutsOf (mixH (p.h, 6), sev, S, 0.2));
            corStep = -1;
        }

        void corruptLane (double& L, double& R, double lev)
        {
            auto& e = cor;
            if (e.on && e.t >= e.T - 0.5) e.on = false;
            const double st = 1.0 / (double) fadeLen;
            qx = e.on ? std::min (1.0, qx + st) : std::max (0.0, qx - st);
            const double t = e.t; e.t += 1.0;
            const int j = (int) std::floor (t * e.div / e.S + 1.0e-9);
            const double inL = L, inR = R;
            double a = L, b = R;
            const double ref = lev + 1.0e-7;
            if (j != corStep)
            {
                // each part of the sector breaks a little differently
                corStep = j;
                const double u = u01 (e.h, 100u + (uint32_t) (j & 31)), dp = sk::clampd (0.25 + 0.75 * e.sev + 0.25 * (u - 0.5), 0.0, 1.0);
                if (e.mode == xCrush) { corHold = sr / (13000.0 * std::pow (0.075, dp * (0.55 + 0.45 * u))); corBits = 6.5 - 4.2 * dp; }
                else if (e.mode == xScramble) { corHold = sr / (9500.0 - 5200.0 * dp * (0.4 + 0.6 * u)); lpC = 1.0 - sk::lpCoef (0.55 * sr / corHold, sr); }
                else if (e.mode == xLaw) { corHold = std::max (1.0, sr / (20000.0 - 13000.0 * dp)); corBits = 4.6 - 1.9 * dp; }
                else { corHold = sr / (8000.0 - 2500.0 * dp); lpC = 1.0 - sk::lpCoef (3600.0, sr); corBits = 5.5; }
            }
            if (e.mode == xFrames)
            {
                // frames of a lossy stream put back in the wrong order, some of them backwards
                const int F = (int) (0.021 * sr) + (int) (e.u * 0.014 * sr);
                const int fi = (int) (t / F), fm = (int) (t - (double) fi * F);
                if (fm == 0) { const double u = u01 (e.h, 140u + (uint32_t) (fi & 63)); frDelay = (int) (u * 4.99); frRev = u01 (e.h, 220u + (uint32_t) (fi & 63)) < 0.3 * e.sev + 0.1; }
                const int64_t from = ow - 1 - (int64_t) frDelay * F;
                const int64_t at = frRev ? from - 2 * (int64_t) fm : from;
                const int ed = std::max (4, std::min (fadeLen, F / 4));
                const double w = std::min (1.0, std::min ((double) fm / ed, (double) (F - fm) / ed));
                a = outAt (outL, at) * w; b = outAt (outR, at) * w;
            }
            shAcc += 1.0;
            if (shAcc >= corHold) { shAcc -= corHold; if (shAcc >= corHold) shAcc = 0.0; shL = a; shR = b; flip = -flip; }
            switch (e.mode)
            {
                case xCrush:
                {
                    const double q = std::pow (2.0, corBits - 1.0) / ref;
                    a = std::round (shL * q) / q; b = std::round (shR * q) / q;
                    break;
                }
                case xScramble:   // the spectrum upside down: every other sample's sign, at a telephone's rate
                    lpL += lpC * (shL * flip - lpL); lpR += lpC * (shR * flip - lpR);
                    a = 1.5 * lpL; b = 1.5 * lpR;
                    break;
                case xLaw:        // read with the wrong decoder: everything quiet comes up, everything loud is flat
                {
                    auto law = [&] (double x) { const double n = std::min (1.5, std::abs (x) / ref); const double y = std::log1p (180.0 * n) / 5.2; const double q = std::pow (2.0, corBits); return (x < 0 ? -1.0 : 1.0) * std::round (y * q) / q * ref; };
                    a = law (shL); b = law (shR);
                    break;
                }
                default:
                {
                    const double q = std::pow (2.0, corBits) / ref;
                    lpL += lpC * (std::round (shL * q) / q - lpL); lpR += lpC * (std::round (shR * q) / q - lpR);
                    a = 1.3 * lpL; b = 1.3 * lpR;
                    break;
                }
            }
            // the loudness of what went in
            ePre += (inL * inL + inR * inR - ePre) * eqC; ePost += (a * a + b * b - ePost) * eqC;
            const double g = std::min (2.0, std::sqrt ((ePre + 1.0e-10) / (ePost + 1.0e-10)));
            const double x = rc (qx);
            L += (a * g - L) * x; R += (b * g - R) * x;
        }

        //---------------------------------------------------------------------- the place
        void place (bool busy)
        {
            int key = -1;
            if (busy && thr > 0.0)
            {
                if (head.on) key = head.piece + 1;
                else if (drop.on) key = 1000 + drop.piece;
                else if (cor.on) key = 2000 + corStep;
                else return;                                   // (the last fade stays where it is)
            }
            const uint32_t h = head.on ? head.h : (drop.on ? drop.h : cor.h);
            if (key == wasPlace && (key < 0 || h == placeH)) return;
            wasPlace = key; placeH = h;
            if (key < 0) { panT = 0.0; surT = 0.0; return; }   // (azT stays: where it last was)
            // left, right, left, right, each time a different way round
            const double u = u01 (h, 300u + (uint32_t) (key & 0xffff)); const double side = ((key + (int) (h >> 9)) & 1) ? 1.0 : -1.0;
            azT = side * (30.0 + 135.0 * u) * std::min (1.0, 0.25 + thr) * sk::pi / 180.0;
            panT = side * thr * (0.6 + 0.4 * u);
            surT = std::min (1.0, 2.5 * thr);
            if (outMode != sk::OutMode::stereo) { double a, b; sk::panGains (panT, a, b); spatial.place (tgtPan, azT, 0.0, a, b); if (surX <= 0.0) curPan = tgtPan; }
        }

        std::uint8_t famNow() const
        {
            return (std::uint8_t) ((head.on ? (head.mode >= hStop ? 2 : 1) : 0) | (drop.on ? 4 : 0) | (cor.on ? 8 : 0));
        }
        void flushBin()
        {
            if (binNow < 0) return;
            binLevel[(size_t) binNow] = (std::uint8_t) std::clamp ((int) std::lround (255.0 * std::min (1.0f, binPk)), 0, 255);
            binFam[(size_t) binNow] = binF;
        }

        void derive()
        {
            dmg = prm[pDamage] * 0.01;
            wsum = 0.0; bool wch = false;
            for (int f = 0; f < 4; ++f) { const double w = prm[(size_t) (pSkip + f)] * 0.01; wch = wch || w != wgt[(size_t) f]; wgt[(size_t) f] = w; wsum += w; }
            // how much of the disc is bad: a slow start, 16 of 16 at the top; four quiet failures make a quieter disc
            dens = 1.02 * std::pow (dmg, 1.25) * std::min (1.0, 2.0 * wsum);
            if (dmg <= 0.0) dens = 0.0;
            vary = prm[pVary] * 0.01;
            const bool k = prm[pKeep] > 0.5f; if (k && ! keepOn) keptLatch = -1;
            if (wch || k != keepOn || vary != varyWas || (int) std::lround (prm[pKept]) != keptWas) { if (k && ! keepOn && plansFor != INT64_MIN) keptLatch = (int) plansFor; refresh = true; }
            keepOn = k; varyWas = vary; keptWas = (int) std::lround (prm[pKept]);
            if (refresh && plansFor != INT64_MIN) { const int64_t t = plansFor; plansFor = INT64_MIN; makePlans (t); }
            refresh = false;
            thr = prm[pThrow] * 0.01; mixT = prm[pMix] * 0.01; outT = sk::dbToLin (prm[pOutput]);
            startOn = std::clamp ((int) std::lround (prm[pStart]), 0, 2);
            const int c = std::clamp ((int) std::lround (prm[pClock]), 0, 6);
            const bool own = c >= 6 || startOn == sHits;
            if (c != clockIx || own != ownClock) { clockIx = c; if (own != ownClock) { stepPos = 0.0; } ownClock = own; lastStep = INT64_MIN; }
            sens = prm[pSense] * 0.01;
            cuts = prm[pCuts] * 0.01; tones = std::clamp ((int) std::lround (prm[pTones]), 0, 3);
            const double tk = prm[pTicks] * 0.01;
            fadeLen = std::max (2, (int) (sr * (0.00008 + 0.0052 * (1.0 - tk) * (1.0 - tk) * (1.0 - 0.3 * tk))));
            tickAmt = std::max (0.0, (tk - 0.3) / 0.7); tickAmt *= tickAmt;
            fadeLeft = std::min (fadeLeft, fadeLen);
            freezeT = prm[pFreeze] > 0.5f; freezeIx = std::clamp ((int) std::lround (prm[pFreezeLen]), 0, 3);
            glitchT = prm[pGlitch] > 0.5f;
            lim.setCeiling (sk::dbToLin (prm[pCeiling]));
            panC = 1.0 - sk::timeCoef (0.0012, sr); eqC = 1.0 - sk::timeCoef (0.012, sr); actC = 1.0 - sk::timeCoef (0.4, sr); levRel = sk::timeCoef (0.12, sr);
            if (dens <= 0.0) { for (auto* e : { &head, &drop, &cor }) if (! e->forced) e->on = false; openSteps = 0; }
            sectorLen();
        }

        double sr = 48000.0;
        std::array<float, kNumParams> prm {};
        std::vector<float> ringL, ringR, outL, outR;
        int ringN = 0; int64_t ringMask = 0, widx = 0, outMask = 0, ow = 0;
        sk::Env envFast, envSlow, levEnv;
        sk::Limiter lim;
        sk::Spatial spatial; sk::Bus bus; sk::Pan tgtPan, curPan; bool haveCur = false;
        sk::OutMode outMode = sk::OutMode::stereo;
        sk::Capture capture;
        std::vector<float> mAudio, mMeta;
        int cap = 0, memVersion = 0; bool captureAllowed = true;
        unsigned int seed = 1;

        // settings
        double dmg = 0.35, dens = 0.0, vary = 0.4, varyWas = -1.0, wsum = 1.0, thr = 0.4, mixT = 1.0, outT = 1.0, sens = 0.5, cuts = 0.5, tickAmt = 0.0;
        std::array<double, 4> wgt { -1.0, -1.0, -1.0, -1.0 };
        int startOn = 0, clockIx = 2, tones = 1, freezeIx = 2, keptWas = 0; bool keepOn = false, freezeT = false, glitchT = false, ownClock = false, refresh = false;
        double panC = 0.02, eqC = 0.01, actC = 0.0001, levRel = 0.999;
        // the plan
        std::array<Plan, kSteps> plans {}; int64_t plansFor = INT64_MIN; int keptLatch = -1;
        int tLane = -2, tMode = 0;
        // time
        double hostBpm = 120.0, ppq = 0.0, beatInc = 0.0, secLen = 12000.0, stepPos = 0.0; int64_t stepNo = 0, lastStep = INT64_MIN;
        bool wasPlaying = false; int openSteps = 0, hits = 0, holdoff = 0, presses = 0; bool hitOpened = false;
        int midiHeld = 0, midiFam = -1; double midiSev = 0.6; bool pressNow = false, glitchWas = false, forcing = false;
        // the lanes
        Ev head, drop, cor;
        double lastPos = 0.0, lastRate = 1.0, prevPos = 0.0, prevRate = 1.0, prevGain = 1.0, headGain = 1.0, wasGain = 1.0, headL = 0.0, headR = 0.0, heldL = 0.0, heldR = 0.0; Residue headRes, holdRes; int holdFade = 0, holdFadeN = 1; int fadeLeft = 0, fadeLen = 64, sinceJump = 0, jumps = 0; bool primed = false;
        double tk1 = 0.0, tk2 = 0.0, tkA = 0.0, tkB = 0.0, tkQ = 0.0, tkGain = 0.0;
        bool frozen = false; int64_t fzStart = 0, fzLen = 1, fzT = 0, heard = -1; int fzMore = 0;
        double gate = 1.0, hx = 0.0, holdGain = 1.0; int frameLen = 480, framePre = 1, holdT = 0, dSeen = -1; std::vector<float> frL, frR;
        double qx = 0.0, shAcc = 1.0, shL = 0.0, shR = 0.0, flip = 1.0, lpL = 0.0, lpR = 0.0, lpC = 0.5, ePre = 0.0, ePost = 0.0, corHold = 1.0, corBits = 8.0; int corStep = -1, frDelay = 0; bool frRev = false;
        // the place
        double panP = 0.0, panT = 0.0, azT = 0.0, surX = 0.0, surT = 0.0; int wasPlace = -1; uint32_t placeH = 0;
        double mixS = 1.0, outS = 1.0, act = 0.0, lvl = 0.0;
        // the picture
        std::array<float, 16> stepPeak {}; float peakNow = 0.0f;
        std::array<std::uint8_t, kBins> binLevel {}, binFam {}; int binNow = -1; float binPk = 0.0f; std::uint8_t binF = 0;
    };
}
