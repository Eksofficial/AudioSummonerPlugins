#pragma once
// Cabal: the ten effects in three lanes (Main, Send A, Send B). Plain C++, no allocation or lock after prepare().
//
// Main runs through State::fxOrder on 2, 6 or 8 channels (L R C LFE Ls Rs Lsr Rsr). Send k leaves Main after fxSendAt[k] entries of fxOrder, as a stereo
// sum, runs through the effects whose lane it is, and comes back after fxReturnAt[k] entries: as it is in stereo, spread round the listener in surround.
// In a send an effect is fully wet; a send with nothing switched on returns nothing.
// Everything structural fades: an effect that is switched, soloed away, moved or changes a hard choice goes out over 15 ms and comes in over 15 ms, while
// the others play on. Order and lanes change at the moment when all that move are out: 30 ms in all.
// Off costs nothing. An effect that hears silence and gives silence sleeps (after 4 s, so that its display runs out first), and wakes on the first sample that is not.
#include "FxDrive.h"
#include "FxEq.h"
#include "FxDynamics.h"
#include "FxTime.h"
#include "FxSpace.h"

namespace cnc
{
    struct Effects
    {
        // ---- for the window: the curves, computed by the same code as the sound
        static float driveCurve (int type, float driveDb, float biasPct, bool match, float in) { return fx::driveCurve (type, driveDb, biasPct, match, in); }
        static float compOut (float inDb, float thr, float ratio, float knee, float makeup) { return inDb - fx::compReduction (inDb, thr, ratio, knee) + makeup; }
        static int eqSlope (float gain) { return fx::eqSlope (gain); }                        // dB an octave of a cut band
        static double delayMs (float beats, bool freeTime, double bpm) { return fx::delaySamples (beats, freeTime, bpm < 1 ? 120 : bpm, 48000) / 48.0; }
        static float reverbDecay (float hz, float decay, float low, float high, float size) { return room::decayAt (hz, decay, low, high, size); }
        // the EQ's curve in dB; band -1 = all bands; chan 0 = everything a left or right sound passes when middle and sides are one, 1 = middle, 2 = sides
        static void eqResponse (const State& s, const float* host, int band, int chan, double sr, const float* hz, float* db, int n)
        {
            std::fill (db, db + n, 0.0f); const float scale = host[fxP (xEq, 24)] * 0.01f;
            for (int b = 0; b < 8; ++b)
            {
                if (band >= 0 && b != band) continue;
                const int type = (int) (s.get (sEqType + b) + 0.5f), ch = (int) (s.get (sEqType + 8 + b) + 0.5f); if (band < 0 && ch != 0 && ch != std::max (1, chan)) continue;
                const float g = host[eqBand (b, 1)]; const auto e = fx::eqDesign (type, host[eqBand (b, 0)], std::clamp (g * scale, -36.0f, 36.0f), host[eqBand (b, 2)], fx::eqSlope (g), sr);
                for (int i = 0; i < n; ++i) db[i] += (float) fx::eqDb (e, hz[i], sr);
            }
        }

