// Conflagration's ways to burn: at once, held, there and back, repeat.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Conflagration/Source plugins/alternative/Conflagration/tests/t_ways.cpp
#include "ConflagrationMatch.h"
#include <cstdio>
#include <string>
using cfl::Match;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }

// 120 bpm, 4/4, 1 bar burn: a bar is 2 s
struct Run
{
    Match m; double sr = 1000.0; long long n = 0;
    Run() { m.prepare (sr); m.setLength (0); m.setSwitch (false, true); }
    double to (double sec) { double p = m.place(); for (; n < (long long) (sec * sr + 0.5); ++n) { const double q = (double) n / sr * 2.0; p = m.tick (120.0, true, q, 4.0 * std::floor (q / 4.0), 4.0); } return p; }
};
static bool near (double a, double b) { return std::abs (a - b) < 0.01; }

int main()
{
    {   Run r; r.to (0.5); r.m.setSwitch (true, true); check (near (r.to (1.9), 0.0) && near (r.to (3.0), 0.5), "on the bar: it waits for the line"); }
    {   Run r; r.m.setWays (true, false, false, false); r.to (0.5); r.m.setSwitch (true, true); check (near (r.to (1.5), 0.5) && near (r.to (3.0), 0.0) && r.m.now() == Match::cold, "at once, then drops back"); }
    {   Run r; r.m.setWays (true, true, false, false); r.m.setSwitch (true, true); check (near (r.to (3.0), 1.0) && r.m.now() == Match::lit, "held: stands at the top");
        r.m.setSwitch (false, true); check (near (r.to (3.1), 0.0) && r.m.now() == Match::cold, "let go: cold"); }
    {   Run r; r.m.setWays (true, true, false, false); r.m.setSwitch (true, true); r.to (1.0); r.m.setSwitch (false, true); check (near (r.to (1.1), 0.0), "let go half way: cold at once"); }
    {   Run r; r.m.setWays (true, false, true, false); r.m.setSwitch (true, true); check (near (r.to (2.0), 1.0) && near (r.to (3.0), 0.5), "there and back");
        check (near (r.to (4.5), 0.0) && r.m.now() == Match::cold, "and it lands"); }
    {   Run r; r.m.setWays (true, false, false, true); r.m.setSwitch (true, true); check (near (r.to (3.0), 0.5) && near (r.to (7.0), 0.5), "repeat starts over");
        r.m.setWays (true, false, false, false); check (near (r.to (9.0), 0.0) && r.m.now() == Match::cold, "repeat off: the running burn is the last"); }
    {   Run r; r.m.setWays (true, false, true, true); r.m.setSwitch (true, true); check (near (r.to (5.0), 0.5) && near (r.to (6.0), 1.0) && near (r.to (7.0), 0.5), "there and back, again and again"); }
    {   Run r; r.m.setThen (Match::burnOut); r.m.setWays (true, false, false, false); r.m.setSwitch (true, true); r.to (5.0); check (r.m.now() == Match::burnt && r.m.gain() < 0.01, "burn out still goes silent"); }
    std::printf ("%d failed\n", fails); return fails;
}
