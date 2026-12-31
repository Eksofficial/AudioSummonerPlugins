#pragma once

// Biome DSP (plain C++): an ambience made only of your own sounds.
//
//   Sounds: up to 16, placed on an island round the listener, each one-shots or a loop. A one-shot sound fires at random times (its Density, scaled by Activity; fewer pile-ups and holes than pure chance) and
//          plays a cut of one of the sounds in its four tiles (up to twelve files a tile), in the middle of its place or at random inside its range. The farther it is the quieter, the duller (air
//          absorption) and the later it arrives (343 m/s); the room grows with the distance.
//          What a cut is depends on the sound (BiomePrep.h): the whole of an event, one to three phrases between clear pauses, or a stretch of a
//          flowing sound with long fades. All the cuts of a layer are one shuffled pool: what was heard lately waits until most of the rest has
//          played, and what comes back comes with another pitch, level, bearing and distance. Voices and Footsteps of a layer take turns.
//   Loops: a loop (a bed below) plays sections of 8 to 20 s, crossfaded over 3 s, always the part unheard for longest; a stereo file keeps its
//          sides, a mono one plays another section on each side. A short one (under 12 s) is a seamless loop, one side 37 % round from the other.
//   Everything goes to one bus (stereo, binaural, 5.1 or 7.1 by SkSpatial), with each sound's early reflections (BiomeRoom.h) and a diffused
//   reverb sized by the Environment, then a limiter. Room sets how much of both.
//
// Nothing is generated. With no sound in a layer, the layer is silent. The view hands the editor every live voice (bearing, distance, level)
// so the window can show the simulation: you in the middle, the sounds where they are.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "BiomeParams.h"
#include "BiomePrep.h"
#include "BiomeRoom.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <vector>

namespace bio
{
    class Dsp
    {
    public:
        static constexpr int kVoices = 36, kMaxOn = 32;   // four spare, for the ones that are fading out to make room
        static constexpr int kShown = 24;
        static constexpr int kMemTail = kTail;            // the files in a tile (BiomePrep.h), saved with the sounds
        static constexpr bool kMemSparse = true;          // (opt-in, SkProcessor.h) the memory only reaches as far as the last slot that holds a sound
        static constexpr double kAgain = 0.6;             // s: how long before a cut that is still sounding may start again (when nothing else is free)

        struct Dot { float x = 0, z = 0, level = 0; int layer = 0; };   // where on the island (m)
        static constexpr int kLog = 6;
        struct Play { int serial = 0, sound = 0, tile = 0, file = 0; float semis = 0, db = 0, az = 0, dist = 0; bool up = false; };
        struct View
        {
            std::array<Dot, kShown> dots {};
            int n = 0;
            std::array<float, kSpots> flash {};     // a layer that has just fired
            std::array<Play, kLog> log {};
            int mode = 0;      // sk::OutMode
            std::array<float, kBeds> bedLevel {};
            std::array<float, kTiles> slotLen {};      // seconds in each tile (a bed: all its parts)
            float level = 0.0f;
            bool halted = false;                       // waiting for the timeline (Follow Timeline)
            int fired = 0, files = 0;               // files: the sounds in all the tiles
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kSlotSeconds * sr);
            hop = cap - (int) std::lround (kPartLap * sr);
            std::vector<float>().swap (mAudio);   // nothing held until a sound is loaded
            mMeta.assign ((size_t) (kSlots * (3 + kTail)), 0.0f);
            prepareMemory (mAudio, mMeta, sr, mPrep);
            spatial.prepare (sr);
            limiter.prepare (sr);
            reverb.prepare (sr, 2.0, 7717u);
            reverb.setDiffusion (0.6);
            envNow = -1;   // the reverb was just made anew: derive() must give it the Environment again
            echoes.prepare (sr);
            for (auto& v : voices) v = Voice();
            for (auto& b : beds) b = Bed();
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = kParams[i].def;
            kGlide = 1.0 - std::exp (-1.0 / (0.03 * sr)); kFlash = std::exp (-1.0 / (0.25 * sr)); kDuck = 1.0 / (0.02 * sr);
            derive();
            reset();
        }

        void reset()
        {
            for (auto& v : voices) v.on = false;
            for (auto& b : beds) { b.on = false; b.rise = 0.0; }
            bedLpL = {}; bedLpR = {};
            reverb.reset(); limiter.reset(); echoes.clear();
            for (auto& p : bedEcho) p.clear();
            moved = true;   // the loops find their reflections again
            level = 0.0; fired = 0; for (auto& f : flash) f = 0.0f;
            for (auto& p : playLog) p = Play();
            clock = 0; duck = 1.0; ducking = false; snap = true;
            regenerate (seed);
        }

        // A new roll: other times, places and cuts, from now on (what is sounding ends by itself). The times are drawn at the next sample, when the
        // engine has the real settings (after a restart it still holds the defaults here).
        void regenerate (unsigned int s) { seed = s ? s : 1u; rng.seed (seed); bedRng.seed (seed ^ 0x5bd1e995u); newRoll = true; }
        void setOutput (sk::OutMode m, double lfe) { spatial.setLfe (lfe); if (m != spatial.mode()) { spatial.setMode (m); moved = true; echoes.clear(); for (auto& v : voices) v.echo.n = 0; } }
        // Follow Timeline: in a host with a timeline (setHostClock; not the standalone app, not a render) it plays only while that moves
        void setTransport (double, double, bool playing) { hostPlaying = playing; }
        void setHostClock (bool b) { hostClock = b; }
        bool halted() const { return prm[(size_t) pFollow] > 0.5f && hostClock && ! hostPlaying; }
        void command (int) {}
        int getLatencySamples() const { return limiter.latency(); }
        int maxLatencySamples() const { return getLatencySamples(); }

