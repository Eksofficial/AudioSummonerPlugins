// Offline test for the Sporedom simulation (plain C++, no JUCE).
//   g++ -std=c++17 -O2 -Wall -Wextra -I plugins/cantrips/Sporedom/Source plugins/cantrips/Sporedom/tests/sporedom_sim_test.cpp -o sporedom_sim_test && ./sporedom_sim_test
// Checks: growth takes about an hour of audio, progress only while audio plays, pause (no steps) freezes everything,
// determinism, save/load round trip and hostile saves, 12 h stability (bounded values, no deadlock), storms damage
// and are repaired, seasons, relationships, speed settings, CPU.

#include "SporedomSim.h"
#include <chrono>
#include <cstdio>
#include <string>

using namespace spd;

static void run (Sim& sim, double seconds, const In& in, double activeFraction = 1.0)
{
    const long n = (long) std::lround (seconds / kDt);
    long acc = 0; double budget = 0.0;
    for (long i = 0; i < n; ++i)
    {
        budget += activeFraction;                  // audio that does not count (silence) never reaches step()
        if (budget >= 1.0) { budget -= 1.0; sim.step (in); ++acc; }
    }
    (void) acc;
}
static int builtCount (const Sim& sim) { View v; sim.fillView (v); return v.built; }
static bool allFinite (const State& s)
{
    auto f = [] (double x) { return std::isfinite (x); };
    if (! f (s.time) || ! f (s.P) || ! f (s.food) || ! f (s.goods)) return false;
    for (auto& t : s.things) if (! f (t.progress) || ! f (t.damage) || ! f (t.staff) || t.progress < 0 || t.progress > 1 || t.damage < 0 || t.damage > 1) return false;
    for (auto& v : s.v) if (v.alive && (! f (v.x) || ! f (v.mood) || v.mood < -1 || v.mood > 1 || v.x < 0 || v.x > 448 || v.hunger < 0 || v.hunger > 1)) return false;
    for (auto& o : s.out.v) if (! f (o) || o < -1 || o > 1) return false;
    return true;
}

