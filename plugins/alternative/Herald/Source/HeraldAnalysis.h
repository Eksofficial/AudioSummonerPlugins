#pragma once

// Herald analysis: the line records, the performance model (shared by Live, the scanned map and
// renderTake), the View the editor reads, and the plain verdict with fixes. Plain C++17, no JUCE.
//
// The engine (HeraldDsp.h) fills a View in fillView() (audio thread, the kit's try-lock); the
// editor copies it (proc.copyView) and runs a VerdictKeeper on it (message thread).

#include "HeraldParams.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace hrl
{
    constexpr int kMaxLines = 2048;        // lines the map holds (saved with the session)
    constexpr int kMaxMapFrames = 180000;  // ride frames the map holds (10 ms each: 30 min of lines)
    constexpr int kMaxCover = 32;          // scanned stretches of the timeline
    constexpr int kRecent = 32;            // live lines shown / used by the verdict in Live

    enum LineType : uint8_t { ltVoiced = 0, ltWhisper = 1 };
    enum LineFlag : uint8_t { lfCut = 1, lfBoostLimited = 2, lfCutLimited = 4, lfNudged = 8, lfRelearn = 16 };   // lfCut: heard in part; lfRelearn: Line gap changed (Auto learns it again)

    //==========================================================================
    // The performance model.
    //
    // Each line has a raw loudness L (LUFS, K-weighted, voiced frames only, gated -10 dB under the
    // line's own mean) and two effort cues measured on its voiced frames: the tilt T (dB, the
    // 1.1-4.5 kHz band over the 140 Hz-1.1 kHz band, power weighted) and the pitch (mean log2 F0).
    // Louder acting is brighter and higher (about 0.6 dB of tilt and 0.5 semitone per dB of vocal
    // effort, inverted here as 1.6 dB per dB of tilt and 0.6 dB per semitone); a whisper has no
    // voicing and is meant about 14 dB under the normal voice. Mic distance and gain move every
    // band of a line together, so they change L but not these cues.
    //
    //   refs:  T_ref, F_ref = medians over the voiced lines; L_ref = median L of the lines whose
    //          prediction is inside the dead zone (normal effort) = this recording's normal level
    //   pred = 1.6 (T - T_ref) + 0.6 x 12 (log2 F0 - F_ref)      (whisper: the character's value)
    //   D    = L - L_ref                                          (the line's raw deviation)
    //   E    = 0 if |pred| < dead zone, else clamp (D, pred - |pred|/2, pred + |pred|/2)
    //          (the part of D the effort explains; the rest is the recording)
    //   gain = clamp (Level x (Target + Keep x E - L), -Max cut, +Max boost) + nudge
    constexpr float kTiltWeight = 1.6f;     // dB of intended level per dB of tilt
    constexpr float kF0Weight = 0.6f;       // dB of intended level per semitone
    constexpr float kWindowFrac = 0.5f;     // E may differ from the prediction by this fraction of it
    constexpr float kEffortMin = -24.0f, kEffortMax = 18.0f;

    struct LineFeat { float L = -70.0f, T = 0.0f, f0lg = 0.0f; uint8_t type = ltVoiced; };
    struct Refs { float L = -24.0f, T = 0.0f, F = 0.0f; bool valid = false; };
    struct GainParams { float target = -24.0f, keep = 0.5f, level = 1.0f, maxBoost = 12.0f, maxCut = 18.0f; int character = kCharCustom; };

    inline GainParams gainParams (const float* p)
    {
        GainParams g;
        g.target = effectiveTarget (p);
        g.keep = std::clamp (p[pKeep] / 100.0f, 0.0f, 1.0f);
        g.level = std::clamp (p[pLevel] / 100.0f, 0.0f, 1.0f);
        g.maxBoost = p[pMaxBoost]; g.maxCut = p[pMaxCut];
        g.character = std::clamp ((int) std::lround (p[pCharacter]), 0, kNumCharacters - 1);
        return g;
    }

    inline float predictEffort (const LineFeat& f, const Refs& r, int character)
    {
        if (f.type == ltWhisper) return kCharacters[character].whisperPredDb;
        if (f.f0lg <= 0.0f || r.F <= 0.0f) return kTiltWeight * (f.T - r.T);
        return kTiltWeight * (f.T - r.T) + kF0Weight * 12.0f * (f.f0lg - r.F);
    }

    inline float effortPart (float D, float pred, int character)
    {
        if (std::abs (pred) < kCharacters[character].deadzoneDb) return 0.0f;
        const float w = kWindowFrac * std::abs (pred);
        return std::clamp (std::clamp (D, pred - w, pred + w), kEffortMin, kEffortMax);
    }

    inline float lineGainDb (float L, float E, const GainParams& g, float nudge, uint8_t* flags = nullptr)
    {
        float d = g.level * (g.target + g.keep * E - L);
        uint8_t f = 0;
        if (d > g.maxBoost) { d = g.maxBoost; f |= lfBoostLimited; }
        if (d < -g.maxCut) { d = -g.maxCut; f |= lfCutLimited; }
        if (nudge != 0.0f) f |= lfNudged;
        if (flags != nullptr) *flags = (uint8_t) ((*flags & (lfCut | lfRelearn)) | f);
        return d + nudge;
    }

    inline float medianOf (float* a, int n)
    {
        if (n <= 0) return 0.0f;
        std::nth_element (a, a + n / 2, a + n);
        const float hi = a[n / 2];
        if ((n & 1) != 0) return hi;
        std::nth_element (a, a + n / 2 - 1, a + n);
        return 0.5f * (a[n / 2 - 1] + hi);
    }

    // scratch: at least n floats (no allocation)
    inline Refs computeRefs (const LineFeat* L, int n, int character, float* scratch)
    {
        Refs r;
        if (n <= 0) return r;
        int m = 0;
        for (int i = 0; i < n; ++i) if (L[i].type == ltVoiced) scratch[m++] = L[i].T;
        r.T = m > 0 ? medianOf (scratch, m) : 0.0f;
        m = 0;
        for (int i = 0; i < n; ++i) if (L[i].type == ltVoiced && L[i].f0lg > 0.0f) scratch[m++] = L[i].f0lg;
        r.F = m > 0 ? medianOf (scratch, m) : 0.0f;
        m = 0;
        for (int i = 0; i < n; ++i)
            if (std::abs (predictEffort (L[i], r, character)) < kCharacters[character].deadzoneDb) scratch[m++] = L[i].L;
        if (m > 0) r.L = medianOf (scratch, m);
        else
        {
            for (int i = 0; i < n; ++i) scratch[m++] = L[i].L - predictEffort (L[i], r, character);
            r.L = medianOf (scratch, m);
        }
        r.valid = true;
        return r;
    }

    //==========================================================================
    // One line, as the editor sees it (the map's lines and the recent live lines).
    struct LineInfo
    {
        uint32_t id = 0;           // stable id (events address lines by it)
        int64_t start = -1;        // host timeline sample of its start (map: at the map's sample rate; live: -1 if no position)
        int32_t length = 0;        // samples
        float lufs = -70.0f;       // raw speech loudness (LUFS)
        float tilt = 0.0f;         // effort cue: high band over low band (dB)
        float f0Hz = 0.0f;         // mean pitch (0 = none: whisper)
        float pred = 0.0f;         // predicted intended level against this voice's normal lines (dB)
        float effort = 0.0f;       // E: the part of the deviation the acting explains (dB)
        float gainDb = 0.0f;       // the line's chosen gain, nudge included (dB)
        float nudgeDb = 0.0f;      // the user's nudge (dB, +-6)
        float outLufs = -70.0f;    // lufs + gainDb
        float offDb = 0.0f;        // (out without nudge) - (target + keep x effort): 0 = where it should be
        uint8_t type = ltVoiced, flags = 0;
    };

    // Everything the editor reads. Plain data; the map part is copied only when mapSerial changes.
    struct View
    {
        // now
        float gainDb = 0.0f;          // gain applied now (dB)
        float baseDb = 0.0f;          // the line's base gain now (dB)
        float rideDb = 0.0f;          // the ride inside the line now (dB)
        float limitDb = 0.0f;         // true-peak limiter gain reduction now (dB, >= 0)
        bool  speech = false;         // the input (look-ahead side) is speech now
        bool  inLine = false;         // the output is inside a line now
        float inSpeechLufs = -70.0f, outSpeechLufs = -70.0f;     // speech loudness, last 3 s (LUFS)
        float inDialogLufs = -70.0f, outDialogLufs = -70.0f;     // speech-gated loudness since the analysis reset
        float floorDb = -100.0f;      // input noise floor (dBFS, 100 Hz-8 kHz)
        float targetDb = -24.0f;      // the effective target (spec / Target + character offset)
        // the current or last line, and MATCH LINE
        float lastLufs = -70.0f, lastGainDb = 0.0f, lastEffort = 0.0f;
        float matchTarget = -24.0f;   // the Target value MATCH LINE asks for (written by the editor)
        uint32_t matchSerial = 0;     // goes up each time cmdMatchLine latched a line
        // live lines (newest at (recentHead - 1) & (kRecent - 1))
        LineInfo recent[kRecent];
        int recentHead = 0, recentCount = 0;
        // the scanned map (sorted by start)
        LineInfo map[kMaxLines];
        int mapCount = 0;
        uint32_t mapSerial = 0;       // goes up on every change of the map or its gains
        double mapSampleRate = 0.0;
        int64_t cover[kMaxCover][2] = {};   // scanned stretches [start, end) in map samples
        int coverCount = 0;
        bool mapFull = false;
        float refLufs = -70.0f, refTilt = 0.0f, refF0 = 0.0f;    // the map's normal-voice references
        // transport
        int64_t playPos = -1;         // host position of the output now (map samples), -1 unknown
        bool posValid = false, covered = false, usingMap = false, scanning = false;   // scanning: a Scanned pass is recording
        bool learning = false;        // Auto: the transport plays and new lines are being learned into the map
        int mode = kModeAuto;         // kModeAuto, kModeLive, kModeScanned
        uint32_t staleCount = 0;      // Auto: map lines dropped because the audio under them changed (learned again)
        uint32_t scanPassSerial = 0;  // goes up when a scan pass ends (transport stop or jump while scanning)
        double seconds = 0.0;         // audio seen since the analysis reset
        double notScannedSeconds = 0.0;   // Scanned mode: seconds of playback just now outside the map
        int latency = 0;
        float latencyMs = 0.0f;
        uint32_t serial = 0;
    };

    //==========================================================================
    // The verdict
    enum Issue : int { kQuiet = 0, kLoud, kNoiseLift, kNotScanned, kNumIssues };
    enum VerdictState : int { vListening = -1, vAllEven = 0, vLinesOff = 1, vNotes = 2 };

    struct FixTarget { int param = -1; float value = 0.0f; };   // index into kParams
    struct VLine
    {
        int issue = kQuiet;
        float amount = 0.0f;
        int lines = 0;                 // lines it is about
        int firstLine = -1;            // 0-based index in the list it read (the map, or the recent live lines)
        char text[96] = {};
        char fixLabel[32] = {};
        FixTarget fix[3];
        int nFix = 0;
    };
    struct Verdict
    {
        int state = vListening;
        int linesOff = 0;
        char headline[32] = "LISTENING...";
        VLine line[5];
        int n = 0;
    };

    struct VerdictRules
    {
        static constexpr int minLines = 3;               // fewer: LISTENING...
        static constexpr float offOn = 3.0f, offOff = 2.0f;      // a line is off by this much (dB, per-line hysteresis)
        static constexpr double onHold = 1.0, offHold = 2.0;     // seconds an issue must hold to switch
        static constexpr float liftOn = 6.0f, liftOff = 4.0f;    // pause gain (dB)
        static constexpr float liftFloorDb = -66.0f;             // ... and the lifted room tone above this (dBFS)
        static constexpr float liftFix = 3.0f;                   // Pause Lift the fix sets
        static constexpr double notScannedOn = 1.0;              // seconds of unscanned playback in Scanned
    };

    // Does the view's line list come from the map? (Auto and Scanned, when the map has lines)
    inline bool viewUsesMap (const View& v) { return v.mode != kModeLive && v.mapCount > 0; }

    // The lines the verdict reads: the map in Auto and Scanned (when it has lines), else the recent live lines (oldest first).
    inline int verdictLines (const View& v, const LineInfo** out)
    {
        if (viewUsesMap (v))
        {
            for (int i = 0; i < v.mapCount; ++i) out[i] = &v.map[i];
            return v.mapCount;
        }
        int n = 0;
        for (int i = 0; i < v.recentCount; ++i) out[n++] = &v.recent[(v.recentHead - v.recentCount + i + kRecent) & (kRecent - 1)];
        return n;
    }

    // "Level lines now": Live -> Auto (it remembers the lines; a replay is exact); Scanned -> arm Scan (play the region once)
    inline int levelNowFix (const float* p, FixTarget out[3])
    {
        int n = 0;
        const int m = (int) std::lround (p[pMode]);
        if (m == kModeLive) out[n++] = { pMode, (float) kModeAuto };
        else if (m == kModeScanned && p[pScan] < 0.5f) out[n++] = { pScan, 1.0f };
        return n;
    }

    // MATCH LINE: the Target (and Spec -> Custom) that keeps the latched line where it is
    inline int matchLineFix (const View& v, const float* p, FixTarget out[2])
    {
        int n = 0;
        const float t = std::clamp (std::round (v.matchTarget * 2.0f) / 2.0f, kParams[pTarget].lo, kParams[pTarget].hi);
        if (std::abs (t - p[pTarget]) > 1e-4f) out[n++] = { pTarget, t };
        if ((int) std::lround (p[pSpec]) != kSpecCustom) out[n++] = { pSpec, (float) kSpecCustom };
        return n;
    }

    // Picking a character from the list: the character and its Keep / Ride / Range (Custom: the character only)
    inline int characterFix (int c, const float* p, FixTarget out[4])
    {
        c = std::clamp (c, 0, kNumCharacters - 1);
        int n = 0;
        auto set = [&] (int param, float value) { if (std::abs (value - p[param]) > 1e-4f) out[n++] = { param, value }; };
        set (pCharacter, (float) c);
        if (c != kCharCustom) { set (pKeep, kCharacters[c].keep); set (pRide, kCharacters[c].ride); set (pRideRange, kCharacters[c].range); }
        return n;
    }

    // The room-tone lift in pauses the current settings give (dB): Pause Lift caps the lower of two neighbours' gains.
    inline float pauseLiftDb (const LineInfo* const* L, int n, const float* p)
    {
        float lift = -100.0f;
        for (int i = 0; i + 1 < n; ++i) lift = std::max (lift, std::min (L[i]->gainDb, L[i + 1]->gainDb));
        return std::min (lift, p[pPauseLift]);
    }

    class VerdictKeeper
    {
    public:
        void reset() { for (int k = 0; k < kNumIssues; ++k) { bad[k] = false; tBad[k] = tGood[k] = 0.0; } nFlag = 0; }

        // dt: seconds since the last call; p: the plugin's parameter values (table order)
        Verdict update (const View& v, const float* p, double dt)
        {
            Verdict out;
            const LineInfo* L[kMaxLines];
            const int n = verdictLines (v, L);
            if (n < VerdictRules::minLines) { std::snprintf (out.headline, sizeof (out.headline), "LISTENING..."); return out; }

            // per-line hysteresis: a flagged line stays flagged until it is back within offOff
            uint32_t keepIds[kFlags]; int nKeep = 0;
            int nq = 0, nl = 0, firstQ = -1, firstL = -1;
            float sumQ = 0, sumL = 0, needBoost = 0, needCut = 0;
            bool qLimited = false, lLimited = false;
            const GainParams gp = gainParams (p);
            for (int i = 0; i < n; ++i)
            {
                const float off = L[i]->offDb;
                const bool was = flagged (L[i]->id);
                const float thr = was ? VerdictRules::offOff : VerdictRules::offOn;
                if (std::abs (off) < thr) continue;
                if (nKeep < kFlags) keepIds[nKeep++] = L[i]->id;
                const float want = gp.target + gp.keep * L[i]->effort - L[i]->lufs;   // the full correction (input side)
                if (off < 0) { ++nq; sumQ -= off; if (firstQ < 0) firstQ = i; needBoost = std::max (needBoost, want); qLimited |= (L[i]->flags & lfBoostLimited) != 0; }
                else         { ++nl; sumL += off; if (firstL < 0) firstL = i; needCut = std::max (needCut, -want); lLimited |= (L[i]->flags & lfCutLimited) != 0; }
            }
            nFlag = nKeep; for (int i = 0; i < nKeep; ++i) flagIds[i] = keepIds[i];

            const float lift = pauseLiftDb (L, n, p);
            const bool liftOn = lift > VerdictRules::liftOn && v.floorDb + lift > VerdictRules::liftFloorDb;
            const bool liftOff = lift < VerdictRules::liftOff || v.floorDb + lift < VerdictRules::liftFloorDb - 2.0f;
            const bool nsOn = v.mode == kModeScanned && v.notScannedSeconds >= VerdictRules::notScannedOn;

            const bool on[kNumIssues] = { nq > 0, nl > 0, liftOn, nsOn };
            const bool off[kNumIssues] = { nq == 0, nl == 0, liftOff, ! nsOn };
            for (int k = 0; k < kNumIssues; ++k)
            {
                if (on[k]) { tBad[k] += dt; tGood[k] = 0; if (tBad[k] >= VerdictRules::onHold) bad[k] = true; }
                else if (off[k]) { tGood[k] += dt; tBad[k] = 0; if (tGood[k] >= VerdictRules::offHold) bad[k] = false; }
                else { tBad[k] = tGood[k] = 0; }
            }

            const bool live = v.mode == kModeLive || (v.mode == kModeScanned && v.mapCount == 0);   // Auto: the next pass plays the map
            int notes = 0;
            for (int k = 0; k < kNumIssues; ++k)
            {
                if (! bad[k]) continue;
                if (k == kQuiet && nq == 0) continue;
                if (k == kLoud && nl == 0) continue;
                if (k == kQuiet || k == kLoud) out.linesOff += k == kQuiet ? nq : nl; else ++notes;
                if (out.n >= 5) continue;
                VLine& l = out.line[out.n++];
                l.issue = k;
                int nf = 0;
                auto set = [&] (int param, float value)
                {
                    value = std::clamp (value, kParams[param].lo, kParams[param].hi);
                    if (std::abs (value - p[param]) > 1e-4f && nf < 3) l.fix[nf++] = { param, value };
                };
                if (k == kQuiet || k == kLoud)
                {
                    const bool q = k == kQuiet;
                    const int cnt = q ? nq : nl;
                    l.lines = cnt; l.firstLine = q ? firstQ : firstL;
                    l.amount = std::round ((q ? sumQ : sumL) / (float) cnt);
                    if (cnt == 1) std::snprintf (l.text, sizeof (l.text), "Line %d is %d dB %s", l.firstLine + 1, (int) l.amount, q ? "quieter" : "louder");
                    else std::snprintf (l.text, sizeof (l.text), "%d lines are %d dB %s than the rest", cnt, (int) l.amount, q ? "quieter" : "louder");
                    const bool limited = q ? qLimited : lLimited;
                    if (limited || ! live)
                    {
                        // bounded, from input-side numbers: pressing it twice changes nothing more
                        if (q) set (pMaxBoost, std::max (p[pMaxBoost], std::ceil (needBoost + 0.5f)));
                        else   set (pMaxCut, std::max (p[pMaxCut], std::ceil (needCut + 0.5f)));
                        if (p[pLevel] < 100.0f) set (pLevel, 100.0f);
                        std::snprintf (l.fixLabel, sizeof (l.fixLabel), q ? "Allow more boost" : "Allow more cut");
                    }
                    else
                    {
                        FixTarget f[3]; const int m = levelNowFix (p, f);
                        for (int i = 0; i < m; ++i) l.fix[nf++] = f[i];
                        if (p[pLevel] < 100.0f) set (pLevel, 100.0f);
                        std::snprintf (l.fixLabel, sizeof (l.fixLabel), (int) std::lround (p[pMode]) == kModeLive ? "Use Auto" : "Level lines now");
                    }
                }
                else if (k == kNoiseLift)
                {
                    l.amount = std::round (lift);
                    std::snprintf (l.text, sizeof (l.text), "Noise lifts in pauses at this setting (+%d dB)", (int) l.amount);
                    set (pPauseLift, std::min (p[pPauseLift], VerdictRules::liftFix));
                    std::snprintf (l.fixLabel, sizeof (l.fixLabel), "Keep pauses down");
                }
                else if (k == kNotScanned)
                {
                    l.amount = (float) v.notScannedSeconds;
                    std::snprintf (l.text, sizeof (l.text), "This part is not scanned: Live is riding it");
                    FixTarget f[3]; const int m = levelNowFix (p, f);
                    for (int i = 0; i < m; ++i) l.fix[nf++] = f[i];
                    std::snprintf (l.fixLabel, sizeof (l.fixLabel), "Scan it");
                }
                l.nFix = nf;
                if (nf == 0) l.fixLabel[0] = 0;
            }

            if (out.linesOff > 0)
            {
                out.state = vLinesOff;
                if (out.linesOff == 1) std::snprintf (out.headline, sizeof (out.headline), "1 LINE OFF");
                else std::snprintf (out.headline, sizeof (out.headline), "%d LINES OFF", out.linesOff);
            }
            else if (notes > 0)
            {
                out.state = vNotes;
                if (notes == 1) std::snprintf (out.headline, sizeof (out.headline), "ALL EVEN, 1 NOTE");
                else std::snprintf (out.headline, sizeof (out.headline), "ALL EVEN, %d NOTES", notes);
            }
            else { out.state = vAllEven; std::snprintf (out.headline, sizeof (out.headline), "ALL EVEN"); }
            return out;
        }

        bool isBad (int k) const { return bad[k]; }

    private:
        static constexpr int kFlags = 256;
        bool flagged (uint32_t id) const { for (int i = 0; i < nFlag; ++i) if (flagIds[i] == id) return true; return false; }
        bool bad[kNumIssues] = {};
        double tBad[kNumIssues] = {}, tGood[kNumIssues] = {};
        uint32_t flagIds[kFlags] = {};
        int nFlag = 0;
    };

    // Apply a verdict line's fix to a parameter array (tests; the editor sets parameters through the host as one undo step).
    inline void applyFix (const VLine& l, float* p) { for (int i = 0; i < l.nFix; ++i) p[l.fix[i].param] = l.fix[i].value; }
}