        // ---- your sounds (saved with the session): slot s holds cap samples; meta: length, peak, flag
        int memSlots() const { return kSlots; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool) {}
        // (opt-in, SkProcessor.h) what the engine knows about the sounds: worked out off the audio thread, swapped in with them
        using MemPrep = Prep;
        static void prepareMemory (std::vector<float>& audio, const std::vector<float>& meta, double rate, MemPrep& p) { prep::run (audio, meta, (int) (kSlotSeconds * rate), rate, p); }
        MemPrep& memPrep() { return mPrep; }
        // (opt-in) new sounds are waiting: fade out first (20 ms), true when they may be swapped in
        bool readyForSwap()
        {
            bool sounding = false;
            for (auto& v : voices) sounding = sounding || (v.on && v.wait <= 0);
            for (auto& b : beds) sounding = sounding || b.on;
            if (! sounding || duck <= 0.0) return true;
            ducking = true; return false;
        }
        void memorySwapped()
        {
            if ((int) mMeta.size() < kSlots * 3)
            {
                mAudio.clear();
                mMeta.assign ((size_t) (kSlots * (3 + kTail)), 0.0f);
                prepareMemory (mAudio, mMeta, sr, mPrep);
            }
            // what plays a sound that is another one now ends here (the output is down); the rest goes on
            const bool was = ducking; ducking = false;
            for (auto& v : voices) if (v.on && spot (v.slot).key != v.key) v.on = false;
            for (auto& b : beds) if (b.on && (bedKey (b.cur.tile) != b.cur.key || (b.xAt >= 0 && bedKey (b.next.tile) != b.next.key))) { b.on = false; b.rise = 0.0; b.riseBy = was ? 1.0 / (1.0 * sr) : 0.0; }
            for (int t = 0; t < kPieces; ++t) if (spot (t).key != keyWas[(size_t) t]) { keyWas[(size_t) t] = spot (t).key; for (auto& h : heard[(size_t) t]) h = 0; }
            for (int t = 0; t < kBedTiles; ++t) if (bedInfo (t).key != bedKeyWas[(size_t) t]) { bedKeyWas[(size_t) t] = bedInfo (t).key; for (auto& h : bedHeard[(size_t) t]) h = -1.0e9; }
            ++memVersion;
        }

        void setParams (const float* v)
        {
            if (std::memcmp (prm.data(), v, sizeof (float) * (size_t) kNumParams) == 0) return;
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            derive();
        }

        //======================================================================
        inline void process (double, double, double* out)
        {
            if (newRoll) roll();
            const bool still = halted();
            if (moved) place();
            if (snap) { snap = false; lvlNow = lvlTgt; bedNow = bedG; if (still) bedNow = {}; wideNow = bedWide; bedAirNow = bedAir; roomNow = roomG; echoNow = echoG; outNow = outG; bedPanL = bedTgtL; bedPanR = bedTgtR; }
            ++clock;
            sk::Bus bus, tail;
            spatial.begin (bus); spatial.begin (tail);
            double send = 0.0;

            // the one-shots. due counts in average gaps, so Density and Activity act on the wait that is left
            for (int l = 0; l < kSpots; ++l)
            {
                const auto L = (size_t) l;
                lvlNow[L] += (lvlTgt[L] - lvlNow[L]) * kGlide; flash[L] *= (float) kFlash;
                if (! still) due[L] -= rate[L];   // (the waits stand with the timeline)
                if (! still && due[L] <= 0.0 && rate[L] > 0.0)
                {
                    // speech and footsteps take turns: one waits for the one before it, one average gap at most, then lets this turn go
                    if (takesTurns (l) && busy (l)) { if (due[L] < -1.0) due[L] = gapDraw(); }
                    else due[L] = fire (l) ? gapDraw() : std::min (0.1, 0.25 * sr * rate[L]);   // (nothing free yet: the turn waits, it is not lost)
                }
            }
            for (auto& v : voices)
            {
                if (! v.on) continue;
                if (still) { if (v.wait > 0) { v.on = false; continue; } if (! v.dying) { v.dying = true; v.leave = 1.0; } }
                if (v.wait > 0) { --v.wait; continue; }
                const double x = readPiece (v.slot, v.pos);
                double f = 1.0;
                if (v.age < v.fin) f = rise (v.age / v.fin);
                const double left = (v.endAt - v.pos) / v.inc;
                if (left < v.fout) f *= rise (left / v.fout);
                if (v.dying) { v.leave -= 1.0 / (0.1 * sr); if (v.leave <= 0.0) { v.on = false; continue; } f *= v.leave; }
                v.pos += v.inc; v.age += 1.0;
                v.lp += v.lpC * (x - v.lp);
                const double s = v.lp * v.gain * f * lvlNow[(size_t) v.layer];
                bus.add (s, v.pan);
                v.elp += echoC * (s - v.elp);
                echoes.add (v.elp, v.echo, bus.n);
                send += s * v.send;
                if (v.pos >= v.endAt || v.pos >= (double) v.len) v.on = false;
            }

            // the beds
            for (int b = 0; b < kBeds; ++b)
            {
                const auto B = (size_t) b;
                bedNow[B] += ((still ? 0.0 : bedG[B]) - bedNow[B]) * kGlide; wideNow[B] += (bedWide[B] - wideNow[B]) * kGlide;
                if (bedNow[B] < 1.0e-5) { if (bedEcho[B].has && bedG[B] <= 0.0) bedEcho[B].clear(); bedLvlNow[B] *= 0.9995; if (bedG[B] <= 0.0) { beds[B].on = false; beds[B].rise = 0.0; } continue; }
                double l = 0.0, r = 0.0;
                if (! bedRead (b, l, r)) { bedLvlNow[B] *= 0.9995; continue; }
                bedAirNow[B] += (bedAir[B] - bedAirNow[B]) * kGlide;   // the air takes a far loop's highs, as it does a one-shot's
                bedLpL[B] += bedAirNow[B] * (l - bedLpL[B]); bedLpR[B] += bedAirNow[B] * (r - bedLpR[B]); l = bedLpL[B]; r = bedLpR[B];
                const double g = bedNow[B], w = wideNow[B], mono = 0.5 * (l + r);
                l = mono + w * (l - mono); r = mono + w * (r - mono);
                sk::approach (bedPanL[B], bedTgtL[B], 0.002, bus.n); sk::approach (bedPanR[B], bedTgtR[B], 0.002, bus.n);
                bus.add (l * g, bedPanL[B]); bus.add (r * g, bedPanR[B]);
                auto& ep = bedEcho[B];
                ep.lp += echoC * (0.5 * (l + r) * g - ep.lp);
                echoes.add (ep.lp, ep, bus.n);
                send += 0.25 * g * (l + r);
                bedLvlNow[B] += (std::abs (l + r) * g - bedLvlNow[B]) * 0.0005;
            }

            // the early reflections that arrive now (Room sets how loud)
            echoNow += (echoG - echoNow) * kGlide;
            echoes.read (bus, echoNow);

            // new sounds are coming: down, they are swapped in, and up again
            if (ducking) duck = std::max (0.0, duck - kDuck); else if (duck < 1.0) duck = std::min (1.0, duck + 0.4 * kDuck);
            if (duck < 1.0) { bus.scaleAll (duck); send *= duck; }

            // the room
            roomNow += (roomG - roomNow) * kGlide; outNow += (outG - outNow) * kGlide;
            double lines[8], rL = 0.0, rR = 0.0;
            reverb.processMulti (send * roomNow, lines, rL, rR);
            spatial.reverb (tail, lines, rL, rR);
            bus.mix (tail);
            bus.scaleAll (outNow);
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
            for (int i = spatial.outputs(); i < sk::MaxOut; ++i) out[i] = 0.0;
            level = std::max (level * 0.9998, std::abs (out[0]) + std::abs (out[1]));
        }

