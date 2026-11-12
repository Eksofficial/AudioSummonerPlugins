// Harbinger generator design (1.6): g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch4/Harbinger/Source plugins/batch4/Harbinger/tests/t_design.cpp
// Every new parameter: id matches the enum, moving it from its minimum to its maximum changes its lane audibly, no NaN, bounded.
#include "HarbingerDsp.h"
#include <cstdio>
#include <cstring>
#include <cmath>
using namespace hrb;
static const double SR = 48000.0;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
struct D { int idx; const char* id; int lane; };
static const D kD[] = {
    { pNoiseColor, "noise_color", LNoise },
    { pNoiseCut1, "noise_cut1", LNoise },
    { pNoiseCut2, "noise_cut2", LNoise },
    { pNoiseRes, "noise_res", LNoise },
    { pNoiseCurve, "noise_curve", LNoise },
    { pNoiseOrbit, "noise_orbit", LNoise },
    { pNoiseDrive, "noise_drive", LNoise },
    { pShepVoices, "shep_voices", LShep },
    { pShepSpacing, "shep_spacing", LShep },
    { pShepClimb, "shep_climb", LShep },
    { pShepWave, "shep_wave", LShep },
    { pShepAccel, "shep_accel", LShep },
    { pShepTilt, "shep_tilt", LShep },
    { pShepPartner, "shep_partner", LShep },
    { pShepInterval, "shep_interval", LShep },
    { pPulseKind, "pulse_kind", LPulse },
    { pPulseRate1, "pulse_rate1", LPulse },
    { pPulseRate2, "pulse_rate2", LPulse },
    { pPulseCurve, "pulse_curve", LPulse },
    { pPulsePitch, "pulse_pitch", LPulse },
    { pPulseDecay, "pulse_decay", LPulse },
    { pPulseDrop, "pulse_drop", LPulse },
    { pPulseDrive, "pulse_drive", LPulse },
    { pRevSize, "rev_size", LRev },
    { pRevDecay, "rev_decay", LRev },
    { pRevLength, "rev_length", LRev },
    { pRevTone, "rev_tone", LRev },
    { pRevDamp, "rev_damp", LRev },
    { pRevThump, "rev_thump", LRev },
    { pRevPitch, "rev_pitch", LRev },
    { pRevCurve, "rev_curve", LRev },
    { pSubF1, "sub_f1", LSub },
    { pSubF2, "sub_f2", LSub },
    { pSubCurve, "sub_curve", LSub },
    { pSubRise, "sub_rise", LSub },
    { pSubHarm, "sub_harm", LSub },
    { pSubShape, "sub_shape", LSub },
    { pSubDrive, "sub_drive", LSub },
    { pScrapePitch, "scrape_pitch", LScrape },
    { pScrapeClimb, "scrape_climb", LScrape },
    { pScrapeGrit, "scrape_grit", LScrape },
    { pScrapeSpeed, "scrape_speed", LScrape },
    { pScrapeRes, "scrape_res", LScrape },
    { pScrapeMetal, "scrape_metal", LScrape },
    { pScrapeGate, "scrape_gate", LScrape },
    { pScrapeDrive, "scrape_drive", LScrape },
    { pBoomF1, "boom_f1", LBoom },
    { pBoomF2, "boom_f2", LBoom },
    { pBoomDropTime, "boom_droptime", LBoom },
    { pBoomDecay, "boom_decay", LBoom },
    { pBoomClick, "boom_click", LBoom },
    { pBoomHarm, "boom_harm", LBoom },
    { pBoomSat, "boom_sat", LBoom },
    { pCrackLen, "crack_len", LCrack },
    { pCrackBright, "crack_bright", LCrack },
    { pCrackColor, "crack_color", LCrack },
    { pCrackSnap, "crack_snap", LCrack },
    { pCrackBody, "crack_body", LCrack },
    { pCrackBurst, "crack_burst", LCrack },
    { pCrackDrive, "crack_drive", LCrack },
    { pBodyMaterial, "body_material", LBody },
    { pBodyPitch, "body_pitch", LBody },
    { pBodyDecay, "body_decay", LBody },
    { pBodyDamp, "body_damp", LBody },
    { pBodyStretch, "body_stretch", LBody },
    { pBodyBlend, "body_blend", LBody },
    { pBodySoft, "body_soft", LBody },
    { pBodyModes, "body_modes", LBody },
    { pTailSize, "tail_size", LTail },
    { pTailDecay, "tail_decay", LTail },
    { pTailDamp, "tail_damp", LTail },
    { pTailPre, "tail_predelay", LTail },
    { pTailDiffuse, "tail_diffuse", LTail },
    { pTailHpf, "tail_hpf", LTail },
    { pTailMod, "tail_mod", LTail },
    { pTailBloom, "tail_bloom", LTail },
    { pHitKind, "hit_kind", -1 },
    { pLoudTarget, "loud_target", -1 },
    { pTailTrim, "tail_trim", LTail }
};
static std::vector<float> defaults() { std::vector<float> p ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def; return p; }
static RenderOut render (const std::vector<float>& p, unsigned int mask = ~0u) { RenderOut r; renderFile (p, 7, SR, 0, 120.0, {}, {}, nullptr, r, mask); return r; }
static bool finite (const RenderOut& r) { for (auto& c : r.ch) for (float v : c) if (! std::isfinite (v)) return false; return true; }
static double peak (const RenderOut& r) { double m = 0; for (auto& c : r.ch) for (float v : c) m = std::max (m, (double) std::abs (v)); return m; }
static double rmsOf (const RenderOut& r) { double s = 0; size_t n = 0; for (auto& c : r.ch) for (float v : c) { s += (double) v * v; ++n; } return std::sqrt (s / std::max<size_t> (1, n)); }
static double diffRms (const RenderOut& a, const RenderOut& b)
{
    double s = 0; size_t n = 0;
    for (size_t c = 0; c < a.ch.size(); ++c) for (size_t i = 0; i < std::max (a.ch[c].size(), b.ch[c].size()); ++i) { const double x = i < a.ch[c].size() ? a.ch[c][i] : 0, y = i < b.ch[c].size() ? b.ch[c][i] : 0; s += (x - y) * (x - y); ++n; }
    return std::sqrt (s / std::max<size_t> (1, n));
}

