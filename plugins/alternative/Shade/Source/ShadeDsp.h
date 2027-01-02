#pragma once

// Shade's engine (plain C++, no JUCE): it always records what comes in, cuts out the last few seconds when asked (GRAB),
// and plays that grab back from MIDI keys: sliced, repitched, or as its own replay (the ghost) of what the window heard in it.
//
// The grab lives in the kit's sound memory (slot 0 left, slot 1 right, slot 2 a sound of your own for the movement), so the
// session keeps it. What was heard in it is the Score (ShadeScore.h), saved as the engine's extra state. Nothing in
// process() allocates.

#include "ShadeParams.h"
#include "ShadeRead.h"
#include "SkSpatial.h"
#include <memory>

namespace shd
{
    class Dsp
    {
    public:
        static constexpr bool kRestartsInPlace = true;   // a Lock Randomness restart keeps what was recorded
        static constexpr double kMaxTake = 30.0, kRing = 34.0;
        static constexpr int kSlots = 3, kBodySlot = 2, kHist = 300, kMaxKeys = 512, kVoices = 10, kGhosts = 4;
        enum Event { evGrab = 1, evHear, evGhost, evSlice, evStop };

        struct View
        {
            unsigned take = 0, keysTake = 0;   // counted up by every grab
            unsigned beat = 0;                 // moves while the host runs the engine
            bool copying = false, hearing = false, ghosting = false;
            double sr = 48000.0;
            int takeLen = 0, bodyLen = 0;
            float recorded = 0.0f;             // seconds that a grab could reach
            float hist[kHist] = {};            // input peaks, 100 ms each, newest last
            uint32_t lit = 0;                  // slices sounding
            float playAt = -1.0f, ghostAt = -1.0f;
            float bpm = 120.0f;
            unsigned scoreTake = 0; int scoreRead = -1, scoreSense = -1;
            int nKeys = 0; float keysLength = 0.0f;
            Played keys[kMaxKeys] = {};
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate > 1000.0 ? sampleRate : 48000.0;
            ringN = (int) (kRing * sr);
            cap = (int) (kMaxTake * sr);
            ringL.assign ((size_t) ringN, 0.0f);
            ringR.assign ((size_t) ringN, 0.0f);
            block = std::max (1, (int) (sr / 100.0));
            peaksRing.assign ((size_t) (ringN / block + 2), 0.0f);
            mem.assign ((size_t) kSlots * (size_t) cap, 0.0f);
            meta.assign ((size_t) kSlots * 3, 0.0f);
            midiRing.assign (4096, MidiIn {});
            for (auto& g : ghosts) g.ghost.prepare (sr);
            total = 0; midiHead = 0; blockFill = 0; blockPeak = 0.0f; blocks = 0;
            copying = grabAsked = false; nKeys = 0;
            restart();
        }
        void reset() { restart(); }
        void restart()   // voices and outputs; the recording and the grab stay
        {
            for (auto& v : voices) v = {};
            for (auto& g : ghosts) { g.ghost.on = false; g.held = false; g.env = 0.0f; g.key = -2; }
            midiGhost = -1; nOut = 0; blockPos = 0; sentCount = 0; ctl = 0;
        }
        void regenerate (unsigned seed) { for (int i = 0; i < kGhosts; ++i) ghosts[(size_t) i].ghost.seed = (seed + (unsigned) i * 7919u) | 1u; }
        void setOutput (sk::OutMode, double) {}
        int getLatencySamples() const { return 0; }
        void command (int) {}
        void setTransport (double tempo, double, bool) { if (tempo > 20.0 && tempo < 400.0) bpm = tempo; }

        void setParams (const float* v)
        {
            std::copy (v, v + kNumParams, p.begin());
            if (stagedFlag.load (std::memory_order_acquire))
            {
                std::swap (score, staged);
                stagedFlag.store (false, std::memory_order_release);
                stopGhosts();
                score.quant = -1;
            }
            const int q = (int) std::lround (p[pQuant]);
            if (q != score.quant) { stopGhosts(); score.quantize (q); }
            gain = std::pow (10.0f, p[pLevel] / 20.0f);
            att = (float) (1.0 / std::max (1.0, p[pAttack] * 0.001 * sr));
            rel = (float) (1.0 / std::max (1.0, p[pRelease] * 0.001 * sr));
        }

