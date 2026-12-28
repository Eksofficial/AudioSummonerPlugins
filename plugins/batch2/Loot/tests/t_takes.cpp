// Loot 3.2.0: takes you can tell apart, and old seeds that play exactly as before. Synthetic: it cannot say how a take sounds.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch2/Loot/Source plugins/batch2/Loot/tests/t_takes.cpp
#include "LootDsp.h"
#include <cstdio>
#include <memory>
#include <set>
using namespace lot;
static int fails = 0;
static void check (bool ok, const char* w, double v) { std::printf ("%s %s (%.6g)\n", ok ? "ok  " : "FAIL", w, v); if (! ok) ++fails; }
struct Eng
{
    std::unique_ptr<Dsp> d = std::make_unique<Dsp>(); double sr; float p[kNumParams];
    Eng (double r, int kind, int rarity, unsigned seed) : sr (r)
    {
        for (int i = 0; i < kNumParams; ++i) p[i] = kParams[i].def;
        p[pDry] = 0; p[pKind] = (float) kind; p[pRarity] = (float) rarity;
        d->prepare (sr); d->setOutput (sk::OutMode::stereo, 0.0); d->regenerate (seed); d->setParams (p);
    }
    std::vector<double> run (double secs, double in = 0.0) { std::vector<double> o; double b[8]; for (int i = 0; i < (int) (secs * sr); ++i) { d->process (in, in, b); o.push_back (b[0]); } return o; }
    std::vector<double> play (double secs) { d->command (cmdPlay); return run (secs); }
    take::Take now() const { Dsp::View v; d->fillView (v); return v.take; }
};
static double sum (const std::vector<double>& x) { double s = 0; for (double v : x) s += std::abs (v); return s; }
constexpr unsigned kOld = 20240917u;