        void fillView (View& vw) const
        {
            int n = 0;
            for (const auto& v : voices)
                if (v.on && v.wait <= 0 && n < kShown) vw.dots[(size_t) n++] = { (float) v.wx, (float) v.wz, (float) std::min (1.0, v.gain * lvlNow[(size_t) v.layer] * 3.0), v.layer };
            vw.n = n;
            for (int l = 0; l < kSpots; ++l) vw.flash[(size_t) l] = (float) flash[(size_t) l];
            for (int b = 0; b < kBeds; ++b) vw.bedLevel[(size_t) b] = (float) std::min (1.0, bedLvlNow[(size_t) b] * 4.0);
            for (int s = 0; s < kSpotTiles; ++s) vw.slotLen[(size_t) s] = (float) (slotLen (s) / sr);
            for (int b = 0; b < kBedTiles; ++b) if (bedInfo (b).len > 0) vw.slotLen[(size_t) bedPart (b, 0)] = (float) (bedInfo (b).len / sr);
            vw.log = playLog; vw.mode = (int) spatial.mode();
            vw.files = 0; for (auto& p : mPrep.spot) vw.files += p.len > 0; for (auto& b : mPrep.bed) vw.files += b.len > 0;
            vw.level = (float) std::min (1.0, level * 1.5); vw.fired = fired;
            vw.halted = halted();
        }

    private:
        struct Voice
        {
            bool on = false, dying = false;
            int slot = 0, len = 0, layer = 0, wait = 0;
            unsigned int key = 0;
            room::Set echo; double elp = 0;
            double pos = 0, from = 0, inc = 1, endAt = 0, gain = 0, lp = 0, lpC = 1, send = 0, wx = 0, wz = 0, age = 0, fin = 1, fout = 1, leave = 1;
            sk::Pan pan;
        };
        // a stretch of a bed's tile: where its left and right side read from (samples), and for how long
        struct Section { int tile = 0; unsigned int key = 0; double fromL = 0, fromR = 0, len = 0, at = 0; };
        struct Bed { bool on = false; Section cur, next; double xAt = -1, xLen = 1, rho = 0, rise = 0, riseBy = 0; };

        static double rise (double u) { return u <= 0.0 ? 0.0 : u >= 1.0 ? 1.0 : 0.5 + 0.5 * sk::sin01 (0.5 * u + 0.75); }   // a raised cosine
        const SpotInfo& spot (int t) const { return (size_t) t < mPrep.spot.size() ? mPrep.spot[(size_t) t] : noSpot; }
        const BedInfo& bedInfo (int t) const { return (size_t) t < mPrep.bed.size() ? mPrep.bed[(size_t) t] : noBed; }
        unsigned int bedKey (int t) const { return bedInfo (t).key; }
        int slotLen (int s) const { return (int) mMeta.size() >= (s + 1) * 3 ? std::min (cap, (int) mMeta[(size_t) (s * 3)]) : 0; }
        double readPiece (int piece, double p) const
        {
            const auto& o = spot (piece); const int i = (int) p; if (p < 0.0 || o.start + i + 1 >= cap) return 0.0;
            const double f = p - (double) i; const float* a = mAudio.data() + (size_t) (piece / kMaxFiles) * (size_t) cap + o.start;
            return a[i] * (1.0 - f) + (i + 1 < o.len ? a[i + 1] * f : 0.0);
        }

