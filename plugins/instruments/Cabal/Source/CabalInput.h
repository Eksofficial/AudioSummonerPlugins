#pragma once
// Cabal FX only: the track's input as a ninth layer, "Input" (index kInput). Plain C++, nothing allocated after prepare().
//   before()   once a block, before the voices: takes the 32 samples just past, puts them where ties read (Shared::input) and listens for a trigger
//   after()    once a block, after the voices: the ties that end at the Input, its level, pan and filters
// The dry way through has no arithmetic that rounds: at 0 dB, middle, filters at 0 and no tie with an amount, the samples come out as they went in.
// A tie from the Input reaches a note 32 samples late (a note may run ahead of the input by that much); a tie to the Input is exact.
#include "CabalVoice.h"

namespace cnc
{
    // the note a short stretch of sound plays. Works at about 8 kHz on 45 ms at most; 70 to 1000 Hz
    struct Heard
    {
        enum { kLen = 512, kWin = 160 };
        float buf[kLen] {}; int at = 0, div = 6, n = 0, have = 0; float z1 = 0, z2 = 0, k = 0.3f; double rate = 8000;
        void prepare (double sr) { div = std::max (1, (int) (sr / 8000 + 0.5)); rate = sr / div; k = 1 - std::exp (-6.2831853f * 1800 / (float) sr); clear(); }
        void clear() { for (auto& x : buf) x = 0; at = n = have = 0; z1 = z2 = 0; }
        void push (float x) { z1 += (x - z1) * k; z2 += (z1 - z2) * k; if (++n >= div) { n = 0; buf[at] = z2; at = (at + 1) & (kLen - 1); have = std::min ((int) kLen, have + 1); } }
        // 0 = no clear pitch
        float hz() const
        {
            const int lo = std::max (6, (int) (rate / 1000)), hi = std::min (128, (int) (rate / 70)); const int win = std::min ((int) kWin, have - 40); if (win < 60) return 0;
            const int top = std::min (hi, have - win - 1); if (top < lo + 2) return 0;
            float d[130] {}; auto x = [this] (int i) { return buf[(at - 1 - i) & (kLen - 1)]; };
            for (int l = lo - 1; l <= top + 1 && l < 130; ++l) { float a = 0, e = 1e-9f; for (int i = 0; i < win; ++i) { const float p = x (i), q = x (i + l); a += p * q; e += p * p + q * q; } d[l] = 2 * a / e; }
            float best = 0; for (int l = lo; l <= top; ++l) if (d[l] >= d[l - 1] && d[l] >= d[l + 1]) best = std::max (best, d[l]);
            if (best < 0.86f) return 0;
            for (int l = lo; l <= top; ++l) if (d[l] >= d[l - 1] && d[l] >= d[l + 1] && d[l] > 0.93f * best)
            { const float b = d[l - 1] - 2 * d[l] + d[l + 1], o = std::fabs (b) > 1e-9f ? 0.5f * (d[l - 1] - d[l + 1]) / b : 0; return (float) (rate / (l + std::max (-0.5f, std::min (0.5f, o)))); }
            return 0;
        }
    };

    struct InputLayer
    {
        enum { kUnits = 5 };                                        // left and right, centre, LFE, sides, rears: a tie treats each on its own
        struct Note { int type, note, vel, at; };
        alignas (32) float x[8][kBlock] {};                         // the layer's own sound after after()
        double raw[8][kBlock] {}; int channels = 2;                 // written by the Dsp, sample by sample
        float level = 0, rawPeak = 0, wave[96] {}, tieWave[3][256] {}; int waveAt = 0, tieAt = 0; float noteHz = 261.63f; std::uint32_t bad = 0;
        std::array<Tie, kTies> now {}; std::vector<TieState> state;

        TieState& unit (int k, int u) { return state[(size_t) (k * kUnits + u)]; }
        const TieState& unit (int k, int u) const { return state[(size_t) (k * kUnits + u)]; }