int main()
{
    static_assert (pDesignLast - pDesignFirst + 1 == 76, "76 design parameters");
    static_assert (sizeof (kD) / sizeof (kD[0]) == 79, "79 new parameters");
    for (int k = 0; k < (int) (sizeof (kD) / sizeof (kD[0])); ++k)
        CHECK (kD[k].idx == pDesignFirst + k && std::strcmp (kParams[kD[k].idx].id, kD[k].id) == 0, "param %d id %s", kD[k].idx, kD[k].id);
    for (int i = 0; i < kNumParams; ++i) CHECK (kParams[i].def >= kParams[i].lo && kParams[i].def <= kParams[i].hi, "default out of range: %s", kParams[i].id);
    for (int i = pDesignFirst; i < kNumParams; ++i) CHECK (std::strlen (help (i)) > 20, "no help text: %s", kParams[i].id);

    int fmts[2] = { 1, 4 };
    for (int fmt : fmts)
    for (int ch : { 0, 3 })
    {
        auto base = defaults(); base[pCharacter] = (float) ch; base[pFormat] = (float) fmt; base[pSeconds] = 3.0f; base[pTail] = 2.0f; base[pCeiling] = 0.0f; base[pOutput] = -12.0f;
        for (int k = 0; k < 76; ++k)
        {
            const D& d = kD[k];
            const auto& pi = kParams[d.idx];
            auto lo = base, hi = base; lo[d.idx] = pi.lo; hi[d.idx] = pi.hi;
            const unsigned int mask = 1u << d.lane;
            const RenderOut a = render (lo, mask), b = render (hi, mask), ref = render (base, mask);
            const double rr = std::max (rmsOf (ref), 1.0e-6), df = diffRms (a, b) / rr;
            CHECK (finite (a) && finite (b), "NaN: %s (char %d fmt %d)", d.id, ch, fmt);
            CHECK (peak (a) < 0.999 && peak (b) < 0.999, "%s hits the ceiling: %.3f / %.3f (char %d fmt %d)", d.id, peak (a), peak (b), ch, fmt);
            // a parameter that a Character does not use (Sci-fi has no partner, Horror's body ...) is allowed to be silent in one Character, not in both
            double pkd = 0; for (size_t c = 0; c < a.ch.size(); ++c) for (size_t i = 0; i < std::min (a.ch[c].size(), b.ch[c].size()); ++i) pkd = std::max (pkd, (double) std::abs (a.ch[c][i] - b.ch[c][i]));
            const bool surroundOnly = std::strcmp (d.id, "crack_burst") == 0 || std::strcmp (d.id, "tail_bloom") == 0;      // (stereo has no surround speakers)
            if (df < 0.03 && pkd < 0.05 * std::max (peak (ref), 1.0e-6) && ch == 0 && ! (surroundOnly && fmt == 1)) CHECK (false, "%s barely changes %s: diff %.4f of lane rms (char %d fmt %d)", d.id, kLayerNames[d.lane], df, ch, fmt);
            if (fmt == 1 && ch == 0 && k % 8 == 0) std::printf ("%-14s lane %-12s diff %.3f  peaks %.3f %.3f\n", d.id, kLayerNames[d.lane], df, peak (a), peak (b));
        }
        // the rest: Hit kind (changes the full mix), tail trim, loudness (tested in t_loud)
        {
            auto h = base; const RenderOut slam = render (h);
            for (int hk = 1; hk <= 4; ++hk)
            {
                h[pHitKind] = (float) hk; const RenderOut r = render (h);
                CHECK (finite (r) && peak (r) <= 1.0001, "hit kind %d", hk);
                CHECK (diffRms (slam, r) / rmsOf (slam) > 0.05, "hit kind %d does not change the render (%.3f)", hk, diffRms (slam, r) / rmsOf (slam));
            }
        }
    }
    // hit kind balance, in the hit only (after the hit sample): crack / sub / body energy relative to Slam
    {
        auto base = defaults(); base[pSeconds] = 3.0f; base[pTail] = 3.0f; base[pCeiling] = 0.0f; base[pFormat] = 1;
        auto e = [&] (int hk, int layer) { auto p = base; p[pHitKind] = (float) hk; const RenderOut r = render (p, 1u << layer); double s = 0; for (int i = r.hit; i < r.hit + (int) (0.3 * SR); ++i) s += (double) r.ch[0][(size_t) i] * r.ch[0][(size_t) i]; return std::sqrt (s); };
        const double cr0 = e (0, LCrack), bm0 = e (0, LBoom), bd0 = e (0, LBody);
        CHECK (e (1, LCrack) > cr0 * 1.2 && e (1, LBoom) < bm0, "Impact: more crack, less sub");
        CHECK (e (2, LCrack) < cr0 * 0.5, "Rumble: little crack");
        CHECK (e (3, LCrack) > cr0, "Stinger: bright metal on top");
        CHECK (e (4, LCrack) < 1.0e-9 && e (4, LBoom) > bm0 * 1.1, "Silence then drop: no crack, a heavy sub");
        // Rumble's body rings longer
        auto tailE = [&] (int hk, int layer) { auto p = base; p[pHitKind] = (float) hk; const RenderOut r = render (p, 1u << layer); double s = 0; for (int i = r.hit + (int) (0.8 * SR); i < r.hit + (int) (1.6 * SR); ++i) s += (double) r.ch[0][(size_t) i] * r.ch[0][(size_t) i]; return std::sqrt (s); };
        CHECK (tailE (2, LBody) > tailE (0, LBody) * 1.3 && tailE (2, LBoom) > tailE (0, LBoom) * 1.3, "Rumble: long body and boom");
        CHECK (tailE (1, LBoom) < tailE (0, LBoom) * 0.7, "Impact: shorter boom");
        // Silence then drop: the gap is dry silence just before the hit
        auto p = base; p[pHitKind] = 4; p[pGap] = 0.0f; const RenderOut r = render (p);
        double pre = 0; for (int i = r.hit - (int) (0.06 * SR); i < r.hit - 8; ++i) pre = std::max (pre, (double) std::abs (r.ch[0][(size_t) i]));
        CHECK (r.gap >= (int) (0.11 * SR) && pre < 1.0e-6, "Silence then drop: dry gap (gap %d, level %g)", r.gap, pre);
    }
    // determinism with design parameters moved
    {
        auto p = defaults(); p[pSeconds] = 2.0f; p[pTail] = 1.5f;
        for (int k = 0; k < 76; ++k) p[kD[k].idx] = (kParams[kD[k].idx].lo + kParams[kD[k].idx].hi) * 0.5f + 0.3f * (kParams[kD[k].idx].hi - kParams[kD[k].idx].lo) * (k % 2 ? 1 : -1) * 0.5f;
        p[pPulseKind] = 2; p[pBodyMaterial] = 3;
        const RenderOut a = render (p), b = render (p);
        CHECK (finite (a) && a.ch == b.ch, "same seed does not repeat with every design parameter moved");
        std::printf ("all design parameters moved: peak %.3f\n", peak (a));
    }
    if (fails == 0) std::printf ("all design checks passed\n");
    return fails ? 1 : 0;
}