        // ---- the one-shots. A sound is a `piece`: one file in a tile (pieceOf (tile, file))
        int categoryOf (int tile) const { const int c = spot (tile).cat; return c >= 0 ? c : std::clamp ((int) std::lround (prm[(size_t) (pCat0 + tile / (kSpotSlots * kMaxFiles))]), 0, kCategories - 1); }
        bool takesTurns (int l) const
        {
            for (int i = 0; i < kSpotSlots * kMaxFiles; ++i) { const int t = pieceOf (spotFirst (l)) + i; if (spot (t).len > 0) { const int c = categoryOf (t); if (c == cVoices || c == cSteps) return true; } }
            return false;
        }
        bool busy (int l) const { for (auto& v : voices) if (v.on && ! v.dying && v.layer == l) return true; return false; }
        // the wait to the next sound in average gaps: the mean of three draws, so few pile-ups (0.4 % under a tenth of the average, pure chance: 9.5 %) and few holes
        double gapDraw() { double s = 0.0; for (int i = 0; i < 3; ++i) s -= std::log (std::max (1.0e-6, rng.uni())); return s / 3.0; }
        void roll()
        {
            newRoll = false;
            for (auto& d : due) d = gapDraw() * rng.uni();
            for (auto& t : heard) for (auto& h : t) h = 0;
            for (auto& t : bedHeard) for (auto& h : t) h = -1.0e9;
            plays = 0; for (auto& t : lastTile) t = -1;
            for (auto& t : lastPitch) t = 0.0;
            for (auto& a : lastX) a = 1.0e9;
        }

        // the cuts a tile offers: its phrases, the places in a flowing sound (every 2 s), or the whole of it
        int cutsOf (int t) const
        {
            const auto& s = spot (t); if (s.len < 256) return 0;
            if (variation <= 0.0 || (s.kind == SpotInfo::flowing && wholeOnly (t))) return 1;
            return s.kind == SpotInfo::phrases ? s.nEv : s.kind == SpotInfo::flowing ? std::max (1, (int) (s.len / (2.0 * sr)) - 1) : 1;
        }
        bool wholeOnly (int t) const { const int c = categoryOf (t); return c == cVoices || c == cSteps; }   // no clear pauses in speech or steps: never cut

        struct Cut { double from = 0, to = 0, fin = 0, fout = 0; int a = 0, b = 0; };   // samples; a..b: the cuts it uses up
        Cut cutOf (int t, int k)
        {
            const auto& s = spot (t); Cut c; c.to = s.len; c.fin = s.headFade * sr; c.fout = s.tailFade * sr;
            const int n = cutsOf (t); const double loose = std::min (1.0, variation / 0.6);   // 0 = all of it, 1 (from Variation 60) = short cuts
            if (n <= 1 && (s.kind != SpotInfo::flowing || variation <= 0.0 || wholeOnly (t)))
            {
                if (s.kind == SpotInfo::flowing) { c.fin = std::max (c.fin, std::min (0.7 * sr, 0.2 * s.len)); c.fout = std::max (c.fout, std::min (1.0 * sr, 0.25 * s.len)); }
                if (variation <= 0.0) c.b = kMaxEv - 1;
                return c;
            }
            if (s.kind == SpotInfo::phrases)
            {
                int run = 1 + rng.below (3); if (categoryOf (t) == cSteps) run += 2;
                run = std::min (n, run + (int) std::lround ((1.0 - loose) * (n - run)));
                int a = std::clamp (k - rng.below (run), 0, n - run), b = a + run - 1;
                while (s.evB[b] - s.evA[a] < 0.5 * sr && (b < n - 1 || a > 0)) { if (b < n - 1) ++b; else --a; }   // never a scrap
                c.from = s.evA[a]; c.to = s.evB[b]; c.a = a; c.b = b;
                if (a > 0) c.fin = (s.noisy ? 0.13 : 0.004) * sr;                       // it begins in the pause before the phrase, so the attack keeps its edge
                if (b < n - 1) c.fout = (s.noisy ? 0.13 : 0.03) * sr;
                return c;
            }
            const double most = s.len, want = std::min (most, rng.range (3.0, 7.0) * sr), d = want + (1.0 - loose) * (most - want);
            const double lo = std::min (2.0 * sr * k, most - d), f = std::max (0.0, lo + rng.uni() * std::min (2.0 * sr, most - d - lo));
            c.from = f < 0.4 * sr ? 0.0 : quietNear (t, f); c.to = std::min (most, quietNear (t, std::min (most, c.from + d)));
            if (c.to - c.from < 2.0 * sr) c.to = std::min (most, c.from + 3.0 * sr);
            if (c.to - c.from < 2.0 * sr) c.from = std::max (0.0, c.to - 3.0 * sr);
            const double len = c.to - c.from;
            c.fin = std::min (rng.range (0.7, 1.0) * sr, 0.25 * len); c.fout = std::min (rng.range (1.0, 1.6) * sr, 0.35 * len);
            const int mid0 = (int) ((c.from + 0.5 * sr) / (2.0 * sr)), mid1 = (int) ((c.to - 1.0 * sr) / (2.0 * sr));
            c.a = std::clamp (mid0, 0, n - 1); c.b = std::clamp (std::max (mid1, k), c.a, n - 1);
            return c;
        }
        // the quietest 5 ms within 0.4 s of a place
        double quietNear (int t, double at) const
        {
            const double h = sr / kEnvHop; const int c = (int) (at / h), m = (int) (spot (t).len / h); int b = std::clamp (c, 0, std::max (0, m - 1));
            const int off = (int) (spot (t).start * (double) kEnvHop / sr);
            const float* e = mPrep.env.data() + (size_t) (t / kMaxFiles) * (size_t) mPrep.envLen + off;
            for (int i = std::max (0, c - 80); i < std::min (std::min (m, mPrep.envLen - off), c + 80); ++i) if (e[i] < e[b]) b = i;
            return c >= m ? (double) spot (t).len : b * h;
        }

