// Cabal, the ties: ties_test pairs [kind 0..5] | zero [kind] | level | own | loops [first] [count] | long | clips <folder>      (no argument: pairs, zero and 400 loops)
#include "rig.h"
using namespace rig;

// levels in 24 bands every 10 ms, dB
static std::vector<std::array<float, 24>> picture (const std::vector<float>& x)
{
    static thread_local Vocoder v; v.set (48000, 24); v.reset(); const float up = TieState::coef (3, 48000, 1), dn = TieState::coef (15, 48000, 1); std::vector<std::array<float, 24>> p;
    for (size_t i = 0; i + 480 <= x.size(); i += 480) { v.analyse (x.data() + i, 480, up, dn); std::array<float, 24> a; for (int b = 0; b < 24; ++b) a[(size_t) b] = 20 * std::log10 (v.env[b] + 1e-6f); p.push_back (a); }
    return p;
}
static float change (const std::vector<float>& a, const std::vector<float>& b)     // the largest difference of a band that is within 40 dB of the loudest
{
    const auto p = picture (a), q = picture (b); float top = -200, m = 0; for (auto* w : { &p, &q }) for (auto& f : *w) for (float x : f) top = std::max (top, x);
    if (top < -70) return 0;
    for (size_t i = 0; i < std::min (p.size(), q.size()); ++i) for (size_t k = 0; k < 24; ++k) if (std::max (p[i][k], q[i][k]) > top - 40) m = std::max (m, std::fabs (p[i][k] - q[i][k]));
    return m;
}
struct Pair { std::vector<float> x; float peak, inside; bool ok; };
static Pair tied (int from, int to, int kind, float amount, bool on, int note = 57)
{
    static Rig r; static bool first = true;       // one instrument for all: engines are borrowed again and again, as in life
    r.st.reset(); r.st.tie = {}; for (int i = 0; i < kNumParams; ++i) r.h[(size_t) i] = control (i).def;
    r.engine (0, from, false); r.engine (1, to, false); r.d->setLayer (0, layerData (from)); r.d->setLayer (1, layerData (to)); r.h[(size_t) layerP (0, lMute)] = 1; r.st.set (filterS (0, gOn), 0); r.st.set (glob (uVoices), 1); r.tie (0, from == to && false ? 1 : 0, 1, kind, amount, on);
    if (first) { r.prepare(); first = false; } else { r.push(); r.d->restart(); r.d->regenerate (7); }
    r.L.clear(); r.R.clear(); r.peak = 0; r.finite = true; r.d->insidePeak = 0; r.d->setParams (r.h.data()); r.on (note); r.run (19200); r.off (note); r.run (4800);
    return { r.L, r.peak, r.d->insidePeak, r.finite && r.d->badBlocks() == 0 };
}
static void pairs (int k0, int k1)
{
    for (int k = k0; k < k1; ++k)
    {
        std::printf ("%s: dB of change in the target at +80 / -80 %% (rows: source)\n           ", kKind[k]); for (int t = 0; t < kEngines; ++t) std::printf ("%9s", kEngineName[t]); std::printf ("\n"); float least = 999, top = 0;
        for (int f = 0; f < kEngines; ++f)
        {
            std::printf ("  %-8s ", kEngineName[f]);
            for (int t = 0; t < kEngines; ++t)
            {
                const auto off = tied (f, t, k, 80, false), a = tied (f, t, k, 80, true), b = tied (f, t, k, -80, true); const float x = change (off.x, a.x), y = change (off.x, b.x); std::printf (" %3.0f/%3.0f ", x, y); least = std::min (least, std::min (x, y)); top = std::max (top, std::max (a.inside, b.inside));
                CHECK (off.ok && a.ok && b.ok, "%s %s > %s not finite", kKind[k], kEngineName[f], kEngineName[t]); /* a Duck turned down opens the target while the source sounds: Noise holds one level, so there it changes next to nothing, as it should */ CHECK (x > 1 && (y > 1 || (k == tDuck && f == eNoise)), "%s %s > %s changes only %.2f / %.2f dB", kKind[k], kEngineName[f], kEngineName[t], x, y);
            }
            std::printf ("\n");
        }
        std::printf ("  least change %.1f dB, loudest layer %.1f dBFS\n", least, db (top));
    }
}
// near zero nothing may jump: a tie at 0, +0.001 and -0.001 % must sound like no tie. What scales with the amount is gone by then (at 0.1 % it need not be); what is left was switched on by the tie itself.
// Core_test clicks sweeps the dial through zero.
static void zero (int k0, int k1)
{
    for (int k = k0; k < k1; ++k)
    {
        float worst = 0; int wf = 0, wt = 0, bad = 0;
        for (int f = 0; f < kEngines; ++f) for (int t = 0; t < kEngines; ++t)
        {
            const auto o = tied (f, t, k, 0, false); float x = 0; for (float a : { 0.0f, 0.001f, -0.001f }) x = std::max (x, change (tied (f, t, k, a, true).x, o.x));
            if (x > worst) { worst = x; wf = f; wt = t; } bad += x >= 0.5f; CHECK (x < 0.5f, "%s %s > %s: a step of %.1f dB at zero", kKind[k], kEngineName[f], kEngineName[t], x);
        }
        std::printf ("%s at 0 and +-0.001 %% against no tie: worst %.2f dB (%s > %s), %d pairs over 0.5\n", kKind[k], worst, kEngineName[wf], kEngineName[wt], bad);
    }
}
// A Strike tie with Own hits at 0: the target sounds only as far as the source drives it, so the tie's hit is its only hit. A tie that waits 50 ms must then give
// the same sound 50 ms later; an engine that had also hit itself at note-on would still be ringing under it.
static void ownZero()
{
    std::printf ("own: Strike at Own hits 0 gives the only hit (dB of what differs after a 50 ms tie delay)\n");
    for (int e : { (int) eIron, (int) eStrings })
    {
        std::vector<float> x[2];
        for (int k = 0; k < 2; ++k)
        {
            Rig r; r.engine (0, eIdol); r.engine (1, e); r.h[(size_t) layerP (0, lMute)] = 1; r.st.set (filterS (0, gOn), 0); r.st.set (glob (uDrift), 0); r.tie (0, 0, 1, tStrike, 100); r.st.set (tieS (0, zOwn), 0); r.st.set (tieS (0, zDelay), k ? 50.0f : 0.0f);
            r.prepare(); r.on (57); r.run (24000); x[k] = r.L;
        }
        double d = 0, s = 0; for (size_t i = 0; i + 2400 < x[0].size(); ++i) { const double a = x[0][i], b = x[1][i + 2400]; d += (a - b) * (a - b); s += a * a; }
        const double off = 10 * std::log10 (d / (s + 1e-30) + 1e-12), early = db (rms (x[1], 0, 2400)); std::printf ("  %-8s %.1f dB apart, before the tie arrives %.1f dB\n", kEngineName[e], off, early);
        CHECK (s > 1e-4 && off < -40, "%s hit twice: %.1f dB apart", kEngineName[e], off);
    }
    // Legion models that ring out: silent until the tie hits, then heard (their noise differs from hit to hit, so no shift test)
    int checked = 0, failed = 0;
    for (int model = 0; model < kModels; ++model)
    {
        if (! (kModel[model].flags & mfOwnEnd)) continue;
        SpiritLegion g; g.prepare (48000, 2); NoteInfo n; n.ownHit = false; g.start (n, nullptr, 7); float hz[kBlock], l[kBlock], r[kBlock]; for (auto& x : hz) x = 220;
        SpiritBlock b; b.pitchHz = hz; b.outL = l; b.outR = r; for (int k = 0; k < kDials; ++k) b.dial[k] = kDial[eLegion][k].def; b.opt[0] = (float) model;
        float before = 0, after = 0; for (int i = 0; i < 300; ++i) { b.strikeAt = i == 150 ? 0 : -1; b.strikeVel = 0.8f; g.render (b); for (int s = 0; s < kBlock; ++s) (i < 150 ? before : after) = std::max (i < 150 ? before : after, std::fabs (l[s])); }
        ++checked; if (! (before < 0.001f && after > 0.01f)) { ++failed; CHECK (false, "Legion %s: before %.4f after %.4f", kModel[model].name, before, after); }
    }
    std::printf ("  Legion: %d models that ring out, %d not silent until the hit\n", checked, failed);
    // Own hits at 100 keeps the engine's own strike: it is there before a late tie arrives
    Rig r; r.engine (0, eIdol); r.engine (1, eIron); r.h[(size_t) layerP (0, lMute)] = 1; r.tie (0, 0, 1, tStrike, 100); r.st.set (tieS (0, zDelay), 50); r.prepare(); r.on (57); r.run (2400); CHECK (rms (r.L, 480, 2400) > 0.001, "Own 100: no strike of its own");
}
static float loudest (const std::vector<float>& x) { double m = 0; for (size_t i = 0; i + 4800 <= x.size(); i += 1200) { double s = 0; for (int j = 0; j < 4800; ++j) s += x[i + j] * x[i + j]; m = std::max (m, s / 4800); } return (float) (10 * std::log10 (m + 1e-18)); }
static void excited()       // Excite at +90 %: how much louder the target's loudest 100 ms get
{
    std::printf ("Excite +90 %%: dB louder (rows: source)\n"); float top = -99;
    for (int f = 0; f < kEngines; ++f) { std::printf ("  %-8s", kEngineName[f]); for (int t = 0; t < kEngines; ++t) { const float d = loudest (tied (f, t, tExcite, 90, true).x) - loudest (tied (f, t, tExcite, 0, false).x); top = std::max (top, d); std::printf (" %6.1f", d); CHECK (d < 7, "Excite %s > %s is %.1f dB louder", kEngineName[f], kEngineName[t], d); } std::printf ("\n"); }
    std::printf ("  loudest rise %.1f dB\n", top);
}
static void randomTable (Rig& r, std::uint32_t seed)
{
    fgd::Rng g (seed); r.st.reset(); r.st.tie = {}; for (int i = 0; i < kNumParams; ++i) r.h[(size_t) i] = control (i).def;
    const int nl = 2 + (int) (g.next() * 4); for (int l = 0; l < nl; ++l) { const int e = (int) (g.next() * kEngines); r.engine (l, e, false); r.d->setLayer (l, layerData (e)); if (g.next() < 0.5) for (int d = 0; d < kDials; ++d) r.h[(size_t) layerP (l, d)] = (float) g.next(); }
    const int nt = 2 + (int) (g.next() * 14);
    for (int k = 0; k < nt; ++k)
    {
        const int a = (int) (g.next() * nl); int b = (int) (g.next() * nl); if (a == b) b = (b + 1) % nl; r.tie (k, a, b, (int) (g.next() * kTieKinds), (float) g.sym() * 100);
        r.h[(size_t) tieP (k, yTone)] = (float) (100 * std::pow (180.0, g.next())); r.h[(size_t) tieP (k, yThresh)] = (float) g.next();
        for (int s = 0; s < zMute; ++s) { const auto& c = control (tieS (k, s)); float v = c.lo + (c.hi - c.lo) * (float) g.next(); if (c.step > 0) v = std::round (v); if (s == zBefore || s == zAfter) v = 24 * (float) g.next(); r.st.set (tieS (k, s), v); }      // the gains upward only: the hard side
    }
    r.st.set (filterS (0, gOn), g.next() < 0.3);
}
static void loops (int first, int count, int length)
{
    Rig r; r.keep = false; r.st.set (glob (uVoices), 4); r.prepare(); float top = 0; int loud = 0, turned = 0; const auto t0 = std::chrono::steady_clock::now();
    for (int i = first; i < first + count; ++i)
    {
        randomTable (r, (std::uint32_t) i + 1); r.st.set (glob (uVoices), 4); r.push(); r.d->restart(); r.d->regenerate ((std::uint32_t) i + 1); r.d->setParams (r.h.data()); r.d->insidePeak = 0; r.finite = true; r.peak = 0; const int n = 33 + i % 48; r.on (n); r.run (length * 2 / 3); r.on (n + 7);
        for (int k = 0; k < kTies; ++k) r.h[(size_t) tieP (k, yAmount)] = -r.h[(size_t) tieP (k, yAmount)];
        r.d->setParams (r.h.data()); r.run (length / 3); top = std::max (top, r.d->insidePeak); loud += r.d->insidePeak > 2; for (const auto& v : r.d->allVoices()) if (v.active) for (int k = 0; k < kTies; ++k) turned += v.tie[k].loopGain < 1;
        CHECK (r.finite && r.d->badBlocks() == 0, "table %d: not finite, %u blocks", i, r.d->badBlocks()); CHECK (r.d->insidePeak < 3.98f && r.peak <= 1.0f, "table %d: %.1f dBFS inside", i, db (r.d->insidePeak));
    }
    std::printf ("loops %d..%d, %.2f s each: loudest layer %.1f dBFS, over +6 dBFS in %d, loop gain lowered %d times, %.0f s\n", first, first + count - 1, length / 48000.0, db (top), loud, turned, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count());
}
static void clips (const std::string& dir, const std::string& only)
{
    struct C { const char* name; int from, to, kind; float amount; }; const C list[] = {
        { "1-strike-dust-hits-iron", eDust, eIron, tStrike, 90 }, { "1b-strike-negative-iron-chokes-choir", eIron, eChoir, tStrike, -90 }, { "2-excite-choir-rings-iron", eChoir, eIron, tExcite, 90 }, { "2b-excite-fallback-strings-ring-codex", eStrings, eCodex, tExcite, 80 },
        { "3-vocode-iron-through-choirs-mouth", eIron, eChoir, tVocode, 100 }, { "3b-vocode-bands-idol-through-relic", eIdol, eRelic, tVocode, 100 }, { "4-fm-strings-bend-idol", eStrings, eIdol, tFM, 60 }, { "5-ring-breath-times-choir", eBreath, eChoir, tRing, 80 }, { "6-duck-iron-ducks-codex", eIron, eCodex, tDuck, 100 }, { "6b-duck-negative-strings-open-choir", eStrings, eChoir, tDuck, -100 } };
    for (const auto& c : list)
    {
        if (! only.empty() && std::string (c.name).find (only) == std::string::npos) continue;
        std::vector<float> L, R; float pk = 0;
        for (int part = 0; part < 3; ++part)        // the source alone, the target without the tie, the target with it
        {
            Rig r; r.engine (0, c.from); r.engine (1, c.to); r.h[(size_t) layerP (part == 0 ? 1 : 0, lMute)] = 1; r.h[(size_t) layerP (0, lR)] = r.h[(size_t) layerP (1, lR)] = 0.6f; r.h[(size_t) pMain] = -8; r.tie (0, 0, 1, c.kind, c.amount, part == 2); r.prepare();
            const int seq[4][3] = { { 45, 57, 64 }, { 41, 57, 60 }, { 48, 55, 64 }, { 43, 59, 62 } }; for (auto& q : seq) { for (int n : q) r.on (n, 95); r.run (36000); for (int n : q) r.off (n); r.run (4000); } r.run (24000);
            L.insert (L.end(), r.L.begin(), r.L.end()); R.insert (R.end(), r.R.begin(), r.R.end()); pk = std::max (pk, r.peak);
        }
        wav (dir + "/" + c.name + ".wav", L, R); std::printf ("  %s/%s.wav  %.1f s, peak %.1f dBFS\n", dir.c_str(), c.name, (double) L.size() / 48000, db (pk));
    }
}
int main (int c, char** v)
{
    const std::string w = c > 1 ? v[1] : ""; const int k = c > 2 ? std::atoi (v[2]) : -1, a = k < 0 ? 0 : k, b = k < 0 ? (int) kTieKinds : k + 1;
    if (w == "" || w == "pairs") pairs (a, b); if (w == "" || w == "zero") zero (a, b); if (w == "" || w == "level") excited(); if (w == "" || w == "own") ownZero(); if (w == "") loops (0, 400, 12000); if (w == "loops") loops (std::max (0, k), c > 3 ? std::atoi (v[3]) : 1000, 12000); if (w == "long") loops (100000, 6, 480000); if (w == "clips" && c > 2) clips (v[2], c > 3 ? v[3] : "");
    std::printf (fails ? "%d FAILED\n" : "all passed\n", fails); return fails != 0;
}
