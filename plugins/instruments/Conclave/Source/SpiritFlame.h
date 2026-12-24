#pragma once

// Conclave, Flame: four operators bending each other's phase, 2x or more, 32-bit phase, eight band-limited waves, an envelope per operator.
//
// How it stays clean: once a block the engine follows the highest line each operator can produce through the algorithm and holds the depths down where a line
// would fold back into the band; the waves lose their upper partials the same way. Low and middle notes are not touched by this.
//
// Algorithms (4 > 3 means operator 4 bends operator 3; the last ones are heard):  0: 4>3>2>1   1: (3+4)>2>1   2: 4>3>1, 2>1   3: 4>(2+3)>1   4: (2+3+4)>1
// 5: 4>3, 2>1   6: 4>3>2, 1   7: 4>(1,2,3)   8: 4>3, 2, 1   9: 4>3>(1,2)   10: 4, 3, 2, 1.  Feedback bends the last operator that is turned up.
//
// Dials: a heard operator's Level is its loudness (square law), a bending one's is its depth together with Depth (both at 100 % = 12.6 radians).
// Key damp takes depth away above C3: at 100 % half of it per octave.
//
// Options: 0 algorithm, 1 and 2 waves, 3 bits each (option 1: operators 1 and 2, option 2: operators 3 and 4; see kWaveName), 3 phase reset (1 = every note starts
// at phase 0; 0 = at a place of its own, the same for all four, so the tone does not change), 4 fixed-pitch bits (bit 0 = operator 1: its Ratio x 100 Hz),
// 6 to 9 Fine of operators 1 to 4, -100..100 ct.
//
// LayerData::opEnv: no points = always full. x is time, seconds = 10 x^3; y is level (heard: squared). With three points or more the last stretch is the
// release: the envelope waits at the point before it until the key comes up. With two it runs through and stays. envSeconds and envLevel serve the window too.

#include "ConclaveSimd.h"
#include "SpiritIdol.h"

namespace cnc
{
    // Every plain value that belongs to one note. start() replaces it whole, so a used object cannot differ from a fresh one.
    struct FlameNote { int fading = 0; bool first = true, fmSeen = false, zeroStart = false; float place = 0, pendVel = -1, kept = 1; std::array<float, 4> shown {}, shownRatio {}; };

    class SpiritFlame : public Spirit, private FlameNote
    {
    public:
        static constexpr int kAlgos = 11, kWaves = 8;
        static const char* waveName (int i) { static const char* const n[kWaves] = { "Sine", "Triangle", "Saw", "Square", "Half", "Rectified", "Organ", "Pulse" }; return n[i & 7]; }
        static unsigned bends (int algo, int op) { static const std::uint8_t m[kAlgos][4] = { { 2, 4, 8, 0 }, { 2, 12, 0, 0 }, { 6, 0, 8, 0 }, { 6, 8, 8, 0 }, { 14, 0, 0, 0 }, { 2, 0, 8, 0 }, { 0, 4, 8, 0 }, { 8, 8, 8, 0 }, { 0, 0, 8, 0 }, { 4, 4, 8, 0 }, { 0, 0, 0, 0 } }; return m[algo][op]; }   // bit k: operator k bends `op`
        static unsigned heard (int algo) { static const std::uint8_t c[kAlgos] = { 1, 1, 1, 1, 1, 5, 3, 7, 7, 3, 15 }; return c[algo]; }
        static float envSeconds (float x) { return 10.0f * x * x * x; }
        static float envLevel (const Curve<8>& c, float t, float upAt, float levelAtUp)     // t: seconds since the start; upAt: when the key came up, < 0 while held
        {
            if (c.n <= 0) return 1;
            if (c.n == 1) return c.p[0].y;
            const int rel = c.n >= 3 ? c.n - 2 : -1;
            auto seg = [&] (int i, float from, float u) { const auto& a = c.p[(size_t) i]; const auto& b = c.p[(size_t) i + 1]; const float k = osc::clampf (a.bend, -1, 1) * 5; u = osc::clampf (u, 0, 1); const float s = std::fabs (k) < 0.01f ? u : (1 - osc::exp2f_ (-k * u)) / (1 - osc::exp2f_ (-k)); return from + (b.y - from) * s; };
            if (rel >= 0 && upAt >= 0) { const float len = std::max (0.002f, envSeconds (c.p[(size_t) rel + 1].x) - envSeconds (c.p[(size_t) rel].x)); return seg (rel, levelAtUp, (t - upAt) / len); }
            const int last = rel >= 0 ? rel : c.n - 1; for (int i = 0; i < last; ++i) { const float a = envSeconds (c.p[(size_t) i].x), b = envSeconds (c.p[(size_t) i + 1].x); if (t < b) return t < a ? c.p[0].y : seg (i, c.p[(size_t) i].y, (t - a) / std::max (0.0005f, b - a)); }
            return c.p[(size_t) last].y;
        }

