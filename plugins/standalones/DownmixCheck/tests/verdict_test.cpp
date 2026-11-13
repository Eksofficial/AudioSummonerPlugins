// g++ -std=c++17 -O2 -I plugins/standalones/DownmixCheck/Source plugins/standalones/DownmixCheck/tests/verdict_test.cpp
// The verdict: every problem gets a clear issue with fixes the plugin can really apply, and an all-clear gives none.
#include "DownmixVerdict.h"
#include <cstdio>
using namespace dmx;
static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what); if (! ok) ++fails; }
int main()
{
    Params p;
    { ModeAnalysis m; Verdict v = makeVerdict (m, p); check (v.n == 0 && v.level == 0, "all clear gives no issues"); }
    { ModeAnalysis m; m.flags = flagClipRisk; m.foldPeakDb = 2.3f; Verdict v = makeVerdict (m, p);
      check (v.n == 1 && v.issue[0].kind == issueClip && v.level == 2, "clip risk is an issue");
      check (v.issue[0].nFix == 2 && v.issue[0].fix[0].action == fixNormalise && v.issue[0].fix[1].action == fixTrimDown && v.issue[0].fix[1].value >= 3.0f, "clip risk offers Normalise and a trim of at least 3 dB");
      FixTarget t[3]; const int n = fixTargets (v.issue[0].fix[1], p, t); check (n == 1 && t[0].value <= -3.0f, "the trim fix writes a lower output trim");
      Params q = p; q.normalise = 1; Verdict w = makeVerdict (m, q); check (w.issue[0].nFix == 1 && w.issue[0].fix[0].action == fixTrimDown, "with Normalise already on only the trim is offered"); }
    { ModeAnalysis m; m.flags = flagPhaseCollapse; m.correlation = -0.6f; m.disappearMask = (1u << chLFE) | (1u << chC); Verdict v = makeVerdict (m, p);
      check (v.n == 1 && v.issue[0].kind == issuePhase && v.issue[0].fix[0].action == fixLfePolarity, "phase collapse with the LFE cancelling offers the LFE polarity flip first");
      Params q = p; q.lfePolarity = 1; FixTarget t[3]; Verdict w = makeVerdict (m, q); fixTargets (w.issue[0].fix[0], q, t); check (w.issue[0].fix[0].action == fixCoefDolby, "once the polarity is flipped the next offer is Dolby style"); }
    { ModeAnalysis m; m.flags = flagMonoLoss; m.monoCollapseDb = -9.0f; Verdict v = makeVerdict (m, p);
      FixTarget t[3]; const int n = fixTargets (v.issue[0].fix[0], p, t);
      check (v.issue[0].kind == issueMono && v.issue[0].fix[0].action == fixSurroundsDown && n == 3 && t[1].value == -9.0f, "mono loss offers lower surrounds (custom side and rear at -9 dB)"); }
    { ModeAnalysis m; m.flags = flagLfeLost; Verdict v = makeVerdict (m, p); check (v.issue[0].kind == issueLfeLost && v.issue[0].fix[0].action == fixFoldLfe, "lost LFE offers Fold LFE");
      Params q = p; q.foldLfe = 1; Verdict w = makeVerdict (m, q); check (w.issue[0].nFix == 0, "nothing to offer when Fold LFE is already on"); }
    { ModeAnalysis m; m.levelLossDb = -9.0f; Verdict v = makeVerdict (m, p); check (v.n == 1 && v.issue[0].kind == issueLoss && v.level == 1 && v.issue[0].fix[0].action == fixTrimUp, "a quiet fold-down is a warning with a trim up"); }
    { ModeAnalysis m; m.disappearMask = 1u << chRs; Verdict v = makeVerdict (m, p); check (v.n == 1 && v.issue[0].kind == issueCancel && v.level == 1, "a cancelling channel is a warning"); }
    { ModeAnalysis m; m.flags = flagClipRisk | flagPhaseCollapse | flagMonoLoss | flagLfeLost; m.foldPeakDb = 1.0f; Verdict v = makeVerdict (m, p); check (v.n == 4 && v.level == 2, "four problems at once are all reported"); }
    std::printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails != 0;
}
