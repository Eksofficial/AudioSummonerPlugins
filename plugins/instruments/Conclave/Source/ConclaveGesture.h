#pragma once
// Conclave: the gesture. A sound played over a set time by the Play button, a key or the host's transport (docs/CONCLAVE.md, "Sound design").
//
// Audio thread, once per 32 samples, after the players:   n = g.block (state, playersOut, count, out);   out = the players' events and the gesture's own, in order of time, each with a slot
// (-1 = a plain note). A voice keeps its slot and asks, for the 32 samples that start at its own offset in this block:   pitch(), lanes(), gains().
// Nothing is counted by the voices: every answer comes from the slot and the clock, so voices may start, end or be stolen at will.
//
// Once: the note runs to the end whatever the key does. Loop: while the note is held it is struck again at each turn, on a slot of its own; the old note is released and rings on, its curves waiting at their end. Hold: waits at the end until released.
// Exact (once only): the voice's own 5 ms fade reaches 0 at the end, and gate() does the same to the whole output, unless another gesture or a plain key is still going: then the last one does it.
// While the gate is shut takeClear() says 1, and a block later 2: first the voices can be emptied, then the effects, so nothing old comes back with the next sound.
// Play always plays a gesture; `on` decides about keys and the transport. What is edited about length and ending while it runs counts from the next turn or the next start.
// Level: gain = y * y, averaged over 3 ms so that upright steps do not click. No allocation, no lock.
#include "ConclaveMod.h"
#include "ConclavePlay.h"
#include <array>
#include <atomic>
#include <vector>

namespace cnc
{
    class Gestures
    {
    public:
        enum { kSlots = 64, kEvents = 720 };                         // more slots than voices, so there is always one no voice reads
        struct Ev { Players::Out o; int slot = -1; bool cut = false, again = false, played = false; };   // played: started by Play or the host, not by a key   // cut: the note is already silent, its voice can go at once; again: a loop's next turn, which must not steal the last one

        void prepare (double rate) { sr = rate; fade = std::max (8, (int) std::lround (0.005 * sr)); tap = std::max (1, (int) std::lround (0.001 * sr)); reset(); }
        void reset() { for (auto& s : slot) s = Slot {}; now = next = 0; serial = 0; plain = 0; hostAsk = 0; gv = 1; shut = false; clean = true; allOne = true; gates.fill (1.0f); ask.store (0); shown.store (-1.0f); playing.store (false); }

        // any thread
        void play (bool start) { ask.store (start ? 1 : 2, std::memory_order_release); }   // a second play starts it again
        float progress() const { return shown.load (std::memory_order_relaxed); }           // 0..1 of the newest gesture, -1 = none
        bool running() const { return playing.load (std::memory_order_relaxed); }           // one that Play started

        // audio thread
        void host (bool starts, int pos) { hostAsk = starts ? 1 : 2; hostPos = std::max (0, std::min (kBlock - 1, pos)); }   // the transport started or stopped, at this sample of the block being gathered
        int takeClear() { if (! shut || clean) return 0; if (! half) { half = true; return 1; } clean = true; return 2; }   // first thing in a block
        int block (const State& st, const Players::Out* in, int nIn, Ev* out, const Gesture* stand = nullptr)   // stand: what starts and ends notes instead of the sound's own gesture (a flight without one)
        {
            now = next; next += kBlock; const Gesture& g = stand != nullptr ? *stand : st.gesture; res = out; nOut = 0; int gateAt = 0;
            if (! g.on) for (auto& s : slot) if (s.live && s.from != byPlay) release (s, 0);
            int a = ask.exchange (0, std::memory_order_acquire), k = 0;
            for (;;)
            {
                int t = kBlock, what = 0; Slot* e = nullptr;       // at one sample: ends, the window, the host, the players
                for (auto& s : slot) if (s.live && s.mode != 2 && s.base + s.len - now < t) { t = (int) std::max<std::int64_t> (0, s.base + s.len - now); what = 1; e = &s; }
                if (a != 0 && 0 < t) { t = 0; what = 2; }
                if (hostAsk != 0 && hostPos < t) { t = hostPos; what = 3; }
                if (k < nIn && std::max (gateAt, in[k].offset) < t) { t = std::max (gateAt, in[k].offset); what = 4; }
                runGate (gateAt, t); gateAt = t; if (what == 0) break;
                if (what == 1) { if (e->mode == 1) turn (g, *e, t); else finish (*e, t); }
                else if (what == 2) { stopFrom (byPlay, t); if (a == 1) start (g, byPlay, button (g), t, false); a = 0; }
                else if (what == 3) { stopFrom (byHost, t); if (hostAsk == 1 && g.on && g.follow) start (g, byHost, button (g), t, false); hostAsk = 0; }
                else player (g, in[k++], t);
            }
            const Slot* n = nullptr; bool p = false; for (const auto& s : slot) if (s.live) { p = p || s.from == byPlay; if (n == nullptr || s.h > n->h) n = &s; }
            shown.store (n ? (float) place (*n, now) : -1.0f, std::memory_order_relaxed); playing.store (p, std::memory_order_relaxed); return nOut;
        }
        const float* gate() const { return allOne ? nullptr : gates.data(); }              // the whole output's gain for this block's 32 samples; nullptr = 1

