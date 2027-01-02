#pragma once

// What Shade made of a take (plain C++, no JUCE): the notes and their lanes, the drum hits, the slices and the movement
// curves; how it is saved (as whole numbers, so no locale can spoil it); how it sounds again (the ghost voice); and its MIDI.

#include "ShadeAnalyze.h"
#include <memory>

namespace shd
{
    enum Read { rNotes = 0, rChords, rDrums, rEffect, rMidiIn, kReads };

    struct SNote { float start = 0, end = 0; int midi = 60, vel = 100; float src = 0; };   // src: where it was heard (the lanes are read from there)

    struct Score
    {
        int read = rNotes, sense = 50;
        unsigned take = 0;
        float length = 0.0f, bpm = 120.0f;
        std::vector<SNote> notes, played;        // notes: as heard; played: as they sound (quantized)
        std::vector<float> bend, vol;            // every kHop at 44.1 kHz
        std::vector<SNote> drums;                // midi = 0 kick, 1 snare, 2 other
        std::vector<Slice> slices;
        Movement move;
        int quant = -1;                          // what `played` was made with

        bool empty() const
        {
            return read == rEffect ? move.size() < 2 : read == rDrums ? drums.empty() : notes.empty();
        }
        float laneAt (const std::vector<float>& lane, float seconds) const
        {
            if (lane.empty()) return 0.0f;
            const float p = seconds * (float) (kAsr / kHop);
            const int i = (int) p;
            if (i < 0) return lane.front();
            if (i + 1 >= (int) lane.size()) return lane.back();
            return lane[(size_t) i] + (p - (float) i) * (lane[(size_t) i + 1] - lane[(size_t) i]);
        }
        float curveAt (int c, float seconds) const
        {
            const auto& v = move.c[(size_t) c];
            if (v.empty()) return 0.0f;
            const float p = seconds * (float) (kAsr / kMoveHop);
            const int i = (int) p;
            if (i < 0) return v.front();
            if (i + 1 >= (int) v.size()) return v.back();
            return v[(size_t) i] + (p - (float) i) * (v[(size_t) i + 1] - v[(size_t) i]);
        }
        // starts on a grid (from the first note's), lengths kept to at least half a square. quant: 0 off, 1..4 = 1/4 .. 1/32. No allocation once `played` is big enough.
        void quantize (int q)
        {
            quant = q;
            played.assign (notes.begin(), notes.end());
            if (q <= 0 || notes.empty() || bpm < 20.0f) return;
            const float grid = 60.0f / bpm / (float) (1 << (q - 1)), t0 = notes.front().start;
            for (auto& n : played)
            {
                const float len = n.end - n.start, at = t0 + std::round ((n.start - t0) / grid) * grid;
                n.start = at;
                n.end = at + std::max (grid * 0.5f, std::round (len / grid) * grid);
            }
        }
        float duration() const
        {
            if (read == rEffect) return length;
            float e = 0.0f;
            for (const auto& n : played) e = std::max (e, n.end);
            for (const auto& d : drums) e = std::max (e, d.start + 0.4f);
            return e;
        }
    };

    //==========================================================================
    // "SHADE1" and whole numbers (times in 0.1 ms, curves in thousandths).
    inline std::string save (const Score& s)
    {
        std::string o = "SHADE1";
        auto put = [&o] (long long v) { o += ' '; o += std::to_string (v); };
        auto t = [&put] (float seconds) { put (std::llround (seconds * 10000.0)); };
        auto m = [&put] (float v) { put (std::llround ((std::isfinite (v) ? v : 0.0f) * 1000.0)); };
        put (s.read); put (s.sense); put (s.take); t (s.length); m (s.bpm);
        put ((long long) s.notes.size());
        for (const auto& n : s.notes) { t (n.start); t (n.end); put (n.midi); put (n.vel); t (n.src); }
        put ((long long) s.drums.size());
        for (const auto& n : s.drums) { t (n.start); put (n.midi); put (n.vel); }
        put ((long long) s.slices.size());
        for (const auto& x : s.slices) { t ((float) x.start); t ((float) x.end); }
        put ((long long) s.bend.size());
        for (float v : s.bend) m (v);
        put ((long long) s.vol.size());
        for (float v : s.vol) m (v);
        put (s.move.size()); m (s.move.top);
        for (int i = 0; i < s.move.size(); ++i) for (int c = 0; c < Movement::kCurves; ++c) m (s.move.c[(size_t) c][(size_t) i]);
        return o;
    }