        // ---- the engine
        void seed (std::uint32_t s) { seedV = s; }                                             // takes effect at the next reset() (or prepare); no allocation
        void prepare (double sampleRate)
        {
            sr = sampleRate > 1000 ? sampleRate : 48000; mod[xDrive] = &drive; mod[xChorus] = &chorus; mod[xTransient] = &trans; mod[xEq] = &eq; mod[xComp] = &comp; mod[xTape] = &tape; mod[xDelay] = &delay; mod[xGrain] = &grain; mod[xAfter] = &after; mod[xReverb] = &reverb;
            for (auto* m : mod) m->prepare (sr, seedV); k10 = 1.0f - (float) std::exp (-kBlock / (0.010 * sr)); step = (float) (1.0 / (0.015 * sr)); kFall = std::pow (10.0f, (float) (-20.0 * kBlock / sr / 20.0));
            static const int dl[2][4] = { { 233, 281, 337, 389 }, { 253, 299, 317, 421 } }; for (int k = 0; k < 2; ++k) for (int i = 0; i < 4; ++i) bed[k][i].b.assign ((size_t) (dl[k][i] * sr / 48000) + 1, 0.0f);
            reset();
        }
        void reset()
        {
            for (int f = 0; f < kFx; ++f) { slot[f] = Slot(); if (mod[f]) { mod[f]->reseed (seedV); mod[f]->reset(); } order[f] = (std::uint8_t) f; lane[f] = 0; }
            for (int k = 0; k < 2; ++k) { send[k] = Send(); for (auto& a : bed[k]) { std::fill (a.b.begin(), a.b.end(), 0.0f); a.p = 0; } }
            pos = 0; first = true; chans = 0; lastPpq = -1.0e9; moving = false;
        }
        void note (int n, bool down) { if (n >= 0 && n < 128) { keys[(size_t) n] = down; if (down) hit[(size_t) n] = true; } }    // every note on and off, for Tape stop's key
        void allNotesOff() { keys = {}; }

        // what the layers' own sends add to the two send buses, for the next process(): [send][left, right]
        const float* extra[2][2] = {};
        void process (float* const ch[8], int numCh, const float* const keyL[8], const float* const keyR[8], const State& st, const float* host, double bpm, double ppq, int n)
        {
            const int nc = numCh >= 8 ? 8 : numCh >= 6 ? 6 : 2; if (nc != chans) { const bool was = chans != 0; chans = nc; if (was) for (int f = 0; f < kFx; ++f) { mod[f]->reset(); slot[f].asleep = true; slot[f].wake = true; } }
            if (! std::isfinite (ppq)) ppq = 0; if (! (bpm >= 20 && bpm <= 999)) bpm = std::isfinite (bpm) ? std::clamp (bpm, 20.0, 999.0) : 120; moving = ppq != lastPpq; lastPpq = ppq;
            fx::Ctx c; c.sr = sr; c.bpm = bpm; c.moving = moving; c.host = host; c.st = &st; c.keyL = keyL; c.keyR = keyR; c.key = keyL != nullptr; c.k10 = k10;
            for (int done = 0; done < n;)
            {
                const int m = std::min (n - done, kBlock - pos); c.off = done; c.at = pos; c.ppq = ppq + done * bpm / 60.0 / sr;
                if (pos == 0) tick (c);
                float* x[8]; for (int k = 0; k < nc; ++k) x[k] = ch[k] + done;
                stretch (c, x, nc, m); pos = (pos + m) & (kBlock - 1); done += m;
            }
        }

        void fillView (View& v) const { for (int f = 0; f < kFx; ++f) { v.fxLevel[(size_t) f] = std::min (1.0f, slot[f].level); if (slot[f].live) mod[f]->view (v.fxA[(size_t) f].data(), v.fxB[(size_t) f].data(), v.fxPos[(size_t) f]); else { v.fxA[(size_t) f].fill (0); v.fxB[(size_t) f].fill (0); v.fxPos[(size_t) f] = 0; } } }
        bool running (int f) const { return slot[f].live && ! slot[f].asleep; }                // for tests and the load display

    private:
        struct Slot { bool live = false, asleep = true, wake = true, want = false, setup = false; float g = 0, dir = 0, inG = 1, thru = 1, thruTo = 1, level = 0, pkIn = 0, pkOut = 0; int sig = -1, quiet = 0; fx::Glide dry, wet; bool split = false; float low = 20, high = 20000; };
        struct Send { float g = 0, dir = 0; int at = 10, back = 10; bool any = false, fed = false; int ring = 0; fx::Glide in, ret; };
        struct Bed { std::vector<float> b; int p = 0; float run (float x) { const float z = b[(size_t) p], v = fx::tiny (x - 0.55f * z); b[(size_t) p] = v; if (++p >= (int) b.size()) p = 0; return z + 0.55f * v; } };