        void prepare (double rate)
        {
            sr = rate; int fl = 64; while (fl < (int) (0.005 * sr) + 8) fl *= 2;
            if (state.empty()) state = std::vector<TieState> ((size_t) (kTies * kUnits));
            mem.assign ((size_t) (2 * fl * kTies * kUnits), 0.0f); for (size_t i = 0; i < state.size(); ++i) state[i].prepare (sr, mem.data() + (size_t) (2 * fl) * i, fl);
            filters.prepare (sr); heard.prepare (sr); reset();
        }
        void reset()
        {
            for (auto& t : state) { t.dly = nullptr; t.dlySlot = -1; t.reset(); } now = {}; for (auto& r : raw) for (auto& v : r) v = 0; for (auto& r : x) for (auto& v : r) v = 0;
            gl = gr = -1; send = 0; filtOn = false; for (int k = 0; k < kTies; ++k) { hit[k] = hitTo[k] = 0; } filters.reset(); heard.clear();
            on = false; pk = slow = best = 0; wait = -1; dead = under = 0; tries = 0; other = 0; level = rawPeak = 0;
        }

        // is this tie at work, or still fading out
        bool busy (int k) const { return now[(size_t) k].to == kInput && unit (k, 0).fade > 0; }

        template <class V> void before (Shared& s, V&& v, bool muted)
        {
            auto& r = s.input[0]; auto& p = s.input[1]; const State& st = *s.st; float top = 0;
            for (int i = 0; i < kBlock; ++i)        // surround folded to two for the ties
            {
                double l = raw[0][i], q = raw[1][i]; if (channels > 2) { l += 0.70710678 * (raw[2][i] + raw[4][i] + raw[6][i]); q += 0.70710678 * (raw[2][i] + raw[5][i] + raw[7][i]); }
                r.l[kBlock + i] = (float) l; r.r[kBlock + i] = (float) q; top = std::max (top, std::max (std::fabs ((float) l), std::fabs ((float) q)));
            }
            r.any = r.any || top > 0;
            const float g = v (pInLevel) <= -59.95f || muted ? 0.0f : dbGain (v (pInLevel)); float a = 1, b = 1; if (v (pInPan) != 0) panLaw (v (pInPan) * 0.01f, a, b);
            if (gl < 0) { gl = g * a; gr = g * b; } gl0 = gl; gr0 = gr; gl += (g * a - gl) * 0.2f; gr += (g * b - gr) * 0.2f; if (std::fabs (g * a - gl) < 1e-5f) gl = g * a; if (std::fabs (g * b - gr) < 1e-5f) gr = g * b;
            const float pg = v (pInLevel) <= -59.95f ? 0.0f : dbGain (v (pInLevel)); if (pg0 < 0) pg0 = pg; const float ps = (pg - pg0) * 0.2f / kBlock; float pn = pg0; pg0 += (pg - pg0) * 0.2f;     // after amp: Level, but not Mute, as a layer
            for (int i = 0; i < kBlock; ++i) { pn += ps; p.l[kBlock + i] = r.l[kBlock + i] * pn * a; p.r[kBlock + i] = r.r[kBlock + i] * pn * b; } p.any = r.any;
            (void) st;
        }