    inline bool load (const std::string& text, Score& s)
    {
        s = Score {};
        if (text.rfind ("SHADE1", 0) != 0) return false;
        const char* p = text.c_str() + 6;
        const char* end = text.c_str() + text.size();
        bool ok = true;
        auto num = [&] () -> long long
        {
            while (p < end && *p == ' ') ++p;
            bool neg = false;
            if (p < end && *p == '-') { neg = true; ++p; }
            if (p >= end || *p < '0' || *p > '9') { ok = false; return 0; }
            long long v = 0;
            while (p < end && *p >= '0' && *p <= '9') { v = std::min (100000000000LL, v * 10 + (*p - '0')); ++p; }
            return neg ? -v : v;
        };
        auto t = [&num] { return (float) ((double) num() / 10000.0); };
        auto m = [&num] { return (float) ((double) num() / 1000.0); };
        auto count = [&] (long long most) { const long long n = num(); if (n < 0 || n > most) { ok = false; return 0LL; } return n; };
        s.read = (int) std::max (0LL, std::min ((long long) kReads - 1, num()));
        s.sense = (int) num(); s.take = (unsigned) num(); s.length = t(); s.bpm = m();
        for (long long i = count (4096); i > 0 && ok; --i) { SNote n; n.start = t(); n.end = t(); n.midi = (int) num(); n.vel = (int) num(); n.src = t(); s.notes.push_back (n); }
        for (long long i = count (4096); i > 0 && ok; --i) { SNote n; n.start = t(); n.midi = (int) num(); n.vel = (int) num(); n.end = n.start + 0.1f; n.src = n.start; s.drums.push_back (n); }
        for (long long i = count (256); i > 0 && ok; --i) { Slice x; x.start = t(); x.end = t(); s.slices.push_back (x); }
        for (long long i = count (20000); i > 0 && ok; --i) s.bend.push_back (m());
        for (long long i = count (20000); i > 0 && ok; --i) s.vol.push_back (m());
        const long long moves = count (6000);
        s.move.top = m();
        for (long long i = 0; i < moves && ok; ++i) for (int c = 0; c < Movement::kCurves; ++c) s.move.c[(size_t) c].push_back (m());
        if (! ok) { s = Score {}; return false; }
        s.played.reserve (s.notes.size());
        s.quantize (0);
        return true;
    }

    //==========================================================================
    struct GhostSettings
    {
        float transpose = 0.0f, tone = 0.4f;
        bool bendLane = true, volLane = true;
    };