        // false: there is something to play, but not yet (it is tried again shortly)
        bool fire (int l)
        {
            // the pool: every cut of every sound in the layer, the longest unheard first
            struct E { int tile, cut; unsigned int when; };
            E e[kPool]; int n = 0, own[kSpotSlots * kMaxFiles] = {}; const int first = pieceOf (spotFirst (l));
            for (int i = 0; i < kSpotSlots * kMaxFiles; ++i)
            {
                const int t = first + i, c = std::min ({ kMaxEv, kPool - n, cutsOf (t) });
                for (int k = 0; k < c; ++k) e[n++] = { t, k, heard[(size_t) t][(size_t) k] };
                own[i] = c;
            }
            if (n == 0) return true;
            std::sort (e, e + n, [] (const E& a, const E& b) { return a.when != b.when ? a.when < b.when : a.tile != b.tile ? a.tile < b.tile : a.cut < b.cut; });
            const int open = std::max (1, (int) std::ceil (0.4 * n)), last = lastTile[(size_t) l];
            const bool avoid = last >= 0 && own[last - first] * 2 <= n && own[last - first] < n;   // not the same file twice in a row, unless it holds most of the pool
            int cand[kPool], nc = 0;
            for (int i = 0; i < open; ++i) if (! (avoid && e[i].tile == last)) cand[nc++] = i;
            for (int i = open; i < n && nc == 0; ++i) if (! (avoid && e[i].tile == last)) cand[nc++] = i;
            if (nc == 0) return true;
            int at = cand[rng.below (nc)];
            Cut c = cutOf (e[at].tile, e[at].cut);
            if (liesOver (e[at].tile, c))
            {
                // the pick is still sounding: any other cut that is free, the longest unheard first
                const int was = at; bool found = false;
                for (int i = 0; i < n && ! found; ++i)
                {
                    if (i == was) continue;
                    const Cut o = cutOf (e[i].tile, e[i].cut);
                    if (! liesOver (e[i].tile, o)) { at = i; c = o; found = true; }
                }
                // nothing is free (one file, asked for often): it starts again over itself, but not on top of a start
                if (! found && justBegun (e[at].tile)) return false;
            }
            const E pick = e[at];
            const int slot = pick.tile; const auto& info = spot (slot);

            Voice* v = nullptr; int on = 0;
            for (auto& x : voices) { if (! x.on) { if (v == nullptr) v = &x; } else if (! x.dying) ++on; }
            if (on >= kMaxOn) { Voice* q = nullptr; for (auto& x : voices) if (x.on && ! x.dying && (q == nullptr || x.gain * lvlNow[(size_t) x.layer] < q->gain * lvlNow[(size_t) q->layer])) q = &x; if (q != nullptr) q->dying = true; }   // the quietest makes room
            if (v == nullptr) return false;

            ++plays; for (int k = c.a; k <= std::min (c.b, kMaxEv - 1); ++k) heard[(size_t) slot][(size_t) k] = plays;
            const auto L = (size_t) l;
            const int cat = categoryOf (slot);
            const double var = variation, range = std::max (3.0, (double) prm[(size_t) (pRng0 + l)]);
            const double cx = prm[(size_t) (pX0 + l)], cz = prm[(size_t) (pZ0 + l)];
            // where: in the middle, or at random inside the range and not where the last one was. Footsteps carry on from there
            const bool spread = prm[(size_t) (pSpread0 + l)] > 0.5f;
            double x = cx, z = cz;
            if (spread)
            {
                double best = -1.0;
                for (int i = 0; i < 3; ++i)
                {
                    const double a = rng.range (-sk::pi, sk::pi), d = range * std::sqrt (rng.uni()), tx = cx + d * std::cos (a), tz = cz + d * std::sin (a);
                    const double far = lastX[L] > 1.0e8 ? 1.0 : std::hypot (tx - lastX[L], tz - lastZ[L]) / range;
                    if (far > best) { best = far; x = tx; z = tz; }
                }
                if (cat == cSteps && lastX[L] < 1.0e8)
                {
                    x = lastX[L] + rng.bip() * 1.5; z = lastZ[L] + rng.bip() * 1.5;
                    const double d = std::hypot (x - cx, z - cz); if (d > range) { x = cx + (x - cx) * range / d; z = cz + (z - cz) * range / d; }
                }
            }
            lastX[L] = x; lastZ[L] = z; lastTile[L] = slot;
            double az = 0.0, dist = 0.0; bearing (x, z, az, dist); dist = std::max (0.5, dist);
            const double el = kGrounded[cat] ? 0.0
                            : spread ? (rng.chance (height) ? rng.range (0.1, 0.7) : 0.0)
                                     : std::min (0.7, std::atan2 (std::max (0.0, (double) prm[(size_t) (pLift0 + l)] - 1.6), dist));
            // the pitch: the one of three draws farthest from this sound's last one. Speech and bells wander by a semitone at most
            double p = 0.0, best = -1.0;
            for (int i = 0; i < 3; ++i) { const double q = rng.bip(), far = std::abs (q - lastPitch[(size_t) slot]); if (far > best) { best = far; p = q; } }
            lastPitch[(size_t) slot] = p;
            double most = prm[(size_t) (pPit0 + l)] * 0.01 * 6.0 * (0.4 + 0.6 * var); if (cat == cVoices || cat == cBells) most = std::min (1.0, 0.35 * most);

            *v = Voice(); v->on = true; v->slot = slot; v->key = info.key; v->len = info.len; v->layer = l; v->pos = v->from = c.from; v->endAt = c.to;
            v->inc = std::pow (2.0, p * most / 12.0);
            const double lasts = (c.to - c.from) / v->inc;
            v->fin = std::max (1.0, std::min (c.fin, 0.5 * lasts)); v->fout = std::max (1.0, std::min (c.fout, 0.5 * lasts));
            const double jit = rng.bip() * 3.0 * var, fall = window (cx, cz, range) * 4.0 / (4.0 + dist);   // the range's edge, and a little more than inverse distance
            v->gain = info.gain * sk::dbToLin (jit) * fall;
            const double cutoff = 18000.0 / (1.0 + dist * air * 0.12);
            v->lpC = 1.0 - std::exp (-6.283185307179586 * std::min (cutoff, 0.45 * sr) / sr);
            v->send = 0.08 + 0.8 * dist / (dist + 30.0);               // by the distance itself, so sounds in one place share one room
            v->wait = (int) (std::min (dist, 250.0) / 343.0 * sr);
            v->wx = x; v->wz = z;
            spatial.placePan (v->pan, az, el, std::sin (az));
            const double up = el > 0.05 ? room::kEar + dist * std::tan (el) : kGrounded[cat] ? 0.3 : std::max (0.3, (double) prm[(size_t) (pLift0 + l)]);
            reflect (v->echo, x, up, z);
            flash[L] = 1.0f; ++fired;
            auto& e_ = playLog[(size_t) (fired % kLog)];
            e_ = { fired, l, slot / kMaxFiles, slot % kMaxFiles, (float) (p * most),
                   (float) (20.0 * std::log10 (std::max (1.0e-6, fall * sk::dbToLin (jit) * lvlTgt[L]))), (float) az, (float) dist, el > 0.05 };
            return true;
        }
        // is this cut (mostly) sounding already?
        bool liesOver (int slot, const Cut& c) const
        {
            for (const auto& x : voices) if (x.on && x.slot == slot && c.from < x.endAt && c.to > x.from && std::min (c.to, x.endAt) - std::max (c.from, x.from) > 0.5 * std::min (c.to - c.from, x.endAt - x.from)) return true;
            return false;
        }
        bool justBegun (int slot) const { for (const auto& x : voices) if (x.on && x.slot == slot && x.age < kAgain * sr) return true; return false; }

