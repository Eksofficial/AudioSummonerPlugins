#pragma once
// EQ (after Chisel, widened): eight bands of any type, each on left and right, the middle or the sides. The filters are fitted to the analogue curve
// at 0 Hz, where the numerator has its own resonance, and at the top of the range, so they do not cramp near 20 kHz.
#include "FxCore.h"
namespace cnc { namespace fx
{
    enum { tLowCut, tLowShelf, tBell, tNotch, tHighShelf, tHighCut };
    struct Bq { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };
    inline void bqPoles (double w, double q, Bq& c) { w = std::min (w, kPi * 0.98); const double z = 0.5 / q; c.a2 = std::exp (-2.0 * z * w); c.a1 = z <= 1.0 ? -2.0 * std::exp (-z * w) * std::cos (std::sqrt (1.0 - z * z) * w) : -2.0 * std::exp (-z * w) * std::cosh (std::sqrt (z * z - 1.0) * w); }
    inline double bqDen (const Bq& c, double w) { const double p1 = std::sin (w * 0.5) * std::sin (w * 0.5), p0 = 1.0 - p1, A0 = (1 + c.a1 + c.a2) * (1 + c.a1 + c.a2), A1 = (1 - c.a1 + c.a2) * (1 - c.a1 + c.a2), A2 = -4.0 * c.a2; return A0 * p0 + A1 * p1 + A2 * 4.0 * p0 * p1; }
    inline double bqNum (const Bq& c, double w) { const double p1 = std::sin (w * 0.5) * std::sin (w * 0.5), p0 = 1.0 - p1; return (c.b0 + c.b1 + c.b2) * (c.b0 + c.b1 + c.b2) * p0 + (c.b0 - c.b1 + c.b2) * (c.b0 - c.b1 + c.b2) * p1 - 16.0 * c.b0 * c.b2 * p0 * p1; }
    // numerator so that |H|^2 is h0 at 0 Hz, hn at the top, hm at w
    inline void bqFit (Bq& c, double w, double h0, double hm, double hn)
    {
        w = std::min (w, kPi * 0.93); const double p1 = std::sin (w * 0.5) * std::sin (w * 0.5), p0 = 1.0 - p1;
        const double B0 = h0 * (1 + c.a1 + c.a2) * (1 + c.a1 + c.a2), B1 = hn * (1 - c.a1 + c.a2) * (1 - c.a1 + c.a2), B2 = (hm * bqDen (c, w) - B0 * p0 - B1 * p1) / (4.0 * p0 * p1);
        const double r0 = std::sqrt (B0), r1 = std::sqrt (B1), W = 0.5 * (r0 + r1); c.b0 = 0.5 * (W + std::sqrt (std::max (0.0, W * W + B2))); c.b1 = 0.5 * (r0 - r1); c.b2 = c.b0 > 1.0e-12 ? -B2 / (4.0 * c.b0) : 0.0;
    }
    // slope of a cut band from its gain dial: 6 to 48 dB an octave in eight steps, 24 in the middle
    inline int eqSlope (float gain) { return 6 * (1 + std::clamp ((int) std::ceil ((gain + 18.0f) / 36.0f * 7.0f - 0.5f), 0, 7)); }
    inline double sAt (const double* p, double x) { const double r = p[2] - p[0] * x * x, i = p[1] * x; return r * r + i * i; }       // |p0 s^2 + p1 s + p2|^2 at s = jx
    // the biquad nearest to an analogue one (num, den over f / f0): built from its poles, or upside down from its zeros, with the third point where it
    // does best; high up, where poles meet the top of the range, the poles are nudged too. Worst error up to 0.8 of the top is what counts.
    inline Bq bqBest (const double* num, const double* den, double wp, double qp, double wz, double qz, double w, bool turn)
    {
        Bq best; double least = 1.0e9; const double flr = turn ? 1.0e-5 : 0.05; double px[10], ph[10]; int np = 0; for (double x = 0.17; np < 10 && w * x < kPi * 0.8; x *= x > 0.4 && x < 2 ? 1.25 : 1.7) { px[np] = x; ph[np++] = sAt (num, x) / sAt (den, x) + flr; } if (! np) { px[0] = 0.1; ph[0] = sAt (num, 0.1) / sAt (den, 0.1) + flr; np = 1; }
        for (int up = 0; up < (turn ? 2 : 1); ++up)
        {
            const double *N = up ? den : num, *D = up ? num : den; const double P = up ? wz : wp, Q = up ? qz : qp, Z = up ? wp : wz; double mine = 1.0e9, f1 = 1, f2 = 1, spot = 1; const double top = kPi / w;
            auto attempt = [&] (double pf, double qf, double at)
            {
                Bq c; bqPoles (w * P * pf, Q * qf, c); if (! turn) { const double m = -2.0 * std::cos (w), k = (1 + c.a1 + c.a2) / (2 + m); c.b0 = c.b2 = k; c.b1 = m * k; } const double x = std::min (w * at, kPi * 0.93) / w; if (turn) bqFit (c, w * at, sAt (N, 0) / sAt (D, 0), sAt (N, x) / sAt (D, x), sAt (N, top) / sAt (D, top));
                double off = 1; for (int i = 0; i < np; ++i) { double n = bqNum (c, w * px[i]) / std::max (1.0e-30, bqDen (c, w * px[i])); if (up) n = 1.0 / std::max (n, 1.0e-30); n += flr; off = std::max (off, n > ph[i] ? n / ph[i] : ph[i] / n); }
                if (off < mine) { mine = off; f1 = pf; f2 = qf; spot = at; }
                if (off < least * 0.999) { least = off; if (up) { const double g = 1.0 / c.b0; best = { g, c.a1 * g, c.a2 * g, c.b1 * g, c.b2 * g }; } else best = c; }
            };
            attempt (1, 1, Z); if (turn && Z != 1) { attempt (1, 1, 1); attempt (1, 1, 1 / Z); }
            if (w > 0.6 && least > 1.04) for (int go = 0; go < 6; ++go) { static const double steps[6] = { 1.3, 1.25, 1.14, 1.08, 1.04, 1.02 }; const double st = steps[go]; const double a = f1, b = f2, t = spot; attempt (a * st, b, t); attempt (a / st, b, t); attempt (f1, b * st, t); attempt (f1, b / st, t); if (turn) { attempt (f1, f2, t * st); attempt (f1, f2, t / st); } }
        }
        return best;
    }
    struct EqShape { Bq s[4]; int n = 1; };
    // one band's filters. gain in dB (after Scale); Q 1 on shelves and cuts is the flat (Butterworth) shape
    inline EqShape eqDesign (int type, double hz, double gain, double q, int slope, double sr)
    {
        EqShape e; const double w = 2.0 * kPi * std::min (hz, sr * 0.49) / sr; q = std::max (q, 0.05);
        const double A = std::pow (10.0, gain / 40.0), r = std::sqrt (A), Q = q * 0.70710678;
        if (type == tBell) { const double n[3] = { 1, A / q, 1 }, d[3] = { 1, 1 / (A * q), 1 }; if (gain != 0) e.s[0] = bqBest (n, d, 1, q * A, 1, q / A, w, true); }
        else if (type == tNotch) { const double n[3] = { 1, 0, 1 }, d[3] = { 1, 1 / q, 1 }; e.s[0] = bqBest (n, d, 1, q, 1, 1, w, false); }
        else if (type == tLowShelf) { const double n[3] = { A, A * r / Q, A * A }, d[3] = { A, r / Q, 1 }; if (gain != 0) e.s[0] = bqBest (n, d, 1 / r, Q, r, Q, w, true); }
        else if (type == tHighShelf) { const double n[3] = { A * A, A * r / Q, A }, d[3] = { 1, r / Q, A }; if (gain != 0) e.s[0] = bqBest (n, d, r, Q, 1 / r, Q, w, true); }
        else
        {
            const int order = slope / 6; e.n = (order + 1) / 2; int k = 0; const double p1 = std::sin (w * 0.5) * std::sin (w * 0.5), p0 = 1.0 - p1;
            if (order & 1) { Bq& c = e.s[k++]; c.a1 = -std::exp (-w); const double D = bqDen (c, w) * 0.5; if (type == tLowCut) { c.b0 = std::sqrt (D / (4.0 * p1)); c.b1 = -c.b0; } else { const double r0 = 1 + c.a1, B1 = std::max (0.0, (D - r0 * r0 * p0) / p1); c.b0 = 0.5 * (r0 + std::sqrt (B1)); c.b1 = r0 - c.b0; } }
            for (int i = 0; i < order / 2; ++i)
            {
                Bq& c = e.s[k++]; double Q = 0.5 / std::cos (kPi * ((order & 1) ? (i + 1.0) / order : (i + 0.5) / order)); if (i == order / 2 - 1) Q *= q; bqPoles (w, Q, c); const double R = bqDen (c, w) * Q * Q;
                if (type == tLowCut) { const double wl = w * 0.3, pl = std::sin (wl * 0.5) * std::sin (wl * 0.5), x = 0.3, h2 = x * x * x * x / ((1 - x * x) * (1 - x * x) + x * x / (Q * Q)); c.b0 = std::sqrt (std::sqrt (R) / (4.0 * p1) * std::sqrt (h2 * bqDen (c, wl)) / (4.0 * pl)); c.b1 = -2 * c.b0; c.b2 = c.b0; }
                else { const double r0 = 1 + c.a1 + c.a2, B1 = std::max (0.0, (R - r0 * r0 * p0) / p1); c.b0 = 0.5 * (r0 + std::sqrt (B1)); c.b1 = r0 - c.b0; c.b2 = 0; }
            }
        }
        return e;
    }
    inline double eqDb (const EqShape& e, double hz, double sr) { const double w = 2.0 * kPi * std::min (hz, sr * 0.5) / sr, c1 = std::cos (w), s1 = std::sin (w), c2 = std::cos (2 * w), s2 = std::sin (2 * w); double d = 0; for (int i = 0; i < e.n; ++i) { const Bq& b = e.s[i]; const double nr = b.b0 + b.b1 * c1 + b.b2 * c2, ni = b.b1 * s1 + b.b2 * s2, dr = 1 + b.a1 * c1 + b.a2 * c2, di = b.a1 * s1 + b.a2 * s2; d += 10.0 * std::log10 (std::max (1.0e-20, (nr * nr + ni * ni) / (dr * dr + di * di))); } return d; }

