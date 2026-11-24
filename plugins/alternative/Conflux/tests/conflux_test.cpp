// Offline test for the Conflux engine (plain C++), Conflux 1.2 to 1.4.
// g++ -std=c++17 -O2 -Wall -I Common/Source/SummonerKit -I plugins/alternative/Conflux/Source plugins/alternative/Conflux/tests/conflux_test.cpp -o conflux_test
#include <random>
#include "ConfluxDsp.h"
#include "ConfluxDivine.h"
#include <chrono>
#include <cstring>
#include <cstdio>
#include <vector>

using namespace cfx;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static const double SR = 48000.0;
static const double CEIL = dbToLin (-1.0) + 1e-6;

struct Src
{
    sk::Rng r; double ph = 0; long n = 0;
    explicit Src (unsigned s) { r.seed (s); }
    void next (double sr, double& l, double& rr)
    {
        // a pulse train of noisy hits over a low tone, with gaps
        const double t = (double) n++ / sr;
        const double beat = std::fmod (t, 0.5);
        const double env = std::exp (-beat * 14.0);
        ph += 110.0 * sk::twoPi / sr;
        const double s = 0.5 * env * (std::sin (ph) + 0.6 * r.bip());
        const bool gap = std::fmod (t, 6.0) > 4.5;
        l = gap ? 0.0 : s; rr = gap ? 0.0 : s * 0.9 + 0.05 * r.bip() * env;
    }
};

struct Result { double peak = 0, rms = 0; bool bad = false; double us = 0; };

static Result run (Dsp& d, double secs, unsigned seed, std::vector<float>* keep = nullptr)
{
    Src s (seed); Result R; double out[8];
    const long n = (long) (secs * SR);
    double acc = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (long i = 0; i < n; ++i)
    {
        double l, r; s.next (SR, l, r);
        d.process (l, r, out);
        for (int c = 0; c < 8; ++c) if (! std::isfinite (out[c])) R.bad = true;
        R.peak = std::max (R.peak, std::max (std::abs (out[0]), std::abs (out[1])));
        acc += out[0] * out[0];
        if (keep) { keep->push_back ((float) out[0]); keep->push_back ((float) out[1]); }
    }
    auto t1 = std::chrono::steady_clock::now();
    R.us = std::chrono::duration<double, std::micro> (t1 - t0).count() / (double) n;
    R.rms = std::sqrt (acc / (double) n);
    return R;
}

static std::vector<float> defaults()
{
    std::vector<float> v (kNumParams);
    for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def;
    v[(size_t) pMatch] = 0.0f;      // the structure tests compare against the dry input: Match Loudness has its own check below
    return v;
}
static void ring (std::vector<float>& v, std::initializer_list<int> inv)
{
    for (int s = 0; s < kSlots; ++s) v[(size_t) (pSlot0 + s)] = 0;
    int s = 0;
    for (int i : inv) v[(size_t) (pSlot0 + s++)] = (float) (i + 1);
}
static void lane (std::vector<float>& v, std::initializer_list<int> inv)
{
    for (int s = 0; s < kLanes; ++s) v[(size_t) (pLane0 + s)] = 0;
    int s = 0;
    for (int i : inv) v[(size_t) (pLane0 + s++)] = (float) (i + 1);
}
static double relDiff (const std::vector<float>& a, const std::vector<float>& b)
{
    double diff = 0, ref = 1e-9;
    for (size_t i = 0; i < a.size() && i < b.size(); ++i) { diff += std::abs (a[i] - b[i]); ref += std::abs (a[i]); }
    return diff / ref;
}
static std::vector<float> render (const std::vector<float>& v, double secs, unsigned src, unsigned seed = 12345u)
{
    std::vector<float> out;
    Dsp d; d.prepare (SR); d.regenerate (seed); d.setParams (v.data()); run (d, secs, src, &out);
    return out;
}
// rms of the left output for a stereo sine through an empty ring
static double sineRms (const std::vector<float>& v, double hz, double amp = 0.1, double* rmsR = nullptr)
{
    Dsp d; d.prepare (SR); d.setParams (v.data());
    double out[8], a = 0, b = 0; long n = 0;
    for (long i = 0; i < (long) (1.0 * SR); ++i)
    {
        const double x = amp * std::sin (sk::twoPi * hz * i / SR);
        d.process (x, x, out);
        if (i > (long) (0.3 * SR)) { a += out[0] * out[0]; b += out[1] * out[1]; ++n; }
    }
    if (rmsR) *rmsR = std::sqrt (b / n);
    return std::sqrt (a / n);
}
static const char* skeletonNote (int inv)
{
    return inv >= iHalt ? " (check: still the pass-through skeleton?)" : "";
}