        //======================================================================
        // which of the kit's channel slots the track has (L R C LFE Ls Rs Lsr Rsr)
        void setLayoutMask (int mask) { slotMask = mask; }

        // every channel of the track: what is recorded is a stereo fold of it, and the input passes through channel for channel
        void processMulti (const double* in, int numIn, double* out)
        {
            double l = 0.0, r = 0.0;
            if (numIn <= 1) { for (int k = 0; k < 8; ++k) l += in[k]; r = l; }
            else { l = in[0] + 0.707 * (in[2] + in[4] + in[6]); r = in[1] + 0.707 * (in[2] + in[5] + in[7]); }
            double own[2];
            step (l, r, own);
            if ((slotMask & 3) != 0) { out[0] = own[0]; out[1] = own[1]; }
            else out[(slotMask & 8) != 0 ? 3 : 2] = 0.5 * (own[0] + own[1]);
            if (p[pThru] > 0.5f) for (int k = 0; k < 8; ++k) out[k] += in[k];
        }

        void process (double inL, double inR, double* out)
        {
            step (inL, inR, out);
            if (p[pThru] > 0.5f) { out[0] += inL; out[1] += inR; }
        }

    private:
        // one sample: record it, and write Shade's own sound to out[0], out[1]
        void step (double inL, double inR, double* out)
        {
            // record
            const size_t w = (size_t) (total % (uint64_t) ringN);
            ringL[w] = (float) inL; ringR[w] = (float) inR;
            blockPeak = std::max (blockPeak, (float) std::max (std::abs (inL), std::abs (inR)));
            if (++blockFill >= block) { peaksRing[(size_t) (blocks % peaksRing.size())] = blockPeak; ++blocks; blockFill = 0; blockPeak = 0.0f; }
            ++total;
            if (grabAsked && allowed) { grabAsked = false; beginGrab(); }
            if (copying && allowed) copySome();

            // play
            float l = 0.0f, r = 0.0f;
            const int len = takeLen();
            for (auto& v : voices)
            {
                if (! v.on) continue;
                if (v.held) v.env = std::min (1.0f, v.env + att);
                else { v.env -= rel; if (v.env <= 0.0f) { v.on = false; continue; } }
                if (v.pos >= v.end || v.pos >= len) { v.on = false; continue; }
                const float fade = (float) std::min (1.0, (v.end - v.pos) / (0.003 * sr * v.rate));
                const float a = v.env * v.vel * fade;
                l += read (0, v.pos, len) * a;
                r += read (1, v.pos, len) * a;
                v.pos += v.rate;
            }
            bool anyGhost = false;
            for (int i = 0; i < kGhosts; ++i)
            {
                auto& g = ghosts[(size_t) i];
                if (! g.ghost.on) continue;
                if (g.held) g.env = std::min (1.0f, g.env + att);
                else { g.env -= rel; if (g.env <= 0.0f) { g.ghost.on = false; continue; } }
                float gl, gr;
                const int body = bodyLen();
                if (! g.ghost.next (score, settings (g.key), body > 16 ? &mem[(size_t) kBodySlot * (size_t) cap] : nullptr, body, gl, gr)) continue;
                anyGhost = true;
                l += gl * g.env * g.vel;
                r += gr * g.env * g.vel;
            }
            if (midiGhost >= 0 && (++ctl >= (int) (sr / 200.0) || ! anyGhost || ! ghosts[(size_t) midiGhost].ghost.on)) { ctl = 0; sendGhostMidi(); }

            out[0] = soft (l * gain);
            out[1] = soft (r * gain);
            ++blockPos;
        }

    public:

        //======================================================================
        void midiEvent (int type, int, int d1, int d2)
        {
            if (type == 1 || type == 2)
            {
                midiRing[(size_t) (midiHead % midiRing.size())] = { total, (uint8_t) d1, (uint8_t) (type == 1 ? std::max (1, d2) : 0) };
                ++midiHead;
            }
            if ((int) std::lround (p[pRead]) == rMidiIn) return;   // keys are what is being recorded
            if (type == 1) noteOn (d1, std::max (1, d2));
            else if (type == 2) noteOff (d1);
            else if (type == 3) { for (auto& v : voices) v.held = false; for (auto& g : ghosts) g.held = false; }
        }