int main()
{
    {   // an old seed: what 3.1.1 played (the numbers were printed by the 3.1.1 engine: seed 20240917, the sum of the left channel's size over 1.2 s)
        const double was[8] = { 897.401901818, 1430.82084417, 2505.73009759, 1878.15859134, 5410.578148, 6525.79652381, 704.147035373, 951.455640349 }; double worst = 0;
        for (int k = 0; k < 8; ++k) worst = std::max (worst, std::abs (sum (Eng (48000, k, k % 6, kOld).play (1.2)) / was[k] - 1));
        check (worst < 1e-6, "old seeds play as in 3.1.1: largest difference", worst);
    }
    {   // eight melodies for every Kind and Rarity, the same last note, and each Kind's own rules
        int same = 0, ends = 0, rules = 0, times = 0;
        for (int k = 0; k < 8; ++k) for (int r = 0; r < 5; ++r)
        {
            std::array<float, 12> base {}; bool chord; const int n = Dsp::pattern (k, r, base, chord);
            std::set<std::vector<float>> all;
            for (int m = 0; m < take::kMelodies; ++m)
            {
                auto x = base; take::melody (k, m, n, x);
                const std::vector<float> v (x.begin(), x.begin() + n); same += ! all.insert (v).second; ends += n > 1 && v.back() != base[(size_t) (n - 1)];
                if (n > 1 && (k == 2 || k == 3 || k == 4)) rules += v.front() > v.back();      // these climb
                if (n > 1 && k == 7) rules += v.front() < v.back();                              // Error falls
                if (k == 5) for (int i = 1; i < n; ++i) rules += v[(size_t) i] == v[(size_t) i - 1];   // Heal never knocks
            }
            for (int y = 0; y < take::kRhythms; ++y) for (int i = 1; i < n; ++i)
                times += take::when (y, i, n, 0.07) - take::when (y, i - 1, n, 0.07) < 0.25 || (n > 2 && i == n - 1 && take::when (y, i, n, 0.07) != i);
        }
        check (same == 0, "melodies that are the same as another", same);
        check (ends == 0, "melodies that end on another note", ends);
        check (rules == 0, "melodies that break their Kind's rule", rules);
        check (times == 0, "notes too close together, or a last note out of place", times);
    }
    {   // 8 TAKES: eight melodies, the first is PLAY's; ANOTHER TAKE avoids what it is told to
        int bad = 0, first = 0, again = 0, marks = 0; sk::Rng r; r.seed (3);
        for (int i = 0; i < 400; ++i)
        {
            const unsigned s = (i & 1) ? (r.next() | take::kNew) : ((r.next() & 0x7fffffffu) | 1u);
            const auto e = take::eight (s); unsigned m = 0; for (auto x : e) m |= 1u << take::of (x).melody;
            bad += m != 0xffu; first += e[0] != s; for (int k = 1; k < 8; ++k) marks += ! take::isNew (e[(size_t) k]);
            const unsigned avoid = r.next() & 0xffu; const auto t = take::of (take::next (r.next(), avoid, take::of (s)));
            again += avoid != 0xffu && (avoid >> t.melody & 1u); again += take::isNew (s) && t.colour == take::of (s).colour;
        }
        check (bad == 0, "sets of eight with a melody twice (of 400)", bad); check (first == 0, "sets whose first is not PLAY's take", first);
        check (marks == 0, "takes in a set that are not new ones", marks); check (again == 0, "next takes that repeat a melody or a colour", again);
    }
    for (double sr : { 48000.0, 96000.0 })
    {   // PLAY gives a new take again (to rounding, as it always has), and nothing breaks
        int diff = 0, bad = 0;
        for (int i = 0; i < 16; ++i)
        {
            const unsigned s = take::eight (kOld + 2u * (unsigned) i)[(size_t) (1 + i % 7)];
            Eng a (sr, i % 8, i % 6, s); const auto x = a.play (0.8); a.run (14.0); const auto y = a.play (0.8), z = Eng (sr, i % 8, i % 6, s).play (0.8);
            double e = 0; for (size_t j = 0; j < x.size(); ++j) e = std::max ({ e, std::abs (x[j] - y[j]), std::abs (x[j] - z[j]) });
            diff += e > 1e-9; for (double v : x) bad += ! std::isfinite (v) || std::abs (v) > 0.9;
        }
        check (diff == 0, "new takes that do not repeat (of 16)", diff); check (bad == 0, "samples over the ceiling or not finite", bad);
    }
    {   // ANOTHER TAKE never plays the old take, whichever of the seed and the command comes first
        const unsigned s = take::eight (kOld)[3]; const auto want = Eng (48000, 1, 3, s).play (0.6);
        Eng a (48000, 1, 3, kOld); a.run (0.1); a.d->regenerate (s); a.d->command (cmdPlayTake); check (a.run (0.6) == want, "seed first: the new take", 1);
        Eng b (48000, 1, 3, kOld); b.run (0.1); b.d->command (cmdPlayTake); const auto wait = b.run (0.01); b.d->regenerate (s); const auto got = b.run (0.6);
        check (sum (wait) == 0 && got == want, "command first: it waits for the seed", sum (wait));
    }
    {   // Input Hits: with a new take, no two hits in a row have the same melody; with an old seed nothing is new
        for (unsigned s : { take::eight (kOld)[2], kOld })
        {
            Eng e (48000, 0, 3, s); e.p[pTrigger] = 1; e.d->setParams (e.p); int rep = 0, fresh = 0, last = -1; double b[8]; int hits = 0;
            for (int h = 0; h < 40; ++h)
            {
                for (int i = 0; i < 24000; ++i) { const double x = i < 200 ? 0.7 * std::sin (i * 0.3) : 0.0; e.d->process (x, x, b); }
                Dsp::View v; e.d->fillView (v); hits = v.playCount; rep += v.take.melody == last; fresh += v.take.isNew; last = v.take.melody;
            }
            if (take::isNew (s)) check (hits == 40 && rep == 0 && fresh == 40, "Input Hits: the same melody twice running", rep); else check (hits == 40 && fresh == 0, "Input Hits on an old seed: new takes", fresh);
        }
    }
    std::printf ("%d failed\n", fails); return fails ? 1 : 0;
}