        void prepare (double sampleRate, int oversample) override
        {
            sr = sampleRate > 1000 ? sampleRate : 48000; os = oversample >= 8 ? 8 : oversample >= 4 ? 4 : 2; w = &waves(); osc::tapsLast(); osc::tapsFirst(); osc::twiddle(); osc::upTaps();
            life.prepare (sr); tap.sr = sr; fadeLen = std::max (8, (int) (0.0025 * sr)); start ({}, nullptr, 1);
        }
        void start (const NoteInfo& ni, const LayerData* layer, std::uint32_t seed) override
        {
            static_cast<FlameNote&> (*this) = FlameNote(); cur = Set(); info = ni; ld = layer; rng.seed (seed); main = Core(); ghost = Core(); up.reset(); guard.reset(); life.start(); tap.reset(); place = rng.uni(); for (auto& d : drift) d.start (rng);
        }
        void release() override { life.released = true; main.up = main.t; for (int k = 0; k < 4; ++k) main.atUp[k] = main.env[k]; }
        void choke() override { life.choke (false); }
        bool silent() const override { return life.released && life.still(); }
        unsigned accepts() const override { return acStrike | acFM; }
        void bands (float out[kBands]) const override { tap.bands (out); }

        void render (SpiritBlock& b) override
        {
            using namespace osc; Set t; const float hz = clampf (b.pitchHz[kBlock - 1], 1.0f, (float) (0.45 * sr));
            t.algo = std::max (0, std::min (kAlgos - 1, (int) (clampf (b.opt[0], 0, 10) + 0.5f))); const int wv = (int) (clampf (b.opt[1], 0, 63) + 0.5f) | ((int) (clampf (b.opt[2], 0, 63) + 0.5f) << 6), fixed = (int) (clampf (b.opt[4], 0, 15) + 0.5f);
            const float dr = clampf (b.dial[10], 0, 20) / 1200.0f, over = std::max (0.0f, std::log2 (hz / 130.81f)), damp = exp2f_ (-over * clampf (b.dial[11], 0, 100) * 0.01f), depth = clampf (b.dial[4], 0, 100) * 0.01f; const unsigned out = heard (t.algo);
            float f[4], lev[4]; const float isr = (float) (1.0 / sr);
            for (int k = 0; k < 4; ++k)
            {
                const float r = clampf (b.dial[6 + k], 0.25f, 32) * exp2f_ (clampf (b.opt[6 + k], -100, 100) / 1200.0f + dr * drift[(size_t) k].step (rng, (float) ((0.5 + 0.13 * k) * kBlock / sr)));
                t.fixed[k] = (fixed >> k) & 1; t.ratio[k] = r; f[k] = (t.fixed[k] ? r * 100.0f : r * hz) * isr; const float l = clampf (b.dial[k], 0, 100) * 0.01f; lev[k] = l * l; t.wave[k] = (wv >> (3 * k)) & 7;
                if (out >> k & 1) t.level[k] = lev[k] * fadeHigh (f[k] * (float) sr, sr); else t.level[k] = 0;
                t.index[k] = (out >> k & 1) ? 0.0f : lev[k] * depth * damp * 2.0f;                                     // cycles; 2 = 12.6 radians
            }
            // Feedback goes to the last operator that sounds; the share moves over smoothly while one is being turned up.
            { float left = 1; for (int k = 3; k >= 0; --k) { const float sh = k == 0 ? left : left * smooth01 (lev[k] * 60.0f); t.share[k] = sh; left -= sh; } const float fb = clampf (b.dial[5], 0, 100) * 0.01f; for (int k = 0; k < 4; ++k) t.fb[k] = t.share[k] * (fb < 0.7f ? 1.36f * fb : 0.952f + 1.8f * (fb - 0.7f)) * 0.159154943f; }
            fmSeen = fmSeen || b.fm != nullptr; float fmOs[kBlock * kMaxOs]; const float* fm = nullptr;
            if (fmSeen) { static const float zero[kBlock] {}; up.run (b.fm ? b.fm : zero, fmOs, kBlock, os); guard.read (b.fm, kBlock); guard.hold (fmOs, kBlock * os, os, 2 * std::max (f[0], std::max (f[1], f[2]))); for (int i = 0; i < kBlock * os; ++i) fmOs[i] *= kFmCycles; fm = fmOs; }
            keepClean (t, f, fmSeen ? guard.index() * guard.gain : 0.0f, guard.speed());
            zeroStart = b.opt[3] >= 0.5f && ! (info.unisonCount > 1 && info.unison > 0);        // the copies of a unison never all start together
            if (first) main.begin (zeroStart ? 0.0f : place, t);

            float x[kBlock], g[kBlock]; int at = b.strikeAt >= 0 && b.strikeAt < kBlock ? b.strikeAt : -1; if (at >= 0) pendVel = b.strikeVel; int hitAt = -1; float hitVel = 0; const Set from = first ? t : cur; first = false;
            main.aim (*this, t); if (fading > 0) ghost.aim (*this, t);
            for (int i = 0; i < kBlock;)
            {
                if (pendVel >= 0 && (at < 0 || i >= at) && fading <= 0)
                {
                    ghost = main; main.restart (zeroStart ? 0.0f : place, t); main.t = -(float) i * isr; if (life.released) { main.up = 0; for (auto& q : main.atUp) q = 1; }
                    main.aim (*this, t); fading = fadeLen; hitAt = i; hitVel = pendVel; pendVel = -1; at = -1;
                }
                int e = kBlock; if (at > i) e = at; if (fading > 0) e = std::min (e, i + fading);
                run (main, b.pitchHz, from, t, fm, i, e, x);
                if (fading > 0) { run (ghost, b.pitchHz, from, t, fm, i, e, g); for (int k = i; k < e; ++k) { const float q = smooth01 (1.0f - (float) fading / (float) fadeLen); x[k] = x[k] * q + g[k] * (1 - q); --fading; } }
                i = e;
            }
            main.land(); ghost.land(); cur = t;
            for (int k = 0; k < 4; ++k) { shown[(size_t) k] = std::sqrt (lev[k]) * main.env[k]; shownRatio[(size_t) k] = f[k] * (float) sr / hz; }
            life.run (x, kBlock, hitAt, hitVel); tap.write (x, kBlock); for (int i = 0; i < kBlock; ++i) b.outL[i] = b.outR[i] = x[i];
        }

