#pragma once
// Apothecary - Mix: the DOCTOR's verdict. Plain C++17, no JUCE. Message thread only.
//
// VerdictTracker turns the engine's Analysis (post tap: what the listener hears) plus the
// current parameter values into ALL CLEAR / WORTH A LOOK / N PROBLEMS with up to 6 one-line
// issues, each with a numeric severity and (when there is a safe one) a FIX: a short list of
// absolute parameter values. Fixes are bounded (EQ never past -6 dB by the doctor, macros at
// most 60 %, ...) and idempotent (absolute values computed from the settings at the time the
// verdict was made, so pressing twice gives the same result).
// Hysteresis: every issue has look / problem thresholds and a margin; it must hold for 1 s to
// appear or go up a level and stay below for 2.5 s to drop; a fixed issue is hidden for 5 s
// while the analysis catches up. Nothing is updated while the input is silent.

#include "ApothecaryAnalysis.h"
#include <cstdio>

namespace apo
{
enum IssueKind : int
{
    kIssueInputClipped = 0, kIssueOvers, kIssueDc, kIssueRumble, kIssueBoom, kIssueMud, kIssueBoxy,
    kIssueHarsh, kIssueSibilance, kIssueThin, kIssueDull, kIssueSquashed, kIssueMonoCollapse,
    kIssueFoldCancel, kIssuePhasey, kIssueLfeHot, kIssueLfeHighs, kIssueLfePeaks, kIssueDialogue,
    kIssueLoud, kIssueOffTarget, kIssueHeadroom, kIssueLra, kNumIssueKinds
};

struct IssueRule { const char* name; float look, problem, hyst; bool autoSafe; };
// m (the measure) grows with how bad it is; level 1 at >= look, level 2 at >= problem.
inline constexpr IssueRule kRules[kNumIssueKinds] = {
    { "Input clipped",     0.5f,  3.0f, 0.3f, false }, // flat tops per second (pre tap)
    { "Overs",             0.0f,  0.0f, 0.3f, false }, // held true peak - limit (dB)
    { "DC offset",       -50.0f,-40.0f, 3.0f, true  }, // dBFS
    { "Rumble",            6.0f, 10.0f, 1.5f, true  }, // band deviation (dB) from here to Sibilance
    { "Boom",              5.0f,  8.0f, 1.5f, true  },
    { "Mud",               4.0f,  7.0f, 1.5f, true  },
    { "Boxy",              4.0f,  7.0f, 1.5f, true  },
    { "Harsh",             4.0f,  7.0f, 1.5f, true  },
    { "Sibilance",         5.0f,  8.0f, 1.5f, true  },
    { "Thin",              6.0f, 99.0f, 1.5f, false }, // missing low end (dB under)
    { "Dull",              7.0f, 99.0f, 1.5f, false }, // missing top (dB under)
    { "Squashed",          0.0f, 99.0f, 0.7f, false }, // 6 - crest factor (dB)
    { "Mono collapse",     3.0f,  6.0f, 1.0f, false }, // -fold to mono (dB), or 0.6 x the worst pair's own loss
    { "Fold-down cancel",  3.0f,  6.0f, 1.0f, false }, // same for the 5.1/7.1 -> stereo fold
    { "Out of phase",      0.2f, 99.0f, 0.1f, false }, // -front correlation
    { "Hot LFE",           6.0f, 10.0f, 1.5f, true  }, // LFE vs the mains' low end (dB)
    { "LFE highs",       -15.0f, -8.0f, 2.0f, true  }, // LFE energy above 200 Hz vs the LFE (dB)
    { "LFE peaks",        -1.0f, -0.1f, 0.5f, false }, // held LFE peak (dBFS)
    { "Dialogue buried",   0.0f,  6.0f, 1.5f, true  }, // -(centre speech band vs the rest) (dB)
    { "Very loud",        -9.0f, 99.0f, 0.5f, false }, // integrated LUFS, Spec Master off
    { "Off target",        0.0f, 99.0f, 0.3f, false }, // |loudness - target| - tolerance (LU)
    { "No headroom",       0.5f,  2.0f, 0.3f, false }, // dB more headroom needed
    { "LRA too wide",      0.0f,  4.0f, 0.5f, false }, // LRA - max LRA (LU)
};

struct ParamChange { int param = 0; float value = 0.0f; };
struct Fix
{
    int n = 0;
    ParamChange ch[12];
    char label[40] = {};   // button text, e.g. "Cut 250 Hz 3 dB"
    void add (int p, float v) { if (n < 12) { ch[n].param = p; ch[n].value = clampParam (p, v); ++n; } }
};
struct Issue
{
    int kind = 0;
    int level = 0;          // 1 worth a look, 2 problem
    float severity = 0.0f;  // 1..2 look, 2..10 problem (sorted by this)
    float amount = 0.0f;    // the measure (units per kRules)
    float freqHz = 0.0f;    // spectral issues: where
    char text[112] = {};    // one plain line
    bool hasFix = false;
    Fix fix;
};
struct Verdict
{
    int level = 0;          // 0 ALL CLEAR, 1 WORTH A LOOK, 2 PROBLEMS
    int n = 0, problems = 0;
    bool listening = true;  // not enough (non-silent) audio yet: show "LISTENING..."
    char headline[24] = "LISTENING";
    Issue issue[6];
};

class VerdictTracker
{
public:
    void reset() { *this = VerdictTracker{}; }

