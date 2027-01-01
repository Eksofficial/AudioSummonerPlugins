// Chisel 1.31.0: what is off until asked for, a node's switch, hearing one band, the sidechain, the limiter.
// g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/console/Chisel/Source plugins/console/Chisel/tests/t_ease.cpp
#include "ChiselDsp.h"
#include <cstdio>
#include <string>
#include <vector>
using namespace rkn;
static int fails = 0;
static void check (bool ok, const std::string& w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w.c_str()); if (! ok) ++fails; }
static const double SR = 48000.0;

struct Rig
{
    Dsp d; float v[kNumParams];
    Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; d.setParams (v); }
    void set (int p, float x) { v[p] = x; d.setParams (v); }
    // a sine at hz: the level of the output against the input over the last half, in dB; sc >= 0: a sidechain sine at sidechain amplitude sc
    double gainDb (double hz, double ampDb, double sc = -1.0, double* peak = nullptr)
    {
        double ei = 0, eo = 0, pk = 0, out[8]; const double a = std::pow (10.0, ampDb / 20.0); const int n = 48000;
        for (int i = 0; i < n; ++i)
        {
            const double s = std::sin (6.283185307179586 * hz * (double) i / SR), x = a * s;
            d.setSidechain (sc * s, sc * s, sc >= 0.0);
            d.process (x, x, out);
            if (i > n / 2) { ei += x * x; eo += out[0] * out[0]; pk = std::max (pk, std::abs (out[0])); }
        }
        if (peak != nullptr) *peak = pk;
        return 10.0 * std::log10 (std::max (1.0e-20, eo) / ei);
    }
};

int main()
{
    {   Rig r; double pk = 0.0; const double g = r.gainDb (200.0, -1.0), g2 = (r.set (pOutput, 6.0f), r.gainDb (200.0, -1.0, -1.0, &pk));
        check (std::abs (g) < 0.05, "a new Chisel leaves a loud sine alone (no compressor, no limiter): " + std::to_string (g) + " dB");
        check (std::abs (g2 - 6.0) < 0.1 && pk > 1.7, "with Output +6 it goes over full scale: nothing limits until asked"); }
    {   Rig r; r.set (pCeiling, -3.0f); r.set (pOutput, 6.0f); double pk = 0.0; r.gainDb (200.0, -1.0, -1.0, &pk);
        check (pk <= std::pow (10.0, -3.0 / 20.0) + 1.0e-4 && r.d.limiting(), "Limit -3: nothing over -3 dB, and it says it is limiting"); }
    {   Rig r; r.set (pG (2), 9.0f); const double on = r.gainDb (1000.0, -20.0); r.set (pOn (2), 0.0f); const double off = r.gainDb (1000.0, -20.0); r.set (pOn (2), 1.0f); const double back = r.gainDb (1000.0, -20.0);
        check (std::abs (on - 9.0) < 0.3 && std::abs (off) < 0.05 && std::abs (back - on) < 0.05, "a node switched off does nothing, and comes back as it was"); }
    {   Rig r; r.set (pHear, 3.0f); const double in = r.gainDb (1000.0, -20.0), far = r.gainDb (100.0, -20.0); r.set (pHear, 0.0f); const double back = r.gainDb (100.0, -20.0);
        check (std::abs (in) < 0.2 && far < -15.0 && std::abs (back) < 0.05, "hearing node 3 keeps 1 kHz and drops 100 Hz (" + std::to_string (far) + " dB); off again, all is back"); }
    {   Rig r; r.set (pD (2), -100.0f); r.set (pDT (2), -30.0f);
        const double own = r.gainDb (1000.0, -50.0); r.set (pKey, 1.0f); const double keyed = r.gainDb (1000.0, -50.0, 0.5); const double silentKey = r.gainDb (1000.0, -6.0, 0.0);
        check (std::abs (own) < 0.2 && keyed < -9.0 && std::abs (silentKey) < 0.2, "a dynamic node follows the sidechain when asked (" + std::to_string (keyed) + " dB), not its own track"); }
    {   Rig r; r.set (pCompOn, 1.0f); r.set (pAuto, 0.0f); r.set (pKey, 1.0f); const double keyed = r.gainDb (200.0, -40.0, 0.5), quiet = r.gainDb (200.0, -6.0, 0.0), none = r.gainDb (200.0, -6.0, -1.0);
        check (keyed < -5.0 && std::abs (quiet) < 0.2 && none < -3.0, "the compressor hears the sidechain; with the host's sidechain bus off it hears its own track"); }
    {   int on = 0, off = 0; std::string offNames;
        for (const auto& p : presets())
        {
            bool c = false; for (const auto& kv : p.values) if (kv.first == pCompOn) c = kv.second > 0.5f;
            if (c) ++on; else ++off;
        }
        bool neutral = true; for (const auto& kv : presets()[0].values) if (kv.first == pCompOn) neutral = false;
        std::printf ("     presets with the compressor on: %d, off: %d\n", on, off);
        check (neutral && on > 10 && on + off == (int) presets().size(), "Neutral has no compressor; the presets that set one up still switch it on"); }
    std::printf ("%d fails\n", fails); return fails ? 1 : 0;
}