    // A second-order filter (Butterworth low or high pass, or a band pass).
    struct Filt
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void set (int kind, double hz, double sr, double q = 0.7071)
        {
            const double w = 2.0 * kPi * std::min (hz, sr * 0.45) / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q), a0 = 1.0 + al;
            if (kind == 0) { b0 = (1 - c) / 2 / a0; b1 = (1 - c) / a0; b2 = b0; }
            else if (kind == 1) { b0 = (1 + c) / 2 / a0; b1 = -(1 + c) / a0; b2 = b0; }
            else { b0 = al / a0; b1 = 0; b2 = -al / a0; }
            a1 = -2.0 * c / a0; a2 = (1.0 - al) / a0;
        }
        double run (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
        void clear() { z1 = z2 = 0; }
    };

    // The score played again by Shade itself: soft saw notes, three small drums, or the movement laid on another sound.
    struct Ghost
    {
        static constexpr int kPoly = 16, kHits = 8, kWide = 2048;
        double sr = 48000.0, t = 0.0;
        bool on = false;
        uint32_t seed = 0x1234567;

        struct Tone { int note = -1; double phase = 0; float env = 0; };
        struct Hit { float age = -1.0f, vel = 0.0f; int kind = 0; double phase = 0; };
        std::array<Tone, kPoly> tones {};
        std::array<Hit, kHits> hits {};
        int nextNote = 0, nextHit = 0;

        // the movement's instrument
        double bodyAt = 0.0, ph[3] = { 0, 0, 0 };
        Filt split[3][2], air;
        float follow[3] = { 0, 0, 0 }, gain[3] = { 0, 0, 0 };
        std::array<float, kWide> wide {};
        int widePos = 0, ctl = 0;

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            for (int k = 0; k < 2; ++k) { split[0][k].set (0, 150.0, sr); split[2][k].set (1, 2000.0, sr); }
            split[1][0].set (1, 150.0, sr); split[1][1].set (0, 2000.0, sr);
            air.set (2, 2000.0, sr, 0.8);
        }
        void start()
        {
            on = true; t = 0.0; nextNote = nextHit = 0; bodyAt = 0.0; ctl = 0; widePos = 0;
            for (auto& x : tones) x = {};
            for (auto& h : hits) h = {};
            for (auto& f : split) { f[0].clear(); f[1].clear(); }
            air.clear();
            follow[0] = follow[1] = follow[2] = 0.0f; gain[0] = gain[1] = gain[2] = 0.0f;
            ph[0] = ph[1] = ph[2] = 0.0;
            wide.fill (0.0f);
        }
        float noise() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return (float) (int32_t) seed * (1.0f / 2147483648.0f); }

        static double saw (double p, double dp)
        {
            double v = 2.0 * p - 1.0;
            if (p < dp) { const double x = p / dp; v -= x + x - x * x - 1.0; }
            else if (p > 1.0 - dp) { const double x = (p - 1.0) / dp; v -= x * x + x + x + 1.0; }
            return v;
        }

        // One sample. body: the sound the movement is laid on (null: a built-in one). Returns false once it is over.
        bool next (const Score& s, const GhostSettings& g, const float* body, int bodyLen, float& L, float& R)
        {
            L = R = 0.0f;
            if (! on) return false;
            const float now = (float) t;
            t += 1.0 / sr;
            if (s.read == rEffect) return movementSample (s, g, body, bodyLen, now, L, R);
            if (s.read == rDrums) return drumSample (s, now, L, R);
            return noteSample (s, g, now, L, R);
        }

    private:
        bool noteSample (const Score& s, const GhostSettings& g, float now, float& L, float& R)
        {
            while (nextNote < (int) s.played.size() && s.played[(size_t) nextNote].start <= now)
            {
                int free = 0;
                for (int i = 0; i < kPoly; ++i) { if (tones[(size_t) i].note < 0) { free = i; break; } if (tones[(size_t) i].env < tones[(size_t) free].env) free = i; }
                tones[(size_t) free] = { nextNote++, 0.0, 0.0f };
            }
            const bool lanes = s.read == rNotes;
            double sum = 0.0;
            bool sounding = false;
            const float up = (float) (1.0 / (0.004 * sr)), down = (float) (1.0 / (0.05 * sr));
            for (auto& x : tones)
            {
                if (x.note < 0 || x.note >= (int) s.played.size()) { x.note = -1; continue; }
                const auto& n = s.played[(size_t) x.note];
                const float heard = n.src + (now - n.start);
                if (now < n.end) x.env = std::min (1.0f, x.env + up);
                else x.env -= down;
                if (x.env <= 0.0f) { x.note = -1; continue; }
                sounding = true;
                const float bend = lanes && g.bendLane ? s.laneAt (s.bend, std::min (heard, n.src + (n.end - n.start))) : 0.0f;
                const double dp = std::min (0.45, midiToHz (n.midi + g.transpose + bend) / sr);
                x.phase += dp; if (x.phase >= 1.0) x.phase -= 1.0;
                const double v = (1.0 - g.tone) * std::sin (2.0 * kPi * x.phase) + g.tone * 0.7 * saw (x.phase, dp);
                float a = (float) n.vel / 127.0f;
                if (lanes && g.volLane && ! s.vol.empty()) a = s.laneAt (s.vol, std::min (heard, n.src + (n.end - n.start)));
                sum += v * a * x.env;
            }
            const float out = (float) sum * (s.read == rChords ? 0.16f : 0.5f);
            L = R = out;
            if (! sounding && nextNote >= (int) s.played.size() && now > s.duration()) on = false;
            return on;
        }

        bool drumSample (const Score& s, float now, float& L, float& R)
        {
            while (nextHit < (int) s.drums.size() && s.drums[(size_t) nextHit].start <= now)
            {
                int free = 0;
                for (int i = 1; i < kHits; ++i) if (hits[(size_t) i].age < 0.0f || (hits[(size_t) free].age >= 0.0f && hits[(size_t) i].age > hits[(size_t) free].age)) free = i;
                hits[(size_t) free] = { 0.0f, (float) s.drums[(size_t) nextHit].vel / 127.0f, s.drums[(size_t) nextHit].midi, 0.0 };
                ++nextHit;
            }
            double sum = 0.0;
            bool sounding = false;
            for (auto& h : hits)
            {
                if (h.age < 0.0f) continue;
                const float a = h.age;
                h.age += (float) (1.0 / sr);
                if (a > 0.5f) { h.age = -1.0f; continue; }
                sounding = true;
                double v = 0.0;
                if (h.kind == 0) { h.phase += (48.0 + 100.0 * std::exp (-a / 0.03)) / sr; v = std::sin (2.0 * kPi * h.phase) * std::exp (-a / 0.12); }
                else if (h.kind == 1) { h.phase += 190.0 / sr; v = noise() * 0.6 * std::exp (-a / 0.07) + std::sin (2.0 * kPi * h.phase) * 0.5 * std::exp (-a / 0.05); }
                else { const float w = noise(); v = (w - (float) h.phase) * 0.45 * std::exp (-a / 0.025); h.phase = w; }
                sum += v * h.vel * std::min (1.0f, a / 0.0008f);
            }
            L = R = (float) sum * 0.7f;
            if (! sounding && nextHit >= (int) s.drums.size()) on = false;
            return on;
        }

        bool movementSample (const Score& s, const GhostSettings& g, const float* body, int bodyLen, float now, float& L, float& R)
        {
            if (now >= s.length || s.move.size() < 2) { on = false; return false; }
            const double bend = (g.bendLane ? s.curveAt (Movement::bend, now) : 0.0f) + g.transpose;
            const double rate = std::pow (2.0, bend / 12.0);
            double x;
            if (body != nullptr && bodyLen > 16)
            {
                const int i = (int) bodyAt;
                const double f = bodyAt - i;
                x = body[i % bodyLen] + f * (body[(i + 1) % bodyLen] - body[i % bodyLen]);
                bodyAt += rate; while (bodyAt >= bodyLen) bodyAt -= bodyLen;
            }
            else
            {
                // a low sine, two saws apart, and noise through a band that follows the brightness
                for (int k = 0; k < 3; ++k) { static const double hz[3] = { 55.0, 219.0, 331.0 }; ph[k] += std::min (0.45, hz[k] * rate / sr); if (ph[k] >= 1.0) ph[k] -= 1.0; }
                if ((ctl & 31) == 0) air.set (2, std::max (60.0f, std::min (14000.0f, s.curveAt (Movement::bright, now))), sr, 0.8);
                const double w = noise();
                x = 0.5 * std::sin (2.0 * kPi * ph[0]) + g.tone * 0.25 * (saw (ph[1], std::min (0.45, 219.0 * rate / sr)) + saw (ph[2], std::min (0.45, 331.0 * rate / sr)))
                    + air.run (w) * 0.9 + w * 0.04;
            }
            // each band brought to the level the take had there
            double sum = 0.0;
            const float att = (float) (1.0 - std::exp (-1.0 / (0.003 * sr))), rel = (float) (1.0 - std::exp (-1.0 / (0.06 * sr))), glide = (float) (1.0 - std::exp (-1.0 / (0.005 * sr)));
            for (int b = 0; b < 3; ++b)
            {
                const double y = split[b][1].run (split[b][0].run (x));
                const float pw = (float) (y * y);
                follow[b] += (pw - follow[b]) * (pw > follow[b] ? att : rel);
                const float v = s.curveAt (Movement::low + b, now);
                const float want = g.volLane ? (v <= 0.001f ? 0.0f : s.move.top * std::pow (10.0f, (v * 60.0f - 60.0f) / 20.0f)) : s.move.top * 0.25f;
                const float have = std::sqrt (follow[b]);
                const float to = std::min (24.0f, want / std::max (have, 0.004f));
                gain[b] += (to - gain[b]) * glide;
                sum += y * gain[b];
            }
            ++ctl;
            const double drive = 1.0 + 3.0 * std::min (1.0f, s.curveAt (Movement::grit, now) * 2.5f);
            const double mid = std::tanh (sum * drive) / drive;
            const int back = std::min (kWide - 1, (int) (0.0075 * sr));
            wide[(size_t) widePos] = (float) mid;
            const float side = wide[(size_t) ((widePos - back + kWide) % kWide)] * s.curveAt (Movement::width, now) * 0.7f;
            widePos = (widePos + 1) % kWide;
            const float fade = std::min (1.0f, std::min (now / 0.002f, (s.length - now) / 0.01f));
            L = ((float) mid + side) * fade;
            R = ((float) mid - side) * fade;
            return true;
        }
    };

    // the whole ghost, for dragging out
    inline void renderGhost (const Score& s, const GhostSettings& g, const float* body, int bodyLen, double sr, std::vector<float>& L, std::vector<float>& R)
    {
        L.clear(); R.clear();
        auto gh = std::make_unique<Ghost>();
        gh->prepare (sr);
        gh->start();
        const size_t most = (size_t) (sr * 40.0);
        float l, r;
        while (L.size() < most && gh->next (s, g, body, bodyLen, l, r)) { L.push_back (std::max (-1.0f, std::min (1.0f, l))); R.push_back (std::max (-1.0f, std::min (1.0f, r))); }
    }

    //==========================================================================
    // The score as MIDI. Notes: pitch bend (range 12) and CC11 volume. Chords: notes. Drums: GM kick, snare, closed hat.
    // Effect: one held C with its movement: pitch bend (range 24), CC11 level, CC74 brightness, CC20/21/22 low/mid/high,
    // CC1 grit, CC23 width.
    inline std::vector<uint8_t> toMidi (const Score& s, const GhostSettings& g, float bpm)
    {
        MidiFile f;
        f.bpm = bpm > 20.0f && bpm < 400.0f ? bpm : 120.0;
        const int up = (int) std::lround (g.transpose);
        if (s.read == rEffect)
        {
            if (s.move.size() < 2) return f.bytes();
            f.bendRange (0.0, 24);
            float top = -200.0f;
            for (float v : s.move.c[Movement::level]) top = std::max (top, v);
            f.note (0.005, s.length, 48 + up, 100);
            for (int i = 0; i < s.move.size(); ++i)
            {
                const double t = i * (double) kMoveHop / kAsr;
                auto v = [&s, i] (int c) { return s.move.c[(size_t) c][(size_t) i]; };
                if (g.bendLane) f.bend (t, std::max (-24.0f, std::min (24.0f, v (Movement::bend))), 24);
                if (g.volLane) f.cc (t, 11, (int) std::lround (127.0f * std::max (0.0f, (v (Movement::level) - top + 48.0f) / 48.0f)));
                f.cc (t, 74, (int) std::lround (127.0f * std::max (0.0f, std::log2 (std::max (30.0f, v (Movement::bright)) / 30.0f) / std::log2 (400.0f))));
                f.cc (t, 20, (int) std::lround (127.0f * v (Movement::low)));
                f.cc (t, 21, (int) std::lround (127.0f * v (Movement::mid)));
                f.cc (t, 22, (int) std::lround (127.0f * v (Movement::high)));
                f.cc (t, 1, (int) std::lround (127.0f * std::min (1.0f, v (Movement::grit) / 0.4f)));
                f.cc (t, 23, (int) std::lround (127.0f * v (Movement::width)));
            }
            return f.bytes();
        }
        if (s.read == rDrums)
        {
            static const int key[3] = { 36, 38, 42 };
            for (const auto& d : s.drums) f.note (d.start, d.start + 0.1, key[std::max (0, std::min (2, d.midi))], d.vel, 9);
            return f.bytes();
        }
        const bool lanes = s.read == rNotes;
        if (lanes && g.bendLane && ! s.bend.empty()) f.bendRange (0.0, 12);
        for (const auto& n : s.played)
        {
            f.note (n.start, n.end, n.midi + up, n.vel);
            if (! lanes) continue;
            int lastB = 100000, lastV = -1;
            for (double t = n.start; t < n.end; t += 2.0 * kHop / kAsr)
            {
                const float heard = n.src + (float) (t - n.start);
                if (g.bendLane && ! s.bend.empty()) { const int b = (int) std::lround (s.laneAt (s.bend, heard) * 100.0f); if (b != lastB) { f.bend (t, b / 100.0, 12); lastB = b; } }
                if (g.volLane && ! s.vol.empty()) { const int v = (int) std::lround (127.0f * s.laneAt (s.vol, heard)); if (v != lastV) { f.cc (t, 11, v); lastV = v; } }
            }
        }
        return f.bytes();
    }
}