        //---------------------------------------------------------------- the trigger
        template <class V> int listen (const Shared& s, V&& v, Note* out)
        {
            int n = 0; const State& st = *s.st; const bool works = v (pInTrig) > 0.5f, pitch = st.get (inputS (iPitch)) > 0.5f; const auto& b = s.input[0];
            if (! works) { if (on) out[n++] = { 2, playing, 0, 0 }; on = false; wait = -1; pk = slow = 0; return n; }
            const float thr = dbGain (v (pInThresh)), fall = std::exp (-1.0f / (0.008f * (float) sr)), ks = 1 - std::exp (-1.0f / (0.025f * (float) sr)); const int hold = (int) (v (pInHold) * 0.001 * sr), look = std::max (1, (int) (0.0015 * sr));
            const int set = std::max (0, std::min (127, (int) (st.get (inputS (iNote)) + 0.5f)));
            auto play = [&] (int note, int i) { if (n > 5) return; if (on) out[n++] = { 2, playing, 0, i }; const float loud = std::pow (std::min (1.0f, best / 0.5f), 0.6f), sens = st.get (inputS (iVel)) * 0.01f;
                playing = std::max (0, std::min (127, note)); out[n++] = { 1, playing, std::max (1, std::min (127, (int) (100 + (127 * loud - 100) * sens + 0.5f))), i }; on = true; under = 0; other = 0; };
            for (int i = 0; i < kBlock; ++i)
            {
                const float a = std::max (std::fabs (b.l[kBlock + i]), std::fabs (b.r[kBlock + i])); pk = std::max (a, pk * fall); slow += (pk - slow) * ks; if (dead > 0) --dead;
                if (pitch) heard.push (0.5f * (b.l[kBlock + i] + b.r[kBlock + i]));
                if (wait < 0)
                {
                    if (dead <= 0 && pk >= thr && (armed || pk > 1.8f * slow)) { wait = 0; best = 0; armed = false; dead = (int) (0.04 * sr); if (pitch) heard.clear(); }
                }
                if (wait >= 0)
                {
                    best = std::max (best, a); ++wait;
                    if (! pitch) { if (wait >= look) { play (set, i); wait = -1; } }
                    else if (wait % (int) (0.004 * sr) == 0 && wait > (int) (0.014 * sr))
                    { const float f = heard.hz(); if (f > 0) { play (noteOf (s, f), i); wait = -1; } else if (wait > (int) (0.045 * sr)) { play (set, i); wait = -1; } }
                }
                else if (on && pitch && ++tries >= (int) (0.01 * sr))
                {   // the pitch has moved to another note and stays there for 40 ms
                    tries = 0; const float f = pk > thr ? heard.hz() : 0; const int m = f > 0 ? noteOf (s, f) : playing; if (m == playing) other = 0; else if (m != otherNote) { otherNote = m; other = 1; } else if (++other >= 4) { best = pk; play (m, i); }
                }
                if (pk < thr * 0.7f) { armed = true; if (on && wait < 0 && ++under > hold) { if (n < 7) out[n++] = { 2, playing, 0, i }; on = false; } } else under = 0;
            }
            return n;
        }

