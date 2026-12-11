#pragma once

// Forged: the engine (no JUCE). Voices of the modelled objects mix into a dry bus and a reverb send; the master then
// adds the Texture (drive into a short, modulated two-line echo that shares one feedback loop, after the SOMA
// Lyra8-FX; parallel, so the dry stays clean), a surround FDN hall, the LFE, a three-band Smash, the glue compressor,
// drive, low cut, width and a look-ahead limiter. Renders 32-sample blocks into the 8 kit slots (L R C LFE Ls Rs Lsr Rsr).

#include <atomic>
#include "ForgedModels.h"

namespace fgd
{
    constexpr int kBlk = 32, kMaxVoices = 32;

    struct Master
    {
        double rv = 0.35, size = 0.65, pre = 0.2, smash = 0.35, glue = 0.4, drive = 0.12, width = 0.6, cut = 0.12, vol = 0.85;
        double tmix = 0.3, tdrive = 0.5, ttime = 0.35, tfb = 0.45, tmotion = 0.35, ttone = 0.55;   // Texture
        double grit = 1.0;    // trim on every layer's grit
        double lfe = 0.3;     // the kit's LFE send
    };

    // ---------------------------------------------------------------------------------------------------- hall
    struct Hall
    {
        double sr = 48000.0, base[8] {}, D[8] {}, gn[8] {}, lpz[8] {}, ph[8] {}, v[8] {}, o[8] {}, s = 1.0, dc = 0.5;
        std::vector<float> buf[8]; unsigned m = 0, w = 0;
        std::vector<float> pb[4]; unsigned pm = 0, pw = 0; int pre = 0;
        std::vector<float> apb[4][4]; int apn[4][4] {}, api[4][4] {};