int main()
{
    int fails = 0;
    auto check = [&] (bool ok, const std::string& w) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", w.c_str()); if (! ok) ++fails; };
    In in; in.growth = 1.0; in.seasonLen = 480.0; in.peak = 0.0f;

    // 1. the timeline of an hour of continuous audio
    {
        Sim sim; sim.reset (7u);
        std::printf ("      min   P     built/total  pop  mood   food  friends rivals\n");
        double reached = -1; int atFive = 0;
        for (int m = 5; m <= 90; m += 5)
        {
            run (sim, 300.0, in);
            View v; sim.fillView (v);
            std::printf ("      %3d  %.2f   %2d/%d        %2d  %+.2f  %.2f    %2d     %2d\n", m, v.P, v.built, v.total, v.pop, v.mood, v.food, v.friends, v.rivals);
            if (m == 5) atFive = v.built;
            if (reached < 0 && v.built == v.total) reached = m;
        }
        check (reached > 0 && reached >= 50 && reached <= 75, "the full village stands after about an hour of audio (" + std::to_string ((int) reached) + " min)");
        check (atFive >= 4, "something is already built after 5 minutes (" + std::to_string (atFive) + ")");
        View v; sim.fillView (v);
        check (v.pop >= 18, "the population has grown to " + std::to_string (v.pop));
        check (v.friends >= 4 && v.rivals >= 1, "friendships (" + std::to_string (v.friends) + ") and rivalries (" + std::to_string (v.rivals) + ") have formed");
    }
    // 2. only audio moves it: an hour of no audio changes nothing; half the audio gives half the progress
    {
        Sim a; a.reset (3u); run (a, 600.0, in); const std::string before = a.save();
        run (a, 3600.0, in, 0.0);
        check (a.save() == before, "an hour with no audio leaves the village exactly as it was");
        Sim h; h.reset (3u); run (h, 1800.0, in, 0.5);
        Sim f; f.reset (3u); run (f, 900.0, in, 1.0);
        check (h.save() == f.save(), "half the audio gives the same village as all of it for half as long");
    }
    // 3. determinism, save / load, hostile saves
    {
        Sim a, b; a.reset (11u); b.reset (11u);
        run (a, 1200.0, in); run (b, 1200.0, in);
        check (a.save() == b.save(), "the same seed and audio give the same village");
        Sim c; check (c.load (a.save()), "a saved village loads");
        run (a, 1200.0, in); run (c, 1200.0, in);
        check (a.save() == c.save(), "a restored village continues identically");
        const std::string good = a.save();
        Sim d; d.reset (2u);
        check (! d.load ("") && ! d.load ("spd2:abc") && ! d.load (good.substr (0, good.size() - 2)), "short, empty or truncated saves are refused");
        std::string bad = good; bad[10] = 'z';
        check (! d.load (bad), "a save with a non-hex character is refused");
        State st = a.state(); st.P = std::nanf (""); st.food = 1e30f; st.v[0].x = 1e30f; st.v[1].mood = 9.0f;
        Sim e; std::string raw = Sim::encode (st);
        if (e.load (raw)) { run (e, 600.0, in); check (allFinite (e.state()), "a hostile save (NaN, huge values) cannot break the village"); }
        else check (true, "a hostile save (NaN) is refused");
        st.P = 0.5f; st.food = 1e30f; st.v[0].x = 1e30f; st.v[1].mood = 9.0f; st.v[2].work = 100; st.v[3].home = -5; st.season = 77;
        raw = Sim::encode (st);
        Sim g; check (g.load (raw), "a save with out-of-range values loads (sanitised)");
        run (g, 3600.0, in); check (allFinite (g.state()), "and the village keeps running within bounds");
    }
    // 4. twelve hours of mixed audio, storms and silences
    {
        Sim sim; sim.reset (5u); bool ok = true; int minBuilt = 0, prevBuilt = 0; double moodSum = 0; long n = 0; int staffed = 0, workplaces = 0;
        uint32_t rs = 99; auto r = [&] { rs = rs * 1664525u + 1013904223u; return (rs >> 8) / 16777216.0; };
        In m = in; m.seasonLen = 120.0;
        const auto t0 = std::chrono::steady_clock::now();
        for (long i = 0; i < 12 * 36000L; ++i)
        {
            if (i % 600 == 0) { m.peak = r() < 0.15 ? 1.0f : 0.2f; m.lean = (float) (r() - 0.5) * 0.4f; m.growth = 0.5 + r() * 2.0; }
            if (r() < 0.2) continue;                 // 20% silence
            sim.step (m);
            if (i % 3000 == 0)
            {
                ok &= allFinite (sim.state()); View v; sim.fillView (v); moodSum += v.mood; ++n;
                if (v.built < prevBuilt) minBuilt = -1;
                prevBuilt = v.built;
                for (int k = 0; k < kNumSlots; ++k) if (jobFor (kSlots[k].kind) != jIdle && v.progress[k] >= 1.0f) { ++workplaces; if (sim.state().things[k].staff > 0.3f) ++staffed; }
            }
        }
        const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
        View v; sim.fillView (v);
        std::printf ("      12 h: pop %d, built %d/%d, mean mood %+.2f, staffed %d/%d workplace checks, cpu %.0f ms (%.4f%% of one core)\n", v.pop, v.built, v.total, moodSum / (double) n, staffed, workplaces, ms, 100.0 * ms / (12 * 3600 * 1000.0));
        check (ok, "12 hours of mixed audio: every value stays finite and in range");
        check (minBuilt == 0, "nothing built is ever lost (storms damage, builders repair)");
        check (moodSum / (double) n > -0.1, "the village is not miserable on average");
        check (workplaces > 0 && staffed * 100 >= workplaces * 40, "most workplaces have someone working");
    }
    // 5. storm damage and repair
    {
        Sim sim; sim.reset (9u); run (sim, 2400.0, in);
        In s = in; s.peak = 1.0f; run (sim, 30.0, s);
        double maxDamage = 0; for (int i = 0; i < kNumSlots; ++i) maxDamage = std::fmax (maxDamage, sim.state().things[i].damage);
        const int b = builtCount (sim);
        check (maxDamage > 0.3, "loud peaks bring a storm that damages a building (" + std::to_string (maxDamage) + ")");
        run (sim, 300.0, in);
        double after = 0; for (int i = 0; i < kNumSlots; ++i) after = std::fmax (after, sim.state().things[i].damage);
        check (after < 0.1 && builtCount (sim) >= b, "and the builders repair it within five minutes (" + std::to_string (after) + ")");
    }
    // 6. seasons and the festival
    {
        Sim sim; sim.reset (4u); In s = in; s.seasonLen = 100.0; int seen[4] = {}; int changes = 0, last = 0; bool fest = false;
        for (long i = 0; i < 40000; ++i) { sim.step (s); View v; sim.fillView (v); seen[v.season]++; if (v.season != last) { ++changes; last = v.season; } if (v.festival > 0.5f) fest = true; }
        check (changes == 39 && seen[0] > 0 && seen[1] > 0 && seen[2] > 0 && seen[3] > 0, "the seasons turn on time (" + std::to_string (changes) + " changes in 4000 s of 100 s seasons)");
        check (fest, "an autumn festival happens once the market runs");
    }
    // 7. speed settings
    {
        Sim slow, fast; slow.reset (6u); fast.reset (6u); In a = in, b = in; a.growth = 0.25; b.growth = 4.0;
        run (slow, 3600.0, a); run (fast, 900.0, b);
        View vs, vf; slow.fillView (vs); fast.fillView (vf);
        std::printf ("      Growth 25%% for an hour: P %.2f; 400%% for 15 min: P %.2f\n", vs.P, vf.P);
        check (std::fabs (vs.P - 0.25) < 0.08 && vf.P > 0.9, "Growth 25% / 400% scale the pace");
    }
    std::printf ("%d failure(s)\n", fails);
    return fails ? 1 : 0;
}
