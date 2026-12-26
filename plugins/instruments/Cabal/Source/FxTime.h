#pragma once
// Chorus (after Chantry), Tape stop, Delay (after Prism) and Grain (after Nimbus): everything that reads a recording of the last moments.
#include "FxCore.h"
#include "CabalSimd.h"
#include "../../../alternative/Hailstone/Source/HailstonePattern.h"   // the Delay's "Stones" characters are Hailstone's patterns
#include "../../../alternative/Hailstone/Source/HailstonePresets.h"
namespace cnc { namespace fx
{
    // ================================================================ Chorus
    struct Chorus : Module
    {
        double sr = 48000; int mode = 0; Ring line[8]; float fbS[8] = {}, dcX[8] = {}, dcY[8] = {}; Svf fbLp[8]; SvfC cLp; float dcK = 0.999f; double phase = 0;
        struct Voice { Glide dl, dr, g, det; double pd = 0; } vo[8]; Glide fb, wid, norm, many, share; float shown[8] = {}; double startPh[8] = {};
        void prepare (double s, std::uint32_t seed) override { sr = s; for (auto& l : line) l.alloc (0.085 * s); dcK = (float) std::exp (-2 * kPi * 12.0 / s); cLp.set (s, 14000); reseed (seed); reset(); }
        void reseed (std::uint32_t seed) override { Rng r; r.seed (seed + 11); for (auto& p : startPh) p = r.uni(); }
        void reset() override { for (auto& l : line) l.reset(); for (int i = 0; i < 8; ++i) { fbS[i] = dcX[i] = dcY[i] = 0; fbLp[i].clear(); vo[i].pd = startPh[i]; } phase = 0; }
        int hard (const Ctx& c) const override { return c.opt (xChorus, 0, 2); }
        void apply (const Ctx& c) override { mode = c.opt (xChorus, 0, 2); reset(); }
        bool adds() const override { return true; }
        int hold() const override { return (int) (0.1 * sr); }
        void tick (const Ctx& c, bool snap) override
        {
            static const double syncBeats[8] = { 0, 16, 8, 4, 2, 1, 0.5, 0.25 }; const int sy = std::clamp ((int) (c.m (xChorus, 0) + 0.5f), 0, 7);
            const float k = c.k10; const int V = (int) (c.p (xChorus, 0) + 0.5f); const float rate = sy > 0 ? (float) (c.bpm / 60.0 / syncBeats[sy]) : c.p (xChorus, 1), dep = c.p (xChorus, 2), del = c.p (xChorus, 3), f = c.p (xChorus, 4) * 0.01f, det = c.p (xChorus, 5), w = c.p (xChorus, 6) * 0.01f; const float ms = (float) sr * 0.001f;
            phase += rate * kBlock / sr; if (phase >= 65536.0) phase -= 65536.0;
            if (sy > 0 && c.moving) { double off = c.ppq / syncBeats[sy] - phase; off -= std::floor (off + 0.5); phase += off * 0.004; }      // eased into step with the song
            fb.aim (f, k, snap); wid.aim (w, k, snap); depS = snap ? dep : depS + (dep - depS) * k; delS = snap ? del : delS + (del - delS) * k * 0.5f;
            norm.aim ((mode == 0 ? 1.0f / std::sqrt ((float) V) : 1.0f / std::pow ((float) V, 0.7f)) * std::sqrt (1.0f - std::abs (f) * 0.92f) * (mode == 0 ? 1.0f : 1.15f), k, snap);
            many.aim (V > 1 ? 1.0f : 0.0f, k, snap); share.aim (1.0f / (float) V, k, snap);
            static const float just[8] = { 1.0f, 2.0f / 3, 0.5f, 3.0f / 4, 2.0f / 5, 3.0f / 5, 1.0f / 3, 4.0f / 5 }, sp[8] = { 1.0f, 0.87f, 1.13f, 0.94f, 1.21f, 0.79f, 1.06f, 0.9f };
            for (int v = 0; v < 8; ++v)
            {
                Voice& o = vo[v]; float l, r; const float side = (v & 1) ? 1.0f : -1.0f;
                if (mode == 0) { const float ph = (float) (phase * sp[v] + startPh[v] - std::floor (phase * sp[v] + startPh[v])), base = delS * (1.0f + 0.22f * (float) (v - 3.5f) / 3.5f); l = base + depS * (0.5f + 0.5f * sinTurn (ph)); r = base + depS * (0.5f + 0.5f * sinTurn (ph + 0.27f * wid.t)); o.det.aim (side * det * (0.6f + 0.4f * (float) ((v * 5) % 8) / 7.0f), k, snap); }
                else if (mode == 1) { auto tri = [] (float p) { p -= std::floor (p); return p < 0.5f ? 2 * p : 2 - 2 * p; }; const float ph = (float) (phase - std::floor (phase)), off = (float) v * 0.07f; const float a = tri (ph + off), b = tri (ph + off + 0.25f * wid.t); l = delS * 0.5f + depS * a * a; r = delS * 0.5f + depS * b * b; o.det.aim (0, k, snap); }
                else { const float t = delS * just[v] * std::pow (2.0f, -side * det * ((float) v + 1) / 8 / 1200.0f), wob = depS * 0.04f; const float ph = (float) (phase * sp[v] + startPh[v] - std::floor (phase * sp[v] + startPh[v])); l = t + wob * (0.5f + 0.5f * sinTurn (ph)); r = t * (1.0f + 0.004f * wid.t * side) + wob * (0.5f + 0.5f * sinTurn (ph + 0.25f * wid.t)); o.det.aim (0, k, snap); }
                o.dl.aim (std::clamp (l, 0.05f, 66.0f) * ms, 1, snap); o.dr.aim (std::clamp (r, 0.05f, 66.0f) * ms, 1, snap); o.g.aim (v < V ? 1.0f : 0.0f, k * 0.5f, snap); shown[v] = l;
            }
            for (int i = 0; i < 8; ++i) { fbS[i] = tiny (fbS[i]); dcY[i] = tiny (dcY[i]); fbLp[i].flush(); }
        }
        float depS = 3, delS = 9;
        void run (const Ctx&, float* const* x, int nch, int n) override
        {
            Unit un[4]; const int nu = units (nch, un); const double win = 0.034 * sr;
            for (int i = 0; i < n; ++i)
            {
                const float f = fb.next(), w = wid.next() * many.next(), nm = norm.next(), sh = share.next(); float hx[8], d1[8], d2[8], a1[8], a2[8], bl[8], br[8], vg[8]; int use = 0;
                for (int v = 0; v < 8; ++v)
                {
                    Voice& o = vo[v]; const float g = o.g.next(), l = o.dl.next(), r = o.dr.next(), dt = o.det.next(); vg[v] = g; bl[v] = l; br[v] = r; d1[v] = d2[v] = 0; a1[v] = 1; a2[v] = 0; hx[v] = 1;
                    if (g <= 1.0e-5f) { vg[v] = 0; continue; }
                    use = v + 1;
                    if (dt != 0)      // a steady detune: two read heads that slide and take turns; it fades in over the first cent
                    {
                        o.pd += dt * -0.000577789507 / win; o.pd -= std::floor (o.pd); const float p = (float) o.pd, q = p < 0.5f ? p + 0.5f : p - 0.5f, m = std::min (1.0f, std::abs (dt)); const float s = sinTurn (p * 0.5f), h = s * s;
                        d1[v] = p * (float) win; d2[v] = q * (float) win; a1[v] = h; a2[v] = 1.0f - h; hx[v] = m;
                    }
                }
                for (int j = 0; j < nu; ++j) for (int side = 0; side < 2; ++side)
                {
                    const int c = side ? un[j].r : un[j].l; if (c < 0) continue;
                    Ring& R = line[c]; const float back = fbS[c] * f; R.push (x[c][i] + softLimit (back, 0.8f, 1.5f)); const double now = (double) (R.w - 1);
                    float s = 0, raw = 0;
                    for (int v = 0; v < use; ++v)
                    {
                        if (vg[v] == 0) continue;
                        const double b = now - (side ? br[v] : bl[v]); float y = R.readAt (b - d1[v]) * a1[v]; if (a2[v] > 0) y += R.readAt (b - d2[v]) * a2[v]; if (hx[v] < 1) y = R.readAt (b) * (1 - hx[v]) + y * hx[v];
                        y *= vg[v]; raw += y; const float lean = ((v & 1) == side ? 0.55f : -0.55f) * w; s += un[j].r < 0 ? y : y * (1.0f + lean);
                    }
                    raw *= sh;
                    raw = (float) fbLp[c].lp (cLp, raw); const float dc = raw - dcX[c] + dcK * dcY[c]; dcX[c] = raw; dcY[c] = dc; fbS[c] = dc;
                    x[c][i] = s * nm;
                }
            }
        }
        void view (float* a, float* b, float& pos) const override { for (int v = 0; v < 8; ++v) { a[v] = vo[v].dl.v / (float) sr * 1000.0f / 66.0f; a[8 + v] = vo[v].dr.v / (float) sr * 1000.0f / 66.0f; b[v] = vo[v].g.v; b[8 + v] = vo[v].det.v / 50.0f; } pos = (float) (phase - std::floor (phase)); }
    };