        //---------------------------------------------------------------- after the voices
        template <class V, class M> void after (Shared& s, V&& v, M&& moved, float vel, int shown)
        {
            for (int c = 0; c < 8; ++c) for (int i = 0; i < kBlock; ++i) x[c][i] = (float) raw[c][i];
            const int units = channels > 6 ? 5 : channels > 2 ? 4 : 1; static const int left[kUnits] = { 0, 2, 3, 4, 6 }, right[kUnits] = { 1, 2, 3, 5, 7 }; bool any = false;
            const State& st = *s.st;
            for (int q = 0; q < kTieKinds; ++q) for (int k = 0; k < kTies; ++k)
            {
                auto& t = now[(size_t) k]; const auto& w = s.sch->tie[(size_t) k]; const bool same = w.from == t.from && w.to == t.to && w.kind == t.kind;
                if (! same && (t.to != kInput || unit (k, 0).fade <= 0)) { drop (s, k); t = w; if (t.to == kInput) for (int u = 0; u < kUnits; ++u) unit (k, u).start (t.kind); }
                if (t.to != kInput || ! t.used() || t.kind != kTieAfter[q]) continue;
                const bool ready = w.from == t.from && w.to == t.to && w.kind == t.kind;
                const float want = ready && s.host[tieP (k, yOn)] > 0.5f && st.get (tieS (k, zMute)) < 0.5f && (s.host[tieP (k, yAmount)] != 0 || moved (tieP (k, yAmount))) ? 1.0f : 0.0f;
                auto& a = unit (k, 0); if (want <= 0 && a.fade <= 0) { if (! a.fresh) { const auto h = a.hits; const auto f = a.flow; drop (s, k); for (int u = 0; u < kUnits; ++u) unit (k, u).start (t.kind); a.hits = h; a.flow = f; } continue; }
                const TieCtl c = readTie (v, k, t.kind, vel); if (c.delay > 0.01f && a.dly == nullptr) { const bool first = a.fresh; if (s.lines.lend (a) && ! first) a.delayNow = 0; }
                const int pick = std::max (0, std::min (2, (int) (st.get (tieS (k, zPick)) + 0.5f))); const auto& b = st.get (tieS (k, zNotes)) > 1.5f ? s.newOne[t.from][pick] : s.all[t.from][pick];
                a.drive (b.l + kBlock, b.r + kBlock, c, want, false, false, s.fadeStep); any = true;
                if (k == shown) for (int i = 0; i < kBlock; i += 4) { tieWave[0][(tieAt + i / 4) & 255] = 0.5f * (b.l[kBlock + i] + b.r[kBlock + i]); tieWave[1][(tieAt + i / 4) & 255] = a.M[i]; }
                float env[kBlock]; if (t.kind == tStrike) struck (a, k, env);
                for (int u = 0; u < units; ++u)
                {
                    auto& e = unit (k, u); if (u > 0) follow (e, a); float* l = x[left[u]]; float* r = x[right[u]]; float mono[kBlock]; if (left[u] == right[u]) { std::copy (l, l + kBlock, mono); r = mono; }
                    switch (t.kind)
                    {
                        case tStrike: for (int i = 0; i < kBlock; ++i) { l[i] *= env[i]; r[i] *= env[i]; } break;
                        case tExcite: if (u == 0) e.exciteBody (l, r, noteHz); else { float g, d; TieState::ramp (e.own0, 1 + (c.own - 1) * e.fade, g, d); for (int i = 0; i < kBlock; ++i) { g += d; l[i] *= g; r[i] *= g; } } break;
                        case tVocode: if (u != 2) e.vocode (l, r, nullptr); break;
                        case tFM:     e.fmDelay (l, r, noteHz); break;
                        case tRing:   e.ring (l, r); break;
                        default:      duckFaded (e, l, r); break;
                    }
                }
            }
            if (any)
            {
                bool finite = true; for (auto& c : x) for (float y : c) finite = finite & (std::fabs (y) < 1e9f);
                if (! finite) { ++bad; for (int k = 0; k < kTies; ++k) { drop (s, k); for (int u = 0; u < kUnits; ++u) unit (k, u).start (now[(size_t) k].kind); } for (int c = 0; c < 8; ++c) for (int i = 0; i < kBlock; ++i) x[c][i] = (float) raw[c][i]; }
            }
            if (shown < kTies && now[(size_t) shown].to == kInput) { for (int i = 0; i < kBlock; i += 4) tieWave[2][(tieAt + i / 4) & 255] = 0.5f * (x[0][i] + x[1][i]); tieAt = (tieAt + kBlock / 4) & 255; }

            // ---- level and pan; the middle and the LFE take the level alone
            if (gl0 != 1 || gr0 != 1 || gl != 1 || gr != 1)
                for (int i = 0; i < kBlock; ++i)
                {
                    const float t = (float) (i + 1) / kBlock, a = gl0 + (gl - gl0) * t, b = gr0 + (gr - gr0) * t, m = std::sqrt (0.5f * (a * a + b * b));
                    x[0][i] *= a; x[1][i] *= b; if (channels > 2) { x[2][i] *= m; x[3][i] *= m; x[4][i] *= a; x[5][i] *= b; x[6][i] *= a; x[7][i] *= b; }
                }
            // ---- a share of the front pair through the two filters
            const float to = v (pInFilter) * 0.01f, f0 = send; send += (to - send) * 0.2f; if (std::fabs (to - send) < 1e-4f) send = to;
            if (f0 > 0 || send > 0)
            {
                Filters::Set set[2]; for (int f = 0; f < 2; ++f)
                {
                    auto& z = set[f]; z.on = st.get (filterS (f, gOn)) > 0.5f; z.type = (int) (st.get (filterS (f, gType)) + 0.5f); z.cutoffHz = v (filterP (f, fCutoff)); z.reso = v (filterP (f, fReso)) * 0.01f; z.driveDb = v (filterP (f, fDrive));
                    z.own = v (filterP (f, fOwn)) * 0.01f; z.mix = v (filterP (f, fMix)) * 0.01f; z.pan = v (filterP (f, fPan)) * 0.01f; z.levelDb = v (filterP (f, fLevel)); z.spread = v (spreadP (f)) * 0.01f;
                }
                if (! filtOn) filters.reset(); filtOn = true;
                // on their own (side by side) each filter takes the whole of it, as a layer sent to both would; in a row the first hands on to the second
                alignas (32) float yl[kBlock], yr[kBlock], none[kBlock] {}; const int route = (int) (st.get (glob (uRouting)) + 0.5f); const bool two = route != 0 && set[1].on; const float* sl = two ? x[0] : none; const float* sr2 = two ? x[1] : none;
                for (int o = 0; o < kBlock; o += s.tickSamples) { filters.set (set[0], set[1], route, v (pFilterBalance) * 0.01f, s.filterOver, st.get (glob (uMatch)) > 0.5f); filters.process (x[0] + o, x[1] + o, sl + o, sr2 + o, nullptr, nullptr, yl + o, yr + o, s.tickSamples); }
                for (int i = 0; i < kBlock; ++i) { const float g = f0 + (send - f0) * (float) (i + 1) / kBlock; x[0][i] += ((std::isfinite (yl[i]) ? yl[i] : 0.0f) - x[0][i]) * g; x[1][i] += ((std::isfinite (yr[i]) ? yr[i] : 0.0f) - x[1][i]) * g; }
            }
            else filtOn = false;
            // for the window's meters: peaks that fall slowly enough to be seen
            const float drop = std::exp (-(float) kBlock / (0.06f * (float) sr)); level *= drop; rawPeak *= drop; for (int i = 0; i < kBlock; ++i) rawPeak = std::max (rawPeak, std::max (std::fabs (s.input[0].l[kBlock + i]), std::fabs (s.input[0].r[kBlock + i])));
            for (int c = 0; c < channels; ++c) for (int i = 0; i < kBlock; ++i) level = std::max (level, std::fabs (x[c][i]));
            for (int i = 0; i < kBlock; i += 4) { wave[waveAt] = 0.5f * (x[0][i] + x[1][i]); waveAt = (waveAt + 1) % 96; }
        }

