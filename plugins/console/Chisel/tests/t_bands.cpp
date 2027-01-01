// Chisel 1.31.0: the steeper cuts, Auto threshold, a node's own attack and release, and a node's own channel.
// g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/console/Chisel/Source plugins/console/Chisel/tests/t_bands.cpp
#include "ChiselDsp.h"
#include <cstdio>
#include <string>
#include <vector>
using namespace rkn;
static int fails = 0;
static void check (bool ok, const std::string& w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w.c_str()); if (! ok) ++fails; }
static const double SR = 48000.0, TAU = 6.283185307179586;

struct Rig
{
    Dsp d; float v[kNumParams]; long t = 0;
    Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; d.setParams (v); }
    void set (int p, float x) { v[p] = x; d.setParams (v); }
    // n samples of a sine at hz on L, and side x L on R: the output against the input over the last `over` samples, in dB (of the left)
    double run (double hz, double ampDb, int n, int over, double side = 1.0)
    {
        double ei = 0, eo = 0, out[8]; const double a = std::pow (10.0, ampDb / 20.0);
        for (int i = 0; i < n; ++i, ++t)
        {
            const double x = a * std::sin (TAU * hz * (double) t / SR);
            d.process (x, side * x, out);
            if (i >= n - over) { ei += x * x; eo += out[0] * out[0]; }
        }
        return 10.0 * std::log10 (std::max (1.0e-30, eo) / ei);
    }
    double gain (double hz, double side = 1.0) { return run (hz, -20.0, 48000, 24000, side); }
};

int main()
{
    static const char* const names[3] = { "12", "24", "48" };
    for (int s = 0; s < 3; ++s)
    {
        Rig r; r.set (pHPSlope, (float) s); r.set (pHP, 400.0f);
        const double at = r.gain (400.0), below = r.gain (100.0), pass = r.gain (4000.0), want = -24.0 * (1 << s);
        check (std::abs (at + 3.0) < 0.2 && std::abs (below - want) < 1.0 && std::abs (pass) < 0.1,
               std::string ("low cut ") + names[s] + " dB: -3 at the corner, " + std::to_string (below) + " dB two octaves under, flat above");
        Rig l; l.set (pLPSlope, (float) s); l.set (pLP, 2000.0f);
        const double lat = l.gain (2000.0), over = l.gain (8000.0), low = l.gain (100.0);
        check (std::abs (lat + 3.0) < 0.2 && over < want + 1.0 && std::abs (low) < 0.1, std::string ("high cut ") + names[s] + " dB: " + std::to_string (over) + " dB two octaves over");
        Rig q; q.set (pHPSlope, (float) s); q.set (pHP, 200.0f); q.set (pHPRes, 50.0f);
        const double peak = q.gain (200.0), drawn = Dsp::responseDb (q.v, 200.0, SR), far = q.gain (80.0), farDrawn = Dsp::responseDb (q.v, 80.0, SR);
        check (std::abs (peak - 12.5) < 0.5 && std::abs (peak - drawn) < 0.2 && std::abs (far - farDrawn) < 0.3,
               std::string (names[s]) + " dB with Resonance 50 rings " + std::to_string (peak) + " dB, and the drawn curve says the same");
    }
    {   // Auto: a quiet steady tone is left alone; the same tone getting louder is cut
        Rig r; r.set (pD (2), -100.0f); r.set (pDAuto (2), 1.0f);
        const double steady = r.run (1000.0, -44.0, 192000, 4800), burst = r.run (1000.0, -32.0, 9600, 2400);
        check (std::abs (steady) < 0.5 && burst < -8.0, "auto threshold: steady " + std::to_string (steady) + " dB, 12 dB louder " + std::to_string (burst) + " dB");
        Rig f; f.set (pD (2), -100.0f);
        check (std::abs (f.run (1000.0, -44.0, 48000, 4800)) < 0.1 && std::abs (f.run (1000.0, -32.0, 9600, 2400)) < 0.5, "with the set threshold at -30 neither is touched");
    }
    {   // a node's own attack and release; 0 follows the shared ones
        auto early = [] (float natk, float shared) { Rig r; r.set (pD (2), -100.0f); r.set (pDynAtk, shared); r.set (pNAtk (2), natk); r.run (1000.0, -60.0, 4800, 10); return r.run (1000.0, -6.0, 960, 480); };
        check (early (0, 8) == early (8, 8) && early (0, 1) < early (100, 1) - 3.0, "own attack: 100 ms is slower than 1 ms; 0 is the shared one");
        auto late = [] (float nrel, float shared) { Rig r; r.set (pD (2), -100.0f); r.set (pDynRel, shared); r.set (pNRel (2), nrel); r.run (1000.0, -6.0, 24000, 10); return r.run (1000.0, -50.0, 4800, 480); };
        check (std::abs (late (0, 120) - late (120, 120)) < 1.0e-9 && late (0, 20) > late (900, 20) + 3.0, "own release: 900 ms holds on longer than 20 ms; 0 is the shared one");
    }
    {   // a node's own channel
        const double mono = 1.0, sides = -1.0;
        auto at = [] (int eqMode, int ch, double side) { Rig r; r.set (pEqMode, (float) eqMode); r.set (pG (2), 9.0f); r.set (pCh (2), (float) ch); return r.gain (1000.0, side); };
        check (std::abs (at (0, 0, mono) - 9.0) < 0.3 && std::abs (at (0, 0, sides) - 9.0) < 0.3, "As EQ on a stereo EQ: middle and sides");
        check (std::abs (at (0, 2, mono) - 9.0) < 0.3 && std::abs (at (0, 2, sides)) < 0.05, "a Mid node moves the middle and not the sides");
        check (std::abs (at (0, 3, mono)) < 0.05 && std::abs (at (0, 3, sides) - 9.0) < 0.3, "a Side node moves the sides and not the middle");
        check (std::abs (at (1, 1, sides) - 9.0) < 0.3 && std::abs (at (1, 1, mono) - 9.0) < 0.3 && std::abs (at (1, 0, sides)) < 0.05, "a Stereo node in a Mid EQ reaches the sides too");
        Rig r; r.set (pG (1), 6.0f); r.set (pG (2), 9.0f); r.set (pCh (2), 3.0f); r.set (pHP, 60.0f);
        const double m = r.gain (250.0, mono), s = r.gain (250.0, sides);
        float w[kNumParams]; for (int i = 0; i < kNumParams; ++i) w[i] = r.v[i]; w[pG (2)] = 0.0f;
        check (std::abs (m - Dsp::responseDb (w, 250.0, SR)) < 0.2 && std::abs (s - Dsp::responseDb (r.v, 250.0, SR)) < 0.2 && m > 5.0, "the other nodes and the cut still work on both when one node is Side");
        Rig d; d.set (pD (2), -100.0f); d.set (pCh (2), 3.0f);
        const double loudMid = d.run (1000.0, -6.0, 48000, 4800, mono); Rig e; e.set (pD (2), -100.0f); e.set (pCh (2), 3.0f);
        const double loudSide = e.run (1000.0, -6.0, 48000, 4800, sides);
        check (std::abs (loudMid) < 0.1 && loudSide < -9.0, "a dynamic Side node listens to the sides");
    }
    std::printf ("%d fails\n", fails); return fails ? 1 : 0;
}