    // ================================================================ Tape stop
    struct Tape : Module
    {
        double sr = 48000; Ring line[8]; enum { idle, stopping, holding, starting }; int st = idle; double u = 0, T = 1, p = 1, lag0 = 0, tStop = 1, tHold = 1, tStart = 1, heldFor = 0, pT = 1, lpAmt = 0.5; bool was = false, shot = false; double lastPhase = -1; Svf lp[8]; float speed = 1; History hs, hl; float lNow = 0; int every = 0;
        void prepare (double s, std::uint32_t) override { sr = s; for (auto& l : line) l.alloc (10.5 * s); hs.prepare (s); hl.prepare (s); reset(); }
        double spinNext = 0, spin = 0;      // Spin back: how far the stop swings into reverse
        void reset() override { for (auto& l : line) l.reset(); st = idle; was = shot = false; lastPhase = -1; speed = 1; for (auto& f : lp) f.clear(); hs.reset(); std::fill (hs.v, hs.v + 256, 1.0f); hl.reset(); lNow = 0; }
        bool lfe() const override { return true; }
        int hold() const override { return st == idle ? 64 : 1 << 30; }
        void tick (const Ctx& c, bool) override
        {
            const double beat = 60.0 / c.bpm * sr, most = 10.0 * sr; tStop = std::min (most, c.p (xTape, 0) * beat); tHold = c.p (xTape, 1) * beat; tStart = std::min (most, c.p (xTape, 2) * beat); pT = std::pow (2.0, c.p (xTape, 3) / 50.0); lpAmt = c.p (xTape, 4) * 0.01; spinNext = c.m (xTape, 0) * 0.03;
            every = c.opt (xTape, 1, 3);
            if (every && c.moving) { const double P = every == 1 ? 4 : every == 2 ? 8 : 16, at = std::max (0.0, P - (double) (c.p (xTape, 0) + c.p (xTape, 1) + c.p (xTape, 2))); double ph = std::fmod (c.ppq, P); if (ph < 0) ph += P; if (lastPhase >= 0 && st == idle && ((lastPhase < at && ph >= at) || (ph < lastPhase && (ph >= at || lastPhase < at)))) shot = true; lastPhase = ph; } else lastPhase = -1;
            press = c.opt (xTape, 0, 1) == 1 || c.tapeKey; hs.tick (0); hs.held = speed; hl.tick (dbTo01 (gainToDb (lNow), -60)); lNow *= 0.8f; for (auto& f : lp) f.flush();
        }
        bool press = false;
        void run (const Ctx&, float* const* x, int nch, int n) override
        {
            for (int i = 0; i < n; ++i)
            {
                for (int c = 0; c < nch; ++c) line[c].push (x[c][i]);
                if ((press && ! was) || shot)
                {
                    if (st == idle) { st = stopping; u = 0; p = pT; spin = spinNext; T = std::max (2.0, tStop); lag0 = 0; }
                    else if (st == starting) { const double lag = startLag(), s = std::pow (u, p); st = stopping; p = pT; spin = spinNext; T = std::max (2.0, tStop); u = 1.0 - std::pow (std::max (s, 1.0e-9), 1.0 / p); lag0 = 0; lag0 = lag - stopLag(); }
                    shot = false;
                }
                was = press; if (st == idle) { speed = 1; continue; }
                double lag = 0, s = 0;
                if (st == stopping) { u += 1.0 / T; if (u >= 1) { st = holding; heldFor = 0; } else { s = std::pow (1.0 - u, p); if (spin > 0) s -= spin * std::sin (kPi * u); lag = stopLag(); if (spin > 0) lag = std::min (lag, line[0].room()); } }
                else if (st == holding) { if (++heldFor >= tHold && ! press) { st = starting; u = 0; p = pT; T = std::max (2.0, tStart); } }
                if (st == starting) { u += 1.0 / T; if (u >= 1) { st = idle; speed = 1; for (auto& f : lp) f.clear(); continue; } s = std::pow (u, p); lag = startLag(); }
                const double v = std::abs (s);      // backwards sounds as loud and bright as forwards
                speed = (float) v; double g = std::min (1.0, v * 6.0); g = g * g * (3 - 2 * g); const double m = std::min (1.0, (1.0 - v) * 12.0) * std::min (1.0, lpAmt * 20.0); if (m > 0) cf.set (sr, std::max (60.0, 20000.0 * std::pow (std::max (v, 1.0e-6), 0.3 + 1.9 * lpAmt)));
                for (int c = 0; c < nch; ++c) { float y = v <= 0 || (spin <= 0 && s <= 0) ? 0.0f : line[c].readAt ((double) (line[c].w - 1) - lag); if (m > 0) y += ((float) lp[c].lp (cf, y) - y) * (float) m; x[c][i] = y * (float) g; }
            }
            for (int i = 0; i < n; ++i) lNow = std::max (lNow, std::abs (x[0][i]));
        }
        SvfC cf;
        double stopLag() const { const double plain = lag0 + T * (u - (1.0 - std::pow (1.0 - u, p + 1)) / (p + 1)); return spin > 0 ? plain + T * spin * (1.0 - std::cos (kPi * u)) / kPi : plain; }
        double startLag() const { return T * ((1.0 - u) - (1.0 - std::pow (u, p + 1)) / (p + 1)); }
        void view (float* a, float* b, float& pos) const override { hs.copy (a); hl.copy (b); pos = speed; }
    };

