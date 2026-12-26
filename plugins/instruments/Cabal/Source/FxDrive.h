#pragma once
// Drive (after Fray): ten curves, up to 8x oversampled, dry side through the same filters so that Mix never combs.
#include "FxCore.h"
namespace cnc { namespace fx
{
    enum { kDriveTypes = 10 };
    inline float bend1 (float x) { return 1.0f - 1.0f / (1.0f + x * (1.0f + x * (0.5f + x * (0.16666667f + x * 0.041666667f)))); }   // 1 - e^-x, x >= 0
    // both halves of every curve meet without a corner; x is the driven sound, u the undriven one
    template <int M> inline float bendAt (float x, float u, float q)
    {
        if constexpr (M == 0) return softT (x);                                                                        // Tape
        if constexpr (M == 1) return bend1 (std::max (x, 0.0f)) - 0.6f * bend1 (std::max (-x, 0.0f) * (1.0f / 0.6f));      // Tube
        if constexpr (M == 2) return x / std::sqrt (1.0f + x * x);                                                     // Transformer
        if constexpr (M == 3) { const float c = std::min (1.5f, std::max (-1.5f, x)); return c - 0.14814815f * c * c * c; }   // Soft clip
        if constexpr (M == 4) return std::min (1.0f, std::max (-1.0f, x));                                             // Hard clip
        if constexpr (M == 5) return bend1 (std::max (x, 0.0f)) - 0.25f * bend1 (std::max (-x, 0.0f) * 4.0f);           // Diode
        if constexpr (M == 6) return sinTurn (x * 0.15915494f);                                                        // Fold
        if constexpr (M == 7) return 0.4f * softT (x) + 0.6f * softT (std::sqrt (x * x + 0.0025f) - 0.05f);              // Rectify: an octave up beside the note
        if constexpr (M == 8) return softT (4.0f * x + 0.35f) - 0.33638f;                                              // Fuzz
        if constexpr (M == 9) return std::floor (u * q + 0.5f) / q;                                                    // Crush
    }
    template <int M> inline void bendRun (float* y, const float* u, int n, float g, float dg, float b, float db, float q) { for (int i = 0; i < n; ++i) { const float x = u[i] * (g + dg * (float) i) + b + db * (float) i; y[i] = bendAt<M> (x, u[i], q); } }
    inline void bendBlock (int m, float* y, const float* u, int n, float g, float dg, float b, float db, float q)
    {
        switch (m) { case 0: bendRun<0> (y, u, n, g, dg, b, db, q); break; case 1: bendRun<1> (y, u, n, g, dg, b, db, q); break; case 2: bendRun<2> (y, u, n, g, dg, b, db, q); break; case 3: bendRun<3> (y, u, n, g, dg, b, db, q); break; case 4: bendRun<4> (y, u, n, g, dg, b, db, q); break;
                     case 5: bendRun<5> (y, u, n, g, dg, b, db, q); break; case 6: bendRun<6> (y, u, n, g, dg, b, db, q); break; case 7: bendRun<7> (y, u, n, g, dg, b, db, q); break; case 8: bendRun<8> (y, u, n, g, dg, b, db, q); break; default: bendRun<9> (y, u, n, g, dg, b, db, q); }
    }
    inline float crushSteps (float db) { return std::pow (2.0f, 11.0f - 9.0f * std::pow (std::max (0.0f, db) / 40.0f, 0.7f)); }
    // Match level: the gain that gives a sine at 0.3 its own loudness back. A sound that is quieter or peakier than that comes out of a curve louder than it went in (by 15 dB and more),
    // so Drive also measures what goes through it and takes off what is more than kMatchSlack away from that gain; within it nothing changes.
    constexpr float kMatchSlack = 1.26f;      // 2 dB
    inline float driveMatch (int type, float db, float bias) { float u[64], y[64], m = 0, e = 0; for (int i = 0; i < 64; ++i) u[i] = 0.3f * std::sin (6.2831853f * ((float) i + 0.5f) / 64.0f); bendBlock (type, y, u, 64, dbToGain (db), 0, bias, 0, crushSteps (db)); for (float v : y) m += v / 64; for (float v : y) e += (v - m) * (v - m) / 64; return std::clamp (0.2121f / std::sqrt (std::max (e, 1.0e-9f)), 0.02f, 6.0f); }
    // what the display draws: out for in = -1..1; Mix, Tone and Output left out
    inline float driveCurve (int type, float db, float biasPct, bool match, float in) { const float b = biasPct * 0.01f, o = 0; float y, z; bendBlock (type, &y, &in, 1, dbToGain (db), 0, b, 0, crushSteps (db)); bendBlock (type, &z, &o, 1, dbToGain (db), 0, b, 0, crushSteps (db)); return (y - z) * (match ? driveMatch (type, db, b) : 1.0f); }

