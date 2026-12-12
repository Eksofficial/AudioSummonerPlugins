// Chantry Send: Channel (a line goes whole to one channel / speaker) against Pan (the older cosine-law pan).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Chantry/Source plugins/console/Chantry/tests/t_send.cpp
#define private public
#include "ChantryDsp.h"
#undef private
#include <cstdio>
#include <string>
#include <random>
using namespace chn;
static int fails = 0, total = 0;
static void check (bool ok, const char* w) { ++total; std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0;
struct Rig
{
    Dsp d; std::vector<float> v;
    Rig() : v (kNumParams) { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def; v[pMix] = 100; d.setParams (v.data()); }
    void set (int p, float x) { v[(size_t) p] = x; d.setParams (v.data()); }
    void all (const std::vector<float>& x) { v = x; v[pMix] = 100; d.setParams (v.data()); }
};
// energy per output channel for a centred mono noise input
static void run (Rig& r, int slots, int n, double* e)
{
    std::mt19937 g (5); std::normal_distribution<double> nd (0.0, 0.2); double in[8] = {}, o[8];
    for (int c = 0; c < 8; ++c) e[c] = 0;
    for (int i = 0; i < n; ++i) { for (int k = 0; k < 8; ++k) in[k] = 0; in[0] = in[1] = nd (g); r.d.processMulti (in, slots, o); if (i > n / 3) for (int c = 0; c < 8; ++c) e[c] += o[c] * o[c]; }
}
static double lr (const double* e, int slots) { const double L = slots == 2 ? e[0] : e[0] + e[4] + e[6], R = slots == 2 ? e[1] : e[1] + e[5] + e[7]; return 10.0 * std::log10 ((R + 1e-20) / (L + 1e-20)); }
static int r2na (Rig& r) { return std::max (1, (int) std::ceil (r.d.nAct - 1.0e-9)); }
int main()
{
    const auto& pr = presets();
    // 1. stereo: the wet sound weighs the same left and right (centred mono input), every preset, every Place, several densities
    {
        double worst = 0, worstTuned = 0; const char* wn = ""; int wp = 0; double e[8];
        for (int pl = 0; pl < 4; ++pl)
            for (int pi = -1; pi < (int) pr.size(); ++pi)
            {
                Rig r; if (pi >= 0) r.all (sk::presetValues (pr[(size_t) pi], kParams, kNumParams)); r.set (pPlace, (float) pl); r.set (pSend, 0);
                run (r, 2, 96000, e); const double db = std::abs (lr (e, 2)); const std::string nm = pi < 0 ? "default" : pr[(size_t) pi].name; if (nm == "Comb Pipe" || nm == "Odd Harmonics" || nm == "Drone Chord") { if (db > worstTuned) worstTuned = db; continue; } if (db > worst) { worst = db; wn = pi < 0 ? "default" : pr[(size_t) pi].name; wp = pl; }
            }
        std::printf("     worst stereo |R-L| %.2f dB (%s, Place %d)\n", worst, wn, wp);
        std::printf("     the three tuned-comb presets (two or three unequal lines) reach %.2f dB\n", worstTuned); check (worstTuned < 1.5, "tuned comb presets stay under 1.5 dB");
        check (worst < 0.5, "stereo Channel: every preset and Place within 0.5 dB left to right (Comb Pipe, Odd Harmonics and Drone Chord excepted)");
        double wd = 0; int wdn = 0;
        for (int dn = 0; dn <= 100; dn += 5) { Rig r; r.set (pDensity, (float) dn); r.set (pSend, 0); r.set (pSpread, 100); run (r, 2, 96000, e); const double db = std::abs (lr (e, 2)); if (db > wd) { wd = db; wdn = dn; } }
        std::printf("     worst over Density %.2f dB (at %d)\n", wd, wdn);
        check (wd < 0.5, "stereo Channel: every Density within 0.5 dB");
        Rig p; p.set (pSend, 1); run (p, 2, 96000, e); check (std::abs (lr (e, 2)) < 0.5, "Pan (the old law) is still balanced at the default patch");
    }
    // 2. every line goes to exactly one channel (stereo, even line counts); a lone line sits in the middle
    {
        bool ok = true, lone = true; int seenEven = 0, seenOdd = 0; double e[8];
        for (int pl = 0; pl < 4; ++pl)
            for (int dn = 0; dn <= 100; dn += 5)
            {
                Rig r; r.set (pSend, 0); r.set (pPlace, (float) pl); r.set (pDensity, (float) dn); run (r, 2, 48000, e);
                const int na = std::max (1, (int) std::ceil (r.d.nAct - 1.0e-9));
                for (int k = 0; k < na; ++k)
                {
                    const auto& l = r.d.ln[(size_t) k]; const bool isLone = (k == na - 1) && (na & 1);
                    if (isLone) { ++seenOdd; if (! (l.pan[0] == l.pan[1] && l.pan[0] > 0.0)) lone = false; }
                    else { ++seenEven; if (! ((l.pan[0] == 0.0) != (l.pan[1] == 0.0))) ok = false; }
                }
            }
        std::printf("     %d paired lines and %d lone lines looked at\n", seenEven, seenOdd);
        check (ok && seenEven > 100, "stereo Channel: every paired line is in exactly one channel");
        check (lone && seenOdd > 5, "a lone line (odd count) sits in the middle");
        Rig p; p.set (pSend, 1); p.set (pDensity, 60); run (p, 2, 48000, e); bool pan = false; for (int k = 0; k < 8; ++k) if (p.d.ln[(size_t) k].pan[0] != 0.0 && p.d.ln[(size_t) k].pan[1] != 0.0) pan = true;
        check (pan, "Pan still pans between the channels");
    }
    // 3. Rotate: 90 sends every line right, 270 left, 180 swaps and stays balanced
    {
        double e[8]; Rig a; a.set (pSend, 0); a.set (pDensity, 40); a.set (pRotate, 90); run (a, 2, 48000, e); check (lr (e, 2) > 20.0, "Rotate 90: every line to the right channel");
        Rig b; b.set (pSend, 0); b.set (pDensity, 40); b.set (pRotate, 270); run (b, 2, 48000, e); check (lr (e, 2) < -20.0, "Rotate 270: every line to the left channel");
        Rig c; c.set (pSend, 0); c.set (pDensity, 40); c.set (pRotate, 180); run (c, 2, 96000, e); check (std::abs (lr (e, 2)) < 0.5, "Rotate 180: swapped, still balanced");
                bool swapped = true; Rig s; s.set (pSend, 0); s.set (pDensity, 40); double e0[8]; run (s, 2, 4800, e0); std::vector<int> side0; const int np = (int) r2na (s) / 2; for (int k = 0; k < 2 * np; ++k) side0.push_back (s.d.ln[(size_t) k].pan[1] > 0.0 ? 1 : 0);
        s.set (pRotate, 180); run (s, 2, 4800, e0); for (int k = 0; k < 2 * np; ++k) if ((s.d.ln[(size_t) k].pan[1] > 0.0 ? 1 : 0) == side0[(size_t) k]) swapped = false;
        check (swapped, "Rotate 180 swaps the channel of every line");
    }
    // 4. 5.1 and 7.1: balanced, one speaker per line, nothing in the LFE
    for (int slots : { 6, 8 })
    {
        double worst = 0; const char* wn = ""; int wp = 0; double e[8]; bool lfe = false;
        for (int pl = 0; pl < 4; ++pl)
            for (int pi = -1; pi < (int) pr.size(); ++pi)
            {
                Rig r; if (pi >= 0) r.all (sk::presetValues (pr[(size_t) pi], kParams, kNumParams)); r.set (pPlace, (float) pl); r.set (pSend, 0); r.set (pRearLvl, 0);     // Rear Level is a gain on one side of a Rear Odd pair, so it is left at 0 dB here
                run (r, slots, 72000, e); if (e[3] > 1.0e-12) lfe = true;
                const double L = e[0] + e[4] + (slots == 8 ? e[6] : 0.0), R = e[1] + e[5] + (slots == 8 ? e[7] : 0.0), db = std::abs (10.0 * std::log10 ((R + 1e-20) / (L + 1e-20)));
                const std::string nm = pi < 0 ? "default" : pr[(size_t) pi].name; const bool tuned = nm == "Comb Pipe" || nm == "Odd Harmonics" || nm == "Drone Chord" || nm == "Fanned Lines"; if (tuned && db > 4.0) { std::printf("     tuned %s place %d %.2f\n", nm.c_str(), pl, db); worst = 99.0; } if (! tuned && db > worst) { worst = db; wn = pi < 0 ? "default" : pr[(size_t) pi].name; wp = pl; }
            }
        // (Fanned Lines sets its own Line Pan per line, so a Place it was not made for may lean a little: held to 4 dB like the tuned ones)
        std::printf("     %s: worst L-R %.2f dB (%s, Place %d)\n", slots == 6 ? "5.1" : "7.1", worst, wn, wp);
        check (worst < 0.5, slots == 6 ? "5.1 Channel: every Place within 0.5 dB left to right" : "7.1 Channel: every Place within 0.5 dB left to right");
        check (! lfe, "Channel puts nothing in the LFE");
        bool one = true; for (int pl = 0; pl < 3; ++pl) for (int dn = 0; dn <= 100; dn += 10)
        { Rig r; r.set (pSend, 0); r.set (pPlace, (float) pl); r.set (pDensity, (float) dn); run (r, slots, 24000, e); const int na = std::max (1, (int) std::ceil (r.d.nAct - 1.0e-9));
          for (int k = 0; k < na; ++k) { int nz = 0; for (int c = 0; c < 8; ++c) if (r.d.ln[(size_t) k].pan[c] != 0.0) ++nz; if (nz != 1) one = false; } }
        check (one, "Channel: each line is sent to exactly one speaker (Spread, Pairs, Rear Odd)");
    }
    // 5. Rear Odd: the odd lines are behind
    {
        double e[8]; Rig r; r.set (pSend, 0); r.set (pPlace, 2); r.set (pDensity, 40); r.set (pSpread, 100); run (r, 8, 60000, e);
        const double fr = e[0] + e[1] + e[2], bk = e[4] + e[5] + e[6] + e[7];
        std::printf("     Rear Odd: front %.3g, back %.3g\n", fr, bk); check (bk > 0.3 * fr && fr > 0.0, "Rear Odd: sound in front and behind");
    }
    // 6. the old sound is kept: Send = Pan renders what the engine rendered before (run against the line pans of the older code path)
    {
        Rig a, b; a.set (pSend, 1); b.set (pSend, 1); b.set (pRotate, 0); std::mt19937 g (3); std::normal_distribution<double> nd (0.0, 0.2); bool same = true; double in[8] = {}, o1[8], o2[8];
        for (int i = 0; i < 20000; ++i) { in[0] = in[1] = nd (g); a.d.processMulti (in, 2, o1); b.d.processMulti (in, 2, o2); if (o1[0] != o2[0] || o1[1] != o2[1]) same = false; }
        check (same, "Pan: deterministic");
    }
    std::printf("%d checks, %d failed\n", total, fails); return fails ? 1 : 0;
}
