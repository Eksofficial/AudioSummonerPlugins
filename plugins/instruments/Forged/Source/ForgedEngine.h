#pragma once

// Forged: the engine (no JUCE). Voices of the modelled objects mix into a dry bus and a reverb send; the master then
// adds the Texture (drive into a short, modulated two-line echo that shares one feedback loop, after the SOMA
// Lyra8-FX; parallel, so the dry stays clean), a surround FDN hall, the LFE, a three-band Smash, the glue compressor,
// drive, low cut, width and a true-peak look-ahead limiter. Renders 32-sample blocks into the 8 kit slots
// (L R C LFE Ls Rs Lsr Rsr). Every master control is smoothed (about 20 ms; the Hall's size and pre-delay and the
// Texture's time glide over 80 to 150 ms), so automation never steps.

#include <atomic>
#include "ForgedModels.h"

namespace fgd
{
    constexpr int kBlk = 32;
    constexpr int kMaxVoices = 40;   // voice slots: up to kLiveVoices sounding, the rest let stolen and choked voices fade out
    constexpr int kLiveVoices = 32;

    struct Master
    {
        double rv = 0.35, size = 0.65, pre = 0.2, smash = 0.35, glue = 0.4, drive = 0.04, width = 0.6, cut = 0.12, vol = 0.85;
        double tmix = 0.3, tdrive = 0.35, ttime = 0.35, tfb = 0.45, tmotion = 0.35, ttone = 0.55;   // Texture
        double grit = 1.0;    // trim on every layer's grit
        double lfe = 0.3;     // the kit's LFE send
    };

    // ---------------------------------------------------------------------------------------------------- hall
    struct Hall
    {
        double sr = 48000.0, base[8] {}, D[8] {}, gn[8] {}, lpz[8] {}, ph[8] {}, v[8] {}, o[8] {}, s = 1.0, dc = 0.5;
        std::vector<float> buf[8]; unsigned m = 0, w = 0;
        std::vector<float> pb[4]; unsigned pm = 0, pw = 0; double pre = 0.0, wob = 6.0;
        std::vector<float> apb[4][4]; int apn[4][4] {}, api[4][4] {};

