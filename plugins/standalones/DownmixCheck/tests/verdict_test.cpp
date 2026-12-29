// g++ -std=c++17 -O2 -I plugins/standalones/DownmixCheck/Source plugins/standalones/DownmixCheck/tests/verdict_test.cpp
// The verdict: every problem gets a clear issue with fixes the plugin can really apply, and an all-clear gives none.
#include "DownmixVerdict.h"
#include <cstdio>
#include <string>
using namespace dmx;
static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what); if (! ok) ++fails; }
int main()
{
    Params p;
    { ModeAnalysis m; Verdict v = makeVerdict (m, p); check (v.n == 0 && v.level == 0, "all clear gives no issues"); }
    { ModeAnalysis m; m.flags = flagClipRisk; m.clipPeakDb = 2.3f; Verdict v = makeVerdict (m, p);
      check (v.n == 1 && v.issue[0].kind == issueClip && v.level == 2, "clip risk is an issue");
      check (v.issue[0].nFix == 2 && v.issue[0].fix[0].action == fixNormalise && v.issue[0].fix[1].action == fixTrimDown && v.issue[0].fix[1].value >= 3.0f, "clip risk offers Normalise and a trim of at least 3 dB");
      Params pn = p; pn.normalise = 1; Verdict wn = makeVerdict (m, pn);
      check (wn.n == 1 && wn.issue[0].nFix == 1 && wn.issue[0].fix[0].action == fixTrimDown, "a clip that Normalise does not stop still warns, and offers the trim");
      m.normaliseHelps = false; wn = makeVerdict (m, p);
      check (wn.issue[0].nFix == 1 && wn.issue[0].fix[0].action == fixTrimDown, "7.1 does not offer Normalise");
      FixTarget t[4]; const int n = fixTargets (v.issue[0].fix[1], p, t); check (n == 1 && t[0].value <= -3.0f, "the trim fix writes a lower output trim");
      Params q = p; q.normalise = 1; Verdict w = makeVerdict (m, q); check (w.issue[0].nFix == 1 && w.issue[0].fix[0].action == fixTrimDown, "with Normalise already on only the trim is offered"); }
    { ModeAnalysis m; m.flags = flagPhaseCollapse; m.correlation = -0.6f; m.disappearMask = (1u << chLFE) | (1u << chC); Verdict v = makeVerdict (m, p);
      check (v.n == 1 && v.issue[0].kind == issuePhase && v.issue[0].fix[0].action == fixLfePolarity, "phase collapse with the LFE cancelling offers the LFE polarity flip first");
      Params q = p; q.lfePolarity = 1; FixTarget t[4]; Verdict w = makeVerdict (m, q); fixTargets (w.issue[0].fix[0], q, t); check (w.issue[0].fix[0].action == fixCoefDolby, "once the polarity is flipped the next offer is Dolby style"); }
    { ModeAnalysis m; m.flags = flagMonoLoss; m.monoCollapseDb = -9.0f; Verdict v = makeVerdict (m, p);
      FixTarget t[4]; const int n = fixTargets (v.issue[0].fix[0], p, t);
      check (v.issue[0].kind == issueMono && v.issue[0].fix[0].action == fixSurroundsDown && n == 3 && t[1].value == -9.0f, "mono loss offers lower surrounds (custom side and rear at -9 dB)"); }
    { ModeAnalysis m; m.flags = flagLfeLost; Verdict v = makeVerdict (m, p); check (v.issue[0].kind == issueLfeLost && v.issue[0].fix[0].action == fixFoldLfe, "lost LFE offers Fold LFE");
      Params q = p; q.foldLfe = 1; Verdict w = makeVerdict (m, q); check (w.issue[0].nFix == 0, "nothing to offer when Fold LFE is already on"); }
    { ModeAnalysis m; m.levelLossDb = -9.0f; Verdict v = makeVerdict (m, p); check (v.n == 1 && v.issue[0].kind == issueLoss && v.level == 1 && v.issue[0].fix[0].action == fixTrimUp, "a quiet fold-down is a warning with a trim up"); }
    { ModeAnalysis m; m.disappearMask = 1u << chRs; Verdict v = makeVerdict (m, p); check (v.n == 1 && v.issue[0].kind == issueCancel && v.level == 1, "a cancelling channel is a warning"); }
    { ModeAnalysis m; m.flags = flagClipRisk | flagPhaseCollapse | flagMonoLoss | flagLfeLost; m.clipPeakDb = 1.0f; Verdict v = makeVerdict (m, p); check (v.n == 4 && v.level == 2, "four problems at once are all reported"); }

    // 1.15.0: the pair that cancels, with a fix for just that pair
    {   ModeAnalysis m; m.flags = flagPhaseCollapse; m.disappearMask = (1u << chLs) | (1u << chRs); m.pairA = chLs; m.pairB = chRs; m.pairKeepDb = -30.0f; m.correlation = 0.0f;
        Verdict v = makeVerdict (m, p);
        FixTarget t[4]; const int n = fixTargets (v.issue[0].fix[0], p, t);
        check (v.issue[0].fix[0].action == fixFlipChannel && n == 1 && std::string (t[0].id) == "polRs" && t[0].value == 1.0f, "a cancelling Ls / Rs pair offers inverting Rs");
        Params q = p; q.polMask = 1 << chRs; Verdict w = makeVerdict (m, q);
        check (w.issue[0].fix[0].action == fixFlipChannel && w.issue[0].fix[0].value == (float) chLs, "with Rs already inverted the other channel is offered");
        q.polMask |= 1 << chLs; Verdict x = makeVerdict (m, q);
        check (x.issue[0].fix[0].action != fixFlipChannel, "with both inverted no flip is offered");
        Params r = p; r.polMask = 1 << chRs; FixTarget u[4]; fixTargets (v.issue[0].fix[0], r, u); check (u[0].value == 0.0f, "the flip toggles the channel back when it is already inverted"); }
    {   ModeAnalysis m; m.disappearMask = (1u << chRs) | (1u << chLs); m.pairA = chLs; m.pairB = chRs; Verdict v = makeVerdict (m, p);
        check (v.n == 1 && v.issue[0].kind == issueCancel && v.issue[0].nFix == 1 && v.issue[0].fix[0].action == fixFlipChannel, "a cancelling pair with no collapse flag still gets its flip"); }
    {   ModeAnalysis m; m.flags = flagPhaseCollapse; m.disappearMask = (1u << chLFE) | (1u << chL); m.pairA = chL; m.pairB = chLFE; m.correlation = -0.5f; Verdict v = makeVerdict (m, p);
        check (v.issue[0].fix[0].action == fixLfePolarity, "a pair with the LFE uses the LFE's own polarity switch"); }
    // the centre
    {   ModeAnalysis m; m.centreRelDb = -9.0f; Verdict v = makeVerdict (m, p);
        FixTarget t[4]; const int n = fixTargets (v.issue[0].fix[0], p, t);
        check (v.n == 1 && v.issue[0].kind == issueCentre && v.level == 1 && v.issue[0].fix[0].action == fixCentreUp && n == 4 && t[1].value == 0.0f && t[2].value == -3.0f, "a buried centre is a warning with centre +3 dB (to 0) on Custom, side and rear kept");
        Params q = p; q.coefSet = coefDolbyStyle; fixTargets (makeVerdict (m, q).issue[0].fix[0], q, t); check (t[2].value == -6.0f, "the fix keeps the Dolby-style surround level");
        Params c = p; c.coefSet = coefCustom; c.customCentreDb = 6.0f; check (makeVerdict (m, c).issue[0].nFix == 0, "no fix when the centre is already at +6"); }
    // left / right readings
    {   ModeAnalysis m; Verdict v = makeVerdict (m, p, 5.0f, 0.0f); check (v.n == 1 && v.issue[0].kind == issueLrImbalance && v.level == 1, "a 5 dB left / right gap is a warning");
        Verdict w = makeVerdict (m, p, 2.0f, 3.0f); check (w.n == 0, "a small gap is not mentioned");
        Verdict x = makeVerdict (m, p, 0.0f, 9.0f); check (x.n == 1 && x.issue[0].kind == issueSurImbalance, "a 9 dB surround gap is a warning"); }
    // the checker
    {   ModeAnalysis m; m.flags = flagMonoLoss; m.monoCollapseDb = -9.0f; Verdict before = makeVerdict (m, p);
        FixChecker fc; fc.begin (before.issue[0], before.issue[0].fix[0], listenMono, before);
        check (fc.pending(), "a fix being checked is pending");
        Verdict clear; bool got = false;
        for (int i = 0; i < 100 && ! got; ++i) got = fc.update (clear, listenMono, false, 0.1);
        check (! got && fc.pending(), "no result while nothing plays");
        for (int i = 0; i < 100 && ! got; ++i) got = fc.update (clear, listenMono, true, 0.1);
        check (got && fc.outcome().state == 1, "after 3 s of audio with the issue gone: fixed");
        // unchanged, and withdrawn
        FixChecker f2; f2.begin (before.issue[0], before.issue[0].fix[0], listenMono, before); got = false;
        for (int i = 0; i < 100 && ! got; ++i) got = f2.update (before, listenMono, true, 0.1);
        check (got && f2.outcome().state == 3, "the same issue after the fix: unchanged");
        Verdict again = makeVerdict (m, p); f2.filter (again);
        check (again.issue[0].nFix < before.issue[0].nFix && (again.issue[0].nFix == 0 || again.issue[0].fix[0].action != before.issue[0].fix[0].action), "and that fix is withdrawn");
        // a new problem appears
        FixChecker f3; f3.begin (before.issue[0], before.issue[0].fix[0], listenMono, before);
        ModeAnalysis m3; m3.flags = flagClipRisk; m3.clipPeakDb = 3.0f; Verdict after = makeVerdict (m3, p); got = false;
        for (int i = 0; i < 100 && ! got; ++i) got = f3.update (after, listenMono, true, 0.1);
        check (got && f3.outcome().state == 4 && f3.outcome().other == issueClip, "the issue gone but a clip risk appeared: side effect");
        // worse
        FixChecker f4; f4.begin (before.issue[0], before.issue[0].fix[0], listenMono, before);
        ModeAnalysis m4; m4.flags = flagMonoLoss; m4.monoCollapseDb = -14.0f; Verdict worse = makeVerdict (m4, p); got = false;
        for (int i = 0; i < 100 && ! got; ++i) got = f4.update (worse, listenMono, true, 0.1);
        check (got && f4.outcome().state == 5, "a deeper collapse after the fix: worse");
        // better
        FixChecker f5; f5.begin (before.issue[0], before.issue[0].fix[0], listenMono, before);
        ModeAnalysis m5; m5.flags = flagMonoLoss; m5.monoCollapseDb = -6.1f; Verdict bet = makeVerdict (m5, p); got = false;
        for (int i = 0; i < 100 && ! got; ++i) got = f5.update (bet, listenMono, true, 0.1);
        check (got && f5.outcome().state == 2, "a shallower collapse after the fix: better");
        // another listen mode cancels the check
        FixChecker f6; f6.begin (before.issue[0], before.issue[0].fix[0], listenMono, before);
        check (! f6.update (clear, listenStereo, true, 5.0) && ! f6.pending(), "changing the listen mode cancels the check"); }
    std::printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails != 0;
}