    // call ~5-10 times a second with the newest analysis and the current parameter values
    const Verdict& update (const Analysis& A, const float* p, double dt)
    {
        now += dt;
        const TapAnalysis& t = A.post;
        if (! t.valid || t.shortTerm < -60.0f) { v.listening = ! everValid; if (! everValid) std::snprintf (v.headline, sizeof v.headline, "LISTENING"); return v; }
        everValid = true;
        v.listening = false;
        lay = Layout::make (A.numChannels);

        float m[kNumIssueKinds];
        for (int k = 0; k < kNumIssueKinds; ++k) m[k] = measure (k, A, p);
        // a rule that cannot be measured right now (no speech, no LFE) keeps showing its last reading while it fades out
        float mShown[kNumIssueKinds];
        for (int k = 0; k < kNumIssueKinds; ++k) { if (m[k] > -1.0e8f) lastM[k] = m[k]; mShown[k] = m[k] > -1.0e8f ? m[k] : lastM[k]; }
        for (int k = 0; k < kNumIssueKinds; ++k) track (k, m[k], dt);
        if (shown[kIssueMonoCollapse] > 0) shown[kIssuePhasey] = 0;

        Verdict nv; nv.listening = false;
        Issue all[kNumIssueKinds]; int na = 0;
        for (int k = 0; k < kNumIssueKinds; ++k)
        {
            if (shown[k] == 0) continue;
            Issue& is = all[na++];
            is = Issue{};
            is.kind = k; is.level = shown[k]; is.amount = mShown[k];
            const IssueRule& r = kRules[k];
            if (is.level == 2) is.severity = 2.0f + std::max (0.0f, mShown[k] - r.problem) / std::max (1.0f, r.problem - r.look);
            else is.severity = 1.0f + std::min (0.99f, std::max (0.0f, mShown[k] - r.look) / std::max (0.1f, r.problem - r.look));
            is.severity = std::min (10.0f, is.severity);
            describe (is, A, p);
        }
        // two issues that want the same bell: only the worse keeps the fix
        resolveShared (all, na, kIssueMud, kIssueBoxy);
        resolveShared (all, na, kIssueHarsh, kIssueSibilance);
        std::sort (all, all + na, [] (const Issue& a, const Issue& b) { return a.severity > b.severity; });
        nv.n = std::min (na, 6);
        for (int i = 0; i < nv.n; ++i) { nv.issue[i] = all[i]; if (all[i].level == 2) ++nv.problems; }
        for (int i = nv.n; i < na; ++i) if (all[i].level == 2) ++nv.problems;
        nv.level = nv.problems > 0 ? 2 : (nv.n > 0 ? 1 : 0);
        if (nv.level == 0) std::snprintf (nv.headline, sizeof nv.headline, "ALL CLEAR");
        else if (nv.level == 1) std::snprintf (nv.headline, sizeof nv.headline, "WORTH A LOOK");
        else std::snprintf (nv.headline, sizeof nv.headline, nv.problems == 1 ? "1 PROBLEM" : "%d PROBLEMS", nv.problems);
        v = nv;
        return v;
    }