int main()
{
    // Match Loudness: a Void + Echo + Veil ring is quieter than the input without it, and within 2 dB of it with it
    {
        auto v = defaults(); ring (v, { iVoid, iEcho, iVeil });
        std::vector<float> off, on;
        v[(size_t) pMatch] = 0.0f; { Dsp d; d.prepare (SR); d.setParams (v.data()); run (d, 6.0, 3, &off); }
        v[(size_t) pMatch] = 1.0f; { Dsp d; d.prepare (SR); d.setParams (v.data()); run (d, 6.0, 3, &on); }
        auto rmsOf = [] (const std::vector<float>& x) { double s = 0; for (size_t i = 4 * 48000 / 1 * 2 / 2; i < x.size(); i += 2) s += (double) x[i] * x[i]; return std::sqrt (s / ((x.size() - 192000) / 2)); };
        Src src (3); double a = 0, n = 0; for (long i = 0; i < (long) (6.0 * SR); ++i) { double l, r; src.next (SR, l, r); if (i >= 4 * 48000) { a += l * l; n += 1; } }
        const double inR = std::sqrt (a / n), dOff = 20 * std::log10 (rmsOf (off) / inR), dOn = 20 * std::log10 (rmsOf (on) / inR);
        std::printf ("Match Loudness: Void + Echo + Veil is %+.1f dB against the input without it, %+.1f dB with it\n", dOff, dOn);
        CHECK (std::abs (dOn) < 2.5, "Match Loudness: the ring comes within 2.5 dB of the input (%+.1f)", dOn);
    }
    // Match Loudness on WIDE input (1.19.3: it measured a mono sum, which reads far too low for wide or out-of-phase material): independent noise on L and R,
    // and the same noise with R inverted; the output stays within 2.5 dB of the input's per-channel level, with and without a ring that loses level
    {
        for (int mode = 0; mode < 3; ++mode)
        {
            auto v = defaults(); ring (v, { iVoid, iEcho, iVeil }); v[(size_t) pMatch] = 1.0f;
            Dsp d; d.prepare (SR); d.setParams (v.data());
            std::mt19937 rg (11); std::uniform_real_distribution<double> u (-1, 1);
            double ai = 0, ao = 0; long n = 0, cnt = 0; double out[8];
            for (long i = 0; i < (long) (8.0 * SR); ++i)
            {
                const double a = 0.2 * u (rg), b = 0.2 * u (rg);
                const double l = a, r = mode == 0 ? b : (mode == 1 ? -a : a);   // 0 independent, 1 out of phase, 2 mono
                d.process (l, r, out);
                if (i >= (long) (6.0 * SR)) { ai += 0.5 * (l * l + r * r); ao += 0.5 * (out[0] * out[0] + out[1] * out[1]); ++n; }
                (void) cnt;
            }
            const double dB = 10 * std::log10 (ao / ai);
            std::printf ("Match Loudness, %s input: output %+.1f dB against the input\n", mode == 0 ? "wide (independent L and R)" : (mode == 1 ? "out-of-phase" : "mono"), dB);
            CHECK (std::abs (dB) < 2.5, "Match Loudness on %s input within 2.5 dB (%+.1f)", mode == 0 ? "wide" : (mode == 1 ? "out-of-phase" : "mono"), dB);
        }
    }
    // 1. each Invocation alone, defaults
    for (int inv = 0; inv < kNumInv; ++inv)
    {
        Dsp d; d.prepare (SR); auto v = defaults(); ring (v, { inv });
        d.setParams (v.data());
        const auto R = run (d, 8.0, 1);
        std::printf ("%-14s peak %.3f rms %.3f  %.2f us/sample\n", kInvNames[inv], R.peak, R.rms, R.us);
        CHECK (! R.bad, "%s: NaN or Inf", kInvNames[inv]);
        CHECK (R.peak <= CEIL, "%s: peak %.3f over ceiling", kInvNames[inv], R.peak);
        CHECK (R.rms > 0.005, "%s: silent", kInvNames[inv]);
    }

    // 2. all presets, 12 s each
    for (size_t p = 0; p < presets().size(); ++p)
    {
        Dsp d; d.prepare (SR);
        const auto v = sk::presetValues (presets()[p], kParams, kNumParams);
        d.setParams (v.data());
        const auto R = run (d, 12.0, 2);
        std::printf ("preset %-24s peak %.3f rms %.3f  %.2f us/sample\n", presets()[p].name, R.peak, R.rms, R.us);
        CHECK (! R.bad, "preset %s: NaN or Inf", presets()[p].name);
        CHECK (R.peak <= CEIL, "preset %s: peak %.3f", presets()[p].name, R.peak);
        CHECK (R.rms > 0.003, "preset %s: silent", presets()[p].name);
    }
    CHECK (sizeof (kCategories) / sizeof (kCategories[0]) == presets().size(), "kCategories has %d entries for %d presets",
           (int) (sizeof (kCategories) / sizeof (kCategories[0])), (int) presets().size());
    for (const auto& sa : sacraments())
        for (int k = 0; k < sa.n; ++k) CHECK (sa.parts[k] >= 0 && sa.parts[k] < kNumInv, "sacrament %s: bad part", sa.name);

    // 3. everything at maximum / minimum / Sigils at full depth, full ring of 12 + lane of 3 (two Rituals cover all 19)
    for (int rit = 0; rit < 2; ++rit)
        for (int pass = 0; pass < 3; ++pass)
        {
            Dsp d; d.prepare (SR); auto v = defaults();
            if (rit == 0) { ring (v, { iCorr, iEcho, iVoid, iMany, iDist, iDisp, iVeil, iFrag, iSupp, iHalt, iStammer, iRend }); lane (v, { iStill, iClang, iAether }); }
            else          { ring (v, { iOrbit, iTremor, iReson, iGate, iAether, iClang, iStill, iRend, iStammer, iHalt, iVoid, iEcho }); lane (v, { iCorr, iFrag, iMany }); }
            for (int i = pVdDepth; i <= pGtFlip; ++i)
                v[(size_t) i] = pass == 0 ? kParams[i].hi : (pass == 1 ? kParams[i].lo : kParams[i].def);
            v[pSpTarget] = pass == 2 ? 3 : 0;
            if (pass == 2)
                for (int s = 0; s < kSigils; ++s)
                    for (int k = 0; k < 3; ++k) { v[(size_t) sigTargetParam (s, k)] = (float) (1 + (s * 11 + k * 29) % kNumTargets); v[(size_t) sigDepthParam (s, k)] = (k & 1) ? -100.0f : 100.0f; }
            d.setParams (v.data());
            const auto R = run (d, 10.0, 3);
            std::printf ("extreme ritual %d pass %d peak %.3f rms %.3f  %.2f us/sample\n", rit, pass, R.peak, R.rms, R.us);
            CHECK (! R.bad, "extreme %d/%d: NaN or Inf", rit, pass);
            CHECK (R.peak <= CEIL, "extreme %d/%d: peak %.3f", rit, pass, R.peak);
        }

    // 4. random settings fuzz (rings, knobs, bindings, Sigils with shapes / sync / targets, macros, pad, tempo)
    {
        sk::Rng rr; rr.seed (99);
        for (int k = 0; k < 60; ++k)
        {
            Dsp d; d.prepare (SR); std::vector<float> v (kNumParams);
            for (int i = 0; i < kNumParams; ++i)
            {
                const auto& I = kParams[i];
                float x = (float) (I.lo + (I.hi - I.lo) * rr.uni());
                if (I.kind == 1) x = rr.chance (0.5) ? 1.0f : 0.0f;
                if (I.kind == 2) x = (float) rr.below ((int) I.hi + 1);
                v[(size_t) i] = x;
            }
            v[pCeiling] = -1.0f;
            d.setTransport (60.0 + 120.0 * rr.uni(), 3.0 * rr.uni(), rr.chance (0.5));
            d.setParams (v.data());
            const auto R = run (d, 5.0, 4 + (unsigned) k);
            CHECK (! R.bad, "fuzz %d: NaN or Inf", k);
            CHECK (R.peak <= CEIL, "fuzz %d: peak %.3f", k, R.peak);
        }
        std::printf ("fuzz: 60 random Rituals done\n");
    }

    // 5. seeds repeat, and differ between seeds
    {
        auto v = defaults(); ring (v, { iCorr, iEcho, iMany, iFrag, iVoid, iRend, iStill });
        v[pSg2T1] = (float) targetIndex (pVlHide); v[pSg2D1] = 50;
        const auto a = render (v, 3.0, 5, 7), b = render (v, 3.0, 5, 7), c = render (v, 3.0, 5, 8);
        CHECK (a == b, "same seed gave different audio");
        CHECK (a != c, "different seeds gave identical audio");
        std::printf ("seeds: repeat %s, differ %s\n", a == b ? "ok" : "NO", a != c ? "ok" : "NO");
    }

    // 6. silence after sound: tails die away (no self-oscillation) in a full ring at defaults
    {
        Dsp d; d.prepare (SR); auto v = defaults();
        ring (v, { iCorr, iEcho, iVoid, iMany, iVeil, iSupp, iHalt, iStammer, iRend, iStill, iClang, iAether });
        lane (v, { iReson, iOrbit, iTremor });
        d.setParams (v.data());
        Src s (6); double out[8], l, r;
        for (long i = 0; i < (long) (4 * SR); ++i) { s.next (SR, l, r); d.process (l, r, out); }
        double tail = 0;
        for (long i = 0; i < (long) (40 * SR); ++i)
        {
            d.process (0.0, 0.0, out);
            if (i > (long) (30 * SR)) tail = std::max (tail, std::max (std::abs (out[0]), std::abs (out[1])));
        }
        std::printf ("tail 30-40 s after the sound: %.5f (%.1f dB)\n", tail, 20 * std::log10 (std::max (tail, 1e-9)));
        CHECK (tail < 0.01, "tail still %.4f after 30 s", tail);
    }

    // 7. Bindings: each one changes the sound when both Invocations stand, and does nothing with a side missing
    for (int b = 0; b < kBinds; ++b)
    {
        const int from = kBindDefs[b].from, to = kBindDefs[b].to;
        auto v = defaults(); ring (v, { from, to, iSupp, iVeil });
        for (int i = 0; i < kBinds; ++i) v[(size_t) (pBind0 + i)] = 0;
        v[pHtUseSeq] = 1; v[pHtSeq] = 0x0F0F; v[pHtStop] = 0.1f; v[pHtWind] = 0.1f;   // the Halt slows now and then
        v[pFgSource] = 60;                                                            // grains may come from the ghosts
        if (b == 20) v[pSlFreeze] = 1;                                                // Stillness holds something
        if (b == 17) { v[pSpThresh] = -35; v[pSpRatio] = 8; }                          // Suppression has weight
        const auto off = render (v, 8.0, 7);
        v[(size_t) (pBind0 + b)] = 1;
        const auto on = render (v, 8.0, 7);
        const double rd = relDiff (off, on);
        // a side missing: the other Invocation replaced by one that is not part of this Binding
        auto w = v;
        {
            const int cand[4] = { iSupp, iVeil, iDisp, iGate };
            int others[2], no = 0;
            for (int c : cand) if (c != from && c != to && no < 2) others[no++] = c;
            ring (w, { from, others[0], others[1] });
        }
        auto w0 = w; w0[(size_t) (pBind0 + b)] = 0;
        const auto m1 = render (w, 3.0, 8), m0 = render (w0, 3.0, 8);
        std::printf ("binding %-30s changes the sound by %7.3f %%, one side missing: %s\n", kBindDefs[b].name, 100.0 * rd, m1 == m0 ? "no effect" : "CHANGES");
        CHECK (rd > 0.001, "binding %s has no effect%s", kBindDefs[b].name, std::max (from, to) >= iHalt ? skeletonNote (std::max (from, to)) : "");
        CHECK (m1 == m0, "binding %s changed the sound with %s missing", kBindDefs[b].name, kInvNames[to]);
    }

    // 8. Sigils
    {
        // Tide on a sync division: one cycle per 1/4 at 120 BPM (free tempo) = 0.5 s; on the host at 90 BPM = 0.667 s
        for (int host = 0; host < 2; ++host)
        {
            auto v = defaults(); ring (v, { iVeil });
            v[pSg5Sync] = 3; v[pSyncHost] = host ? 1.0f : 0.0f; v[pBpm] = 120;
            Dsp d; d.prepare (SR); d.setParams (v.data());
            if (host) d.setTransport (90.0, 0.0, true);
            double out[8], last = d.sigilValue (5); long lastUp = -1; double sumP = 0; int nP = 0;
            for (long i = 0; i < (long) (6 * SR); ++i)
            {
                d.process (0.0, 0.0, out);
                const double x = d.sigilValue (5);
                if (last < 0.5 && x >= 0.5) { if (lastUp >= 0) { sumP += (double) (i - lastUp) / SR; ++nP; } lastUp = i; }
                last = x;
            }
            const double per = nP ? sumP / nP : 0.0, want = host ? 60.0 / 90.0 : 0.5;
            std::printf ("tide at 1/4, %s: period %.4f s (want %.4f)\n", host ? "host 90 BPM" : "free 120 BPM", per, want);
            CHECK (std::abs (per - want) < 2.0 * kCtl / SR, "tide period %.4f, want %.4f", per, want);
            View vw; d.fillView (vw);
            CHECK (vw.playing == (host == 1) && std::abs (vw.bpm - (host ? 90.0 : 120.0)) < 0.01, "view clock wrong (playing %d bpm %.1f)", (int) vw.playing, vw.bpm);
        }
        // Hunger rises in silence and falls in sound
        {
            auto v = defaults(); ring (v, { iVeil }); v[pSg1Rate] = 50;
            Dsp d; d.prepare (SR); d.setParams (v.data());
            double out[8];
            for (long i = 0; i < (long) (3 * SR); ++i) d.process (0.0, 0.0, out);
            const double up = d.sigilValue (1);
            Src s (21); double l, r;
            for (long i = 0; i < (long) (1 * SR); ++i) { s.next (SR, l, r); d.process (l * 2, r * 2, out); }
            const double down = d.sigilValue (1);
            std::printf ("hunger: after 3 s of silence %.3f, after 1 s of sound %.3f\n", up, down);
            CHECK (up > 0.75 && down < up - 0.1, "hunger did not rise in silence / fall in sound (%.3f, %.3f)", up, down);
        }
        // the Eclipse gates the others: with Eclipse Gate 100, Whisper's push is held to the Eclipse's opening
        {
            auto v = defaults(); ring (v, { iVeil });
            v[pSg2T1] = (float) targetIndex (pVlHide); v[pSg2D1] = 100; v[pSg2Rate] = 80;
            v[pSg3Rate] = 30; v[pEclGate] = 100; v[pVlHide] = 50;
            Dsp d; d.prepare (SR); d.setParams (v.data());
            double out[8], worstClosed = 0, bestOpen = 0;
            for (long i = 0; i < (long) (30 * SR); ++i)
            {
                d.process (0.0, 0.0, out);
                if (i % kCtl) continue;
                const double ecl = d.sigilValue (3), dev = std::abs (d.effective (pVlHide) - 50.0);
                if (ecl < 0.02) worstClosed = std::max (worstClosed, dev);
                if (ecl > 0.95) bestOpen = std::max (bestOpen, dev);
            }
            std::printf ("eclipse gate: push while closed %.2f, while open %.2f\n", worstClosed, bestOpen);
            CHECK (worstClosed < 1.5 && bestOpen > 10.0, "eclipse gate does not gate (%.2f closed, %.2f open)", worstClosed, bestOpen);
        }
        // shapes: Step has 8 levels at most, Curve follows the Scribe points, Random is not the Smooth wave
        {
            auto v = defaults(); ring (v, { iVeil });
            v[pSg5Sync] = 0; v[pSg5Rate] = 60;
            for (int i = 0; i < 8; ++i) v[(size_t) (pSgCurve0 + i)] = (i & 1) ? 90.0f : 10.0f;
            double vals[4][4096]; int n = 0;
            for (int shape = 0; shape < 4; ++shape)
            {
                v[pSg5Shape] = (float) shape;
                Dsp d; d.prepare (SR); d.setParams (v.data()); double out[8]; n = 0;
                for (long i = 0; i < 4096L * kCtl; ++i) { d.process (0.0, 0.0, out); if (i % kCtl == 0) vals[shape][n++] = d.sigilValue (5); }
            }
            std::vector<double> lv;
            for (int i = 0; i < n; ++i) { bool seen = false; for (double x : lv) if (std::abs (x - vals[2][i]) < 1e-9) seen = true; if (! seen) lv.push_back (vals[2][i]); }
            double cmn = 1, cmx = 0, rdiff = 0;
            for (int i = 0; i < n; ++i) { cmn = std::min (cmn, vals[3][i]); cmx = std::max (cmx, vals[3][i]); rdiff += std::abs (vals[1][i] - vals[0][i]); }
            std::printf ("sigil shapes: step levels %d, curve range %.2f..%.2f, random vs smooth mean diff %.3f\n", (int) lv.size(), cmn, cmx, rdiff / n);
            CHECK (lv.size() <= 8 && lv.size() >= 3, "step shape gave %d levels", (int) lv.size());
            CHECK (cmn < 0.2 && cmx > 0.8, "curve shape does not follow the points");
            CHECK (rdiff / n > 0.05, "random shape looks like smooth");
        }
        // the Augur Sigil follows an Omen, and is 0 when its Invocation is absent
        {
            auto v = defaults(); ring (v, { iVoid }); v[pSgOmenSrc] = 1 + 2 * iEcho; v[pSg6Rate] = 80;
            Dsp d; d.prepare (SR); d.setParams (v.data()); run (d, 3.0, 22);
            const double absent = d.sigilValue (6);
            v[pSgOmenSrc] = 1 + 2 * iVoid;
            Dsp d2; d2.prepare (SR); d2.setParams (v.data()); run (d2, 3.0, 22);
            std::printf ("omen sigil: absent source %.3f, Void Hollow %.3f (omen %.3f)\n", absent, d2.sigilValue (6), d2.omen (iVoid, 0));
            CHECK (absent < 0.01, "omen sigil with an absent source is %.3f", absent);
            CHECK (std::abs (d2.sigilValue (6) - d2.omen (iVoid, 0)) < 0.2, "omen sigil does not follow its Omen");
        }
        // a Sigil on another Sigil's rate, and the old Sigil-on-control check
        {
            auto v = defaults(); ring (v, { iVeil, iEcho });
            const auto a = render (v, 6.0, 9);
            v[pSg3T1] = (float) targetIndex (pVlAperture); v[pSg3D1] = 100; v[pSg3Rate] = 80;
            const auto b = render (v, 6.0, 9);
            v[pSg2T1] = (float) targetIndex (pSg3Rate); v[pSg2D1] = 100;
            const auto c = render (v, 6.0, 9);
            CHECK (a != b, "Eclipse sigil did nothing");
            CHECK (b != c, "a Sigil on the Eclipse's rate did nothing");
            std::printf ("sigil on control %s, sigil on sigil rate %s\n", a != b ? "ok" : "NO", b != c ? "ok" : "NO");
        }
    }

    // 9. macros and the pad move their targets (smoothed)
    {
        auto v = defaults(); ring (v, { iVeil });
        v[pVlAperture] = 70; v[pVlHide] = 50; v[pVlColour] = 50;
        v[pMc0T1] = (float) targetIndex (pVlAperture); v[pMc0D1] = -50; v[pMacro0] = 100;
        v[pPd0T] = (float) targetIndex (pVlHide); v[pPd0D] = 40; v[pPd0Axis] = 0;
        v[pPd1T] = (float) targetIndex (pVlColour); v[pPd1D] = 40; v[pPd1Axis] = 2;
        v[pPadX] = 100; v[pPadY] = 0;
        v[pPd2T] = v[pPd3T] = v[pPd4T] = 0;   // (the defaults point the other pad destinations at Veil and friends)
        Dsp d; d.prepare (SR); d.setParams (v.data());
        double out[8];
        for (long i = 0; i < (long) (0.5 * SR); ++i) d.process (0.0, 0.0, out);
        const double ap = d.effective (pVlAperture), hd = d.effective (pVlHide), co = d.effective (pVlColour);
        std::printf ("macro: aperture %.2f (want 20), pad X: hide %.2f (want 90), pad X+Y: colour %.2f (want 70)\n", ap, hd, co);
        CHECK (std::abs (ap - 20.0) < 0.5 && std::abs (hd - 90.0) < 0.5 && std::abs (co - 70.0) < 0.5, "macro / pad maths wrong");
        v[pMacro0] = 0; d.setParams (v.data());
        for (int i = 0; i < kCtl + 1; ++i) d.process (0.0, 0.0, out);
        const double step1 = d.effective (pVlAperture);
        for (long i = 0; i < (long) (0.5 * SR); ++i) d.process (0.0, 0.0, out);
        std::printf ("macro smoothing: one tick after a jump %.2f, settled %.2f\n", step1, d.effective (pVlAperture));
        CHECK (step1 > 20.5 && step1 < 60.0 && std::abs (d.effective (pVlAperture) - 70.0) < 0.5, "macro not smoothed");
        View vw; d.fillView (vw);
        CHECK (std::abs (vw.padX - 1.0f) < 0.01f && vw.macro[0] < 0.01f, "view macro / pad wrong");
    }

    // 10. master row: band gains with sines, neutral bit-exact, pan and width
    {
        auto v = defaults(); ring (v, {}); lane (v, {});
        const double n50 = sineRms (v, 50), n1k = sineRms (v, 1000), n12k = sineRms (v, 12000);
        auto db = [] (double a, double b) { return 20.0 * std::log10 (a / b); };
        auto w = v; w[pMasLow] = 6;   const double l50 = db (sineRms (w, 50), n50), l1k = db (sineRms (w, 1000), n1k);
        w = v; w[pMasMid] = 6;        const double m1k = db (sineRms (w, 1000), n1k), m50 = db (sineRms (w, 50), n50);
        w = v; w[pMasMid] = -6; w[pMasMidFreq] = 3000; const double m3k = db (sineRms (w, 3000), sineRms (v, 3000));
        w = v; w[pMasHigh] = 6;       const double h12 = db (sineRms (w, 12000), n12k), h1k = db (sineRms (w, 1000), n1k);
        std::printf ("master: low +6 -> 50 Hz %+.2f dB, 1 kHz %+.2f; mid +6 -> 1 kHz %+.2f, 50 Hz %+.2f; mid -6 at 3 kHz %+.2f; high +6 -> 12 kHz %+.2f, 1 kHz %+.2f\n",
                     l50, l1k, m1k, m50, m3k, h12, h1k);
        CHECK (l50 > 4.5 && std::abs (l1k) < 1.0, "low shelf wrong");
        CHECK (std::abs (m1k - 6.0) < 0.5 && std::abs (m50) < 1.0 && std::abs (m3k + 6.0) < 0.5, "mid bell wrong");
        CHECK (h12 > 5.0 && std::abs (h1k) < 1.0, "high shelf wrong");

        // neutral: an empty Ritual at a neutral master row is 0.9 x the input, delayed by the latency (bit-exact up to rounding)
        {
            Dsp d; d.prepare (SR); d.setParams (v.data());
            const int L = d.getLatencySamples();
            Src s (30); std::vector<double> in; double out[8], worst = 0;
            for (long i = 0; i < (long) SR; ++i)
            {
                double l, r; s.next (SR, l, r); l *= 0.3; r *= 0.3; in.push_back (l);
                d.process (l, r, out);
                if (i >= L) worst = std::max (worst, std::abs (out[0] - 0.9 * in[(size_t) (i - L)]));
            }
            std::printf ("master neutral: worst error %.3g\n", worst);
            CHECK (worst < 1e-12, "neutral master row is not transparent (%.3g)", worst);
        }
        // pan hard right: left silent, right +3 dB (constant power); width 0: mono
        {
            w = v; w[pMasPan] = 100; double rR = 0; const double rL = sineRms (w, 500, 0.1, &rR);
            double nR = 0; sineRms (v, 500, 0.1, &nR);
            std::printf ("master pan +100: left %.5f, right %+.2f dB\n", rL, db (rR, nR));
            CHECK (rL < 1e-4 && std::abs (db (rR, nR) - 3.01) < 0.2, "pan wrong");
            w = v; w[pMasWidth] = 0;
            Dsp d; d.prepare (SR); d.setParams (w.data()); double out[8], worst = 0;
            for (long i = 0; i < (long) (0.5 * SR); ++i)
            {
                d.process (0.2 * std::sin (i * 0.01), 0.2 * std::cos (i * 0.013), out);
                if (i > (long) (0.1 * SR)) worst = std::max (worst, std::abs (out[0] - out[1]));
            }
            w[pMasWidth] = 200; double wideDiff = 0;
            { Dsp d2; d2.prepare (SR); d2.setParams (w.data());
              for (long i = 0; i < (long) (0.5 * SR); ++i) { d2.process (0.1, 0.05, out); if (i > (long) (0.1 * SR)) wideDiff = out[0] - out[1]; } }
            std::printf ("master width 0: L-R %.2g; width 200: side doubled %.4f (want %.4f)\n", worst, wideDiff, 0.9 * 0.1);
            CHECK (worst < 1e-9 && std::abs (wideDiff - 0.09) < 1e-3, "width wrong");
        }
    }

    // 11. Divination
    {
        auto cur = defaults();
        cur[pMasLow] = 3; cur[pMix] = 77; cur[pOutput] = -2; cur[pCeiling] = -3; cur[pBpm] = 133; cur[pSyncHost] = 0;
        std::vector<float> a (kNumParams), b (kNumParams), c (kNumParams);
        divine (42, cur.data(), a.data()); divine (42, cur.data(), b.data()); divine (43, cur.data(), c.data());
        CHECK (a == b, "divination is not deterministic");
        CHECK (a != c, "two seeds gave the same Ritual");
        int badRange = 0, empty = 0, changedKept = 0, few = 0, discFail = 0, nanRuns = 0, overRuns = 0, silent = 0;
        double worstPeak = 0, usSum = 0;
        const int keep[] = { pMasLow, pMasMid, pMasHigh, pMasMidFreq, pMasPan, pMasWidth, pMix, pOutput, pCeiling, pBpm, pSyncHost, pLink };
        for (unsigned sd = 1; sd <= 200; ++sd)
        {
            divine (sd * 7919u, cur.data(), a.data());
            for (int i = 0; i < kNumParams; ++i)
            {
                const auto& I = kParams[i];
                if (! std::isfinite (a[(size_t) i]) || a[(size_t) i] < I.lo || a[(size_t) i] > I.hi) ++badRange;
                if (I.kind != 0 && a[(size_t) i] != std::round (a[(size_t) i])) ++badRange;
            }
            for (int p : keep) if (a[(size_t) p] != cur[(size_t) p]) ++changedKept;
            int nRing = 0; bool disc[4] = {};
            for (int s = 0; s < kSlots; ++s)
            {
                const int x = (int) a[(size_t) (pSlot0 + s)];
                if (x > 0) { ++nRing; for (int dd = 0; dd < 4; ++dd) if (std::strcmp (kInvDisc[x - 1], kDisciplines[dd]) == 0) disc[dd] = true; }
            }
            if (nRing == 0) ++empty;
            if (nRing < 4 || nRing > 9) ++few;
            if (disc[0] + disc[1] + disc[2] + disc[3] < 2) ++discFail;
            if (a[pVdHold] >= 70 || a[pEcLife] >= 80 || a[pCoDrive] >= 70) ++badRange;
            Dsp d; d.prepare (SR); d.setParams (a.data());
            const auto R = run (d, 2.0, 40 + sd);
            usSum += R.us;
            if (R.bad) ++nanRuns;
            if (R.peak > CEIL) ++overRuns;
            if (R.rms < 1e-4) ++silent;
            worstPeak = std::max (worstPeak, R.peak);
        }
        std::printf ("divination: 200 seeds, out of range %d, kept params changed %d, empty %d, ring size off %d, one discipline %d, NaN %d, over ceiling %d (worst %.3f), silent %d, mean %.2f us/sample\n",
                     badRange, changedKept, empty, few, discFail, nanRuns, overRuns, worstPeak, silent, usSum / 200.0);
        CHECK (badRange == 0 && changedKept == 0 && empty == 0 && few == 0 && discFail == 0, "divination ranges / rules broken");
        CHECK (nanRuns == 0 && overRuns == 0, "divination render failed (NaN %d, over %d)", nanRuns, overRuns);
        CHECK (silent < 10, "divination: %d silent Rituals", silent);
    }

    // 12. latency: Mix 0 returns the input delayed by exactly getLatencySamples() (with Gate in the ring, in the lane, absent)
    for (int where = 0; where < 3; ++where)
    {
        auto v = defaults(); ring (v, { iEcho, iVoid, iMany }); lane (v, { iDisp });
        if (where == 1) ring (v, { iEcho, iGate, iVoid });
        if (where == 2) lane (v, { iDisp, iGate });
        v[pMix] = 0;
        Dsp d; d.prepare (SR); d.setParams (v.data());
        const int L = d.getLatencySamples();
        Src s (31); std::vector<double> in; double out[8], worst = 0;
        for (long i = 0; i < (long) SR; ++i)
        {
            double l, r; s.next (SR, l, r); l *= 0.3; r *= 0.3; in.push_back (l);
            d.process (l, r, out);
            if (i >= L) worst = std::max (worst, std::abs (out[0] - 0.9 * in[(size_t) (i - L)]));
        }
        std::printf ("latency, Gate %s: %d samples (max %d), Mix 0 error %.3g\n", where == 0 ? "absent " : (where == 1 ? "in ring" : "in lane"), L, d.maxLatencySamples(), worst);
        CHECK (worst < 1e-9, "Mix 0 is not the input delayed by the latency (%.3g)", worst);
        CHECK (where == 0 ? L < d.maxLatencySamples() : L == d.maxLatencySamples(), "latency does not follow Gate");
    }
    // Gate wide open at Mix 100 and its own Mix 0: the ring path lines up with the reported latency too
    {
        auto v = defaults(); ring (v, { iGate }); v[pGtMix] = 0;
        Dsp d; d.prepare (SR); d.setParams (v.data());
        const int L = d.getLatencySamples();
        Src s (32); std::vector<double> in; double out[8], worst = 0;
        for (long i = 0; i < (long) SR; ++i)
        {
            double l, r; s.next (SR, l, r); l *= 0.3; r *= 0.3; in.push_back (l);
            d.process (l, r, out);
            if (i >= L) worst = std::max (worst, std::abs (out[0] - 0.9 * in[(size_t) (i - L)]));
        }
        std::printf ("latency: Gate at its Mix 0 in the ring lines up with the dry path: error %.3g\n", worst);
        CHECK (worst < 1e-6, "Gate's path is not aligned to the reported latency (%.3g)%s", worst, skeletonNote (iGate));
    }

    // 13. Suppression holds one Invocation back (also in the lane)
    {
        auto v = defaults(); ring (v, { iVoid, iSupp });
        v[pVdMix] = 100; v[pSpThresh] = -40; v[pSpRatio] = 20; v[pSpRestraint] = 100;
        v[pSpTarget] = 0; const auto a = render (v, 6.0, 10);
        v[pSpTarget] = 1; const auto b = render (v, 6.0, 10);
        ring (v, { iSupp }); lane (v, { iVoid }); const auto c = render (v, 6.0, 10);
        v[pSpTarget] = 0; const auto c0 = render (v, 6.0, 10);
        std::printf ("suppression: target vs whole %s, lane target %s\n", a != b ? "differ" : "SAME", c != c0 ? "differ" : "SAME");
        CHECK (a != b, "Suppression target made no difference");
        CHECK (c != c0, "Suppression did not restrain a lane Invocation");
    }

    // 14. neighbour bleed, the parallel lane, the Eclipse gate on the sound
    {
        auto v = defaults(); ring (v, { iCorr, iEcho, iVoid, iMany });
        v[pBleed] = 0; const auto a = render (v, 8.0, 12);
        v[pBleed] = 100; const auto b = render (v, 8.0, 12);
        CHECK (a != b, "neighbour bleed did nothing");
        std::printf ("bleed: 0 vs 100 %s\n", a != b ? "differ" : "SAME");

        auto w = defaults(); ring (w, { iEcho, iVoid });
        const auto n0 = render (w, 6.0, 13);
        lane (w, { iMany, iDisp });
        const auto n1 = render (w, 6.0, 13);
        CHECK (n0 != n1, "the parallel lane did nothing");
        lane (w, { iEcho, iVoid });        // both already in the ring: ignored
        const auto n2 = render (w, 6.0, 13);
        CHECK (n0 == n2, "a lane Invocation already in the ring was not ignored");
        std::printf ("lane: adds sound %s, ring duplicates ignored %s\n", n0 != n1 ? "ok" : "NO", n0 == n2 ? "ok" : "NO");
        lane (w, { iMany }); w[pLaneLevel] = 0; const auto z0 = render (w, 4.0, 13);
        w[pLaneLevel] = 100; const auto z1 = render (w, 4.0, 13);
        CHECK (z0 != z1, "lane level did nothing");
    }

    // 15. view
    {
        auto v = defaults(); ring (v, { iEcho, iSupp, iVoid }); lane (v, { iMany });
        v[pSg0T1] = (float) targetIndex (pVdDepth); v[pSg0T2] = (float) targetIndex (pMasLow);
        Dsp d; d.prepare (SR); d.setParams (v.data()); run (d, 2.0, 33);
        View vw; d.fillView (vw);
        CHECK (vw.slot[0] == iEcho && vw.slot[1] == iSupp && vw.slot[2] == iVoid && vw.slot[3] == -1, "view slots wrong");
        CHECK (vw.lane[0] == iMany && vw.lane[1] == -1, "view lane wrong");
        CHECK (vw.sigTarget[0][0] == iVoid && vw.sigTarget[0][1] == -1 && vw.sigTarget[0][2] == -1, "view sigil targets wrong");
        CHECK (vw.bindOn[0] && ! vw.bindOn[1], "view bindings wrong");
        CHECK (vw.ticks > 0 && vw.outL > 0.0f && vw.inLevel > 0.0f, "view levels / ticks");
        float bsum = 0; for (float x : vw.bands) bsum += x;
        CHECK (bsum > 0.01f, "band analyser silent");
        std::printf ("view: bands %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f, beat %.2f, ticks %lld\n",
                     vw.bands[0], vw.bands[1], vw.bands[2], vw.bands[3], vw.bands[4], vw.bands[5], vw.bands[6], vw.bands[7], vw.beat, vw.ticks);
    }

    // 16. CPU of a full ring and lane
    {
        Dsp d; d.prepare (SR); auto v = defaults();
        ring (v, { iCorr, iEcho, iVoid, iMany, iDist, iDisp, iVeil, iFrag, iHalt, iStammer, iClang, iAether });
        lane (v, { iStill, iReson, iTremor });
        d.setParams (v.data());
        const auto R = run (d, 10.0, 11);
        std::printf ("full ring (12) + lane (3): %.2f us/sample = %.1f %% of one core at 48 kHz\n", R.us, R.us * SR / 1.0e6 * 100.0);
    }

    // 10. step Patterns: independent of the effects; they drive a control, or lend their steps to Halt / Stammer / Tremor
    {
        auto v = defaults(); ring (v, { iVeil });
        v[pVlHide] = 20; v[pPt0Mask] = 0x00ff; v[pPt0Drive] = 4; v[pPt0Target] = (float) targetIndex (pVlHide); v[pPt0Depth] = 50; v[pPt0Div] = 2; v[pPt0Smooth] = 0;
        v[pBpm] = 120; v[pSyncHost] = 0;
        Dsp d; d.prepare (SR); d.setParams (v.data());
        double out[8], lo = 1e9, hi = -1e9;
        for (long i = 0; i < (long) (4.0 * SR); ++i) { d.process (0.0, 0.0, out); if (i > (long) SR) { lo = std::min (lo, d.effective (pVlHide)); hi = std::max (hi, d.effective (pVlHide)); } }
        std::printf ("pattern on a control: Veil Hide swings %.1f .. %.1f (base 20, depth 50)\n", lo, hi);
        CHECK (lo < 21.0 && hi > 60.0, "pattern does not move its control (%.1f..%.1f)", lo, hi);
        auto w = defaults(); ring (w, { iHalt, iStammer, iTremor });
        w[pPt0Mask] = 0x1234; w[pPt0Drive] = 2; w[pPt1Mask] = 0x4321; w[pPt1Drive] = 1; w[pPt2Mask] = 0x0f0f; w[pPt2Drive] = 3;
        Dsp d2; d2.prepare (SR); d2.setParams (w.data());
        for (long i = 0; i < (long) (0.5 * SR); ++i) d2.process (0.0, 0.0, out);
        CHECK ((int) d2.effective (pHtSeq) == 0x1234 && (int) d2.effective (pHtUseSeq) == 1, "Halt did not take pattern 1");
        CHECK ((int) d2.effective (pStSeq0) == 0x4321 && (int) d2.effective (pStUseSeq) == 1 && (int) d2.effective (pStLen) == 0, "Stammer did not take pattern 2");
        CHECK ((int) d2.effective (pTrSeq) == 0x0f0f && (int) d2.effective (pTrUseSeq) == 1, "Tremor did not take pattern 3");
        std::printf ("patterns lend their steps to Halt, Stammer and Tremor: ok\n");
    }

    std::printf (fails ? "\n%d FAILED\n" : "\nall passed\n", fails);
    return fails ? 1 : 0;
}