    // ================================================================ Delay
    // beats to samples; free: the same dial as 1 ms to 4 s, 1 beat = 500 ms. A synced time that does not fit the memory is halved until it does.
    inline double delaySamples (float beats, bool freeTime, double bpm, double sr)
    {
        if (freeTime) return 0.001 * sr * warp (unwarp (beats, 0.0625f, 8, 1), 1, 4000, 500);
        double d = beats * 60.0 / bpm * sr; while (d > 10.0 * sr) d *= 0.5; return d;
    }
    // ---- "Stones": the Delay after Hailstone. Each of these characters is one of Hailstone's factory patterns: 16 echoes with their own time,
    // level, place, filter and pitch. The pattern is two of line 1's times long; line 1's Level and Pan move all of it, Feedback plays it again.
    constexpr int kStone0 = 4, kStones = 16, kDelayKinds = kStone0 + kStones;
    inline const char* const kStoneName[kStones] = { "Stones: Skipping Stone", "Stones: Dropped Coin", "Stones: Stair Boulder", "Stones: Into The Pit", "Stones: Moon Rocks", "Stones: Pinball Crypt",
        "Stones: Glass Rain", "Stones: Debris Field", "Stones: Cavern Collapse", "Stones: Ricochet", "Stones: Arrow Volley", "Stones: Shrapnel", "Stones: Spell Trail", "Stones: Falling Stars", "Stones: Summoning Circle", "Stones: Tumbling Arpeggio" };
    struct StoneEcho { float frac = 0, gain = 0, pan = 0, ping = 0, semis = 0, cut = 18000, res = 0.2f, bright = 20000; int type = 0; };   // frac: time as a share of the pattern; ping: the pan with Ping-pong on
    struct StoneSet { StoneEcho e[hail::kEchoes]; int n = 0; };
    // made once, the first time it is asked for: prepare() does, so never on the audio thread
    inline const std::array<StoneSet, kStones>& stones()
    {
        static const std::array<StoneSet, kStones> table = []
        {
            static const char* const from[kStones] = { "Skipping Stone", "Dropped Coin", "Boulder On The Stairs", "Into The Pit", "Moon Rocks", "Pinball Crypt",
                "Glass Rain", "Debris Field", "Cavern Collapse", "Ricochet", "Arrow Volley", "Shrapnel", "Spell Trail", "Falling Stars", "Summoning Circle", "Tumbling Arpeggio" };
            // dB, so that the sixteen come out about as loud as each other (their filters take different amounts away)
            static const float trim[kStones] = { -0.6f, -0.9f, 6.2f, 3.1f, 5.2f, -1.7f, -0.5f, 0.6f, 2.8f, 4.5f, -0.1f, -0.4f, 6.6f, -0.6f, 1.6f, 5.0f };
            std::array<StoneSet, kStones> t {};
            for (int s = 0; s < kStones; ++s)
                for (const auto& pre : hail::presets())
                {
                    if (std::strcmp (std::string (pre.name).c_str(), from[s]) != 0) continue;
                    const auto v = sk::presetValues (pre, hail::params(), hail::kNumParams);
                    hail::Pattern pat; hail::Flight fl; hail::makePattern (v.data(), 120.0, 1u, 0u, pat, fl);
                    double len = pat.period; for (const auto& h : pat.e) if (h.on) len = std::max (len, h.t);
                    StoneSet& S = t[(size_t) s]; float top = 0, sq = 0;
                    for (const auto& h : pat.e)
                    {
                        const float g = (float) (h.gain * std::pow (1.0 + std::max (0.0, h.dist - 1.0) / 4.0, -0.9));
                        if (! h.on || g < 0.01f) continue;
                        StoneEcho& e = S.e[S.n++]; e.frac = (float) (h.t / len); e.gain = g; e.pan = (float) std::sin (h.az); e.semis = (float) h.semis; e.cut = (float) h.cut; e.res = (float) h.res; e.bright = (float) h.bright; e.type = h.type;
                        top = std::max (top, g); sq += g * g;
                    }
                    std::sort (S.e, S.e + S.n, [] (const StoneEcho& a, const StoneEcho& b) { return a.frac < b.frac; });
                    const float k = std::min (1.0f / std::max (top, 1.0e-3f), std::sqrt (2.0f / std::max (sq, 1.0e-6f))) * std::pow (10.0f, trim[s] * 0.05f);
                    for (int i = 0; i < S.n; ++i) { StoneEcho& e = S.e[i]; e.gain *= k; e.ping = (i & 1 ? 1.0f : -1.0f) * std::max (0.8f, std::abs (e.pan)); }
                }
            return t;
        }();
        return table;
    }