    const Verdict& current() const { return v; }
    // the UI calls this after it applied an issue's fix: that issue is hidden for 5 s
    void fixApplied (int kind) { if (kind >= 0 && kind < kNumIssueKinds) { suppressUntil[kind] = now + 5.0; shown[kind] = 0; up[kind] = down[kind] = 0.0; } }
    double seconds() const { return now; }

private:
    float measure (int k, const Analysis& A, const float* p) const
    {
        const TapAnalysis& t = A.post;
        const float* d = t.bandDevDb;
        const bool surround = lay.nCh == 6 || lay.nCh == 8;
        const bool specOn = p[pSpecOn] > 0.5f;
        constexpr float kNa = -1.0e9f;
        switch (k)
        {
            case kIssueInputClipped: return A.pre.flatTopsPerSec;
            case kIssueOvers:        return specOn ? kNa : t.truePeakDb - 0.0f;
            case kIssueDc:           return t.dcDb;
            case kIssueRumble:       return d[bRumble];
            case kIssueBoom:         return std::max (d[bSub], d[bBass]);
            case kIssueMud:          return d[bMud];
            case kIssueBoxy:         return d[bBoxy];
            case kIssueHarsh:        return d[bHarsh];
            case kIssueSibilance:    return d[bSibilance];
            case kIssueThin:         return -0.5f * (d[bSub] + d[bBass]);
            case kIssueDull:         return -0.5f * (d[bBrilliance] + d[bAir]);
            case kIssueSquashed:     return t.shortTerm > -40.0f ? 6.0f - t.crestDb : kNa;
            case kIssueMonoCollapse: return lay.nCh >= 2 ? std::max (-t.foldMonoDb, -0.6f * t.foldMonoPairDb) : kNa;
            case kIssueFoldCancel:   return surround ? std::max (-t.foldStereoDb, -0.6f * t.foldStereoPairDb) : kNa;
            case kIssuePhasey:       return lay.nCh >= 2 ? -t.frontCorr : kNa;
            case kIssueLfeHot:       return (surround && t.lfeRmsDb > -70.0f) ? t.lfeVsMainsDb : kNa;
            case kIssueLfeHighs:     return (surround && t.lfeRmsDb > -60.0f) ? t.lfeHighDb : kNa;
            case kIssueLfePeaks:     return surround ? t.lfePeakDb : kNa;
            case kIssueDialogue:     return (surround && t.dialogueActive) ? -t.dialogueDb : kNa;
            case kIssueLoud:         return (! specOn && t.integrated > -70.0f) ? t.integrated : kNa;
            case kIssueOffTarget:    return (specOn && A.spec.state == kSpecRiding && t.activeSeconds > 12.0f && A.spec.headroomNeededDb <= 0.0f)
                                            ? std::fabs (A.spec.outLoudness - A.spec.target) - A.spec.tolerance : kNa;
            case kIssueHeadroom:     return specOn ? A.spec.headroomNeededDb : kNa;
            case kIssueLra:          return (specOn && p[pMaxLra] > 0.0f && t.activeSeconds > 10.0f) ? t.lra - p[pMaxLra] : kNa;
            default: return kNa;
        }
    }

    void track (int k, float m, double dt)
    {
        if (now < suppressUntil[k]) { shown[k] = 0; up[k] = down[k] = 0.0; return; }
        const IssueRule& r = kRules[k];
        int raw = m >= r.problem ? 2 : (m >= r.look ? 1 : 0);
        if (shown[k] >= 2 && m >= r.problem - r.hyst) raw = 2;
        else if (shown[k] >= 1 && m >= r.look - r.hyst) raw = std::max (raw, 1);
        if (raw > shown[k]) { down[k] = 0.0; if ((up[k] += dt) >= 1.0) { shown[k] = raw; up[k] = 0.0; } }
        else if (raw < shown[k]) { up[k] = 0.0; if ((down[k] += dt) >= 2.5) { shown[k] = raw; down[k] = 0.0; } }
        else up[k] = down[k] = 0.0;
    }