        // ---- the listener
        // the direction (radians, 0 = ahead, + = right) and distance (m) of a place on the island
        void bearing (double x, double z, double& az, double& dist) const
        {
            const double dx = x - prm[pEarX], dz = z - prm[pEarZ], y = prm[pYaw] * sk::pi / 180.0;
            dist = std::hypot (dx, dz);
            az = std::atan2 (dx * std::cos (y) - dz * std::sin (y), -(dx * std::sin (y) + dz * std::cos (y)));
        }
        // 1 inside the inner half of the range, 0 at its edge and beyond
        double window (double x, double z, double range) const { double a = 0, d = 0; bearing (x, z, a, d); return std::clamp (2.0 * (1.0 - d / range), 0.0, 1.0); }
        // how awake a sound is (0..1): placed, and its time of day
        double awake (int l) const
        {
            return prm[(size_t) (pOn0 + l)] > 0.5f ? awakeAt ((int) std::lround (prm[(size_t) (pWhen0 + l)]), prm[pHour]) : 0.0;
        }
        // the loops' levels and directions, when the listener, a place or a setting has changed
        void place()
        {
            moved = false;
            for (int l = 0; l < kSounds; ++l)
            {
                const auto L = (size_t) l;
                double az = 0.0, d = 0.0; bearing (prm[(size_t) (pX0 + l)], prm[(size_t) (pZ0 + l)], az, d);
                const double lvl = prm[(size_t) (pLvl0 + l)], w = prm[(size_t) (pWid0 + l)] * 0.01;
                const bool loop = prm[(size_t) (pLoop0 + l)] > 0.5f;
                bedG[L] = loop && lvl > -47.9 ? awake (l) * sk::dbToLin (lvl) * window (prm[(size_t) (pX0 + l)], prm[(size_t) (pZ0 + l)], std::max (3.0, (double) prm[(size_t) (pRng0 + l)])) : 0.0;
                bedWide[L] = w;
                // Standing in it (under 3 m) it is all round: the picture straight ahead gives way to its true direction as you step out. The
                // two are mixed by power, so nothing jumps when you turn with it behind you
                const double near = std::clamp (d / 3.0, 0.0, 1.0);
                const int cat = std::clamp ((int) std::lround (prm[(size_t) (pCat0 + l)]), 0, kCategories - 1);
                const double el = kGrounded[cat] ? 0.0 : std::min (0.7, std::atan2 (std::max (0.0, (double) prm[(size_t) (pLift0 + l)] - room::kEar), std::max (0.5, d)));
                for (int side = 0; side < 2; ++side)
                {
                    const double half = (side == 0 ? -0.5 : 0.5) * w * sk::pi, far = sk::wrapPi (az + half);
                    sk::Pan here, there; spatial.placePan (here, half, el, std::sin (half)); spatial.placePan (there, far, el, std::sin (far));
                    auto& to = side == 0 ? bedTgtL[L] : bedTgtR[L];
                    for (int c = 0; c < sk::MaxV; ++c) to.g[c] = std::sqrt (near * there.g[c] * there.g[c] + (1.0 - near) * here.g[c] * here.g[c]);
                }
                const double cutoff = 18000.0 / (1.0 + d * air * 0.12);
                bedAir[L] = 1.0 - near * std::exp (-6.283185307179586 * std::min (cutoff, 0.45 * sr) / sr);
                if (loop) { room::Set set; reflect (set, prm[(size_t) (pX0 + l)], std::max (0.3, (double) prm[(size_t) (pLift0 + l)]), prm[(size_t) (pZ0 + l)]); bedEcho[L].aim (set); }
            }
        }

        void reflect (room::Set& set, double x, double up, double z) const
        {
            room::work (set, envNow, spatial, sr, echoes.longest(), x, up, z, prm[(size_t) pEarX], prm[(size_t) pEarZ], prm[(size_t) pYaw] * sk::pi / 180.0);
        }

