// Reckoner Learn on a synthetic spectrum: a sound with a peak at 3 kHz and a hole at 250 Hz on a tilted shape.
#include "ReckonerLearn.h"
#include <cstdio>
using namespace rkn;
static int fails = 0;
static void check (bool c, const char* m) { std::printf ("%s %s\n", c ? "ok  " : "FAIL", m); if (! c) ++fails; }
int main()
{
    Learner L; std::array<float, Learner::N> cols {};
    for (int c = 0; c < Learner::N; ++c)
    {
        const double f = sk::SpecAnalyser::colHz (c), oct = std::log2 (f / 1000.0);
        double db = -30.0 - 3.0 * oct;                                                     // a tilt
        db += 9.0 * std::exp (-std::pow (std::log2 (f / 3000.0) / 0.45, 2.0));            // a peak at 3 kHz
        db -= 6.0 * std::exp (-std::pow (std::log2 (f / 250.0) / 0.35, 2.0));             // a hole at 250 Hz
        cols[(size_t) c] = (float) db;
    }
    check (! L.fit (false, 100.0f).ok, "nothing learned before it has listened");
    for (int i = 0; i < 40; ++i) L.feed (cols, 0.1f, 0.05);
    check (L.ready() && std::abs (L.heard() - 2.0) < 1e-6, "40 frames heard, 2 s");
    const Fit fx = L.fit (false, 100.0f), cp = L.fit (true, 100.0f);
    auto near = [&] (const Fit& f, double hz, double tol) { for (auto& n : f.node) if (n.used && std::abs (std::log2 (n.f / hz)) < tol) return n; return NodeFit {}; };
    const NodeFit pk = near (fx, 3000, 0.25), hole = near (fx, 250, 0.3);
    check (pk.used && pk.g < -5.0, "Fix: a cut on the 3 kHz peak");
    check (hole.used && hole.g > 3.0, "Fix: a lift in the 250 Hz hole");
    const NodeFit pk2 = near (cp, 3000, 0.25);
    check (pk2.used && pk2.g > 5.0, "Copy: a lift at 3 kHz (the sound's own character)");
    int big = 0; for (auto& n : fx.node) if (n.used && std::abs (n.g) > 3.5f) ++big;
    check (big == 2, "the two real faults get the big moves; the rest are small");
    const Fit half = L.fit (false, 50.0f);
    check (near (half, 3000, 0.25).g > pk.g * 0.7 && near (half, 3000, 0.25).g < pk.g * 0.3, "Amount 50 % moves half as far");
    check (fx.threshold < -6.0 && fx.ratio >= 1.6f, "the compressor is placed from the level");
    // MATCH: a flat sound is fitted to a reference with a 3 kHz presence peak and a 120 Hz hump: the fit boosts 3 kHz and 120 Hz and nothing else
    {
        std::array<float, Learner::N> ref {}, flat {};
        for (int c = 0; c < Learner::N; ++c)
        {
            const double f = sk::SpecAnalyser::colHz (c);
            flat[(size_t) c] = -30.0f;
            ref[(size_t) c] = (float) (-30.0 + 8.0 * std::exp (-std::pow (std::log2 (f / 3000.0) / 0.5, 2.0)) + 6.0 * std::exp (-std::pow (std::log2 (f / 120.0) / 0.5, 2.0)));
        }
        Learner R, S; for (int i = 0; i < 40; ++i) { R.feed (ref, 0.1f, 0.05); S.feed (flat, 0.1f, 0.05); }
        const Fit m = S.fitMatch (R, 100.0f);
        auto near2 = [&] (double hz, double tol) { NodeFit b {}; for (auto& n : m.node) if (n.used && std::abs (std::log2 (n.f / hz)) < tol && (! b.used || n.g > b.g)) b = n; return b; };
        const NodeFit a = near2 (3000, 0.3), b = near2 (120, 0.3);
        check (m.ok && a.used && a.g > 4.0, "Match: a lift at 3 kHz toward the reference");
        check (b.used && b.g > 3.0, "Match: a lift at 120 Hz toward the reference");
        int stray = 0; for (auto& n : m.node) if (n.used && std::abs (n.g) > 2.0f && std::abs (std::log2 (n.f / 3000.0)) > 0.4 && std::abs (std::log2 (n.f / 120.0)) > 0.4) ++stray;
        check (stray == 0, "Match: no moves where the two sounds already agree");
        const Fit same = R.fitMatch (R, 100.0f); int moved = 0; for (auto& n : same.node) if (n.used) ++moved;
        check (moved == 0, "Match: a sound against itself changes nothing");
    }
    std::printf("%d failed\n", fails); return fails ? 1 : 0;
}