    static float round05 (float x) { return std::round (x * 2.0f) * 0.5f; }
    // how much an EQ fix cuts for a band that is m dB over: a bell or shelf moves the 10-band reading
    // by less than its own gain, so a little more than the excess (1.3 x (m - 1.5)), 1..6 dB
    static float fixCut (float m) { return std::min (6.0f, round05 (std::max (1.0f, 1.3f * (m - 1.5f)))); }

    // where a spectral bump sits: parabola through the band and its neighbours (in log frequency)
    static float peakFreq (const float* d, int b)
    {
        const float fc = bandCentreHz (b);
        if (b <= 0 || b >= kNumBands - 1) return fc;
        const float den = d[b - 1] - 2.0f * d[b] + d[b + 1];
        float off = den < -1.0e-3f ? 0.5f * (d[b - 1] - d[b + 1]) / den : 0.0f;
        off = std::min (0.4f, std::max (-0.4f, off));
        const float lf = off >= 0 ? std::log (bandCentreHz (b + 1) / fc) : std::log (fc / bandCentreHz (b - 1));
        return fc * std::exp (off * lf);
    }

    // the main groups to fix for band b: those that carry the bump; all main groups if none stands out
    int groupsFor (const TapAnalysis& t, int b, int* out) const
    {
        int n = 0;
        for (int g : { gFront, gCentre, gSides, gRears })
            if (lay.groupPresent[g] && t.groupBandShare[g][b] > 0.15f && t.groupBandDevDb[g][b] > 0.5f * t.bandDevDb[b]) out[n++] = g;
        if (n == 0) for (int g : { gFront, gCentre, gSides, gRears }) if (lay.groupPresent[g]) out[n++] = g;
        return n;
    }

    void bellFix (Issue& is, const TapAnalysis& t, const float* p, int b, int which, float Q, float lo, float hi)
    {
        const int fDb = which == 1 ? gfB1Db : gfB2Db, fHz = which == 1 ? gfB1Hz : gfB2Hz, fQ = which == 1 ? gfB1Q : gfB2Q;
        const float f = std::min (hi, std::max (lo, peakFreq (t.bandDevDb, b)));
        is.freqHz = f;
        int gr[4]; const int ng = groupsFor (t, b, gr);
        const float cut = fixCut (is.amount);
        float shownCut = 0.0f;
        for (int k = 0; k < ng; ++k)
        {
            const int g = gr[k];
            const float curHz = p[gp (g, fHz)], curDb = p[gp (g, fDb)];
            const bool near = std::fabs (std::log2 (std::max (1.0f, curHz) / f)) < 0.75f;
            const float base = (near && curDb < 0.0f) ? curDb : 0.0f;
            const float nd = std::max (-6.0f, base - cut);
            if (nd >= base - 0.01f) continue; // already at the doctor's limit
            is.fix.add (gp (g, fDb), nd); is.fix.add (gp (g, fHz), std::round (f)); is.fix.add (gp (g, fQ), Q);
            shownCut = std::max (shownCut, base - nd);
        }
        if (is.fix.n > 0) { is.hasFix = true; std::snprintf (is.fix.label, sizeof is.fix.label, "Cut %s %.1f dB", hz (f), shownCut); }
    }

    static const char* hz (float f)
    {
        static char buf[4][16]; static int i = 0;
        char* s = buf[i = (i + 1) & 3];
        if (f >= 1000.0f) std::snprintf (s, 16, "%.1f kHz", f / 1000.0f); else std::snprintf (s, 16, "%.0f Hz", f);
        return s;
    }
    static const char* chName (int c)
    {
        static constexpr const char* n[kMaxCh] = { "L", "R", "C", "LFE", "Ls", "Rs", "Lsr", "Rsr" };
        return c >= 0 && c < kMaxCh ? n[c] : "?";
    }