        void view (SpiritView& v) const override
        {
            v = SpiritView(); v.na = 128; tap.spectrum (v.a.data(), 128); v.np = 4; v.level = life.peak;
            for (int k = 0; k < 4; ++k) { v.pt[(size_t) k].x = shown[(size_t) k]; v.pt[(size_t) k].y = shownRatio[(size_t) k]; v.pt[(size_t) k].s = main.env[k]; v.pt[(size_t) k].t = (float) k; }
        }

        float depthKept() const { return kept; }                                             // 1 = nothing held back to stay clean

    private:
        static constexpr float kGain = 0.25f; static constexpr int kBits = 12, kSize = 1 << kBits, kLevels = 4;
        struct Waves                                                    // every wave with at most 9, 5, 3 and 1 partials; all peak at 1
        {
            float t[kWaves][kLevels][kSize + 1];
            static constexpr int top[kLevels] = { 9, 5, 3, 1 };
            Waves()
            {
                for (int wv = 0; wv < kWaves; ++wv) for (int l = 0; l < kLevels; ++l)
                {
                    double a[10] {}, b[10] {}; auto put = [&] (int h, double s, double c = 0) { b[h] = s; a[h] = c; };
                    switch (wv)
                    {
                        case 0: put (1, 1); break;
                        case 1: for (int h = 1; h <= 9; h += 2) put (h, (h & 2 ? -1.0 : 1.0) / (h * h)); break;
                        case 2: for (int h = 1; h <= 9; ++h) put (h, std::sin (osc::kPi * h / 10.0) / (osc::kPi * h / 10.0) / h); break;
                        case 3: for (int h = 1; h <= 9; h += 2) put (h, std::sin (osc::kPi * h / 11.0) / (osc::kPi * h / 11.0) / h); break;
                        case 4: put (1, 0.5); for (int h = 2; h <= 8; h += 2) put (h, 0, -2 / (osc::kPi * (h * h - 1.0))); break;            // half of a sine
                        case 5: for (int h = 1; h <= 9; ++h) put (h, 0, -4 / (osc::kPi * (4.0 * h * h - 1.0))); break;                         // all humps up
                        case 6: put (1, 1); put (2, 0.7); put (4, 0.5); put (8, 0.35); break;
                        default: for (int h = 1; h <= 9; ++h) put (h, 0, std::sin (osc::kPi * h / 10.0) / (osc::kPi * h / 10.0)); break;
                    }
                    double pk = 0; std::vector<double> x ((size_t) kSize); for (int i = 0; i < kSize; ++i) { double y = 0; for (int h = 1; h <= top[l]; ++h) y += b[h] * std::sin (2 * osc::kPi * h * i / kSize) + a[h] * std::cos (2 * osc::kPi * h * i / kSize); x[(size_t) i] = y; pk = std::max (pk, std::fabs (y)); }
                    if (l > 0 && wv != 0) pk = std::max (pk, std::sqrt (pk * scale[wv])); else scale[wv] = pk;     // the shorter ones stay near the level of the full one
                    for (int i = 0; i <= kSize; ++i) t[wv][l][i] = (float) (x[(size_t) (i & (kSize - 1))] / pk);
                    float st = 0; for (int i = 0; i < kSize; ++i) st = std::max (st, std::fabs (t[wv][l][i + 1] - t[wv][l][i]) * (float) (kSize / (2 * osc::kPi))); steep[wv][l] = std::max (1.0f, st);
                }
            }
            double scale[kWaves] {}; float steep[kWaves][kLevels] {};              // steep: the fastest rise, a sine = 1
        };
        static const Waves& waves() { static const Waves t; return t; }