    struct Drive : Module
    {
        double sr = 48000; OsDesign od; int type = 0, stages = 2; bool match = true;
        struct Ch { Over os; Svf low, tone; double dc = 0; BandSplit::Ch wetX; Svf dryAp[2], lowAp[2]; } ch[8];
        bool banded = false; Glide bandG[3]; float bandDb[3] = {}; SvfC cX1, cX2;      // drive of its own for lows, mids and highs; off while all three are 0
        static bool wantsBands (const Ctx& c) { return c.m (xDrive, 0) != 0 || c.m (xDrive, 1) != 0 || c.m (xDrive, 2) != 0; }
        Glide gDb, bias, low, tone, mix, comp, out, lowOn, toneOn, rest;   // rest: what the curve makes of silence, taken off, so Bias never thumps
        SvfC cLow, cTone; float aDb = -1, aBias = -9, cT = 1; float wa[256] = {}, wb[256] = {}; int ww = 0; float pk = 0;
        double inE = 0, outE = 0; float trim = 1;      // what goes into the curve and what comes out of it, over the last 0.2 s; the correction
        void prepare (double s, std::uint32_t) override { sr = s; reset(); }
        void reset() override { for (auto& c : ch) { c.os.clear(); c.low.clear(); c.tone.clear(); c.dc = 0; c.wetX = {}; for (auto* f : { c.dryAp, c.lowAp }) { f[0].clear(); f[1].clear(); } } aDb = -1; pk = 0; inE = outE = 0; trim = 1; std::fill (wa, wa + 256, 0.0f); std::fill (wb, wb + 256, 0.0f); }
        int hard (const Ctx& c) const override { return (wantsBands (c) ? 128 : 0) + c.opt (xDrive, 0, kDriveTypes - 1) * 8 + c.opt (xDrive, 1, 2) * 2 + c.opt (xDrive, 2, 1); }
        void apply (const Ctx& c) override { type = c.opt (xDrive, 0, kDriveTypes - 1); static const int st[3] = { 2, 3, 0 }; stages = st[c.opt (xDrive, 1, 2)]; match = c.opt (xDrive, 2, 1) == 0; banded = wantsBands (c); reset(); }
        bool ownMix() const override { return true; }
        int hold() const override { return (int) (0.08 * sr); }
        void tick (const Ctx& c, bool snap) override
        {
            const float k = c.k10; gDb.aim (dbToGain (c.p (xDrive, 0)), k, snap); bias.aim (c.p (xDrive, 1) * 0.01f, k, snap); low.aim (c.p (xDrive, 2), k, snap); tone.aim (c.p (xDrive, 3), k, snap); out.aim (dbToGain (c.p (xDrive, 4)), k, snap); mix.aim (c.send ? 1.0f : c.p (xDrive, 5) * 0.01f, k, snap);
            lowOn.aim (std::clamp ((c.p (xDrive, 2) - 20.0f) / 4.0f, 0.0f, 1.0f), k, snap); toneOn.aim (std::clamp ((20000.0f - c.p (xDrive, 3)) / 1000.0f, 0.0f, 1.0f), k, snap);
            const double osr = sr * (1 << stages); cLow.set (osr, low.t); cTone.set (osr, tone.t);
            if (banded) { cX1.set (osr, c.m (xDrive, 3)); cX2.set (osr, c.m (xDrive, 4)); for (int b = 0; b < 3; ++b) { bandDb[b] = c.m (xDrive, b); bandG[b].aim (dbToGain (bandDb[b]), k, snap); } }
            const float d = c.p (xDrive, 0), b = c.p (xDrive, 1) * 0.01f; if (d != aDb || b != aBias) { aDb = d; aBias = b; cT = match ? driveMatch (type, d, b) : 1.0f; } comp.aim (cT * trim, k, snap);
            { const float o = 0; float z; bendBlock (type, &z, &o, 1, 1, 0, bias.t, 0, 2); rest.aim (z, 1, snap); }
            for (auto& x : ch) { x.os.flush(); x.low.flush(); x.tone.flush(); x.dc = tiny (x.dc); x.wetX.flush(); for (auto* f : { x.dryAp, x.lowAp }) { f[0].flush(); f[1].flush(); } } pk *= 0.985f;
        }
        void run (const Ctx&, float* const* x, int nch, int n) override
        {
            const int m = n << stages; const float r = 1.0f / (float) (1 << stages); const float q = crushSteps (aDb); const double kd = poleK (6.0, sr * (1 << stages));
            double ei = 0, eo = 0;
            for (int c = 0; c < nch; ++c)
            {
                if (c == 3) continue;
                Ch& s = ch[c]; float u[kBlock * 8], lo[kBlock * 8], y[kBlock * 8], t[kBlock * 8];
                if (c == 0) for (int i = 0; i < n; ++i) { wa[(ww + i) & 255] = x[0][i]; pk = std::max (pk, std::abs (x[0][i])); }
                s.os.up (od, stages, x[c], u, n);
                if (lowOn.v > 0 || lowOn.t > 0) for (int i = 0; i < m; ++i) { lo[i] = (float) s.low.lp (cLow, u[i]) * (lowOn.v + lowOn.d * r * (float) (i + 1)); y[i] = u[i] - lo[i]; } else { std::fill (lo, lo + m, 0.0f); std::copy (u, u + m, y); }
                const float shapes = banded ? 3.0f : 1.0f;
                if (banded)      // the three bands add up with their phase turned at both splits: the dry side and the kept lows are turned the same way
                {
                    auto turn = [this, m] (Svf* f, float* p) { for (int i = 0; i < m; ++i) { const double a = p[i] - 2 * f[0].bp (cX1, p[i]); p[i] = (float) (a - 2 * f[1].bp (cX2, a)); } };
                    turn (s.dryAp, u); turn (s.lowAp, lo);
                }
                if (! banded) bendBlock (type, t, y, m, gDb.v + gDb.d * r, gDb.d * r, bias.v + bias.d * r, bias.d * r, q);
                else
                {
                    float band[3][kBlock * 8], one[kBlock * 8]; split3 (s.wetX, cX1, cX2, y, band[0], band[1], band[2], m); std::fill (t, t + m, 0.0f);
                    for (int b = 0; b < 3; ++b)
                    {
                        const float g0 = gDb.v * bandG[b].v, g1 = (gDb.v + gDb.d * (float) n) * (bandG[b].v + bandG[b].d * (float) n), dg = (g1 - g0) / (float) m;
                        bendBlock (type, one, band[b], m, g0 + dg, dg, bias.v + bias.d * r, bias.d * r, crushSteps (aDb + bandDb[b])); for (int i = 0; i < m; ++i) t[i] += one[i];
                    }
                }
                double dc = s.dc; { float z = rest.v; const float zd = rest.d * r; for (int i = 0; i < m; ++i) { z += zd; t[i] -= z * shapes; } } float cv = comp.v; const float cd = comp.d * r; for (int i = 0; i < m; ++i) { dc += (t[i] - dc) * kd; cv += cd; const float w = (float) (t[i] - dc); ei += (double) y[i] * y[i]; eo += (double) w * w; t[i] = w * cv + lo[i]; } s.dc = dc;
                if (toneOn.v > 0 || toneOn.t > 0) for (int i = 0; i < m; ++i) t[i] += ((float) s.tone.lp (cTone, t[i]) - t[i]) * (toneOn.v + toneOn.d * r * (float) (i + 1));
                float mv = mix.v, ov = out.v; const float md = mix.d * r, odv = out.d * r; for (int i = 0; i < m; ++i) { mv += md; ov += odv; t[i] = u[i] + (t[i] * ov - u[i]) * mv; }
                s.os.down (od, stages, t, x[c], n);
                if (c == 0) for (int i = 0; i < n; ++i) wb[(ww + i) & 255] = x[0][i];
            }
            if (match && ei > 1.0e-9 * m && eo > 0)      // silence says nothing: the correction stays
            {
                const bool fresh = inE < 0.01 * ei; const double keep = std::exp (-(double) n / (0.2 * sr)); inE = inE * keep + ei; outE = outE * keep + eo;
                const float off = (float) std::sqrt (inE / outE) / cT, want = off > kMatchSlack ? off / kMatchSlack : off < 1 / kMatchSlack ? off * kMatchSlack : 1.0f;
                trim = fresh ? want : want == 1 && std::abs (trim - 1) < 0.002f ? 1.0f : trim + (want - trim) * (float) (1 - std::exp (-(double) n / (0.05 * sr)));
            }
            else { const double keep = std::exp (-(double) n / (0.2 * sr)); inE *= keep; outE *= keep; if (inE < 1.0e-20) inE = outE = 0; }
            ww = (ww + n) & 255; for (auto& g : bandG) g.skip (n); for (Glide* g : { &gDb, &bias, &low, &tone, &mix, &comp, &out, &lowOn, &toneOn, &rest }) g->skip (n);
        }
        void view (float* a, float* b, float& pos) const override { for (int i = 0; i < 256; ++i) { a[i] = wa[(ww + i) & 255]; b[i] = wb[(ww + i) & 255]; } pos = std::min (1.0f, pk); }
    };
} }