    void describe (Issue& is, const Analysis& A, const float* p)
    {
        const TapAnalysis& t = A.post;
        char* s = is.text; const size_t S = sizeof is.text;
        Fix& f = is.fix;
        auto done = [&is] (const char* label) { if (is.fix.n > 0) { is.hasFix = true; std::snprintf (is.fix.label, sizeof is.fix.label, "%s", label); } };
        switch (is.kind)
        {
            case kIssueInputClipped:
                std::snprintf (s, S, "Input is clipped (%.0f flat tops a second): it was clipped before this plugin", is.amount); break;
            case kIssueOvers:
                std::snprintf (s, S, "True peak %+.1f dBTP: overs on playback", t.truePeakDb);
                if (p[pBusLimit] < 0.5f || p[pBusCeiling] > -1.0f) { f.add (pBusLimit, 1); f.add (pBusCeiling, std::min (p[pBusCeiling], -1.0f)); }
                done ("Bus limiter at -1 dBTP"); break;
            case kIssueDc:
                std::snprintf (s, S, "DC offset on %s (%.0f dBFS)", chName (t.dcChannel), t.dcDb);
                if (p[pRumbleHp] < 10.0f) f.add (pRumbleHp, 20);
                done ("Rumble filter 20 Hz"); break;
            case kIssueRumble:
            {
                std::snprintf (s, S, "Rumble below 35 Hz, %.0f dB over", is.amount);
                is.freqHz = 25.0f;
                const float cur = p[pRumbleHp];
                const float nv = cur < 10.0f ? (is.amount > 10.0f ? 40.0f : 30.0f) : std::min (60.0f, cur + 10.0f);
                if (nv > cur + 0.5f) f.add (pRumbleHp, nv);
                char lb[40]; std::snprintf (lb, sizeof lb, "Rumble filter %.0f Hz", nv); done (lb); break;
            }
            case kIssueBoom:
            {
                const int b = t.bandDevDb[bSub] > t.bandDevDb[bBass] ? bSub : bBass;
                is.freqHz = peakFreq (t.bandDevDb, b);
                std::snprintf (s, S, "Boomy low end around %s, %.0f dB over", hz (is.freqHz), is.amount);
                int gr[4]; const int ng = groupsFor (t, b, gr);
                const float cut = fixCut (is.amount);
                for (int k = 0; k < ng; ++k)
                {
                    const int g = gr[k];
                    const float cur = std::min (0.0f, p[gp (g, gfLowDb)]);
                    const float nd = std::max (-6.0f, cur - cut);
                    if (nd >= cur - 0.01f) continue;
                    f.add (gp (g, gfLowDb), nd); f.add (gp (g, gfLowHz), 120.0f);
                }
                char lb[40]; std::snprintf (lb, sizeof lb, "Low shelf -%.1f dB", cut); done (lb); break;
            }
            case kIssueMud:
                bellFix (is, t, p, bMud, 1, 1.0f, 150.0f, 450.0f);
                std::snprintf (s, S, "Mud around %s, %.0f dB over", hz (is.freqHz), is.amount); break;
            case kIssueBoxy:
                bellFix (is, t, p, bBoxy, 1, 1.4f, 380.0f, 900.0f);
                std::snprintf (s, S, "Boxy around %s, %.0f dB over", hz (is.freqHz), is.amount); break;
            case kIssueHarsh:
                bellFix (is, t, p, bHarsh, 2, 1.2f, 1800.0f, 5500.0f);
                std::snprintf (s, S, "Harsh around %s, %.0f dB over", hz (is.freqHz), is.amount); break;
            case kIssueSibilance:
                bellFix (is, t, p, bSibilance, 2, 2.0f, 5000.0f, 9500.0f);
                std::snprintf (s, S, "Sibilant around %s, %.0f dB over", hz (is.freqHz), is.amount); break;
            case kIssueThin:
                std::snprintf (s, S, "Thin: the low end is %.0f dB under", is.amount);
                if (p[pWeight] < 60.0f) f.add (pWeight, std::min (60.0f, p[pWeight] + 25.0f));
                done ("Weight +25 %"); break;
            case kIssueDull:
                std::snprintf (s, S, "Dull: the top end is %.0f dB under", is.amount);
                if (p[pAir] < 60.0f) f.add (pAir, std::min (60.0f, p[pAir] + 25.0f));
                done ("Air +25 %"); break;
            case kIssueSquashed:
                std::snprintf (s, S, "Squashed: crest factor %.1f dB", t.crestDb);
                if (p[pPunch] < 50.0f) f.add (pPunch, std::min (50.0f, p[pPunch] + 25.0f));
                done ("Punch +25 %"); break;
            case kIssueMonoCollapse:
            case kIssueFoldCancel:
            {
                const bool mono = is.kind == kIssueMonoCollapse;
                const int a = mono ? t.foldMonoPairA : t.foldStereoPairA, b = mono ? t.foldMonoPairB : t.foldStereoPairB;
                const float db = mono ? t.foldMonoDb : t.foldStereoDb;
                const int ga = a >= 0 ? lay.group[a] : -1, gb = b >= 0 ? lay.group[b] : -1;
                const bool aSur = ga == gSides || ga == gRears, bSur = gb == gSides || gb == gRears;
                if (aSur != bSur && a >= 0)
                {
                    std::snprintf (s, S, "%s and %s cancel in the %s downmix (%.0f dB)", chName (a), chName (b), mono ? "mono" : "stereo", db);
                    const int sg = aSur ? ga : gb;
                    const int cur = (int) std::lround (p[pSurFlip]);
                    f.add (pSurFlip, (float) (cur ^ (sg == gSides ? 1 : 2)));
                    done (sg == gSides ? "Flip side surrounds" : "Flip rear surrounds");
                }
                else if (a == chL && b == chR && t.frontLowCorr < 0.0f && p[pMonoBass] < 200.0f)
                {
                    std::snprintf (s, S, "L and R bass cancel in mono (%.0f dB)", db);
                    const float hzv = is.amount > 6.0f ? 200.0f : 150.0f;
                    f.add (pMonoBass, std::max (p[pMonoBass], hzv));
                    char lb[40]; std::snprintf (lb, sizeof lb, "Mono bass %.0f Hz", std::max (p[pMonoBass], hzv)); done (lb);
                }
                else if (a >= 0)
                    std::snprintf (s, S, "%s and %s cancel in the %s downmix (%.0f dB): check their polarity", chName (a), chName (b), mono ? "mono" : "stereo", db);
                else
                    std::snprintf (s, S, "The %s downmix loses %.0f dB", mono ? "mono" : "stereo", -db);
                break;
            }
            case kIssuePhasey:
                std::snprintf (s, S, "Front image is out of phase (correlation %.2f)", t.frontCorr);
                if (p[pFrontWidth] > 50.0f) f.add (pFrontWidth, std::max (50.0f, std::round (p[pFrontWidth] * 0.75f)));
                done ("Narrow the front"); break;
            case kIssueLfeHot:
            {
                std::snprintf (s, S, "LFE is hot: %.0f dB over the mains' low end", is.amount);
                const float cur = p[gp (gLfe, gfTrim)];
                const float nv = std::max (-12.0f, cur - round05 (std::max (1.0f, is.amount - 3.0f)));
                if (nv < cur - 0.01f) f.add (gp (gLfe, gfTrim), nv);
                char lb[40]; std::snprintf (lb, sizeof lb, "LFE trim %.1f dB", nv); done (lb); break;
            }
            case kIssueLfeHighs:
            {
                std::snprintf (s, S, "LFE carries highs above 200 Hz (%.0f dB)", is.amount);
                const float cur = p[pLfeLowpass];
                const float nv = (cur < 30.0f || cur > 110.0f) ? 110.0f : std::max (60.0f, cur - 20.0f);
                if (std::fabs (nv - cur) > 0.5f) f.add (pLfeLowpass, nv);
                char lb[40]; std::snprintf (lb, sizeof lb, "LFE low-pass %.0f Hz", nv); done (lb); break;
            }
            case kIssueLfePeaks:
                std::snprintf (s, S, "LFE peaks at %.1f dBFS", t.lfePeakDb);
                if (p[pLfeLimit] < 0.5f || p[pLfeCeiling] > -3.0f) { f.add (pLfeLimit, 1); f.add (pLfeCeiling, std::min (p[pLfeCeiling], -3.0f)); }
                done ("LFE limit -3 dB"); break;
            case kIssueDialogue:
                std::snprintf (s, S, "Dialogue buried: centre %.0f dB under the rest at 1-4 kHz", is.amount);
                if (p[pDlgLift] < 60.0f && is.amount > 3.0f && p[gp (gCentre, gfTrim)] < 6.0f)
                {
                    const float up = std::min (4.0f, round05 (is.amount - 2.0f));
                    f.add (pDlgLift, 60); f.add (gp (gCentre, gfTrim), std::min (6.0f, p[gp (gCentre, gfTrim)] + up));
                    char lb[40]; std::snprintf (lb, sizeof lb, "Dialogue lift 60 %%, centre +%.1f", up); done (lb);
                }
                else if (p[pDlgLift] < 60.0f) { f.add (pDlgLift, 60); done ("Dialogue lift 60 %"); }
                else if (p[gp (gCentre, gfTrim)] < 6.0f) { f.add (gp (gCentre, gfTrim), std::min (6.0f, p[gp (gCentre, gfTrim)] + 2.0f)); done ("Centre +2 dB"); }
                break;
            case kIssueLoud:
                std::snprintf (s, S, "Very loud: %.1f LUFS integrated", t.integrated);
                f.add (pSpecOn, 1); done ("Spec Master on"); break;
            case kIssueOffTarget:
                std::snprintf (s, S, "%.1f LUFS, %.1f LU off the %.0f target", A.spec.outLoudness, A.spec.outLoudness - A.spec.target, A.spec.target);
                if (A.spec.riderAtLimit && p[pRiderRange] < 18.0f) { f.add (pRiderRange, std::min (18.0f, p[pRiderRange] + 6.0f)); done ("Rider range +6 dB"); }
                break;
            case kIssueHeadroom:
                std::snprintf (s, S, "Needs %.1f dB more headroom for %.0f LUFS under %.1f dBTP", A.spec.headroomNeededDb, A.spec.target, A.spec.ceiling);
                break;
            case kIssueLra:
                std::snprintf (s, S, "Loudness range %.1f LU, over the %.0f LU limit", t.lra, p[pMaxLra]);
                if (p[pGlueRatio] < 1.01f) { f.add (pGlueRatio, 2.0f); f.add (pGlueThresh, std::min (p[pGlueThresh], -24.0f)); done ("Gentle glue 2:1"); }
                else if (p[pRiderSpeed] < 2.0f) { f.add (pRiderSpeed, 2); done ("Rider fast"); }
                break;
            default: break;
        }
    }

