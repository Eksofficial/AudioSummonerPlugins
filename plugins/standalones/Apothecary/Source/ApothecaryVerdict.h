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
#include <cstring>

namespace apo
{
enum IssueKind : int
{
    kIssueInputClipped = 0, kIssueOvers, kIssueDc, kIssueRumble, kIssueBoom, kIssueMud, kIssueBoxy,
    kIssueHarsh, kIssueSibilance, kIssueThin, kIssueDull, kIssueSquashed, kIssueMonoCollapse,
    kIssueFoldCancel, kIssuePhasey, kIssueLfeHot, kIssueLfeHighs, kIssueLfePeaks, kIssueDialogue,
    kIssueLoud, kIssueOffTarget, kIssueHeadroom, kIssueLra,
    kIssueImbalance, kIssueSurImbalance, kIssuePumping, kIssueJumps, kNumIssueKinds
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
    { "Stereo imbalance",  1.5f,  3.0f, 0.5f, false }, // |L - R| level (dB)
    { "Surround imbalance",3.0f,  6.0f, 1.0f, false }, // largest |left - right| of the side and rear pairs (dB)
    { "Pumping",           4.0f,  7.0f, 1.0f, false }, // swing of the glue's gain reduction in a rhythm (dB)
    { "Loudness jumps",    6.0f, 10.0f, 1.5f, false }, // a lasting step up between 3 s blocks (LU)
};

// What each rule means and what its FIX does (shown when you hover a line in the doctor).
struct Explain { const char* why; const char* fix; };
inline constexpr Explain kExplain[kNumIssueKinds] = {
    { "Flat-topped waves mean the sound was clipped before it reached this plugin. That distortion cannot be taken out again.", "No fix here: bring the source back down and re-export, or limit earlier in the chain." },
    { "Peaks above 0 dBFS distort at conversion and in lossy codecs (MP3, AAC, game audio compression).", "Turns on the bus limiter at -1 dBTP, or a gentle 2:1 glue if it is already on." },
    { "A constant offset wastes headroom and clicks when sounds start or stop.", "Turns the rumble filter on at 20 Hz, which removes it." },
    { "Energy under 35 Hz uses up headroom and makes small speakers pump, but nobody hears it.", "Raises the rumble filter (up to 60 Hz)." },
    { "More sub and bass than the rest of the mix: boomy on every system, and the limiter works for the bass.", "Cuts the low shelf on the speaker groups that carry the excess (never more than 6 dB)." },
    { "Too much around 150-400 Hz: the mix sounds thick and instruments blur into each other.", "Puts a wide cut where the bump sits, on the groups that carry it (never more than 6 dB)." },
    { "Too much around 400-800 Hz: a closed-in, cardboard sound.", "Puts a cut where the bump sits, on the groups that carry it (never more than 6 dB)." },
    { "Too much around 2-5 kHz: tiring and hard on the ears at volume.", "Puts a cut where the bump sits, on the groups that carry it (never more than 6 dB)." },
    { "Too much around 5-9 kHz: hissy S and T sounds.", "Puts a cut where the bump sits, on the groups that carry it (never more than 6 dB)." },
    { "Less bass than the rest of the mix: small and weak.", "Raises Weight (at most 60 %, at the same loudness)." },
    { "Less top end than the rest of the mix: dark and lifeless.", "Raises Air (at most 60 %, at the same loudness)." },
    { "Peaks barely stand out from the average level: over-compressed, tiring, no punch.", "Raises Punch (at most 50 %). The real cure is less compression or limiting before this plugin." },
    { "Part of the mix cancels when summed to mono (phones, smart speakers): voices or bass can vanish.", "Makes the bass mono below 150-200 Hz, or flips the surrounds that cancel." },
    { "Part of the 5.1 / 7.1 mix cancels in the stereo downmix.", "Flips the polarity of the surrounds that cancel, or makes the bass mono." },
    { "Left and right are partly opposite in polarity: thin, hollow, and gone in mono.", "Narrows the front width by a quarter. Check the polarity of the sources too." },
    { "The LFE is louder than the mains' own low end: boomy on a subwoofer, absent on everything else.", "Lowers the LFE trim (at most 12 dB)." },
    { "The LFE carries content above 200 Hz: the sub rattles and can be located by ear.", "Moves the LFE low-pass to 60-110 Hz." },
    { "The LFE peaks close to full scale and can clip the subwoofer path.", "Turns on LFE Limit at -3 dBTP." },
    { "Speech in the centre sits lower than the other channels in its band: hard to follow.", "Raises Dialogue Lift (up to 60 %) or the centre trim (up to +6 dB)." },
    { "Above -9 LUFS with no delivery spec: no platform takes it that loud.", "Turns on the loudness target at the delivery level picked on the LOUDNESS tab." },
    { "The loudness landed away from the spec's target.", "Lets the ride go 6 dB further when it is at its range. Otherwise by hand: a faster ride." },
    { "Even at the ride's full range the mix cannot reach the target under the ceiling.", "No automatic fix: raise the peak ceiling, lower the target, or tame the peaks earlier in the mix." },
    { "The loudness range is wider than the spec allows.", "Adds a gentle glue or a faster ride." },
    { "One side is louder than the other: the image leans.", "No automatic fix: look for the loudest element and its pan." },
    { "The left and right surrounds (or rears) are at different levels: the room feels lopsided.", "No automatic fix: check the pan and level of the surround sources." },
    { "The glue compressor's gain reduction swings in a rhythm: the whole mix breathes with the loudest hits.", "Slows the glue: attack at least 20 ms and a longer release." },
    { "A section is a lot louder than the one before it and stays there: listeners reach for the volume.", "No automatic fix: even out the sections, or turn on the loudness target." } };
static_assert (sizeof (kExplain) / sizeof (kExplain[0]) == (unsigned) kNumIssueKinds, "explain table and issue kinds disagree");

inline const char* issueUnit (int k)
{
    switch (k)
    {
        case kIssueInputClipped: return "/s";
        case kIssueDc: case kIssueLfePeaks: return " dBFS";
        case kIssueLoud: return " LUFS";
        case kIssueOffTarget: case kIssueLra: case kIssueJumps: return " LU";
        case kIssuePhasey: return "";
        default: return " dB";
    }
}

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
// What happened after a fix was applied (judged ~10 s later, when the analysis has caught up).
struct Outcome
{
    uint32_t serial = 0;       // increments every time a new result is ready
    bool pending = false;      // a fix was applied and is being checked
    int kind = -1;             // the issue that was fixed
    int state = 0;             // 0 none, 1 fixed, 2 better, 3 no effect, 4 side effect, 5 worse
    int other = -1;            // state 4: the issue that appeared
    float before = 0.0f, after = 0.0f, otherBefore = 0.0f, otherAfter = 0.0f;
    bool fromAuto = false;
    double age = 0.0;          // seconds since the result (state != 0) or since the fix (pending)
    int nRevert = 0; ParamChange revert[12];   // the values the fix replaced
    bool hasBand = false; float bandBefore[kNumBands] = {};  // the spectrum (deviation) when the fix was applied
    char text[120] = {};
};
struct Verdict
{
    int level = 0;          // 0 ALL CLEAR, 1 WORTH A LOOK, 2 PROBLEMS
    int n = 0, problems = 0;
    bool listening = true;  // not enough (non-silent) audio yet: show "LISTENING..."
    char headline[24] = "LISTENING";
    Issue issue[6];
    Outcome outcome;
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
        ctx = std::min ((int) kCtxReference, std::max (0, (int) std::lround (p[pContext])));
        feedRings (A, p, dt);
        for (int b = 0; b < kNumBands; ++b) lastBand[b] = t.bandDevDb[b];