        struct Set { int algo = 0, wave[4] {}; bool fixed[4] {}; float ratio[4] {}, level[4] {}, index[4] {}, fb[4] {}, share[4] {}; int mip[4] {}; };
        struct Core
        {
            std::uint32_t ph[4] {}; float y1[4] {}, y2[4] {}, env[4] { 1, 1, 1, 1 }, envTo[4] { 1, 1, 1, 1 }, atUp[4] { 1, 1, 1, 1 }, t = 0, up = -1; const float *tab[4] {}, *to[4] {}; osc::Down down;
            void begin (float p, const Set& s) { for (int k = 0; k < 4; ++k) { const double q = (double) p * (s.fixed[k] ? 1.0 : (double) std::floor (s.ratio[k] * 4 + 0.5f) * 0.25); ph[k] = (std::uint32_t) (std::int64_t) ((q - std::floor (q)) * 4294967296.0); } }
            void restart (float p, const Set& s) { const float *a[4], *b[4]; for (int k = 0; k < 4; ++k) { a[k] = tab[k]; b[k] = to[k]; } *this = Core(); for (int k = 0; k < 4; ++k) { tab[k] = a[k]; to[k] = b[k]; } begin (p, s); fresh = true; }
            void aim (const SpiritFlame& f, const Set& s)               // where this block ends: envelopes and waves
            {
                const float end = t + (float) (kBlock / f.sr); for (int k = 0; k < 4; ++k) { to[k] = f.w->t[s.wave[k]][s.mip[k]]; if (! tab[k]) tab[k] = to[k]; if (f.ld && f.ld->opEnv[(size_t) k].n > 0) { if (fresh) env[k] = envLevel (f.ld->opEnv[(size_t) k], std::max (0.0f, t), up, atUp[k]); envTo[k] = envLevel (f.ld->opEnv[(size_t) k], end, up, atUp[k]); } else env[k] = envTo[k] = 1; } fresh = false; tEnd = end;
            }
            void land() { for (int k = 0; k < 4; ++k) { env[k] = envTo[k]; tab[k] = to[k]; } t = tEnd; }
            bool fresh = true; float tEnd = 0;
        };

