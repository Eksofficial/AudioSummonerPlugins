#pragma once

// Carrion's engine (no JUCE): the voices, the master section and the limiter.
//  - The engine renders 32 samples at a time (kBlk). A trigger is given with its offset into the next block, so every
//    pad starts on its exact sample, 32 samples late; that delay is reported to the host as latency, with the
//    limiter's look-ahead.
//  - Each pad layer is a voice. 40 voice slots, at most 32 sounding: past that the oldest voice that is sounding (not
//    waiting on its Delay, older than 50 ms) fades out over 5 ms to make room. A voice that just started or is still
//    waiting is never stolen; if nothing can be stolen the new layer is skipped.
//  - A voice is a body model (CarrionModels.h) with four emitters (main, wide left, wide right, sub), placed by its
//    Direction, Distance and Movement: distance sets the level, the air's high cut and the hall send; a pass moves
//    the source along a line and delays it by the travel time of sound, which gives the Doppler shift.
//  - The master: a short eight-line Hall, Tone (a tilt), Low Cut, Drive, Width and Volume, all smoothed, then a
//    true-peak limiter (8x oversampled peak detection) whose gain settles fully within its 2 ms look-ahead.
//  - Output: stereo, 5.1 or 7.1 in the kit's slot order (L R C LFE Ls Rs Lsr Rsr). In 5.1 and 7.1 the sub emitters
//    (the wings' whump, the ground's thump) go to the LFE, scaled by the LFE Send; unused slots stay silent.

#include <memory>
#include "CarrionModels.h"
#include "CarrionHeft.h"

namespace crn
{
    constexpr int kBlk = 32, kSlots = 40, kMaxActive = 32, kMovers = 16;

    struct Master
    {
        double hall = 0.25, hsize = 0.4, drive = 0.1, tone = 0.5, cut = 0.1, width = 0.6, vol = 0.85, lfe = 0.5, weight = 0.5, smash = 0.3, punch = 0.35;
    };

    struct View
    {
        float peak[kMaxCh] {}; float gr = 1.0f;
        int nv = 0; float vaz[kMaxActive] {}, vdist[kMaxActive] {}, vlvl[kMaxActive] {}; int vbody[kMaxActive] {};
        int fmt = 0;
    };

    // ---------------------------------------------------------------------------------------------------- hall
    // eight delay lines through a Hadamard matrix, four input diffusers, the delay times wobbling slowly
    // (after Forged's Hall, made shorter: about 0.35 to 2.5 seconds)
    struct Hall
    {
        double sr = 48000.0, base[8] {}, D[8] {}, gn[8] {}, lpz[8] {}, ph[8] {}, v[8] {}, o[8] {}, s = 1.0, dc = 0.4, wob = 4.0;
        std::vector<float> buf[8]; unsigned m = 0, w = 0;
        std::vector<float> apb[4][3]; int apn[4][3] {}, api[4][3] {};