        // ---- the beds
        static bool isShort (const BedInfo& i, double rate) { return i.len < 12.0 * rate; }
        double bedSample (int tile, int chan, double p) const
        {
            const auto& i = bedInfo (tile); const int pos = (int) p, k = std::min (pos / hop, i.parts - 1), in = pos - k * hop, lap = cap - hop;
            if (pos < 0 || pos >= i.len) return 0.0;
            const float* a = mAudio.data() + (size_t) bedPart (tile, chan * i.parts + k) * (size_t) cap;
            // two parts share `lap` samples: over the middle half of it one gives way to the other (their own ends are not exact after a resampling)
            if (k > 0 && in < lap * 3 / 4)
            {
                const float* b = mAudio.data() + (size_t) bedPart (tile, chan * i.parts + k - 1) * (size_t) cap;
                const double w = std::clamp ((in - lap / 4) / (0.5 * lap), 0.0, 1.0);
                return a[in] * w + b[hop + in] * (1.0 - w);
            }
            return a[in];
        }
        // one side of a section: a long sound straight on, a short one as a seamless loop (its last second crossfades into its first)
        double sideRead (const Section& s, bool right, double at) const
        {
            const auto& i = bedInfo (s.tile); const int ch = right && i.chans == 2 ? 1 : 0; double p = (right ? s.fromR : s.fromL) + at;
            if (! isShort (i, sr)) return bedSample (s.tile, ch, p);
            const double xf = std::max (1.0, std::floor (std::min (0.25 * i.len, 1.0 * sr))), L = i.len - xf;
            if (p >= L) p = std::fmod (p, L);
            const double x = bedSample (s.tile, ch, p);
            if (p >= xf) return x;
            const double w = 0.25 * p / xf; return x * sk::sin01 (w) + bedSample (s.tile, ch, L + p) * sk::sin01 (w + 0.25);
        }
        bool bedRead (int b, double& l, double& r)
        {
            auto& d = beds[(size_t) b];
            if (! d.on)
            {
                if (! chooseSection (b, d.cur, nullptr)) return false;
                d.on = true; d.xAt = -1.0; d.rise = 0.0; if (d.riseBy <= 0.0) d.riseBy = 1.0 / (0.03 * sr);   // soft, but at once: a render does not start with a hole
            }
            const double gc = bedInfo (d.cur.tile).gain;
            l = sideRead (d.cur, false, d.cur.at) * gc; r = sideRead (d.cur, true, d.cur.at) * gc;
            if (d.xAt < 0.0 && d.cur.at >= d.cur.len - bedCross (d.cur.tile))
            {
                if (chooseSection (b, d.next, &d.cur)) { d.xAt = 0.0; d.xLen = std::max (1.0, d.cur.len - d.cur.at); }
                else d.cur.at = 0.0;
            }
            if (d.xAt >= 0.0)
            {
                const double w = d.xAt / d.xLen, a = sk::sin01 (0.25 * w + 0.25), c = sk::sin01 (0.25 * w), k = 1.0 / std::sqrt (1.0 + 2.0 * d.rho * a * c), gn = bedInfo (d.next.tile).gain;
                l = k * (l * a + sideRead (d.next, false, d.next.at) * gn * c); r = k * (r * a + sideRead (d.next, true, d.next.at) * gn * c);
                d.next.at += 1.0; d.xAt += 1.0;
                if (d.xAt >= d.xLen) { d.cur = d.next; d.xAt = -1.0; d.cur.at -= 1.0; }
            }
            d.cur.at += 1.0;
            if (d.rise < 1.0) { d.rise = std::min (1.0, d.rise + d.riseBy); const double f = rise (d.rise); l *= f; r *= f; if (d.rise >= 1.0) d.riseBy = 0.0; }
            return true;
        }
        double bedCross (int tile) const { return std::min (3.0 * sr, 0.25 * bedInfo (tile).len); }
        // the next section of a bed: of 12 places in each of its sounds, the one unheard for longest
        bool chooseSection (int b, Section& s, const Section* now)
        {
            int tiles[kBedSlots], n = 0;
            for (int i = 0; i < kBedSlots; ++i) if (bedInfo (b * kBedSlots + i).len >= 256) tiles[n++] = b * kBedSlots + i;
            if (n == 0) return false;
            int t = tiles[0]; if (n == 2) t = now != nullptr ? (now->tile == tiles[0] ? tiles[1] : tiles[0]) : tiles[bedRng.below (2)];
            const auto& i = bedInfo (t); s = Section(); s.tile = t; s.key = i.key;
            if (isShort (i, sr))
            {
                const double L = i.len - std::max (1.0, std::floor (std::min (0.25 * i.len, 1.0 * sr)));
                s.fromR = i.chans == 2 ? 0.0 : std::floor (0.37 * L); s.len = n == 1 ? 1.0e15 : std::floor (bedRng.range (12.0, 20.0) * sr);
                if (now != nullptr) { const double o = std::floor (bedRng.uni() * L); s.fromL += o; s.fromR += o; }
            }
            else
            {
                const double secs = i.len / sr; s.len = std::floor (std::min (0.6 * secs, bedRng.range (8.0, 20.0)) * sr);
                s.fromL = unheard (t, s.len, -1.0e9); mark (t, s.fromL, s.len);
                s.fromR = s.fromL; if (i.chans == 1) { s.fromR = unheard (t, s.len, s.fromL); mark (t, s.fromR, s.len); }
            }
            beds[(size_t) b].rho = 0.0;
            if (now != nullptr) beds[(size_t) b].rho = align (*now, s);
            return true;
        }
        double unheard (int t, double len, double other)
        {
            const double room = bedInfo (t).len - len, now = clock / sr; double best = -1.0e18, at = 0.0;
            for (int c = 0; c < 12; ++c)
            {
                const double f = std::floor (room * bedRng.uni()); double sum = 0.0, least = 1.0e18; int k = 0;
                for (int j = (int) (f / sr); j < (int) ((f + len) / sr) && j < kBedSecs; ++j) { const double age = std::min (600.0, now - bedHeard[(size_t) t][(size_t) j]); sum += age; least = std::min (least, age); ++k; }
                double v = sum / std::max (1, k) + 2.0 * least; if (other > -1.0e8) v += std::min (len, std::abs (f - other)) / sr * 4.0;
                if (v > best) { best = v; at = f; }
            }
            return at;
        }
        void mark (int t, double from, double len) { const double now = clock / sr; for (int j = (int) (from / sr); j < (int) ((from + len) / sr) && j < kBedSecs; ++j) bedHeard[(size_t) t][(size_t) j] = now + (j - from / sr); }
        // moves the new section by up to 8 ms so that a hum meets itself in step, and says how alike the two are (0..1), which sets the crossfade's shape
        double align (const Section& a, Section& s) const
        {
            const int step = std::max (1, (int) (sr / 6000.0)), lag = (int) (0.008 * sr), n = 200; const double mid = 0.5 * bedCross (a.tile); double best = 0.0; int at = 0;
            double x[200], ex = 0.0; for (int k = 0; k < n; ++k) { x[k] = sideRead (a, false, a.at + mid + k * step); ex += x[k] * x[k]; }
            const double most = isShort (bedInfo (s.tile), sr) ? 1.0e18 : bedInfo (s.tile).len - s.len - 1.0;
            for (int g = -lag; g <= lag; g += step)
            {
                if (std::min (s.fromL, s.fromR) + g < 0.0 || std::max (s.fromL, s.fromR) + g > most) continue;
                double c = 0.0, ey = 1.0e-12; for (int k = 0; k < n; ++k) { const double y = sideRead (s, false, mid + g + k * step); c += x[k] * y; ey += y * y; }
                c /= std::sqrt (ex * ey + 1.0e-20); if (c > best) { best = c; at = g; }
            }
            if (best < 0.5) return 0.0;                              // noise: nothing to line up
            s.fromL += at; s.fromR += at; return std::min (1.0, best);
        }