        // for a voice; at = its first sample in this block, plus the samples already used of its 32
        float pitch (const State& st, int h, int at) { const auto* s = find (h); const auto& g = st.gesture; return s == nullptr || g.pitch.n <= 0 ? 0.0f : (2 * md::clip01 (md::curveAt (g.pitch, (float) place (*s, now + at))) - 1) * g.pitchRange; }
        void lanes (const State& st, int h, int at, float* four) { const auto* s = find (h); const float x = s ? (float) place (*s, now + at) : 0.0f; for (int i = 0; i < 4; ++i) { const auto& c = st.gesture.lane[(size_t) i]; four[i] = s && c.n > 0 ? md::clip01 (md::curveAt (c, x)) : 0.0f; } }
        void gains (const State& st, int h, int at, float* g32)
        {
            const auto* s = find (h); if (s == nullptr) { for (int i = 0; i < kBlock; ++i) g32[i] = h < 0 ? 1.0f : 0.0f; return; }
            const std::int64_t t = now + at; const float a = node (st, *s, t), b = node (st, *s, t + kBlock); for (int i = 0; i < kBlock; ++i) g32[i] = a + (b - a) * (float) i / kBlock;
            if (s->cut) { const std::int64_t end = s->base + s->len; if (t + kBlock > end - fade) for (int i = 0; i < kBlock; ++i) { const std::int64_t left = end - (t + i) - 1; if (left < fade) g32[i] *= left <= 0 ? 0.0f : 0.5f - 0.5f * std::cos (3.14159265f * (float) left / (float) fade); } }
        }
        int length (const Gesture& g) const { const float s = std::isfinite (g.seconds) ? g.seconds : 2.0f; return (int) std::lround (std::max (0.05f, std::min (60.0f, s)) * sr); }

    private:
        enum { byKey, byPlay, byHost };
        struct Slot { int h = -1, note = 0, ch = 1, mode = 0, from = byKey, len = 1; float vel = 1; std::int64_t base = 0, seen = -1; std::uint8_t mask = 255; bool live = false, key = false, cut = false; };