        void prepare (double rate)
        {
            sr = rate; const double k = sr / 44100.0; wob = 4.0 * k;
            const double b0[8] = { 613, 739, 857, 983, 1117, 1259, 1399, 1543 };
            double mx = 0; for (int i = 0; i < 8; ++i) { base[i] = b0[i] * k; mx = std::max (mx, base[i]); }
            unsigned N = 1; while (N < mx * 1.4 + 64) N <<= 1; m = N - 1;
            for (int i = 0; i < 8; ++i) buf[i].assign (N, 0.0f);
            const int an[3] = { 142, 107, 263 };
            for (int c = 0; c < 4; ++c) for (int j = 0; j < 3; ++j) { apn[c][j] = std::max (2, (int) std::lround ((an[j] + c * 11) * k)); apb[c][j].assign ((size_t) apn[c][j], 0.0f); }
            clear(); set (0.4);
        }
        void clear()
        {
            for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f);
            for (auto& r : apb) for (auto& b : r) std::fill (b.begin(), b.end(), 0.0f);
            for (int i = 0; i < 8; ++i) { lpz[i] = v[i] = o[i] = 0; ph[i] = i * 0.77; D[i] = base[i] * s; }
            for (auto& r : api) for (auto& i : r) i = 0;
            w = 0;
        }
        void set (double size)
        {
            s = 0.7 + size * 0.6; const double T = 0.35 + size * 2.2;
            for (int i = 0; i < 8; ++i) gn[i] = std::pow (10.0, -3.0 * base[i] * s / (T * sr));
            dc = 0.45 - size * 0.2;
        }
        void blk() { for (int i = 0; i < 8; ++i) { ph[i] += kTau * (0.13 + i * 0.027) * kCR / sr; D[i] = base[i] * s + wob * std::sin (ph[i]); } }
        inline double ap (int c, int j, double x)
        {
            float* b = apb[c][j].data(); int& i = api[c][j]; const double d = b[i], y = d - 0.6 * x; b[i] = (float) (x + 0.6 * y);
            if (++i >= apn[c][j]) i = 0;
            return y;
        }
        inline void run (double x0, double x1, double x2, double x3)
        {
            double X[4] = { x0, x1, x2, x3 };
            for (int c = 0; c < 4; ++c) { double x = ap (c, 0, X[c]); x = ap (c, 1, x); X[c] = ap (c, 2, x); }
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

    // ---------------------------------------------------------------------------------------------------- limiter
    // True-peak limiter, linked across the channels. The peak between every two samples is found by 8x polyphase
    // interpolation (a 32-tap windowed sinc per phase), aiming 0.7 dB under the ceiling (the gain's own movement can lift a peak between samples); the gain each sample needs is held as the minimum over the look-ahead (D + 1 samples), released
    // slowly, then averaged over D + 1 samples, so the gain is at or below what every sample needs by the time that
    // sample leaves: it settles fully within the look-ahead and does not overshoot. A last clamp catches rounding.
    struct TPLimiter
    {
        static constexpr int kTaps = 32, kHalf = 16, kPh = 8;   // interpolation reaches 15 samples back and 16 ahead; 8 points per sample
        double sr = 48000.0, ceil = 0.87, hard = 0.89, rel = 0.0;
        int D = 96, nc = 2;
        double h[kPh - 1][kTaps] {};
        std::vector<float> xin[kMaxCh];  // input history (power of two)
        unsigned xm = 0, xw = 0;
        std::vector<double> greq, rr;     // ring buffers of length D + 1
        int gi = 0;
        double q1 = 0.0, r = 1.0, sum = 0.0; long cnt = 0;
        double grMin = 1.0;

        void prepare (double rate, double ceilDb)
        {
            sr = rate; D = std::max (8, (int) std::lround (0.002 * sr));
            ceil = std::pow (10.0, (ceilDb - 0.7) / 20.0); hard = std::pow (10.0, ceilDb / 20.0);
            rel = 1.0 - std::exp (-1.0 / (0.08 * sr));
            for (int p = 0; p < kPh - 1; ++p)
            {
                const double f = (double) (p + 1) / kPh; double s = 0.0;
                for (int n = 0; n < kTaps; ++n)
                {
                    const double x = (n - (kHalf - 1)) - f;   // tap n holds sample c - 15 + n; the point sits at c + f
                    const double sn = std::abs (x) < 1e-9 ? 1.0 : std::sin (kPi * x) / (kPi * x);
                    const double u = (x + kHalf) / (2.0 * kHalf);   // Blackman window over the span
                    const double wv = 0.42 - 0.5 * std::cos (kTau * u) + 0.08 * std::cos (2.0 * kTau * u);
                    h[p][n] = sn * wv; s += h[p][n];
                }
                for (int n = 0; n < kTaps; ++n) h[p][n] /= s;
            }
            unsigned N = 1; while (N < (unsigned) (D + kTaps + 8)) N <<= 1; xm = N - 1;
            for (auto& x : xin) x.assign (N, 0.0f);
            greq.assign ((size_t) D + 1, 1.0); rr.assign ((size_t) D + 1, 1.0);
            clear();
        }
        void clear()
        {
            for (auto& x : xin) std::fill (x.begin(), x.end(), 0.0f);
            std::fill (greq.begin(), greq.end(), 1.0); std::fill (rr.begin(), rr.end(), 1.0);
            xw = 0; gi = 0; q1 = 0.0; r = 1.0; sum = (double) (D + 1); cnt = 0; grMin = 1.0;
        }
        int latency() const { return kHalf + D; }
        // x: nc channels in, replaced by the limited output (delayed by latency())
        inline void run (double* x, int n)
        {
            nc = n;
            for (int c = 0; c < nc; ++c) xin[c][xw & xm] = (float) x[c];
            // the interval [c, c + 1] where c is kHalf samples back
            double q = 0.0;
            for (int ch = 0; ch < nc; ++ch)
            {
                const float* b = xin[ch].data();
                const unsigned base = xw - (unsigned) (2 * kHalf - 1);   // sample c - 15
                q = std::max (q, std::abs ((double) b[(xw - kHalf) & xm]));
                q = std::max (q, std::abs ((double) b[(xw - kHalf + 1) & xm]));
                for (int p = 0; p < kPh - 1; ++p)
                {
                    double s = 0.0; for (int k = 0; k < kTaps; ++k) s += h[p][k] * b[(base + (unsigned) k) & xm];
                    q = std::max (q, std::abs (s));
                }
            }
            const double pk = std::max (q, q1); q1 = q;   // the peak on either side of sample c
            const double g = pk > ceil ? ceil / pk : 1.0;
            greq[(size_t) gi] = g;
            double mn = 1.0; for (int k = 0; k <= D; ++k) mn = std::min (mn, greq[(size_t) k]);
            r = mn < r ? mn : r + rel * (mn - r);
            sum += r - rr[(size_t) gi]; rr[(size_t) gi] = r;
            if (++gi > D) gi = 0;
            if ((++cnt & 4095) == 0) { sum = 0.0; for (double v : rr) sum += v; }
            const double G = std::min (1.0, sum / (D + 1));
            grMin = std::min (grMin, G);
            // the output: sample c - D
            const unsigned oi = (xw - (unsigned) kHalf - (unsigned) D) & xm;
            for (int c = 0; c < nc; ++c) x[c] = clampv ((double) xin[c][oi] * G, -hard, hard);
            ++xw;
        }
    };

    // ---------------------------------------------------------------------------------------------------- voices
    struct Mover { DelayLine d[4]; };

    struct Voice
    {
        enum State { sFree = 0, sOn };
        int state = sFree;
        Hit h; int pad = -1, layer = 0, note = -1, rel = -1;
        bool loop = false, released = false, fading = false, started = false;
        long wait = 0, age = 0, relAt = -1, life = 0;     // samples
        double fade = 1.0, fadeStep = 0.0, gain = 1.0;
        Rng rng; Noise nz;
        Wings w; Claws c; Scales s; Chitin ch; BoneM b; Flesh f;
        // space
        int mover = -1; double r0 = 2.0, passT = 1.0, speed = 10.0, dly = 0.0, dlyStep = 0.0, maxDly = 0.0;
        double gm[kMaxCh] {}, gl[kMaxCh] {}, gr[kMaxCh] {}, dgm[kMaxCh] {}, dgl[kMaxCh] {}, dgr[kMaxCh] {};
        double send = 0.2, dsend = 0.0, sendT = 0.2, sub = 1.0, dsub = 0.0;
        OnePole air[3]; double azNow = 0.0, rNow = 2.0, lvlNow = 0.0;
        int tail = 0;   // samples left to flush the movement delay after the model is done
        // above 64 kHz the model runs at a half (or a quarter) of the rate and is brought up by a polyphase interpolator
        static constexpr int kIT = 16;
        int mph = 0; long mlife = 0; double hist[4][kIT] {};

        double passSeconds() const
        {
            switch (h.body) { case bWings: return w.passSeconds(); case bClaws: return c.passSeconds(); case bScales: return s.passSeconds();
                              case bChitin: return ch.passSeconds(); case bBone: return b.passSeconds(); default: return f.passSeconds(); }
        }
        bool modelDone() const
        {
            switch (h.body) { case bWings: return w.done(); case bClaws: return c.done(); case bScales: return s.done();
                              case bChitin: return ch.done(); case bBone: return b.done(); default: return f.done(); }
        }
        void modelRelease()
        {
            switch (h.body) { case bWings: w.release(); break; case bClaws: c.release(); break; case bScales: s.release(); break;
                              case bChitin: ch.release(); break; case bBone: b.release(); break; default: f.release(); break; }
        }
        // seconds until a hovering wing reaches the top of its stroke (a Land after a Hover starts there)
        double toTop() const { return h.body == bWings && w.flapping ? (1.0 - w.ph) / std::max (0.1, w.rate) : 0.0; }
    };

    class Engine
    {
    public:
        Bank bank = factoryBank();
        Master p;
        double outBlk[kBlk][kMaxCh] {};
        int lastPad = -1; unsigned hits = 0;

        Engine() = default;
        Engine (const Engine&) = delete;

        void prepare (double rate)
        {
            sr = rate > 0.0 ? rate : 48000.0;
            // the models run at 44.1 or 48 kHz whatever the host's rate: their physics (contacts, friction, modes) is
            // then the same at every rate, and 96 kHz costs what 48 kHz does. A Kaiser-windowed sinc brings them up.
            mdec = clampv ((int) std::lround (sr / 48000.0), 1, kMaxDec); mrate = sr / mdec;
            if (mdec > 1)
            {
                const int N = mdec * Voice::kIT; const double D = 0.5 * (N - 1), fc = 0.5 / mdec;
                auto bessel0 = [] (double x) { double s = 1.0, t = 1.0; for (int k = 1; k < 30; ++k) { t *= (x / (2.0 * k)) * (x / (2.0 * k)); s += t; } return s; };
                const double beta = 6.0, i0b = bessel0 (beta);
                for (int n = 0; n < N; ++n)
                {
                    const double xx = 2.0 * fc * (n - D), sinc = std::abs (xx) < 1e-12 ? 1.0 : std::sin (kPi * xx) / (kPi * xx);
                    const double r = (n - D) / D, win = bessel0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / i0b;
                    ih[n % mdec][n / mdec] = 2.0 * fc * sinc * win * mdec;
                }
                for (int p = 0; p < mdec; ++p) { double sum = 0.0; for (int j = 0; j < Voice::kIT; ++j) sum += ih[p][j]; for (int j = 0; j < Voice::kIT; ++j) ih[p][j] /= sum; }
            }
            hall.prepare (sr); lim.prepare (sr, -1.0); heft.prepare (sr);
            const double maxD = 0.3 * sr + 8.0;
            arena.reserve ((size_t) kMovers * 4 * (size_t) pow2 (maxD + 4.0) + 64);
            arena.reset();
            for (auto& m : movers) for (auto& d : m.d) d.init (arena, maxD);
            reset();
        }
        void reset()
        {
            for (auto& v : V) v.state = Voice::sFree;
            for (auto& u : moverUsed) u = false;
            hall.clear(); lim.clear(); heft.clear();
            for (auto& z : hp) z.clear();
            for (auto& z : lfeLP) z.clear();
            lfeHP.clear();
            for (auto& z : toneLP) z.y = 0.0;
            for (int c = 0; c < kMaxCh; ++c) for (int i = 0; i < kBlk; ++i) outBlk[i][c] = 0.0;
            ms = p; setFilters (true); bc = 0; snap = true;
            for (auto& x : peak) x = 0.0f;
        }
        void setFormat (int f) { if (f != fmt) { fmt = clampv (f, 0, 2); for (auto& v : V) if (v.state) startFade (v); lim.clear(); hall.clear(); } }
        int format() const { return fmt; }
        int latency() const { return kBlk + lim.latency() + (mdec > 1 ? (mdec * Voice::kIT) / 2 : 0); }
        double rate() const { return sr; }

        // ---------- triggers (offset: the sample in the next block where it starts) ----------
        void trigger (int pad, double vel, std::uint32_t seed, int offset, int note)
        {
            if (pad < 0 || pad >= kPads) return;
            const Pad& P = bank.pads[pad];
            lastPad = pad; ++hits;
            for (int l = 0; l < P.n && l < kLayers; ++l)
            {
                const Layer& L = P.L[l];
                if (! L.on) continue;
                spawn (pad, l, L, L.action, vel, seed ^ (0x9e3779b9u * (unsigned) (l + 1)), offset, note, false);
            }
        }
        // note off: the held loops of that note stop, and their release actions start
        void release (int note, int offset)
        {
            for (auto& v : V)
            {
                if (v.state != Voice::sOn || v.note != note || ! v.loop || v.released || v.relAt >= 0) continue;
                const long minHold = (long) (0.25 * sr);
                v.relAt = std::max ((long) offset, v.wait + minHold - std::min (minHold, v.age));
            }
        }
        void releaseAll (int offset) { for (auto& v : V) if (v.state == Voice::sOn && v.loop && ! v.released && v.relAt < 0) v.relAt = offset; }
        void panic() { for (auto& v : V) if (v.state == Voice::sOn) startFade (v); }
        bool anyHeld (int note) const { for (auto& v : V) if (v.state == Voice::sOn && v.note == note && v.loop && ! v.released) return true; return false; }
        int activeCount() const { int n = 0; for (auto& v : V) if (v.state == Voice::sOn && ! v.fading) ++n; return n; }

        // ---------- one block ----------
        void block()
        {
            for (int i = 0; i < kBlk; ++i) for (int c = 0; c < kMaxCh; ++c) { bus[i][c] = 0.0; snd[i][c] = 0.0; }
            for (int i = 0; i < kBlk; ++i) subBus[i] = 0.0;
            // releases due in this block start their release actions now, on their sample
            for (auto& v : V)
                if (v.state == Voice::sOn && v.relAt >= 0 && v.relAt < kBlk && ! v.released && v.rel >= 0 && v.pad >= 0)
                {
                    const Layer& L = bank.pads[v.pad].L[v.layer];
                    const long at = v.relAt + (v.wait > 0 ? 0 : (long) (v.toTop() * sr));
                    spawnRel (v, L, at);
                    v.rel = -1;
                }
            for (auto& v : V) if (v.state == Voice::sOn) runVoice (v);
            master();
        }

        void fillView (View& o) const
        {
            for (int c = 0; c < kMaxCh; ++c) o.peak[c] = peak[c];
            o.gr = (float) lim.grMin; o.fmt = fmt; o.nv = 0;
            for (auto& v : V)
                if (v.state == Voice::sOn && v.wait == 0 && o.nv < kMaxActive)
                { o.vaz[o.nv] = (float) v.azNow; o.vdist[o.nv] = (float) v.rNow; o.vlvl[o.nv] = (float) v.lvlNow; o.vbody[o.nv] = v.h.body; ++o.nv; }
        }
        void clearMeters() { for (auto& x : peak) x = 0.0f; lim.grMin = 1.0; }

        // the stroke period (seconds) of a held loop that has one (a hovering wing), 0 if none: a seamless loop export
        // cuts a whole number of strokes
        double heldLoopPeriod() const
        {
            for (auto& v : V)
                if (v.state == Voice::sOn && v.loop && ! v.released && v.h.body == bWings)
                    if (const double per = v.w.loopPeriod(); per > 0.0) return per;
            return 0.0;
        }
        // for tests: the voices that sound now (body, action)
        int voiceList (int* body, int* action, int max) const
        {
            int n = 0;
            for (auto& v : V) if (v.state == Voice::sOn && n < max) { body[n] = v.h.body; action[n] = v.h.action; ++n; }
            return n;
        }
        const Voice& voice (int i) const { return V[clampv (i, 0, kSlots - 1)]; }

    private:
        double sr = 48000.0, mrate = 48000.0;
        static constexpr int kMaxDec = 4;
        int mdec = 1; double ih[kMaxDec][Voice::kIT] {};
        int fmt = 0;
        Voice V[kSlots];
        Mover movers[kMovers]; bool moverUsed[kMovers] {};
        Arena arena;
        Hall hall; TPLimiter lim; Heft heft;
        Master ms;
        double bus[kBlk][kMaxCh] {}, snd[kBlk][kMaxCh] {}, subBus[kBlk] {};
        Biq hp[kMaxCh], lfeLP[2], lfeHP; OnePole toneLP[kMaxCh];
        double cutHz = -1.0, gLo = 1.0, gHi = 1.0;
        long bc = 0;
        bool snap = true;   // the first block after a reset takes the master settings as they are (no glide from the old ones)
        float peak[kMaxCh] {};

        static unsigned pow2 (double n) { unsigned k = 2; while (k < (unsigned) n) k <<= 1; return k; }

        void startFade (Voice& v)
        {
            if (v.wait > 0 || ! v.started) { freeVoice (v); return; }
            if (! v.fading) { v.fading = true; v.fadeStep = 1.0 / (0.005 * sr); }
        }
        void freeVoice (Voice& v)
        {
            if (v.mover >= 0) { moverUsed[v.mover] = false; v.mover = -1; }
            v.state = Voice::sFree;
        }

        Voice* slot()
        {
            if (activeCount() >= kMaxActive)
            {
                // steal: the oldest voice that sounds, is not fading and is older than 50 ms
                Voice* old = nullptr; const long minAge = (long) (0.05 * sr);
                for (auto& v : V)
                    if (v.state == Voice::sOn && ! v.fading && v.wait == 0 && v.started && v.age > minAge && (! old || v.age > old->age)) old = &v;
                if (! old) return nullptr;
                startFade (*old);
            }
            for (auto& v : V) if (v.state == Voice::sFree) return &v;
            return nullptr;
        }

        void spawnRel (const Voice& from, const Layer& L, long at)
        {
            if (L.rel < 0) return;
            Layer R = L; R.action = L.rel;
            Hit keep = from.h;
            Voice* v = spawn (from.pad, from.layer, R, L.rel, keep.vel, from.rng.s ^ 0x5bd1e995u, (int) std::min (at, (long) 1 << 30), -1, true);
            if (v) { v->h.az = keep.az; }
        }

        Voice* spawn (int pad, int layer, const Layer& L, int action, double vel, std::uint32_t seed, int offset, int note, bool isRel)
        {
            Voice* vp = slot();
            if (! vp) return nullptr;
            Voice& v = *vp;
            v.rng.seed (seed ? seed : 1u); v.nz.seed (v.rng.u32() | 1u);
            Rng& r = v.rng;
            const double vr = clampv ((double) L.vary, 0.0, 1.0);
            Hit& h = v.h;
            h.body = L.body; h.kind = L.kind; h.action = action; h.move = L.move;
            h.size = clampv (L.size + vr * 0.08 * r.sym(), 0.0f + 0.0, 1.0);
            h.effort = clampv (L.effort + vr * 0.15 * r.sym(), 0.0, 1.0);
            h.weight = clampv (L.weight + vr * 0.1 * r.sym(), 0.0, 1.0);
            h.wet = clampv (L.wet + vr * 0.1 * r.sym(), 0.0, 1.0);
            h.dist = clampv ((double) L.dist, 0.0, 1.0);
            h.vel = clampv (vel, 0.0, 1.0);
            h.pitch = clampv (L.pitch + vr * 1.2 * r.sym(), -14.0, 14.0);
            h.az = wrapDeg (L.az + vr * 12.0 * r.sym());
            h.lvl = clampv ((double) L.lvl, 0.0, 1.5) * std::pow (10.0, vr * 2.0 * r.sym() / 20.0);
            if (h.body == bWings && action == Wings::aFlyby && h.move == 0) h.move = 1;   // a fly-by always passes
            double len = 1.0;
            switch (h.body)
            {
                case bWings:  v.w.init (h, mrate, r, len); break;
                case bClaws:  v.c.init (h, mrate, r, len); break;
                case bScales: v.s.init (h, mrate, r, len); break;
                case bChitin: v.ch.init (h, mrate, r, len); break;
                case bBone:   v.b.init (h, mrate, r, len); break;
                default:      v.f.init (h, mrate, r, len); break;
            }
            v.state = Voice::sOn; v.pad = pad; v.layer = layer; v.note = note;
            v.loop = ! isRel && isLoop (h.body, action); v.rel = v.loop ? L.rel : -1;
            v.released = false; v.fading = false; v.started = false; v.fade = 1.0; v.relAt = -1; v.age = 0; v.life = 0;
            const double dms = clampv ((double) L.dly, 0.0, 2000.0) * (1.0 + 0.15 * vr * r.sym());
            v.wait = (long) offset + (long) std::lround (dms * 0.001 * sr);
            v.gain = h.lvl * (0.3 + 0.7 * h.vel);
            // space
            v.r0 = 1.5 * std::pow (40.0, h.dist);
            v.passT = std::max (0.3, v.passSeconds());
            v.speed = h.body == bWings ? 6.0 + 22.0 * h.effort * (0.4 + 0.6 * h.size) : 1.5 + 4.0 * h.effort;
            v.mover = -1; v.maxDly = 0.0;
            if (isPass (h.move))
                for (int k = 0; k < kMovers; ++k) if (! moverUsed[k]) { moverUsed[k] = true; v.mover = k; break; }
            if (v.mover >= 0) { for (auto& d : movers[v.mover].d) { d.w = 0; } v.maxDly = movers[v.mover].d[0].maxDelay(); clearMover (v.mover); }
            v.dly = 0.0; v.dlyStep = 0.0; v.tail = 0;
            v.mph = 0; v.mlife = 0; for (auto& hh : v.hist) for (auto& x : hh) x = 0.0;
            for (auto& a : v.air) a.y = 0.0;
            for (int c = 0; c < kMaxCh; ++c) { v.gm[c] = v.gl[c] = v.gr[c] = 0.0; v.dgm[c] = v.dgl[c] = v.dgr[c] = 0.0; }
            v.send = 0.0; v.dsend = 0.0; v.sub = 0.0; v.dsub = 0.0;
            space (v, true);
            return &v;
        }
        void clearMover (int k) { for (auto& d : movers[k].d) if (d.b) std::fill (d.b, d.b + d.m + 1, 0.0f); }

        // where the voice is now: gains ramp to their targets over the next kCR samples
        void space (Voice& v, bool jump)
        {
            const double t = (double) v.life / sr;
            double az = 0.0, r = v.r0;
            path (v.h.move, t, v.passT, v.speed, v.r0, az, r);
            az = wrapDeg (v.h.az + az);
            v.azNow = az; v.rNow = r;
            const double g = std::pow (1.5 / std::max (1.5, r), 0.85) * v.gain;
            v.lvlNow = g;
            const double spread = 0.05 + 0.25 * v.h.dist;
            double pm[kMaxCh], pl[kMaxCh], pr[kMaxCh];
            panTo (fmt, az, spread, pm);
            const double wide = 30.0 + 25.0 * (1.0 - v.h.dist);
            panTo (fmt, az - wide, spread, pl); panTo (fmt, az + wide, spread, pr);
            const double fc = 20000.0 / (1.0 + r / 12.0);
            for (auto& a : v.air) a.setHz (sr, fc);
            const double sendT = (0.1 + 0.8 * v.h.dist) * std::sqrt (g * v.gain) ;
            const double subT = g;
            double dT = 0.0;
            if (v.mover >= 0) dT = clampv ((r - v.r0) / 343.0 * sr, 0.0, v.maxDly);
            if (jump)
            {
                for (int c = 0; c < kMaxCh; ++c) { v.gm[c] = pm[c] * g; v.gl[c] = pl[c] * g; v.gr[c] = pr[c] * g; v.dgm[c] = v.dgl[c] = v.dgr[c] = 0.0; }
                v.send = sendT; v.dsend = 0.0; v.sub = subT; v.dsub = 0.0; v.dly = dT; v.dlyStep = 0.0;
            }
            else
            {
                const double k = 1.0 / kCR;
                for (int c = 0; c < kMaxCh; ++c) { v.dgm[c] = (pm[c] * g - v.gm[c]) * k; v.dgl[c] = (pl[c] * g - v.gl[c]) * k; v.dgr[c] = (pr[c] * g - v.gr[c]) * k; }
                v.dsend = (sendT - v.send) * k; v.dsub = (subT - v.sub) * k;
                // the travel delay glides; its rate is held under 0.5 (a source can not pass faster than half the speed of sound)
                v.dlyStep = clampv ((dT - v.dly) * k, -0.5, 0.5);
            }
        }

        template <class M>
        void runModel (Voice& v, M& m, int i0)
        {
            const Layout& Lo = layout (fmt);
            const int nc = Lo.n;
            Mover* mv = v.mover >= 0 ? &movers[v.mover] : nullptr;
            for (int i = i0; i < kBlk; ++i)
            {
                if (v.relAt == 0 && ! v.released) { v.released = true; m.release(); }
                if (v.relAt >= 0) --v.relAt;
                double y[4] = { 0.0, 0.0, 0.0, 0.0 };
                const bool done = v.tail > 0 || m.done();
                if (mdec == 1)
                {
                    if ((v.life & (kCR - 1)) == 0) { m.ctl (v.rng); space (v, false); }
                    if (! done) m.tick (v.rng, v.nz, y);
                }
                else
                {
                    if ((v.life & (kCR - 1)) == 0) space (v, false);
                    if (v.mph == 0)
                    {
                        // one model sample, into the interpolator's history
                        double ym[4] = { 0.0, 0.0, 0.0, 0.0 };
                        if (! done) { if ((v.mlife & (kCR - 1)) == 0) m.ctl (v.rng); m.tick (v.rng, v.nz, ym); ++v.mlife; }
                        for (int c = 0; c < 4; ++c) { for (int j = Voice::kIT - 1; j > 0; --j) v.hist[c][j] = v.hist[c][j - 1]; v.hist[c][0] = ym[c]; }
                    }
                    const double* hp_ = ih[v.mph];
                    for (int c = 0; c < 4; ++c) { double a = 0.0; for (int j = 0; j < Voice::kIT; ++j) a += hp_[j] * v.hist[c][j]; y[c] = a; }
                    if (++v.mph >= mdec) v.mph = 0;
                }
                if (done && v.tail == 0) v.tail = (mv ? (int) std::ceil (v.dly) + kCR + 2 : 1) + (mdec > 1 ? mdec * Voice::kIT : 0);
                // the voice's fade (steal, panic)
                if (v.fading) { v.fade -= v.fadeStep; if (v.fade <= 0.0) { v.fade = 0.0; } }
                const double fg = v.fade;
                double a0 = v.air[0].lp (y[0]) * fg, a1 = v.air[1].lp (y[1]) * fg, a2 = v.air[2].lp (y[2]) * fg, a3 = y[3] * fg;
                if (! (std::isfinite (a0) && std::isfinite (a1) && std::isfinite (a2) && std::isfinite (a3))) { a0 = a1 = a2 = a3 = 0.0; v.fade = 0.0; v.fading = true; }
                if (mv)
                {
                    mv->d[0].write (a0); mv->d[1].write (a1); mv->d[2].write (a2); mv->d[3].write (a3);
                    v.dly += v.dlyStep;
                    const double d = clampv (v.dly, 0.0, v.maxDly);
                    a0 = mv->d[0].read (d); a1 = mv->d[1].read (d); a2 = mv->d[2].read (d); a3 = mv->d[3].read (d);
                }
                for (int c = 0; c < nc; ++c)
                {
                    v.gm[c] += v.dgm[c]; v.gl[c] += v.dgl[c]; v.gr[c] += v.dgr[c];
                    if (c == Lo.lfe) continue;
                    const double o = a0 * v.gm[c] + a1 * v.gl[c] + a2 * v.gr[c];
                    bus[i][c] += o; snd[i][c] += o * v.send;
                }
                v.send += v.dsend; v.sub += v.dsub;
                subBus[i] += a3 * v.sub;
                // the sub emitter also sounds in the mains, where it was (the LFE only adds to it)
                if (a3 != 0.0)
                {
                    const double k = a3 * 0.7 / std::max (1e-9, std::sqrt (sumSq (v.gm, nc, Lo.lfe))) * v.sub;
                    for (int c = 0; c < nc; ++c) if (c != Lo.lfe) bus[i][c] += k * v.gm[c];
                }
                ++v.life; ++v.age;
                if (v.tail > 0 && --v.tail == 0) { freeVoice (v); return; }
                if (v.fading && v.fade <= 0.0) { freeVoice (v); return; }
            }
        }
        static double sumSq (const double* g, int nc, int lfe) { double s = 0.0; for (int c = 0; c < nc; ++c) if (c != lfe) s += g[c] * g[c]; return s; }

        void runVoice (Voice& v)
        {
            if (v.wait >= kBlk) { v.wait -= kBlk; if (v.relAt >= 0) v.relAt = std::max (0L, v.relAt - kBlk); return; }
            const int i0 = (int) v.wait; v.wait = 0;
            if (v.relAt >= 0) v.relAt = std::max (0L, v.relAt - i0);
            if (! v.started) { v.started = true; space (v, true); }
            switch (v.h.body)
            {
                case bWings:  runModel (v, v.w, i0); break;
                case bClaws:  runModel (v, v.c, i0); break;
                case bScales: runModel (v, v.s, i0); break;
                case bChitin: runModel (v, v.ch, i0); break;
                case bBone:   runModel (v, v.b, i0); break;
                default:      runModel (v, v.f, i0); break;
            }
        }

        void setFilters (bool force)
        {
            const double hz = 10.0 * std::pow (20.0, clampv (ms.cut, 0.0, 1.0));
            if (force || std::abs (hz - cutHz) > 0.05) { cutHz = hz; for (auto& z : hp) z.hp (sr, hz, 0.707); }
            if (force) { lfeLP[0].lp (sr, 120.0, 0.707); lfeLP[1].lp (sr, 120.0, 0.707); lfeHP.hp (sr, 16.0, 0.707); for (auto& z : toneLP) z.setHz (sr, 700.0); }
            const double tilt = (clampv (ms.tone, 0.0, 1.0) - 0.5) * 2.0;
            gHi = std::pow (10.0, 3.0 * tilt / 20.0); gLo = 1.0 / gHi;
            hall.set (clampv (ms.hsize, 0.0, 1.0));
        }

        void master()
        {
            const Layout& Lo = layout (fmt);
            const int nc = Lo.n, lfe = Lo.lfe;
            const double a = 1.0 - std::exp (-1.0 / (0.02 * sr));
            if (snap) { ms = p; setFilters (true); snap = false; }
            double fr[kMaxCh];
            for (int i = 0; i < kBlk; ++i)
            {
                ms.hall += (p.hall - ms.hall) * a; ms.hsize += (p.hsize - ms.hsize) * a; ms.drive += (p.drive - ms.drive) * a;
                ms.tone += (p.tone - ms.tone) * a; ms.cut += (p.cut - ms.cut) * a; ms.width += (p.width - ms.width) * a;
                ms.vol += (p.vol - ms.vol) * a; ms.lfe += (p.lfe - ms.lfe) * a;
                ms.weight += (p.weight - ms.weight) * a; ms.smash += (p.smash - ms.smash) * a; ms.punch += (p.punch - ms.punch) * a;
                if ((bc++ & (kCR - 1)) == 0) { setFilters (false); hall.blk(); heft.update (ms.smash); }
                const double* S = snd[i];
                for (int c = 0; c < kMaxCh; ++c) fr[c] = c < nc && c != lfe ? bus[i][c] : 0.0;
                const double rv = ms.hall * 1.4; const double* o = hall.o;
                if (nc == 2)
                {
                    hall.run (S[0], S[1], S[0], S[1]);
                    fr[0] += (o[0] + o[2] + o[4] + o[6]) * 0.5 * rv; fr[1] += (o[1] + o[3] + o[5] + o[7]) * 0.5 * rv;
                }
                else if (nc == 6)
                {
                    const double c2 = S[2] * 0.5; hall.run (S[0] + c2, S[1] + c2, S[4], S[5]);
                    fr[0] += (o[0] + o[4]) * 0.7 * rv; fr[1] += (o[1] + o[5]) * 0.7 * rv; fr[2] += (o[0] - o[1]) * 0.15 * rv;
                    fr[4] += (o[2] + o[6]) * 0.7 * rv; fr[5] += (o[3] + o[7]) * 0.7 * rv;
                }
                else
                {
                    const double c2 = S[2] * 0.5;
                    hall.run (S[0] + c2 + S[4] * 0.5, S[1] + c2 + S[5] * 0.5, S[6] + S[4] * 0.5, S[7] + S[5] * 0.5);
                    fr[0] += (o[0] + o[4]) * 0.7 * rv; fr[1] += (o[1] + o[5]) * 0.7 * rv; fr[2] += (o[0] - o[1]) * 0.15 * rv;
                    fr[4] += (o[2] - o[4]) * 0.7 * rv; fr[5] += (o[3] - o[5]) * 0.7 * rv;
                    fr[6] += (o[2] + o[6]) * 0.7 * rv; fr[7] += (o[3] + o[7]) * 0.7 * rv;
                }
                // 0.6.0: the Weight under the front speakers (its body reaches the LFE through them)
                heft.weight (fr, nc, lfe, ms.weight);
                // tone (a tilt around 700 Hz), drive, then the low cut (after the drive, so the drive leaves no DC)
                const double drv = 1.0 + ms.drive * 6.0, dw = sstep (ms.drive / 0.05), mk = 1.0 + ms.drive * 0.8;
                for (int c = 0; c < nc; ++c)
                {
                    if (c == lfe) continue;
                    double x = fr[c];
                    const double lo = toneLP[c].lp (x); x = lo * gLo + (x - lo) * gHi;
                    x = x + dw * (std::tanh (drv * x) / drv * mk - x);
                    fr[c] = hp[c].run (x);
                }
                heft.smash (fr, nc, lfe);
                // width on the front pair
                { const double wd = ms.width * 1.6, mi = (fr[0] + fr[1]) * 0.5, si = (fr[0] - fr[1]) * 0.5 * wd; fr[0] = mi + si; fr[1] = mi - si; }
                const double vol = ms.vol * heft.punch (fr, nc, ms.punch) * 0.8;   // 0.6.0: Weight, Smash and Punch add about 2 dB, taken back here
                for (int c = 0; c < nc; ++c) fr[c] *= vol;
                if (lfe >= 0)
                {
                    double s = 0.0; for (int c = 0; c < nc; ++c) if (c != lfe) s += fr[c];
                    const double x = subBus[i] * 1.4 * vol + s * 0.1;
                    fr[lfe] = lfeHP.run (lfeLP[0].run (lfeLP[1].run (x))) * ms.lfe * 1.5;
                }
                bool bad = ! heft.finite(); for (int c = 0; c < nc; ++c) if (! std::isfinite (fr[c])) bad = true;
                if (bad) { for (int c = 0; c < nc; ++c) fr[c] = 0.0; hall.clear(); heft.clear(); for (auto& z : hp) z.clear(); for (auto& z : toneLP) z.y = 0.0; for (auto& z : lfeLP) z.clear(); lfeHP.clear(); }
                lim.run (fr, nc);
                for (int c = 0; c < kMaxCh; ++c)
                {
                    const double y = c < nc ? fr[c] : 0.0;
                    outBlk[i][c] = y;
                    peak[c] = std::max (peak[c], (float) std::abs (y));
                }
            }
        }
    };
}
