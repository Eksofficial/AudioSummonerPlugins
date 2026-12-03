// DownmixVerdict.h - turns the engine's analysis into a plain verdict: what is wrong with this fold-down, why,
// and which settings of the plugin fix it. Plain C++17, no JUCE (Downmix Check 1.3).
#pragma once

#include "DownmixDsp.h"
#include <algorithm>
#include <cmath>

namespace dmx
{
enum IssueKind : int { issueClip = 0, issuePhase, issueMono, issueLfeLost, issueLoss, issueCancel, kNumIssueKinds };
// what a fix button does
enum FixAction : int { fixNone = 0, fixNormalise, fixTrimDown, fixTrimUp, fixFoldLfe, fixLfePolarity, fixCoefDolby, fixSurroundsDown };

struct Fix { int action = fixNone; float value = 0.0f; };
struct Issue
{
    int kind = issueClip;
    float amount = 0.0f;          // the number that matters (dBFS peak, correlation, dB loss, ...)
    uint32_t channels = 0;        // bit c = input channel c is involved (cancelling)
    Fix fix[2];
    int nFix = 0;
};
struct Verdict
{
    int level = 0;                // 0 all clear, 1 worth a look, 2 fix this
    int n = 0;
    Issue issue[6];
};

// the verdict for one listen mode (m) with the plugin's current settings (p); lfeInvolved: the LFE is among the cancelling channels
inline Verdict makeVerdict (const ModeAnalysis& m, const Params& p)
{
    Verdict v;
    auto add = [&v] (int kind, float amount, uint32_t channels = 0) -> Issue&
    {
        Issue& i = v.issue[v.n++]; i = Issue{}; i.kind = kind; i.amount = amount; i.channels = channels; return i;
    };
    auto fix = [] (Issue& i, int action, float value = 0.0f) { if (i.nFix < 2) { i.fix[i.nFix].action = action; i.fix[i.nFix].value = value; ++i.nFix; } };

    if ((m.flags & flagClipRisk) != 0)
    {
        Issue& i = add (issueClip, m.foldPeakDb);
        if (! p.normalise) fix (i, fixNormalise);
        const float down = std::min (12.0f, std::max (1.0f, std::ceil (m.foldPeakDb + 1.0f)));
        if (p.outputTrimDb > -23.0f) fix (i, fixTrimDown, down);
    }
    if ((m.flags & flagPhaseCollapse) != 0)
    {
        Issue& i = add (issuePhase, m.correlation, m.disappearMask);
        const bool lfeIn = (m.disappearMask & (1u << chLFE)) != 0;
        if (lfeIn && ! p.lfePolarity) fix (i, fixLfePolarity);
        if (p.coefSet != coefDolbyStyle) fix (i, fixCoefDolby);
    }
    if ((m.flags & flagMonoLoss) != 0)
    {
        Issue& i = add (issueMono, m.monoCollapseDb, m.disappearMask);
        if (! (p.coefSet == coefCustom && p.customSideDb <= -8.9f && p.customRearDb <= -8.9f)) fix (i, fixSurroundsDown, -9.0f);
        if (p.coefSet != coefDolbyStyle) fix (i, fixCoefDolby);
    }
    if ((m.flags & flagLfeLost) != 0)
    {
        Issue& i = add (issueLfeLost, m.lfeLostDb);
        if (! p.foldLfe) fix (i, fixFoldLfe);
    }
    if (m.levelLossDb < -6.0f && (m.flags & flagPhaseCollapse) == 0)
    {
        Issue& i = add (issueLoss, m.levelLossDb);
        if (! p.normalise && (m.flags & flagClipRisk) == 0) fix (i, fixTrimUp, std::min(12.0f, std::ceil (-m.levelLossDb * 0.5f)));
    }
    if (m.disappearMask != 0 && (m.flags & (flagPhaseCollapse | flagMonoLoss)) == 0)
        add (issueCancel, 0.0f, m.disappearMask);

    for (int k = 0; k < v.n; ++k)
        if (v.issue[k].kind == issueClip || v.issue[k].kind == issuePhase || v.issue[k].kind == issueMono || v.issue[k].kind == issueLfeLost) v.level = 2;
    if (v.n > 0 && v.level == 0) v.level = 1;
    return v;
}

// The settings that a fix changes (for the editor): the parameter ids and the values to write.
struct FixTarget { const char* id; float value; };
inline int fixTargets (const Fix& f, const Params& p, FixTarget out[3])
{
    switch (f.action)
    {
        case fixNormalise:      out[0] = { "normalise", 1.0f }; return 1;
        case fixTrimDown:       out[0] = { "outputTrimDb", std::max (-24.0f, p.outputTrimDb - f.value) }; return 1;
        case fixTrimUp:         out[0] = { "outputTrimDb", std::min (12.0f, p.outputTrimDb + f.value) }; return 1;
        case fixFoldLfe:        out[0] = { "foldLfe", 1.0f }; return 1;
        case fixLfePolarity:    out[0] = { "lfePolarity", p.lfePolarity ? 0.0f : 1.0f }; return 1;
        case fixCoefDolby:      out[0] = { "coefSet", (float) coefDolbyStyle }; return 1;
        case fixSurroundsDown:  out[0] = { "coefSet", (float) coefCustom }; out[1] = { "customSideDb", f.value }; out[2] = { "customRearDb", f.value }; return 3;
        default: return 0;
    }
}
}