        void prepare (double rate)
        {
            sr = rate; const double k = sr / 44100.0; wob = 6.0 * k;
            const double b0[8] = { 1031, 1327, 1523, 1789, 2039, 2311, 2609, 2903 };
            double mx = 0; for (int i = 0; i < 8; ++i) { base[i] = b0[i] * k * 1.5; mx = std::max (mx, base[i]); }
            unsigned N = 1; while (N < mx * 1.3 + 64) N <<= 1; m = N - 1;
            for (int i = 0; i < 8; ++i) { buf[i].assign (N, 0.0f); ph[i] = i * 0.77; lpz[i] = v[i] = o[i] = 0; }
            unsigned P = 1; while (P < sr * 0.32) P <<= 1; pm = P - 1;
            for (int c = 0; c < 4; ++c) pb[c].assign (P, 0.0f);
            const int an[4] = { 142, 107, 379, 277 };
            for (int c = 0; c < 4; ++c) for (int j = 0; j < 4; ++j) { apn[c][j] = std::max (2, (int) std::lround ((an[j] + c * 13) * k)); apb[c][j].assign ((size_t) apn[c][j], 0.0f); api[c][j] = 0; }
            w = pw = 0; set (0.65, 0.2);
        }
        void clear()
        {
            for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f);
            for (auto& b : pb) std::fill (b.begin(), b.end(), 0.0f);
            for (auto& r : apb) for (auto& b : r) std::fill (b.begin(), b.end(), 0.0f);
            for (int i = 0; i < 8; ++i) { lpz[i] = v[i] = o[i] = 0; ph[i] = i * 0.77; }
            for (auto& r : api) for (auto& i : r) i = 0;
            w = pw = 0;
        }
        void set (double size, double preAmt)
        {
            s = 0.55 + size * 0.65; const double T = 1.2 + size * 7.5;
            for (int i = 0; i < 8; ++i) gn[i] = std::pow (10.0, -3.0 * base[i] * s / (T * sr));
            dc = 0.55 - size * 0.25; pre = clampv (preAmt, 0.0, 1.0) * 0.25 * sr;
        }
        void blk() { for (int i = 0; i < 8; ++i) { ph[i] += kTau * (0.11 + i * 0.023) * kCR / sr; D[i] = base[i] * s + wob * std::sin (ph[i]); } }
        inline double ap (int c, int j, double x)
        {
            float* b = apb[c][j].data(); int& i = api[c][j]; const double d = b[i], y = d - 0.6 * x; b[i] = (float) (x + 0.6 * y);
            if (++i >= apn[c][j]) i = 0;
            return y;
        }
        void run (double x0, double x1, double x2, double x3)
        {
            pb[0][pw] = (float) x0; pb[1][pw] = (float) x1; pb[2][pw] = (float) x2; pb[3][pw] = (float) x3;
            // the pre-delay is read between samples, so it glides when it moves
            const double pp = (double) pw + (double) (pm + 1) - pre; const double pfl = std::floor (pp), pf = pp - pfl;
            const unsigned p0 = (unsigned) (long long) pfl & pm, p1 = (p0 + 1) & pm;
            pw = (pw + 1) & pm;
            double X[4];
            for (int c = 0; c < 4; ++c) { double x = pb[c][p0] + ((double) pb[c][p1] - pb[c][p0]) * pf; x = ap (c, 0, x); x = ap (c, 1, x); x = ap (c, 2, x); X[c] = ap (c, 3, x); }
            for (int i = 0; i < 8; ++i)
            {
                const double p = (double) w - D[i], fl = std::floor (p), f = p - fl; const unsigned j = (unsigned) (long long) fl;
                const float* b = buf[i].data(); const double a = b[j & m], y = a + ((double) b[(j + 1) & m] - a) * f;
                lpz[i] += (1.0 - dc) * (y - lpz[i]); v[i] = lpz[i] * gn[i]; o[i] = v[i];
            }
            const double a0 = v[0] + v[1], a1 = v[0] - v[1], a2 = v[2] + v[3], a3 = v[2] - v[3], a4 = v[4] + v[5], a5 = v[4] - v[5], a6 = v[6] + v[7], a7 = v[6] - v[7];
            const double b0 = a0 + a2, b1 = a1 + a3, b2 = a0 - a2, b3 = a1 - a3, b4 = a4 + a6, b5 = a5 + a7, b6 = a4 - a6, b7 = a5 - a7;
            v[0] = b0 + b4; v[1] = b1 + b5; v[2] = b2 + b6; v[3] = b3 + b7; v[4] = b0 - b4; v[5] = b1 - b5; v[6] = b2 - b6; v[7] = b3 - b7;
            const unsigned wi = w & m;
            for (int i = 0; i < 8; ++i) buf[i][wi] = (float) (v[i] * 0.35355339 + X[i & 3] * ((i & 4) ? -0.5 : 0.5));
            ++w;
        }
    };

    // ---------------------------------------------------------------------------------------------------- texture
    // per channel: high pass, drive, two diffusers, then two short delays (ratio 1.47) sharing one feedback loop
    // through a low pass and a soft clip, their times moved by a slow wobble and by the loop's own output (the
    // Lyra-style self-modulation that roughens it as Feedback rises); the partner channel bleeds into the loop
    struct Texture
    {
        double sr = 48000.0;
        struct Ch { std::vector<float> d; unsigned m = 0, w = 0; std::vector<float> a1, a2; int n1 = 2, n2 = 2, i1 = 0, i2 = 0; Biq hp; OnePole lp, dc; double fb = 0, out = 0, ph = 0, sm = 0; };
        Ch ch[kMaxCh];
        double T = 0.02, depth = 0.0, self = 0.0, fbg = 0.4, drv = 1.0, dn = 1.0, mix = 0.3, wetG = 1.0;

        void prepare (double rate)
        {
            sr = rate; unsigned N = 1; while (N < 0.2 * sr) N <<= 1;
            for (int c = 0; c < kMaxCh; ++c)
            {
                Ch& h = ch[c]; h.d.assign (N, 0.0f); h.m = N - 1; h.w = 0;
                h.n1 = std::max (2, (int) std::lround ((0.0031 + c * 0.00017) * sr)); h.n2 = std::max (2, (int) std::lround ((0.0077 + c * 0.00023) * sr));
                h.a1.assign ((size_t) h.n1, 0.0f); h.a2.assign ((size_t) h.n2, 0.0f); h.i1 = h.i2 = 0;
                h.hp.hp (sr, 120.0, 0.7); h.dc.setHz (sr, 18.0); h.fb = h.out = h.sm = 0; h.ph = c * 1.37;
            }
        }
        void clear() { for (auto& h : ch) { std::fill (h.d.begin(), h.d.end(), 0.0f); std::fill (h.a1.begin(), h.a1.end(), 0.0f); std::fill (h.a2.begin(), h.a2.end(), 0.0f); h.hp.clear(); h.lp.y = h.dc.y = 0; h.fb = h.out = h.sm = 0; h.w = 0; h.i1 = h.i2 = 0; } for (int c = 0; c < kMaxCh; ++c) ch[c].ph = c * 1.37; }
        void set (const Master& p)
        {
            T = 0.007 * std::pow (90.0 / 7.0, clampv (p.ttime, 0.0, 1.0));                  // 7 to 90 ms
            depth = p.tmotion * 0.22; self = p.tmotion * 0.35 + p.tfb * 0.15;
            fbg = clampv (p.tfb, 0.0, 1.0) * 0.93;
            drv = 1.0 + p.tdrive * p.tdrive * 18.0; dn = std::tanh (drv);
            mix = p.tmix; wetG = 1.1 / (1.0 + p.tdrive * 0.6) * (1.0 - fbg * 0.45);
            const double lpHz = 900.0 * std::pow (14.0, clampv (p.ttone, 0.0, 1.0));       // 900 Hz to 12.6 kHz
            for (auto& h : ch) h.lp.setHz (sr, lpHz);
        }
        static inline double apRun (std::vector<float>& b, int& i, int n, double x, double g)
        {
            const double d = b[(size_t) i], y = d - g * x; b[(size_t) i] = (float) (x + g * y); if (++i >= n) i = 0; return y;
        }
        inline double read (const Ch& h, double dl) const
        {
            const double p = (double) h.w - dl, fl = std::floor (p), f = p - fl; const unsigned j = (unsigned) (long long) fl;
            const double a = h.d[j & h.m]; return a + ((double) h.d[(j + 1) & h.m] - a) * f;
        }
        // one frame; fr holds nc channels; the wet is added in place; partner[c] names the loop partner (or itself)
        void run (double* fr, int nc, int lfe, const int* partner)
        {
            if (mix < 0.002) return;
            double wet[kMaxCh] {};
            for (int c = 0; c < nc; ++c)
            {
                if (c == lfe) continue;
                Ch& h = ch[c];
                double x = h.hp.run (fr[c]);
                x = std::tanh (x * drv) / dn;
                x = apRun (h.a1, h.i1, h.n1, x, 0.55); x = apRun (h.a2, h.i2, h.n2, x, 0.5);
                h.ph += kTau * (0.31 + c * 0.047) / sr; if (h.ph > kTau) h.ph -= kTau;
                h.sm += 0.002 * (h.out - h.sm);
                const double mod = 1.0 + depth * std::sin (h.ph) + self * clampv (h.sm * 4.0, -1.0, 1.0);
                const double d1 = clampv (T * mod * sr, 2.0, 0.18 * sr), d2 = clampv (T * 1.47 * (2.0 - mod) * sr, 2.0, 0.18 * sr);
                const double y1 = read (h, d1), y2 = read (h, d2);
                h.out = (y1 + y2) * 0.5; wet[c] = h.out;
                const Ch& q = ch[partner[c]];
                const double loop = h.lp.lp (h.out * 0.8 + q.out * 0.2);
                h.fb = h.dc.hp (std::tanh (loop * fbg * 1.2) / 1.2);
                h.d[h.w & h.m] = (float) (x + h.fb); ++h.w;
            }
            for (int c = 0; c < nc; ++c) if (c != lfe) fr[c] += wet[c] * mix * wetG;
        }
    };

    // ---------------------------------------------------------------------------------------------------- smash
    struct Smash   // three-band upward and downward compressor, linked across the channels
    {
        SVF lo[kMaxCh], hi[kMaxCh]; double env[3] {}, g[3] { 1, 1, 1 }, tg[3] { 1, 1, 1 }, at = 0, rl = 0, gs = 0;
        void prepare (double sr)
        {
            for (int c = 0; c < kMaxCh; ++c) { lo[c].set (sr, 160.0, 0.7); hi[c].set (sr, 2600.0, 0.7); lo[c].clear(); hi[c].clear(); }
            at = 1.0 - std::exp (-1.0 / (0.002 * sr)); rl = 1.0 - std::exp (-1.0 / (0.09 * sr)); gs = 1.0 - std::exp (-1.0 / (0.004 * sr));
            for (int k = 0; k < 3; ++k) { env[k] = 0; g[k] = tg[k] = 1; }
        }
        void upd (double amt)
        {
            for (int k = 0; k < 3; ++k)
            {
                const double lv = 20.0 * std::log10 (env[k] + 1e-9), gate = clampv ((lv + 62.0) / 12.0, 0.0, 1.0);
                const double d = clampv ((-16.0 - lv) * 0.65, -18.0, 14.0) * amt * (lv < -16.0 ? gate : 1.0); tg[k] = std::pow (10.0, d / 20.0);
            }
        }
        void run (double* fr, int nc, int lfe)
        {
            double b[3] {};
            for (int c = 0; c < nc; ++c)
            {
                if (c == lfe) continue;
                const double x = fr[c], l = lo[c].lp (x), h = hi[c].hp (x), md = x - l - h;
                fr[c] = l * g[0] + md * g[1] + h * g[2];
                b[0] = std::max (b[0], std::abs (l)); b[1] = std::max (b[1], std::abs (md)); b[2] = std::max (b[2], std::abs (h));
            }
            for (int k = 0; k < 3; ++k) { env[k] += (b[k] > env[k] ? at : rl) * (b[k] - env[k]); g[k] += (tg[k] - g[k]) * gs; }
        }
    };

    // ---------------------------------------------------------------------------------------------------- limiter
    // A true-peak look-ahead limiter. The peak between samples is estimated with a 4x windowed-sinc interpolator (32 taps a
    // phase). Each sample's limit is thr over the largest true peak within kH samples either side of it, so every sample that
    // the interpolation of a peak reaches is turned down for that peak too. The gain is the running minimum of that over the
    // look-ahead (D samples), released slowly, then averaged over D samples: an average of values that are each at most the
    // limit at a given sample is itself under it there, so the gain is fully down by the time a peak comes out, with no
    // overshoot and no clipper after it (a guard at -0.5 dBFS is never reached). Latency: D + 2 kH samples.
    struct TPLimiter
    {
        static constexpr int kH = 16, kPh = 4, kTpN = 2 * kH + 2;
        double h[kPh - 1][2 * kH] {};   // the three in-between phases (0.25, 0.5, 0.75)
        int D = 72, L = 128, w = 0;      // look-ahead and history length (power of two)
        std::vector<float> hist[kMaxCh];
        double tpr[kTpN] {}; int tpi = 0;  // the last 2 kH + 2 true peaks
        std::vector<double> qv; std::vector<long> qi; int qh = 0, qt = 0, qn = 0;   // the sliding minimum (a monotonic queue)
        std::vector<double> box; int bi = 0; double bsum = 0.0;
        double R = 1.0, relC = 0.0, thr = 0.891, g = 1.0; long n = 0;

        void prepare (double sr, double lookMs = 1.5, double thrDb = -1.0)
        {
            D = std::max (2, (int) std::lround (sr * lookMs * 0.001));
            L = 1; while (L < D + 4 * kH + 8) L <<= 1;
            for (auto& x : hist) x.assign ((size_t) L, 0.0f);
            qn = D + 4; qv.assign ((size_t) qn, 1.0); qi.assign ((size_t) qn, 0);
            box.assign ((size_t) D, 1.0);
            for (int ph = 1; ph < kPh; ++ph)
                for (int j = 0; j < 2 * kH; ++j)
                {
                    const double t = (double) (j - kH + 1) - (double) ph / kPh;      // tap j sits at sample m - kH + 1 + j; the point at m + ph/4
                    const double sinc = std::abs (t) < 1e-12 ? 1.0 : std::sin (kPi * t) / (kPi * t);
                    const double win = 0.5 + 0.5 * std::cos (kPi * t / (kH + 0.5));   // Hann over the span
                    h[ph - 1][j] = sinc * win;
                }
            for (int ph = 0; ph < kPh - 1; ++ph) { double s = 0; for (int j = 0; j < 2 * kH; ++j) s += h[ph][j]; for (int j = 0; j < 2 * kH; ++j) h[ph][j] /= s; }
            relC = 1.0 - std::exp (-1.0 / (0.1 * sr));
            thr = std::pow (10.0, thrDb / 20.0);
            clear();
        }
        void clear()
        {
            for (auto& x : hist) std::fill (x.begin(), x.end(), 0.0f);
            std::fill (box.begin(), box.end(), 1.0); bsum = (double) D; bi = 0;
            for (auto& v : tpr) v = 0.0;
            tpi = 0; qh = qt = 0; R = 1.0; g = 1.0; w = 0; n = 0;
        }
        int latency() const { return D + 2 * kH; }
        // x: nc input channels at this sample; writes the delayed, limited output into y (nc channels); returns the gain
        double run (const double* x, double* y, int nc)
        {
            const int m = L - 1;
            for (int c = 0; c < nc; ++c) hist[c][(size_t) (w & m)] = (float) x[c];
            // the true peak of sample t = w - kH and the stretch to t + 1 (taps t - kH + 1 .. t + kH)
            const int t = w - kH;
            double tp = 0.0;
            for (int c = 0; c < nc; ++c)
            {
                const float* hb = hist[c].data();
                double mx = std::abs ((double) hb[t & m]);
                for (int ph = 0; ph < kPh - 1; ++ph)
                {
                    double a = 0.0; const double* hh = h[ph];
                    for (int j = 0; j < 2 * kH; ++j) a += hh[j] * hb[(t - kH + 1 + j) & m];
                    mx = std::max (mx, std::abs (a));
                }
                tp = std::max (tp, mx);
            }
            if (! std::isfinite (tp)) tp = 1.0e9;
            tpr[tpi] = tp; tpi = tpi + 1 >= kTpN ? 0 : tpi + 1;
            // the limit of sample u = t - kH: the largest true peak from u - kH - 1 to u + kH
            double near = 0.0; for (double v : tpr) near = std::max (near, v);
            const double req = std::min (1.0, thr / std::max (1e-9, near));
            // sliding minimum of req over the last D + 1 values
            while (qt != qh && qv[(size_t) ((qt - 1 + qn) % qn)] >= req) qt = (qt - 1 + qn) % qn;
            qv[(size_t) qt] = req; qi[(size_t) qt] = n; qt = (qt + 1) % qn;
            while (qi[(size_t) qh] <= n - (D + 1)) qh = (qh + 1) % qn;
            const double M = qv[(size_t) qh];
            // release, then the average over D samples
            R = std::min (M, R + (1.0 - R) * relC);
            bsum += R - box[(size_t) bi]; box[(size_t) bi] = R; bi = bi + 1 >= D ? 0 : bi + 1;
            g = std::min (1.0, bsum / D);
            const int o = w - 2 * kH - D;
            for (int c = 0; c < nc; ++c)
            {
                double v = (double) hist[c][(size_t) (o & m)] * g;
                if (v > 0.944) v = 0.944; else if (v < -0.944) v = -0.944;   // never reached: a last guard at -0.5 dBFS
                y[c] = v;
            }
            ++w; ++n;
            if ((n & 4095) == 0) { bsum = 0.0; for (double b : box) bsum += b; }   // no drift in the running sum
            return g;
        }
    };

    // ---------------------------------------------------------------------------------------------------- view
    struct View
    {
        float peak[kMaxCh] {}; float gr = 1.0f; int voices = 0; int fmt = 0;
        int nDots = 0; float dotAz[kMaxVoices] {}, dotLvl[kMaxVoices] {}; int dotType[kMaxVoices] {};
        int lastPad = -1; unsigned hits = 0;
    };

    // ---------------------------------------------------------------------------------------------------- engine
    struct Engine
    {
        double sr = 48000.0; int fmt = 0;
        Master p;          // the targets (set from the parameters)
        Master ms;         // the smoothed values the sound follows
        Bank bank = factoryBank();
        std::vector<Voice> voices; unsigned clock = 0;
        Hall hall; Texture tex; Smash sm; Biq hp[kMaxCh], lfeLP[2];
        TPLimiter lim;
        float B[kMaxCh][kBlk] {}, S[kMaxCh][kBlk] {};
        double fr[kMaxCh] {}, outBlk[kBlk][kMaxCh] {};
        double lg = 1;
        double ce = 0, cg = 1, cat = 0, crl = 0, cgA = 0.01, mpk[kMaxCh] {}, mgr = 1; unsigned bc = 0;
        double aFast = 0.001, aSize = 0.001, aPre = 0.001, aTime = 0.001;
        bool settled = false;   // false until the first block after prepare or reset: update() then snaps to the targets
        int partner[kMaxCh] { 1, 0, 2, 3, 5, 4, 7, 6 };
        View view; int lastPad = -1; unsigned hits = 0;
        // pads: level (host parameters, smoothed per block), round-robin position
        double padT[kPads] {}, padG[kPads] {}; int rr[kPads] {};
        bool fold = false;       // fold surround to stereo (a monitor: Lo/Ro, before the limiter)
        double bpm = 120.0;      // for layers whose Delay is in beats
        int liveCap = kLiveVoices;
        long dropped = 0;        // hits that found no voice (every voice younger than 50 ms or still waiting)

        void prepare (double rate)
        {
            sr = rate;
            voices.clear(); voices.resize (kMaxVoices);
            for (auto& v : voices) { v.arena.reserve ((size_t) (sr * 1.2) + 40000); v.live = false; }
            hall.prepare (sr); tex.prepare (sr); sm.prepare (sr);
            lim.prepare (sr);
            ce = 0; cg = 1; cat = 1.0 - std::exp (-1.0 / (0.008 * sr)); crl = 1.0 - std::exp (-1.0 / (0.15 * sr)); cgA = 1.0 - std::exp (-1.0 / (0.00208 * sr));
            aFast = 1.0 - std::exp (-1.0 / (0.02 * sr)); aSize = 1.0 - std::exp (-1.0 / (0.15 * sr));
            aPre = 1.0 - std::exp (-1.0 / (0.1 * sr)); aTime = 1.0 - std::exp (-1.0 / (0.08 * sr));
            for (auto& f : lfeLP) { f.lp (sr, 110.0, 0.6); f.clear(); }
            for (auto& f : hp) f.clear();
            for (int k = 0; k < kPads; ++k) { if (padT[k] <= 0.0 && padG[k] <= 0.0) padT[k] = 1.0; padG[k] = padT[k]; rr[k] = 0; }
            // a voice costs twice as much at twice the rate: fewer may sound at once at 88.2 kHz and up, fewer again at 176.4 and up
            liveCap = kLiveVoices;
            settled = false;
            update();
        }
        int latency() const { return lim.latency(); }
        void reset()
        {
            for (auto& v : voices) v.live = false;
            hall.clear(); tex.clear(); sm.prepare (sr); lim.clear();
            for (auto& f : hp) f.clear();
            for (auto& f : lfeLP) f.clear();
            lg = 1; ce = 0; cg = 1; bc = 0; mgr = 1;
            for (int k = 0; k < kPads; ++k) { padG[k] = padT[k]; rr[k] = 0; }
            settled = false; update();
        }
        void setFormat (int f) { if (f != fmt) { fmt = clampv (f, 0, 2); for (auto& v : voices) v.first = true; } }
        // the targets changed; before the first block they are taken at once (a render starts settled)
        void update()
        {
            if (! settled) { ms = p; applySlow(); }
        }
        void applySlow()
        {
            hall.set (ms.size, ms.pre); tex.set (ms);
            for (auto& f : hp) f.hp (sr, 12.0 + ms.cut * ms.cut * 180.0, 0.7);
        }
        void setPadLevel (int pad, double g) { if (pad >= 0 && pad < kPads) { padT[pad] = clampv (g, 0.0, 2.0); if (! settled) padG[pad] = padT[pad]; } }
        void panic() { for (auto& v : voices) v.live = false; }

        // a voice for a new hit. Never steals a voice younger than 50 ms or one still waiting for its Delay (that would
        // drop a hit that has not been heard yet); of the rest, the quietest fades out over 5 ms
        Voice* freeVoice()
        {
            int sounding = 0; Voice* freeSlot = nullptr;
            for (auto& v : voices) { if (v.live) { if (! v.fading()) ++sounding; } else if (! freeSlot) freeSlot = &v; }
            if (sounding >= liveCap)
            {
                Voice* victim = nullptr;
                for (auto& v : voices)
                    if (v.live && ! v.fading() && v.wait == 0 && v.t > (long) (0.05 * sr) && (! victim || v.pk < victim->pk)) victim = &v;
                if (! victim) { ++dropped; return nullptr; }
                victim->fadeOut (5.0);
            }
            if (freeSlot) return freeSlot;
            Voice* most = nullptr;   // every slot busy: the voice furthest into its fade makes room
            for (auto& v : voices) if (v.live && v.fading() && (! most || v.fade < most->fade)) most = &v;
            if (most) { most->live = false; return most; }
            ++dropped; return nullptr;
        }

        // how long a Rise or Swing hit lasts (ms, from its own start), for layers that land on its end
        static double hitLengthMs (const Hit& h)
        {
            if (h.type == tRise) return (0.4 + std::pow (h.p[0], 1.4) * 7.6) * 1000.0;
            if (h.type == tSwing) return std::max (0.05, (0.08 + std::pow (h.p[1], 1.5) * 1.6) * (h.mode == 3 ? 1.4 : 1.0)) * 1000.0;
            return 0.0;
        }

        // trigger a pad: every layer's knobs, level, delay, pitch and direction move by the pad's Variation.
        // seed: this hit's randomness (a pad with takes uses its own). wait: extra samples before it starts (the sample
        // the note fell on). mask: which layers play (a stem render plays one).
        void trigger (int pad, double vel, std::uint32_t seed, long wait = 0, unsigned mask = 0xFu)
        {
            if (pad < 0 || pad >= kPads) return;
            const Pad& P = bank.pads[pad];
            if (P.takes > 0)
            {
                const int k = rr[pad] % P.takes; rr[pad] = (k + 1) % P.takes;
                std::uint32_t s = P.seed * 0x9E3779B1u + (std::uint32_t) k * 0x85EBCA77u + 0x165667B1u;
                s ^= s >> 15; s *= 0x2C1B3C6Du; s ^= s >> 12;
                seed = s;
            }
            // choke: a hit stops the other pads of its group
            if (P.choke > 0)
                for (auto& v : voices)
                    if (v.live && v.pad >= 0 && v.pad != pad && bank.pads[v.pad].choke == P.choke) v.fadeOut (10.0);
            Rng rng (seed ? seed : 1u); const double va = P.vary;
            bool anySolo = false; for (int l = 0; l < P.n; ++l) anySolo = anySolo || P.L[l].solo;
            Hit hs[kLayers]; std::uint32_t vseed[kLayers] {}; bool play[kLayers] {};
            for (int l = 0; l < P.n; ++l)
            {
                const Layer& L = P.L[l]; const auto& T = typeInfo (L.type);
                vseed[l] = rng.u32() | 1u;
                auto j = [&] { return (rng.next() * 2.0 - 1.0) * va; };
                Hit& h = hs[l]; h.type = L.type; h.mode = L.mode; h.move = L.move; h.pad = pad;
                for (int k = 0; k < kMaxKnobs; ++k) h.p[k] = k < T.nKnobs ? clampv ((double) L.p[k] + j() * 0.12, 0.0, 1.0) : 0.0;
                const double jl = j(), jd = j(), jp = j(), jn = j();   // drawn for every layer, so muting one leaves the others' takes alone
                const double baseDly = L.sync ? (double) L.beats * 60000.0 / clampv (bpm, 20.0, 999.0) : (double) L.dly;
                h.vel = clampv (vel, 0.0, 1.0); h.lvl = L.lvl * (1.0 + jl * 0.15);
                h.dly = std::max (0.0, baseDly + (baseDly > 0 ? jd * 25.0 : 0.0));
                h.pitch = L.pitch + jp * 1.2; h.az = L.az + jn * 12.0; h.spread = L.spread; h.send = L.send; h.grit = p.grit;
                play[l] = L.on && (! anySolo || L.solo) && ((mask >> l) & 1u);
            }
            // Land on end: these layers start where the pad's longest riser (else its longest swing) ends, then add their own Delay
            double endRise = -1.0, endSwing = -1.0;
            for (int l = 0; l < P.n; ++l)
            {
                if (P.L[l].land || ! P.L[l].on) continue;
                const double e = hs[l].dly + hitLengthMs (hs[l]);
                if (hs[l].type == tRise) endRise = std::max (endRise, e);
                else if (hs[l].type == tSwing) endSwing = std::max (endSwing, e);
            }
            const double landAt = endRise >= 0.0 ? endRise : endSwing;
            for (int l = 0; l < P.n; ++l)
            {
                if (P.L[l].land && landAt >= 0.0) hs[l].dly += landAt;
                if (! play[l]) continue;
                Voice* v = freeVoice(); if (! v) continue;
                v->start (hs[l], sr, vseed[l], fmt); v->age = ++clock; v->wait += std::max (0L, wait);
            }
            lastPad = pad; ++hits;
        }

        // one block of n (<= kBlk) frames into outBlk
        void block (int n)
        {
            settled = true;
            const Layout& Lay = layout (fmt); const int nc = Lay.n, lfe = Lay.lfe;
            for (int c = 0; c < kMaxCh; ++c) { std::fill (B[c], B[c] + kBlk, 0.0f); std::fill (S[c], S[c] + kBlk, 0.0f); }
            const double padA = 1.0 - std::exp (-(double) n / (0.02 * sr));
            double g0[kPads], g1[kPads];
            for (int k = 0; k < kPads; ++k) { g0[k] = padG[k]; padG[k] += (padT[k] - padG[k]) * padA; if (std::abs (padG[k] - padT[k]) < 1e-6) padG[k] = padT[k]; g1[k] = padG[k]; }
            for (auto& v : voices) if (v.live) { const int pd = clampv (v.pad, 0, kPads - 1); v.render (B, S, n, fmt, v.pad >= 0 ? g0[pd] : 1.0, v.pad >= 0 ? g1[pd] : 1.0); }
            for (int i = 0; i < n; ++i)
            {
                // the master follows its targets
                ms.rv += (p.rv - ms.rv) * aFast; ms.vol += (p.vol - ms.vol) * aFast; ms.glue += (p.glue - ms.glue) * aFast;
                ms.drive += (p.drive - ms.drive) * aFast; ms.width += (p.width - ms.width) * aFast; ms.cut += (p.cut - ms.cut) * aFast;
                ms.smash += (p.smash - ms.smash) * aFast; ms.lfe += (p.lfe - ms.lfe) * aFast; ms.tmix += (p.tmix - ms.tmix) * aFast;
                ms.tdrive += (p.tdrive - ms.tdrive) * aFast; ms.tfb += (p.tfb - ms.tfb) * aFast; ms.tmotion += (p.tmotion - ms.tmotion) * aFast;
                ms.ttone += (p.ttone - ms.ttone) * aFast; ms.ttime += (p.ttime - ms.ttime) * aTime;
                ms.size += (p.size - ms.size) * aSize; ms.pre += (p.pre - ms.pre) * aPre; ms.grit = p.grit;
                if ((bc++ & (kCR - 1)) == 0) { applySlow(); hall.blk(); sm.upd (ms.smash); }
                const double rv = ms.rv * 1.6, drv = 1.0 + ms.drive * 5.0, dn = std::tanh (drv), wd = ms.width * 1.6, thr = 0.5 - ms.glue * 0.38;
                const double dw = sstep (ms.drive / 0.05);   // drive fades in, so turning it on is not a jump
                for (int c = 0; c < kMaxCh; ++c) fr[c] = c < nc ? B[c][i] : 0.0;
                const double* o = hall.o;
                if (nc == 2)
                {
                    hall.run (S[0][i], S[1][i], S[0][i], S[1][i]);
                    fr[0] += (o[0] + o[2] + o[4] + o[6]) * 0.6 * rv; fr[1] += (o[1] + o[3] + o[5] + o[7]) * 0.6 * rv;
                }
                else if (nc == 6)
                {
                    const double c2 = S[2][i] * 0.5; hall.run (S[0][i] + c2, S[1][i] + c2, S[4][i], S[5][i]);
                    fr[0] += (o[0] + o[4]) * 0.8 * rv; fr[1] += (o[1] + o[5]) * 0.8 * rv; fr[2] += (o[0] - o[1]) * 0.2 * rv;
                    fr[4] += (o[2] + o[6]) * 0.8 * rv; fr[5] += (o[3] + o[7]) * 0.8 * rv;
                }
                else
                {
                    const double c2 = S[2][i] * 0.5;
                    hall.run (S[0][i] + c2 + S[4][i] * 0.5, S[1][i] + c2 + S[5][i] * 0.5, S[6][i] + S[4][i] * 0.5, S[7][i] + S[5][i] * 0.5);
                    fr[0] += (o[0] + o[4]) * 0.8 * rv; fr[1] += (o[1] + o[5]) * 0.8 * rv; fr[2] += (o[0] - o[1]) * 0.2 * rv;
                    fr[4] += (o[2] - o[4]) * 0.8 * rv; fr[5] += (o[3] - o[5]) * 0.8 * rv;
                    fr[6] += (o[2] + o[6]) * 0.8 * rv; fr[7] += (o[3] + o[7]) * 0.8 * rv;
                }
                tex.run (fr, nc, lfe, partner);
                if (nc == 2) { const double mi = (fr[0] + fr[1]) * 0.5, si = (fr[0] - fr[1]) * 0.5 * wd; fr[0] = mi + si; fr[1] = mi - si; }
                if (lfe >= 0)
                {
                    double s = 0.0; for (int c = 0; c < nc; ++c) if (c != lfe) s += fr[c];
                    fr[lfe] = lfeLP[0].run (lfeLP[1].run (fr[lfe] + s * ms.lfe * 0.5));
                }
                sm.run (fr, nc, lfe);
                double pk = 0.0; for (int c = 0; c < nc; ++c) pk = std::max (pk, std::abs (fr[c]));
                ce += (pk > ce ? cat : crl) * (pk - ce);
                const double cgt = ce > thr ? std::pow (thr / ce, 0.7) : 1.0; cg += (cgt - cg) * cgA;
                const double gain = cg * (1.0 + ms.glue * 0.9) * ms.vol * 0.75;   // 0.4.0: 1.3 in 0.3.0 pushed every pad 4 to 8 dB into the limiter
                bool bad = false;
                for (int c = 0; c < nc; ++c)
                {
                    double x = fr[c];
                    if (c != lfe) { if (dw > 0.0) x += (std::tanh (x * drv) / dn - x) * dw; x = hp[c].run (x); }
                    x *= gain; fr[c] = x; bad = bad || ! std::isfinite (x);
                }
                if (bad || ! std::isfinite (ce) || ! std::isfinite (cg))
                {
                    // something blew up in the master (a voice that slipped through, a bad edit): clear the loops so it cannot stay
                    hall.clear(); tex.clear(); sm.prepare (sr); for (auto& f : hp) f.clear(); for (auto& f : lfeLP) f.clear();
                    ce = 0.0; cg = 1.0;
                    for (int c = 0; c < kMaxCh; ++c) fr[c] = 0.0;
                }
                if (fold && nc > 2)
                {
                    // a stereo fold-down to check a surround pad on headphones: Lo/Ro (the LFE is left out, as in most fold-downs)
                    const double L = fr[0] + 0.7071 * (fr[2] + fr[4] + fr[6]), R = fr[1] + 0.7071 * (fr[2] + fr[5] + fr[7]);
                    for (int c = 0; c < kMaxCh; ++c) fr[c] = 0.0;
                    fr[0] = L; fr[1] = R;
                }
                double y[kMaxCh] {};
                lg = lim.run (fr, y, nc);
                for (int c = 0; c < kMaxCh; ++c)
                {
                    const double v = c < nc ? y[c] : 0.0;
                    outBlk[i][c] = v;
                    if (c < nc) mpk[c] = std::max (mpk[c], std::abs (v));
                }
                mgr = std::min (mgr, lg * cg);
            }
        }

        // fill the view (call from the audio thread once per block or so); meters decay here
        void fillView (View& vw)
        {
            for (int c = 0; c < kMaxCh; ++c) { vw.peak[c] = (float) mpk[c]; mpk[c] *= 0.0; }
            vw.gr = (float) mgr; mgr = 1.0; vw.fmt = fmt; vw.lastPad = lastPad; vw.hits = hits;
            int n = 0, live = 0;
            for (auto& v : voices)
            {
                if (! v.live) continue;
                ++live;
                double mo, dg; motion (v.h.move, (double) v.t / std::max (1.0, v.len), mo, dg);
                if (n < kMaxVoices) { vw.dotAz[n] = (float) wrapDeg (v.h.az + mo + v.azOff); vw.dotLvl[n] = (float) std::min (1.0, v.pk * dg * 3.0); vw.dotType[n] = v.type; ++n; }
            }
            vw.nDots = n; vw.voices = live;
        }
    };

    // ---------- offline helper for tests: render one pad into interleaved frames of 8 slots ----------
    inline std::vector<float> renderPad (Engine& e, int pad, double vel, std::uint32_t seed, double seconds, unsigned mask = 0xFu)
    {
        const long N = (long) (seconds * e.sr); std::vector<float> out ((size_t) N * kMaxCh, 0.0f);
        e.trigger (pad, vel, seed, 0, mask);
        for (long i = 0; i < N; i += kBlk)
        {
            const int n = (int) std::min<long> (kBlk, N - i); e.block (n);
            for (int j = 0; j < n; ++j) for (int c = 0; c < kMaxCh; ++c) out[(size_t) (i + j) * kMaxCh + c] = (float) e.outBlk[j][c];
        }
        return out;
    }
}