        // Follows the highest line (in cycles per sample) of each operator and lowers waves, feedback and depths until every heard one stays under the limit.
        // tieB, tieF: depth in radians and speed of a tie's FM on the heard operators.
        void keepClean (Set& t, const float* f, float tieB, float tieF)
        {
            const float lim = (float) os - 0.46f; const unsigned h = heard (t.algo); float fbk[4], dev[4], reach[4];
            auto lines = [] (float b) { if (b < 1.0e-3f) return 0.0f; const float c = std::cbrt (b); return b + (b < 1 ? 1.5f + 2.5f * c : 1 + 3 * c); };      // lines of index b down to -70 dB
            float cap[4] { 1.0e9f, 1.0e9f, 1.0e9f, 1.0e9f };                          // the index each operator may use, radians
            auto one = [&] (int k, int mip)
            {
                const float own = t.wave[k] == 0 ? 1.0f : (float) Waves::top[mip]; float d = f[k] * (1 + fbk[k]), top = f[k] * own; if (fbk[k] > 0.02f) top = std::max (top, f[k] * linesOf (fbk[k]));
                float far = 0, side = 0; const unsigned m = bends (t.algo, k);
                for (int j = k + 1; j < 4; ++j) if (m >> j & 1) { const float b = std::min (cap[j], t.index[j] * 6.2831853f); if (b < 1.0e-3f) continue; const float st = w->steep[t.wave[j]][t.mip[j]], x = own * b; far += x * st * dev[j] + (lines (x) - x) * std::max (dev[j], 0.6f * f[j] * (t.wave[j] == 0 ? 1.0f : (float) Waves::top[t.mip[j]])); d += b * st * dev[j]; side = std::max (side, reach[j]); }
                if ((h >> k & 1) && tieB > 1.0e-3f) { far += lines (own * tieB) * tieF; d += tieB * tieF; }
                dev[k] = d; reach[k] = std::max (top + far, side > 0 ? side + f[k] * own : 0.0f);
            };
            for (int k = 3; k >= 0; --k)
            {
                if (f[k] > 0.8f * lim) t.index[k] = 0;
                int m = 0; for (;; ++m) { t.mip[k] = m; const float b = std::min (t.fb[k] * 6.2831853f, 1.49f), most = feedbackRoom (0.7f * lim / f[k]); fbk[k] = b > most && ! (b > 0.96f && f[k] < 0.01f) ? most : b; one (k, m); if (reach[k] <= lim || m == kLevels - 1) break; }     // above 70 % the noise of an overdriven operator is wanted, on low notes
                if (t.wave[k] == 0) t.mip[k] = 0;
                t.fb[k] = fbk[k] * 0.159154943f / w->steep[t.wave[k]][t.mip[k]];
            }
            // Too wide: every operator may spread its lines over the same number of cycles, as many as fit. Slow ones are left alone, fast ones give way.
            auto fits = [&] (float spread) { for (int k = 3; k >= 0; --k) { const float st = w->steep[t.wave[k]][t.mip[k]]; if (spread < 1.0e8f && t.index[k] > 0) cap[k] = osc::indexRoom (spread / f[k] + 0.35f) / st; one (k, t.mip[k]); if ((h >> k & 1) && t.level[k] > 0 && reach[k] > lim) return false; } return true; };
            kept = 1; if (! fits (1.0e9f)) { float lo = 0, hi = lim; for (int i = 0; i < 8; ++i) { const float m = 0.5f * (lo + hi); (fits (m) ? lo : hi) = m; } fits (lo); for (int k = 0; k < 4; ++k) { const float b = t.index[k] * 6.2831853f; if (b > cap[k]) { kept = std::min (kept, cap[k] / b); t.index[k] = cap[k] * 0.159154943f; } } }
        }
        static float feedbackRoom (float n)                                             // the feedback whose n-th line is 70 dB down
        {
            const float e = 5.5f / std::max (1.0f, n); float a = std::min (std::cbrt (3 * e), e + 1); for (int i = 0; i < 3; ++i) { const float h = std::tanh (a); a -= (a - h - e) / std::max (0.01f, h * h); } const float x = std::exp (a); return 2 / (x + 1 / x);
        }
        static float linesOf (float b) { b = std::min (b, 0.97f); const float a = std::log ((1 + std::sqrt (1 - b * b)) / b); return std::max (1.0f, 5.5f / std::max (1.0e-3f, a - std::tanh (a))); }

