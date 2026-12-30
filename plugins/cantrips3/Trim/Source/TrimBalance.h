#pragma once

// Trim's Auto Balance: how far apart left and right are, and when that is sure enough to lock (0.6.0). Plain C++, no allocation.
//
// The level of each side is read in frames of 48 ms. A frame counts when both sides have sound, they are at most kApart dB apart (further is
// one side alone: a hard pan, a dead channel) and it is within kGateDb of the loudest frame kept (so the room between two words does not vote).
// The estimate is the middle of the left-minus-right differences of all counted frames: the lowest and the highest 30 % are left out, so a
// hit on one side cannot pull it. It is used from 0.2 s of sound on.
// It locks when it has heard 0.8 s of counted sound, the estimate has kept within 0.4 dB over the last 0.8 s of it, and its own expected error
// (from how much runs of 4, 8 and 16 frames disagree) is under 0.25 dB; that limit rises slowly to 0.8 dB, so a wide piece takes longer. At most 15 % of the frames
// (30 % after 3 s) may lie more than 4 dB from it: a phrase on the left and then one on the right does not lock on the first.
// Locked, it stays at that one amount until listenAgain(). A sound whose sides never agree never locks: the estimate goes on over the last 19 s.

#include <algorithm>
#include <atomic>
#include <cmath>

namespace trm
{
    class Balance
    {
    public:
        enum State { waiting = 0, oneSide, listening, moving, locked };   // moving: 8 s heard and still no agreement
        static constexpr double kFrameSec = 0.048, kApart = 24.0, kGateDb = 20.0, kGate = 1.0e-7;   // kGate: about -70 dBFS RMS
        static constexpr int kKeep = 400, kMinHeard = 17, kSettle = 17, kUseFrom = 4, kRun = 4, kMoving = 167, kSure = 63;   // 63 frames: 3 s
        static constexpr double kAgreeDb = 4.0;

        Balance() = default;
        Balance (const Balance& o) { *this = o; }
        Balance& operator= (const Balance& o)
        {
            std::copy (o.d, o.d + kKeep, d); std::copy (o.p, o.p + kKeep, p); std::copy (o.past, o.past + kSettle, past);
            n = o.n; at = o.at; pastN = o.pastN; est = o.est; prog = o.prog; isLocked = o.isLocked; quiet = o.quiet; lone = o.lone; long_ = o.long_;
            pub.store (o.pub.load()); staged.store (o.staged.load()); stagedMilli = o.stagedMilli;
            return *this;
        }

        // one frame: the mean power of each side
        void frame (double pl, double pr)
        {
            if (isLocked) return;
            const bool l = pl > kGate, r = pr > kGate;
            if (! l && ! r) { quiet = std::min (quiet + 1, 1000); return; }
            quiet = 0;
            const double x = l && r ? 10.0 * std::log10 (pl / pr) : 99.0;
            if (std::abs (x) > kApart) { lone = std::min (lone + 1, 1000); return; }
            lone = 0;
            d[at] = (float) x; p[at] = (float) (10.0 * std::log10 (std::max (pl, pr)));
            const float newest = p[at];
            at = (at + 1) % kKeep; n = std::min (n + 1, kKeep);
            work (newest);
        }

        void listenAgain()
        {
            n = at = pastN = 0; est = prog = 0.0; isLocked = long_ = false; quiet = 1000; lone = 0;
            pub.store (kNone);
        }
        void lockNow() { if (heard()) lockAt (est); }   // (nothing heard yet: it goes on listening and locks by itself)

        bool heard() const { return isLocked || n >= kUseFrom; }
        double value() const { return heard() ? est : 0.0; }        // left minus right, in dB
        bool lockedIn() const { return isLocked; }
        double progress() const { return isLocked ? 1.0 : prog; }   // towards the lock, 0 to 1, never backwards
        State state() const
        {
            if (isLocked) return locked;
            if (quiet > 10) return waiting;                         // about half a second without sound
            if (lone > 10) return oneSide;
            return long_ ? moving : listening;
        }