    struct Eq : Module
    {
        double sr = 48000; Glide out, solo; int soloBand = 0; Spectrum spec;
        struct Bank { EqShape c, d; int type = tBell, chan = 0; double z[8][4][2] = {}; bool moving = false; int at = 0; void clear() { std::memset (z, 0, sizeof z); } };
        struct Band { Bank now, old; float f = 1000, g = 0, q = 1; int slope = 24, fade = 0, flat = 0; bool on = false;
                      float env = 0, range = 0; SvfC cDet; Svf det; } band[8];      // range: how far the band moves when its own part of the sound is loud (0 = still)
        float kUp = 0, kDn = 0;
        Bank sb;                                     // Hear band alone
        void prepare (double s, std::uint32_t) override { sr = s; spec.prepare (s); kUp = (float) timeK (0.005, s); kDn = (float) timeK (0.12, s); reset(); }
        void reset() override { for (auto& b : band) { b.now.clear(); b.old.clear(); b.fade = 0; b.flat = 0; b.on = false; b.env = 0; b.range = 0; b.det.clear(); } sb.clear(); soloBand = 0; solo = {}; out = {}; spec.reset(); }
        bool lfe() const override { return true; }
        int hold() const override { return (int) (0.3 * sr); }
        static constexpr int kSwap = 20;                                    // grid steps of a type change: about 13 ms at 48 kHz
        void tick (const Ctx& c, bool snap) override
        {
            const float scale = c.p (xEq, 24) * 0.01f; out.aim (dbToGain (c.p (xEq, 25)), c.k10, snap);
            for (int b = 0; b < 8; ++b)
            {
                Band& B = band[b]; const float f = c.p (xEq, b * 3), raw = c.p (xEq, b * 3 + 1), q = c.p (xEq, b * 3 + 2);
                const int type = std::clamp ((int) (c.raw (sEqType + b) + 0.5f), 0, 5), chan = std::clamp ((int) (c.raw (sEqType + 8 + b) + 0.5f), 0, 2);
                const bool cut = type == tLowCut || type == tHighCut, gains = type != tNotch && ! cut; float g = gains ? std::clamp (raw * scale, -36.0f, 36.0f) : 0.0f; const int slope = cut ? eqSlope (raw) : 24;
                const bool other = type != B.now.type || chan != B.now.chan || slope != B.slope;
                // a moving band: Range comes in over the 12 dB above the threshold, going by what its own filter hears
                B.range = gains ? c.m (xEq, b) * scale : 0.0f;
                if (B.range != 0)
                {
                    B.cDet.set (sr, f, type == tBell ? std::max (0.7f, q) : 0.70710678f); B.det.flush(); B.env = tiny (B.env);
                    const float over = std::clamp ((gainToDb (B.env) - c.m (xEq, 8 + b)) / 12.0f, 0.0f, 1.0f); g = std::round (std::clamp (g + B.range * over, -36.0f, 36.0f) * 4.0f) * 0.25f;
                }
                else B.env = 0;
                if (snap || ! B.on) { B.on = true; B.now.type = type; B.now.chan = chan; B.slope = slope; B.f = f; B.g = g; B.q = q; B.fade = 0; B.now.clear(); B.now.c = eqDesign (type, f, g, q, slope, sr); B.now.moving = false; B.flat = gains && g == 0 ? 1000000 : 0; }
                else if (other && B.fade == 0) { B.old = B.now; if (B.old.moving) { B.old.c = B.old.d; B.old.moving = false; } B.now.type = type; B.now.chan = chan; B.slope = slope; B.f = f; B.g = g; B.q = q; B.now.clear(); B.now.c = eqDesign (type, f, g, q, slope, sr); B.now.moving = false; B.fade = kSwap; }
                else
                {
                    if (B.fade > 0) --B.fade;
                    if (B.now.moving) { B.now.c = B.now.d; B.now.moving = false; }
                    if (! other && (f != B.f || g != B.g || q != B.q))
                    {
                        const float k = c.k10 * 0.6f; auto go = [k] (float& v, float t, bool ratio) { v = ratio ? v * std::pow (t / v, k) : v + (t - v) * k; if (std::abs (v - t) < 1.0e-4f * (ratio ? t : 1.0f)) v = t; };
                        go (B.f, f, true); go (B.g, g, false); go (B.q, q, true); B.now.d = eqDesign (B.now.type, B.f, B.g, B.q, B.slope, sr); B.now.moving = true;
                    }
                }
                const bool isFlat = gains && g == 0 && B.range == 0 && B.g == 0 && ! B.now.moving && B.fade == 0; B.flat = isFlat ? std::min (B.flat + 1, 1000000) : 0;
                if (B.flat * kBlock > 0.2 * sr) B.now.clear(); else for (auto& a : B.now.z) for (auto& s : a) for (auto& v : s) v = tiny (v);
            }
            const int want = c.opt (xEq, 1, 8); if (want && want != soloBand && solo.v < 0.001f) { soloBand = want; sb.clear(); }
            solo.aim (want && want == soloBand ? 1.0f : 0.0f, c.k10, snap); if (! want && solo.v < 1.0e-4f && solo.t < 1.0e-4f) soloBand = 0;
            if (soloBand)
            {
                const int b = soloBand - 1; const Band& B = band[b]; const int t = B.now.type; sb.chan = B.now.chan; sb.c.n = 2;
                if (t == tBell || t == tNotch) { sb.c.n = 1; const double w = 2 * kPi * std::min ((double) B.f, sr * 0.47) / sr, al = std::sin (w) / (2 * std::max (0.3f, B.q)); Bq q; q.b0 = al / (1 + al); q.b2 = -q.b0; q.a1 = -2 * std::cos (w) / (1 + al); q.a2 = (1 - al) / (1 + al); sb.c.s[0] = q; }
                else sb.c = eqDesign (t == tLowCut || t == tLowShelf ? tHighCut : tLowCut, B.f, 0, 1, 24, sr);
            }
            spec.tick();
        }
        static void filter (Bank& k, int c, float* x, int n)
        {
            for (int s = 0; s < k.c.n; ++s)
            {
                Bq q = k.c.s[s]; double z1 = k.z[c][s][0], z2 = k.z[c][s][1];
                if (! k.moving) for (int i = 0; i < n; ++i) { const double in = x[i], y = q.b0 * in + z1; z1 = q.b1 * in - q.a1 * y + z2; z2 = q.b2 * in - q.a2 * y; x[i] = (float) y; }
                else
                {
                    const Bq& t = k.d.s[s]; const double r = 1.0 / kBlock; Bq o = k.c.s[s]; const Bq e { (t.b0 - o.b0) * r, (t.b1 - o.b1) * r, (t.b2 - o.b2) * r, (t.a1 - o.a1) * r, (t.a2 - o.a2) * r }; const int p = k.at;
                    for (int i = 0; i < n; ++i) { const double u = p + i + 1; const double in = x[i], a1 = q.a1 + e.a1 * u, a2 = q.a2 + e.a2 * u, y = (q.b0 + e.b0 * u) * in + z1; z1 = (q.b1 + e.b1 * u) * in - a1 * y + z2; z2 = (q.b2 + e.b2 * u) * in - a2 * y; x[i] = (float) y; }
                }
                k.z[c][s][0] = z1; k.z[c][s][1] = z2;
            }
        }
        static void bankRun (Bank& k, float* const* x, int nch, int n)
        {
            if (k.chan == 0) { for (int c = 0; c < nch; ++c) filter (k, c, x[c], n); return; }
            Unit u[4]; const int nu = units (nch, u);
            for (int j = 0; j < nu; ++j)
            {
                if (u[j].r < 0) { if (k.chan == 1) filter (k, u[j].l, x[u[j].l], n); continue; }
                float *l = x[u[j].l], *r = x[u[j].r], t[kBlock], d[kBlock]; const float s = k.chan == 1 ? 1.0f : -1.0f;
                for (int i = 0; i < n; ++i) t[i] = d[i] = 0.5f * (l[i] + s * r[i]);
                filter (k, u[j].l, t, n); for (int i = 0; i < n; ++i) { const float e = t[i] - d[i]; l[i] += e; r[i] += s * e; }
            }
        }
        void run (const Ctx& c, float* const* x, int nch, int n) override
        {
            float before[kBlock]; for (int i = 0; i < n; ++i) before[i] = 0.5f * (x[0][i] + x[1][i]);
            float dry[8][kBlock]; if (soloBand) for (int k = 0; k < nch; ++k) std::copy (x[k], x[k] + n, dry[k]);
            for (auto& B : band)      // the moving bands listen to the sound as it came in
            {
                if (B.range == 0) continue;
                const int t = B.now.type; const float sign = B.now.chan == 2 ? -1.0f : 1.0f;
                for (int i = 0; i < n; ++i)
                {
                    const float in = 0.5f * (x[0][i] + sign * x[1][i]); const float a = std::abs ((float) (t == tBell ? B.det.bp (B.cDet, in) : t == tLowShelf ? B.det.lp (B.cDet, in) : B.det.hp (B.cDet, in)));
                    B.env += (a - B.env) * (a > B.env ? kUp : kDn);
                }
            }
            for (auto& B : band)
            {
                if (B.flat * kBlock > 0.2 * sr) continue;
                B.now.at = c.at;
                if (B.fade > 0)
                {
                    float t[8][kBlock]; float* o[8]; for (int k = 0; k < nch; ++k) { o[k] = t[k]; std::copy (x[k], x[k] + n, t[k]); }
                    bankRun (B.old, o, nch, n); bankRun (B.now, x, nch, n);
                    for (int i = 0; i < n; ++i) { const float g = ((float) B.fade - (float) (c.at + i + 1) / (float) kBlock) / (float) kSwap; for (int k = 0; k < nch; ++k) x[k][i] += (t[k][i] - x[k][i]) * std::max (0.0f, g); }
                }
                else bankRun (B.now, x, nch, n);
            }
            if (soloBand)
            {
                float* o[8]; for (int k = 0; k < nch; ++k) o[k] = dry[k];
                if (sb.chan) { Unit u[4]; const int nu = units (nch, u); for (int j = 0; j < nu; ++j) { float* l = o[u[j].l]; if (u[j].r < 0) { if (sb.chan == 2) std::fill (l, l + n, 0.0f); continue; } float* r = o[u[j].r]; const float s = sb.chan == 1 ? 1.0f : -1.0f; for (int i = 0; i < n; ++i) { const float m = 0.5f * (l[i] + s * r[i]); l[i] = m; r[i] = s * m; } } }
                Bank& k = sb; for (int j = 0; j < nch; ++j) filter (k, j, o[j], n);
                float v = solo.v; for (int i = 0; i < n; ++i) { v += solo.d; for (int j = 0; j < nch; ++j) x[j][i] += (dry[j][i] - x[j][i]) * v; }
            }
            float v = out.v; for (int i = 0; i < n; ++i) { v += out.d; for (int k = 0; k < nch; ++k) x[k][i] *= v; }
            out.skip (n); solo.skip (n);
            for (int i = 0; i < n; ++i) spec.push (before[i], 0.5f * (x[0][i] + x[1][i]));
        }
        void view (float* a, float* b, float& pos) const override { std::copy (spec.a, spec.a + 256, a); std::copy (spec.b, spec.b + 256, b); pos = (float) soloBand; }
    };
} }