        void prepare (double rate)
        {
            sr = rate; const double k = sr / 44100.0;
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
            dc = 0.55 - size * 0.25; pre = (int) std::lround (preAmt * 0.25 * sr);
        }
        void blk() { for (int i = 0; i < 8; ++i) { ph[i] += kTau * (0.11 + i * 0.023) * kCR / sr; D[i] = base[i] * s + 6.0 * std::sin (ph[i]); } }
        inline double ap (int c, int j, double x)
        {
            float* b = apb[c][j].data(); int& i = api[c][j]; const double d = b[i], y = d - 0.6 * x; b[i] = (float) (x + 0.6 * y);
            if (++i >= apn[c][j]) i = 0; return y;
        }
        void run (double x0, double x1, double x2, double x3)
        {
            const unsigned pr = (pw - (unsigned) pre) & pm;
            pb[0][pw] = (float) x0; pb[1][pw] = (float) x1; pb[2][pw] = (float) x2; pb[3][pw] = (float) x3; pw = (pw + 1) & pm;
            double X[4];
            for (int c = 0; c < 4; ++c) { double x = pb[c][pr]; x = ap (c, 0, x); x = ap (c, 1, x); x = ap (c, 2, x); X[c] = ap (c, 3, x); }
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
        Master p; Bank bank = factoryBank();
        std::vector<Voice> voices; unsigned clock = 0;
        Hall hall; Texture tex; Smash sm; Biq hp[kMaxCh], lfeLP[2];
        float B[kMaxCh][kBlk] {}, S[kMaxCh][kBlk] {};
        double fr[kMaxCh] {}, outBlk[kBlk][kMaxCh] {};
        int la = 72; std::vector<float> lb[kMaxCh]; int li = 0; double lg = 1, lt = 1, lrel = 0, latt = 0;
        double ce = 0, cg = 1, cat = 0, crl = 0, mpk[kMaxCh] {}, mgr = 1; unsigned bc = 0;
        int partner[kMaxCh] { 1, 0, 2, 3, 5, 4, 7, 6 };
        View view; int lastPad = -1; unsigned hits = 0;

        void prepare (double rate)
        {
            sr = rate;
            voices.clear(); voices.resize (kMaxVoices);
            for (auto& v : voices) { v.arena.reserve ((size_t) (sr * 0.9) + 40000); v.live = false; }
            hall.prepare (sr); tex.prepare (sr); sm.prepare (sr);
            la = std::max (1, (int) std::lround (sr * 0.0015));
            for (auto& b : lb) b.assign ((size_t) la + 1, 0.0f);
            li = 0; lg = lt = 1; lrel = std::exp (-1.0 / (0.1 * sr)); latt = 1.0 - std::exp (-1.0 / (la / 3.0));
            ce = 0; cg = 1; cat = 1.0 - std::exp (-1.0 / (0.008 * sr)); crl = 1.0 - std::exp (-1.0 / (0.15 * sr));
            for (auto& f : lfeLP) { f.lp (sr, 110.0, 0.6); f.clear(); }
            for (auto& f : hp) f.clear();
            update();
        }
        int latency() const { return la; }
        void reset()
        {
            for (auto& v : voices) v.live = false;
            hall.clear(); tex.clear(); sm.prepare (sr);
            for (auto& b : lb) std::fill (b.begin(), b.end(), 0.0f);
            for (auto& f : hp) f.clear(); for (auto& f : lfeLP) f.clear();
            lg = lt = 1; ce = 0; cg = 1; bc = 0; li = 0; mgr = 1;
        }
        void setFormat (int f) { if (f != fmt) { fmt = clampv (f, 0, 2); for (auto& v : voices) v.first = true; } }
        void update()
        {
            hall.set (p.size, p.pre); tex.set (p);
            for (auto& f : hp) f.hp (sr, 12.0 + p.cut * p.cut * 180.0, 0.7);
        }
        void panic() { for (auto& v : voices) v.live = false; }

        Voice* freeVoice()
        {
            Voice* best = nullptr;
            for (auto& v : voices) if (! v.live) return &v;
            for (auto& v : voices) if (! best || v.pk < best->pk) best = &v;   // steal the quietest
            return best;
        }

        // trigger a pad: every layer's knobs, level, delay, pitch and direction move by the pad's Variation
        void trigger (int pad, double vel, std::uint32_t seed)
        {
            if (pad < 0 || pad >= kPads) return;
            const Pad& P = bank.pads[pad];
            Rng rng (seed ? seed : 1u); const double va = P.vary;
            for (int l = 0; l < P.n; ++l)
            {
                const Layer& L = P.L[l]; const auto& T = typeInfo (L.type);
                const std::uint32_t vs = rng.u32() | 1u;
                auto j = [&] { return (rng.next() * 2.0 - 1.0) * va; };
                Hit h; h.type = L.type; h.mode = L.mode; h.move = L.move;
                for (int k = 0; k < kMaxKnobs; ++k) h.p[k] = k < T.nKnobs ? clampv ((double) L.p[k] + j() * 0.12, 0.0, 1.0) : 0.0;
                const double jl = j(), jd = j(), jp = j(), jn = j();
                if (! L.on) continue;
                h.vel = clampv (vel, 0.0, 1.0); h.lvl = L.lvl * (1.0 + jl * 0.15);
                h.dly = std::max (0.0, (double) L.dly + (L.dly > 0 ? jd * 25.0 : 0.0));
                h.pitch = L.pitch + jp * 1.2; h.az = L.az + jn * 12.0; h.spread = L.spread; h.send = L.send; h.grit = p.grit;
                Voice* v = freeVoice(); if (! v) return;
                v->start (h, sr, vs, fmt); v->age = ++clock;
            }
            lastPad = pad; ++hits;
        }

        // one block of n (<= kBlk) frames into outBlk
        void block (int n)
        {
            const Layout& Lay = layout (fmt); const int nc = Lay.n, lfe = Lay.lfe;
            for (int c = 0; c < kMaxCh; ++c) { std::fill (B[c], B[c] + kBlk, 0.0f); std::fill (S[c], S[c] + kBlk, 0.0f); }
            for (auto& v : voices) if (v.live) v.render (B, S, n, fmt);
            const double rv = p.rv * 1.6, drv = 1.0 + p.drive * 5.0, dn = std::tanh (drv), wd = p.width * 1.6, thr = 0.5 - p.glue * 0.38;
            for (int i = 0; i < n; ++i)
            {
                if ((bc++ & (kCR - 1)) == 0) { hall.blk(); sm.upd (p.smash); }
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
                    fr[lfe] = lfeLP[0].run (lfeLP[1].run (fr[lfe] + s * p.lfe * 0.5));
                }
                sm.run (fr, nc, lfe);
                double pk = 0.0; for (int c = 0; c < nc; ++c) pk = std::max (pk, std::abs (fr[c]));
                ce += (pk > ce ? cat : crl) * (pk - ce);
                const double cgt = ce > thr ? std::pow (thr / ce, 0.7) : 1.0; cg += (cgt - cg) * 0.01;
                const double gain = cg * (1.0 + p.glue * 0.9) * p.vol * 1.3;
                double lp = 0.0;
                for (int c = 0; c < nc; ++c)
                {
                    double x = fr[c];
                    if (c != lfe) { if (p.drive > 0.01) x = std::tanh (x * drv) / dn; x = hp[c].run (x); }
                    x *= gain; fr[c] = x; lp = std::max (lp, std::abs (x));
                }
                const double tg = lp > 0.944 ? 0.944 / lp : 1.0;
                if (tg < lt) lt = tg; else lt = 1.0 - (1.0 - lt) * lrel;
                lg += (lt - lg) * latt;
                const int k = li; li = k >= la ? 0 : k + 1;
                for (int c = 0; c < kMaxCh; ++c)
                {
                    double y = 0.0;
                    if (c < nc)
                    {
                        const double d = lb[c][(size_t) k]; lb[c][(size_t) k] = (float) fr[c]; y = d * lg;
                        if (y > 0.97) y = 0.97 + 0.03 * std::tanh ((y - 0.97) / 0.03); else if (y < -0.97) y = -0.97 - 0.03 * std::tanh ((-y - 0.97) / 0.03);
                        if (! std::isfinite (y)) y = 0.0;
                        mpk[c] = std::max (mpk[c], std::abs (y));
                    }
                    outBlk[i][c] = y;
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
                if (! v.live) continue; ++live;
                double mo, dg; motion (v.h.move, (double) v.t / std::max (1.0, v.len), mo, dg);
                if (n < kMaxVoices) { vw.dotAz[n] = (float) wrapDeg (v.h.az + mo + v.azOff); vw.dotLvl[n] = (float) std::min (1.0, v.pk * dg * 3.0); vw.dotType[n] = v.type; ++n; }
            }
            vw.nDots = n; vw.voices = live;
        }
    };

    // ---------- offline helper for tests: render one pad into interleaved frames of 8 slots ----------
    inline std::vector<float> renderPad (Engine& e, int pad, double vel, std::uint32_t seed, double seconds)
    {
        const long N = (long) (seconds * e.sr); std::vector<float> out ((size_t) N * kMaxCh, 0.0f);
        e.trigger (pad, vel, seed);
        for (long i = 0; i < N; i += kBlk)
        {
            const int n = (int) std::min<long> (kBlk, N - i); e.block (n);
            for (int j = 0; j < n; ++j) for (int c = 0; c < kMaxCh; ++c) out[(size_t) (i + j) * kMaxCh + c] = (float) e.outBlk[j][c];
        }
        return out;
    }
}
