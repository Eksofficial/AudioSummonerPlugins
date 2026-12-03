// Offline test of Downmix Check 1.10.0: the activity history and the LFE weight readouts.
// g++ -std=c++17 -O2 -I plugins/standalones/DownmixCheck/Source plugins/standalones/DownmixCheck/tests/weight_test.cpp
// Synthetic tones: it shows the numbers are right, not that they read well on a real mix.
#include "DownmixVerdict.h"
#include <cmath>
#include <cstdio>
#include <vector>
using namespace dmx;

static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("  FAIL: " __VA_ARGS__); std::printf ("\n"); } } while (0)
static const double SR = 48000.0;

// plays seconds of a tone on the channels listed in gain[] (linear), returns nothing; the engine keeps the state
static void play (Engine& e, const float gain[8], const double hz[8], double secs, double& t0)
{
    const int total = (int) (SR * secs), B = 480;
    std::vector<float> buf[8]; float* ip[8]; const float* cp[8];
    for (int c = 0; c < 8; ++c) { buf[c].assign ((size_t) B, 0.f); ip[c] = buf[c].data(); cp[c] = buf[c].data(); }
    for (int pos = 0; pos < total; pos += B)
    {
        const int len = std::min (B, total - pos);
        for (int c = 0; c < 8; ++c) for (int i = 0; i < len; ++i)
            buf[c][(size_t) i] = gain[c] * (float) std::sin (2 * 3.14159265358979 * hz[c] * (t0 + (double) (pos + i) / SR));
        e.process (cp, ip, len);
    }
    t0 += secs;
}