        void event (int type, float a, float b, float)
        {
            if (type == evGrab) grabAsked = true;
            else if (type == evHear)
            {
                for (auto& v : voices) if (v.key == kHearKey) v.held = false;
                if (a > 0.5f && takeLen() > 0) start (kHearKey, 0.0, takeLen(), 1.0, 1.0f);
            }
            else if (type == evGhost)
            {
                for (auto& g : ghosts) if (g.key == kHearKey) g.held = false;
                if (a > 0.5f) startGhost (kHearKey, 1.0f);
            }
            else if (type == evSlice)
            {
                const int i = (int) a;
                if (b > 0.5f) startSlice (kSliceKey + i, i, 1.0f);
                else for (auto& v : voices) if (v.key == kSliceKey + i) v.held = false;
            }
            else if (type == evStop)
            {
                for (auto& v : voices) v.held = false;
                for (auto& g : ghosts) g.held = false;
            }
        }

        template <class Fn>
        void takeMidi (Fn&& fn)
        {
            for (int i = 0; i < nOut; ++i) fn (outEv[(size_t) i].at, outEv[(size_t) i].status, outEv[(size_t) i].d1, outEv[(size_t) i].d2);
            nOut = 0;
            blockPos = 0;
        }

        //======================================================================
        // the kit's sound memory
        int memSlots() const { return kSlots; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mem; }
        std::vector<float>& memMeta() { return meta; }
        const std::vector<float>& memMeta() const { return meta; }
        void memorySwapped()
        {
            copying = false;
            for (auto& v : voices) v.on = false;
            if (meta.size() >= 3) takeNo = std::max (takeNo, (unsigned) std::max (0.0f, meta[2]));
        }
        void setCaptureAllowed (bool yes) { allowed = yes; }

        // what was heard in the grab
        std::string saveExtra() const { return score.take == 0 ? std::string() : save (score); }
        bool loadExtra (const std::string& text)
        {
            if (stagedFlag.load (std::memory_order_acquire)) return false;
            load (text, staged);   // (anything unreadable leaves an empty score)
            if (staged.take != 0) takeNo = std::max (takeNo, staged.take);
            stagedFlag.store (true, std::memory_order_release);
            return true;
        }

        void fillView (View& v) const
        {
            v.beat = (unsigned) blocks; v.take = takeNo; v.keysTake = keysTake; v.copying = copying || grabAsked;
            v.sr = sr; v.takeLen = takeLen(); v.bodyLen = bodyLen();
            v.recorded = (float) (std::min<uint64_t> (total, (uint64_t) cap) / sr);
            const int per = 10;
            const uint64_t end = blocks / per * per;
            for (int i = 0; i < kHist; ++i)
            {
                float m = 0.0f;
                const uint64_t back = (uint64_t) (kHist - i) * per;
                if (back <= end) for (uint64_t k = end - back; k < end - back + per; ++k) if (blocks - k < peaksRing.size()) m = std::max (m, peaksRing[(size_t) (k % peaksRing.size())]);
                v.hist[i] = m;
            }
            v.lit = 0; v.playAt = -1.0f; v.ghostAt = -1.0f; v.hearing = false; v.ghosting = false;
            for (const auto& x : voices)
            {
                if (! x.on) continue;
                if (x.slice >= 0 && x.slice < 32) v.lit |= 1u << x.slice;
                v.playAt = (float) (x.pos / sr);
                if (x.key == kHearKey && x.held) v.hearing = true;
            }
            for (const auto& g : ghosts)
            {
                if (! g.ghost.on) continue;
                v.ghostAt = (float) g.ghost.t;
                if (g.key == kHearKey && g.held) v.ghosting = true;
            }
            v.bpm = (float) bpm;
            v.scoreTake = score.take; v.scoreRead = score.take == 0 ? -1 : score.read; v.scoreSense = score.sense;
            v.nKeys = nKeys; v.keysLength = keysLength;
            std::copy (keys.begin(), keys.begin() + nKeys, v.keys);
        }

        const Score& heard() const { return score; }

    private:
        static constexpr int kHearKey = -1, kSliceKey = 200;
        struct Voice { bool on = false, held = false; int key = -2, slice = -1; double pos = 0, end = 0, rate = 1; float env = 0, vel = 0; uint64_t age = 0; };
        struct GhostVoice { Ghost ghost; bool held = false; int key = -2; float env = 0, vel = 0; uint64_t age = 0; };
        struct MidiIn { uint64_t at = 0; uint8_t note = 0, vel = 0; };
        struct Out { int at, status, d1, d2; };

