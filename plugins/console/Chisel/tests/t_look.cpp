// Chisel 1.30.0 test: the compressor's Look-ahead.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Chisel/Source plugins/console/Chisel/tests/t_look.cpp
#include "ChiselDsp.h"
#include <cstdio>
#include <random>
using namespace rkn;
static int fails = 0, total = 0;
static void check (bool ok, const std::string& w) { ++total; std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w.c_str()); if (! ok) ++fails; }
struct Rig
{
    Multi d; float v[kNumParams]; double sr;
    Rig (double rate = 48000.0) : sr (rate) { d.prepare (sr); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pCompOn] = 1; v[pCeiling] = -1; d.setParams (v); }
    void set (int p, float x) { v[p] = x; d.setParams (v); }
};
int main()
{
    std::mt19937 rng (4); std::uniform_real_distribution<double> u (-1, 1); double in[8] = {}, out[8] = {};
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {   // the latency, and that everything comes out exactly that late: a neutral sound, a pair that is Off, the compressor off, 3 and 4 bands (one band's impulse peak)
        Rig r (sr); const int most = r.d.maxLatencySamples(), off = r.d.getLatencySamples(); check (off == Dsp::latencyFor (r.v, sr), "off: the latency told before audio runs is the engine's");
        r = Rig (sr); { float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pCompOn] = 1; v[pCeiling] = -1; v[pLook] = 1; v[pCompThresh] = 0; v[pAuto] = 0; Multi m; m.prepare (sr); m.setParams (v);
            const int lat = m.getLatencySamples(); check (lat == off + (int) std::lround (0.003 * sr) && lat <= most && lat == Dsp::latencyFor (v, sr), "on, " + std::to_string ((int) sr) + ": " + std::to_string (lat) + " samples, " + std::to_string (1000.0 * lat / sr) + " ms");
            v[pChOn0 + 1] = 0; m.setParams (v); for (int i = 0; i < (int) sr / 10; ++i) m.processMulti (in, 8, out);
            size_t at[8] = {}; double pk[8] = {}; for (int i = 0; i < 4000; ++i) { for (double& q : in) q = i == 100 ? 0.05 : 0.0; m.processMulti (in, 8, out); for (int c = 0; c < 8; ++c) if (std::abs (out[c]) > pk[c]) { pk[c] = std::abs (out[c]); at[c] = (size_t) i; } }
            bool ok = true; for (int c = 0; c < 8; ++c) ok &= (int) at[c] == 100 + lat && std::abs (pk[c] - 0.05) < 1e-6; check (ok, "7.1, the centre Off: every channel comes out that late, untouched"); }
    }
    for (int bands : { 0, 1, 2 })
    {   // a loud burst out of quiet: what gets through in its first 10 ms
        double pk[2] = {}, after[2] = {};
        for (int on : { 0, 1 })
        {
            Rig r; r.set (pLook, (float) on); r.set (pMbMode, (float) bands); r.set (pCompThresh, -24); r.set (pRatio, 10); r.set (pAttack, 1); r.set (pAuto, 0); r.set (pCharacter, 0); r.set (pCeiling, 0);
            for (int b = 0; b < 4; ++b) { r.set (pMbB (b, 1), 10); r.set (pMbB (b, 2), 1); }
            const int on0 = 48000, lat = r.d.getLatencySamples();
            Rig q; q.v[pLook] = (float) on; std::memcpy (q.v, r.v, sizeof q.v); q.d.prepare (48000.0); q.d.setParams (q.v); const int L = q.d.getLatencySamples(); (void) lat;
            for (int i = 0; i < on0 + 30000; ++i) { in[0] = in[1] = i >= on0 ? 0.8 * std::cos (6.283185307179586 * 400.0 * (i - on0) / 48000.0) : 0.001 * u (rng); q.d.processMulti (in, 2, out); const double a = std::abs (out[0]); if (i >= on0 + L && i < on0 + L + 480) pk[on] = std::max (pk[on], a); if (i > on0 + 20000) after[on] = std::max (after[on], a); }
        }
        check (pk[1] < 0.6 * pk[0] && std::abs (after[1] / after[0] - 1.0) < 0.01, std::to_string (bands == 0 ? 1 : bands + 2) + " bands, attack 1 ms: the front of a burst " + std::to_string (pk[0]) + " without, " + std::to_string (pk[1]) + " with; held level the same");
    }
    for (int bands : { 0, 2 }) for (int pairOff : { 0, 1 })
    {   // switched while a tone plays: a dip, not a click (the biggest step from sample to sample against the tone's own)
        Rig r; r.set (pMbMode, (float) bands); r.set (pCompOn, pairOff ? 0.0f : 1.0f); if (pairOff) r.set (pChOn0, 0); double last = 0, step = 0, own = 0;
        for (int i = 0; i < 96000; ++i) { if (i == 48000) r.set (pLook, 1); if (i == 72000) r.set (pLook, 0); in[0] = in[1] = 0.3 * std::sin (6.283185307179586 * 157.0 * i / 48000.0); r.d.processMulti (in, 2, out); if (i > 24000) (i < 47000 ? own : step) = std::max (i < 47000 ? own : step, std::abs (out[0] - last)); last = out[0]; }
        check (step < 2.0 * own, "switched while it plays (" + std::string (pairOff ? "a pair that is Off" : "in use") + "): biggest step " + std::to_string (step / own) + " of the tone's own");
    }
    {   // everything moving in 7.1 at 96 kHz
        Rig r (96000.0); bool ok = true; double pk = 0;
        for (int i = 0; i < 96000 * 4; ++i) { if (i % 7000 == 0) { r.set (pLook, (float) ((i / 7000) & 1)); r.set (pMbMode, (float) ((i / 14000) % 3)); r.set (pOrder, (float) ((i / 21000) & 1)); r.set (pListen, (float) ((i / 35000) & 1)); r.set (pCompOn, (float) ((i / 49000) % 3 != 0)); } for (double& q : in) q = 0.5 * u (rng); r.d.processMulti (in, 8, out); for (double o : out) { ok &= std::isfinite (o); pk = std::max (pk, std::abs (o)); } if (r.d.getLatencySamples() > r.d.maxLatencySamples()) ok = false; }
        check (ok && pk < 1.0, "7.1 at 96 kHz with everything switched: finite, peak " + std::to_string (pk));
    }
    std::printf ("\n%s (%d checks, %d failures)\n", fails ? "FAILED" : "ALL PASS", total, fails); return fails ? 1 : 0;
}
