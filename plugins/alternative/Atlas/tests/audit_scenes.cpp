// Atlas engine audit, part 3: every scene against pink noise, a click train and speech-like bursts; layouts (synthetic signals only).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Atlas/Source plugins/alternative/Atlas/tests/audit_scenes.cpp -o /tmp/audit_scenes
#include "audit_common.h"
static const double SR = 48000.0;

int main (int argc, char** argv)
{
    const bool layouts = argc > 1 && std::string (argv[1]) == "layouts";
    if (! layouts)
    {
        std::printf ("%2s %-28s act rms(dB) per source | pink: out peak  crest | click: peak | burst: out | listener room, hops of src1, through, distance, directDb | walk speed\n", "#", "scene");
        std::vector<std::vector<double>> sig;
        const auto& P = presets();
        for (size_t k = 0; k < P.size(); ++k)
        {
            Scene sc; sc.apply (P[k].values); sc.set (pKeepLevel, 1);   // the plug-in's own default for Keep Level
            int act = 0; for (int s = 0; s < kSources; ++s) if (sc.p[(size_t) pSource (s, sfOn)] > 0.5f) ++act;
            double lv[3], pk[3];
            Dsp::View vw {}; double dirDb = 0;
            for (int st = 0; st < 3; ++st)
            {
                Dsp d; d.prepare (SR);
                Gen g = st == 0 ? pinkIn (0.1, 6.0, SR) : st == 1 ? clickIn (0.5, SR) : burstIn (0.3, SR);
                const auto o = run (d, sc, SR, (long long) (SR * 6.0), 8, g, sk::OutMode::stereo);
                if (! finite (o)) { std::printf ("  scene %zu NOT FINITE\n", k); ++fails; }
                lv[st] = powDb (o, 2.0, 6.0) - 10 * std::log10 (std::max (1, act)); pk[st] = 20 * std::log10 (peakAbs (o) + 1e-12);
                if (st == 0) { d.fillView (vw); sig.push_back ({ powDb (o, 2.0, 6.0), rmsDb (o, 0, 2.0, 6.0) - rmsDb (o, 1, 2.0, 6.0), powDb (o, 0.0, 0.5) }); }
            }
            // walking speed of the listener over the path (the fastest segment), for the Doppler
            double vmax = 0; if (sc.p[(size_t) pPathOn] > 0.5f) { const int n = (int) std::lround (sc.p[(size_t) pPathCount]); for (int w = 0; w + 1 < n; ++w) { const double dt = std::max (1e-3, (double) sc.p[(size_t) pWay (w + 1, 2)] - sc.p[(size_t) pWay (w, 2)]); vmax = std::max (vmax, std::hypot (sc.p[(size_t) pWay (w + 1, 0)] - sc.p[(size_t) pWay (w, 0)], sc.p[(size_t) pWay (w + 1, 1)] - sc.p[(size_t) pWay (w, 1)]) / dt * sc.p[(size_t) pPathSpeed]); } }
            std::printf ("%2zu %-28s %d  | pink %6.1f dB/src peak %6.1f | click peak %6.1f | burst %6.1f dB/src | lisRoom %d hops %d through %d dist %5.1f direct %6.1f dB | walk %.1f m/s\n", k, P[k].name, act, lv[0], pk[0], pk[1], lv[2], vw.lisRoom, vw.src[0].hops, (int) vw.src[0].through, vw.src[0].distance, vw.src[0].directDb, vmax);
            (void) dirDb;
        }
        // near duplicates: scenes whose settings differ but whose first-seconds output is within 0.3 dB in level and 0.3 dB in balance and 0.3 in onset
        for (size_t a = 0; a < sig.size(); ++a) for (size_t b = a + 1; b < sig.size(); ++b)
            if (std::abs (sig[a][0] - sig[b][0]) < 0.15 && std::abs (sig[a][1] - sig[b][1]) < 0.15 && std::abs (sig[a][2] - sig[b][2]) < 0.15) std::printf ("near duplicate: %zu %s and %zu %s (%.2f / %.2f / %.2f dB)\n", a, P[a].name, b, P[b].name, sig[a][0], sig[a][1], sig[a][2]);
        // distribution of the scene levels
        std::vector<double> lvl; for (auto& s : sig) lvl.push_back (s[0]); std::sort (lvl.begin(), lvl.end());
        std::printf ("scene levels (total, dB): min %.1f median %.1f max %.1f over %zu scenes\n", lvl.front(), lvl[lvl.size() / 2], lvl.back(), lvl.size());
    }
    else
    {
        // layouts: which channels carry energy in each output mode, for an in-room scene, a scene through a door, and an outdoor one
        const char* mn[4] = { "stereo", "binaural", "5.1", "7.1" };
        for (int pi : { 0, 2, 4, 6 })
        {
            for (int m = 0; m < 4; ++m)
            {
                Scene sc; sc.apply (presets()[(size_t) pi].values); sc.set (pKeepLevel, 1); Dsp d; d.prepare (SR);
                const auto o = run (d, sc, SR, (long long) (SR * 3.0), 8, pinkIn (0.1, 3.0, SR), (sk::OutMode) m);
                std::printf ("layout %-24s %-8s:", presets()[(size_t) pi].name, mn[m]); for (int c = 0; c < 8; ++c) std::printf (" %6.1f", rmsDb (o, c, 1.0, 3.0));
                std::printf ("\n");
                for (int c = (m == 0 || m == 1) ? 2 : (m == 2 ? 6 : 8); c < 8; ++c) CHECK (rmsDb (o, c, 0.0, 3.0) < -150, "energy in unused channel %d (mode %s)", c, mn[m]);
                if (m >= 2) { /* LFE is not fed by the engine unless setOutput gives an LFE level */ CHECK (rmsDb (o, 3, 0.0, 3.0) < -100, "energy in the LFE channel (mode %s): %.1f dB", mn[m], rmsDb (o, 3, 0.0, 3.0)); }
            }
        }
    }
    std::printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}
