// The LFO and the Follower, and that every preset is one line of effects.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Conflagration/Source plugins/alternative/Conflagration/tests/t_motion.cpp
#include "ConflagrationDsp.h"
#include "ConflagrationChain.h"
#include <cstdio>
using namespace cfl;
static int fails = 0;
static void check (bool ok, const std::string& w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w.c_str()); if (! ok) ++fails; }

int main()
{
    // the fire over a few seconds at 120 bpm, 4/4
    auto run = [] (int mode, int rate, int shape, float fire, float reach, auto level, bool playing, float strike = 0.0f)
    {
        Dsp d; d.prepare (48000.0); float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
        v[pMode] = (float) mode; v[pRate] = (float) rate; v[pShape] = (float) shape; v[pFire] = fire; v[pReach] = reach; v[pStrike] = strike;
        std::vector<float> out; double o[8];
        for (int n = 0; n < 48000 * 4; ++n)
        {
            if (n % 256 == 0) { d.setParams (v); d.setMeter (std::floor (n / 96000.0) * 4.0, 4.0); d.setTransport (120.0, n / 24000.0, playing); }
            const double x = level (n / 48000.0) * std::sin (0.05 * n); d.process (x, x, o); out.push_back (d.graph().fire());
        }
        return out;
    };
    auto quiet = [] (double) { return 0.0; };
    auto near = [] (float a, double b) { return std::abs (a - b) < 0.03; };
    { auto f = run (Motion::lfo, 3, 0, 0.0f, 100.0f, quiet, true); check (near (f[100], 0.0) && near (f[48000], 1.0) && near (f[96000 - 100], 0.0), "LFO: a bar's sine, on the bar"); }
    { auto f = run (Motion::lfo, 5, 4, 20.0f, 80.0f, quiet, true); check (near (f[6000], 0.8) && near (f[18000], 0.2), "LFO: a quarter's square between the dial and Reach"); }
    { auto f = run (Motion::lfo, 3, 2, 100.0f, 0.0f, quiet, false); check (near (f[24000], 0.75), "LFO: runs while the host is stopped, and turns round under the dial"); }
    { auto f = run (Motion::follower, 3, 0, 0.0f, 100.0f, [] (double t) { return t < 1.0 ? 0.0 : t < 2.0 ? 0.5 : 0.0; }, true);
      check (near (f[24000], 0.0) && near (f[72000], 1.0) && near (f[180000], 0.0), "Follower: up with the sound, down after it"); }
    { auto f = run (Motion::macro, 3, 0, 30.0f, 100.0f, quiet, true, 1.0f); check (near (f[150000], 0.3), "Macro: the dial alone, whatever Strike does"); }
    { auto f = run (Motion::lfo, 3, 0, 0.0f, 100.0f, quiet, true, 1.0f); check (near (f[96000 - 100], 0.0), "LFO: Strike does nothing"); }
    {
        int bad = 0;
        for (int s = 0; s < (int) starters().size(); ++s) { Graph g; g.prepare (48000.0); const bool ok = loadStarter (g, s); if (! ok || ! chain::read (g).serial) { ++bad; std::printf ("     not a line: %s\n", starters()[(size_t) s].name); } }
        check (bad == 0, "every preset is one line of effects (" + std::to_string ((int) starters().size()) + ")");
    }
    std::printf ("%d failed\n", fails); return fails;
}