        void tick (fx::Ctx& c)
        {
            const State& s = *c.st; const int tk = c.opt (xTape, 2, 32); c.tapeKey = tk > 0 && (keys[(size_t) (23 + tk)] || hit[(size_t) (23 + tk)]); std::array<bool, kFx> on {}, moved {}; std::uint8_t wOrder[kFx], wLane[kFx]; bool seen[kFx] = {}; int cnt = 0;
            for (auto o : s.fxOrder) if (o < kFx && ! seen[o]) { seen[o] = true; wOrder[cnt++] = o; } for (int f = 0; f < kFx; ++f) if (! seen[f]) wOrder[cnt++] = (std::uint8_t) f;
            for (int f = 0; f < kFx; ++f) { on[(size_t) f] = c.raw (fxOn (f)) > 0.5f && ! s.fxBypass && (s.fxSolo < 0 || s.fxSolo >= kFx || s.fxSolo == f); wLane[f] = (std::uint8_t) std::clamp ((int) (c.raw (fxS (f, vLane)) + 0.5f), 0, 2); }
            int wAt[2], wBack[2]; for (int k = 0; k < 2; ++k) { wAt[k] = std::min<int> (s.fxSendAt[(size_t) k], kFx); wBack[k] = std::max<int> (wAt[k], std::min<int> (s.fxReturnAt[(size_t) k], kFx)); }

            // what has to go silent before the new order can stand: effects out of the longest run that keeps its order, and those that change lane
            bool sendMoves[2] = {};
            auto before = [&] (const std::uint8_t* ord, const std::uint8_t* ln, int upTo) { int m = 0; for (int i = 0; i < upTo; ++i) if (ln[ord[i]] == 0 && slot[ord[i]].live) m |= 1 << ord[i]; return m; };
            bool same = true; for (int i = 0; i < kFx; ++i) same = same && order[i] == wOrder[i] && lane[i] == wLane[i]; for (int k = 0; k < 2; ++k) same = same && send[k].at == wAt[k] && send[k].back == wBack[k];
            if (! same)
            {
                int newPos[kFx]; for (int i = 0; i < kFx; ++i) newPos[wOrder[i]] = i;
                for (int l = 0; l < 3; ++l)
                {
                    int list[kFx], len[kFx], prev[kFx], m = 0, best = -1; for (int i = 0; i < kFx; ++i) { const int f = order[i]; if (slot[f].live && lane[f] == l && wLane[f] == l) list[m++] = f; }
                    for (int i = 0; i < m; ++i) { len[i] = 1; prev[i] = -1; for (int j = 0; j < i; ++j) if (newPos[list[j]] < newPos[list[i]] && len[j] + 1 > len[i]) { len[i] = len[j] + 1; prev[i] = j; } if (best < 0 || len[i] > len[best]) best = i; }
                    for (int i = 0; i < m; ++i) moved[(size_t) list[i]] = true; for (int i = best; i >= 0; i = prev[i]) moved[(size_t) list[i]] = false;
                }
                for (int f = 0; f < kFx; ++f) if (slot[f].live && lane[f] != wLane[f]) moved[(size_t) f] = true;
                for (int k = 0; k < 2; ++k) sendMoves[k] = before (order, lane, send[k].at) != before (wOrder, wLane, wAt[k]) || before (order, lane, send[k].back) != before (wOrder, wLane, wBack[k]);
                bool ready = true; if (! first) { for (int f = 0; f < kFx; ++f) ready = ready && (! moved[(size_t) f] || slot[f].g <= 0); for (int k = 0; k < 2; ++k) ready = ready && (! sendMoves[k] || send[k].g <= 0); }
                if (ready)
                {
                    std::uint8_t was[kFx]; std::copy (lane, lane + kFx, was);
                    for (int f = 0; f < kFx; ++f) { if (lane[f] != wLane[f] && chans > 2) { mod[f]->reset(); slot[f].asleep = slot[f].wake = true; slot[f].inG = 0; } order[f] = wOrder[f]; lane[f] = wLane[f]; }
                    for (int k = 0; k < 2; ++k) { send[k].at = wAt[k]; send[k].back = wBack[k]; sendMoves[k] = false; } moved = {};
                    // an effect that enters a lane lets the sound past only where another one is already playing
                    for (int f = 0; f < kFx; ++f) if (was[f] != lane[f]) { bool other = false; for (int j = 0; j < kFx; ++j) other = other || (j != f && lane[j] == lane[f] && was[j] == lane[f] && slot[j].live && slot[j].g > 0); slot[f].thru = lane[f] == 0 || other ? 1.0f : 0.0f; }
                }
            }

            int busy[3] = {}; for (int f = 0; f < kFx; ++f) if (on[(size_t) f] || slot[f].g > 0) ++busy[lane[f]];
            int sigs[kFx], staying[3] = {}; bool stays[kFx]; for (int f = 0; f < kFx; ++f) { sigs[f] = on[(size_t) f] || slot[f].live ? mod[f]->hard (c) * 4 + splitSig (c, f) : 0; stays[f] = on[(size_t) f] && ! moved[(size_t) f] && (! slot[f].live || sigs[f] == slot[f].sig); if (stays[f]) ++staying[lane[f]]; }
            for (int f = 0; f < kFx; ++f)
            {
                Slot& q = slot[f]; fx::Module& m = *mod[f]; c.send = lane[f] != 0; const int sig = sigs[f];
                if (on[(size_t) f] && ! q.live) { m.reset(); m.apply (c); q = Slot(); takeSplit (q, f, c); q.live = true; q.sig = sig; q.thru = c.send ? 0.0f : 1.0f; if (c.send) for (int j = 0; j < kFx; ++j) if (j != f && lane[j] == lane[f] && slot[j].live && slot[j].g > 0) q.thru = 1; if (! first) q.inG = 0; }
                if (! q.live) { q.level = 0; continue; }
                const bool swap = sig != q.sig; if (swap && q.g <= 0) { m.apply (c); takeSplit (q, f, c); q.sig = sig; q.asleep = q.wake = true; q.inG = 0; }
                if (q.split && splitSig (c, f) == (q.sig & 3)) { q.low += (c.raw (fxS (f, vLow)) - q.low) * k10; q.high += (c.raw (fxS (f, vHigh)) - q.high) * k10; split[f].set (sr, q.low, q.high); split[f].flush(); }
                q.want = on[(size_t) f] && ! moved[(size_t) f] && sig == q.sig;
                if (! on[(size_t) f] && q.g <= 0) { q.live = false; q.level = 0; continue; }
                if (first && q.want) q.g = 1;
                q.dir = q.want ? step : -step;
                // what passes beside a faded effect: all of it in Main; in a send only if another effect there still makes it wet
                q.thruTo = ! c.send || staying[lane[f]] - (stays[f] ? 1 : 0) > 0 ? 1.0f : 0.0f;
                if (q.pkIn > 1.0e-6f || q.pkOut > 1.0e-5f) q.quiet = 0; else q.quiet = std::min (q.quiet + kBlock, 1 << 29);
                q.level = std::max (q.level * kFall, q.pkOut); q.pkIn = q.pkOut = 0;
                if (! q.asleep && q.quiet > std::max (m.hold(), (int) (4.1 * sr))) { q.asleep = true; q.level = 0; }
                if (! q.asleep) { m.tick (c, q.wake); q.wake = false; }
                if (! q.asleep) aimMix (q, m, f, c, false); else q.setup = false;
            }
            hit = {}; const float kk = k10;
            for (int k = 0; k < 2; ++k) { Send& d = send[k]; d.fed = busy[k + 1] > 0; d.ring = busy[k + 1] > 0 ? (int) (0.1 * sr) : std::max (0, d.ring - kBlock); d.any = d.ring > 0; d.in.aim (fx::dbToGainOff (c.raw (pSendA + k * 2)), kk, first || ! d.any); d.ret.aim (fx::dbToGainOff (c.raw (pReturnA + k * 2)), kk, first || ! d.any); d.dir = sendMoves[k] ? -step : step; if (first) d.g = 1; }
            out.aim (s.fxBypass ? 1.0f : fx::dbToGain (c.raw (pFxOut)), kk, first); mix.aim (s.fxBypass ? 0.0f : c.raw (pFxMix) * 0.01f, kk, first); first = false;
        }
        void aimMix (Slot& q, fx::Module& m, int f, const fx::Ctx& c, bool snap)
        {
            float d = 0, w = 1; if (! c.send && ! m.ownMix()) { const float x = c.p (f, kFxDials[f] - 1) * 0.01f; if (m.adds()) { d = std::min (1.0f, 2.0f * (1.0f - x)); w = std::min (1.0f, 2.0f * x); } else { d = 1.0f - x; w = x; } }
            q.dry.aim (d, k10, snap || ! q.setup); q.wet.aim (w, k10, snap || ! q.setup); q.setup = true;
        }

