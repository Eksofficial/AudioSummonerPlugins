#pragma once
// Cabal: modulators and the matrix (brief, section 7). Plain C++, no allocation, no locks. Everything repeats from its seed and from the beat clock.
//
// How to run it. Once per control tick (16 samples up to 48 kHz, 32 above) on ONE fixed grid: ModShared::setTransport when the host says something new, ModShared::tick, then every
// ModVoice::tick. All values are those at the END of the tick, so ramp from the last value to value() over its samples. A tick of 0 samples gives the values at the start of a note.
//
// Sources: velocity, pressure, slide, wheel, envelopes, layers and macros run 0..1; key is (note - 60) / 60; LFOs and random run -1..1; steps 0..1, or -1..1 with Both ways.
// A row: u = the source as 0..1 (two-sided sources: (s + 1) / 2) > drawn curve, else the bend > low + (high - low) u + offset > as it is, or 2 v - 1 when `both` > x via > x amount.
//   So `both` alone decides whether a row pushes one way or both: the window should tick it when an LFO, random or key is dropped on a dial.
//   via runs 0..1 (two-sided sources again (s + 1) / 2, then its curve); viaDepth 100 = all of it, 0 = the via does nothing.
//   Row units: low, high, offset, viaDepth in %, bend -1..1, rise and fall in seconds (95 % of the way there).
//   Row::shared: one rise and fall for all notes instead of one per note. The newest note steers it, it carries on from note to note, and every note hears the same value.
//   Without a rise or a fall there is nothing to share and each note keeps its own value. When the newest note is gone the next newest takes over.
// Rows add up in the control's normalised space (0..1 along the dial) and are clipped there. A row can aim at any control, also at a modulator's own dials and at another row's amount;
// those take effect one tick later. A rate of a shared LFO cannot differ per voice and takes no rows. Shared random and steps take the newest note's rows, a tick later (routable() says
// which of their settings can be moved); a rate that is moved runs the sequence on or back from where it is, without jumps.
// Drawn envelopes (2 to 8 points): the last point is the end of the release, the one before it is where a held note waits. The way there takes Attack + Hold + Decay, the last stretch Release.
#include "CabalState.h"
#include "CabalView.h"
#include "CabalPlant.h"
#include "CabalSimd.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace cnc
{
    namespace md
    {
        inline float clip01 (float x) { return x < 0 ? 0.0f : x > 1 ? 1.0f : x; }
        inline double frac (double x) { if (! (std::fabs (x) < 1.0e15)) return x - std::floor (x); const double k = (double) (std::int64_t) x; return x < k ? x - (k - 1) : x - k; }       // floor() is a call on plain x64
        inline std::uint32_t hash (std::uint32_t a, std::uint32_t b, std::uint32_t c = 0)
        { std::uint32_t h = a * 0x9e3779b1u ^ (b + 0x7f4a7c15u) * 0x85ebca77u ^ (c + 0x165667b1u) * 0xc2b2ae3du; h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15; return h; }
        inline float hash01 (std::uint32_t a, std::uint32_t b, std::uint32_t c = 0) { return (float) (hash (a, b, c) >> 8) * (1.0f / 16777216.0f); }
        // names::rate and names::feel to beats (quarter notes, 4/4): 0 = 1/64 ... 6 = 1 bar ... 11 = 32 bars
        inline double rateBeats (int rate, int feel = 0) { return 0.0625 * (double) (1 << std::min (11, std::max (0, rate))) * (feel == 1 ? 2.0 / 3.0 : feel == 2 ? 1.5 : 1.0); }
        // 0..1 to 0..1; b -1..1, above 0: fast first, then slow; below 0 the other way
        inline float bend (float x, float b) { x = clip01 (x); const float a = 6 * std::min (1.0f, std::max (-1.0f, b)); return std::fabs (a) < 0.01f ? x : (1 - std::exp (-a * x)) / (1 - std::exp (-a)); }
        template <int N> float curveAt (const Curve<N>& c, float x)
        {
            const int n = std::min (N, c.n); if (n <= 0) return x; if (x <= c.p[0].x) return c.p[0].y;
            for (int i = 0; i + 1 < n; ++i) { const auto& a = c.p[(size_t) i]; const auto& b = c.p[(size_t) i + 1]; if (x < b.x) return a.y + (b.y - a.y) * bend ((x - a.x) / std::max (1.0e-6f, b.x - a.x), a.bend); }
            return c.p[(size_t) n - 1].y;
        }
        inline float sine (double ph) { float x = (float) (ph - std::floor (ph + 0.5)); x = x > 0.25f ? 0.5f - x : x < -0.25f ? -0.5f - x : x; const float z = x * x; return x * (6.28318531f + z * (-41.3417023f + z * (81.6052492f + z * (-76.7058597f + z * 42.0586940f)))); }
        inline bool twoSided (int s, const State& st) { return s == mKey || s == mFlyAngle || (s >= mLfo1 && s < mSeq1) || (s >= mSeq1 && s < mLayer1 && st.get (seqS (s - mSeq1, qBoth)) > 0.5f); }
        // Modulation amount reaches the rows a modulation preset owns: not those of the macro knobs, the gesture and the flight
        inline bool scaled (const Row& r) { return ! (r.source >= mMacro1 && r.source <= mFlyCloseness); }
        inline bool rowLives (const Row& r, const State& st)   // does the target exist with the engine that is loaded?
        {
            if (! (r.source > 0 && r.source < kSources && r.dest >= 0 && r.dest < kNumControls && routable (r.dest))) return false;
            int l = -1; if (r.dest < pFilters) { if ((r.dest - pLayers) % kLayerP < kDials) l = (r.dest - pLayers) / kLayerP; }
            else if (r.dest >= sLayers && r.dest < sFilters) { const int k = (r.dest - sLayers) % kLayerS; if (k >= sOpt && k < sOpt + kOpts) l = (r.dest - sLayers) / kLayerS; }
            if (l < 0) return true;
            const int e = (int) st.get (layerS (l, sEngine)); return e != eEmpty && (r.engine < 0 || r.engine == e);   // engine: the one the row was made for, -1 = any
        }
    }

    namespace md
    {
        inline bool smoothsTogether (const Row& w) { return w.shared && (w.rise > 0.0005f || w.fall > 0.0005f); }
        inline float glide (float y, float to, const Row& w, float dt) { const float T = to > y ? w.rise : w.fall; return T > 0.0005f ? y + (to - y) * (1 - std::exp (-3 * dt / T)) : to; }   // 95 % of the way after the time
    }

    // ---------------------------------------------------------------- envelopes
    struct EnvSet { float delay = 0, attack = 0.002f, hold = 0, decay = 0.5f, sustain = 1, release = 0.2f, curve = 0.3f, vel = 0; bool loop = false, toZero = true; const Curve<8>* drawn = nullptr; };   // seconds; the rest 0..1, curve -1..1

    namespace md
    {
        template <class Get> EnvSet envSet (Get& get, int cDelay, int cA, int cHold, int cD, int cS, int cR, int cCurve, int cVel, int cSync, int cLoop, const Curve<8>& drawn, double bpm)
        {
            EnvSet e; const float t = get (cSync) > 0.5f ? (float) (60.0 / (bpm > 1 ? bpm : 120.0)) : 1.0f;
            e.delay = t * get (cDelay); e.attack = t * get (cA); e.hold = t * get (cHold); e.decay = t * get (cD); e.sustain = get (cS) * 0.01f; e.release = t * get (cR); e.curve = get (cCurve) * 0.01f; e.vel = get (cVel) * 0.01f;
            e.loop = get (cLoop) > 0.5f; e.drawn = drawn.n >= 2 ? &drawn : nullptr; return e;
        }
    }
    // The layer's amp settings; get (control) returns a control in its own unit (ModVoice::value fits)
    template <class Get> EnvSet ampEnvSet (Get&& get, int l, const State& st, double bpm)
    { return md::envSet (get, layerS (l, sDelay), layerP (l, lA), layerS (l, sHold), layerP (l, lD), layerP (l, lS), layerP (l, lR), layerS (l, sCurve), layerS (l, sVel), layerS (l, sAmpSync), layerS (l, sAmpLoop), st.env[0], bpm); }

    // One envelope, exact to the sample. set() any time (each tick), start(), release(), then render() for a gain per sample or advance() for the value after n samples.
    struct Env
    {
        enum Stage { off, sDelayS, sAttackS, sHoldS, sDecayS, sSustainS, sReleaseS };
        void prepare (double rate) { sr = rate; reset(); }
        void reset() { v = from = jump = 0; ph = 0; stage = off; gain = 1; x = 0; }
        void set (const EnvSet& e) { s = e; if (stage == off) return; }
        void start (float velocity, bool fromCurrent = true)   // 0..1. From where it is now, so that a restart does not click
        {
            const float g = 1 - md::clip01 (s.vel) * (1 - md::clip01 (velocity)); from = fromCurrent && g > 1.0e-4f ? std::min (1.0f, v * gain / g) : 0.0f; gain = g; v = from; ph = 0; x = 0; jump = 0;
            stage = s.delay > 0 ? sDelayS : sAttackS; if (stage == sAttackS && s.drawn) { jump = v - s.drawn->p[0].y; jumpLeft = jumpLen(); }
        }
        void release() { if (stage != off && stage != sReleaseS) { from = v; ph = 0; stage = sReleaseS; } }
        void kill() { v = 0; stage = off; }
        // the value after n more samples
        float advance (int n) { while (n > 0) { const int m = std::min (n, toEnd()); step (m); n -= m; } return value(); }
        void render (float* out, int n)
        {
            int i = 0; while (i < n)
            {
                const int m = std::min (std::min (n - i, 8), toEnd()); const float a = value(); step (m); const float d = (value() - a) / (float) m;
                for (int j = 0; j < m; ++j) out[i + j] = a + d * (float) (j + 1);
                i += m;
            }
        }
        float next() { float o; render (&o, 1); return o; }
        float value() const { return v * gain; }
        bool done() const { return stage == off; }
        bool releasing() const { return stage == sReleaseS || stage == off; }
        // For the window. x: with dials, the stage (0 delay, 1 attack, 2 hold, 3 decay, 4 sustain, 5 release) + how far through it; drawn, the x of the curve. y: the level.
        View::Cursor cursor() const { if (stage == off) return { 0, 0 }; if (s.drawn && stage != sDelayS) return { x, v }; return { (float) stage - 1 + (float) ph, v }; }

    private:
        float jumpLen() const { return (float) (0.003 * sr); }
        double length() const   // of the stage, in samples
        {
            switch (stage)
            {
                case sDelayS: return s.delay * sr;
                case sAttackS: return s.drawn ? std::max (0.001f, s.attack + s.hold + s.decay) * sr : std::max (0.0003f, s.attack) * sr;
                case sHoldS: return s.hold * sr;
                case sDecayS: return std::max (0.001f, s.decay) * sr;
                case sReleaseS: return std::max (0.001f, s.release) * sr;
                default: return 1.0e18;
            }
        }
        int toEnd() const { if (ph >= 1) return 1000000; const double left = (1 - ph) * length(); return left >= 1.0e6 ? 1000000 : std::max (1, (int) std::ceil (left - 1.0e-6)); }
        void go (Stage n) { stage = n; ph = 0; from = v; }
        void step (int m)
        {
            if (stage == off) return;
            const double len = length(); if (stage != sSustainS) ph = len > 0 ? ph + m / len : 1.0;
            const bool end = ph >= 1 - 1.0e-9; const float p = end ? 1.0f : (float) ph;
            if (s.drawn && (stage == sAttackS || stage == sSustainS || stage == sHoldS || stage == sDecayS || stage == sReleaseS)) { stepDrawn (m, p, end); return; }
            switch (stage)
            {
                case sDelayS: v = from * std::max (0.0f, 1 - (float) (ph * len / jumpLen())); if (end) { v = 0; go (sAttackS); if (s.drawn) { jump = v - s.drawn->p[0].y; jumpLeft = jumpLen(); } } break;
                case sAttackS: v = from + (1 - from) * md::bend (p, s.curve); if (end) { v = 1; go (s.hold > 0 ? sHoldS : sDecayS); } break;
                case sHoldS: v = 1; if (end) go (sDecayS); break;
                case sDecayS: v = from + (md::clip01 (s.sustain) - from) * md::bend (p, s.curve); if (end) { v = md::clip01 (s.sustain); go (s.loop ? sAttackS : sSustainS); } break;
                case sSustainS: v += (md::clip01 (s.sustain) - v) * (1 - std::exp (-(float) m / (0.004f * (float) sr))); break;
                case sReleaseS: v = from * (1 - md::bend (p, s.curve)); if (end) { v = 0; stage = off; } break;
                default: break;
            }
        }
        void stepDrawn (int m, float p, bool end)
        {
            const auto& c = *s.drawn; const int n = std::min (8, c.n); const auto& hold = c.p[(size_t) n - 2]; const auto& last = c.p[(size_t) n - 1]; const float x0 = c.p[0].x;
            if (jumpLeft > 0) { const float a = std::min (jumpLeft, (float) m); jump -= jump * a / jumpLeft; jumpLeft -= a; } else jump = 0;
            if (stage == sReleaseS)
            {
                const float to = s.toZero ? 0.0f : last.y; x = hold.x + (last.x - hold.x) * p; v = from + (to - from) * md::bend (p, hold.bend); if (end) { v = to; if (to <= 0) stage = off; else { from = to; ph = 1; } } return;
            }
            if (stage != sAttackS) { stage = sSustainS; x = hold.x; v = hold.y + jump; return; }
            x = x0 + (hold.x - x0) * p; v = (end ? hold.y : md::curveAt (c, x)) + jump;
            if (end) { if (s.loop && hold.x > x0) { ph = 0; jump = v - c.p[0].y; jumpLeft = jumpLen(); } else { stage = sSustainS; ph = 0; } }
        }
        double sr = 48000, ph = 0; EnvSet s; float v = 0, from = 0, gain = 1, x = 0, jump = 0, jumpLeft = 0; Stage stage = off;
    };

    // ---------------------------------------------------------------- LFO, random, steps: small state, the rest is worked out from the position
    namespace md
    {
        inline float lfoShape (int shape, double ph, const Curve<32>& drawn)   // ph 0..1 (1 = the end of a single run)
        {
            const float p = (float) ph;
            switch (shape)
            {
                case 0: return drawn.n > 0 ? std::min (1.0f, std::max (-1.0f, 2 * curveAt (drawn, p) - 1)) : sine (ph);
                case 2: { const float q = p < 0.75f ? p + 0.25f : p - 0.75f; return 1 - 4 * std::fabs (q - 0.5f); }
                case 3: return 2 * p - 1;
                case 4: return p < 0.5f ? 1.0f : -1.0f;
                default: return sine (ph);
            }
        }
        struct Lfo
        {
            double ph = 0, age = 0, lead = 0; float y = 0, out = 0; bool fresh = true;
            void start() { ph = age = lead = 0; y = 0; fresh = true; }
            // rate: cycles per second. freePhase >= 0: follow this phase (Free). Gives -1..1 before Depth
            float run (const State& st, int n, double rate, double freePhase, double dt)
            {
                move (st, n, rate, freePhase, dt); const float smooth = st.get (lfoS (n, hSmooth)) * 0.01f, t = lfoShape ((int) st.get (lfoS (n, hShape)), pos, st.lfo[(size_t) n]);
                if (smooth > 0 && ! fresh) y += (t - y) * (1 - std::exp (-(float) (dt * rate) / (0.3f * smooth * smooth))); else y = t;
                fresh = false; return out = y * fade (st, n);
            }
            float fade (const State& st, int n) const { const float delay = st.get (lfoS (n, hDelay)), rise = st.get (lfoS (n, hRise)); return age < delay ? 0.0f : rise > 0 ? clip01 ((float) (age - delay) / rise) : 1.0f; }
            // Nothing listens to it: only the time goes on, and the window asks for the value itself
            void pass (const State& st, int n, double rate, double freePhase, double dt) { move (st, n, rate, freePhase, dt); fresh = true; }
            float glance (const State& st, int n) const { return lfoShape ((int) st.get (lfoS (n, hShape)), pos, st.lfo[(size_t) n]) * fade (st, n); }
            void move (const State& st, int n, double rate, double freePhase, double dt)
            {
                const float delay = st.get (lfoS (n, hDelay)); const int mode = (int) st.get (lfoS (n, hMode));
                const double was = age; age += dt; const double go = std::max (0.0, age - std::max (was, (double) delay));   // the part of the tick after the delay
                if (freePhase >= 0) ph = freePhase; else { ph += go * rate; if (mode == 2) ph = std::min (ph, 1.0); else ph = frac (ph); }
                double q = ph + st.get (lfoS (n, hPhase)) / 360.0; if (mode != 2 || q > 1.0) q = mode == 2 && ph >= 1.0 ? frac (st.get (lfoS (n, hPhase)) / 360.0 - 1.0e-7) : frac (q);
                pos = q;
            }
            double pos = 0;
        };
        inline double lfoRate (const State& st, int n, float hz, double bpm) { const int s = (int) st.get (lfoS (n, hSync)); return s <= 0 ? std::max (0.0001f, hz) : bpm / 60.0 / rateBeats (s - 1, (int) st.get (lfoS (n, hFeel))); }

        // what the matrix may move, as it stands now; null: as the state has it
        struct RndNow { float spread, smooth; };
        struct SeqNow { float swing, smooth, depth; };
        inline float randomAt (const State& st, int n, double pos, std::uint32_t salt, const RndNow* now = nullptr)
        {
            const float smooth = (now ? now->smooth : st.get (rndS (n, rSmooth))) * 0.01f, spread = (now ? now->spread : st.get (rndS (n, rSpread))) * 0.01f, tilt = std::exp2 (-2 * st.get (rndS (n, rBias)) * 0.01f); const std::uint32_t seed = (std::uint32_t) st.get (rndS (n, rSeed)) + 1000u * (std::uint32_t) n;
            pos += 1.0e-6; const double k = std::floor (pos); const float f = (float) (pos - k);   // a hair on, so that a step due now is not lost to rounding
            const auto i = (std::uint32_t) (std::int32_t) std::fmod (k, 1.0e9);
            auto v = [&] (std::uint32_t j) { const float u = hash01 (seed, j, salt); return (2 * (tilt == 1 ? u : std::pow (u, tilt)) - 1) * spread; };
            if (st.get (rndS (n, rSteps)) > 0.5f) { const float b = v (i); if (smooth <= 0 || f >= smooth) return b; const float x = f / smooth, a = v (i - 1); return a + (b - a) * x * x * (3 - 2 * x); }
            const float a = v (i - 1), b = v (i), c = v (i + 1), d = v (i + 2);   // a curve through the points, never past its two neighbours by much
            const float w = 0.5f * (1 - smooth * 0.5f), y = b + 0.5f * f * ((c - a) + f * ((2 * a - 5 * b + 4 * c - d) + f * (3 * (b - c) + d - a))) * 1.0f, s = b + (c - b) * f * f * (3 - 2 * f);
            return std::min (1.0f, std::max (-1.0f, s + (y - s) * 2 * w));
        }
        inline double randomRate (const State& st, int n, double bpm) { const int s = (int) st.get (rndS (n, rSync)); return s <= 0 ? st.get (rndS (n, rRate)) : bpm / 60.0 / rateBeats (s - 1); }

        // beats: since the start of the row. step: the one that plays, 0..63
        inline float stepsAt (const State& st, int n, double beats, std::uint32_t salt, int& step, const SeqNow* now = nullptr)
        {
            const int N = std::min (64, std::max (1, (int) st.get (seqS (n, qSteps)))); const double S = rateBeats ((int) st.get (seqS (n, qRate)), (int) st.get (seqS (n, qFeel))), sw = 2 * std::min (0.75f, std::max (0.5f, (now ? now->swing : st.get (seqS (n, qSwing))) * 0.01f));
            const double p = beats / S + 1.0e-6 + std::floor (st.get (seqS (n, qPhase)) / 360.0 * N + 0.5), pair = std::floor (p * 0.5), in = p - 2 * pair; const bool second = in >= sw;
            const double k = 2 * pair + (second ? 1 : 0); const float f = (float) (second ? (in - sw) / std::max (0.01, 2 - sw) : in / sw), smooth = (now ? now->smooth : st.get (seqS (n, qSmooth))) * 0.01f; const bool both = st.get (seqS (n, qBoth)) > 0.5f;
            const double cyc = std::floor (k / N); step = (int) (k - cyc * N); const auto& q = st.seq[(size_t) n];
            auto plays = [&] (double kk) { const double c = std::floor (kk / N); const int i = (int) (kk - c * N); const float ch = q[(size_t) i].chance; return ch >= 100 || hash01 (0x5e9u + (std::uint32_t) n, (std::uint32_t) (std::int32_t) std::fmod (kk, 1.0e9), salt) * 100 < ch; };
            auto val = [&] (double kk) { const double c = std::floor (kk / N); const auto& e = q[(size_t) (int) (kk - c * N)]; return plays (kk) ? std::min (1.0f, std::max (both ? -1.0f : 0.0f, e.value)) : 0.0f; };
            const auto& e = q[(size_t) step]; const float len = std::min (1.0f, std::max (0.0f, e.length * 0.01f)), v = val (k); const auto& pe = q[(size_t) (step == 0 ? N - 1 : step - 1)];
            const float before = pe.length < 99.5f ? 0.0f : val (k - 1), glide = e.slide && plays (k) ? 1.0f : smooth;
            const float prev = e.slide ? val (k - 1) : before; float y = glide > 0 && f < glide ? prev + (v - prev) * (e.slide ? f / glide : f / glide * f / glide * (3 - 2 * f / glide)) : v;
            if (f >= len) { const float r = smooth > 0 ? clip01 ((f - len) / smooth) : 1.0f; y *= 1 - r * r * (3 - 2 * r); }
            return y * (now ? now->depth : st.get (seqS (n, qDepth))) * 0.01f;
        }
    }

    // ---------------------------------------------------------------- what all voices share
    struct ModShared
    {
        double sr = 48000, bpm = 120, ppq = 0; bool playing = false; float wheel = 0, press[16] = {}, slide[16] = {}, layerLevel[8] = {};   // 0..1; press and slide by channel - 1; layerLevel: peaks (see ModVoice::setLayerLevels)

        void prepare (double s) { sr = s; restart(); std::memset (slot, -1, sizeof slot); numSlots = numRows = 0; ++version; }
        void restart() { plantT = 0; plantAge = 1.0e9f; ppq = beat = 0; freeSec = 0; located = playing = false; runs = 0; for (auto& l : lfo) l.start(); for (double& p : lfoPh) p = 0; rndPos[0] = rndPos[1] = 0; seqOut[0] = seqOut[1] = 0; rndLead[0] = rndLead[1] = seqLead[0] = seqLead[1] = 0; for (auto& v : fed) v = NAN; std::memset (sharedY, 0, sizeof sharedY); std::memset (sharedTo, 0, sizeof sharedTo); owner = 0; quiet = 0; }
        // The host's position at the next tick. Small disagreements (under 0.005 beats) are ignored, so the host's block size changes nothing; anything larger is a jump.
        void setTransport (double newBpm, double newPpq, bool play)
        {
            if (newBpm > 1 && newBpm < 2000) bpm = newBpm;
            if (! std::isfinite (newPpq)) newPpq = beat;
            if (play && (! playing || std::fabs (newPpq - beat) > 0.005)) { if (! playing) ++runs; beat = newPpq; located = true; }
            playing = play;
        }
        void noteOn() { for (int n = 0; n < 6; ++n) lfoFresh[n] = true; }
        double plantT = 0; float plantAge = 1.0e9f, plantOut[4] = {};      // the Plant's clock, how long since it was touched, its four signals
        void touchPlant() { plantAge = 0; }   // every new note, before its voice's first tick: restarts shared LFOs that are set to Retrig or Once
        void tick (const State& st, const float* host, int samples)
        {
            const double dt = samples / sr; salt = st.get (glob (uSameRandom)) > 0.5f ? 0u : runs;
            beat += dt * bpm / 60.0; ppq = beat; const double sec = beat * 60.0 / bpm;
            {
                const double rate = std::max (0.01f, st.get (glob (uPlantRate))); plantT = located && playing ? sec * rate : plantT + rate * dt; if (plantAge < 100) plantAge += (float) dt;
                const plant::Set p { st.get (glob (uPlantSense)) * 0.01f, st.get (glob (uPlantSmooth)) * 0.01f, (std::uint32_t) st.get (glob (uPlantSeed)) + 7919u * salt };
                for (int k = 0; k < 4; ++k) plantOut[k] = plant::at (p, k, plantT, plantAge);
            }
            for (int n = 0; n < 6; ++n)
            {
                const double rate = md::lfoRate (st, n, host[lfoP (n, oRate)], bpm); const bool sync = st.get (lfoS (n, hSync)) >= 1;
                lfoPh[n] = md::frac (sync ? beat * 60.0 / bpm * rate : located && playing ? sec * rate : lfoPh[n] + rate * dt);
                const int mode = (int) st.get (lfoS (n, hMode)); if (lfoFresh[n]) { if (mode != 0) lfo[n].start(); lfoFresh[n] = false; }
                lfoOut[n] = lfo[n].run (st, n, rate, mode == 0 ? lfoPh[n] : -1.0, dt);
            }
            for (int n = 0; n < 2; ++n)
            {
                const float* z = fed + n * kFed; auto is = [z] (int k, float plain) { return z[k] == z[k] ? z[k] : plain; };
                const bool synced = st.get (rndS (n, rSync)) >= 1; const double rate0 = md::randomRate (st, n, bpm), rate = synced ? rate0 : (double) is (fRate, (float) rate0);
                if (! synced && z[fRate] == z[fRate]) rndLead[n] += (rate - rate0) * dt; else rndLead[n] = 0;
                const md::RndNow r { is (fSpread, st.get (rndS (n, rSpread))), is (fSmooth, st.get (rndS (n, rSmooth))) };
                rndPos[n] = synced || (located && playing) ? sec * rate0 + rndLead[n] : rndPos[n] + rate * dt; rndOut[n] = md::randomAt (st, n, rndPos[n], salt, &r);
                seqLead[n] += z[fStepRate] == z[fStepRate] ? dt * bpm / 60.0 * (std::exp2 (st.get (seqS (n, qRate)) - z[fStepRate]) - 1) : -seqLead[n];
                const md::SeqNow q { is (fSwing, st.get (seqS (n, qSwing))), is (fStepSmooth, st.get (seqS (n, qSmooth))), is (fDepth, st.get (seqS (n, qDepth))) };
                seqOut[n] = md::stepsAt (st, n, beat + seqLead[n], salt, seqStep[n], &q);
            }
            located = false; buildRows (st);
            if (++quiet > 8) owner = 0;   // the note that steered has stopped ticking: any other may take over
            for (int i = 0; i < numRows; ++i) { const int r = rows[i]; const Row& w = st.row[(size_t) r]; if (md::smoothsTogether (w)) sharedY[r] = md::glide (sharedY[r], sharedTo[r], w, (float) dt); }
        }
        void fillView (View& v) const { v.seqStep = { seqStep[0], seqStep[1] }; }

        // Rows with one smoothing for all: where they are and where the newest note wants them. Written by the voices' ticks, on the same thread.
        // Random's and Steps' settings as the newest note's rows have them: written by its ticks, read by the next tick here. NaN: no row moves it.
        enum { fRate, fSpread, fSmooth, fStepRate, fSwing, fStepSmooth, fDepth, kFed };
        static int fedControl (int n, int k) { static const int q[kFed] = { rRate, rSpread, rSmooth, qRate, qSwing, qSmooth, qDepth }; return k < fStepRate ? rndS (n, q[k]) : seqS (n, q[k]); }
        mutable float fed[2 * kFed] = { NAN, NAN, NAN, NAN, NAN, NAN, NAN, NAN, NAN, NAN, NAN, NAN, NAN, NAN }; bool feeds = false;
        float sharedY[kRows] = {}; mutable float sharedTo[kRows] = {}; mutable std::uint32_t claims = 0, owner = 0; mutable int quiet = 0;
        bool steers (std::uint32_t id) const { if (id < owner) return false; owner = id; quiet = 0; return true; }

        // the rows that live now, and a short number for each control they reach
        int numRows = 0, numSlots = 0; std::uint32_t version = 0, salt = 0; std::uint8_t rows[kRows] = {}; std::int8_t slot[kNumControls]; std::int16_t dest[kRows] = {};
        double beat = 0, lfoPh[6] = {}, rndPos[2] = {}; float lfoOut[6] = {}, rndOut[2] = {}, seqOut[2] = {}; int seqStep[2] = { -1, -1 };
    private:
        void buildRows (const State& st)
        {
            std::uint8_t r[kRows]; int n = 0; bool same = true; for (int i = 0; i < kRows; ++i) { const auto& q = st.row[(size_t) i]; if (q.on && md::rowLives (q, st)) { if (n >= numRows || rows[n] != i || cache[n] != q.dest) same = false; r[n++] = (std::uint8_t) i; } }
            if (same && n == numRows) return;
            for (int s = 0; s < numSlots; ++s) slot[dest[s]] = -1;
            { bool live[kRows] = {}; for (int i = 0; i < n; ++i) live[r[i]] = true; for (int i = 0; i < kRows; ++i) if (! live[i]) sharedY[i] = sharedTo[i] = 0; }
            numSlots = 0; numRows = n; for (int i = 0; i < n; ++i) { rows[i] = r[i]; const auto d = st.row[r[i]].dest; cache[i] = d; if (slot[d] < 0) { dest[numSlots] = d; slot[d] = (std::int8_t) numSlots++; } }
            feeds = false; for (int k = 0; k < 2 * kFed; ++k) if (slot[fedControl (k / kFed, k % kFed)] >= 0) feeds = true; else fed[k] = NAN;
            ++version;
        }
        md::Lfo lfo[6]; bool lfoFresh[6] = {}, located = false; double freeSec = 0; std::uint32_t runs = 0; std::int16_t cache[kRows] = {}; double rndLead[2] = {}, seqLead[2] = {};
    };

    // ---------------------------------------------------------------- one voice
    struct ModVoice
    {
        void prepare (double rate) { sr = rate; for (auto& e : env) e.prepare (rate); std::memset (slot, -1, sizeof slot); numSlots = 0; version = 0; st = nullptr; host = nullptr; }
        void setChannel (int ch) { channel = std::min (15, std::max (0, ch - 1)); }        // MIDI channel 1..16, before start: whose press and slide
        void setGesture (const float* four) { for (int i = 0; i < 4; ++i) srcV[mGest1 + i] = md::clip01 (four[i]); }   // the gesture's lanes, 0..1, after start and before each tick; without a call they are 0
        void setFlight (const float* four) { srcV[mFlyAngle] = std::min (1.0f, std::max (-1.0f, four[0])); for (int i = 1; i < 4; ++i) srcV[mFlyAngle + i] = md::clip01 (four[i]); }   // angle, distance, speed, closeness; as setGesture
        float stretch[3] = { 1, 1, 1 };       // Analog: this voice's attack, decay, release, times these
        void setPress (float p) { keyPress = md::clip01 (p); }                              // poly aftertouch for this note, 0..1
        // This voice's own 8 layer peaks since the last tick (linear, 1 = 0 dBFS). Without a call the shared layerLevel is used. A peak of -12 dBFS, a normal note, reads as 1.
        void setLayerLevels (const float* p) { for (int i = 0; i < 8; ++i) own[i] = p[i]; ownLevels = true; }
        void start (const NoteInfo& n, std::uint32_t s)
        {
            note = n; seed = s;
            if (n.legato && running) return;
            running = true; fresh = true; keyPress = 0; ownLevels = false; seqBeat = 0; for (auto& l : lfo) l.start(); for (auto& e : env) e.reset(); envStart = true; held = true; seqLead[0] = seqLead[1] = 0;
            std::memset (level, 0, sizeof level); std::memset (rowY, 0, sizeof rowY); std::memset (rowOut, 0, sizeof rowOut); std::memset (off, 0, sizeof off); std::memset (srcV, 0, sizeof srcV); for (int i = 0; i < kRows; ++i) baseWas[i] = NAN;
            for (int i = 0; i < numSlots; ++i) val[i] = NAN;
        }
        void release() { held = false; for (auto& e : env) e.release(); }

        void tick (const ModShared& m, const State& state, const float* hostParams, int samples)
        {
            st = &state; host = hostParams; const double dt = samples / sr;
            if (m.version != version || numSlots != m.numSlots) { version = m.version; numSlots = m.numSlots; std::memcpy (slot, m.slot, sizeof slot); std::memcpy (dest, m.dest, sizeof dest); for (int i = 0; i < kRows; ++i) { baseWas[i] = NAN; off[i] = 0; live[i] = 0; } for (int i = 0; i < numSlots; ++i) val[i] = raw (dest[i]); }
            else if (fresh) for (int i = 0; i < numSlots; ++i) { val[i] = raw (dest[i]); live[i] = 0; }
            auto get = [this] (int c) { return value (c); };

            srcV[mVel] = md::clip01 (note.velocity); srcV[mKey] = std::min (1.0f, std::max (-1.0f, (float) (note.note - 60) / 60.0f)); srcV[mWheel] = md::clip01 (m.wheel);
            const float pr = std::max (keyPress, md::clip01 (m.press[channel])), sl = md::clip01 (m.slide[channel]); srcV[mPress] = state.mpeCurve[2].n > 0 ? md::clip01 (md::curveAt (state.mpeCurve[2], pr)) : pr; srcV[mSlide] = state.mpeCurve[1].n > 0 ? md::clip01 (md::curveAt (state.mpeCurve[1], sl)) : sl;
            for (int e = 1; e <= 3; ++e)
            {
                auto s = md::envSet (get, envP (e, nDelay), envP (e, nA), envP (e, nHold), envP (e, nD), envP (e, nS), envP (e, nR), envP (e, nCurve), envP (e, nVel), envS (e, 0), envS (e, 1), state.env[(size_t) e], m.bpm); s.toZero = false;
                if (stretch[0] != 1 || stretch[1] != 1 || stretch[2] != 1) { s.attack *= stretch[0]; s.decay *= stretch[1]; s.release *= stretch[2]; }
                env[e - 1].set (s); if (envStart) { env[e - 1].start (note.velocity, false); if (! held) env[e - 1].release(); } srcV[mEnv1 + e] = env[e - 1].advance (samples);
            }
            envStart = false; srcV[mEnv1] = md::clip01 (amp);
            // the sources something listens to: rows, and the pad when it follows sources
            idle = 0; std::uint64_t heard = 0; for (int i = 0; i < m.numRows; ++i) { const Row& w = state.row[(size_t) m.rows[i]]; heard |= bit (w.source) | bit (w.via); }
            heard |= bit ((int) (state.get (glob (uPadFollowX)) + 0.5f)) | bit ((int) (state.get (glob (uPadFollowY)) + 0.5f));
            for (int n = 0; n < 6; ++n)
            {
                const float depth = value (lfoP (n, oDepth)) * 0.01f; if (state.get (lfoS (n, hPerVoice)) <= 0.5f) { srcV[mLfo1 + n] = m.lfoOut[n] * depth; lfo[n].pos = md::frac (m.lfoPh[n] + state.get (lfoS (n, hPhase)) / 360.0); continue; }
                const float hz = value (lfoP (n, oRate)), hz0 = host[lfoP (n, oRate)]; const double rate = md::lfoRate (state, n, hz, m.bpm); const bool free = (int) state.get (lfoS (n, hMode)) == 0; double ph = -1;
                if (free)   // from the common phase; a rate that is modulated then goes its own way
                { if (fresh) lfo[n].lead = 0; if (hz != hz0 && state.get (lfoS (n, hSync)) < 1) lfo[n].lead += (rate - md::lfoRate (state, n, hz0, m.bpm)) * dt; ph = md::frac (m.lfoPh[n] + lfo[n].lead); }
                if ((heard & bit (mLfo1 + n)) != 0 || state.get (lfoS (n, hSmooth)) > 0) srcV[mLfo1 + n] = lfo[n].run (state, n, rate, ph, dt) * depth; else { lfo[n].pass (state, n, rate, ph, dt); srcV[mLfo1 + n] = 0; idle |= 1u << n; }
            }
            if (! fresh || samples > 0) seqBeat += dt * m.bpm / 60.0;
            for (int n = 0; n < 2; ++n) { srcV[mRnd1 + n] = m.rndOut[n]; if (state.get (seqS (n, qPerVoice)) > 0.5f) srcV[mSeq1 + n] = stepsOwn (state, n, dt * m.bpm / 60.0); else { srcV[mSeq1 + n] = m.seqOut[n]; seqStep[n] = m.seqStep[n]; } }
            if (samples != coefFor) { coefFor = samples; up = 1 - std::exp (-(float) dt / 0.005f); down = 1 - std::exp (-(float) dt / 0.080f); }
            { using spec::V4; const float* from = ownLevels ? own : m.layerLevel; const V4 u4 = V4::all (up), d4 = V4::all (down), one = V4::all (1), four = V4::all (4), tiny = V4::all (1.0e-6f), zero = V4::all (0);
              for (int l = 0; l < 8; l += 4) { const V4 was = V4::at (level + l), x = least (V4::at (from + l).abs() * four, one), y = was + (x - was) * above (x, was, u4, d4), z = above (tiny, y, zero, y); z.to (level + l); z.to (srcV + mLayer1 + l); } }
            for (int k = 0; k < 8; ++k) srcV[mMacro1 + k] = md::clip01 (value (pMacros + k) * 0.01f);
            for (int k = 0; k < 4; ++k) srcV[mPlant1 + k] = m.plantOut[k];

            if (fresh) id = ++m.claims;
            const bool steers = m.steers (id); float sum[kRows] = {};
            for (int i = 0; i < m.numRows; ++i)
            {
                const int r = m.rows[i]; const Row& w = state.row[(size_t) r]; const float t = shape (w, state); float& y = rowY[r];
                if (md::smoothsTogether (w)) { if (steers) m.sharedTo[r] = t; y = m.sharedY[r]; } else y = md::glide (y, t, w, (float) dt);
                rowOut[r] = y * value (pRows + r) * 0.01f * (md::scaled (w) ? value (pModAmount) * 0.01f : 1.0f); sum[slot[w.dest]] += rowOut[r];
            }
            for (int i = 0; i < numSlots; ++i)
            {
                const int c = dest[i]; const auto& p = control (c); const float b = raw (c);
                if (b == baseWas[i] && sum[i] == off[i]) continue;
                if (b != baseWas[i]) { baseWas[i] = b; baseN[i] = toNorm (p, b); } off[i] = sum[i];
                float to = baseN[i] + (std::fabs (sum[i]) < 1.0e6f ? sum[i] : 0.0f); if (turns (c) && (to < 0 || to > 1)) to -= std::floor (to); const float n = md::clip01 (to); live[i] = n - baseN[i]; val[i] = live[i] == 0 ? b : fromNorm (p, n);
            }
            if (m.feeds && steers) for (int k = 0; k < 2 * ModShared::kFed; ++k) { const int c = ModShared::fedControl (k / ModShared::kFed, k % ModShared::kFed); m.fed[k] = slot[c] >= 0 ? value (c) : NAN; }
            fresh = false;
        }
        float value (int c) const { if (! st) return control (c).def; const int s = slot[c]; return s >= 0 && val[s] == val[s] ? val[s] : raw (c); }   // a control after modulation, in its own unit. Valid until the state or host array of the last tick goes away
        float source (int s) const { return s <= 0 || s >= kSources ? 0.0f : s >= mLfo1 && s < mLfo1 + 6 && (idle >> (s - mLfo1) & 1) ? lfo[s - mLfo1].glance (*st, s - mLfo1) * value (lfoP (s - mLfo1, oDepth)) * 0.01f : srcV[s]; }
        bool moved (int c) const { return slot[c] >= 0; }                                   // does any row reach this control now
        void setAmp (float a) { amp = a; }                                                   // ENV 1 as a source: the amp envelope of the layer chosen by the caller (0..1), before tick
        const Env& envelope (int e) const { return env[e - 1]; }                             // 1..3 = ENV 2..4

        void fillView (View& v) const   // the newest note
        {
            for (int s = 0; s < kSources; ++s) v.mod[(size_t) s] = source (s);
            v.rowOut.fill (0); v.live.fill (0); if (st) for (int r = 0; r < kRows; ++r) if (st->row[(size_t) r].on && md::rowLives (st->row[(size_t) r], *st)) v.rowOut[(size_t) r] = std::min (1.0f, std::max (-1.0f, rowOut[r]));
            for (int i = 0; i < numSlots; ++i) v.live[(size_t) dest[i]] = live[i];
            v.seqStep = { seqStep[0], seqStep[1] };
        }
        // slot 0..7, one per sounding note. ENV 1 (v.env[0]) is the amp envelope's cursor(), filled by the voice. LFO: x the place in the shape 0..1, y -1..1 before Depth.
        void fillCursor (View& v, int s) const
        {
            if (s < 0 || s >= 8) return; for (int e = 0; e < 3; ++e) v.env[(size_t) e + 1][(size_t) s] = env[e].cursor();
            for (int n = 0; n < 6; ++n) { const float d = value (lfoP (n, oDepth)) * 0.01f; v.lfo[(size_t) n][(size_t) s] = { (float) lfo[n].pos, d > 0.001f ? source (mLfo1 + n) / d : 0.0f }; } v.cursors = std::max (v.cursors, s + 1);
        }

        static float toNorm (const sk::ParamInfo& p, float v) { return p.hi > p.lo ? p.skewCentre == 0 ? md::clip01 ((v - p.lo) / (p.hi - p.lo)) : unwarp (v, p.lo, p.hi, p.skewCentre) : 0.0f; }
        static float fromNorm (const sk::ParamInfo& p, float n) { float v = p.skewCentre == 0 ? p.lo + (p.hi - p.lo) * n : warp (n, p.lo, p.hi, p.skewCentre); if (p.step > 0) v = p.lo + std::floor ((v - p.lo) / p.step + 0.5f) * p.step; return std::min (p.hi, std::max (p.lo, v)); }

    private:
        // an angle round the listener has no ends: past the back it goes on from the other side
        static bool turns (int c) { return c >= sLayers && c < sFilters && (c - sLayers) % kLayerS == sAzimuth; }
        float raw (int c) const { return c < kNumParams ? host[c] : st->get (c); }
        // a voice's own steps: the matrix's settings as of the tick before
        float stepsOwn (const State& state, int n, double beats)
        {
            const int c = seqS (n, qRate);
            if (slot[c] >= 0) seqLead[n] += (fresh ? 0.0 : beats) * (std::exp2 (state.get (c) - value (c)) - 1); else seqLead[n] = 0;
            const md::SeqNow q { value (seqS (n, qSwing)), value (seqS (n, qSmooth)), value (seqS (n, qDepth)) };
            return md::stepsAt (state, n, seqBeat + seqLead[n], seed, seqStep[n], &q);
        }
        double seqLead[2] = {};
        float shape (const Row& w, const State& state) const
        {
            float u = srcV[w.source]; if (md::twoSided (w.source, state)) u = 0.5f * (u + 1); u = md::clip01 (u);
            u = w.drawn && w.curve.n > 0 ? md::curveAt (w.curve, u) : md::bend (u, w.bend); u = (w.low + (w.high - w.low) * u + w.offset) * 0.01f; if (w.both) u = 2 * u - 1;
            if (w.via > 0 && w.via < kSources) { float g = srcV[w.via]; if (md::twoSided (w.via, state)) g = 0.5f * (g + 1); g = md::clip01 (g); if (w.viaCurve.n > 0) g = md::curveAt (w.viaCurve, g); u *= 1 + (g - 1) * md::clip01 (w.viaDepth * 0.01f); }
            return u;
        }
        unsigned idle = 0;          // LFOs that only the window asks for
        static std::uint64_t bit (int source) { return source > 0 && source < 64 ? std::uint64_t (1) << source : 0; }
        double sr = 48000, seqBeat = 0; const State* st = nullptr; const float* host = nullptr; NoteInfo note; std::uint32_t seed = 0, version = 0, id = 0;
        Env env[3]; md::Lfo lfo[6]; bool running = false, fresh = true, envStart = false, held = false, ownLevels = false; int channel = 0, coefFor = -1, numSlots = 0, seqStep[2] = { -1, -1 };
        float keyPress = 0, amp = 0, up = 1, down = 1, own[8] = {}, level[8] = {}, srcV[kSources] = {}, rowY[kRows] = {}, rowOut[kRows] = {}, val[kRows] = {}, live[kRows] = {}, off[kRows] = {}, baseWas[kRows] = {}, baseN[kRows] = {};
        std::int8_t slot[kNumControls]; std::int16_t dest[kRows] = {};
    };

    // ---------------------------------------------------------------- for the window (message thread): fill a row with a shape. kind 0 sine, 1 ramp, 2 random, 3 Euclid with `pulses` hits
    inline void fillSteps (State& st, int row, int kind, int pulses = 5, std::uint32_t seed = 1)
    {
        const int N = std::min (64, std::max (1, (int) st.get (seqS (row, qSteps)))); const bool both = st.get (seqS (row, qBoth)) > 0.5f; pulses = std::min (N, std::max (0, pulses));
        for (int i = 0; i < N; ++i)
        {
            float u = kind == 0 ? 0.5f + 0.5f * md::sine ((double) i / N) : kind == 1 ? (N > 1 ? (float) i / (float) (N - 1) : 1.0f) : kind == 2 ? md::hash01 (seed, (std::uint32_t) i, 77) : (i * pulses) % N < pulses ? 1.0f : 0.0f;
            SeqStep s; s.value = both && kind != 3 ? 2 * u - 1 : u; st.seq[(size_t) row][(size_t) i] = s;
        }
    }
}