int main()
{
    // ---- summary helper
    {
        float bins[4] = { -120, -30, -30, -120 };
        const auto s = summariseActivity (bins, 4);
        CHECK (std::fabs (s.activePct - 50.f) < 1e-4 && std::fabs (s.meanDb + 30.f) < 0.01 && std::fabs (s.peakDb + 30.f) < 0.01, "summary %.1f %.2f %.2f", s.activePct, s.meanDb, s.peakDb);
        const auto z = summariseActivity (bins, 0); CHECK (z.activePct == 0.f, "empty summary");
    }

    // ---- activity history: a quiet scene in the fronts, then a big one in every channel
    {
        Engine e; e.prepare (SR);
        Params p; e.setParams (p);
        const double hz[8] = { 440, 550, 660, 70, 880, 990, 1100, 1210 };
        double t0 = 0;
        float quiet[8] = { 0.05f, 0.05f, 0.1f, 0, 0, 0, 0, 0 };
        float big[8]   = { 0.5f, 0.5f, 0.3f, 0.4f, 0.3f, 0.3f, 0.3f, 0.3f };
        play (e, quiet, hz, 3.0, t0);
        static float h[kNumCh][kActBins];
        int n = e.activity (h);
        CHECK (n >= 29 && n <= 31, "bins after 3 s: %d", n);
        CHECK (h[chC][n - 1] > -24.f && h[chC][n - 1] < -22.f, "centre bin %.1f dB (a 0.1 sine is -23 dB RMS)", h[chC][n - 1]);   // 0.1/sqrt2 = -23.0 dB
        CHECK (h[chLs][n - 1] < -100.f, "silent surround bin %.1f", h[chLs][n - 1]);
        play (e, big, hz, 3.0, t0);
        n = e.activity (h);
        CHECK (n >= 59 && n <= 61, "bins after 6 s: %d", n);
        const auto sLs = summariseActivity (h[chLs], n), sC = summariseActivity (h[chC], n), sLfe = summariseActivity (h[chLFE], n);
        std::printf ("activity: C %.0f%% active mean %.1f dB | Ls %.0f%% mean %.1f dB | LFE %.0f%% mean %.1f dB\n", sC.activePct, sC.meanDb, sLs.activePct, sLs.meanDb, sLfe.activePct, sLfe.meanDb);
        CHECK (sC.activePct > 95.f, "centre active %.0f", sC.activePct);
        CHECK (sLs.activePct > 40.f && sLs.activePct < 60.f, "surround active %.0f (half the time)", sLs.activePct);
        CHECK (sLs.meanDb > sC.meanDb - 3.f || sLs.meanDb < -5.f, "means");
        // newest bin is at the end
        CHECK (h[chLs][n - 1] > -15.f && h[chLs][0] < -100.f, "order: oldest %.1f newest %.1f", h[chLs][0], h[chLs][n - 1]);
        e.requestClearActivity();
        play (e, quiet, hz, 0.2, t0);
        n = e.activity (h);
        CHECK (n <= 3, "bins after clear: %d", n);
        // wrap: more than 60 s
        Engine w; w.prepare (SR); w.setParams (p); double t1 = 0;
        play (w, quiet, hz, 65.0, t1);
        n = w.activity (h);
        CHECK (n == kActBins, "full history %d", n);
        CHECK (h[chC][0] > -25.f && h[chC][kActBins - 1] > -25.f, "wrapped history has no gaps (%.1f, %.1f)", h[chC][0], h[chC][kActBins - 1]);
        // sample rate independence
        Engine r; r.prepare (96000.0); r.setParams (p);
        { std::vector<float> b[8]; float* ip[8]; const float* cp[8]; for (int c = 0; c < 8; ++c) { b[c].assign (960, 0.f); ip[c] = b[c].data(); cp[c] = b[c].data(); }
          for (int k = 0; k < 100; ++k) { for (int i = 0; i < 960; ++i) b[chC][(size_t) i] = 0.1f * (float) std::sin (2 * 3.14159265358979 * 500 * (k * 960 + i) / 96000.0); r.process (cp, ip, 960); } }
        n = r.activity (h);
        CHECK (n >= 9 && n <= 11, "96 kHz: 1 s gives %d bins", n);
    }

    // ---- LFE weight: share, versus the mains' lows, and the cost of a fold-down without it
    {
        const double hz[8] = { 30, 30, 30, 30, 30, 30, 30, 30 };   // well under the 80 Hz crossover, so the low-pass hardly touches the mains
        auto run = [&] (const Params& p, const float gain[8], double secs = 3.0)
        {
            Engine e; e.prepare (SR); e.setParams (p); double t0 = 0; play (e, gain, hz, secs, t0); return e.analysis();
        };
        Params p;
        // LFE only (50 Hz): all the low end is in the LFE
        { float g[8] = { 0, 0, 0, 0.5f, 0, 0, 0, 0 }; const auto a = run (p, g);
          CHECK (a.lfeSharePct > 99.f, "LFE only: share %.1f", a.lfeSharePct);
          CHECK (a.mode[listenStereo].lfeLostDb >= 40.f, "LFE only: lost %.1f", a.mode[listenStereo].lfeLostDb);
          std::printf ("LFE only: share %.1f%%, lost in stereo %.1f dB\n", a.lfeSharePct, a.mode[listenStereo].lfeLostDb); }
        // mains only: none in the LFE, nothing lost
        { float g[8] = { 0.5f, 0.5f, 0, 0, 0, 0, 0, 0 }; const auto a = run (p, g);
          CHECK (a.lfeSharePct < 0.5f, "mains only: share %.1f", a.lfeSharePct);
          CHECK (a.mode[listenStereo].lfeLostDb == 0.f, "mains only: lost %.1f", a.mode[listenStereo].lfeLostDb);
          CHECK (a.mainsLowDb > -12.f, "mains low level %.1f", a.mainsLowDb); }
        // equal lows in L R and the LFE: the fold loses about 3 dB without the LFE (L+R+LFE vs L+R), the share is a third
        { float g[8] = { 0.3f, 0.3f, 0, 0.3f, 0, 0, 0, 0 }; const auto a = run (p, g);
          std::printf ("equal: share %.1f%%, LFE vs mains %.2f dB, lost stereo %.2f mono %.2f quad %.2f 7.1 %.2f\n", a.lfeSharePct, a.lfeVsMainsDb,
                       a.mode[listenStereo].lfeLostDb, a.mode[listenMono].lfeLostDb, a.mode[listenQuad].lfeLostDb, a.mode[listen71].lfeLostDb);
          CHECK (std::fabs (a.lfeSharePct - 33.3f) < 1.5f, "share %.1f", a.lfeSharePct);
          CHECK (std::fabs (a.lfeVsMainsDb + 3.0f) < 0.5f, "LFE vs mains %.2f (one against two)", a.lfeVsMainsDb);
          CHECK (a.mode[listenStereo].lfeLostDb > 4.5f && a.mode[listenStereo].lfeLostDb < 6.5f, "stereo lost %.2f", a.mode[listenStereo].lfeLostDb);
          CHECK (a.mode[listen71].lfeLostDb == 0.f && a.mode[listen51].lfeLostDb == 0.f, "7.1 / 5.1 keep the LFE");
          // folding the LFE in removes the loss
          Params q = p; q.foldLfe = 1; const auto b = run (q, g);
          CHECK (b.mode[listenStereo].lfeLostDb == 0.f, "Fold LFE on: lost %.2f", b.mode[listenStereo].lfeLostDb);
          // the verdict carries the number
          const auto v = makeVerdict (a.mode[listenStereo], p);
          bool found = false; for (int k = 0; k < v.n; ++k) if (v.issue[k].kind == issueLfeLost) { found = true; CHECK (std::fabs (v.issue[k].amount - a.mode[listenStereo].lfeLostDb) < 1e-4, "verdict amount"); }
          CHECK (found, "LFE lost issue in the verdict"); }
        // out of phase LFE (polarity) against the mains: folded in, it would cancel; the cost reading must stay finite
        { float g[8] = { 0.3f, 0.3f, 0, 0.3f, 0, 0, 0, 0 }; Params q = p; q.lfeFoldDb = 10.f; const auto a = run (q, g);
          CHECK (std::isfinite (a.lfeVsMainsDb) && std::isfinite (a.mode[listenStereo].lfeLostDb), "finite with +10 dB LFE fold"); }
        // silence
        { float g[8] = {}; const auto a = run (p, g, 1.0);
          CHECK (a.lfeSharePct == 0.f && a.lfeVsMainsDb == 0.f && a.mode[listenStereo].lfeLostDb == 0.f, "silence reads zero"); }
    }

    std::printf (fails ? "\n%d FAILURE(S)\n" : "\nALL PASSED\n", fails);
    return fails ? 1 : 0;
}
