// Room Level (Masonry 1.28), and how a linked Masonry tells Hollow of it (SkRoomLevel.h). No JUCE. Synthetic: levels, not how a room sounds.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/standalones/Masonry/Source plugins/standalones/Masonry/tests/level_test.cpp -o /tmp/level && /tmp/level
#include "MasonryDsp.h"
#include "SkRoomLevel.h"
#include "SkRoomPresets.h"
#include <cstdio>
#include <functional>
#include <random>
using namespace masonry;
using Buf = std::vector<std::vector<float>>;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }

static Buf run (Params p, const std::vector<float>& x, std::function<void (Params&, int)> each = nullptr, double sr = 48000)
{
    Engine e; e.setParams (p); e.prepare (sr, 512);
    Buf o (8, std::vector<float> (x.size()));
    for (size_t i = 0; i < x.size(); i += 512)
    {
        if (each) { each (p, (int) (i / 512)); e.setParams (p); }
        float* q[8]; for (int c = 0; c < 8; ++c) q[c] = o[(size_t) c].data() + i;
        e.process (x.data() + i, x.data() + i, q, (int) std::min<size_t> (512, x.size() - i));
    }
    return o;
}
static double worst (const Buf& a, const Buf& b, float g)   // the largest difference between a x g and b, against the largest sample of a
{
    double d = 0, m = 1e-9;
    for (size_t c = 0; c < 8; ++c) for (size_t i = 0; i < a[c].size(); ++i) { d = std::max (d, (double) std::abs (a[c][i] * g - b[c][i])); m = std::max (m, (double) std::abs (a[c][i])); }
    return d / m;
}

int main()
{
    std::mt19937 r (3); std::uniform_real_distribution<float> u (-0.3f, 0.3f);
    std::vector<float> x (48000 + 512 - 48000 % 512); for (auto& v : x) v = u (r);
    const float g = sk::room::kLowerGain;

    double all = 0;
    for (const auto& rp : sk::room::roomPresets())
    {
        Params p; sk::room::setPresetRoom (p, rp); p.character = 1; p.exaggerate = 0.5f; p.bassModes = 1; p.lfeSend = 0.5f; p.moveMode = MoveOrbit;
        auto q = p; q.roomLevel = g;
        all = std::max (all, worst (run (p, x), run (q, x), g));
    }
    std::printf ("  worst difference from a plain -10 dB: %.1e of full\n", all);
    check (all < 2e-3, "every room, moving, with Bass Modes, Exaggerate and the LFE: exactly 10 dB quieter");

    Params s; s.mode = ModeSlapback; s.slap2On = 1; auto s2 = s; s2.roomLevel = g;
    check (worst (run (s, x), run (s2, x), 1.0f) == 0.0, "Slapback is untouched, bit for bit");

    // switched while a tone plays: no step (the largest jump between two samples stays near that of the tone)
    std::vector<float> t (48000 - 48000 % 512); for (size_t i = 0; i < t.size(); ++i) t[i] = 0.3f * std::sin (0.02f * (float) i);
    auto jump = [&] (std::function<void (Params&, int)> f) { Params p; p.bassModes = 1; const auto o = run (p, t, f); float m = 0; for (auto& c : o) for (size_t i = 24000; i < c.size(); ++i) m = std::max (m, std::abs (c[i] - 2 * c[i - 1] + c[i - 2])); return m; };
    const float still = jump (nullptr), sw = jump ([&] (Params& p, int b) { p.roomLevel = (b / 8) % 2 ? g : 1.0f; });
    std::printf ("  bend of the wave: still %.5f, switching %.5f\n", still, sw);
    check (sw < 0.01f, "switching it does not click");

    // the word in the shared room
    using namespace sk::room;
    const int64_t s0 = 5000000000LL, sec = 1000000;
    check (levelSaid (0, s0) == -1, "a file from before says nothing");
    check (levelSaid (levelWord (s0, 1), s0 + sec) == 1 && levelSaid (levelWord (s0, 0), s0 + sec) == 0, "both levels are heard");
    check (levelSaid (levelWord (s0, 1), s0 + 4 * sec) == -1 && levelSaid (levelWord (s0, 1), s0 - 100 * sec) == -1, "a Masonry that left, or a file from before a reboot, is not");
    std::atomic<int32_t> w { 0 }; LevelTeller a, b;
    a.tell (w, 1, 0, s0); b.tell (w, 1, 1, s0 + sec / 10);
    int changes = 0, last = levelSaid (w.load(), s0 + sec / 10);
    for (int i = 2; i < 100; ++i) { const auto n = s0 + i * sec / 10; a.tell (w, 1, 0, n); b.tell (w, 1, 1, n); const int l = levelSaid (w.load(), n); changes += l != last; last = l; }
    check (changes == 0 && last == 1, "two Masonries of different levels: the one that joined last is followed, without flutter");
    const auto n1 = s0 + 13 * sec; a.tell (w, 1, 0, n1); check (levelSaid (w.load(), n1) == 0, "when it goes, the other one is");
    a.tell (w, 1, 1, n1); check (levelSaid (w.load(), n1) == 1, "a change is heard at once");

    std::printf (fails ? "%d FAILED\n" : "ALL OK\n", fails);
    return fails;
}