        Slot* find (int h) { if (h < 0) return nullptr; auto& s = slot[(size_t) (h % kSlots)]; if (s.h != h) return nullptr; s.seen = now; return &s; }
        double place (const Slot& s, std::int64_t t) const   // where on the curves, 0..1
        {
            const std::int64_t d = t - s.base; return d <= 0 ? 0.0 : d >= s.len ? 1.0 : (double) d / s.len;
        }
        float node (const State& st, const Slot& s, std::int64_t t) const
        {
            const auto& c = st.gesture.level; if (c.n <= 0) return 1; float x = 0; for (int i = 0; i < 4; ++i) { const float y = md::clip01 (md::curveAt (c, (float) place (s, t - i * tap))); x += y * y; } return 0.25f * x;
        }
        static Players::Out button (const Gesture& g) { return { 1, 1, std::max (0, std::min (127, (int) g.note)), 100.0f / 127, 0, 255, false, 0 }; }
        void emit (Players::Out o, int at, int h, bool cut = false, bool again = false, bool played = false) { if (nOut >= kEvents) return; o.offset = at; res[nOut++] = { o, h, cut, again, played }; }
        void end (Slot& s, int at, bool cut) { s.live = false; emit ({ 2, s.ch, s.note, 0, 0, s.mask, false, 0 }, at, s.h, cut); }
        void release (Slot& s, int at) { s.cut = false; end (s, at, false); }
        void finish (Slot& s, int at) { const bool cut = s.cut; end (s, at, cut); if (! cut || plain > 0) return; for (const auto& o : slot) if (o.live) return; shut = true; clean = half = false; gv = 0; }
        void turn (const Gesture& g, Slot& s, int at) { const Players::Out o { 1, s.ch, s.note, s.vel, 0, s.mask, false, 0 }; const int from = s.from; const bool key = s.key; s.key = false; release (s, at); start (g, from, o, at, key, true); }
        void stopFrom (int from, int at) { for (auto& s : slot) if (s.live && s.from == from) release (s, at); }
        void opens() { if (shut) { shut = false; if (clean) gv = 1; } clean = false; }   // emptied: at once, so the attack is whole; else the old tails come back over 5 ms
        void start (const Gesture& g, int from, Players::Out o, int at, bool key, bool again = false)
        {
            Slot* s = nullptr; for (auto& q : slot) if (now - q.seen > 4 * kBlock || q.seen < 0) if (s == nullptr || (q.live != s->live ? ! q.live : q.h < s->h)) s = &q;   // one no voice reads
            if (s == nullptr) { s = &slot[0]; for (auto& q : slot) if (q.h < s->h) s = &q; }
            if (s->live) release (*s, at);
            const int i = (int) (s - slot.data()); *s = Slot {}; serial = serial >= (1 << 24) ? 0 : serial + 1; s->h = serial * kSlots + i; s->note = o.note; s->ch = o.ch; s->mask = o.layerMask; s->from = from; s->key = key; s->vel = o.velocity;
            s->mode = std::max (0, std::min (2, (int) g.ends)); s->len = length (g); s->base = now + at; s->seen = now; s->cut = g.exact && s->mode == 0; s->live = true;
            opens(); o.slide = false; o.lengthSamples = s->mode != 2 ? (float) s->len : 0.0f; emit (o, at, s->h, false, again, from != byKey);
        }
        void player (const Gesture& g, const Players::Out& o, int at)
        {
            if (o.type == 1) { if (g.on && g.keys) start (g, byKey, o, at, true); else { ++plain; opens(); emit (o, at, -1); } return; }
            if (o.type == 2)
            {
                Slot* s = nullptr; for (auto& q : slot) if (q.key && q.note == o.note && q.ch == o.ch && (s == nullptr || q.h < s->h)) s = &q;
                if (s == nullptr) { plain = std::max (0, plain - 1); emit (o, at, -1); return; }
                s->key = false; if (s->live && s->mode != 0) release (*s, at); return;
            }
            if (o.type == 3) { for (auto& s : slot) { s.key = false; if (s.live) release (s, at); } plain = 0; }
            emit (o, at, -1);
        }
        void runGate (int from, int to)
        {
            if (from == 0) allOne = true;
            if (from >= to) return;
            std::int64_t end = -1; bool others = plain > 0; for (const auto& s : slot) if (s.live) { if (s.cut) end = std::max (end, s.base + s.len); else others = true; }
            for (int i = from; i < to; ++i)
            {
                const std::int64_t left = end - (now + i);
                if (shut) gv = 0; else if (! others && end >= 0 && left <= fade) gv *= (float) std::max<std::int64_t> (0, left - 1) / (float) std::max<std::int64_t> (1, left); else gv = std::min (1.0f, gv + 1.0f / (float) fade);
                gates[(size_t) i] = gv; allOne = allOne && gv == 1.0f;
            }
        }
        double sr = 48000; int fade = 240, tap = 48, serial = 0, plain = 0, hostAsk = 0, hostPos = 0, nOut = 0; std::int64_t now = 0, next = 0; float gv = 1; bool shut = false, clean = true, half = false, allOne = true; Ev* res = nullptr;
        std::array<Slot, kSlots> slot {}; std::array<float, kBlock> gates {}; std::atomic<int> ask { 0 }; std::atomic<float> shown { -1.0f }; std::atomic<bool> playing { false };
    };