        static int splitSig (const fx::Ctx& c, int f) { return f == xEq ? 0 : (c.raw (fxS (f, vLow)) > 20.5f ? 1 : 0) + (c.raw (fxS (f, vHigh)) < 19999.0f ? 2 : 0); }
        void takeSplit (Slot& q, int f, const fx::Ctx& c) { q.split = splitSig (c, f) != 0; split[f].clear(); if (q.split) { q.low = c.raw (fxS (f, vLow)); q.high = c.raw (fxS (f, vHigh)); split[f].set (sr, q.low, q.high); } }

        // one effect on a stretch inside one grid step; with a band split it gets the middle only, and the rest goes past it
        void one (int f, const fx::Ctx& base, float* const* x, int nc, int n)
        {
            Slot& q = slot[f]; if (! q.live) return;
            if (! q.split) { wholly (f, base, x, nc, n); return; }
            const bool send = lane[f] != 0, skipLfe = ! mod[f]->lfe(); float all[8][kBlock], clean[8][kBlock];
            for (int k = 0; k < nc; ++k) { std::copy (x[k], x[k] + n, all[k]); if (! (k == 3 && skipLfe)) split[f].run (k, x[k], clean[k], n); }
            float mid[8][kBlock]; for (int k = 0; k < nc; ++k) std::copy (x[k], x[k] + n, mid[k]);
            const float g0 = q.g, dir = q.dir, thru0 = q.thru, to = q.thruTo;
            wholly (f, base, x, nc, n);
            // The clean bands come back with the effect's own fade (a send is all wet: there they are left out, the dry sound is already in Main).
            // Where the effect is faded out, the sound goes past it as it came.
            float g = g0, thru = thru0;
            for (int i = 0; i < n; ++i)
            {
                g = std::clamp (g + dir, 0.0f, 1.0f); thru = to > thru ? std::min (to, thru + step) : std::max (to, thru - step);
                for (int k = 0; k < nc; ++k) if (! (k == 3 && skipLfe)) x[k][i] += (send ? 0.0f : g * clean[k][i]) + (1.0f - g) * thru * (all[k][i] - mid[k][i]);
            }
        }
        void wholly (int f, const fx::Ctx& base, float* const* x, int nc, int n)
        {
            Slot& q = slot[f];
            fx::Module& m = *mod[f]; fx::Ctx c = base; c.send = lane[f] != 0; const bool skipLfe = ! m.lfe(); float dry[8][kBlock]; int from = 0;
            if (q.asleep)
            {
                from = n; for (int i = 0; i < n && from == n; ++i) for (int k = 0; k < nc; ++k) if (! (k == 3 && skipLfe) && std::abs (x[k][i]) > 1.0e-6f) { from = i; break; }
                if (from == n) { q.g = std::clamp (q.g + q.dir * (float) n, 0.0f, 1.0f); q.thru = q.thruTo; q.inG = std::clamp (q.inG + q.dir * (float) n, 0.0f, 1.0f); q.dry.skip (n); q.wet.skip (n); return; }
                if (from < n) { q.asleep = false; q.quiet = 0; fx::Ctx t = c; t.at = c.at + from; m.tick (t, true); q.wake = false; aimMix (q, m, f, c, true); }
            }
            for (int k = 0; k < nc; ++k) std::copy (x[k], x[k] + n, dry[k]);
            if (q.inG < 1 || ! q.want) { float v = q.inG; for (int i = 0; i < n; ++i) { v = std::clamp (v + q.dir, 0.0f, 1.0f); if (m.fadesIn()) for (int k = 0; k < nc; ++k) x[k][i] *= v; } q.inG = v; }     // started, or moved to another place, in the middle of a sound: what it records has no edge
            if (from < n)
            {
                float* y[8]; for (int k = 0; k < nc; ++k) y[k] = x[k] + from; for (int k = 0; k < nc; ++k) if (! (k == 3 && skipLfe)) for (int i = 0; i < n - from; ++i) q.pkIn = std::max (q.pkIn, std::abs (y[k][i]));
                c.off += from; c.at += from; m.run (c, y, nc, n - from); bool bad = false; for (int k = 0; k < nc; ++k) for (int i = 0; i < n - from; ++i) { float a = std::abs (y[k][i]); if (a > 16.0f && a < 1.0e30f) { y[k][i] = y[k][i] > 0 ? 16.0f : -16.0f; a = 16.0f; } bad = bad || ! (a < 1000.0f); if (! (k == 3 && skipLfe)) q.pkOut = std::max (q.pkOut, a); }
                if (bad) { m.reset(); m.tick (c, true); q.pkOut = 0; for (int k = 0; k < nc; ++k) std::fill (y[k], y[k] + n - from, 0.0f); }
            }
            if (from > 0) for (int k = 0; k < nc; ++k) std::fill (x[k], x[k] + from, 0.0f);
            const bool plain = q.g >= 1 && q.dir > 0 && q.dry.still() && q.wet.still();
            if (skipLfe && nc > 3) { std::copy (dry[3], dry[3] + n, x[3]); }
            float g = q.g, thru = q.thru;
            for (int i = 0; i < n; ++i)
            {
                const float dv = q.dry.next(), wv = q.wet.next(); if (! plain) { g = std::clamp (g + q.dir, 0.0f, 1.0f); }
                thru = q.thruTo > thru ? std::min (q.thruTo, thru + step) : std::max (q.thruTo, thru - step); const float a = g * dv + (1.0f - g) * thru, b = g * wv;
                for (int k = 0; k < nc; ++k) if (! (k == 3 && skipLfe)) x[k][i] = dry[k][i] * a + x[k][i] * b;
            }
            q.g = g; q.thru = thru;
        }