    static void resolveShared (Issue* all, int na, int a, int b)
    {
        Issue* ia = nullptr; Issue* ib = nullptr;
        for (int i = 0; i < na; ++i) { if (all[i].kind == a) ia = &all[i]; if (all[i].kind == b) ib = &all[i]; }
        if (! ia || ! ib) return;
        Issue* lose = ia->severity >= ib->severity ? ib : ia;
        lose->hasFix = false; lose->fix = Fix{};
    }

    Verdict v;
    Layout lay;
    double now = 0.0;
    bool everValid = false;
    int shown[kNumIssueKinds] = {};
    double up[kNumIssueKinds] = {}, down[kNumIssueKinds] = {}, suppressUntil[kNumIssueKinds] = {};
    float lastM[kNumIssueKinds] = {};
};

// AUTO mode (off by default): one small, bounded step from the worst auto-safe fix. The processor
// calls this every 6 s while "auto" is on and applies the changes as one undo step. EQ gains move at
// most 1 dB per step toward the fix; other values are set as the fix says. Returns the count.
inline int autoStep (const Verdict& v, const float* cur, ParamChange* out, int maxOut, int* kindOut = nullptr)
{
    for (int i = 0; i < v.n; ++i)
    {
        const Issue& is = v.issue[i];
        if (! is.hasFix || ! kRules[is.kind].autoSafe) continue;
        int n = 0;
        for (int k = 0; k < is.fix.n && n < maxOut; ++k)
        {
            ParamChange c = is.fix.ch[k];
            const bool dbGain = kParams[c.param].unit[0] == 'd' && kParams[c.param].unit[1] == 'B' && kParams[c.param].kind == kFloat;
            if (dbGain) c.value = cur[c.param] + std::max (-1.0f, std::min (1.0f, c.value - cur[c.param]));
            out[n++] = c;
        }
        if (kindOut) *kindOut = is.kind;
        return n;
    }
    return 0;
}
} // namespace apo