        float m[kNumIssueKinds];
        for (int k = 0; k < kNumIssueKinds; ++k) m[k] = measure (k, A, p);
        for (int k = 0; k < kNumIssueKinds; ++k) lastRaw[k] = m[k];
        evaluatePending (m);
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
            const float lk = lookOf (k), pr = problemOf (k);
            if (is.level == 2) is.severity = 2.0f + std::max (0.0f, mShown[k] - pr) / std::max (1.0f, pr - lk);
            else is.severity = 1.0f + std::min (0.99f, std::max (0.0f, mShown[k] - lk) / std::max (0.1f, pr - lk));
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
        nv.outcome = outc;
        nv.outcome.pending = pend.active;
        if (pend.active) { nv.outcome.kind = pend.kind; nv.outcome.age = now - pend.born; nv.outcome.fromAuto = pend.fromAuto; }
        else if (outc.state != 0) nv.outcome.age = now - outc.age;   // outc.age holds the time it was made
        if (! pend.active && outc.state != 0 && nv.outcome.age > 45.0) { outc = Outcome{ }; outc.serial = nv.outcome.serial; nv.outcome = outc; }
        v = nv;
        return v;
    }

    const Verdict& current() const { return v; }
    // the UI calls this after it applied an issue's fix: that issue is hidden for 5 s
    void fixApplied (int kind) { if (kind >= 0 && kind < kNumIssueKinds) { suppressUntil[kind] = now + 5.0; shown[kind] = 0; up[kind] = down[kind] = 0.0; } }
    // The same, and the fix is checked ~10 s later: did the issue go, and did another one appear?
    // `revert` holds the values the fix replaced (so a bad result can be undone).
    void fixApplied (int kind, float before, const ParamChange* revert, int nRevert, bool fromAuto)
    {
        if (kind < 0 || kind >= kNumIssueKinds) return;
        fixApplied (kind);
        pend = Pending{};
        pend.active = true; pend.kind = kind; pend.before = before; pend.born = now; pend.due = now + kSettle; pend.fromAuto = fromAuto;
        for (int i = 0; i < kNumIssueKinds; ++i) pend.snap[i] = lastRaw[i];
        for (int b = 0; b < kNumBands; ++b) pend.band[b] = lastBand[b];
        pend.nRevert = std::min (nRevert, 12);
        for (int i = 0; i < pend.nRevert; ++i) pend.revert[i] = revert[i];
        outc = Outcome{ }; outc.serial = ++outcSerial;
        outc.hasBand = true; for (int b = 0; b < kNumBands; ++b) outc.bandBefore[b] = lastBand[b];
    }
    bool verifying() const { return pend.active; }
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
            case kIssueSquashed:     return t.shortTerm > -40.0f ? kContextCrestRef[ctx] - t.crestDb : kNa;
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
            case kIssueImbalance:
                return (lay.nCh >= 2 && t.channelRmsDb[chL] > -60.0f && t.channelRmsDb[chR] > -60.0f) ? std::fabs (t.channelRmsDb[chL] - t.channelRmsDb[chR]) : kNa;
            case kIssueSurImbalance:
            {
                if (! surround) return kNa;
                float w = kNa;
                if (t.channelRmsDb[chLs] > -60.0f && t.channelRmsDb[chRs] > -60.0f) w = std::fabs (t.channelRmsDb[chLs] - t.channelRmsDb[chRs]);
                if (lay.nCh == 8 && t.channelRmsDb[chLsr] > -60.0f && t.channelRmsDb[chRsr] > -60.0f) w = std::max (w, std::fabs (t.channelRmsDb[chLsr] - t.channelRmsDb[chRsr]));
                return w;
            }
            case kIssuePumping:      return pumpSwing;
            case kIssueJumps:        return jumpStep;
            default: return kNa;
        }
    }

    // ---- the slow histories behind Pumping and Loudness jumps (one step per update) ----------
    void feedRings (const Analysis& A, const float* p, double dt)
    {
        // glue gain reduction, 10 Hz, last 4 s
        float gr = 0.0f;
        if (p[pGlueRatio] > 1.005f) for (int g = 0; g < kNumGroups; ++g) gr = std::max (gr, -A.dyn.glueGrDb[g]);
        grRing[grPos] = gr; grPos = (grPos + 1) % kGrN; grCount = std::min (kGrN, grCount + 1);
        pumpSwing = -1.0e9f;
        if (grCount >= kGrN && p[pGlueRatio] > 1.005f)
        {
            float lo = 1.0e9f, hi = -1.0e9f; int rev = 0; float prevD = 0.0f;
            for (int i = 0; i < kGrN; ++i)
            {
                const float x = grRing[(grPos + i) % kGrN];
                lo = std::min (lo, x); hi = std::max (hi, x);
                if (i > 0)
                {
                    const float d = x - grRing[(grPos + i - 1) % kGrN];
                    if (std::fabs (d) > 0.4f) { if (prevD != 0.0f && (d > 0.0f) != (prevD > 0.0f)) ++rev; prevD = d; }
                }
            }
            pumpSwing = rev >= 4 ? hi - lo : 0.0f;
        }
        // loudness: 3 s means of the momentary loudness, last 30 s
        loudAcc += A.post.momentary * dt; loudT += dt;
        if (loudT >= 3.0)
        {
            const float mean = (float) (loudAcc / loudT);
            loudAcc = 0.0; loudT = 0.0;
            for (int i = 0; i + 1 < kBlkN; ++i) blk[i] = blk[i + 1];
            blk[kBlkN - 1] = mean; blkCount = std::min (kBlkN, blkCount + 1);
            jumpStep = -1.0e9f;
            if (blkCount >= 4)
            {
                float best = 0.0f;
                for (int i = kBlkN - blkCount; i + 1 < kBlkN; ++i)
                {
                    if (blk[i] < -55.0f) continue;
                    const float step = blk[i + 1] - blk[i];
                    // a step only counts when the new level holds (a hit that decays is not a jump)
                    if (i + 2 < kBlkN && blk[i + 2] < blk[i + 1] - 2.0f) continue;
                    if (i + 2 >= kBlkN) continue;
                    best = std::max (best, step);
                }
                jumpStep = best;
            }
        }
    }

    // the checks a fix is held to once the analysis has caught up
    void evaluatePending (const float* m)
    {
        if (! pend.active || now < pend.due) return;
        const int k = pend.kind;
        if (m[k] < -1.0e8f) { pend.active = false; return; }   // cannot be measured any more: drop it
        pend.active = false;
        Outcome o;
        o.serial = ++outcSerial; o.kind = k; o.before = pend.before; o.after = m[k]; o.fromAuto = pend.fromAuto; o.age = now;
        o.nRevert = pend.nRevert; for (int i = 0; i < pend.nRevert; ++i) o.revert[i] = pend.revert[i];
        o.hasBand = true; for (int b = 0; b < kNumBands; ++b) o.bandBefore[b] = pend.band[b];
        const float drop = o.before - o.after;
        int state = o.after < lookOf (k) ? 1 : (drop >= 0.5f ? 2 : (drop > -0.5f ? 3 : 5));
        // did something else cross into view?
        float worst = 0.0f; int wk = -1;
        for (int j = 0; j < kNumIssueKinds; ++j)
        {
            if (j == k || m[j] < -1.0e8f || pend.snap[j] < -1.0e8f) continue;
            const float rise = m[j] - pend.snap[j];
            if (m[j] >= lookOf (j) && pend.snap[j] < lookOf (j) && rise >= 3.0f && rise > worst) { worst = rise; wk = j; }
        }
        if (wk >= 0) { state = 4; o.other = wk; o.otherBefore = pend.snap[wk]; o.otherAfter = m[wk]; }
        o.state = state;
        const char* un = issueUnit (k);
        const char* nm = kRules[k].name;
        switch (state)
        {
            case 1: std::snprintf (o.text, sizeof o.text, "%s fixed: %.1f -> %.1f%s", nm, o.before, o.after, un); break;
            case 2: std::snprintf (o.text, sizeof o.text, "%s better: %.1f -> %.1f%s, not gone yet", nm, o.before, o.after, un); break;
            case 3: std::snprintf (o.text, sizeof o.text, "%s unchanged (%.1f -> %.1f%s): the fix did not help", nm, o.before, o.after, un); break;
            case 4: std::snprintf (o.text, sizeof o.text, "%s %.1f -> %.1f%s, but %s rose %.1f -> %.1f%s", nm, o.before, o.after, un, kRules[wk].name, o.otherBefore, o.otherAfter, issueUnit (wk)); break;
            default: std::snprintf (o.text, sizeof o.text, "%s got worse (%.1f -> %.1f%s): the fix backfired", nm, o.before, o.after, un); break;
        }
        // a fix that did not help, hurt or made something else worse is not offered again for a while
        if (state >= 3) blockedUntil[k] = now + 300.0;
        outc = o;
    }

    float scaleOf (int k) const
    {
        if (k >= kIssueRumble && k <= kIssueDull) return kContextTonalScale[ctx];
        if (k == kIssueJumps) return kContextJumpScale[ctx];
        return 1.0f;
    }
    float lookOf (int k) const { return kRules[k].look * scaleOf (k); }
    float problemOf (int k) const { return kRules[k].problem * scaleOf (k); }

    void track (int k, float m, double dt)
    {
        if (now < suppressUntil[k]) { shown[k] = 0; up[k] = down[k] = 0.0; return; }
        const IssueRule& r = kRules[k];
        const float lk = lookOf (k), pr = problemOf (k);
        int raw = m >= pr ? 2 : (m >= lk ? 1 : 0);
        if (shown[k] >= 2 && m >= pr - r.hyst) raw = 2;
        else if (shown[k] >= 1 && m >= lk - r.hyst) raw = std::max (raw, 1);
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
                f.add (pSpecOn, 1); done ("Loudness target on"); break;
            case kIssueOffTarget:
                std::snprintf (s, S, "%.1f LUFS, %.1f LU off the %.0f target", A.spec.outLoudness, A.spec.outLoudness - A.spec.target, A.spec.target);
                if (A.spec.riderAtLimit && p[pRiderRange] < 18.0f) { f.add (pRiderRange, std::min (18.0f, p[pRiderRange] + 6.0f)); done ("Ride up to: +6 dB"); }
                break;
            case kIssueHeadroom:
                std::snprintf (s, S, "Needs %.1f dB more headroom for %.0f LUFS under %.1f dBTP", A.spec.headroomNeededDb, A.spec.target, A.spec.ceiling);
                break;
            case kIssueLra:
                std::snprintf (s, S, "Loudness range %.1f LU, over the %.0f LU limit", t.lra, p[pMaxLra]);
                if (p[pGlueRatio] < 1.01f) { f.add (pGlueRatio, 2.0f); f.add (pGlueThresh, std::min (p[pGlueThresh], -24.0f)); done ("Gentle glue 2:1"); }
                else if (p[pRiderSpeed] < 2.0f) { f.add (pRiderSpeed, 2); done ("Ride speed: fast"); }
                break;
            case kIssueImbalance:
                std::snprintf (s, S, "The %s side is %.1f dB louder than the %s: the image leans", t.channelRmsDb[chL] > t.channelRmsDb[chR] ? "left" : "right", is.amount, t.channelRmsDb[chL] > t.channelRmsDb[chR] ? "right" : "left"); break;
            case kIssueSurImbalance:
                std::snprintf (s, S, "The left and right surrounds differ by %.1f dB", is.amount); break;
            case kIssuePumping:
            {
                std::snprintf (s, S, "The glue is pumping: its gain reduction swings %.0f dB in a rhythm", is.amount);
                const float att = std::max (p[pGlueAttack], 20.0f), rel = std::min (800.0f, std::max (p[pGlueRelease] * 1.6f, 300.0f));
                if (att > p[pGlueAttack] + 0.5f || rel > p[pGlueRelease] + 5.0f)
                {
                    f.add (pGlueAttack, att); f.add (pGlueRelease, rel);
                    char lb[40]; std::snprintf (lb, sizeof lb, "Slower glue %.0f / %.0f ms", att, std::round (rel)); done (lb);
                }
                break;
            }
            case kIssueJumps:
                std::snprintf (s, S, "A section is %.0f LU louder than the one before and stays there", is.amount); break;
            default: break;
        }
        // a fix that already failed once is not offered again for a while (and Auto skips it)
        if (is.hasFix && now < blockedUntil[is.kind])
        {
            is.hasFix = false; is.fix = Fix{};
            const size_t n = std::strlen (s);
            std::snprintf (s + n, S - n, " (its fix did not help: by hand)");
        }
    }

    static void resolveShared (Issue* all, int na, int a, int b)
    {
        Issue* ia = nullptr; Issue* ib = nullptr;
        for (int i = 0; i < na; ++i) { if (all[i].kind == a) ia = &all[i]; if (all[i].kind == b) ib = &all[i]; }
        if (! ia || ! ib) return;
        Issue* lose = ia->severity >= ib->severity ? ib : ia;
        if (! lose->hasFix) return;
        lose->hasFix = false; lose->fix = Fix{};
        const Issue* win = lose == ia ? ib : ia;
        if (! win->hasFix) return;
        const size_t n = std::strlen (lose->text);   // say why this line has no button
        std::snprintf (lose->text + n, sizeof lose->text - n, " (fix the %s first)", win->kind == kIssueMud ? "mud" : win->kind == kIssueBoxy ? "boxy band" : win->kind == kIssueHarsh ? "harsh band" : "sibilance");
    }

    Verdict v;
    Layout lay;
    double now = 0.0;
    bool everValid = false;
    int shown[kNumIssueKinds] = {};
    double up[kNumIssueKinds] = {}, down[kNumIssueKinds] = {}, suppressUntil[kNumIssueKinds] = {};
    float lastM[kNumIssueKinds] = {};
    float lastRaw[kNumIssueKinds] = {}, lastBand[kNumBands] = {};
    int ctx = 0;
    double blockedUntil[kNumIssueKinds] = {};
    // fix checking
    static constexpr double kSettle = 10.0;   // the analysis follows with about 2.5 s, so this is ~4 time constants
    struct Pending
    {
        bool active = false, fromAuto = false; int kind = -1; float before = 0.0f; double born = 0.0, due = 0.0;
        float snap[kNumIssueKinds] = {}; float band[kNumBands] = {};
        int nRevert = 0; ParamChange revert[12];
    } pend;
    Outcome outc; uint32_t outcSerial = 0;
    // histories
    static constexpr int kGrN = 40, kBlkN = 10;
    float grRing[kGrN] = {}; int grPos = 0, grCount = 0; float pumpSwing = -1.0e9f;
    float blk[kBlkN] = {}; int blkCount = 0; double loudAcc = 0.0, loudT = 0.0; float jumpStep = -1.0e9f;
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