        int takeLen() const { return meta.size() >= 3 ? std::max (0, std::min (cap, (int) meta[0])) : 0; }
        int bodyLen() const { return meta.size() >= (size_t) (kBodySlot * 3 + 1) ? std::max (0, std::min (cap, (int) meta[(size_t) kBodySlot * 3])) : 0; }
        static double soft (float x)
        {
            const double a = std::abs ((double) x);
            return a <= 0.9 ? (double) x : std::copysign (0.9 + 0.1 * std::tanh ((a - 0.9) / 0.1), (double) x);
        }
        float read (int ch, double at, int len) const
        {
            const float* x = &mem[(size_t) ch * (size_t) cap];
            const int i = (int) at;
            const float f = (float) (at - i);
            auto s = [x, len] (int k) { return x[k < 0 ? 0 : k >= len ? len - 1 : k]; };
            const float y0 = s (i - 1), y1 = s (i), y2 = s (i + 1), y3 = s (i + 2);
            const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
            return ((c3 * f + c2) * f + c1) * f + y1;
        }
        GhostSettings settings (int key) const
        {
            GhostSettings g;
            g.transpose = p[pTune] + (key >= 0 && key < 128 ? (float) (key - 60) : 0.0f);
            g.tone = p[pTone] / 100.0f;
            g.bendLane = p[pBend] > 0.5f;
            g.volLane = p[pVol] > 0.5f;
            return g;
        }

        void start (int key, double from, double to, double rate, float vel, int slice = -1)
        {
            int free = 0;
            for (int i = 0; i < kVoices; ++i)
            {
                if (! voices[(size_t) i].on) { free = i; break; }
                if (voices[(size_t) i].age < voices[(size_t) free].age) free = i;
            }
            voices[(size_t) free] = { true, true, key, slice, from, to, std::max (0.01, rate), 0.0f, vel, ++ages };
        }
        void startSlice (int key, int i, float vel)
        {
            if (takeLen() <= 0 || score.take != takeNo || i < 0 || i >= (int) score.slices.size()) return;
            const auto& s = score.slices[(size_t) i];
            start (key, s.start * sr, std::min<double> (takeLen(), s.end * sr), std::pow (2.0, p[pTune] / 12.0), vel, i);
        }
        void startGhost (int key, float vel)
        {
            if (score.empty()) return;
            int free = 0;
            for (int i = 0; i < kGhosts; ++i)
            {
                if (! ghosts[(size_t) i].ghost.on) { free = i; break; }
                if (ghosts[(size_t) i].age < ghosts[(size_t) free].age) free = i;
            }
            auto& g = ghosts[(size_t) free];
            if (midiGhost >= 0) releaseMidi();
            g.ghost.start();
            g.key = key; g.held = true; g.env = 0.0f; g.vel = vel; g.age = ++ages;
            if (p[pMidiOut] > 0.5f)
            {
                midiGhost = free; ctl = 0;
                if (score.read != rDrums && score.read != rChords)
                {
                    const int range = score.read == rEffect ? 24 : 12;
                    send (0xB0, 101, 0); send (0xB0, 100, 0); send (0xB0, 6, range); send (0xB0, 38, 0);
                }
                lastBend = 100000; lastVol = lastBright = -1;
            }
        }
        void stopGhosts()
        {
            releaseMidi();
            for (auto& g : ghosts) { g.ghost.on = false; g.held = false; }
        }

        void noteOn (int key, int vel)
        {
            const float v = 0.25f + 0.75f * (float) vel / 127.0f;
            int mode = (int) std::lround (p[pKeys]);
            if (mode == kGhost && score.empty()) mode = kPitched;
            if (takeLen() <= 0 && ! score.empty() && score.take == takeNo) mode = kGhost;   // a MIDI file: there is no sound to cut or repitch
            if (mode == kSlices)
            {
                if (key >= 36) startSlice (key, key - 36, v);
            }
            else if (mode == kPitched)
            {
                if (takeLen() > 0) start (key, 0.0, takeLen(), std::pow (2.0, (key - 60 + p[pTune]) / 12.0), v);
            }
            else startGhost (key, v);
        }
        void noteOff (int key)
        {
            for (auto& x : voices) if (x.key == key) x.held = false;
            for (auto& g : ghosts) if (g.key == key) g.held = false;
        }

