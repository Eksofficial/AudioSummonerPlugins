// Delve engine tests (plain C++, synthetic only): g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Delve/Source plugins/alternative/Delve/tests/t_dlv.cpp
#include "DelveDsp.h"
#include "DelveRender.h"
#include <chrono>
#include <functional>
#include <cstdio>
#include <numeric>

using namespace dlv;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (! (c)) { ++fails; std::printf ("FAIL line %d: ", __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static const double SR = 48000.0;
using P = std::vector<float>;

static P defaults() { P p (kNumParams); auto* t = paramTable(); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = t[i].def; return p; }
static P presetParams (int k) { auto& ps = presets(); return sk::presetValues (ps[(size_t) k], paramTable(), kNumParams); }

struct Out { std::vector<float> L, R; bool finite = true; double peak = 0; };

struct Run
{
    Dsp d;
    P p;
    Run (const P& params, bool exact = false, sk::OutMode m = sk::OutMode::stereo)
    {
        d.prepare (SR);
        d.setOutput (m, 0.0);
        d.setExact (exact);
        p = params;
        d.setParams (p.data());
    }
    void render (double seconds, Out& o, int every = 0, std::function<void()> hook = nullptr)
    {
        const int n = (int) (seconds * SR);
        double out[8];
        for (int i = 0; i < n; ++i)
        {
            if (every && i % every == 0 && hook) hook();
            d.setParams (p.data());
            d.process (0.0, 0.0, out);
            for (int c = 0; c < 8; ++c) if (! std::isfinite (out[c])) o.finite = false;
            o.L.push_back ((float) out[0]); o.R.push_back ((float) out[1]);
            o.peak = std::max (o.peak, std::max (std::abs (out[0]), std::abs (out[1])));
        }
    }
};

static double rms (const std::vector<float>& v, size_t a, size_t b)
{
    b = std::min (b, v.size()); if (b <= a) return 0;
    double s = 0; for (size_t i = a; i < b; ++i) s += (double) v[i] * v[i];
    return std::sqrt (s / (double) (b - a));
}
static double db (double x) { return 20.0 * std::log10 (std::max (1e-12, x)); }

// one-pole low / high split energy (for "how much is below 120 Hz", "above 2 kHz")
static double bandRms (const std::vector<float>& v, size_t a, size_t b, double hz, bool low)
{
    const double c = std::exp (-2.0 * 3.14159265 * hz / SR); double s = 0, acc = 0; size_t n = 0;
    for (size_t i = a; i < std::min (b, v.size()); ++i) { s = c * s + (1 - c) * v[i]; const double y = low ? s : (v[i] - s); acc += y * y; ++n; }
    return n ? std::sqrt (acc / (double) n) : 0;
}

int main()
{
    // ---- 1. every preset and every place renders finite and at a sane level
    {
        double worst = -200, quietest = 1e9; int worstP = 0;
        for (size_t k = 0; k < presets().size(); ++k)
        {
            P p = presetParams ((int) k);
            for (int mode = 0; mode < 3; ++mode)
            {
                P q = p;
                if (mode == 1) q[(size_t) pTension] = 100;
                if (mode == 2) { q[(size_t) pCombat] = 1; }
                Run r (q); Out o; r.render (14, o);
                CHECK (o.finite, "preset %zu mode %d not finite", k, mode);
                CHECK (o.peak < 1.0, "preset %zu mode %d peak %.3f", k, mode, o.peak);
                const double rr = db (rms (o.L, (size_t) (6 * SR), o.L.size()));
                if (mode == 0 && p[(size_t) pCombat] < 0.5f) { if (rr > worst) { worst = rr; worstP = (int) k; } quietest = std::min (quietest, rr); }
            }
        }
        std::printf ("presets: calm RMS from %.1f to %.1f dBFS (loudest preset %d)\n", quietest, worst, worstP);
        CHECK (quietest > -50.0, "a preset is nearly silent: %.1f dB", quietest);
        CHECK (worst < -12.0, "a calm preset is loud: %.1f dB", worst);
    }

    // ---- 2a. the bed alone of every kind sits at about -24 dBFS
    for (int kd = 0; kd < kKinds; ++kd)
    {
        P p = defaults(); p[(size_t) pDry] = 0; p[(size_t) lp (0, lKind)] = (float) kd; p[(size_t) lp (0, lEvRate)] = 0; p[(size_t) lp (0, lEnemy)] = 0; p[(size_t) lp (0, lDread)] = 0;
        Run r (p); Out o; r.render (24, o);
        const double lv = db (rms (o.L, (size_t) (4 * SR), o.L.size()));   // a whole loop (the bed breathes once in it)
        std::printf ("kind %-9s bed %.1f dBFS\n", kKindNames[kd], lv);
        CHECK (std::abs (lv + 24.0) < 1.5, "kind %d bed %.1f dBFS", kd, lv);
    }

    // ---- 2. every place of the default set sounds (all eight kinds), alone
    for (int l = 0; l < kLoc; ++l)
    {
        P p = defaults(); p[(size_t) pLoc] = (float) (l + 1);
        Run r (p); Out o; r.render (10, o);
        const double lv = db (rms (o.L, (size_t) (3 * SR), o.L.size()));
        std::printf ("place %d (%s): %.1f dBFS peak %.2f\n", l + 1, kKindNames[kLocDefs[l].kind], lv, o.peak);
        CHECK (o.finite && lv > -55.0 && lv < -14.0, "place %d level %.1f", l, lv);
    }

    // ---- 3. seamless loop: in exact mode the second and third passes are the same, and the seam is no louder than the signal's own steps
    for (int variant = 0; variant < 3; ++variant)
    {
        P p = defaults();
        p[(size_t) pLoop] = 12.0f;
        p[(size_t) pLoc] = (float) (variant == 0 ? 1 : (variant == 1 ? 6 : 8));
        p[(size_t) pTension] = variant == 0 ? 0.0f : 70.0f;
        if (variant == 2) p[(size_t) pCombat] = 1;
        Run r (p, true);
        const size_t N = (size_t) r.d.loopSamples();
        Out o; r.render (3.0 * (double) N / SR, o);
        double maxDiff = 0, rmsRef = rms (o.L, N, 2 * N);
        for (size_t i = 0; i < N; ++i) maxDiff = std::max (maxDiff, (double) std::abs (o.L[N + i] - o.L[2 * N + i]));
        // the seam: the step from the last sample of the pass to the first of the next, against the largest step inside it
        double seam = std::abs (o.L[2 * N] - o.L[2 * N - 1]), step = 0;
        for (size_t i = N + 1; i < 2 * N - 1; ++i) step = std::max (step, (double) std::abs (o.L[i + 1] - o.L[i]));
        const double lat = (double) r.d.getLatencySamples();
        std::printf ("loop variant %d: N=%zu, pass 2 vs 3 max diff %.2e (rms %.3f), seam step %.2e vs largest step %.2e (latency %g)\n", variant, N, maxDiff, rmsRef, seam, step, lat);
        CHECK (maxDiff < 2e-4, "variant %d: passes differ by %.3e", variant, maxDiff);
        CHECK (seam <= step * 1.05 + 1e-9, "variant %d: seam step %.3e vs %.3e", variant, seam, step);
    }

    // ---- 4. tension: dread adds low end (heartbeat), unease highs, and brings the enemy in
    {
        P a = defaults(); a[(size_t) pLoc] = 2; a[(size_t) pRise] = 1; a[(size_t) pFall] = 1;
        a[lp (1, lKind)] = 0; a[lp (1, lEvRate)] = 0;   // (a cavern with no events: the forest's crickets and the drips both thin out with danger and would hide the unease)
        P b = a; b[(size_t) pTension] = 100;
        Run ra (a), rb (b); Out oa, ob; ra.render (30, oa); rb.render (30, ob);
        const size_t s0 = (size_t) (12 * SR);
        const double lowA = bandRms (oa.L, s0, oa.L.size(), 120, true), lowB = bandRms (ob.L, s0, ob.L.size(), 120, true);
        const double hiA = bandRms (oa.L, s0, oa.L.size(), 2500, false), hiB = bandRms (ob.L, s0, ob.L.size(), 2500, false);
        Dsp::View va, vb; ra.d.fillView (va); rb.d.fillView (vb);
        std::printf ("tension 0 vs 100 (place 2): low %.1f -> %.1f dB, high %.1f -> %.1f dB, dread %.2f -> %.2f, state %s -> %s, enemy sounds %d -> %d\n",
                     db (lowA), db (lowB), db (hiA), db (hiB), va.dread, vb.dread, kStateNames[va.state], kStateNames[vb.state], va.enSeq, vb.enSeq);
        CHECK (vb.dread > 0.9 && va.dread < 0.5, "dread %f %f", va.dread, vb.dread);
        CHECK (vb.state >= sHunted, "state at full tension is %d", vb.state);
        CHECK (vb.enSeq > va.enSeq, "the enemy does not come with tension (%d vs %d)", va.enSeq, vb.enSeq);
        CHECK (db (lowB) > db (lowA) + 0.5, "no more low end with dread");
        CHECK (db (hiB) > db (hiA) + 1.5, "no unease in the highs with dread (%.1f vs %.1f)", db (hiA), db (hiB));
        // the rise is slow, the fall is quicker
        P c = a; c[(size_t) pRise] = 30; c[(size_t) pFall] = 6; c[(size_t) lp (1, lDread)] = 0;
        Run rc (c); Out oc; Dsp::View v1, v2;
        rc.render (1, oc); rc.p[(size_t) pTension] = 100;
        rc.render (10, oc); rc.d.fillView (v1);
        rc.p[(size_t) pTension] = 0; rc.render (10, oc); rc.d.fillView (v2);
        std::printf ("rise 30 s: dread %.2f after 10 s; fall 6 s: %.2f after 10 s more\n", v1.dread, v2.dread);
        CHECK (v1.dread < 0.75 && v1.dread > 0.4, "rise too fast or slow: %f", v1.dread);
        CHECK (v2.dread < v1.dread * 0.6, "fall too slow: %f -> %f", v1.dread, v2.dread);
    }

    // ---- 5. combat: the bed ducks, drums come in, drums fit the loop, the aftermath keeps enemies quiet
    {
        P a = defaults(); a[(size_t) pLoc] = 1; a[(size_t) pDry] = 0;
        P b = a; b[(size_t) pCombat] = 1; b[(size_t) pBpm] = 120; b[(size_t) pDuck] = 100;
        Run ra (a), rb (b); Out oa, ob; ra.render (20, oa); rb.render (20, ob);
        const size_t s0 = (size_t) (8 * SR);
        const double lowA = bandRms (oa.L, s0, oa.L.size(), 150, true), lowB = bandRms (ob.L, s0, ob.L.size(), 150, true);
        Dsp::View vb; rb.d.fillView (vb);
        std::printf ("combat: low band %.1f -> %.1f dB, state %s, dread %.2f\n", db (lowA), db (lowB), kStateNames[vb.state], vb.dread);
        CHECK (vb.state == sCombat, "state %d", vb.state);
        CHECK (db (lowB) > db (lowA) + 3.0, "no drums");
        CHECK (db (rms (ob.L, s0, ob.L.size())) > db (rms (oa.L, s0, oa.L.size())) + 1.0, "combat is not louder than calm");
        // drum rhythm: the low-band envelope has peaks at the tempo (8 steps a bar, 4 beats a bar at 120 = 2 s a bar, so a hit at least every quarter bar)
        std::vector<float> env (ob.L.size());
        double s = 0; const double c = std::exp (-2.0 * 3.14159265 * 120 / SR);
        for (size_t i = 0; i < ob.L.size(); ++i) { s = c * s + (1 - c) * ob.L[i]; env[i] = (float) std::abs (s); }
        int peaks = 0; double thr = 0; for (size_t i = s0; i < env.size(); ++i) thr = std::max (thr, (double) env[i]);
        thr *= 0.5; for (size_t i = s0 + 1; i + 1 < env.size(); ++i) if (env[i] > thr && env[i] >= env[i - 1] && env[i] > env[i + 1]) { ++peaks; i += (size_t) (0.15 * SR); }
        std::printf ("drum peaks in 12 s: %d\n", peaks);
        CHECK (peaks >= 8, "too few drum hits: %d", peaks);
        // events almost stop in combat
        // RESOLVE ends it: switch off and the aftermath keeps the enemy away
        rb.p[(size_t) pCombat] = 0; rb.p[(size_t) pAfter] = 20;
        Out o2; rb.render (6, o2);
        Dsp::View vc; rb.d.fillView (vc);
        std::printf ("after combat: state %s, presence %.2f dread %.2f\n", kStateNames[vc.state], vc.presence, vc.dread);
        CHECK (vc.state == sAftermath, "state %d", vc.state);
        CHECK (vc.presence < 0.05, "the enemy is still here: %f", vc.presence);
    }

    // ---- 6. travel: Fade keeps the level, Door muffles, Cut is immediate; no clicks
    for (int type = 0; type < 4; ++type)
    {
        P a = defaults(); a[(size_t) pLoc] = 1; a[(size_t) pTravel] = (float) type; a[(size_t) pTravelTime] = 4; a[(size_t) pDry] = 0;
        for (int l = 0; l < kLoc; ++l) { a[(size_t) lp (l, lEvRate)] = 0; a[(size_t) lp (l, lEnemy)] = 0; a[(size_t) lp (l, lDread)] = 0; }   // beds only: the steps are the move's own
        Run r (a); Out o; r.render (8, o);
        const size_t t0 = o.L.size();
        r.p[(size_t) pLoc] = 3; r.render (10, o);
        Dsp::View v; r.d.fillView (v);
        double jump = 0, base = 0;
        for (size_t i = 1; i < t0; ++i) base = std::max (base, (double) std::abs (o.L[i] - o.L[i - 1]));
        for (size_t i = o.L.size() - (size_t) (3 * SR); i + 1 < o.L.size(); ++i) base = std::max (base, (double) std::abs (o.L[i + 1] - o.L[i]));   // (the new place can be brighter)
        for (size_t i = t0; i + 1 < o.L.size(); ++i) jump = std::max (jump, (double) std::abs (o.L[i + 1] - o.L[i]));
        const double before = rms (o.L, t0 - (size_t) (2 * SR), t0), mid = rms (o.L, t0 + (size_t) (1.5 * SR), t0 + (size_t) (2.5 * SR)), after = rms (o.L, o.L.size() - (size_t) (2 * SR), o.L.size());
        std::printf ("travel %s: before %.1f mid %.1f after %.1f dB, largest step %.3f (before %.3f), now in place %d travel %.2f\n",
                     kTravelNames[type], db (before), db (mid), db (after), jump, base, v.cur + 1, v.travel);
        CHECK (v.cur == 2 && v.travel >= 0.999, "did not arrive: %d %f", v.cur, v.travel);
        CHECK (o.finite && o.peak < 1.0, "travel peak %f", o.peak);
        if (type == 0) CHECK (mid > std::min (before, after) * 0.55, "fade dips: %.1f dB", db (mid));
        CHECK (jump < std::max (0.02, base * 3.0), "a click in the travel (%s): %f against %f", kTravelNames[type], jump, base);
    }

    // ---- 7. pads: each one sounds, ends, and stays finite
    for (int i = 0; i < 8; ++i)
    {
        P a = defaults(); a[(size_t) pRun] = 1; a[(size_t) pLoc] = 7; a[(size_t) pDry] = 0;
        a[lp (6, lAir)] = 0; a[lp (6, lDrone)] = 0; a[lp (6, lWeight)] = 0; a[lp (6, lEvRate)] = 0; a[lp (6, lEnemy)] = 0; a[lp (6, lDread)] = 0;   // an empty place
        Run r (a); Out o; r.render (0.5, o);
        r.d.command (cmdPad0 + i);
        const size_t t0 = o.L.size();
        r.render (13, o);
        double pk = 0, last = 0; for (size_t j = t0; j < o.L.size(); ++j) { pk = std::max (pk, (double) std::abs (o.L[j])); if (std::abs (o.L[j]) > 1e-4) last = (double) (j - t0) / SR; }
        std::printf ("pad %d %-8s peak %.2f dBFS, lasts %.1f s\n", i, kPadNames[i], db (pk), last);
        CHECK (o.finite && pk > 0.02 && pk < 0.99, "pad %d peak %f", i, pk);
        CHECK (last < 11.0, "pad %d lasts %.1f s", i, last);
    }

    // ---- 8. the same dials and seed sound the same; a new seed does not
    {
        P a = defaults(); a[(size_t) pTension] = 50;
        Run r1 (a), r2 (a); Out o1, o2; r1.render (8, o1); r2.render (8, o2);
        bool same = o1.L == o2.L;
        P b = a; b[(size_t) pSeed] = 8;
        Run r3 (b); Out o3; r3.render (8, o3);
        CHECK (same, "two runs differ");
        CHECK (o3.L != o1.L, "a new seed did not change the sound");
        std::printf ("seeds repeat: %s\n", same ? "yes" : "NO");
    }

    // ---- 9. every output layout, the same engine
    for (int m = 0; m < 4; ++m)
    {
        P a = defaults(); a[(size_t) pTension] = 80; a[(size_t) pLoc] = 2;
        Run r (a, false, (sk::OutMode) m);
        Out o; double chPeak[8] = {};
        r.d.setOutput ((sk::OutMode) m, 0.5);
        double out[8];
        for (int i = 0; i < (int) (12 * SR); ++i) { r.d.setParams (r.p.data()); r.d.process (0, 0, out); for (int c = 0; c < 8; ++c) { if (! std::isfinite (out[c])) o.finite = false; chPeak[c] = std::max (chPeak[c], std::abs (out[c])); } }
        std::printf ("layout %d: peaks", m); for (int c = 0; c < 8; ++c) std::printf (" %.2f", chPeak[c]); std::printf ("\n");
        CHECK (o.finite, "layout %d not finite", m);
        if (m == 2 || m == 3) { int used = 0; for (int c = 0; c < (m == 2 ? 6 : 8); ++c) if (c != 3 && chPeak[c] > 0.003) ++used; CHECK (used >= (m == 2 ? 4 : 6), "layout %d only %d channels used", m, used); }
        if (m == 0 || m == 1) CHECK (chPeak[2] == 0 && chPeak[4] == 0, "a stereo layout writes the surround channels");
    }

    // ---- 10. fuzz: random dials, no NaN, no overs
    {
        sk::Rng rng; rng.seed (99);
        auto* t = paramTable();
        for (int trial = 0; trial < 40; ++trial)
        {
            P a = defaults();
            for (int i = 0; i < kNumParams; ++i)
            {
                if (t[i].kind == 0) a[(size_t) i] = (float) rng.range (t[i].lo, t[i].hi);
                else if (t[i].kind == 1) a[(size_t) i] = rng.chance (0.5) ? 1.0f : 0.0f;
                else a[(size_t) i] = (float) rng.below ((int) t[i].hi + 1);
            }
            a[(size_t) pLoop] = (float) rng.range (8, 40);
            Run r (a); Out o; r.render (6, o);
            if (rng.chance (0.5)) { r.p[(size_t) pLoc] = (float) (1 + rng.below (8)); r.render (6, o); }
            CHECK (o.finite, "fuzz %d not finite", trial);
            CHECK (o.peak < 1.001, "fuzz %d peak %f", trial, o.peak);
        }
    }

    // ---- 10b. the exports: four loops of one length that loop, and eight one-shots
    {
        P a = defaults(); a[(size_t) pLoop] = 10.0f;
        std::atomic<bool> never { false };
        size_t len = 0; double rmsS[kLoopStates] = {};
        for (int s = 0; s < kLoopStates; ++s)
        {
            std::vector<float> L, R;
            const bool ok = renderLoop (a, SR, 1, s, never, L, R);
            CHECK (ok, "loop %d not rendered", s);
            if (s == 0) len = L.size();
            CHECK (L.size() == len && len == (size_t) (10.0 * SR), "loop %d has %zu samples", s, L.size());
            double step = 0; for (size_t i = 1; i + 1 < L.size(); ++i) step = std::max (step, (double) std::abs (L[i + 1] - L[i]));
            const double seam = std::abs (L[0] - L.back());
            rmsS[s] = rms (L, 0, L.size());
            bool fin = true; for (float x : L) if (! std::isfinite (x)) fin = false;
            double pk = 0; for (float x : L) pk = std::max (pk, (double) std::abs (x));
            std::printf ("export %-13s: %zu samples, rms %.1f dB, peak %.2f, seam %.1e vs step %.1e\n", kLoopNames[s], L.size(), db (rmsS[s]), pk, seam, step);
            CHECK (fin && pk < 1.0, "loop %d finite %d peak %f", s, fin, pk);
            CHECK (seam <= step * 1.05 + 1e-9, "loop %d seam %.2e vs %.2e", s, seam, step);
        }
        CHECK (rmsS[loopCombat] > rmsS[loopCalm] * 1.2, "combat loop is not bigger than calm");
        CHECK (rmsS[loopTense] > rmsS[loopCalm] * 0.9, "tense loop is quieter than calm");
        for (int pd = 0; pd < 8; ++pd)
        {
            std::vector<float> L, R;
            const bool ok = renderPad (a, SR, 1, pd, never, L, R);
            double pk = 0; for (float x : L) pk = std::max (pk, (double) std::abs (x));
            std::printf ("export one-shot %-8s: %.1f s, peak %.2f\n", kPadNames[pd], (double) L.size() / SR, pk);
            CHECK (ok && pk > 0.02 && pk < 1.0 && L.size() > (size_t) (0.2 * SR), "one-shot %d: %d peak %f", pd, ok, pk);
        }
    }

    // ---- 12. 1.5: every creature, alone in a place at full tension, sounds and stays sane
    for (int en = 1; en < kEnemies; ++en)
    {
        P p = defaults(); p[(size_t) pLoc] = 1; p[(size_t) pTension] = 100; p[(size_t) pRise] = 1;
        p[lp (0, lEnemy)] = (float) en; p[lp (0, lEvRate)] = 0;
        Run r (p); Out o; r.render (30, o);
        Dsp::View v; r.d.fillView (v);
        std::printf ("creature %-10s: %d sounds, peak %.2f, rms %.1f dB\n", kEnemyNames[en], v.enSeq, o.peak, db (rms (o.L, (size_t) (4 * SR), o.L.size())));
        CHECK (o.finite && o.peak < 1.0, "creature %d peak %f", en, o.peak);
        CHECK (v.enSeq > 0, "creature %d made no sound", en);
        P q = p; q[(size_t) pCombat] = 1;
        Run rc (q); Out oc; rc.render (12, oc);
        CHECK (oc.finite && oc.peak < 1.0, "creature %d in combat peak %f", en, oc.peak);
    }

    // ---- 13. 1.5: every event kind on its own fires and stays sane
    for (int ek = 1; ek < kEvents; ++ek)
    {
        P p = defaults(); p[(size_t) pLoc] = 1; p[lp (0, lEvKind)] = (float) ek; p[lp (0, lEvRate)] = 30; p[lp (0, lEnemy)] = 0; p[lp (0, lDread)] = 0;
        Run r (p); Out o; r.render (12, o);
        Dsp::View v; r.d.fillView (v);
        std::printf ("event %-9s: %d in 12 s, peak %.2f\n", kEventNames[ek], v.evSeq, o.peak);
        CHECK (o.finite && o.peak < 1.0 && v.evSeq > 0, "event kind %d: %d events, peak %f", ek, v.evSeq, o.peak);
    }

    // ---- 14. 1.5: the textured terrains loop exactly too (rain, surf, a tavern, a forest at night, the tower)
    for (int kd : { 4, 5, 10, 2, 12, 15 })
    {
        P p = defaults(); p[(size_t) pLoop] = 10.0f; p[(size_t) pLoc] = 1; p[lp (0, lKind)] = (float) kd; p[lp (0, lAir)] = 80;
        Run r (p, true);
        const size_t N = (size_t) r.d.loopSamples();
        Out o; r.render (3.0 * (double) N / SR, o);
        double maxDiff = 0; for (size_t i = 0; i < N; ++i) maxDiff = std::max (maxDiff, (double) std::abs (o.L[N + i] - o.L[2 * N + i]));
        double seam = std::abs (o.L[2 * N] - o.L[2 * N - 1]), step = 0;
        for (size_t i = N + 1; i < 2 * N - 1; ++i) step = std::max (step, (double) std::abs (o.L[i + 1] - o.L[i]));
        std::printf ("loop %-13s: pass 2 vs 3 max diff %.2e, seam %.2e vs step %.2e\n", kKindNames[kd], maxDiff, seam, step);
        CHECK (o.finite && maxDiff < 2e-4, "kind %d: passes differ by %.3e", kd, maxDiff);
        CHECK (seam <= step * 1.05 + 1e-9, "kind %d seam %.3e vs %.3e", kd, seam, step);
    }

    // ---- 15. 1.5: Bloodied darkens the mix, rings, and the heart beats through the fight
    {
        P a = defaults(); a[(size_t) pLoc] = 1; a[(size_t) pCombat] = 1;
        P b = a; b[(size_t) pBloodied] = 1;
        Run ra (a), rb (b); Out oa, ob; ra.render (14, oa); rb.render (14, ob);
        const size_t s0 = (size_t) (5 * SR);
        // the highs above 2.5 kHz (the ring is in them too, but quiet: about -47 dBFS)
        // (as a share of the whole: the heart that comes in with it adds a lot of low end)
        auto mid = [&] (const Out& o) { return bandRms (o.L, s0, o.L.size(), 2500, false) / std::max (1e-9, rms (o.L, s0, o.L.size())); };
        Dsp::View va, vb; ra.d.fillView (va); rb.d.fillView (vb);
        std::printf ("bloodied: share above 2.5 kHz %.1f -> %.1f dB, peak %.2f -> %.2f, view blood %.2f\n", db (mid (oa)), db (mid (ob)), oa.peak, ob.peak, vb.blood);
        CHECK (ob.finite && ob.peak < 1.0, "bloodied peak %f", ob.peak);
        CHECK (db (mid (ob)) < db (mid (oa)) - 2.0, "bloodied is not darker");
        CHECK (vb.blood > 0.9f, "view blood %f", vb.blood);
        // the heart: in combat, bloodied adds low thumps on its own grid (count the 40-60 Hz energy with no drums: Combat Level all the way down)
        P c = a; c[(size_t) pCombatLevel] = -60; P d2 = c; d2[(size_t) pBloodied] = 1;
        Run rc (c), rd (d2); Out oc, od; rc.render (10, oc); rd.render (10, od);
        const double lc = bandRms (oc.L, s0, oc.L.size(), 90, true), ld = bandRms (od.L, s0, od.L.size(), 90, true);
        std::printf ("bloodied heart in combat: low %.1f -> %.1f dB\n", db (lc), db (ld));
        CHECK (db (ld) > db (lc) + 2.0, "no heartbeat when bloodied in combat");
    }

    // ---- 16. 1.5: Rest: state RESTING, no creature, a fire
    {
        P a = defaults(); a[(size_t) pLoc] = 2; a[(size_t) pTension] = 80; a[(size_t) pRise] = 1; a[(size_t) pFall] = 1;
        P b = a; b[(size_t) pRest] = 1;
        Run ra (a), rb (b); Out oa, ob; ra.render (25, oa);
        rb.render (25, ob);
        Dsp::View va, vb; ra.d.fillView (va); rb.d.fillView (vb);
        const int e0 = vb.enSeq; Out ob2; rb.render (15, ob2); Dsp::View vb2; rb.d.fillView (vb2);
        std::printf ("rest: state %s -> %s, dread %.2f -> %.2f, creature sounds in 15 s at rest %d, peak %.2f\n",
                     kStateNames[va.state], kStateNames[vb.state], va.dread, vb.dread, vb2.enSeq - e0, ob.peak);
        CHECK (vb.state == sResting, "rest state %d", vb.state);
        CHECK (vb.dread < 0.1f, "rest dread %f", vb.dread);
        CHECK (vb2.enSeq == e0, "a creature at rest: %d", vb2.enSeq - e0);
        CHECK (ob.finite && ob.peak < 1.0, "rest peak %f", ob.peak);
        P c = b; c[(size_t) pCombat] = 1; Run rc (c); Out oc; rc.render (3, oc); Dsp::View vc; rc.d.fillView (vc);
        CHECK (vc.state == sCombat, "combat does not override rest: %d", vc.state);
    }

    // ---- 17. 1.5: rounds: later rounds are louder and hit more often
    {
        P a = defaults(); a[(size_t) pLoc] = 1; a[(size_t) pCombat] = 1; a[(size_t) pRoundSwell] = 100;
        P b = a; b[(size_t) pRound] = 9;
        Run ra (a), rb (b); Out oa, ob; ra.render (14, oa); rb.render (14, ob);
        const size_t s0 = (size_t) (5 * SR);
        auto hits = [&] (const Out& o) { int n = 0; double env = 0, prev = 0; for (size_t i = s0; i < o.L.size(); ++i) { env = std::max (std::abs ((double) o.L[i]), env * 0.9995); if (env > 0.12 && prev <= 0.12) ++n; prev = env; } return n; };
        const double la = db (rms (oa.L, s0, oa.L.size())), lb = db (rms (ob.L, s0, ob.L.size()));
        // (the onsets merge as the drums thicken, so the clang of iron is counted in the highs instead)
        const double ha = db (bandRms (oa.L, s0, oa.L.size(), 2500, false)), hb = db (bandRms (ob.L, s0, ob.L.size(), 2500, false));
        std::printf ("rounds 1 vs 9: %.1f -> %.1f dB, highs %.1f -> %.1f dB, onsets %d -> %d, peak %.2f\n", la, lb, ha, hb, hits (oa), hits (ob), ob.peak);
        CHECK (ob.finite && ob.peak < 1.0, "round 9 peak %f", ob.peak);
        CHECK (lb > la + 1.0, "round 9 not louder (%.1f vs %.1f)", la, lb);
        CHECK (hb > ha + 1.0, "round 9 no harsher (%.1f vs %.1f)", ha, hb);
    }

    // ---- 18. 1.5: the commands (initiative, round, victory) sound, stay finite, and victory ends the fight
    for (int cmd : { (int) cmdInitiative, (int) cmdRound, (int) cmdVictory })
    {
        P a = defaults(); a[(size_t) pRun] = 1; a[(size_t) pLoc] = 7; a[(size_t) pDry] = 0;
        a[lp (6, lAir)] = 0; a[lp (6, lDrone)] = 0; a[lp (6, lWeight)] = 0; a[lp (6, lEvRate)] = 0; a[lp (6, lEnemy)] = 0; a[lp (6, lDread)] = 0;
        Run r (a); Out o; r.render (0.5, o);
        r.d.command (cmd);
        const size_t t0 = o.L.size(); r.render (6, o);
        double pk = 0; for (size_t j = t0; j < o.L.size(); ++j) pk = std::max (pk, (double) std::abs (o.L[j]));
        Dsp::View v; r.d.fillView (v);
        std::printf ("command %d: peak %.2f dBFS, state %s\n", cmd, db (pk), kStateNames[v.state]);
        CHECK (o.finite && pk > 0.02 && pk < 0.99, "command %d peak %f", cmd, pk);
    }
    {
        P a = defaults(); a[(size_t) pCombat] = 1; Run r (a); Out o; r.render (4, o);
        r.p[(size_t) pCombat] = 0; r.d.command (cmdVictory); r.render (2, o);
        Dsp::View v; r.d.fillView (v);
        CHECK (v.state == sAftermath && o.finite && o.peak < 1.0, "victory: state %d peak %f", v.state, o.peak);
    }

    // ---- 11. cost
    {
        P a = defaults(); a[(size_t) pTension] = 100; a[(size_t) pCombat] = 1; a[(size_t) pLoc] = 8; a[(size_t) pLoop] = 40;
        Run r (a); Out o;
        const auto t0 = std::chrono::steady_clock::now();
        r.render (20, o);
        r.p[(size_t) pLoc] = 3; r.render (4, o);   // two places at once
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("cost: %.1f x real time (worst case: combat, full tension, a Horde, 40 s loop, during a travel)\n", 24.0 / sec);
        CHECK (24.0 / sec > 8.0, "too slow: %.1f x", 24.0 / sec);
    }

    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