        void stretch (const fx::Ctx& c, float* const* x, int nc, int n)
        {
            for (int k = 0; k < nc; ++k) for (int i = 0; i < n; ++i) { const float v = x[k][i]; if (! (std::abs (v) <= 16.0f)) x[k][i] = std::isfinite (v) ? (v > 0 ? 16.0f : -16.0f) : 0.0f; }
            const bool mixing = mix.v < 1.0f || mix.t < 1.0f; float dry[8][kBlock]; if (mixing) for (int k = 0; k < nc; ++k) std::copy (x[k], x[k] + n, dry[k]);
            float bus[2][2][kBlock];
            for (int p = 0; p <= kFx; ++p)
            {
                for (int k = 0; k < 2; ++k) if (send[k].at == p && send[k].any)
                {
                    Send& d = send[k]; float g = d.g; for (int i = 0; i < n; ++i) { g = std::clamp (g + d.dir, 0.0f, 1.0f); float l = x[0][i], r = x[1][i]; if (nc >= 6) { const float m = 0.70710678f * x[2][i]; l += m + 0.70710678f * x[4][i]; r += m + 0.70710678f * x[5][i]; } if (nc >= 8) { l += 0.70710678f * x[6][i]; r += 0.70710678f * x[7][i]; } const float v = d.in.next() * g; bus[k][0][i] = l * v; bus[k][1][i] = r * v; if (extra[k][0] != nullptr) { bus[k][0][i] += extra[k][0][c.off + i] * g; bus[k][1][i] += extra[k][1][c.off + i] * g; } }
                    if (! d.fed) { std::fill (bus[k][0], bus[k][0] + n, 0.0f); std::fill (bus[k][1], bus[k][1] + n, 0.0f); }      // empty: only the bed rings out
                    float* y[8] = { bus[k][0], bus[k][1] }; for (int j = 0; j < kFx; ++j) if (lane[order[j]] == k + 1) one (order[j], c, y, 2, n);
                }
                for (int k = 0; k < 2; ++k) if (send[k].back == p && send[k].any)
                {
                    Send& d = send[k]; const float *l = bus[k][0], *r = bus[k][1];
                    for (int i = 0; i < n; ++i)
                    {
                        d.g = std::clamp (d.g + d.dir, 0.0f, 1.0f); const float v = d.ret.next() * d.g, a = l[i] * v, b = r[i] * v;
                        if (nc == 2) { x[0][i] += a; x[1][i] += b; continue; }
                        const float bl = l[i], br = r[i];          // the scatter comes before the return's own level, so that a return that moves leaves nothing ringing
                        // as loud in all as in stereo; the speakers behind get their own scatter, so the bed stands round the listener and not between front and back
                        if (nc == 6) { x[0][i] += 0.79f * a; x[1][i] += 0.79f * b; x[4][i] += 0.61f * v * bed[k][0].run (bl); x[5][i] += 0.61f * v * bed[k][1].run (br); }
                        else { x[0][i] += 0.70f * a; x[1][i] += 0.70f * b; x[4][i] += 0.55f * v * bed[k][0].run (bl); x[5][i] += 0.55f * v * bed[k][1].run (br); x[6][i] += 0.45f * v * bed[k][2].run (bl); x[7][i] += 0.45f * v * bed[k][3].run (br); }
                    }
                }
                if (p < kFx && lane[order[p]] == 0) one (order[p], c, x, nc, n);
            }
            if (mixing || ! out.still() || out.v != 1.0f) for (int i = 0; i < n; ++i) { const float m = mix.next(), o = out.next(); for (int k = 0; k < nc; ++k) { const float d = mixing ? dry[k][i] : x[k][i]; x[k][i] = (d + (x[k][i] - d) * m) * o; } }
        }

        fx::Drive drive; fx::Chorus chorus; fx::Transient trans; fx::Eq eq; fx::Comp comp; fx::Tape tape; fx::Delay delay; fx::Grain grain; fx::After after; fx::Reverb reverb;
        std::array<fx::Module*, kFx> mod {}; Slot slot[kFx]; Send send[2]; Bed bed[2][4]; std::uint8_t order[kFx] = {}, lane[kFx] = {};
        std::array<bool, 128> keys {}, hit {}; fx::Glide mix, out; fx::BandSplit split[kFx]; double sr = 48000, lastPpq = -1e9; float k10 = 0.1f, step = 0.001f, kFall = 0.99f; int pos = 0, chans = 0; bool first = true, moving = false; std::uint32_t seedV = 1;
    };
}