        void derive()
        {
            const double night = nightAir (prm[pHour]);   // dusk and night: the place rings a little more, and sounds carry farther
            activity = prm[(size_t) pActivity] * 0.01; variation = prm[(size_t) pVariation] * 0.01; air = prm[(size_t) pAir] * 0.01 * 2.0 * (1.0 - 0.35 * night);
            height = prm[(size_t) pHeight] * 0.01 * 0.6; roomG = prm[(size_t) pRoom] * 0.01 * 0.9 * (1.0 + 0.35 * night);
            echoG = std::min (1.5, roomG * 2.0);
            outG = sk::dbToLin (prm[(size_t) pLevel]);
            limiter.setCeiling (sk::dbToLin (prm[(size_t) pCeiling]));
            const int e = std::clamp ((int) std::lround (prm[(size_t) pEnv]), 0, 6);
            if (e != envNow) { envNow = e; reverb.set (kEnvSize[e], kEnvDecay[e], kEnvDamp[e], 1.0); echoC = 1.0 - std::exp (-6.283185307179586 * std::min (room::kRoom[e].dampHz, 0.45 * sr) / sr); }
            for (int l = 0; l < kSounds; ++l)
            {
                const double up = awake (l), perMin = prm[(size_t) (pDen0 + l)] * activity * up, lvl = prm[(size_t) (pLvl0 + l)];
                const bool shots = prm[(size_t) (pLoop0 + l)] < 0.5f && up > 0.0 && lvl > -47.9;
                rate[(size_t) l] = shots && perMin > 0.001 ? perMin / (60.0 * sr) : 0.0;
                lvlTgt[(size_t) l] = lvl <= -47.9 || prm[(size_t) (pOn0 + l)] < 0.5f ? 0.0 : sk::dbToLin (lvl);
            }
            moved = true;
        }

        // by category: whether it stays on the ground
        static constexpr bool kGrounded[kCategories] = {      false, false, true, true,   false, false, false, false, true, false, false, true, true, true, false, false };
        static constexpr int kBedSecs = 50, kPool = 512;

        double sr = 48000.0;
        int cap = 0, hop = 1, memVersion = 0, fired = 0, envNow = -1;
        unsigned int seed = 1u, plays = 0;
        long long clock = 0;
        bool newRoll = true, snap = true, ducking = false;
        double kGlide = 0.001, kFlash = 0.9999, kDuck = 0.001, duck = 1.0;
        std::array<float, kNumParams> prm {};
        bool hostClock = false, hostPlaying = false;
        std::vector<float> mAudio, mMeta;
        Prep mPrep;
        SpotInfo noSpot; BedInfo noBed;
        std::array<Voice, kVoices> voices {};
        std::array<Bed, kBeds> beds {};
        std::array<double, kSpots> due {}, rate {}, lvlTgt {}, lvlNow {}, lastX {}, lastZ {};
        std::array<int, kSpots> lastTile {};
        std::array<double, kPieces> lastPitch {};
        std::array<std::array<unsigned int, kMaxEv>, kPieces> heard {};       // the play that last used each cut (0 = never)
        std::array<std::array<double, kBedSecs>, kBedTiles> bedHeard {};          // when each second of a bed's sound was last heard (s)
        std::array<unsigned int, kPieces> keyWas {};
        std::array<unsigned int, kBedTiles> bedKeyWas {};
        std::array<double, kBeds> bedG {}, bedWide {}, bedNow {}, wideNow {}, bedLvlNow {};
        std::array<double, kBeds> bedAir {}, bedAirNow {}, bedLpL {}, bedLpR {};   // a loop's air: the low-pass coefficient (1 = open) and its state
        std::array<float, kSpots> flash {};
        double activity = 1.0, variation = 0.6, air = 1.0, height = 0.2, roomG = 0.3, outG = 1.0, roomNow = 0.3, outNow = 1.0, level = 0.0;
        sk::Rng rng, bedRng;
        sk::Spatial spatial;
        std::array<sk::Pan, kBeds> bedPanL {}, bedPanR {}, bedTgtL {}, bedTgtR {};
        std::array<Play, kLog> playLog {};
        bool moved = true;
        sk::Fdn8 reverb;
        room::Lines echoes;
        std::array<room::Path, kBeds> bedEcho {};
        double echoG = 0.6, echoNow = 0.6, echoC = 1.0;
        sk::Limiter limiter;
    };
}