    struct Delay : Module
    {
        // one echo of a stone pattern: its pitch shifter's place in its window, its filter (y = m0 x + m1 band + m2 low) and dullness
        struct Tap { float phase = 0, b[8] = {}; SvfC c; double m0 = 0, m1 = 0, m2 = 1, s1[8] = {}, s2[8] = {}; float dull = 1; bool open = true; } tap[hail::kEchoes];
        const StoneSet* set = nullptr;
        struct Head { int at[kBlock]; float w[kBlock][4]; };     // where a reading head is, sample by sample: the first of four samples and their weights
        // the balance law of the lines, then Width, as one matrix: left = m0 a + m1 b, right = m2 a + m3 b
        static void panMatrix (float pv, float width, float* m)
        {
            float aa = 1, ab = 0, ba = 0, bb = 1;
            if (pv < 0) { const float u = 1.0f / (1.0f - 0.41421356f * pv); aa = u; ab = -pv * u; bb = 1.0f + pv; } else if (pv > 0) { const float u = 1.0f / (1.0f + 0.41421356f * pv); bb = u; ba = pv * u; aa = 1.0f - pv; }
            const float p = 0.5f * (1 + width), q = 0.5f * (1 - width); m[0] = p * aa + q * ba; m[1] = p * ab + q * bb; m[2] = q * aa + p * ba; m[3] = q * ab + p * bb;
        }
        void takeStones()
        {
            set = kind >= kStone0 ? &stones()[(size_t) (kind - kStone0)] : nullptr;
            for (int i = 0; i < hail::kEchoes; ++i)
            {
                Tap& t = tap[i] = Tap(); t.phase = (float) (i * 0.381966 - std::floor (i * 0.381966)); if (set == nullptr || i >= set->n) continue;
                const StoneEcho& e = set->e[i];
                t.open = e.type == 0 && e.cut >= 17900.0f; t.dull = e.bright >= 17000.0f ? 1.0f : (float) poleK (std::min<double> (e.bright, sr * 0.45), sr);
                if (t.open) continue;
                const double Q = 0.6 * std::pow (24.0, (double) e.res); t.c.set (sr, e.cut, Q);
                const double comp = e.type == 1 ? std::min (2.8, std::pow (std::max (0.6, Q) / 0.6, 0.55)) : Q > 0.9 ? std::pow (0.9 / Q, 0.35) : 1.0;
                t.m0 = e.type == 2 ? comp : 0.0; t.m1 = e.type == 1 ? comp * t.c.k : e.type == 2 ? -comp * t.c.k : 0.0; t.m2 = e.type == 0 ? comp : e.type == 2 ? -comp : 0.0;
            }
        }
        double sr = 48000; int kind = 0; bool freeT = false; float gate = 1, gateTo = 1, gStep = 0.002f; Glide pong;   // gate: closes for a moment while the character changes, so that no edge goes round the loop
        struct Line { Ring r[8]; Glide level, pan; double cur = 1000, from = 1000, to = 1000; int xf = 0; bool live = false; double phase = 0; struct C { Svf hp, lp, tone, own; float dcX = 0, dcY = 0, held = 0, pre = 0; } c[8]; double hold[8] = {}; float peak = 0, inG = 1; Glide wob; Glide rev, own, span; SvfC cOwn; bool ownHi = false; double rph = 0; } ln[4];
        Glide fb, wid, lo, hi, loOn, hiOn; SvfC cLo, cHi, cTone, cTapeLo; float dcK = 0.999f, env = 0, duckDb = 0, duck = 1, wav = 0; double kUp = 0, kDn = 0, wowPh = 0, flutPh = 0; int xfLen = 2000, longest = 0; History hw; float wetNow = 0;
        void prepare (double s, std::uint32_t) override { sr = s; for (auto& l : ln) for (auto& r : l.r) r.alloc (10.1 * s); dcK = (float) std::exp (-2 * kPi * 4.0 / s); kUp = timeK (0.004, s); kDn = timeK (0.22, s); xfLen = (int) (0.045 * s); gStep = (float) (1 / (0.012 * s)); hw.prepare (s); stones(); reset(); }
        void reset() override { for (auto& l : ln) clearLine (l); takeStones(); gate = gateTo = 1; env = 0; duck = 1; wowPh = flutPh = 0; hw.reset(); wetNow = 0; }
        void clearLine (Line& l) { for (auto& r : l.r) r.reset(); for (auto& c : l.c) c = Line::C(); std::fill (l.hold, l.hold + 8, 0.0); l.live = false; l.peak = 0; l.xf = 0; l.rph = 0; l.rev = l.own = l.span = Glide(); }
        void apply (const Ctx& c) override { kind = c.opt (xDelay, 0, kDelayKinds - 1); takeStones(); }
        bool adds() const override { return true; }
        int hold() const override { return longest + (int) (0.1 * sr); }
        void tick (const Ctx& c, bool snap) override
        {
            const float k = c.k10; freeT = c.opt (xDelay, 1, 1) == 1; pong.aim (c.opt (xDelay, 2, 1) == 1 ? 1.0f : 0.0f, k, snap); { const int want = c.opt (xDelay, 0, kDelayKinds - 1); if (want != kind && (gate <= 0 || snap)) { const bool anew = want >= kStone0 || kind >= kStone0; kind = want; for (auto& l : ln) { for (auto& q : l.c) { q.tone.clear(); q.held = 0; } if (anew) clearLine (l); } takeStones(); } gateTo = want == kind ? 1.0f : 0.0f; } fb.aim (c.p (xDelay, 12) * 0.01f, k, snap); lo.aim (c.p (xDelay, 13), k, snap); hi.aim (c.p (xDelay, 14), k, snap); loOn.aim (std::clamp ((c.p (xDelay, 13) - 20.0f) / 3.0f, 0.0f, 1.0f), k, snap); hiOn.aim (std::clamp ((20000.0f - c.p (xDelay, 14)) / 1000.0f, 0.0f, 1.0f), k, snap); duckDb = c.p (xDelay, 15); { const float t = c.p (xDelay, 16) * 0.01f + (kind == 1 ? 0.12f : 0.0f); wav = snap || std::abs (t - wav) < 1.0e-4f ? t : wav + (t - wav) * k * 0.2f; } wid.aim (c.p (xDelay, 17) * 0.01f, k, snap);
            cLo.set (sr, lo.t); cHi.set (sr, hi.t); cTone.set (sr, kind == 1 ? 6500 : kind == 2 ? 2300 : 5200); cTapeLo.set (sr, 55);
            wowPh += 0.61 * kBlock / sr; flutPh += 5.7 * kBlock / sr; wowPh -= std::floor (wowPh); flutPh -= std::floor (flutPh); longest = 0;
            for (int i = 0; i < 4; ++i)
            {
                Line& l = ln[i]; const bool stone = kind >= kStone0; const float lev = stone && i > 0 ? 0.0f : c.p (xDelay, i * 3 + 1) * 0.01f; double d = std::max (delaySamples (c.p (xDelay, i * 3), freeT, c.bpm, sr), 40.0); if (stone) d = std::min (2.0 * d, 10.0 * sr);   // stones: line 1 alone, the pattern two of its times long
                if (lev > 0 && ! l.live) { clearLine (l); l.live = true; l.inG = snap ? 1.0f : 0.0f; l.cur = l.from = l.to = d; l.level.aim (snap ? lev : 0.0f, 1, true); l.pan.aim (c.p (xDelay, i * 3 + 2) * 0.01f, 1, true); }
                if (! l.live) { l.level.aim (0, 1, true); continue; }
                l.level.aim (lev, k, snap); l.pan.aim (c.p (xDelay, i * 3 + 2) * 0.01f, k, snap); if (lev == 0 && l.level.t < 1.0e-5f) { l.live = false; continue; }
                // this line's own: Reverse, and Tone (below 0 a low pass, above 0 a high pass)
                l.rev.aim (c.m (xDelay, i) > 0.5f ? 1.0f : 0.0f, k, snap); l.span.aim ((float) std::clamp (d, 0.02 * sr, 5.0 * sr), l.span.v > 0 ? k : 1.0f, snap || l.span.v <= 0);
                { const float tn = c.m (xDelay, 4 + i) * 0.01f; l.own.aim (std::min (1.0f, std::abs (tn) * 20.0f), k, snap); if (tn != 0) { l.ownHi = tn > 0; l.cOwn.set (sr, tn > 0 ? 20.0 * std::pow (150.0, (double) tn) : 20000.0 * std::pow (0.015, (double) -tn)); } }
                if (l.xf <= 0 && d != l.to) { if (kind == 1 || std::abs (d - l.to) < 0.0012 * sr) { l.from = l.cur; l.to = d; l.xf = -1; } else { l.from = l.cur; l.to = d; l.xf = xfLen; } }
                l.wob.aim ((float) (wav * wav * sr * (0.0032 * sinTurn ((float) wowPh + 0.23f * (float) i) + 0.00016 * sinTurn ((float) flutPh + 0.31f * (float) i))), 1, snap);
                longest = std::max (longest, (int) std::max (l.to, l.from)); l.peak *= 0.9f; if (l.rev.t > 0) longest = std::max (longest, 2 * (int) l.span.t + 64);
                for (auto& s : l.c) { s.own.flush(); s.hp.flush(); s.lp.flush(); s.tone.flush(); s.dcY = tiny (s.dcY); }
            }
            hw.tick (dbTo01 (gainToDb (wetNow), -60)); wetNow *= 0.8f;
        }
        void run (const Ctx&, float* const* x, int nch, int n) override
        {
            Unit un[4]; const int nu = units (nch, un); float in[8][kBlock], duckG[kBlock], gt[kBlock]; for (int i = 0; i < n; ++i) { gate = gateTo > gate ? std::min (1.0f, gate + gStep) : std::max (gateTo, gate - gStep); gt[i] = gate; }
            for (int i = 0; i < n; ++i) { float p = 0; for (int c = 0; c < nch; ++c) if (c != 3) p = std::max (p, std::abs (x[c][i])); env += (p - env) * (float) (p > env ? kUp : kDn); const float g = duckDb < 0 ? dbToGain (duckDb * std::min (1.0f, env * 4.0f)) : 1.0f; duck += (g - duck) * 0.01f; duckG[i] = duck; }
            for (int c = 0; c < nch; ++c) if (c != 3) { std::copy (x[c], x[c] + n, in[c]); std::fill (x[c], x[c] + n, 0.0f); }
            const bool useLo = loOn.v > 0 || loOn.t > 0, useHi = hiOn.v > 0 || hiOn.t > 0;
            for (auto& l : ln)
            {
                if (! l.live) continue;
                double d[kBlock], f[kBlock]; float fg[kBlock], ig[kBlock]; for (int i = 0; i < n; ++i) ig[i] = l.inG = std::min (1.0f, l.inG + gStep);
                {
                    float w = l.wob.v;
                    for (int i = 0; i < n; ++i)
                    {
                        w += l.wob.d; fg[i] = 0; f[i] = 0;
                        if (l.xf > 0) { --l.xf; const float t = (float) l.xf / (float) xfLen; fg[i] = t * t * (3 - 2 * t); f[i] = std::max (36.0, l.from + w); l.cur = l.to; if (l.xf == 0) l.from = l.to; }
                        else if (l.xf < 0) { const double e = l.to - l.cur, m = std::clamp (e * 7.0 / sr, -0.5, 0.5); l.cur += m; if (std::abs (l.to - l.cur) < 0.01) { l.cur = l.to; l.xf = 0; } }
                        d[i] = std::max (36.0, l.cur + w);
                    }
                }
                if (set != nullptr) { runStones (l, un, nu, in, x, d, f, fg, ig, gt, duckG, n, useLo, useHi); l.own.skip (n); l.rev.skip (n); l.span.skip (n); l.level.skip (n); l.pan.skip (n); l.wob.skip (n); break; }
                for (int j = 0; j < nu; ++j)
                {
                    float e[2][kBlock]; const int sides = un[j].r < 0 ? 1 : 2;
                    for (int s = 0; s < sides; ++s)
                    {
                        const int c = s ? un[j].r : un[j].l; Ring& R = l.r[c]; Line::C& q = l.c[c]; const double w0 = (double) R.w;
                        for (int i = 0; i < n; ++i)
                        {
                            float y = R.readAt (w0 + i - d[i]); if (fg[i] > 0) y += (R.readAt (w0 + i - f[i]) - y) * fg[i];
                            if (const float rv = l.rev.v + l.rev.d * (float) (i + 1); rv > 0)      // Reverse: two heads running backwards half a turn apart, each silent where it jumps
                            {
                                const double len = std::max (1.0f, l.span.v + l.span.d * (float) (i + 1)); double ph = l.rph + i / len; ph -= std::floor (ph); double ph2 = ph + 0.5; if (ph2 >= 1) ph2 -= 1; const float s1 = sinTurn (0.5f * (float) ph), g1 = s1 * s1;
                                const float back = R.readAt (w0 + i - 36 - 2 * ph * len) * g1 + R.readAt (w0 + i - 36 - 2 * ph2 * len) * (1 - g1); y += (back - y) * rv;
                            }
                            const float dc = y - q.dcX + dcK * q.dcY; q.dcX = y; q.dcY = dc; y = dc;
                            if (useLo) y += ((float) q.hp.hp (cLo, y) - y) * (loOn.v + loOn.d * (float) (i + 1));
                            if (useHi) y += ((float) q.lp.lp (cHi, y) - y) * (hiOn.v + hiOn.d * (float) (i + 1));
                            if (const float oa = l.own.v + l.own.d * (float) (i + 1); oa > 0) y += ((float) (l.ownHi ? q.own.hp (l.cOwn, y) : q.own.lp (l.cOwn, y)) - y) * oa;
                            if (kind == 1) y = softT ((float) q.tone.lp (cTone, y) * 1.4f + 0.06f) * 0.714286f - 0.0428058f;
                            else if (kind == 2) y = (float) q.tone.lp (cTone, y);
                            else if (kind == 3) { const float p = (float) q.tone.lp (cTone, y); l.hold[c] += 11025.0 / sr; if (l.hold[c] >= 1) { l.hold[c] -= 1; const float a = std::abs (p); q.held = a < 0.0005f ? 0.0f : (p < 0 ? -1.0f : 1.0f) * std::pow (2.0f, std::round (std::log2 (a) * 10.0f) * 0.1f); } y = q.held; }
                            e[s][i] = y * gt[i];
                        }
                    }
                    float fv = fb.v; const float over = std::clamp ((fb.t - 1.0f) * 10.0f, 0.0f, 1.0f), knee = 0.8f - 0.45f * over, top = 1.25f - 0.55f * over; Ring& A = l.r[un[j].l];
                    if (sides == 1) for (int i = 0; i < n; ++i) { fv += fb.d; A.push (in[un[j].l][i] * ig[i] + softLimit (e[0][i] * fv, knee, top)); }
                    else
                    {
                        Ring& B = l.r[un[j].r]; const float *a = in[un[j].l], *b = in[un[j].r];
                        // ping-pong: left hears it first, then each side's echo goes to the other; Feedback counts once a round trip. In between, a blend of both ways.
                        float pv = pong.v; for (int i = 0; i < n; ++i) { fv += fb.d; pv += pong.d; const float q = 1.0f - pv, u = a[i] * ig[i], v = b[i] * ig[i]; A.push (u * q + 0.70710678f * (u + v) * pv + softLimit ((e[0][i] * q + e[1][i] * pv) * fv, knee, top)); B.push (v * q + softLimit (e[1][i] * fv * q, knee, top) + softLimit (e[0][i] * pv, 0.95f, 1.4f)); }
                    }
                    float gv = l.level.v, pv = l.pan.v, wv = wid.v;
                    for (int i = 0; i < n; ++i)
                    {
                        gv += l.level.d; pv += l.pan.d; wv += wid.d; const float g = gv * duckG[i];
                        if (sides == 1) { x[un[j].l][i] += e[0][i] * g; continue; }
                        float a = e[0][i], b = e[1][i]; if (pv < 0) { const float t = 1.0f / (1.0f - 0.41421356f * pv); a = (a - pv * b) * t; b *= 1.0f + pv; } else if (pv > 0) { const float t = 1.0f / (1.0f + 0.41421356f * pv); b = (b + pv * a) * t; a *= 1.0f - pv; }
                        const float m = 0.5f * (a + b), sd = 0.5f * (a - b) * wv; a = (m + sd) * g; b = (m - sd) * g; x[un[j].l][i] += a; x[un[j].r][i] += b;
                        if (j == 0) l.peak = std::max (l.peak, std::max (std::abs (a), std::abs (b)));
                    }
                }
                l.rph += n / std::max (1.0f, l.span.v); l.rph -= std::floor (l.rph); l.own.skip (n); l.rev.skip (n); l.span.skip (n);
                l.level.skip (n); l.pan.skip (n); l.wob.skip (n);
            }
            pong.skip (n); fb.skip (n); wid.skip (n); lo.skip (n); hi.skip (n); loOn.skip (n); hiOn.skip (n); for (int i = 0; i < n; ++i) wetNow = std::max (wetNow, std::max (std::abs (x[0][i]), std::abs (x[1][i])));
        }
        // The rings hold the sound and, a pattern's length later, itself again (Feedback); the echoes are read out of them.
        void runStones (Line& l, const Unit* un, int nu, float (&in)[8][kBlock], float* const* x, const double* d, const double* f, const float* fg, const float* ig, const float* gt, const float* duckG, int n, bool useLo, bool useHi)
        {
            const float over = std::clamp ((fb.t - 1.0f) * 10.0f, 0.0f, 1.0f), knee = 0.8f - 0.45f * over, top = 1.25f - 0.55f * over;
            int ch[8], nc = 0; for (int j = 0; j < nu; ++j) { ch[nc++] = un[j].l; if (un[j].r >= 0) ch[nc++] = un[j].r; }
            double w0[8];
            for (int k = 0; k < nc; ++k)
            {
                const int c = ch[k]; Ring& R = l.r[c]; Line::C& q = l.c[c]; w0[c] = (double) R.w; float fv = fb.v;
                float back[kBlock]; for (int i = 0; i < n; ++i) { float y = R.readAt (w0[c] + i - d[i]); if (fg[i] > 0) y += (R.readAt (w0[c] + i - f[i]) - y) * fg[i]; back[i] = y; }
                for (int i = 0; i < n; ++i)
                {
                    fv += fb.d; float y = in[c][i] * ig[i] + softLimit (back[i] * gt[i] * fv, knee, top);
                    const float dc = y - q.dcX + dcK * q.dcY; q.dcX = y; q.dcY = dc; y = dc;
                    if (useLo) y += ((float) q.hp.hp (cLo, y) - y) * (loOn.v + loOn.d * (float) (i + 1));
                    if (useHi) y += ((float) q.lp.lp (cHi, y) - y) * (hiOn.v + hiOn.d * (float) (i + 1));
                    if (const float oa = l.own.v + l.own.d * (float) (i + 1); oa > 0) y += ((float) (l.ownHi ? q.own.hp (l.cOwn, y) : q.own.lp (l.cOwn, y)) - y) * oa;
                    R.push (y);
                }
            }
            const float pp = std::clamp (pong.v + pong.d * (float) n, 0.0f, 1.0f); float peak = 0;
            for (int e = 0; e < set->n; ++e)
            {
                const StoneEcho& E = set->e[e]; Tap& t = tap[e]; const bool bent = std::abs (E.semis) > 0.05f;
                // two reading heads half a window apart, each sliding through it and faded out where it jumps back. Where each head reads (samples
                // behind the write head, and its four cubic weights) is worked out once, for all channels.
                const double win = std::clamp (1.6 * E.frac * l.cur, 0.012 * sr, 0.045 * sr), least = bent ? 0.5 * win + 36 : 36.0;
                Head head[4]; int heads = 0, far = 0;
                auto put = [&far] (Head& h, int i, double place, float g)
                {
                    const double q = i - place, fl = std::floor (q); const float u = (float) (q - fl), u2 = u * u, u3 = u2 * u;
                    h.at[i] = (int) fl - 1; far = std::max (far, -h.at[i]);
                    h.w[i][0] = g * (-0.5f * u3 + u2 - 0.5f * u); h.w[i][1] = g * (1.5f * u3 - 2.5f * u2 + 1.0f); h.w[i][2] = g * (-1.5f * u3 + 2.0f * u2 + 0.5f * u); h.w[i][3] = g * (0.5f * u3 - 0.5f * u2);
                };
                bool fading = false; for (int i = 0; i < n; ++i) fading = fading || fg[i] > 0;
                heads = (bent ? 2 : 1) * (fading ? 2 : 1);
                {
                    const float step = bent ? (float) ((1.0 - std::pow (2.0, E.semis / 12.0)) / win) : 0.0f; float ph = t.phase;
                    for (int i = 0; i < n; ++i)
                    {
                        const double at = std::max (least, E.frac * d[i]), was = fading ? std::max (least, E.frac * f[i]) : 0.0; const float new_ = fading ? 1.0f - fg[i] : 1.0f;
                        if (! bent) { put (head[0], i, at, new_); if (fading) put (head[1], i, was, fg[i]); continue; }
                        ph += step; ph -= std::floor (ph); float ph2 = ph + 0.5f; if (ph2 >= 1) ph2 -= 1;
                        const float s1 = sinTurn (0.5f * ph), g1 = s1 * s1, g2 = 1 - g1; const double o1 = (ph - 0.5) * win, o2 = (ph2 - 0.5) * win;
                        put (head[0], i, at + o1, g1 * new_); put (head[1], i, at + o2, g2 * new_); if (fading) { put (head[2], i, was + o1, g1 * fg[i]); put (head[3], i, was + o2, g2 * fg[i]); }
                    }
                    if (bent) t.phase = ph;
                }
                float y[8][kBlock];
                for (int k = 0; k < nc; ++k)
                {
                    const int c = ch[k]; const Ring& R = l.r[c]; const std::int64_t w = (std::int64_t) w0[c], mask = R.mask; const float* m = R.p.get(); const bool early = w - far < 0;   // early: what was written before the last reset counts as silence
                    std::fill (y[c], y[c] + n, 0.0f);
                    for (int h = 0; h < heads; ++h)
                    {
                        const Head& H = head[h];
                        for (int i = 0; i < n; ++i)
                        {
                            const std::int64_t q = w + H.at[i]; if (early && q < 0) continue;
                            const std::int64_t j = q & mask; const float* from = m + j; float round_[4];
                            if (j + 3 > mask) { for (int k4 = 0; k4 < 4; ++k4) round_[k4] = m[(size_t) ((q + k4) & mask)]; from = round_; }      // across the ring's end
                            const spec::V4 v = spec::V4::at (H.w[i]) * spec::V4::at (from); float a0, a1; spec::split (v + spec::upper (v), a0, a1); y[c][i] += a0 + a1;
                        }
                    }
                    for (int i = 0; i < n; ++i) y[c][i] *= gt[i];
                    if (t.dull < 1) { float z = t.b[c]; for (int i = 0; i < n; ++i) { z += (y[c][i] - z) * t.dull; y[c][i] = z; } t.b[c] = tiny (z); }
                    if (! t.open)
                    {
                        double s1 = t.s1[c], s2 = t.s2[c];
                        for (int i = 0; i < n; ++i) { const double v0 = y[c][i], v3 = v0 - s2, v1 = t.c.a1 * s1 + t.c.a2 * v3, v2 = s2 + t.c.a2 * s1 + t.c.a3 * v3; s1 = 2 * v1 - s1; s2 = 2 * v2 - s2; y[c][i] = (float) (t.m0 * v0 + t.m1 * v1 + t.m2 * v2); }
                        t.s1[c] = tiny (s1); t.s2[c] = tiny (s2);
                    }
                }
                for (int j = 0; j < nu; ++j)
                {
                    const int cl = un[j].l, cr = un[j].r; float gv = l.level.v;
                    if (cr < 0) { for (int i = 0; i < n; ++i) { gv += l.level.d; x[cl][i] += y[cl][i] * gv * duckG[i] * E.gain; } continue; }
                    float M[4], N[4]; panMatrix (std::clamp (E.pan + (E.ping - E.pan) * pp + l.pan.v, -1.0f, 1.0f), wid.v, M); panMatrix (std::clamp (E.pan + (E.ping - E.pan) * pp + l.pan.v + l.pan.d * (float) n, -1.0f, 1.0f), wid.v + wid.d * (float) n, N);
                    for (int k = 0; k < 4; ++k) N[k] = (N[k] - M[k]) / (float) n;
                    for (int i = 0; i < n; ++i)
                    {
                        gv += l.level.d; for (int k = 0; k < 4; ++k) M[k] += N[k]; const float g = gv * duckG[i] * E.gain, a = (M[0] * y[cl][i] + M[1] * y[cr][i]) * g, b = (M[2] * y[cl][i] + M[3] * y[cr][i]) * g; x[cl][i] += a; x[cr][i] += b;
                        if (j == 0) peak = std::max (peak, std::max (std::abs (a), std::abs (b)));
                    }
                }
            }
            l.peak = std::max (l.peak, peak);
        }
        void view (float* a, float* b, float& pos) const override { std::fill (a, a + 256, 0.0f); for (int i = 0; i < 4; ++i) { const Line& l = ln[i]; a[i * 4] = l.live ? (float) (l.cur / sr) : 0.0f; a[i * 4 + 1] = l.live ? std::min (1.0f, l.peak) : 0.0f; a[i * 4 + 2] = l.pan.v; a[i * 4 + 3] = l.live ? l.level.v : 0.0f; } hw.copy (b); pos = duck; }
    };