        void run (Core& c, const float* pitch, const Set& a, const Set& t, const float* fm, int i0, int i1, float* out)
        {
            float mix[kBlock * osc::kMaxOs]; int n = 0; const double k0 = 4294967296.0 / (sr * os); const unsigned h1 = heard (t.algo) | heard (a.algo); std::uint32_t inc[4]; const float *ta[4], *tb[4];
            // an algorithm change glides: each connection has its own depth, from the old set to the new one
            float m0[4][4], m1[4][4]; for (int k = 0; k < 4; ++k) for (int j = 0; j < 4; ++j) { m0[k][j] = (bends (a.algo, k) >> j & 1) ? a.index[j] : 0; m1[k][j] = (bends (t.algo, k) >> j & 1) ? t.index[j] : 0; }
            unsigned used = 0; for (int k = 0; k < 4; ++k) for (int j = k + 1; j < 4; ++j) if (m0[k][j] != 0 || m1[k][j] != 0) used |= 1u << k;
            const bool turn = c.tab[0] != c.to[0] || c.tab[1] != c.to[1] || c.tab[2] != c.to[2] || c.tab[3] != c.to[3]; for (int k = 0; k < 4; ++k) { ta[k] = c.tab[k]; tb[k] = c.to[k]; }
            auto look = [] (const float* s, std::uint32_t p) { const std::uint32_t i = p >> (32 - kBits); const float f = (float) (p & ((1u << (32 - kBits)) - 1)) * (1.0f / (float) (1u << (32 - kBits))); return s[i] + (s[i + 1] - s[i]) * f; };
            auto cyc = [] (float x) { return (std::uint32_t) (std::int64_t) (x * 4294967296.0f); };
            for (int i = i0; i < i1; ++i)
            {
                using spec::V4; const float f = (float) (i + 1) / kBlock; const double hz = osc::clampf (pitch[i], 1.0f, (float) (0.45 * sr)), most = 0.49 * os * sr; float lv[4], mm[4][4], fb[4]; const V4 ff = V4::all (f);
                for (int k = 0; k < 4; ++k) { const double r = a.ratio[k] + (t.ratio[k] - a.ratio[k]) * f; inc[k] = (std::uint32_t) (std::int64_t) (std::min (most, (t.fixed[k] ? 100.0 : hz) * r) * k0); }
                auto go = [&] (const float* from, const float* to) { const V4 x = V4::at (from); return x + (V4::at (to) - x) * ff; };
                const V4 en = go (c.env, c.envTo); (go (a.level, t.level) * en * en).to (lv); (go (a.fb, t.fb) * V4::all (0.5f)).to (fb);
                for (int k = 0; k < 3; ++k) if (used >> k & 1) (go (m0[k], m1[k]) * en).to (mm[k]);
                for (int o = 0; o < os; ++o, ++n)
                {
                    float y[4], sum = 0; const float tie = fm ? fm[i * os + o] : 0.0f;
                    for (int k = 3; k >= 0; --k)
                    {
                        float p = fb[k] * (c.y1[k] + c.y2[k]); if (used >> k & 1) for (int j = k + 1; j < 4; ++j) p += mm[k][j] * y[j]; if (h1 >> k & 1) p += tie;
                        const std::uint32_t q = c.ph[k] + cyc (p); float v = look (ta[k], q); if (turn) v += (look (tb[k], q) - v) * f;
                        c.ph[k] += inc[k]; y[k] = v; c.y2[k] = c.y1[k]; c.y1[k] = v; sum += lv[k] * v;
                    }
                    mix[n] = kGain * sum;
                }
            }
            c.down.run (mix, out + i0, i1 - i0, os);
        }

        double sr = 48000; int os = 2, fadeLen = 120; const Waves* w = nullptr; NoteInfo info; const LayerData* ld = nullptr; osc::Rng rng; osc::Life life; osc::Tap tap; osc::UpFm up; osc::FmGuard guard; std::array<osc::Wander, 4> drift;
        Core main, ghost; Set cur;
    };
}