    private:
        double sr = 48000; std::vector<float> mem; Filters filters; Heard heard;
        float gl = -1, gr = -1, gl0 = 1, gr0 = 1, pg0 = -1, send = 0; bool filtOn = false; float hit[kTies] {}, hitTo[kTies] {};
        bool on = false, armed = true; float pk = 0, slow = 0, best = 0; int wait = -1, dead = 0, under = 0, playing = 60, tries = 0, other = 0, otherNote = -1;

        static int noteOf (const Shared& s, float f) { return (int) std::lround (69 + 12 * std::log2 (f / s.st->get (glob (uA4)))); }
        void drop (Shared& s, int k) { s.lines.giveBack (unit (k, 0)); hit[k] = hitTo[k] = 0; }
        // the same drive for the other pairs of a surround input
        static void follow (TieState& e, const TieState& a)
        {
            e.c = a.c; e.a0 = a.a0; e.fade = a.fade; e.fade0 = a.fade0; e.smooth = a.smooth; e.level = a.level; e.kindNow = a.kindNow; if (e.fresh) { e.own0 = a.own0; e.after0 = a.c.after; e.fresh = false; }
            for (int i = 0; i < kBlock; ++i) { e.L[i] = a.L[i]; e.R[i] = a.R[i]; e.M[i] = a.M[i]; e.am[i] = a.am[i]; }
        }
        // Strike on a sound that is already there: each hit opens it and lets it fall again, over four times the tie's Release. Own is what is heard between hits,
        // so at 0 the input speaks only when struck and at 100 % a hit is an accent of up to 6 dB. A negative amount chokes it.
        void struck (TieState& t, int k, float* env)
        {
            TieIn in; in.clear(); t.strike (in, 110); float own, d; TieState::ramp (t.own0, 1 + (t.c.own - 1) * t.fade, own, d);
            const float fall = std::exp (-1.0f / (0.004f * (float) sr * std::max (5.0f, t.c.release))), rise = 1 - std::exp (-1.0f / (0.001f * (float) sr)), ck = std::max (0.0f, -t.a0);
            for (int i = 0; i < kBlock; ++i)
            {
                if (i == in.strikeAt) hitTo[k] = std::max (hitTo[k], in.strikeVel); own += d; hitTo[k] *= fall; hit[k] += (hitTo[k] - hit[k]) * rise; t.chokeS += (t.chokeE - t.chokeS) * rise; t.chokeE *= fall;
                env[i] = (own + hit[k] * (t.fade0 + (t.fade - t.fade0) * (float) (i + 1) / kBlock)) * (1 - ck * t.chokeS);
            }
            if (hitTo[k] < 1e-7f) hitTo[k] = 0; if (hit[k] < 1e-7f) hit[k] = 0; if (t.chokeE < 1e-7f) t.chokeE = 0; if (t.chokeS < 1e-7f) t.chokeS = 0;
        }
    };
}