    // ================================================================ Grain
    struct Grain : Module
    {
        double sr = 48000; Ring line[8]; static constexpr int kMax = 64; Rng rng; std::uint32_t seedV = 1;
        struct G { std::int64_t at = 0; int half = 0, step2 = 2, age = 0, len = 0; float gl = 1, gr = 1, g = 1; double born = 0, place = 0, ratio = 0; } gr[kMax]; int used = 0;      // ratio: any pitch, read at `place`; 0 = the octave steps
        float pitch = 0, fbAmt = 0; std::vector<float> fbBuf[8]; int fbAt = 0, fbBack = 4800; double grid = 0, gridBeats = 0;      // feedback comes round after a grain's length, 0.1 s at least
        double next = 0; float size = 90, dens = 28, scat = 300, oct = 0, rev = 0; Glide norm, rec; bool frozen = false; std::int64_t head = 0; double silentFor = 0; History hi; float inNow = 0;
        void prepare (double s, std::uint32_t seed) override { sr = s; reseed (seed); for (auto& l : line) l.alloc (4.8 * s); for (auto& b : fbBuf) b.assign (1u << 17, 0.0f); hi.prepare (s); reset(); }
        void reseed (std::uint32_t seed) override { seedV = seed + 71; }
        void reset() override { for (auto& l : line) { l.w = line[0].w; l.reset(); } rng.seed (seedV); used = 0; next = 0; fbAt = 0; for (auto& b : fbBuf) std::fill (b.begin(), b.end(), 0.0f); frozen = false; rec.aim (1, 1, true); hi.reset(); inNow = 0; silentFor = 0; }
        bool adds() const override { return true; }
        int hold() const override { return (int) (((frozen ? 0.4 : 0.05) + 0.001 * (scat + size * 2.2) + 2.0 / dens) * sr); }
        void tick (const Ctx& c, bool snap) override
        {
            static const double sync[5] = { 0, 1, 0.5, 0.25, 0.125 };
            fbBack = std::min ((1 << 17) - 64, (int) (std::max (100.0f, c.p (xGrain, 0)) * 0.001 * sr));
            pitch = c.m (xGrain, 0); fbAmt = c.m (xGrain, 1) * 0.01f; gridBeats = sync[std::clamp ((int) (c.m (xGrain, 2) + 0.5f), 0, 4)]; grid = gridBeats * 60.0 / c.bpm * sr;
            size = c.p (xGrain, 0); dens = std::min (grid > 0 ? (float) (sr / grid) : c.p (xGrain, 1), 52000.0f / size); scat = c.p (xGrain, 2); oct = c.p (xGrain, 3) * 0.01f; rev = c.p (xGrain, 4) * 0.01f;
            const bool f = c.opt (xGrain, 0, 1) == 1;
            if (f && ! frozen) { frozen = true; head = line[0].w + kBlock * 8; silentFor = 0; } else if (! f && frozen) frozen = false;
            const float r = frozen ? 0.0f : 1.0f; rec.v = rec.t; rec.t = snap ? r : r > rec.v ? std::min (r, rec.v + 0.125f) : std::max (r, rec.v - 0.125f); if (snap) rec.v = r; rec.d = (rec.t - rec.v) / kBlock; if (frozen) silentFor += kBlock;
            norm.aim (1.1f / std::max (0.8f, std::sqrt (dens * size * 0.001f * 0.75f)), c.k10, snap); if (! frozen) { hi.tick (dbTo01 (gainToDb (inNow), -60)); } inNow *= 0.8f;
        }
        void run (const Ctx& c_, float* const* x, int nch, int n) override
        {
            for (int i = 0; i < n; ++i) inNow = std::max (inNow, std::max (std::abs (x[0][i]), std::abs (x[1][i])));
            const std::int64_t base = line[0].w; const bool write = ! frozen || silentFor < 1.3 * sr; float rv = rec.v;
            for (int i = 0; i < n; ++i) { rv += rec.d; for (int c = 0; c < nch; ++c) if (c != 3 && write) line[c].push (fbAmt > 0 ? x[c][i] * rv + softLimit (fbBuf[c][(size_t) ((fbAt + i - fbBack) & ((1 << 17) - 1))] * fbAmt, 0.8f, 1.2f) * rv : x[c][i] * rv); }
            rec.skip (n); for (int c = 0; c < nch; ++c) if (c != 3) std::fill (x[c], x[c] + n, 0.0f);
            // new grains, each on its own sample
            float w[kBlock];
            auto born = [&] (int i)
            {
                const float r1 = rng.uni(), r2 = rng.uni(), r3 = rng.uni(), r4 = rng.bip(), r5 = rng.uni(); if (used >= kMax) return;
                G& g = gr[used++]; g.age = -i; g.len = std::max (32, (int) (size * 0.001 * sr)); const bool shift = r1 < oct, back = r2 < rev; g.step2 = shift ? (r5 < 0.5f ? 1 : 4) : 2; if (back) g.step2 = -g.step2; g.half = 0;
                g.ratio = pitch == 0 ? 0.0 : std::min (4.0, std::pow (2.0, pitch / 12.0) * (shift ? (r5 < 0.5f ? 0.5 : 2.0) : 1.0)) * (back ? -1.0 : 1.0);
                const double speed = g.ratio != 0 ? std::abs (g.ratio) : 0.5 * std::abs (g.step2), run = g.len * speed; double far = r3 * scat * 0.001 * sr + 4; const bool fz = frozen && silentFor >= kBlock * 8;
                if (! back) far += fz ? run : g.ratio != 0 ? (speed > 1 ? (speed - 1) * g.len + 4 : 0.0) : g.step2 == 4 ? run * 0.5 + 4 : 0; else if (fz) far = std::max (far, 8.0);
                g.at = (fz ? head : base + i) - (std::int64_t) far; g.place = (double) g.at; const float p = r4 * 0.8f; g.gl = std::min (1.0f, 1.0f - p); g.gr = std::min (1.0f, 1.0f + p); g.g = 1;
            };
            if (grid > 0 && c_.moving)      // on the song's grid
            {
                const double at = c_.ppq / gridBeats; const std::int64_t here = std::llround (at * grid);
                for (double k = std::floor (at); ; k += 1) { const std::int64_t i = std::llround (k * grid) - here; if (i >= n) break; if (i >= 0) born ((int) i); }
                next = n;
            }
            else while (next < n)
            {
                const int i = std::max (0, (int) next); next += grid > 0 ? grid : sr / dens * (0.6 + 0.8 * rng.uni());
                born (i);
            }
            next -= n;
            Unit un[4]; const int nu = units (nch, un);
            for (int k = 0; k < used;)
            {
                G& g = gr[k]; const int s0 = g.age < 0 ? -g.age : 0, a0 = std::max (0, g.age), cnt = std::min (n - s0, g.len - a0); const float inv = 1.0f / (float) g.len;
                for (int i = 0; i < cnt; ++i) { const float t = ((float) (a0 + i) + 0.5f) * inv, q = 4.0f * t * (1.0f - t); w[i] = q * q; }
                for (int j = 0; j < nu; ++j) for (int s = 0; s < 2; ++s)
                {
                    const int c = s ? un[j].r : un[j].l; if (c < 0) continue;
                    const Ring& R = line[c]; const float amp = un[j].r < 0 ? 1.0f : s ? g.gr : g.gl; float* o = x[c] + s0; std::int64_t p2 = g.at * 2 + g.half;
                    if (g.ratio != 0)
                    {
                        const bool fast = std::abs (g.ratio) > 1.5;      // well above its pitch: a short low pass first
                        for (int i = 0; i < cnt; ++i) { const double q = g.place + g.ratio * i; const float y = fast ? 0.5f * R.readAt (q) + 0.25f * (R.readAt (q - 0.75) + R.readAt (q + 0.75)) : R.readAt (q); o[i] += y * w[i] * amp; }
                    }
                    else if (g.step2 == 2 || g.step2 == -2) for (int i = 0; i < cnt; ++i) { o[i] += R.at (p2 >> 1) * w[i] * amp; p2 += g.step2; }
                    else if (g.step2 == 4 || g.step2 == -4) for (int i = 0; i < cnt; ++i) { const std::int64_t q = p2 >> 1; o[i] += (0.5f * R.at (q) + 0.29f * (R.at (q - 1) + R.at (q + 1)) - 0.04f * (R.at (q - 3) + R.at (q + 3))) * w[i] * amp; p2 += g.step2; }      // an octave up: its own low pass first
                    else for (int i = 0; i < cnt; ++i) { const std::int64_t q = p2 >> 1; o[i] += ((p2 & 1) ? 0.5625f * (R.at (q) + R.at (q + 1)) - 0.0625f * (R.at (q - 1) + R.at (q + 2)) : R.at (q)) * w[i] * amp; p2 += g.step2; }
                }
                if (g.ratio != 0) { g.place += g.ratio * cnt; g.at = (std::int64_t) g.place; } else { const std::int64_t e = g.at * 2 + g.half + (std::int64_t) g.step2 * cnt; g.at = e >> 1; g.half = (int) (e & 1); } g.age += n;
                if (g.age >= g.len) gr[k] = gr[--used]; else ++k;
            }
            for (int i = 0; i < n; ++i) { const float m = norm.next(); for (int c = 0; c < nch; ++c) if (c != 3) x[c][i] *= m; }
            for (int c = 0; c < nch; ++c) if (c != 3) for (int i = 0; i < n; ++i) fbBuf[c][(size_t) ((fbAt + i) & ((1 << 17) - 1))] = x[c][i];
            fbAt = (fbAt + n) & ((1 << 17) - 1);
        }
        void view (float* a, float* b, float& pos) const override
        {
            std::fill (a, a + 256, 0.0f); const double now = (double) (frozen ? head : line[0].w);
            for (int k = 0; k < used; ++k) { const G& g = gr[k]; const float t = std::clamp ((float) g.age / (float) g.len, 0.0f, 1.0f), q = 4 * t * (1 - t); a[k * 4] = std::clamp ((float) ((now - (double) g.at) / (4.0 * sr)), 0.0f, 1.0f); a[k * 4 + 1] = std::clamp (g.gr - g.gl, -1.0f, 1.0f); a[k * 4 + 2] = q * q; a[k * 4 + 3] = g.ratio != 0 ? (float) g.ratio : (g.step2 < 0 ? -1.0f : 1.0f) * (std::abs (g.step2) == 4 ? 2.0f : std::abs (g.step2) == 1 ? 0.5f : 1.0f); }
            hi.copy (b); pos = (float) used / (float) kMax;
        }
    };
} }
