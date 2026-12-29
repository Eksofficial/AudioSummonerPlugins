// DownmixVerdict.h - turns the engine's analysis into a plain verdict: what is wrong with this fold-down, why,
// and which settings of the plugin fix it. Plain C++17, no JUCE (Downmix Check 1.3).
#pragma once

#include "DownmixDsp.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace dmx
{
enum IssueKind : int { issueClip = 0, issuePhase, issueMono, issueLfeLost, issueLoss, issueCancel, issueCentre, issueLrImbalance, issueSurImbalance, kNumIssueKinds };
// what a fix button does
enum FixAction : int { fixNone = 0, fixNormalise, fixTrimDown, fixTrimUp, fixFoldLfe, fixLfePolarity, fixCoefDolby, fixSurroundsDown, fixFlipChannel, fixCentreUp, kNumFixActions };

struct Fix { int action = fixNone; float value = 0.0f; };
struct Issue
{
    int kind = issueClip;
    float amount = 0.0f;          // the number that matters (dBFS peak, correlation, dB loss, ...)
    uint32_t channels = 0;        // bit c = input channel c is involved (cancelling)
    int pairA = -1, pairB = -1;   // the pair that cancels most (phase / cancel issues)
    float pairKeepDb = 0.0f;      // what that pair keeps of its power when summed
    float badness = 0.0f;         // >= 0, bigger is worse, in the issue's own unit: what a fix is judged by
    Fix fix[2];
    int nFix = 0;
};
struct Verdict
{
    int level = 0;                // 0 all clear, 1 worth a look, 2 fix this
    int n = 0;
    Issue issue[8];
};

// the verdict for one listen mode (m) with the plugin's current settings (p); lfeInvolved: the LFE is among the cancelling channels
inline float centreDbOf (const Params& p) { return p.coefSet == coefCustom ? p.customCentreDb : -3.0f; }
// the side / rear coefficients of the current set, in dB (for a fix that moves to Custom and changes only one of them)
inline void setDbOf (const Params& p, float& c, float& sd, float& rr)
{
    c = -3.0f; sd = -3.0f; rr = -3.0f;
    if (p.coefSet == coefLoudSurrounds) sd = rr = -1.5f;
    else if (p.coefSet == coefDolbyStyle) sd = -6.0f;
    else if (p.coefSet == coefCustom) { c = p.customCentreDb; sd = p.customSideDb; rr = p.customRearDb; }
}
inline int popcount8 (uint32_t m) { int n = 0; for (int c = 0; c < 8; ++c) n += (m >> c) & 1u; return n; }
inline const char* kPolId[kNumCh] = { "polL", "polR", "polC", nullptr, "polLs", "polRs", "polLsr", "polRsr" };

inline Verdict makeVerdict (const ModeAnalysis& m, const Params& p, float lrImbalanceDb = 0.0f, float surImbalanceDb = 0.0f)
{
    Verdict v;
    auto add = [&v, &m] (int kind, float amount, uint32_t channels = 0) -> Issue&
    {
        Issue& i = v.issue[v.n++]; i = Issue{}; i.kind = kind; i.amount = amount; i.channels = channels;
        i.pairA = m.pairA; i.pairB = m.pairB; i.pairKeepDb = m.pairKeepDb; return i;
    };
    // the channel to invert for the pair that cancels most: the later one (a surround before a front), unless it is the LFE
    // (it has its own switch) or already inverted; -1 when there is nothing to offer
    auto flipCandidate = [&m, &p] () -> int
    {
        if (m.pairA < 0) return -1;
        const int hi = std::max (m.pairA, m.pairB), lo = std::min (m.pairA, m.pairB);
        if (hi == chLFE || lo == chLFE) return -1;
        for (int c : { hi, lo }) if (! ((p.polMask >> c) & 1)) return c;
        return -1;
    };
    auto fix = [] (Issue& i, int action, float value = 0.0f) { if (i.nFix < 2) { i.fix[i.nFix].action = action; i.fix[i.nFix].value = value; ++i.nFix; } };

    if ((m.flags & flagClipRisk) != 0)
    {
        Issue& i = add (issueClip, m.clipPeakDb);   // as it leaves the plugin: Normalise and Trim are already in it
        i.badness = std::max (0.0f, m.clipPeakDb);
        if (! p.normalise && m.normaliseHelps) fix (i, fixNormalise);
        const float down = std::min (12.0f, std::max (1.0f, std::ceil (m.clipPeakDb + 1.0f)));
        if (p.outputTrimDb > -23.0f) fix (i, fixTrimDown, down);
    }
    if ((m.flags & flagPhaseCollapse) != 0)
    {
        Issue& i = add (issuePhase, m.correlation, m.disappearMask);
        i.badness = (float) popcount8 (m.disappearMask) + 5.0f * std::max (0.0f, -m.correlation);
        const bool lfeIn = (m.disappearMask & (1u << chLFE)) != 0;
        const int fc = flipCandidate();
        if (fc >= 0) fix (i, fixFlipChannel, (float) fc);
        else if (lfeIn && ! p.lfePolarity) fix (i, fixLfePolarity);
        if (p.coefSet != coefDolbyStyle) fix (i, fixCoefDolby);
    }
    if ((m.flags & flagMonoLoss) != 0)
    {
        Issue& i = add (issueMono, m.monoCollapseDb, m.disappearMask);
        i.badness = -m.monoCollapseDb;
        { const int fc = flipCandidate(); if (fc >= 0) fix (i, fixFlipChannel, (float) fc); }
        if (! (p.coefSet == coefCustom && p.customSideDb <= -8.9f && p.customRearDb <= -8.9f)) fix (i, fixSurroundsDown, -9.0f);
        if (p.coefSet != coefDolbyStyle) fix (i, fixCoefDolby);
    }
    if ((m.flags & flagLfeLost) != 0)
    {
        Issue& i = add (issueLfeLost, m.lfeLostDb);
        i.badness = m.lfeLostDb;
        if (! p.foldLfe) fix (i, fixFoldLfe);
    }
    if (m.levelLossDb < -6.0f && (m.flags & flagPhaseCollapse) == 0)
    {
        Issue& i = add (issueLoss, m.levelLossDb);
        i.badness = -m.levelLossDb;
        if (! p.normalise && (m.flags & flagClipRisk) == 0) fix (i, fixTrimUp, std::min(12.0f, std::ceil (-m.levelLossDb * 0.5f)));
    }
    if (m.disappearMask != 0 && (m.flags & (flagPhaseCollapse | flagMonoLoss)) == 0)
    {
        Issue& i = add (issueCancel, 0.0f, m.disappearMask);
        i.badness = (float) popcount8 (m.disappearMask);
        const int fc = flipCandidate(); if (fc >= 0) fix (i, fixFlipChannel, (float) fc);
    }
    if (m.centreRelDb < -3.0f)
    {
        Issue& i = add (issueCentre, m.centreRelDb);
        i.badness = -m.centreRelDb;
        if (centreDbOf (p) < 5.9f) fix (i, fixCentreUp, std::min (6.0f, centreDbOf (p) + 3.0f));
    }
    if (lrImbalanceDb >= 3.0f) { Issue& i = add (issueLrImbalance, lrImbalanceDb); i.badness = lrImbalanceDb; }
    if (surImbalanceDb >= 4.0f) { Issue& i = add (issueSurImbalance, surImbalanceDb); i.badness = surImbalanceDb; }

    for (int k = 0; k < v.n; ++k)
        if (v.issue[k].kind == issueClip || v.issue[k].kind == issuePhase || v.issue[k].kind == issueMono || v.issue[k].kind == issueLfeLost) v.level = 2;
    if (v.n > 0 && v.level == 0) v.level = 1;
    return v;
}

// The settings that a fix changes (for the editor): the parameter ids and the values to write.
struct FixTarget { const char* id; float value; };
inline int fixTargets (const Fix& f, const Params& p, FixTarget out[4])
{
    switch (f.action)
    {
        case fixNormalise:      out[0] = { "normalise", 1.0f }; return 1;
        case fixTrimDown:       out[0] = { "outputTrimDb", std::max (-24.0f, p.outputTrimDb - f.value) }; return 1;
        case fixTrimUp:         out[0] = { "outputTrimDb", std::min (12.0f, p.outputTrimDb + f.value) }; return 1;
        case fixFoldLfe:        out[0] = { "foldLfe", 1.0f }; return 1;
        case fixLfePolarity:    out[0] = { "lfePolarity", p.lfePolarity ? 0.0f : 1.0f }; return 1;
        case fixCoefDolby:      out[0] = { "coefSet", (float) coefDolbyStyle }; return 1;
        case fixFlipChannel:
        {
            const int c = (int) f.value;
            if (c < 0 || c >= kNumCh || kPolId[c] == nullptr) return 0;
            out[0] = { kPolId[c], ((p.polMask >> c) & 1) ? 0.0f : 1.0f }; return 1;
        }
        case fixCentreUp:
        {
            float c, sd, rr; setDbOf (p, c, sd, rr);
            out[0] = { "coefSet", (float) coefCustom }; out[1] = { "customCentreDb", f.value }; out[2] = { "customSideDb", sd }; out[3] = { "customRearDb", rr };
            return 4;   // Custom, with the side and rear values of the set it replaces
        }
        case fixSurroundsDown:  out[0] = { "coefSet", (float) coefCustom }; out[1] = { "customSideDb", f.value }; out[2] = { "customRearDb", f.value }; return 3;
        default: return 0;
    }
}

inline const char* issueName (int k)
{
    static const char* n[kNumIssueKinds] = { "Clip risk", "Phase collapse", "Mono loss", "LFE lost", "Quiet fold-down", "Cancelling channels", "Centre buried", "Left / right imbalance", "Surround imbalance" };
    return k >= 0 && k < kNumIssueKinds ? n[k] : "?";
}

// What a fix did, judged a few seconds of audio later (1.15.0). 1 fixed, 2 better, 3 unchanged, 4 a new problem appeared, 5 worse.
struct FixOutcome
{
    uint32_t serial = 0;
    bool pending = false;
    int state = 0, kind = -1, other = -1, action = fixNone;
    float before = 0.0f, after = 0.0f;
    double age = 0.0;          // seconds since the result
    char text[140] = {};
};

// Message thread. begin() when a fix button is pressed; update() every tick with the verdict for the listen mode and whether audio is playing.
// A fix that did not help (3), hurt (5) or made another problem appear (4) is withdrawn for five minutes.
class FixChecker
{
public:
    static constexpr double kSettle = 3.0;    // seconds of playing audio before the result is judged (the analysis follows with 0.3 s)
    static constexpr double kBlock = 300.0, kShow = 40.0;

    void begin (const Issue& is, const Fix& fix, int mode, const Verdict& before)
    {
        pend = true; kind = is.kind; action = fix.action; key = keyOf (fix); mode_ = mode; badBefore = is.badness; settled = 0.0;
        kindsBefore = 0; for (int i = 0; i < before.n; ++i) kindsBefore |= 1u << before.issue[i].kind;
        out = FixOutcome{}; out.serial = ++serial;
    }
    bool pending() const { return pend; }
    const FixOutcome& outcome() const { return out; }

    // true when a new result became ready
    bool update (const Verdict& v, int mode, bool active, double dt)
    {
        clock += dt;
        if (! pend)
        {
            if (out.state != 0 && clock - doneAt > kShow) { const uint32_t sr = out.serial; out = FixOutcome{}; out.serial = sr; }
            else if (out.state != 0) out.age = clock - doneAt;
            return false;
        }
        if (mode != mode_) { pend = false; return false; }   // another listen mode: the numbers cannot be compared
        if (! active) return false;
        settled += dt;
        if (settled < kSettle) return false;
        pend = false;
        const Issue* now = nullptr;
        for (int i = 0; i < v.n; ++i) if (v.issue[i].kind == kind) now = &v.issue[i];
        FixOutcome o; o.serial = ++serial; o.kind = kind; o.action = action; o.before = badBefore; o.after = now ? now->badness : 0.0f;
        int st = ! now ? 1 : (o.after <= 0.7f * o.before ? 2 : (o.after > 1.3f * o.before + 0.2f ? 5 : 3));
        for (int i = 0; i < v.n; ++i)
            if (v.issue[i].kind != kind && ! (kindsBefore & (1u << v.issue[i].kind)) && v.issue[i].badness >= 1.0f
                && ! (related (kind) && related (v.issue[i].kind)))   // 1.15.1: a faint or kindred issue is not a side effect
            { st = 4; o.other = v.issue[i].kind; break; }
        o.state = st;
        const char* nm = issueName (kind);
        switch (st)
        {
            case 1: std::snprintf (o.text, sizeof o.text, "%s fixed: %.1f -> %.1f", nm, o.before, o.after); break;
            case 2: std::snprintf (o.text, sizeof o.text, "%s better: %.1f -> %.1f, not gone yet", nm, o.before, o.after); break;
            case 3: std::snprintf (o.text, sizeof o.text, "%s unchanged (%.1f -> %.1f): the fix did not help", nm, o.before, o.after); break;
            case 4: std::snprintf (o.text, sizeof o.text, "%s %.1f -> %.1f, but %s appeared", nm, o.before, o.after, issueName (o.other)); break;
            default: std::snprintf (o.text, sizeof o.text, "%s got worse (%.1f -> %.1f): the fix backfired", nm, o.before, o.after); break;
        }
        if (st >= 3) blockedUntil[key] = clock + kBlock;
        o.age = 0.0; out = o; doneAt = clock;
        return true;
    }

    // takes the fixes that already failed out of a verdict
    void filter (Verdict& v) const
    {
        for (int i = 0; i < v.n; ++i)
        {
            Issue& is = v.issue[i];
            int k = 0;
            for (int j = 0; j < is.nFix; ++j)
                if (! (blockedUntil[keyOf (is.fix[j])] > clock)) is.fix[k++] = is.fix[j];
            is.nFix = k;
        }
    }
    bool isBlocked (const Fix& f) const { return blockedUntil[keyOf (f)] > clock; }

private:
    static bool related (int k) { return k == issuePhase || k == issueMono || k == issueCancel; }   // one polarity fault shows as several
    static int keyOf (const Fix& f) { return (f.action * 16 + (f.action == fixFlipChannel ? ((int) f.value & 15) : 0)) % kKeys; }
    static constexpr int kKeys = kNumFixActions * 16;
    bool pend = false; int kind = -1, action = fixNone, key = 0, mode_ = 0; float badBefore = 0.0f; double settled = 0.0;
    uint32_t kindsBefore = 0, serial = 0; double clock = 0.0, doneAt = 0.0;
    FixOutcome out;
    double blockedUntil[kKeys] = {};
};
}
