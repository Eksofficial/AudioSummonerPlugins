#pragma once

// Conclave: the ties. One layer drives another from the inside, note by note (brief, section 5).
//   Schedule    which layer is computed first, and which ties read the source's previous block because they close a loop
//   TieCtl      one tie's controls for one block, in plain units
//   TieState    one tie of one voice: the drive (pick-up, filters, envelope, limiter, delay) and the six kinds with their fallbacks
// Plain C++, nothing allocated after prepare().

#include "ConclaveSpirit.h"
#include "ConclaveState.h"
#include "ConclaveSimd.h"
#include "ForgedCore.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace cnc
{
    // ---- the two dials that change with the kind (host 0..1), and what a new tie should be given. "Own" is stored in ConclaveState
    // (tieS (t, zOwn)) and means what the page says for each kind, so whoever makes a tie writes these three starting values.
    inline const DialInfo kTieDial[kTieKinds][2] = {
        { {"Threshold",-60,0,-30,"dB",0,1}, {"Response",-100,100,0,"%",0,0} },
        { {"Colour",-12,12,0,"dB/oct",0,1}, {"Focus",0,100,0,"%",0,0} },
        { {"Bands",8,32,24,"",24,0},        {"Formant",-12,12,0,"st",0,1} },
        { {"Range",0,16,8,"",0,1},          {"Key track",0,100,100,"%",0,0} },
        { {"Bias",0,100,0,"%",0,0},         {"Rectify",0,100,0,"%",0,0} },
        { {"Threshold",-60,0,-45,"dB",0,1}, {"Slope",1,20,20,": 1",0,1} },
    };
    inline const char* const kTieOwnName[kTieKinds] = { "Own hits", "Own drive", "Unvoiced", "Own mod", "Dry", "Floor" };
    constexpr float kRingIron = 0.036f, kRingStrings = 0.034f;      // tie Excite into an engine that rings: the level its shadow may reach
    constexpr float kTieOwnDef[kTieKinds] = { 100, 100, 0, 100, 100, 0 };
    inline float tieDialValue (int kind, int k, float norm) { const auto& d = kTieDial[kind][k]; return warp (norm, d.lo, d.hi, d.centre); }
    inline float tieDialDefault (int kind, int k) { const auto& d = kTieDial[kind][k]; return unwarp (d.def, d.lo, d.hi, d.centre); }

    constexpr float kNormal = 0.25f;        // an engine's normal peak level (-12 dBFS): this much source is a drive of 1

    // straight up to 0.5, then a knee that never passes 1 (0 dBFS)
    inline float softLimit (float x) { const float a = std::fabs (x); if (a <= 0.5f) return x; const float d = a - 0.5f; const float y = 0.5f + d / (1.0f + 2.0f * d); return x < 0 ? -y : y; }
    // the last guard on a layer: straight up to 2, never over 3.9 (+11.8 dBFS)
    inline float guard (float x) { const float a = std::fabs (x); if (a <= 2.0f) return x; const float d = a - 2.0f; const float y = 2.0f + d / (1.0f + d / 1.9f); return x < 0 ? -y : y; }
    inline float tiny (float x) { return std::fabs (x) < 1e-15f ? 0.0f : x; }
    inline float dbGain (float db) { return std::pow (10.0f, db * 0.05f); }

    //==========================================================================
    struct Schedule
    {
        std::array<Tie, kTies> tie {};
        std::array<bool, kTies> loop {};                // reads the source's previous block
        std::array<std::int8_t, kLayers> order { 0,1,2,3,4,5,6,7 };
        std::uint32_t version = 0;

        static bool inside (const Tie& t) { return t.used() && t.from < kLayers && t.to < kLayers; }       // from layer to layer; the Input is ready before every layer and done after them, so it never closes a loop
        // on the message thread
        void build (const std::array<Tie, kTies>& t)
        {
            tie = t; loop = {};
            for (auto& k : tie) if (! k.used() || k.from >= kNodes || k.to >= kNodes || k.kind < 0 || k.kind >= kTieKinds) k = Tie {};
            bool r[kLayers][kLayers] = {};
            for (const auto& k : tie) if (inside (k)) r[k.from][k.to] = true;
            for (int m = 0; m < kLayers; ++m) for (int a = 0; a < kLayers; ++a) if (r[a][m]) for (int b = 0; b < kLayers; ++b) if (r[m][b]) r[a][b] = true;
            bool placed[kLayers] = {}; int pos[kLayers] = {};
            for (int n = 0; n < kLayers; ++n)
            {
                int best = -1, bestIn = 1000;
                for (int l = 0; l < kLayers; ++l)
                {
                    if (placed[l]) continue;
                    bool first = true;                  // nothing outside its own loop still has to come before it
                    for (int u = 0; u < kLayers; ++u) if (! placed[u] && r[u][l] && ! r[l][u]) first = false;
                    if (! first) continue;
                    int in = 0; for (const auto& k : tie) if (inside (k) && k.to == l && ! placed[k.from]) ++in;
                    if (in < bestIn) { bestIn = in; best = l; }
                }
                placed[best] = true; pos[best] = n; order[(size_t) n] = (std::int8_t) best;
            }
            for (int k = 0; k < kTies; ++k) if (inside (tie[(size_t) k])) loop[(size_t) k] = pos[tie[(size_t) k].from] > pos[tie[(size_t) k].to];
        }
        bool same (const Schedule& o, int k) const
        {
            const auto& a = tie[(size_t) k]; const auto& b = o.tie[(size_t) k];
            if (! a.used() && ! b.used()) return true;
            return a.from == b.from && a.to == b.to && a.kind == b.kind && loop[(size_t) k] == o.loop[(size_t) k];
        }
    };

    //==========================================================================
    struct TieCtl
    {
        float amount = 0.5f;                    // -1..1, velocity already in it
        float tone = 18000, d3 = 0, d4 = 0;     // the dials in the kind's own units
        float attack = 2, hold = 30, release = 30;      // ms
        float before = 1, after = 1;            // linear
        float own = 1, width = 1, lowCut = 20, delay = 0;   // own, width 0..1; Hz; ms
        bool mid = false;
    };

    // Attack, hold, release on a level; the same numbers give the same curve, so two of them with equal settings have the ratio 1
    struct Ahr
    {
        float e = 0; int left = 0;
        void reset() { e = 0; left = 0; }
        float step (float x, float ca, float cr, int hold, int n)
        {
            if (x > e) { e += (x - e) * ca; left = hold; }
            else if (left > 0) left -= n;
            else { e += (x - e) * cr; if (e < 1e-9f) e = 0; }
            return e;
        }
    };

    // a second-order state-variable low-pass or high-pass, stereo
    struct Svf2
    {
        float g = 0, a1 = 1, a2 = 0, hz = -1, s1[4] {}, s2[4] {};
        void reset() { for (int c = 0; c < 4; ++c) s1[c] = s2[c] = 0; }
        void set (double sr, float f) { if (f == hz) return; hz = f; const double w = std::tan (3.14159265358979 * std::min ((double) f, sr * 0.45) / sr), a = 1.0 / (1.0 + w * (w + 1.41421356)); g = (float) w; a1 = (float) a; a2 = (float) (w * a); }
        struct Run      // the state in hand for a block; lanes 0 and 1 are left and right
        {
            spec::V4 g, a1, a2, k, s1, s2;
            explicit Run (const Svf2& f) : g (spec::V4::all (f.g)), a1 (spec::V4::all (f.a1)), a2 (spec::V4::all (f.a2)), k (spec::V4::all (1.41421356f)), s1 (spec::V4::at (f.s1)), s2 (spec::V4::at (f.s2)) {}
            inline spec::V4 tick (spec::V4 x, bool high) { const spec::V4 v1 = a1 * s1 + a2 * (x - s2), v2 = s2 + g * v1; s1 = v1 + v1 - s1; s2 = v2 + v2 - s2; return high ? x - k * v1 - v2 : v2; }
            void keep (Svf2& f) const { s1.to (f.s1); s2.to (f.s2); spec::tidy (f.s1, 4, 1.0e-18f); spec::tidy (f.s2, 4, 1.0e-18f); }
        };
    };
    inline spec::V4 softLimit (spec::V4 x)
    { using spec::V4; const V4 a = x.abs(), h = V4::all (0.5f), d = most (a - h, V4::all (0)); return signed4 (least (a, h) + d / (V4::all (1) + d + d), x); }

    //==========================================================================
    // 8 to 32 bands, 80 Hz to 12 kHz: measured on the target, laid on the source. Fourth order each, eight at a time.
    struct Vocoder
    {
        enum { kMax = 32 };
        alignas (32) float g[kMax] {}, a1[kMax] {}, a2[kMax] {}, k[kMax] {};
        alignas (32) float an[4][kMax] {}, sy[2][4][kMax] {}, env[kMax] {}, gain[kMax] {};
        int n = 0;
        double sr = 48000;
        void reset() { for (auto& a : an) for (auto& x : a) x = 0; for (auto& c : sy) for (auto& a : c) for (auto& x : a) x = 0; for (auto& x : env) x = 0; for (auto& x : gain) x = 0; }
        void set (double rate, int bands)
        {
            sr = rate; n = std::min ((int) kMax, std::max (8, bands));
            const double oct = std::log2 (12000.0 / 80.0) / (n - 1);
            const double q = 0.75 / (std::pow (2.0, oct * 0.5) - std::pow (2.0, -oct * 0.5));
            for (int b = 0; b < kMax; ++b)
            {
                const double f = 80.0 * std::pow (2.0, oct * std::min (b, n - 1));
                const bool on = b < n && f < sr * 0.45;
                const double t = std::tan (3.14159265358979 * std::min (f, sr * 0.45) / sr), kk = 1.0 / q, a = 1.0 / (1.0 + t * (t + kk));
                g[b] = (float) t; a1[b] = (float) a; a2[b] = (float) (t * a); k[b] = on ? (float) kk : 0.0f;
            }
        }
        // eight bands over a block, each two sections in a row: in once, out (sample, bands 0-3, bands 4-7)
        template <class Out> inline void bands8 (int b, const float* x, int len, float (*st)[kMax], Out&& out) const
        {
            using spec::V4; struct Q { V4 a1, a2, g, k, s[4]; } q[2];
            for (int h = 0; h < 2; ++h) { const int i = b + 4 * h; q[h] = { V4::at (a1 + i), V4::at (a2 + i), V4::at (g + i), V4::at (k + i), { V4::at (st[0] + i), V4::at (st[1] + i), V4::at (st[2] + i), V4::at (st[3] + i) } }; }
            for (int i = 0; i < len; ++i)
            {
                const V4 in = V4::all (x[i]); V4 y[2];
                for (int h = 0; h < 2; ++h)
                {
                    auto& t = q[h]; const V4 v1 = t.a1 * t.s[0] + t.a2 * (in - t.s[1]), v2 = t.s[1] + t.g * v1; t.s[0] = v1 + v1 - t.s[0]; t.s[1] = v2 + v2 - t.s[1]; const V4 m = t.k * v1;
                    const V4 w1 = t.a1 * t.s[2] + t.a2 * (m - t.s[3]), w2 = t.s[3] + t.g * w1; t.s[2] = w1 + w1 - t.s[2]; t.s[3] = w2 + w2 - t.s[3]; y[h] = t.k * w1;
                }
                out (i, y[0], y[1]);
            }
            for (int h = 0; h < 2; ++h) for (int j = 0; j < 4; ++j) { q[h].s[j].to (st[j] + b + 4 * h); spec::tidy (st[j] + b + 4 * h, 4); }
        }
        // the target's band levels; up, down: follower coefficients per sample
        void analyse (const float* x, int len, float up, float down)
        {
            using spec::V4; const V4 u = V4::all (up), d = V4::all (down), zero = V4::all (0);
            for (int b = 0; b < n; b += 8)
            {
                V4 e0 = V4::at (env + b), e1 = V4::at (env + b + 4);
                bands8 (b, x, len, an, [&] (int, V4 y0, V4 y1) { const V4 d0 = y0.abs() - e0, d1 = y1.abs() - e1; e0 = e0 + d0 * above (d0, zero, u, d); e1 = e1 + d1 * above (d1, zero, u, d); });
                e0.to (env + b); e1.to (env + b + 4); spec::tidy (env + b, 8);
            }
        }
        // target gains of the bands: shift in semitones, or the opposite spectrum
        void shape (float shift, bool opposite, float* to) const
        {
            float top = 1e-7f; for (int b = 0; b < n; ++b) top = std::max (top, env[b]);
            const float per = (float) ((n - 1) / std::log2 (12000.0 / 80.0)) / 12.0f;
            for (int b = 0; b < n; ++b)
            {
                const float p = (float) b - shift * per; float e = 0;
                if (p <= 0) e = env[0] * std::exp (p * 0.7f);
                else if (p >= n - 1) e = env[n - 1] * std::exp (((float) (n - 1) - p) * 0.7f);
                else { const int i = (int) p; const float f = p - (float) i; e = env[i] + (env[i + 1] - env[i]) * f; }
                e /= top;
                to[b] = opposite ? 0.03f / (e + 0.03f) : e;
            }
            if (top < 1e-6f) for (int b = 0; b < n; ++b) to[b] = 0;
        }
        // both sides at once; outR may be null (then x2 is not read)
        void synth (const float* x, const float* x2, const float* to, float* out, float* outR, int len)
        {
            alignas (32) float gg[kMax], st[kMax]; for (int b = 0; b < kMax; ++b) { gg[b] = b < n ? gain[b] : 0; st[b] = ((b < n ? to[b] : 0) - gg[b]) / (float) len; }
            const int sides = outR != nullptr ? 2 : 1; const float* xs[2] = { x, x2 }; float* os[2] = { out, outR };
            for (int c = 0; c < sides; ++c)
            {
                using spec::V4; V4 sum[kBlock]; for (int i = 0; i < len; ++i) sum[i] = V4::all (0);
                for (int b = 0; b < n; b += 8)
                {
                    V4 g0 = V4::at (gg + b), g1 = V4::at (gg + b + 4); const V4 s0 = V4::at (st + b), s1 = V4::at (st + b + 4);
                    bands8 (b, xs[c], len, sy[c], [&] (int i, V4 y0, V4 y1) { g0 = g0 + s0; g1 = g1 + s1; sum[i] = sum[i] + (y0 * g0 + y1 * g1); });
                }
                for (int i = 0; i < len; ++i) os[c][i] = spec::sum4 (sum[i]);
            }
            if (sides == 1) for (int a = 0; a < 4; ++a) for (int b = 0; b < kMax; ++b) sy[1][a][b] = sy[0][a][b];
        }
        void take (const float* to) { for (int b = 0; b < n; ++b) gain[b] = to[b]; }
    };

    //==========================================================================
    // What the ties hand to a target before it is computed
    struct TieIn
    {
        alignas (32) float fm[kBlock] {}, ex[kBlock] {};
        bool hasFm = false, hasEx = false, choke = false;
        int strikeAt = -1; float strikeVel = 0;
        void clear() { hasFm = hasEx = choke = false; strikeAt = -1; strikeVel = 0; }
    };

    //==========================================================================
    struct TieState
    {
        // ---- memory, once
        double sr = 48000; float* fmLine = nullptr; int fmLen = 0;      // stereo, fmLen each, a power of two
        float* dly = nullptr; int dlyLen = 0, dlySlot = -1;             // lent by the pool when Delay is used

        // ---- the note's state
        int kindNow = tExcite;
        float fade = 0, fade0 = 0, smooth = 0, slew = 0, a0 = 0, own0 = 1, before0 = 1, after0 = 1, width0 = 1;     // values at the end of the last block
        bool fresh = true, ran = false;             // ran: computed in this block
        Svf2 lo, hi; Ahr ref, env; float ratio0 = 1; float delayNow = 0; int dw = 0;
        float loopGain = 1, loopGain0 = 1, loopLev = 0, loopPrev = 0; int rising = 0;
        float pk = 0, fast = 0, slow = 0, best = 0; int dead = 0, wait = -1; float chokeE = 0, chokeS = 0, hitGate = 0;     // strike
        float t1 = 0, t2 = 0, i1 = 0, i2 = 0; fgd::SVF focus[6]; float focusHz = 0;                                         // excite
        fgd::Modes<24> body; float bodyHz = 0, bodyRms = 0, bodyG = 1, ownRms = 0; bool bodyOn = false;
        Vocoder voc; float rmsIn = 0, rmsOut = 0, match = 0, natMix = 0; int bands = 0; float dip = 1; Svf2 air; bool freshVoc = true, freshOwn = true;     // vocode
        int fw = 0; float d0 = 0, cen = 0, fm0 = 0; bool freshFm = true, lineClean = false;               // fm
        float ms = 0, ringG = 1;                                        // ring
        float duckG = 1, follow = 0; int duckLeft = 0;                  // duck
        float level = 0, flow = 0; std::uint32_t hits = 0;              // for the window

        alignas (32) float L[kBlock] {}, R[kBlock] {}, M[kBlock] {};    // the drive, limited to 1; kNormal is its normal level
        alignas (32) float am[kBlock] {};                               // the amount now, faded, per sample
        TieCtl c;

        void prepare (double rate, float* line, int len) { sr = rate; fmLine = line; fmLen = len; lo.hz = hi.hz = air.hz = -1; reset(); }
        void reset()
        {
            fade = fade0 = smooth = slew = 0; a0 = 0; own0 = before0 = after0 = width0 = 1; fresh = true;
            lo.reset(); hi.reset(); ref.reset(); env.reset(); ratio0 = 1; delayNow = 0; dw = 0;
            loopGain = loopGain0 = 1; loopLev = loopPrev = 0; rising = 0;
            pk = fast = slow = best = 0; dead = 0; wait = -1; chokeE = chokeS = hitGate = 0;
            t1 = t2 = i1 = i2 = 0; for (auto& f : focus) f.clear(); focusHz = 0; body.clear(); bodyHz = bodyRms = ownRms = 0; bodyG = 1; bodyOn = false;
            rmsIn = rmsOut = match = natMix = 0; bands = 0; dip = 1; air.reset(); freshVoc = freshOwn = true; fw = 0; d0 = cen = fm0 = 0; freshFm = true; lineClean = false;
            ms = 0; ringG = 1; duckG = 1; follow = 0; duckLeft = 0; level = flow = 0; hits = 0;
        }
        void start (int kind) { reset(); kindNow = kind; }
        static float coef (float milli, double sr, float n) { return milli <= 0.01f ? 1.0f : 1.0f - std::exp (-n / (0.001f * milli * (float) sr)); }
        static void ramp (float& now, float to, float& start, float& st) { start = now; st = (to - now) / kBlock; now = to; }

        // ---- 1. the drive. sL, sR: 32 samples of the source; want: 0 or 1, where the fade is heading; newNote: no fade in
        void drive (const float* sL, const float* sR, const TieCtl& ctl, float want, bool newNote, bool loop, float fadeStep)
        {
            c = ctl; ran = true;
            if (fresh)
            {
                before0 = c.before; after0 = c.after; width0 = c.mid ? 0.0f : c.width; delayNow = c.delay;
                smooth = c.amount; if (newNote) { fade = want; a0 = c.amount * fade; own0 = 1 + (c.own - 1) * fade; }
                fresh = false;
            }
            fade0 = fade; fade = want > fade ? std::min (want, fade + fadeStep) : std::max (want, fade - fadeStep);
            slew += ((c.amount - smooth) * 0.25f - slew) * 0.35f; smooth += slew; if (std::fabs (c.amount - smooth) < 1e-5f && std::fabs (slew) < 1e-5f) { smooth = c.amount; slew = 0; }      // a jump of the dial takes about 10 ms, with soft ends
            const float a1 = smooth * fade, sa = (a1 - a0) / kBlock;
            for (int i = 0; i < kBlock; ++i) am[i] = a0 + sa * (float) (i + 1);
            a0 = a1;

            lo.set (sr, c.tone); hi.set (sr, std::max (20.0f, c.lowCut));       // the high-pass is also the loop's DC blocker
            const float b1 = c.before * loopGain, bs = before0 * loopGain0, sb = (b1 - bs) / kBlock; float b = bs; before0 = c.before; loopGain0 = loopGain;
            float w, sw; ramp (width0, c.mid ? 0.0f : c.width, w, sw);
            Svf2::Run runLo (lo), runHi (hi);
            for (int i = 0; i < kBlock; ++i)
            {
                b += sb; w += sw;
                const float m = 0.5f * (sL[i] + sR[i]), s = 0.5f * (sL[i] - sR[i]) * w;
                split (softLimit (runLo.tick (runHi.tick (spec::pair (m + s, m - s), true), false) * spec::V4::all (b)), L[i], R[i]);
            }
            runLo.keep (lo); runHi.keep (hi);

            if (dly != nullptr)
            {
                const float to = std::min (c.delay * 0.001f * (float) sr, (float) (dlyLen - 4)), kd = coef (30, sr, 1); float d = delayNow * 0.001f * (float) sr;
                float* dl = dly; float* dr = dly + dlyLen;
                for (int i = 0; i < kBlock; ++i)
                {
                    dl[dw] = L[i]; dr[dw] = R[i]; d += (to - d) * kd;
                    if (d > 1e-4f)
                    {
                        const int whole = (int) d; const float f = d - (float) whole;
                        int j = dw - whole; if (j < 0) j += dlyLen; const int j2 = j == 0 ? dlyLen - 1 : j - 1;
                        L[i] = dl[j] + (dl[j2] - dl[j]) * f; R[i] = dr[j] + (dr[j2] - dr[j]) * f;
                    }
                    if (++dw >= dlyLen) dw = 0;
                }
                delayNow = d * 1000.0f / (float) sr;
            }

            // attack, hold and release reshape the source's own rise and fall; at 2, 30, 30 ms the ratio is exactly 1
            const bool shaped = kindNow != tStrike && kindNow != tDuck;         // these two read the level themselves
            const float ca = coef (c.attack, sr, 8), cr = coef (c.release, sr, 8), ra = coef (2, sr, 8), rr = coef (30, sr, 8);
            const int ho = (int) (c.hold * 0.001 * sr), rh = (int) (30 * 0.001 * sr);
            float top = 0;
            for (int q = 0; q < 4; ++q)
            {
                float p = 0; for (int i = q * 8; i < q * 8 + 8; ++i) p = std::max (p, std::max (std::fabs (L[i]), std::fabs (R[i])));
                const float e = env.step (p, ca, cr, ho, 8), f = ref.step (p, ra, rr, rh, 8);
                top = std::max (top, f);
                const float to = f > 1e-6f ? std::min (4.0f, e / f) : 1.0f, st = (to - ratio0) / 8; float g = ratio0; ratio0 = to;
                if (shaped && (g != 1 || to != 1)) for (int i = q * 8; i < q * 8 + 8; ++i) { g += st; L[i] = softLimit (L[i] * g); R[i] = softLimit (R[i] * g); }
            }
            for (int i = 0; i < kBlock; ++i) M[i] = 0.5f * (L[i] + R[i]);
            level = std::min (1.0f, top / kNormal);
            flow += level * std::fabs (a1) * (float) (2.0 * kBlock / sr); if (flow > 4096) flow -= 4096;

            if (loop)       // lower a loop by 6 dB when it has been rising for 200 ms and is already loud
            {
                loopLev += (top - loopLev) * coef (30, sr, kBlock);
                rising = loopLev > loopPrev * 1.0005f && loopLev > 0.4f ? rising + kBlock : 0; loopPrev = loopLev;
                if (rising > 0.2 * sr) { loopGain = std::max (1.0f / 64, loopGain * 0.5f); rising = 0; }
            }
        }

        // ---- 2. before the target is computed
        void strike (TieIn& in, float srcHz)
        {
            const float thr = dbGain (c.d3), kf = coef (std::max (0.2f, c.attack), sr, 1), ks = coef (std::max (1.0f, 2 * c.release), sr, 1);
            const float kp = 1.0f - coef (std::max (5.0f, 1500.0f / std::max (20.0f, srcHz)), sr, 1);     // holds the peak over the source's own cycles
            const int look = std::max (1, (int) (0.0015 * sr));       // the force is the peak of the first 1.5 ms
            const float a = a0;
            for (int i = 0; i < kBlock; ++i)
            {
                const float x = std::fabs (M[i]); pk = std::max (x, pk * kp);
                fast += (pk - fast) * kf; slow += (pk - slow) * ks;
                if (dead > 0) --dead;
                if (wait >= 0)
                {
                    best = std::max (best, x);
                    if (--wait < 0)
                    {
                        const float lev = std::min (1.0f, best * c.after / (kNormal * 1.27f));       // a normal note is velocity 100
                        const float v = std::min (1.0f, std::pow (lev, std::pow (2.0f, -c.d4 * 0.015f)) * std::fabs (a));
                        if (v > 0.06f)         // weaker than this does not speak: most engines start their note again at any hit, so a tie near 0 % has to leave them alone
                        {
                            ++hits; hitGate = 1;
                            if (a >= 0) { if (in.strikeAt < 0) in.strikeAt = i; in.strikeVel = std::max (in.strikeVel, v); }
                            else { chokeE = 1; if (v > 0.5f) in.choke = true; }
                        }
                    }
                }
                else if (dead <= 0 && fast > 1.4f * slow && fast > thr) { wait = look; best = x; dead = std::max ((int) kBlock, (int) (c.hold * 0.001 * sr)); }
            }
            if (pk < 1e-9f) pk = 0;
            if (fast < 1e-9f) fast = 0;
            if (slow < 1e-9f) slow = 0;
        }

        void makeForce (float* out, float targetHz, bool withAmount)        // about -1..1 at a normal level
        {
            // colour: a tilt of up to 12 dB an octave round 700 Hz
            const float col = std::max (-12.0f, std::min (12.0f, c.d3)), w = 6.2831853f * 700 / (float) sr, leak = 6.2831853f * 40 / (float) sr;
            const float m1 = std::min (1.0f, std::fabs (col) / 6), m2 = std::max (0.0f, (std::fabs (col) - 6) / 6), foc = c.d4 * 0.01f;
            float af, sa; ramp (after0, c.after, af, sa);
            if (std::fabs (targetHz - focusHz) > 0.002f * targetHz)
            {
                focusHz = targetHz; for (int k = 0; k < 6; ++k) focus[k].set (sr, std::min ((double) targetHz * (k + 1), sr * 0.4), 14.0);
            }
            for (int i = 0; i < kBlock; ++i)
            {
                float x = M[i];
                if (col != 0)
                {
                    float y1, y2;
                    if (col > 0) { y1 = 4 * softLimit ((x - t1) / w * 0.25f); y2 = 4 * softLimit ((y1 - t2) / w * 0.25f); t1 = x; t2 = y1; }
                    else { i1 += x * w - i1 * leak; y1 = i1; i2 += y1 * w - i2 * leak; y2 = i2; }
                    x += (y1 - x) * m1; x += (y2 - x) * m2;
                }
                if (foc > 0) { double s = 0; for (auto& f : focus) s += f.bp (x); x += ((float) s - x) * foc; }
                af += sa;
                out[i] = 1.5f * softLimit (x * (1 / kNormal) * af * (withAmount ? am[i] : 1.0f) / 1.5f);
            }
            i1 = tiny (i1); i2 = tiny (i2);
            for (auto& f : focus) { if (std::fabs (f.ic1) < 1e-18) f.ic1 = 0; if (std::fabs (f.ic2) < 1e-18) f.ic2 = 0; }
        }
        // ring > 0 (Iron, Strings): the target rings up on a source that plays its own note, by 20 dB and more. Eight modes at the note tell how far a full force would go,
        // and the force is lowered to what gives this level; it does not depend on the amount, so the dial stays even
        void excite (TieIn& in, float targetHz, float ring)
        {
            alignas (32) float f[kBlock]; makeForce (f, targetHz, false); float b = 1, sb = 0;
            if (ring > 0)
            {
                tuneBody (targetHz, 8); float w = 0; for (int i = 0; i < kBlock; ++i) { const float m = (float) body.tick (f[i] * 0.9); w += m * m; }
                settle (w); ramp (bodyG, bodyRms > ring ? ring / bodyRms : 1.0f, b, sb);
            }
            for (int i = 0; i < kBlock; ++i) { b += sb; f[i] *= am[i] * b; }
            if (! in.hasEx) { for (int i = 0; i < kBlock; ++i) in.ex[i] = 0; in.hasEx = true; }
            for (int i = 0; i < kBlock; ++i) in.ex[i] += f[i];
        }
        float fmScale (float targetHz) const { return std::min (4.0f, (c.d3 / 8) * std::pow (261.63f / std::max (20.0f, targetHz), 1 - c.d4 * 0.01f)); }
        void fm (TieIn& in, float targetHz)
        {
            if (! in.hasFm) { for (int i = 0; i < kBlock; ++i) in.fm[i] = 0; in.hasFm = true; }
            const float to = c.after * fmScale (targetHz); float g, sg; if (freshFm) { fm0 = to; freshFm = false; } ramp (fm0, to, g, sg);
            for (int i = 0; i < kBlock; ++i) { g += sg; in.fm[i] += M[i] * (1 / kNormal) * am[i] * g; }
        }
        void before (int kind, unsigned accepts, TieIn& in, float srcHz, float targetHz, float ring)
        {
            if (kind == tStrike) strike (in, srcHz);
            else if (kind == tExcite && (accepts & acExcite)) excite (in, targetHz, ring);
            else if (kind == tFM && (accepts & acFM)) fm (in, targetHz);
        }

        // ---- 3. after the target is computed: l, r are the target's own sound
        // the target's own playing, for the two kinds that drive it: at Own 0 it sounds only as far as it is driven
        void ownGate (int kind, float* l, float* r)
        {
            const float o1 = 1 + (c.own - 1) * fade; float g, s;
            if (kind == tStrike)
            {
                ramp (own0, own0 + (o1 + (1 - o1) * hitGate - own0) * 0.5f, g, s);
                const float ck = std::fabs (std::min (0.0f, a0)), kc = std::exp (-1.0f / (0.004f * (float) sr * std::max (1.0f, c.release))), ks = coef (1.5f, sr, 1);
                for (int i = 0; i < kBlock; ++i) { g += s; chokeS += (chokeE - chokeS) * ks; chokeE *= kc; const float q = g * (1 - ck * chokeS); l[i] *= q; r[i] *= q; }
                if (chokeE < 1e-6f) chokeE = 0;
                if (chokeS < 1e-6f) chokeS = 0;
            }
            else
            {
                const float to = o1 + (1 - o1) * std::min (1.0f, level * 1.5f) * std::min (1.0f, std::fabs (a0) * 4);
                ramp (own0, own0 + (to - own0) * (to > own0 ? 0.5f : 0.03f), g, s);
                for (int i = 0; i < kBlock; ++i) { g += s; l[i] *= g; r[i] *= g; }
            }
        }

        // the fallback for Excite: 24 modes tuned to the note
        void bodyBuild (float hz, int modes)
        {
            body.clear(); bodyHz = hz; bodyOn = true;
            for (int k = 1; k <= modes; ++k)
            {
                const double f = hz * k * std::sqrt (1 + 0.0006 * k * k), t60 = 2.2 / (1 + 0.22 * (k - 1)), r = std::exp (-6.9078 / (t60 * sr)), out = 1.0 / std::sqrt ((double) k);
                const int j = body.n;
                if (body.add (sr, f, t60, 1.0 / (sr * 6.283185307 * f), std::sqrt (1 - r), k & 1 ? out : -out)) body.psi[j] = (k / 2) & 1 ? out : -out;
            }
        }
        void tuneBody (float targetHz, int modes)
        {
            if (! bodyOn) bodyBuild (targetHz, modes);
            else if (std::fabs (targetHz / bodyHz - 1) > 1e-4f)
            {
                const double q = targetHz / bodyHz; bodyHz = targetHz;
                for (int k = 0; k < body.n; ++k) { body.f0[k] *= q; if (body.f0[k] < sr * 0.45) body.tune (k, 1.0); else body.cr[k] = body.ci[k] = 0; }
            }
        }
        void settle (float sum)     // the level of the modes, from the squares of a block
        {
            for (int k = 0; k < body.n; ++k) { if (std::fabs (body.u[k]) < 1e-16) body.u[k] = 0; if (std::fabs (body.v[k]) < 1e-16) body.v[k] = 0; }
            const float w = std::sqrt (sum / kBlock); bodyRms += (w - bodyRms) * coef (w > bodyRms ? 2.0f : 80.0f, sr, kBlock);
        }
        void exciteBody (float* l, float* r, float targetHz)
        {
            alignas (32) float f[kBlock], yl[kBlock], yr[kBlock]; makeForce (f, targetHz, false); for (int i = 0; i < kBlock; ++i) f[i] *= fade0 + (fade - fade0) * (float) (i + 1) / kBlock;
            tuneBody (targetHz, 24);
            float g, s; ramp (own0, 1 + (c.own - 1) * fade, g, s);
            const float side = c.mid ? 0.0f : 0.7f * c.width; float w = 0;
            for (int i = 0; i < kBlock; ++i)
            {
                const float m = (float) body.tick (f[i] * 0.9), sd = (float) body.disp2() * side;
                yl[i] = m + sd; yr[i] = m - sd; w += m * m;
            }
            settle (w); float o = 0; for (int i = 0; i < kBlock; ++i) o += 0.5f * (l[i] * l[i] + r[i] * r[i]);
            o = std::sqrt (o / kBlock); ownRms += (o - ownRms) * coef (o > ownRms ? 5.0f : 1500.0f, sr, kBlock);
            const float cap = std::max (0.045f, std::min (0.11f, 0.95f * ownRms));         // about as loud as the target's own note, so the two together are a few dB up
            float b, sb; ramp (bodyG, bodyRms > cap ? cap / bodyRms : 1.0f, b, sb);
            for (int i = 0; i < kBlock; ++i) { g += s; b += sb; const float q = am[i]; l[i] = l[i] * g + softLimit (yl[i] * b) * q; r[i] = r[i] * g + softLimit (yr[i] * b) * q; }
        }

        void vocode (float* l, float* r, Spirit* bodySpirit)
        {
            const int nb = (int) (c.d3 + 0.5f);
            if (bands == 0) { bands = nb; voc.reset(); voc.set (sr, bands); }
            if (bands != nb) { dip -= 0.2f; if (dip <= 0) { dip = 0; bands = nb; voc.reset(); voc.set (sr, bands); } } else dip = std::min (1.0f, dip + 0.1f);
            const float rel = coef (std::max (8.0f, c.release), sr, 1), up = coef (4, sr, 1);
            alignas (32) float m[kBlock], wl[kBlock], wr[kBlock];
            float in2 = 0;
            for (int i = 0; i < kBlock; ++i) { m[i] = 0.5f * (l[i] + r[i]); in2 += 0.5f * (l[i] * l[i] + r[i] * r[i]); wl[i] = wr[i] = 0; }
            // the engine's own mouth or body: at a positive amount and with no formant shift; else the bands. The two cross-fade.
            const float want = bodySpirit != nullptr && a0 >= 0 && std::fabs (c.d4) < 0.25f ? 1.0f : 0.0f;
            const float n0 = freshVoc ? want : natMix, n1 = want > n0 ? std::min (1.0f, n0 + 0.05f) : std::max (want, n0 - 0.05f), sn = (n1 - n0) / kBlock; natMix = n1; freshVoc = false;
            if (n0 < 1 || n1 < 1)
            {
                float to[Vocoder::kMax] {};
                voc.analyse (m, kBlock, up, rel); voc.shape (c.d4, a0 < 0, to);
                bool mono = true; for (int i = 0; i < kBlock && mono; ++i) mono = L[i] == R[i];
                voc.synth (L, R, to, wl, mono ? nullptr : wr, kBlock); if (mono) for (int i = 0; i < kBlock; ++i) wr[i] = wl[i];
                voc.take (to);
                for (int i = 0; i < kBlock; ++i) { const float q = 1 - (n0 + sn * (float) (i + 1)); wl[i] *= q; wr[i] *= q; }
            }
            if (bodySpirit != nullptr && (n0 > 0 || n1 > 0))
            {
                alignas (32) float y[kBlock]; bodySpirit->bodyFilter (M, y, kBlock);
                for (int i = 0; i < kBlock; ++i) { const float q = std::isfinite (y[i]) ? (n0 + sn * (float) (i + 1)) * y[i] : 0.0f; wl[i] += q; wr[i] += q; }
            }
            // as loud as the target would have been
            float o2 = 0; for (int i = 0; i < kBlock; ++i) o2 += 0.5f * (wl[i] * wl[i] + wr[i] * wr[i]);
            const float kr = coef (40, sr, kBlock); rmsIn += (in2 / kBlock - rmsIn) * kr; rmsOut += (o2 / kBlock - rmsOut) * kr;
            if (rmsIn < 1e-14f) rmsIn = 0;
            if (rmsOut < 1e-14f) rmsOut = 0;
            float g, s; ramp (match, std::min (24.0f, std::sqrt (rmsIn / (rmsOut + 1e-9f))) * dip * c.after, g, s);
            air.set (sr, 4000);
            if (freshOwn) { own0 = c.own; freshOwn = false; }
            float u, su; ramp (own0, c.own, u, su);
            Svf2::Run runAir (air);
            for (int i = 0; i < kBlock; ++i)
            {
                g += s; u += su; const float a = std::fabs (am[i]);
                float hl, hr; split (runAir.tick (spec::pair (l[i], r[i]), true), hl, hr);
                l[i] = l[i] * (1 - a) + a * (softLimit (wl[i] * g) + u * hl); r[i] = r[i] * (1 - a) + a * (softLimit (wr[i] * g) + u * hr);
            }
            runAir.keep (air);
        }

        // the fallback for FM: a delay of 0 to 5 ms moved by the source; no delay at all when the amount is 0
        void fmDelay (float* l, float* r, float targetHz)
        {
            if (fmLine == nullptr) return;
            if (! lineClean) { std::fill (fmLine, fmLine + 2 * fmLen, 0.0f); lineClean = true; }
            const float D = std::min (0.0024f, 8 * fmScale (targetHz) * c.after / (6.2831853f * std::max (20.0f, targetHz))) * (float) sr;
            if (freshOwn) { d0 = D; cen = fade0 >= 1 ? std::fabs (a0) : 0; freshOwn = false; }
            float d, sd; ramp (d0, D, d, sd);
            float m, sm; ramp (cen, cen + (std::fabs (a0) - cen) * coef (15, sr, kBlock), m, sm);        // the middle of the movement follows the amount slowly, so turning it over bends nothing sharply
            float* fl = fmLine; float* fr = fmLine + fmLen; const int mask = fmLen - 1;
            for (int i = 0; i < kBlock; ++i)
            {
                d += sd; m += sm; fl[fw & mask] = l[i]; fr[fw & mask] = r[i];
                const float x = softLimit (M[i] * (1 / kNormal)), q = fade0 + (fade - fade0) * (float) (i + 1) / kBlock, p = q * (1 + d * (m + std::max (-m, std::min (m, am[i])) * x));     // one sample at least, so that the curve through four points is whole
                const int k = (int) p; const float f = p - (float) k;
                auto at = [&] (const float* b, int j) { return b[(fw - std::max (0, j)) & mask]; };
                auto read = [&] (const float* b)
                {
                    const float y0 = at (b, k - 1), y1 = at (b, k), y2 = at (b, k + 1), y3 = at (b, k + 2);
                    const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2 * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
                    return ((c3 * f + c2) * f + c1) * f + y1;
                };
                l[i] = read (fl); r[i] = read (fr); fw = (fw + 1) & 0x3fffffff;
            }
        }

        void ring (float* l, float* r)
        {
            const float bias = c.d3 * 0.01f, rect = c.d4 * 0.01f;
            if (freshOwn) { own0 = c.own; freshOwn = false; }
            float dry, sd, af, sa; ramp (own0, c.own, dry, sd); ramp (after0, c.after, af, sa);
            alignas (32) float ml[kBlock], mr[kBlock]; float p = 0;
            for (int i = 0; i < kBlock; ++i)
            {
                dry += sd; af += sa; const float a = am[i], dd = (1 - std::fabs (a)) * (1 + (dry - 1) * fade);
                float x = L[i] * (1 / kNormal), y = R[i] * (1 / kNormal); x += (std::fabs (x) - x) * rect + bias; y += (std::fabs (y) - y) * rect + bias;
                ml[i] = dd + 2 * a * x * af; mr[i] = dd + 2 * a * y * af; p += 0.5f * (ml[i] * ml[i] + mr[i] * mr[i]);
            }
            p /= kBlock; if (ms <= 0) ms = p; else ms += (p - ms) * coef (60, sr, kBlock);
            const float to = 1 + (std::min (2.5f, 1 / std::sqrt (ms + 0.02f)) - 1) * std::min (1.0f, 2 * std::fabs (a0)); float g, s; ramp (ringG, to, g, s);
            for (int i = 0; i < kBlock; ++i) { g += s; l[i] *= ml[i] * g; r[i] *= mr[i] * g; }
        }

        void duck (float* l, float* r)
        {
            const bool first = freshOwn; freshOwn = false; const float soft = coef (0.7f, sr, 8);
            const float thr = c.d3, span = std::max (6.0f, (thr < -18 ? -12.0f : 0.0f) - thr);            // e is 0 at the threshold, 1 at a normal level
            const float ca = coef (c.attack, sr, 1), cr = coef (c.release, sr, 1); const int ho = (int) (c.hold * 0.001 * sr);
            float af, sa; ramp (after0, c.after, af, sa);
            for (int q = 0; q < 4; ++q)
            {
                for (int i = q * 8; i < q * 8 + 8; ++i)
                {
                    const float x = std::max (std::fabs (L[i]), std::fabs (R[i]));
                    if (x > follow) { follow += (x - follow) * ca; duckLeft = ho; } else if (duckLeft > 0) --duckLeft; else follow += (x - follow) * cr;
                }
                if (follow < 1e-9f) follow = 0;
                const float db = 20 * std::log10 (follow + 1e-9f), e = std::max (0.0f, std::min (1.0f, (db - thr) / span)), a = am[q * 8 + 7];
                const float goal = std::max (a >= 0 ? 1 / (1 + c.d4 * a * e) : 1 + a * (1 - e), c.own * std::min (1.0f, fade)), to = first ? goal : duckG + (goal - duckG) * soft;
                const float st = (to - duckG) / 8; float g = duckG; duckG = to;
                for (int i = q * 8; i < q * 8 + 8; ++i) { g += st; af += sa; const float m = g * (1 + (af - 1) * std::min (1.0f, 4 * std::fabs (am[i]))); l[i] *= m; r[i] *= m; }
            }
        }

        // slowFm: the engine (Iron) follows only slow bends itself; the moved delay adds the fast ones
        void after (int kind, unsigned accepts, bool slowFm, Spirit* sp, float* l, float* r, float targetHz)
        {
            switch (kind)
            {
                case tStrike: ownGate (kind, l, r); break;
                case tExcite: if (accepts & acExcite) ownGate (kind, l, r); else exciteBody (l, r, targetHz); break;
                case tVocode: vocode (l, r, (accepts & acBody) ? sp : nullptr); break;
                case tFM:     if (! (accepts & acFM) || slowFm) fmDelay (l, r, targetHz); break;
                case tRing:   ring (l, r); break;
                case tDuck:   duck (l, r); break;
                default: break;
            }
        }
    };

    // the order in which ties act on a finished target
    constexpr int kTieAfter[kTieKinds] = { tFM, tVocode, tRing, tExcite, tStrike, tDuck };
}