        //======================================================================
        void beginGrab()
        {
            const int last = std::max (0, std::min (4, (int) std::lround (p[pLast])));
            const uint64_t want = (uint64_t) (kLastSeconds[last] * sr);
            const uint64_t n = std::min (std::min (want, total), (uint64_t) cap);
            const uint64_t from = total - n;
            ++takeNo;

            // the keys that came in during it
            nKeys = 0; keysTake = takeNo; keysLength = (float) (n / sr);
            const uint64_t held = std::min<uint64_t> (midiHead, midiRing.size());
            for (uint64_t k = midiHead - held; k < midiHead && nKeys < kMaxKeys; ++k)
            {
                const auto& e = midiRing[(size_t) (k % midiRing.size())];
                if (e.at >= from) keys[(size_t) nKeys++] = { (float) ((e.at - from) / sr), e.note, e.vel };
            }

            // silence at both ends goes (to the nearest 10 ms)
            const uint64_t b0 = from / (uint64_t) block, b1 = total / (uint64_t) block;
            auto peakOf = [this] (uint64_t b) { return b < blocks && blocks - b < peaksRing.size() ? peaksRing[(size_t) (b % peaksRing.size())] : b == blocks ? blockPeak : 0.0f; };
            float top = 0.0f;
            for (uint64_t b = b0; b <= b1; ++b) top = std::max (top, peakOf (b));
            const float floor = std::max (top * 0.005f, 3.0e-4f);
            uint64_t first = b1 + 1, lastB = 0;
            for (uint64_t b = b0; b <= b1; ++b) if (peakOf (b) > floor) { first = std::min (first, b); lastB = b; }

            for (auto& v : voices) v.on = false;
            stopGhosts();
            for (int s = 0; s < 2; ++s) { meta[(size_t) s * 3] = 0.0f; meta[(size_t) s * 3 + 1] = 0.0f; meta[(size_t) s * 3 + 2] = (float) takeNo; }
            copying = false;
            if (first > b1) return;   // nothing but silence
            const uint64_t a = std::max (from, first > 0 ? (first - 1) * (uint64_t) block : 0);
            const uint64_t z = std::min (total, (lastB + 6) * (uint64_t) block);
            if (z <= a) return;
            copyFrom = a; copyLen = (int) std::min<uint64_t> (z - a, (uint64_t) cap); copied = 0; copyPeak = top; copying = true;
        }
        void copySome()
        {
            if (total - copyFrom > (uint64_t) ringN) { copying = false; return; }   // (held up so long that the recording went over it)
            for (int k = 0; k < 16 && copied < copyLen; ++k, ++copied)
            {
                const size_t i = (size_t) ((copyFrom + (uint64_t) copied) % (uint64_t) ringN);
                mem[(size_t) copied] = ringL[i];
                mem[(size_t) cap + (size_t) copied] = ringR[i];
            }
            if (copied >= copyLen)
            {
                for (int s = 0; s < 2; ++s) { meta[(size_t) s * 3] = (float) copyLen; meta[(size_t) s * 3 + 1] = copyPeak; }
                copying = false;
            }
        }