    // A hand movement into a curve. Window thread: begin(), add (Gestures::progress(), y) as the mouse moves, then finish (curve).
    // Only the stretch that was moved over is replaced. When the gesture goes round, the first pass is kept.
    class GestureRecorder
    {
    public:
        void begin() { pts.clear(); pts.reserve (8192); done = false; }
        void add (float x, float y)
        {
            if (done || ! (x >= 0 && x <= 1) || ! std::isfinite (y)) return;
            if (! pts.empty() && x < pts.back().x) { done = true; return; }
            if (pts.size() >= 8000) { size_t k = 1; for (size_t i = 2; i < pts.size(); i += 2) pts[k++] = pts[i]; pts.resize (k); }
            y = md::clip01 (y); if (! pts.empty() && x == pts.back().x) pts.back().y = y; else pts.push_back ({ x, y, 0 });
        }
        bool finish (Curve<32>& c, float tolerance = 0.004f)
        {
            done = true; if (pts.empty()) return false; std::vector<CurvePt> all; const float x0 = pts.front().x, x1 = pts.back().x; auto old = [&] (float x) { return md::curveAt (c, x); };
            if (c.n > 0) for (int i = 0; i <= 256; ++i) { const float x = (float) i / 256; if (x < x0) all.push_back ({ x, old (x), 0 }); }
            else if (x0 > 0) all.push_back ({ 0, pts.front().y, 0 });
            all.insert (all.end(), pts.begin(), pts.end());
            if (c.n > 0) for (int i = 0; i <= 256; ++i) { const float x = (float) i / 256; if (x > x1) all.push_back ({ x, old (x), 0 }); } else if (x1 < 1) all.push_back ({ 1, pts.back().y, 0 });
            // the ends first, then each time the point that is farthest from the line, until all are near or 32 are used
            std::vector<size_t> use { 0 }; if (all.size() > 1) use.push_back (all.size() - 1);
            while (use.size() < 32)
            {
                float worst = tolerance; size_t at = 0, where = 0;
                for (size_t k = 0; k + 1 < use.size(); ++k) { const auto& a = all[use[k]]; const auto& b = all[use[k + 1]]; for (size_t i = use[k] + 1; i < use[k + 1]; ++i) { const float d = std::fabs (all[i].y - (a.y + (b.y - a.y) * (all[i].x - a.x) / std::max (1.0e-9f, b.x - a.x))); if (d > worst) { worst = d; at = i; where = k + 1; } } }
                if (at == 0) break;
                use.insert (use.begin() + (std::ptrdiff_t) where, at);
            }
            c = Curve<32> {}; c.n = (int) use.size(); for (size_t i = 0; i < use.size(); ++i) c.p[i] = all[use[i]]; return true;
        }
    private:
        std::vector<CurvePt> pts; bool done = true;
    };

    // Small changes for a variation set. amount 0..1; the same seed and amount always give the same; 0 changes nothing. At 1: time x 0.71 to 1.41, pitch +-2 semitones (within pitchRange),
    // points +-0.12 high and up to a third of the way to the next one. Points at 0 on the level curve stay at 0.
    struct GestureLocks { bool time = false, pitch = false, level = false, lanes = false; };
    inline void varyGesture (Gesture& g, std::uint32_t seed, float amount, GestureLocks keep = {})
    {
        const float a = md::clip01 (amount); if (a <= 0) return; auto r = [seed] (int part, int i) { return 2 * md::hash01 (seed, (std::uint32_t) part + 0x6e57u, (std::uint32_t) i) - 1; };
        auto bendIt = [&] (Curve<32>& c, int part, bool zeros)
        {
            const Curve<32> o = c; const int n = std::min (32, c.n);
            for (int i = 0; i < n; ++i)
            {
                auto& p = c.p[(size_t) i]; const auto& q = o.p[(size_t) i]; if (! (zeros && q.y <= 0)) p.y = md::clip01 (q.y + 0.12f * a * r (part, 3 * i));
                if (i > 0 && i + 1 < n) { const float m = r (part, 3 * i + 1); p.x = q.x + m * a * 0.33f * (m > 0 ? o.p[(size_t) i + 1].x - q.x : q.x - o.p[(size_t) i - 1].x); }
            }
        };
        if (! keep.time) g.seconds = std::min (60.0f, std::max (0.05f, g.seconds * std::pow (2.0f, 0.5f * a * r (1, 0))));
        if (! keep.pitch && g.pitchRange > 0)
        {
            bendIt (g.pitch, 2, false); if (g.pitch.n <= 0) { g.pitch.n = 1; g.pitch.p[0] = { 0, 0.5f, 0 }; }
            const float by = a * r (3, 0) / g.pitchRange; for (int i = 0; i < std::min (32, g.pitch.n); ++i) g.pitch.p[(size_t) i].y = md::clip01 (g.pitch.p[(size_t) i].y + by);
        }
        if (! keep.level) bendIt (g.level, 4, true);
        if (! keep.lanes) for (int l = 0; l < 4; ++l) bendIt (g.lane[(size_t) l], 5 + l, false);
    }
}