        // The locked amount, for the session: read and staged on the message thread, taken in on the audio thread. kNone: not locked.
        static constexpr int kNone = 1 << 30;
        int lockedMilliDb() const { return pub.load(); }
        bool stage (int milli) { if (staged.load (std::memory_order_acquire)) return false; stagedMilli = milli; staged.store (true, std::memory_order_release); return true; }
        bool takeStaged()
        {
            if (! staged.load (std::memory_order_acquire)) return false;
            const int m = stagedMilli; staged.store (false, std::memory_order_release);
            listenAgain();
            if (m != kNone) lockAt (std::clamp (m * 0.001, -kApart, kApart));
            return true;
        }
        bool worthKeeping() const { return isLocked || staged.load(); }

    private:
        void lockAt (double v) { est = v; isLocked = true; prog = 1.0; pub.store ((int) std::lround (v * 1000.0)); }

        void work (float newest)
        {
            const int first = n < kKeep ? 0 : at;                   // the oldest frame kept
            float top = -200.0f;
            for (int i = 0; i < n; ++i) top = std::max (top, p[i]);
            const float gate = top - (float) kGateDb;
            int m = 0;
            for (int i = 0; i < n; ++i) { const int k = (first + i) % kKeep; if (p[k] >= gate) { run[m] = d[k]; sorted[m++] = d[k]; } }
            std::sort (sorted, sorted + m);
            const int cut = (int) (0.3 * m);
            double s = 0.0;
            for (int i = cut; i < m - cut; ++i) s += sorted[i];
            est = s / (double) (m - 2 * cut);
            if (newest < gate) return;                              // a quiet frame brings the lock no closer

            past[pastN % kSettle] = est; ++pastN;
            if (pastN >= 2 * kSettle * 1000) pastN -= kSettle * 1000;
            // the expected error: how much runs of frames disagree, each frame held inside the part that is kept
            const float lo = sorted[cut], hi = sorted[m - 1 - cut];
            double err = -1.0;
            for (int len = kRun; len <= 4 * kRun; len *= 2)         // (longer runs see a slower back and forth)
            {
                double sum = 0.0; int runs = 0;
                for (int i = 0; i + len <= m; i += len)
                {
                    double a = 0.0;
                    for (int j = 0; j < len; ++j) a += std::clamp (run[i + j], lo, hi);
                    a = a / len - est; sum += a * a; ++runs;
                }
                if (runs >= 3) err = std::max (err, std::sqrt (sum / (runs - 1) / runs) / 0.4);
            }
            if (err < 0.0 || pastN < kSettle) { prog = std::max (prog, 0.5 * std::min (1.0, (double) m / kMinHeard)); return; }
            const double secs = m * kFrameSec, limit = std::min (0.8, 0.25 + 0.05 * std::max (0.0, secs - 1.0));
            const auto mm = std::minmax_element (past, past + kSettle);
            const double moved = *mm.second - *mm.first, still = std::max (0.4, limit);
            int off = 0; for (int i = 0; i < m; ++i) if (std::abs (sorted[i] - est) > kAgreeDb) ++off;   // (what the middle leaves out: a second voice on the other side)
            const bool agree = off <= (m < kSure ? 0.15 : 0.3) * m;
            if (m >= kMinHeard && err < limit && moved < still && agree) { lockAt (est); return; }
            prog = std::max (prog, 0.5 * std::min (1.0, (double) m / kMinHeard) + 0.45 * std::min (1.0, std::min (limit / std::max (1.0e-6, err), still / std::max (1.0e-6, moved))));
            if (m >= kMoving) long_ = true;
        }

        float d[kKeep] = {}, p[kKeep] = {}, run[kKeep] = {}, sorted[kKeep] = {};
        double past[kSettle] = {};
        int n = 0, at = 0, pastN = 0, quiet = 1000, lone = 0;
        double est = 0.0, prog = 0.0;
        bool isLocked = false, long_ = false;
        std::atomic<int> pub { kNone };
        std::atomic<bool> staged { false };
        int stagedMilli = kNone;
    };
}