        //======================================================================
        void send (int status, int d1, int d2)
        {
            if (nOut < (int) outEv.size()) outEv[(size_t) nOut++] = { blockPos, status, std::max (0, std::min (127, d1)), std::max (0, std::min (127, d2)) };
        }
        void releaseMidi()
        {
            if (midiGhost < 0) return;
            for (int i = 0; i < sentCount; ++i) send (0x80, sent[(size_t) i], 0);
            sentCount = 0;
            send (0xE0, 0, 64);
            midiGhost = -1;
        }
        // what the ghost is playing now, as notes, bend and controllers
        void sendGhostMidi()
        {
            auto& g = ghosts[(size_t) midiGhost];
            if (! g.ghost.on || ! g.held || p[pMidiOut] < 0.5f) { releaseMidi(); return; }
            const float now = (float) g.ghost.t;
            const auto set = settings (g.key);
            const int up = (int) std::lround (set.transpose);
            std::array<int, 16> want {}; int nWant = 0;
            std::array<int, 16> vel {};
            float bend = 0.0f, vol = -1.0f;
            int range = 12;
            auto add = [&] (int note, int v) { if (nWant < (int) want.size()) { vel[(size_t) nWant] = v; want[(size_t) nWant++] = std::max (0, std::min (127, note)); } };
            if (score.read == rEffect)
            {
                range = 24;
                if (now < score.length) add (48 + up, 100);
                if (set.bendLane) bend = score.curveAt (Movement::bend, now);
                if (set.volLane) vol = std::max (0.0f, (score.curveAt (Movement::level, now) + 48.0f) / 48.0f);
                const int bright = (int) std::lround (127.0f * std::max (0.0f, std::log2 (std::max (30.0f, score.curveAt (Movement::bright, now)) / 30.0f) / std::log2 (400.0f)));
                if (bright != lastBright) { send (0xB0, 74, bright); lastBright = bright; }
            }
            else if (score.read == rDrums)
            {
                static const int key[3] = { 36, 38, 42 };
                for (const auto& d : score.drums) if (now >= d.start && now < d.start + 0.08f) add (key[std::max (0, std::min (2, d.midi))], d.vel);
            }
            else
            {
                for (const auto& n : score.played)
                    if (now >= n.start && now < n.end)
                    {
                        add (n.midi + up, n.vel);
                        if (score.read == rNotes)
                        {
                            const float heard = n.src + (now - n.start);
                            if (set.bendLane && ! score.bend.empty()) bend = score.laneAt (score.bend, heard);
                            if (set.volLane && ! score.vol.empty()) vol = score.laneAt (score.vol, heard);
                        }
                    }
            }
            // let go first, then press
            for (int i = 0; i < sentCount;)
            {
                if (std::find (want.begin(), want.begin() + nWant, sent[(size_t) i]) == want.begin() + nWant) { send (0x80, sent[(size_t) i], 0); sent[(size_t) i] = sent[(size_t) --sentCount]; }
                else ++i;
            }
            if (score.read != rDrums && score.read != rChords)
            {
                const int b = 8192 + (int) std::lround (std::max (-1.0f, std::min (1.0f, bend / (float) range)) * 8191.0f);
                if (b != lastBend) { send (0xE0, b & 127, b >> 7); lastBend = b; }
                const int c = vol < 0.0f ? 127 : (int) std::lround (127.0f * std::min (1.0f, vol));
                if (c != lastVol) { send (0xB0, 11, c); lastVol = c; }
            }
            for (int k = 0; k < nWant; ++k)
                if (std::find (sent.begin(), sent.begin() + sentCount, want[(size_t) k]) == sent.begin() + sentCount && sentCount < (int) sent.size())
                {
                    send (0x90, want[(size_t) k], std::max (1, vel[(size_t) k]));
                    sent[(size_t) sentCount++] = want[(size_t) k];
                }
        }

        static constexpr std::array<float, kNumParams> defaults()
        {
            std::array<float, kNumParams> d {};
            d[pLast] = 2; d[pSense] = 50; d[pBend] = 1; d[pVol] = 1; d[pTone] = 40; d[pAttack] = 2; d[pRelease] = 60; d[pThru] = 1; d[pMidiOut] = 1;
            return d;
        }

        double sr = 48000.0, bpm = 120.0;
        int slotMask = 3;
        std::array<float, kNumParams> p = defaults();
        float gain = 1.0f, att = 0.01f, rel = 0.001f;

        std::vector<float> ringL, ringR, peaksRing, mem, meta;
        int ringN = 0, cap = 0, block = 480, blockFill = 0;
        float blockPeak = 0.0f, copyPeak = 0.0f;
        uint64_t total = 0, blocks = 0, copyFrom = 0, ages = 0, midiHead = 0;
        int copyLen = 0, copied = 0;
        unsigned takeNo = 0, keysTake = 0;
        bool grabAsked = false, copying = false, allowed = true;

        std::vector<MidiIn> midiRing;
        std::array<Played, kMaxKeys> keys {};
        int nKeys = 0;
        float keysLength = 0.0f;

        Score score, staged;
        std::atomic<bool> stagedFlag { false };

        std::array<Voice, kVoices> voices {};
        std::array<GhostVoice, kGhosts> ghosts {};
        std::array<Out, 256> outEv {};
        std::array<int, 32> sent {};
        int nOut = 0, blockPos = 0, sentCount = 0, midiGhost = -1, lastBend = 0, lastVol = -1, lastBright = -1, ctl = 0;
    };
}
