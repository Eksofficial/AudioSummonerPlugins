#pragma once

// Atlas engine (plain C++, no JUCE): a scene of rooms, doors, objects, sound sources and a listener who can walk, rendered the way a game engine
// renders it. (There was a version B; it was retired on 2026-11-20 and everything it had is here.) What the reverb audit asked for (docs/REVERB_AUDIT_2.md):
//   * the two best routes through the doors are blended (no jump when two ways are nearly as loud), and the sound goes straight through an opening where the
//     line crosses it and round the nearest jamb where it does not (first-order edge path);
//   * objects (boxes with a material) in rooms and outdoors stop sound by the material and bend it round their corners;
//   * early echoes to order 3 (the sixteen strongest), a share of each scattered by the roughness of the material;
//   * every room's tail starts and builds up at times that follow the room (Auto Timing); the reverb heard through a door has two channels (a width);
//   * the outdoors has an air of its own (Hollow's exterior tail: courtyard, canyon, forest, open air), heard outside and through doors from inside;
//   * openings have a height; gains, tones and places follow a change over the Smoothing time (30 ms) and not in 1.3 ms.
// Voices: a delayed read of a source (or of a room's reverb), a gain, a low-pass, a place (an azimuth turned into a pan by the kit's Spatial), and optionally a scattered second read.
// Test: tests/atlas_test.cpp (synthetic noise and sines only).

#include "SkDsp.h"
#include "SkSpatial.h"
#include "AtlasGeo.h"
#include "AtlasAir.h"
#include "../../../standalones/Hollow/Source/HollowDsp.h"
// 1.21.2: the voices' smoothing, panning and sample reads run two numbers at a time (SSE2 or 64-bit NEON; plain C++ elsewhere)
#if defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
 #include <emmintrin.h>
 #define ATL_SSE 1
#elif defined(__aarch64__) || defined(_M_ARM64)
 #include <arm_neon.h>
 #define ATL_NEON 1
#endif
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

namespace atl
{
    // two doubles side by side (1.23.2): the same arithmetic as one at a time, in the same order
    struct D2
    {
       #if ATL_SSE
        __m128d v;
        static D2 of (double x) { return { _mm_set1_pd (x) }; }
        static D2 of (double a, double b) { return { _mm_set_pd (b, a) }; }
        static D2 load (const double* q) { return { _mm_loadu_pd (q) }; }
        void store (double* q) const { _mm_storeu_pd (q, v); }
        double lo() const { return _mm_cvtsd_f64 (v); }
        double hi() const { return _mm_cvtsd_f64 (_mm_unpackhi_pd (v, v)); }
        friend D2 operator+ (D2 a, D2 b) { return { _mm_add_pd (a.v, b.v) }; }
        friend D2 operator- (D2 a, D2 b) { return { _mm_sub_pd (a.v, b.v) }; }
        friend D2 operator* (D2 a, D2 b) { return { _mm_mul_pd (a.v, b.v) }; }
        static D2 atLeast (D2 a, double lo) { return { _mm_max_pd (a.v, _mm_set1_pd (lo)) }; }
        D2 floorTo (int& a, int& b) const   // the whole number under each (they fit an int), also as ints
        {
            const __m128i t = _mm_cvttpd_epi32 (v);
            const __m128d f = _mm_cvtepi32_pd (t), up = _mm_cmpgt_pd (f, v);
            const __m128i i = _mm_add_epi32 (t, _mm_shuffle_epi32 (_mm_castpd_si128 (up), _MM_SHUFFLE (3, 3, 2, 0)));
            a = _mm_cvtsi128_si32 (i); b = _mm_cvtsi128_si32 (_mm_shuffle_epi32 (i, 1));
            return { _mm_sub_pd (f, _mm_and_pd (up, _mm_set1_pd (1.0))) };
        }
        // four floats from a and four from b, turned into four pairs
        static void quads (const float* a, const float* b, D2& y0, D2& y1, D2& y2, D2& y3)
        {
            const __m128 x = _mm_loadu_ps (a), y = _mm_loadu_ps (b), l = _mm_unpacklo_ps (x, y), h = _mm_unpackhi_ps (x, y);
            y0.v = _mm_cvtps_pd (l); y1.v = _mm_cvtps_pd (_mm_movehl_ps (l, l)); y2.v = _mm_cvtps_pd (h); y3.v = _mm_cvtps_pd (_mm_movehl_ps (h, h));
        }
       #elif ATL_NEON
        float64x2_t v;
        static D2 of (double x) { return { vdupq_n_f64 (x) }; }
        static D2 of (double a, double b) { return { vsetq_lane_f64 (b, vdupq_n_f64 (a), 1) }; }
        static D2 load (const double* q) { return { vld1q_f64 (q) }; }
        void store (double* q) const { vst1q_f64 (q, v); }
        double lo() const { return vgetq_lane_f64 (v, 0); }
        double hi() const { return vgetq_lane_f64 (v, 1); }
        friend D2 operator+ (D2 a, D2 b) { return { vaddq_f64 (a.v, b.v) }; }
        friend D2 operator- (D2 a, D2 b) { return { vsubq_f64 (a.v, b.v) }; }
        friend D2 operator* (D2 a, D2 b) { return { vmulq_f64 (a.v, b.v) }; }
        static D2 atLeast (D2 a, double lo) { return { vmaxq_f64 (a.v, vdupq_n_f64 (lo)) }; }
        D2 floorTo (int& a, int& b) const { const float64x2_t f = vrndmq_f64 (v); a = (int) vgetq_lane_f64 (f, 0); b = (int) vgetq_lane_f64 (f, 1); return { f }; }
        static void quads (const float* a, const float* b, D2& y0, D2& y1, D2& y2, D2& y3)
        {
            const float32x4_t x = vld1q_f32 (a), y = vld1q_f32 (b), l = vzip1q_f32 (x, y), h = vzip2q_f32 (x, y);
            y0.v = vcvt_f64_f32 (vget_low_f32 (l)); y1.v = vcvt_f64_f32 (vget_high_f32 (l)); y2.v = vcvt_f64_f32 (vget_low_f32 (h)); y3.v = vcvt_f64_f32 (vget_high_f32 (h));
        }
       #else
        double a, b;
        static D2 of (double x) { return { x, x }; }
        static D2 of (double x, double y) { return { x, y }; }
        static D2 load (const double* q) { return { q[0], q[1] }; }
        void store (double* q) const { q[0] = a; q[1] = b; }
        double lo() const { return a; }
        double hi() const { return b; }
        friend D2 operator+ (D2 x, D2 y) { return { x.a + y.a, x.b + y.b }; }
        friend D2 operator- (D2 x, D2 y) { return { x.a - y.a, x.b - y.b }; }
        friend D2 operator* (D2 x, D2 y) { return { x.a * y.a, x.b * y.b }; }
        static D2 atLeast (D2 x, double lo) { return { std::max (lo, x.a), std::max (lo, x.b) }; }
        D2 floorTo (int& x, int& y) const { x = (int) a; y = (int) b; x -= (double) x > a; y -= (double) y > b; return { (double) x, (double) y }; }
        static void quads (const float* p, const float* q, D2& y0, D2& y1, D2& y2, D2& y3) { y0 = { p[0], q[0] }; y1 = { p[1], q[1] }; y2 = { p[2], q[2] }; y3 = { p[3], q[3] }; }
       #endif
    };

    constexpr int kCtl = 64;                         // control period (samples)
    constexpr int kEarly = 16, kEchoes = 3;
    constexpr int kVoicesPerSource = 2 + kEarly + kEchoes + 1;   // direct, wall, early, echoes, the second route
    constexpr int kRN = kRooms + 1;                  // the rooms and the outdoors
    constexpr int kTailRoutes = 3;                   // 1.21.0: the most ways a room's tail may reach you (Routes)
    constexpr int kVoices = kSources * kVoicesPerSource + 2 * kRN + 2 * (kTailRoutes - 1) * kRN;   // (the extra routes' voices come last: the numbers of the others are as they were)
    constexpr int kHollowBlock = 32;
    constexpr double kCouplingClip = 2.0;           // 1.21.0: the most one room may put into another per sample (a bound that holds whatever the loop gain; normal signals are far below it)
    constexpr double kTurnHz = 2.5;                 // 1.22.0: how fast the phase of what one room hands another wanders (Hz, rms): enough to keep a loop from ringing, too little to hear as a detune
    constexpr double kMaxDelayRate = 0.3;            // the most a voice's delay may change per sample (see setVoice)

    class Dsp
    {
    public:
        struct SourceView { float x = 0, y = 0, z = 0; int room = kOutside; float meterDb = -120; float distance = 0; float directDb = -120; int hops = 0; bool through = false; bool active = false; int via[3] = { -1, -1, -1 }; int round = -1; };   // round: the room in the way that it goes round; via: the doors it comes through, from the source to you
        struct View
        {
            float lisX = 0, lisY = 0, heading = 0, speed = 0;
            int lisRoom = kOutside;
            float pathTime = 0, pathLength = 0;
            bool walking = false;
            SourceView src[kSources];
            float roomWeight[kRN] = {};
            float outPeakDb[8] = {};
            float limitDb = 0, keepDb = 0;                 // what the limiter and Keep Level take off now (dB, 0 or under)
            float voices = 0;
        };

        Dsp() { st = std::make_unique<State>(); }
        Dsp (const Dsp& o) : sr (o.sr) { st = std::make_unique<State>(); if (sr > 0.0) prepare (sr); }
        Dsp& operator= (const Dsp& o) { if (this != &o) { if (prepared) reset(); } return *this; }

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            ringLen = 1; while ((double) ringLen < 2.4 * sr) ringLen <<= 1; ringMask = ringLen - 1;
            for (auto& r : st->srcRing) r.assign ((size_t) ringLen, 0.0f);
            for (auto& r : st->roomRingL) r.assign ((size_t) ringLen, 0.0f);
            for (auto& r : st->roomRingR) r.assign ((size_t) ringLen, 0.0f);
            for (auto& r : st->roomRingL2) r.assign ((size_t) ringLen, 0.0f);
            for (auto& r : st->roomRingR2) r.assign ((size_t) ringLen, 0.0f);
            spatial.prepare (sr); spatial.setMode (mode);
            limiter.prepare (sr);
            for (int r = 0; r < kRooms; ++r) st->hollow[r].prepare (sr, kHollowBlock);
            st->air.prepare (sr);
            st->v.fill (-1.0e9f); dirty = true; prepared = true;
            st->imgHash.assign ((size_t) kSources * 7 * 7 * 7, 0.0);
            for (int s = 0; s < kSources; ++s) for (int nx = -3; nx <= 3; ++nx) for (int ny = -3; ny <= 3; ++ny) for (int nz = -3; nz <= 3; ++nz)
                st->imgHash[(size_t) (((s * 7 + nx + 3) * 7 + ny + 3) * 7 + nz + 3)] = std::sin ((double) (uint32_t) ((uint32_t) (nx + 4) * 73856093u ^ (uint32_t) (ny + 4) * 19349663u ^ (uint32_t) (nz + 4) * 83492791u ^ (uint32_t) s * 7919u));   // a fixed sign and delay per image
            kScatterLp = 1.0 - std::exp (-2.0 * geo::kPi * 3000.0 / sr);
            cplKe = 1.0 - std::exp (-1.0 / (0.02 * sr)); cplKo = 1.0 - std::exp (-1.0 / (1.0 * sr)); cplKa = 1.0 - std::exp (-1.0 / (0.01 * sr)); cplKr = 1.0 - std::exp (-1.0 / (0.1 * sr)); cplKh = 1.0 - std::exp (-1.0 / (2.0 * sr)); cplTurnK = 1.0 - std::exp (-(double) kCtl / (0.25 * sr));
            reset();
        }
        void reset()
        {
            for (auto& r : st->srcRing) std::fill (r.begin(), r.end(), 0.0f);
            for (auto& r : st->roomRingL) std::fill (r.begin(), r.end(), 0.0f);
            for (auto& r : st->roomRingR) std::fill (r.begin(), r.end(), 0.0f);
            for (auto& r : st->roomRingL2) std::fill (r.begin(), r.end(), 0.0f);
            for (auto& r : st->roomRingR2) std::fill (r.begin(), r.end(), 0.0f);
            for (auto& vo : st->voice) vo = Voice();
            st->air.reset();
            for (int r = 0; r < kRN; ++r) { if (r < kRooms) st->hollow[r].reset(); st->hollowIn[(size_t) r].fill (0.0f); st->roomOut[(size_t) r].fill (0.0f); st->wDiffuse[r] = 0.0; st->hollowKey[(size_t) r].fill (-1.0e9f); }
            st->hollowFill = 0; st->wpos = 0; st->ctl = 0; st->pathT = 0.0; st->haveHeading = false;
            st->lisX = st->lisY = 0.0; st->first = true; st->geomChanged = true;
            st->heading = 0.0; st->velHeading = 0.0; st->speed = 0.0; st->pathU = 0.0; st->walking = false; st->sinceHost = 0; st->soundingNow = 0;   // 1.17.1: the heading and the walking state were kept, so a reset scene turned its head from where the last run left it
            for (auto& pk : st->peak) pk = 0.0;
            for (auto& m : st->meter) m = 0.0;
            limiter.reset(); outG = tOut; inP = outP = 0.0; klG = 1.0;
            mixG = tMix; duck = duckT = 1.0; alignKnown = snapDelays = false;
            for (auto& z : st->feedZ) z = 0.0;
            for (int s = 0; s < kSources; ++s) { st->airG[s] = st->airGT[s] = st->airLp[s] = st->airLpT[s] = 1.0; st->airZ[s] = st->airY[s] = 0.0; st->wayKey[s][0] = st->wayKey[s][1] = -2; st->srcRound[s] = -1; }
            st->airSnap = true;
            for (auto& on : st->srcOn) on = false; for (auto& on : st->roomOn) on = false;   // 1.25.0: kept, a reset scene fed its reverbs before the first control step, unlike a fresh one
            for (auto& row : st->cpl) for (auto& x : row) x = 0.0;
            for (auto& row : st->cplT) for (auto& x : row) x = 0.0;
            st->cLive = st->cHeld = 0.0; st->cplActive = st->tpActive = false;
            for (auto& x : st->cGain) x = 0.0; for (auto& x : st->cRate) x = 0.0; for (auto& x : st->rRT) x = 0.0;
            for (int a = 0; a < kRooms; ++a) { st->cHil[a] = Hilbert(); st->cEnv[a] = st->cMod[a] = st->cOwn[a] = 0.0; for (int b = 0; b < kRooms; ++b) { st->cTurn[a][b] = Turn(); st->cRng[a][b] = 2463534242u + 7919u * (uint32_t) (a * kRooms + b + 1); } }
            for (int r = 0; r < kRN; ++r) for (int c = 0; c < 8; ++c) st->tpG[r][c] = st->tpGT[r][c] = 1.0;
            st->v.fill (-1.0e9f); dirty = true;   // 2026-12-14 audit: the voices are cleared above, so their targets must be worked out again (reset() did not equal a fresh instance)
            st->bus.n = spatial.channels(); st->bus.clear();
        }
        int getLatencySamples() const { return limiter.latency(); }
        int maxLatencySamples() const { return limiter.latency(); }
        void regenerate (unsigned int) {}
        void command (int c) { if (c == 0) { st->pathT = 0.0; } }
        void setOutput (sk::OutMode m, double lfe) { if (m != mode) { mode = m; spatial.setMode (m); st->bus.n = spatial.channels(); for (auto& vo : st->voice) vo.cOk = false; } spatial.setLfe (lfe); }
        void setTransport (double, double, bool playing) { transportPlaying = playing; haveTransport = true; }
        void setPlayhead (long long samplePos, bool valid) { hostPos = samplePos; hostValid = valid; if (st) st->sinceHost = 0; }

        void setParams (const float* in)
        {
            // 1.17.1: a NaN or infinite value (a broken automation lane or a bad session) is replaced by the parameter's default; a NaN used to reach the heading,
            // which is smoothed from its own last value and so stayed NaN for good, and made every call look like a change (NaN != NaN)
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
            {
                const float x = std::isfinite (in[i]) ? in[i] : params()[i].def;
                if (x != st->v[(size_t) i]) { changed = true; st->v[(size_t) i] = x; }
            }
            if (! changed && ! dirty) return;
            dirty = false;
            const float* v = st->v.data();
            st->world.read (v);
            tOut = std::pow (10.0, v[pOutput] / 20.0); limiter.setCeiling (std::pow (10.0, v[pCeiling] / 20.0)); keepLevel = v[pKeepLevel] > 0.5f;
            tMix = v[pMix] >= kMixFull ? 1.0 : std::clamp ((double) v[pMix] * 0.01, 0.0, 1.0);
            kS = 1.0 - std::exp (-1.0 / (std::max (0.002, (double) v[pSmooth] * 0.001) * (sr > 0 ? sr : 48000.0)));
            st->geomChanged = true;
        }

        //======================================================================
        inline void processMulti (const double* in, int numIn, double* out) { processFrames (in, numIn, out, 1); }

        // Several samples at once (1.23.2; `in` and `out` hold 8 numbers a sample): exactly what processMulti gives one at a time, for much less work. Between two control
        // steps and two blocks of the reverbs nothing a voice reads depends on what the voices play, so the rings are filled first and each voice then runs through the
        // whole stretch with its state in registers.
        void processFrames (const double* in, int numIn, double* out, int count)
        {
            auto& S = *st;
            const int n = std::min (numIn, (int) kSources);
            S.numIn = n;
            while (count > 0)
            {
                int m = std::min (count, kHollowBlock - S.hollowFill);
                feedSources (in, n, 0, 1);
                if (--S.ctl <= 0) { S.ctl = kCtl; control(); }
                m = std::min (m, S.ctl);
                if (m > 1) { feedSources (in, n, 1, m); S.ctl -= m - 1; }
                renderStretch (n, out, m);
                in += 8 * m; out += 8 * m; count -= m;
            }
        }

    private:
        void feedSources (const double* in, int n, int j0, int j1)
        {
            auto& S = *st;
            S.sinceHost += j1 - j0;
            for (int s = 0; s < kSources; ++s)
            {
                float* ring = S.srcRing[(size_t) s].data();
                double me = S.meter[(size_t) s];
                const int node = S.srcRoom[s] >= 0 && S.srcRoom[s] < kRooms ? S.srcRoom[s] : kOutside;
                const bool on = S.srcOn[s], aimed = S.feedG[s] < 1.0, room = S.roomOn[node];
                for (int j = j0; j < j1; ++j)
                {
                    const double x = s < n ? in[8 * j + s] : 0.0;
                    ring[(S.wpos + j) & ringMask] = (float) x;
                    me = std::max (std::abs (x), me * 0.9997);
                    if (! on) continue;
                    // 1.18.0: a focused source puts less sound into the room in all, and less of the highs (Focus 0: exactly what it was)
                    double xr = x;
                    if (aimed) { S.feedZ[s] += (x - S.feedZ[s]) * S.feedLp[s]; xr = S.feedZ[s] * S.feedG[s]; }
                    if (node == kOutside)
                    {
                        S.airG[s] += (S.airGT[s] - S.airG[s]) * kS; S.airLp[s] += (S.airLpT[s] - S.airLp[s]) * kS;
                        S.airZ[s] += (xr - S.airZ[s]) * S.airLp[s]; S.airY[s] += (S.airZ[s] - S.airY[s]) * S.airLp[s]; xr = S.airY[s] * S.airG[s];
                    }
                    if (room) S.hollowIn[(size_t) node][(size_t) (S.hollowFill + j)] += (float) (xr * S.srcLin[s]);
                }
                S.meter[(size_t) s] = me;
            }
        }

        void renderStretch (int n, double* outs, int m)
        {
            auto& S = *st;
            if (S.cplActive)
            {
                // Coupling (1.21.0, the way it travels 1.22.0): the reverberant field of one room goes through the open doors into the reverb of the next. The field itself is
                // handed on (its pitch and its detail), but each way turns its phase slowly at random (about 2.5 Hz each side): a plain signal fed back round a loop of long
                // reverbs finds a narrow resonance and grows, where one whose phase keeps wandering adds up as power, and power handed on at less than the power lost cannot.
                // (1.21.0 handed on noise of the field's power in three bands instead: a chord next door came through as hiss.)
                // The bound: a model of the rooms' energy runs beside them (each fed by its own sound and by its neighbours, each losing it at its own rate). In it every room
                // gives on at most 85 % of what it loses, so it can only die away, and no door passes more than twice the model's power: whatever the reverbs do, so do they.
                for (int hbc = S.hollowFill; hbc < S.hollowFill + m; ++hbc)
                {
                double em[kRooms], live = 0.0;
                for (int a = 0; a < kRooms; ++a)
                {
                    const double x = S.roomOn[a] ? (double) S.hollowIn[(size_t) a][(size_t) hbc] : 0.0;
                    live += x * x;
                    S.cOwn[a] += (x * x - S.cOwn[a]) * cplKo;   // (1.25.0) what the room's own sources put in: it sets which way each door carries
                    double in = x * x; for (int b = 0; b < kRooms; ++b) if (b != a) in += S.cpl[b][a] * S.cpl[b][a] * S.cMod[b];
                    em[a] = S.cMod[a] + (in * S.cGain[a] - S.cMod[a]) * S.cRate[a];
                }
                for (int a = 0; a < kRooms; ++a) S.cMod[a] = em[a];
                S.cLive += (live - S.cLive) * (live > S.cLive ? cplKa : cplKr);   // all the sources together, now (10 ms up, 100 ms down) and as they were (2 s)
                S.cHeld = std::max (S.cLive, S.cHeld * (1.0 - cplKh));
                for (int a = 0; a < kRooms; ++a)
                {
                    double f = 0.0;
                    if (S.roomOn[a])
                    {
                        const auto& ro = S.roomOut[(size_t) a];
                        f = (double) ro[(size_t) hbc] + ro[(size_t) (kHollowBlock + hbc)] + ro[(size_t) (2 * kHollowBlock + hbc)] + ro[(size_t) (4 * kHollowBlock + hbc)]
                            + ro[(size_t) (5 * kHollowBlock + hbc)] + ro[(size_t) (6 * kHollowBlock + hbc)] + ro[(size_t) (7 * kHollowBlock + hbc)];   // the seven speakers add as power (they are not alike: measured)
                    }
                    double re, im; S.cHil[a].run (f, re, im);
                    S.cEnv[a] += (f * f - S.cEnv[a]) * cplKe;
                    const bool heard = S.cEnv[a] > 1.0e-12;   // (under -120 dB nothing is handed on: a room with nothing else in it can fall silent and rest)
                    const double lim = heard && S.cEnv[a] > 2.0 * em[a] ? std::sqrt (2.0 * em[a] / S.cEnv[a]) : 1.0;
                    for (int b = 0; b < kRooms; ++b)
                    {
                        if (a == b) continue;
                        double& g = S.cpl[a][b];
                        g += (S.cplT[a][b] - g) * kS;
                        if (g == 0.0 || ! heard || ! S.roomOn[b]) continue;
                        auto& w = S.cTurn[a][b];
                        const double c = w.c * w.dc - w.s * w.ds; w.s = w.s * w.dc + w.c * w.ds; w.c = c;
                        S.hollowIn[(size_t) b][(size_t) hbc] += (float) std::clamp (g * lim * (w.c * re - w.s * im), -kCouplingClip, kCouplingClip);
                    }
                }
                }
            }

            // the rooms' and the outdoors' reverb: collected in blocks, one block late; two channels for a door (left-ish and right-ish)
            for (int r = 0; r < kRN; ++r)
            {
                if (! S.roomOn[r]) continue;
                const float* ro = S.roomOut[(size_t) r].data();
                float* L1 = S.roomRingL[(size_t) r].data(); float* R1 = S.roomRingR[(size_t) r].data(); float* L2 = S.roomRingL2[(size_t) r].data(); float* R2 = S.roomRingR2[(size_t) r].data();
                for (int j = 0; j < m; ++j)
                {
                    const int hb = S.hollowFill + j, w = (S.wpos + j) & ringMask;
                    const double l = (ro[hb] + 0.707 * ro[2 * kHollowBlock + hb] + ro[4 * kHollowBlock + hb] + ro[6 * kHollowBlock + hb]) * 0.378;
                    const double rr = (ro[kHollowBlock + hb] + 0.707 * ro[2 * kHollowBlock + hb] + ro[5 * kHollowBlock + hb] + ro[7 * kHollowBlock + hb]) * 0.378;
                    L1[w] = (float) l; R1[w] = (float) rr;
                    // the other two mixes: (0 - 4) and (1 - 5), at the same power as the pair above and orthogonal to it (the reverb's outputs are not alike)
                    L2[w] = (float) ((ro[hb] - ro[4 * kHollowBlock + hb]) * 0.5);
                    R2[w] = (float) ((ro[kHollowBlock + hb] - ro[5 * kHollowBlock + hb]) * 0.5);
                }
            }

            const int nv = S.bus.n, row = (nv + 1) & ~1;   // the speakers of the bus, and the same in whole pairs (the odd one out is silent)
            double mixBus[kHollowBlock * sk::MaxV];
            std::fill (mixBus, mixBus + m * row, 0.0);
            int sounding = 0;
            for (int i = 0; i < kVoices; ++i)
            {
                Voice& vo = S.voice[(size_t) i];
                if (! vo.live) continue;
                if (row == 2)      runVoice<1> (vo, mixBus, m);   // stereo
                else if (row == 6) runVoice<3> (vo, mixBus, m);   // 5.1
                else if (row == 8) runVoice<4> (vo, mixBus, m);   // 7.1
                else               runVoice<6> (vo, mixBus, m);   // binaural (12)
                if (vo.live && vo.g > 1.0e-5) ++sounding;
            }
            S.soundingNow = sounding;

            double hvs[kHollowBlock][8] = {};
            for (int r = 0; r < kRN; ++r)
            {
                if (! S.roomOn[r]) continue;
                const float* ro = S.roomOut[(size_t) r].data();
                for (int j = 0; j < m; ++j)
                {
                    const int hb = S.hollowFill + j; double* hv = hvs[j];
                    S.wDiffuse[r] += (S.wDiffuseT[r] - S.wDiffuse[r]) * 0.002;
                    if (S.wDiffuse[r] < 1.0e-5) continue;
                    if (S.tpActive)   // Tail Position (1.21.0): each speaker's share of the tail follows where you stand
                        for (int c = 0; c < 8; ++c) { S.tpG[r][c] += (S.tpGT[r][c] - S.tpG[r][c]) * 0.002; hv[c] += ro[c * kHollowBlock + hb] * S.wDiffuse[r] * S.tpG[r][c]; }
                    else
                        for (int c = 0; c < 8; ++c) hv[c] += ro[c * kHollowBlock + hb] * S.wDiffuse[r];
                }
            }
            if ((S.hollowFill += m) >= kHollowBlock)
            {
                S.hollowFill = 0;
                for (int r = 0; r < kRN; ++r)
                {
                    if (! S.roomOn[r]) { S.hollowIn[(size_t) r].fill (0.0f); continue; }
                    float* o[8]; for (int c = 0; c < 8; ++c) o[c] = S.roomOut[(size_t) r].data() + (size_t) (c * kHollowBlock);
                    if (r == kRooms) S.air.process (S.hollowIn[(size_t) r].data(), o, kHollowBlock);
                    else S.hollow[r].process (S.hollowIn[(size_t) r].data(), nullptr, o, kHollowBlock);
                    S.hollowIn[(size_t) r].fill (0.0f);
                }
            }

            for (int j = 0; j < m; ++j)
            {
            double* out = outs + 8 * j;
            const double* hv = hvs[j];
            for (int c = 0; c < nv; ++c) S.bus.v[c] = mixBus[j * row + c];
            if (duck != duckT) duck = duckT > duck ? std::min (duckT, duck + 1.0 / (0.012 * sr)) : std::max (duckT, duck - 1.0 / (0.012 * sr));
            if (duck < 1.0) S.bus.scaleAll (duck);   // the voices dip while their delays change at once (see control(): Mix crossing 100)
            // the dry track for Mix: one sample back, where a direct sound with no travel time reads the ring too, so the two add in step
            double dry[8] = {};
            const bool mixing = mixG < 1.0 || tMix < 1.0;
            if (mixing) for (int c = 0; c < n; ++c) dry[c] = S.srcRing[(size_t) c][(size_t) ((S.wpos - 1) & ringMask)];
            S.wpos = (S.wpos + 1) & ringMask;

            double o8[8];
            spatial.render (S.bus, o8);
            foldReverb (hv, o8);
            outG += (tOut - outG) * 0.002;
            if (keepLevel)
            {
                // never louder than what went in (1.7.0): compare the power of the sources (with their Level) with the power coming out, 150 ms windows;
                // the gain only ever turns down, quickly, and comes back slowly. Quiet input holds it, so a tail is not eaten.
                double pi = 0.0, po = 0.0;
                for (int s = 0; s < kSources; ++s) if (S.srcOn[s]) { const double x = (double) S.srcRing[(size_t) s][(size_t) ((S.wpos - 1) & ringMask)] * S.srcLin[s]; pi += x * x; }
                for (int c = 0; c < 8; ++c) po += o8[c] * o8[c];
                const double a = 1.0 / (0.15 * sr);
                inP += (pi - inP) * a; outP += (po - outP) * a;
                if (inP > 1.0e-9 && outP > 1.0e-12)
                {
                    const double target = std::min (1.0, std::sqrt (inP / outP));
                    klG += (target - klG) * (target < klG ? 1.0 / (0.02 * sr) : 1.0 / (1.0 * sr));
                }
                else klG += (1.0 - klG) * (1.0 / (4.0 * sr));
            }
            else klG += (1.0 - klG) * 0.002;
            for (int c = 0; c < 8; ++c) o8[c] *= outG * klG;
            if (mixing)
            {
                mixG += (tMix - mixG) * (1.0 / (0.015 * sr));
                if (std::abs (tMix - mixG) < 1.0e-5) mixG = tMix;
                double d8[8]; dryToOut (dry, n, d8);
                for (int c = 0; c < 8; ++c) o8[c] = o8[c] * mixG + d8[c] * outG * (1.0 - mixG);
            }
            limiter.process (o8, 8);
            for (int c = 0; c < 8; ++c) { out[c] = o8[c]; S.peak[(size_t) c] = std::max (std::abs (o8[c]), S.peak[(size_t) c] * 0.99995); }
            }
        }

    public:

        // diagnostics for the tests (1.21.0): the biggest share of its own field any room passes on through its doors (the bound on the loop gain: below 0.85), and the gain
        // Tail Position now puts on speaker c (0 to 7) of the room you stand in (1 when it is off or you are outside)
        double couplingLoopGain() const { return st->cplLoop; }
        double tailPositionGain (int c) const { return st->lisRoom >= 0 && st->lisRoom < kRooms && c >= 0 && c < 8 ? st->tpG[st->lisRoom][c] : 1.0; }

        void fillView (View& vw) const
        {
            const auto& S = *st;
            vw.lisX = (float) S.lisX; vw.lisY = (float) S.lisY; vw.heading = (float) S.heading; vw.speed = (float) S.speed; vw.lisRoom = S.lisRoom;
            vw.pathTime = (float) S.pathU; vw.pathLength = (float) S.pathDur; vw.walking = S.walking;
            for (int s = 0; s < kSources; ++s)
            {
                auto& o = vw.src[s]; o.x = (float) S.srcX[s]; o.y = (float) S.srcY[s]; o.z = (float) S.srcZ[s]; o.room = S.srcRoom[s];
                o.meterDb = (float) (20.0 * std::log10 (S.meter[(size_t) s] + 1.0e-9)); o.distance = (float) S.srcDist[s]; o.directDb = (float) S.srcDirectDb[s]; o.hops = S.srcHops[s];
                o.through = S.srcThrough[s]; o.active = S.srcOn[s] && s < S.numIn; for (int k = 0; k < 3; ++k) o.via[k] = S.srcVia[s][k]; o.round = S.srcRound[s];
            }
            for (int r = 0; r < kRN; ++r) vw.roomWeight[r] = (float) S.wDiffuse[r];
            for (int c = 0; c < 8; ++c) vw.outPeakDb[c] = (float) (20.0 * std::log10 (S.peak[(size_t) c] + 1.0e-9));
            vw.voices = (float) S.soundingNow;
            vw.limitDb = (float) (20.0 * std::log10 (std::max (limiter.gainReduction(), 1.0e-6))); vw.keepDb = (float) (20.0 * std::log10 (std::max (klG, 1.0e-6)));
        }

    private:
        struct Voice
        {
            bool live = false, dying = false;
            int kind = 0, idx = 0;                  // kind 0: a source's ring; 1: a room's left channel; 2: its right; 3, 4: the second pair of mixes (Routes)
            double d = 0.0, dStep = 0.0, z1 = 0.0, z2 = 0.0, z3 = 0.0;
            double g = 0.0, lp = 1.0, mS = 1.0, sS = 0.0;                // smoothed towards the four below (kept side by side: see runVoice)
            double gT = 0.0, lpT = 1.0, mST = 1.0, sST = 0.0, sD = 0.0;  // mS, sS: the mirrored share and the scattered share of an echo; sD: how much later the scattered part comes
            sk::Pan pan {}, panT {};
            bool cOk = false; double cIfc = 0.0, cLp = 1.0, cAz = 0.0; sk::Pan cPan {};   // what setVoice worked out last time for the same tone and direction (a voice that stands still costs no exp, sin or pan law)
        };

        // two chains of all-passes a quarter turn apart (Niemitalo's coefficients: within 0.7 degrees from 0.1 % to 49.9 % of the sample rate)
        struct Hilbert
        {
            double x1[8] = {}, x2[8] = {}, y1[8] = {}, y2[8] = {}, dl = 0.0;
            inline double chain (double x, int from)
            {
                static constexpr double k[8] = { 0.6923878 * 0.6923878, 0.9360654322959 * 0.9360654322959, 0.9882295226860 * 0.9882295226860, 0.9987488452737 * 0.9987488452737,
                                                 0.4021921162426 * 0.4021921162426, 0.8561710882420 * 0.8561710882420, 0.9722909545651 * 0.9722909545651, 0.9952884791278 * 0.9952884791278 };
                for (int i = from; i < from + 4; ++i) { const double y = k[i] * (x + y2[i]) - x2[i]; x2[i] = x1[i]; x1[i] = x; y2[i] = y1[i]; y1[i] = y; x = y; }
                return x;
            }
            inline void run (double x, double& re, double& im) { re = dl; dl = chain (x, 0); im = chain (x, 4); }
        };
        struct Turn { double c = 1.0, s = 0.0, dc = 1.0, ds = 0.0, rate = 0.0; };   // a phasor, its step per sample, and how fast it turns now (rad / s)

        struct Beam { double focus = 0.0, ax = 0.0, ay = -1.0; };   // an aimed source: how focused, and the way it points on the plan

        struct State
        {
            double velHeading = 0.0;
            std::array<float, kNumParams> v {};
            geo::World world;
            std::array<std::vector<float>, kSources> srcRing;
            std::array<std::vector<float>, kRN> roomRingL, roomRingR;
            std::array<std::vector<float>, kRN> roomRingL2, roomRingR2;   // 1.21.0: a second, uncorrelated pair of mixes of the same reverb (for the second way of Routes)
            hollow::Engine hollow[kRooms];
            OutdoorAir air;                // 1.29.0: the outdoors has a tail of its own (it was a fifth Hollow)
            double airG[kSources], airGT[kSources], airLp[kSources], airLpT[kSources], airZ[kSources], airY[kSources]; bool airSnap = true;   // what a room or an object in the way takes off what a source sends to the air outdoors
            int wayKey[kSources][2] = {}, srcRound[kSources] = {};   // which way (its doors) each of a source's two direct voices is playing; the room the sound goes round
            std::array<std::array<float, kHollowBlock>, kRN> hollowIn {};
            std::array<std::array<float, 8 * kHollowBlock>, kRN> roomOut {};
            std::array<std::array<float, 22>, kRN> hollowKey {};
            std::array<Voice, kVoices> voice;
            Beam beam[kSources];
            double feedG[kSources] = { 1, 1, 1, 1, 1, 1, 1, 1 }, feedLp[kSources] = {}, feedZ[kSources] = {};
            double srcX[kSources] = {}, srcY[kSources] = {}, srcZ[kSources] = {}, srcLin[kSources] = {}, srcDist[kSources] = {}, srcDirectDb[kSources] = {};
            int srcRoom[kSources] = {}, srcHops[kSources] = {}, srcVia[kSources][3] = {};
            double rObj[kRN] = {};         // 1.23.0: what the objects in each room absorb (m^2 at 1 kHz)
            bool srcOn[kSources] = {}, srcThrough[kSources] = {};
            bool roomOn[kRN] = {};
            double wDiffuse[kRN] = {}, wDiffuseT[kRN] = {};
            double lisX = 0, lisY = 0, lisZ = 1.7, heading = 0, speed = 0, pathT = 0, pathU = 0, pathDur = 0;
            int lisRoom = kOutside; bool walking = false, haveHeading = false, first = true, geomChanged = true;
            sk::Bus bus;
            // 2026-12-22 (CPU): per-room surface tables worked out once per control step (not once per source) and the fixed sign / delay hash of every image (a constant)
            struct RoomSurf { bool valid = false; sk::room::PhysSurface surf[6] {}; float rough[6] {}; double rpow[6][4] {}; };
            RoomSurf roomSurf[kRooms];
            // 1.21.0 (opt-in, see docs/ATLAS.md "Coupled rooms, tail position, routes")
            double rOpen[kRN] = {};                                  // openness each room's Hollow was given (0 to 1)
            double cpl[kRooms][kRooms] = {}, cplT[kRooms][kRooms] = {};   // amplitude of the tail of room A put into room B's reverb input, now and at its target
            Hilbert cHil[kRooms]; double cEnv[kRooms] = {}, cOwn[kRooms] = {}, cLive = 0.0, cHeld = 0.0, cMod[kRooms] = {}, cGain[kRooms] = {}, cRate[kRooms] = {}, rRT[kRN] = {}; Turn cTurn[kRooms][kRooms]; uint32_t cRng[kRooms][kRooms] = {};   // each room's field in quadrature, its power (20 ms), and the slow turn of the phase each way
            bool cplActive = false; double cplLoop = 0.0;                   // the largest share of a room's own field it gives on through its doors (at most 0.85 x Coupling)
            double tpG[kRN][8], tpGT[kRN][8]; bool tpActive = false;      // the tail's gain on each of the 8 reverb outputs (Tail Position)
            State() { for (int r = 0; r < kRN; ++r) for (int c = 0; c < 8; ++c) tpG[r][c] = tpGT[r][c] = 1.0; }
            std::vector<double> imgHash;
            int wpos = 0, ctl = 0, hollowFill = 0, numIn = 2, soundingNow = 0;
            long long sinceHost = 0;
            double peak[8] = {}, meter[kSources] = {};
        };

        //----------------------------------------------------------------------
        const float* ringOf (const Voice& vo) const
        {
            const size_t i = (size_t) vo.idx;
            switch (vo.kind) { case 0: return st->srcRing[i].data(); case 1: return st->roomRingL[i].data(); case 2: return st->roomRingR[i].data(); case 3: return st->roomRingL2[i].data(); default: return st->roomRingR2[i].data(); }
        }
        // Cubic reads at m samples in a row, d[j] samples behind the place the ring is being written at sample j (w0 + j). Two at a time: a read feeds back into nothing.
        static inline void readRun (const float* ring, int mask, int w0, const double* d, double extra, double* y, int m)
        {
            const D2 ex = D2::of (extra), h = D2::of (0.5), k15 = D2::of (1.5), k20 = D2::of (2.0), k25 = D2::of (2.5);
            for (int j = 0; j < m; j += 2)   // (d and y have room for an even number: an odd run works out one sample too many, which nobody uses)
            {
                const D2 pos = D2::of ((double) (w0 + j), (double) (w0 + j + 1)) - D2::atLeast (D2::load (d + j) + ex, 1.0);
                int ia, ib;
                const D2 f = pos - pos.floorTo (ia, ib);
                ia = (ia - 1) & mask; ib = (ib - 1) & mask;
                D2 y0, y1, y2, y3;
                if (std::max (ia, ib) <= mask - 3) D2::quads (ring + ia, ring + ib, y0, y1, y2, y3);
                else
                {
                    auto at = [&] (int k) { return D2::of ((double) ring[(ia + k) & mask], (double) ring[(ib + k) & mask]); };
                    y0 = at (0); y1 = at (1); y2 = at (2); y3 = at (3);
                }
                const D2 c1 = h * (y2 - y0), c2 = y0 - k25 * y1 + k20 * y2 - h * y3, c3 = h * (y3 - y0) + k15 * (y1 - y2);
                (((c3 * f + c2) * f + c1) * f + y1).store (y + j);
            }
        }

        // One voice through m samples: its reads, its two low-passes, and its sample on every speaker of the bus (m rows of 2 x NP numbers). Every gain takes a step towards
        // its target each sample.
        template <int NP> void runVoice (Voice& vo, double* bus, int m)
        {
            const float* ring = ringOf (vo);
            double d[kHollowBlock + 1], ya[kHollowBlock + 1], yb[kHollowBlock + 1];
            for (int j = 0; j < m; ++j) d[j] = (vo.d += vo.dStep);
            d[m] = vo.d;
            readRun (ring, ringMask, st->wpos, d, 0.0, ya, m);
            const bool scat = vo.sS != 0.0 || vo.sST != 0.0;
            if (scat) readRun (ring, ringMask, st->wpos, d, vo.sD, yb, m);

            const D2 k = D2::of (kS), gT = D2::load (&vo.gT), mT = D2::load (&vo.mST);
            D2 gl = D2::load (&vo.g), ms = D2::load (&vo.mS);   // (g, lp) and (mS, sS)
            D2 p[NP], t[NP];
            for (int c = 0; c < NP; ++c) { p[c] = D2::load (vo.pan.g + 2 * c); t[c] = D2::load (vo.panT.g + 2 * c); }
            double z1 = vo.z1, z2 = vo.z2, z3 = vo.z3;
            const double slp = kScatterLp;
            const bool dying = vo.dying;
            for (int j = 0; j < m; ++j, bus += 2 * NP)
            {
                gl = gl + (gT - gl) * k;
                ms = ms + (mT - ms) * k;
                double y = ms.lo() * ya[j];
                if (scat) { const double sS = ms.hi(); if (sS != 0.0) { z3 += (yb[j] - z3) * slp; y += sS * z3; } }
                const double lp = gl.hi();
                z1 += (y - z1) * lp; z2 += (z1 - z2) * lp;
                const D2 out = D2::of (z2 * gl.lo());
                for (int c = 0; c < NP; ++c) { p[c] = p[c] + (t[c] - p[c]) * k; (D2::load (bus + 2 * c) + out * p[c]).store (bus + 2 * c); }
                if (dying && gl.lo() < 1.0e-6) { vo.live = false; vo.dying = false; break; }
            }
            vo.z1 = z1; vo.z2 = z2; vo.z3 = z3;
            gl.store (&vo.g); ms.store (&vo.mS);
            for (int c = 0; c < NP; ++c) p[c].store (vo.pan.g + 2 * c);
        }

        void foldReverb (const double* h, double* o) const
        {
            switch (mode)
            {
                case sk::OutMode::surround71: for (int c = 0; c < 8; ++c) if (c != 3) o[c] += h[c]; break;
                case sk::OutMode::surround51: o[0] += h[0]; o[1] += h[1]; o[2] += h[2]; o[4] += 0.7071 * (h[4] + h[6]); o[5] += 0.7071 * (h[5] + h[7]); break;
                default: o[0] += h[0] + 0.5 * h[2] + 0.6 * h[4] + 0.45 * h[6]; o[1] += h[1] + 0.5 * h[2] + 0.6 * h[5] + 0.45 * h[7]; break;
            }
        }

        // the track's own channels (kit order) on the output's speakers: the same speaker where there is one, folded where there is not
        void dryToOut (const double* d, int n, double* o) const
        {
            for (int c = 0; c < 8; ++c) o[c] = 0.0;
            if (n <= 1) { o[0] = o[1] = d[0]; return; }
            switch (mode)
            {
                case sk::OutMode::surround71: for (int c = 0; c < 8; ++c) o[c] = d[c]; break;
                case sk::OutMode::surround51:
                    for (int c = 0; c < 6; ++c) o[c] = d[c];
                    if (n > 6) { o[4] = 0.7071 * (d[4] + d[6]); o[5] = 0.7071 * (d[5] + d[7]); }
                    break;
                default: o[0] = d[0] + 0.7071 * (d[2] + d[4] + d[6]); o[1] = d[1] + 0.7071 * (d[2] + d[5] + d[7]); break;
            }
        }

        // ---- aimed sources (1.18.0) -----------------------------------------------------------------------------------
        // A source with a Focus beams its sound along its aim. t is 0 on the axis and 1 straight behind: the loss is 12 dB x Focus x t, and the highs go
        // sooner (a low-pass from 20 kHz on the axis to 1.2 kHz behind at full Focus), as with a voice or a loudspeaker. (dx, dy, dz) is the way the sound
        // LEAVES the source. Focus 0 returns nothing at all, so a scene without it renders exactly as before.
        static void beam (const Beam& b, double dx, double dy, double dz, double& g, double& ifc)
        {
            if (b.focus <= 0.0) return;
            const double len = std::sqrt (dx * dx + dy * dy + dz * dz);
            const double c = (dx * b.ax + dy * b.ay) / std::max (len, 0.3);   // (closer than 30 cm the way it points fades out: no jump when you walk through a source)
            const double ft = b.focus * 0.5 * (1.0 - std::clamp (c, -1.0, 1.0));
            g *= std::pow (10.0, -12.0 * ft / 20.0);
            ifc += ft * ft * ft * (1.0 / (1200.0 * 1200.0) - 1.0 / (20000.0 * 20000.0));
        }

        // ---- the voices ---------------------------------------------------------------------------------------------
        void setVoice (int i, bool on, int kind, int idx, double delay, double gain, double ifc, double az, double scatter = 0.0, double scatterDelay = 0.0)
        {
            Voice& vo = st->voice[(size_t) i];
            if (! on || std::abs (gain) < 1.0e-6)
            {
                if (vo.live && ! vo.dying) { vo.dying = true; vo.gT = 0.0; vo.dStep = 0.0; }
                return;
            }
            double lpT; sk::Pan tgt;
            if (vo.cOk && vo.cIfc == ifc && vo.cAz == az) { lpT = vo.cLp; tgt = vo.cPan; }
            else
            {
                const double fc = ifc > 1.0 / (15000.0 * 15000.0) ? 1.0 / std::sqrt (ifc) : 0.0;
                lpT = fc > 0.0 ? 1.0 - std::exp (-2.0 * geo::kPi * fc / sr) : 1.0;
                spatial.placePan (tgt, az, 0.0, std::clamp (std::sin (az), -1.0, 1.0));
            }
            if (! vo.live)
            {
                vo = Voice(); vo.live = true; vo.d = delay; vo.g = 0.0; vo.lp = lpT; vo.pan = tgt;
            }
            vo.cOk = true; vo.cIfc = ifc; vo.cAz = az; vo.cLp = lpT; vo.cPan = tgt;
            vo.dying = false; vo.kind = kind; vo.idx = idx;
            vo.gT = gain; vo.lpT = lpT; vo.panT = tgt;
            const double s = std::clamp (std::abs (scatter), 0.0, 0.95);
            vo.mST = std::sqrt (1.0 - s * s); vo.sST = scatter < 0.0 ? -s : s; vo.sD = scatterDelay;
            double dStep = (delay - vo.d) / (double) kCtl;
            // 1.17.1: a delay that has to move far in one control step (a listener or source jump, Doppler switched on, a preset) used to be crossed at up to
            // hundreds of samples per sample: a zipper of backwards and fast-forward reading (a Doppler of many times the speed of sound). The rate is limited to
            // 0.3 samples per sample (about 100 m/s: up to 1.3 times the pitch); walking, cars and anything under that are bit for bit as before.
            dStep = std::clamp (dStep, -kMaxDelayRate, kMaxDelayRate);
            if (! doppler) dStep = std::clamp (dStep, -0.002, 0.002);   // no pitch shift: a delay that moves, moves slowly
            if (snapDelays) { vo.d = delay; dStep = 0.0; }
            vo.dStep = dStep;
        }

        double distGain (double L) const
        {
            const auto& v = st->v;
            const double ref = v[pRefDist], maxD = v[pMaxDist];
            const double ratio = ref / std::max (L, ref);
            double g = v[pRolloff] == 1.0f ? ratio : std::pow (ratio, (double) v[pRolloff]);   // (pow (x, 1) is x exactly: Rolloff 1 is the usual case)
            if (L > maxD) g *= std::max (0.0, 1.0 - (L - maxD) / (0.25 * maxD));
            return g;
        }
        double airIfc (double L) const { return 1.0 / (20000.0 * 20000.0) + (st->v[pAir] > 0.5f ? L * 4.0e-10 : 0.0); }
        static double azimuthOf (double dx, double dy, double heading) { return sk::wrapPi (std::atan2 (dx, -dy) - heading); }

        // ---- the control step -----------------------------------------------------------------------------------------
        void updateListener (double dt)
        {
            auto& S = *st; const float* v = S.v.data();
            const float ch = v[pCharacter] * 0.01f;   // 1.26.0: how the materials sound (SkRoom.h)
            const double px = S.lisX, py = S.lisY;
            S.walking = false; S.pathDur = 0.0;
            double nx = v[pLisX], ny = v[pLisY];
            if (v[pPathOn] > 0.5f)
            {
                const int n = std::clamp ((int) std::lround (v[pPathCount]), 2, kWay);
                const double t0 = v[pWay (0, 2)], tN = std::max (t0 + 0.01, (double) v[pWay (n - 1, 2)]);
                const double dur = tN - t0; S.pathDur = dur; S.walking = true;
                const double speedMul = v[pPathSpeed];
                if (v[pPathSync] > 0.5f && hostValid) S.pathT = ((double) hostPos + (double) S.sinceHost) / sr;
                else if (! haveTransport || transportPlaying) S.pathT += dt;
                double u = S.pathT * speedMul;
                const int loopMode = (int) std::lround (v[pPathLoop]);
                if (loopMode == loopOnce) u = std::clamp (u, 0.0, dur);
                else if (loopMode == loopLoop) u = std::fmod (std::max (u, 0.0), dur);
                else { const double m = std::fmod (std::max (u, 0.0), 2.0 * dur); u = m > dur ? 2.0 * dur - m : m; }
                S.pathU = u;
                const double t = t0 + u;
                int k = 0; while (k < n - 2 && t > v[pWay (k + 1, 2)]) ++k;
                const double ta = v[pWay (k, 2)], tb = std::max (ta + 1.0e-6, (double) v[pWay (k + 1, 2)]);
                const double f = std::clamp ((t - ta) / (tb - ta), 0.0, 1.0);
                nx = v[pWay (k, 0)] + (v[pWay (k + 1, 0)] - v[pWay (k, 0)]) * f;
                ny = v[pWay (k, 1)] + (v[pWay (k + 1, 1)] - v[pWay (k, 1)]) * f;
            }
            S.lisX = nx; S.lisY = ny; S.lisZ = v[pLisZ];
            if (S.first) { S.first = false; S.speed = 0.0; }
            else
            {
                const double vx = (nx - px) / dt, vy = (ny - py) / dt, sp = std::hypot (vx, vy);
                S.speed += (sp - S.speed) * 0.2;
                if (sp > 0.15) { S.velHeading = std::atan2 (vx, -vy); S.haveHeading = true; }
            }
            const int mode = (int) std::lround (v[pFaceMode]);
            double target = v[pFace] * geo::kPi / 180.0;
            if (mode == faceWalk && S.haveHeading) target = S.velHeading;
            else if (mode == faceSource) target = std::atan2 (S.srcX[0] - nx, -(S.srcY[0] - ny));
            S.heading = sk::wrapPi (S.heading + sk::wrapPi (target - S.heading) * (1.0 - std::exp (-dt / (mode == faceFixed ? 0.05 : 0.35))));
            S.lisRoom = S.world.roomAt (nx, ny);
        }

        // ---- 1.21.0: coupled rooms, tail position, routes -------------------------------------------------------------------------
        static int extraRouteVoice (int room, int k) { return kSources * kVoicesPerSource + 2 * kRN + (((k - 1) * kRN + room) * 2); }   // k = 1, 2: the second and third way
        void extraRoutesOff (int room, int from)
        {
            for (int k = from; k < kTailRoutes; ++k) { const int v0 = extraRouteVoice (room, k); setVoice (v0, false, 1, room, 0, 0, 0, 0); setVoice (v0 + 1, false, 2, room, 0, 0, 0, 0); }
        }

        // the equivalent absorption area of a room (Hollow's own sum at 1 kHz, with its openness), A' = S a / (1 - a), a = min (A / S, 0.98): the reverberant field of
        // unit source power has energy 16 pi / A' (the same law Hollow's Natural level follows)
        static double roomAbsorption (const geo::Room& R, double openness, double objects, float ch)
        {
            const double Sx = R.d * R.h, Sy = R.w * R.h, Sz = R.w * R.d, S = 2.0 * (Sx + Sy + Sz), fo = 0.3 * openness;
            const double aw = (1.0 - fo) * sk::room::materialAlpha7 (R.wall, 3, ch) + fo;
            const double A = 2.0 * Sx * aw + 2.0 * Sy * aw + Sz * ((double) sk::room::materialAlpha7 (R.floor, 3, ch) + (double) sk::room::materialAlpha7 (R.ceil, 3, ch)) + objects;
            const double a = std::min (A / S, 0.98);
            return S * a / (1.0 - a);
        }

        void controlRooms2 (geo::V2 lis, double /*wallScale*/)
        {
            auto& S = *st; const float* v = S.v.data();

            // ---- Coupling. Energy flows through each open door, from the reverberant field of one room into the reverb of the other. A door of area S_d lets the field
            // of A (energy e_A, as the reverb gives it back) carry a power c S_d e_A / (4 kappa) into B; the reverb of B turns a source of power x^2 into 16 pi x^2 / A'_B,
            // so the equivalent input of B is x_B^2 = S_d e_A / (16 pi), whatever B is (its own walls make it ring and decay: a dead room beside a live one follows the live one's decay).
            // The most a room gives on is 85 % of what it loses to the doors (S_d <= A' in Hollow: an open door is an absorber), so the energy handed on round any loop of rooms is
            // at most 0.85 per hop, and the injection is clipped on top of that (kCouplingClip), so the whole thing is bounded for any setting.
            const double amt = std::clamp ((double) v[pCoupling] * 0.01, 0.0, 1.0);
            double maxNow = 0.0; S.cplLoop = 0.0;
            for (int a = 0; a < kRooms; ++a) for (int b = 0; b < kRooms; ++b) maxNow = std::max (maxNow, S.cpl[a][b]);
            for (int a = 0; a < kRooms; ++a) for (int b = 0; b < kRooms; ++b) S.cplT[a][b] = 0.0;
            if (amt > 0.0)
            {
                double Se[kRooms][kRooms] = {};
                for (int q = 0; q < kPortals; ++q)
                {
                    const auto& P = S.world.portal[q];
                    if (! P.on || P.a < 0 || P.a >= kRooms || P.b < 0 || P.b >= kRooms || P.a == P.b || ! S.roomOn[P.a] || ! S.roomOn[P.b]) continue;
                    const double ap = geo::apertureGain (P.open, geo::doorLeak (P)), se = P.area() * ap * ap;   // a closed door leaks -13 dB in amplitude: its area counts at the square of that
                    Se[P.a][P.b] += se; Se[P.b][P.a] += se;
                }
                const double trimInv = 1.0 / std::pow (10.0, (double) v[pReverb] / 20.0);
                for (int a = 0; a < kRooms; ++a)
                {
                    if (S.roomOn[a] && S.wpos % (16 * kCtl) < kCtl) { hollow::View hv; S.hollow[a].fillView (hv); S.rRT[a] = std::max ({ hv.rt60[0], hv.rt60[1], hv.rt60[2] }); }   // (now and then: the reverb works it out as it runs)
                    if (S.rRT[a] <= 0.0) S.rRT[a] = 1.0;
                    S.cGain[a] = S.roomOn[a] ? 16.0 * geo::kPi / (roomAbsorption (S.world.room[a], S.rOpen[a], S.rObj[a], v[pCharacter] * 0.01f) * trimInv * trimInv) : 0.0;
                    S.cRate[a] = std::min (1.0, 13.8155 / (std::max (S.rRT[a], 0.05) * sr));
                }
                for (int a = 0; a < kRooms; ++a)
                {
                    double tot = 0.0; for (int b = 0; b < kRooms; ++b) tot += Se[a][b];
                    if (tot <= 0.0) continue;
                    const double aAbs = roomAbsorption (S.world.room[a], S.rOpen[a], S.rObj[a], v[pCharacter] * 0.01f), cap = 0.85 * aAbs, sc = std::min (1.0, cap / tot);
                    S.cplLoop = std::max (S.cplLoop, sc * amt * tot / aAbs);
                    for (int b = 0; b < kRooms; ++b) S.cplT[a][b] = Se[a][b] > 0.0 ? std::sqrt (sc * amt * Se[a][b] / (16.0 * geo::kPi)) * trimInv : 0.0;
                }
                // (1.25.0) One way while a sound plays. Sent both ways, it went round a loop of two reverbs, which rang where both happened to be strong: a steady sound
                // swung by 11 dB. So a door carries from the louder room to the quieter one only (a room's level is its own sources' or what reaches it from its
                // neighbours), and both ways again when the sources fall away (10 to 20 dB under what they were), so a long hall still rings back into a small room.
                const double drop = 10.0 * std::log10 ((S.cLive + 1.0e-30) / (S.cHeld + 1.0e-30)), back = S.cLive < 1.0e-10 ? 1.0 : std::clamp ((-10.0 - drop) / 10.0, 0.0, 1.0);
                double lvl[kRooms];
                for (int a = 0; a < kRooms; ++a) lvl[a] = S.roomOn[a] ? S.cOwn[a] : 0.0;
                for (int pass = 1; pass < kRooms; ++pass)
                    for (int a = 0; a < kRooms; ++a) for (int b = 0; b < kRooms; ++b)
                        if (a != b && Se[a][b] > 0.0) lvl[b] = std::max (lvl[b], lvl[a] * std::min (0.85, Se[a][b] / roomAbsorption (S.world.room[a], S.rOpen[a], S.rObj[a], v[pCharacter] * 0.01f)));
                for (int a = 0; a < kRooms; ++a) for (int b = 0; b < kRooms; ++b)
                    if (S.cplT[a][b] > 0.0)   // (within 3 dB of each other the two ways cross over, so nothing switches)
                    {
                        const double way = std::clamp (0.5 + 10.0 * std::log10 ((lvl[a] + 1.0e-30) / (lvl[b] + 1.0e-30)) / 6.0, 0.0, 1.0);
                        S.cplT[a][b] *= std::sqrt (way + (1.0 - way) * back);
                    }
            }
            S.cplActive = amt > 0.0 || maxNow > 1.0e-7;
            if (S.cplActive)   // the turn of the phase: a rate that wanders round 0, about 2.5 Hz rms, over a quarter of a second
                for (int a = 0; a < kRooms; ++a) for (int b = 0; b < kRooms; ++b)
                {
                    if (a == b) continue;
                    uint32_t& x = S.cRng[a][b]; x ^= x << 13; x ^= x >> 17; x ^= x << 5;
                    auto& w = S.cTurn[a][b];
                    const double u = ((double) x * (1.0 / 4294967296.0) - 0.5) * 3.4641016151377544;   // uniform, variance 1
                    w.rate += (u * 2.0 * geo::kPi * kTurnHz * std::sqrt ((2.0 - cplTurnK) / cplTurnK) - w.rate) * cplTurnK;
                    const double ph = w.rate / sr, n = 1.0 / std::sqrt (w.c * w.c + w.s * w.s);
                    w.dc = std::cos (ph); w.ds = std::sin (ph); w.c *= n; w.s *= n;
                }
            if (! S.cplActive) for (int a = 0; a < kRooms; ++a) for (int b = 0; b < kRooms; ++b) S.cpl[a][b] = 0.0;

            // ---- Tail Position: inside the room you stand in, the tail leans towards its open doors and its more reflective walls (smoothly, whatever you do).
            // Each of the 8 reverb outputs sits at a speaker; the tail's directions get p (az) = 1 + sum of lobes (one for each open door, one for each wall more
            // reflective than the room's mean, the doors' walls less), the gains are sqrt (p / mean p) so the total energy over the speakers stays; and the whole is a little louder
            // by the reflective end and quieter by a door (at most 1.5 dB at 100 %).
            const double tp = std::clamp ((double) v[pTailPos] * 0.01, 0.0, 1.0);
            double dev = 0.0;
            for (int r = 0; r < kRN; ++r) for (int c = 0; c < 8; ++c) dev = std::max (dev, std::abs (S.tpG[r][c] - 1.0));
            for (int r = 0; r < kRN; ++r) for (int c = 0; c < 8; ++c) S.tpGT[r][c] = 1.0;
            if (tp > 0.0 && S.lisRoom >= 0 && S.lisRoom < kRooms && S.roomOn[S.lisRoom])
            {
                const int r = S.lisRoom; const auto& R = S.world.room[r];
                static const double azDeg[8] = { -30, 30, 0, 0, -90, 90, -150, 150 };
                double lobeAz[kPortals + 4], lobeA[kPortals + 4]; int nl = 0;
                const double Lm = std::sqrt (R.w * R.d), reach = 0.6 * Lm;
                double Dsum = 0.0, Rsum = 0.0, openW[4] = { 0, 0, 0, 0 };
                for (int q = 0; q < kPortals; ++q)
                {
                    const auto& P = S.world.portal[q];
                    if (! P.on || (P.a != r && P.b != r)) continue;
                    const geo::V2 pt = P.pointIn (r);
                    const double dx = pt.x - lis.x, dy = pt.y - lis.y, d = std::hypot (dx, dy), ap = geo::apertureGain (P.open, geo::doorLeak (P)), Aq = P.area() * ap * ap;
                    const double sq = Aq / (Aq + 2.0) * std::exp (-d / reach), fade = std::min (1.0, d / 0.7), fade2 = fade * fade * (3.0 - 2.0 * fade);
                    Dsum += sq * fade2;
                    lobeAz[nl] = azimuthOf (dx, dy, S.heading); lobeA[nl] = 4.5 * sq * fade2; ++nl;
                    // which wall it is in (the nearest), for that wall's absorption
                    const double dw[4] = { std::abs (pt.x - R.x), std::abs (pt.x - R.x1()), std::abs (pt.y - R.y), std::abs (pt.y - R.y1()) };
                    int wi = 0; for (int k = 1; k < 4; ++k) if (dw[k] < dw[wi]) wi = k;
                    openW[wi] += P.area() * P.open;
                }
                const double areaW[4] = { R.d * R.h, R.d * R.h, R.w * R.h, R.w * R.h };
                double alW[4], aMean = 0.0, aTot = 0.0;
                const double aMat = sk::room::materialAlpha7 (R.wall, 3, v[pCharacter] * 0.01f);
                for (int k = 0; k < 4; ++k) { const double fw = std::min (1.0, openW[k] / areaW[k]); alW[k] = (1.0 - fw) * aMat + fw; aMean += alW[k] * areaW[k]; aTot += areaW[k]; }
                aMean /= aTot;
                const double dWall[4] = { lis.x - R.x, R.x1() - lis.x, lis.y - R.y, R.y1() - lis.y };
                const double nx[4] = { -1, 1, 0, 0 }, ny[4] = { 0, 0, -1, 1 };
                for (int k = 0; k < 4; ++k)
                {
                    const double rho = (aMean - alW[k]) / (aMean + 0.05), pr = std::exp (-std::max (dWall[k], 0.0) / reach);
                    if (rho <= 0.0) continue;
                    Rsum += rho * pr;
                    lobeAz[nl] = azimuthOf (nx[k], ny[k], S.heading); lobeA[nl] = 1.8 * rho * pr; ++nl;
                }
                double tot = 0.0; for (int i = 0; i < nl; ++i) tot += lobeA[i];
                const double k = tot > 4.5 ? 4.5 / tot : 1.0;   // the peak of the sum of lobes never passes 1 + 4.5 (a speaker at most about 8 dB over the mean)
                double p[8], mean = 0.0;
                for (int c = 0; c < 8; ++c)
                {
                    p[c] = 1.0;
                    for (int i = 0; i < nl; ++i) { const double x = 0.5 * (1.0 + std::cos (azDeg[c] * geo::kPi / 180.0 - lobeAz[i])); p[c] += tp * k * lobeA[i] * x * x; }
                    if (c != 3) mean += p[c] / 7.0;
                }
                const double lev = std::pow (10.0, 1.5 * tp * std::tanh (3.0 * (Rsum - Dsum)) / 20.0);
                for (int c = 0; c < 8; ++c) S.tpGT[r][c] = c == 3 ? 1.0 : std::sqrt (p[c] / mean) * lev;
            }
            for (int r = 0; r < kRN; ++r) for (int c = 0; c < 8; ++c) dev = std::max (dev, std::abs (S.tpGT[r][c] - 1.0));
            S.tpActive = dev > 1.0e-6;
            if (! S.tpActive) for (int r = 0; r < kRN; ++r) for (int c = 0; c < 8; ++c) S.tpG[r][c] = 1.0;
        }

        void control()
        {
            auto& S = *st; const float* v = S.v.data(); const double dt = (double) kCtl / sr;
            const float ch = v[pCharacter] * 0.01f;
            // Mix under 100 (1.18.0) leaves the travel time out, or the direct sound would comb against the dry track. Crossing over changes every delay at
            // once, so the voices dip for a moment (12 ms down, 12 up) and their delays move while nothing is heard; the reverb goes on.
            {
                const bool align = v[pMix] < kMixFull, dop = v[pDoppler] > 0.5f;
                if (! alignKnown) { alignKnown = true; aligned = align; }
                else if (align != aligned)
                {
                    if (! dop) aligned = align;
                    else { duckT = 0.0; if (duck <= 0.0) { aligned = align; snapDelays = true; duckT = 1.0; } }
                }
                else duckT = 1.0;
                doppler = dop && ! aligned;
            }
            for (int s = 0; s < kSources; ++s)
            {
                S.srcX[s] = v[pSource (s, sfX)]; S.srcY[s] = v[pSource (s, sfY)]; S.srcZ[s] = v[pSource (s, sfZ)];
                S.srcOn[s] = v[pSource (s, sfOn)] > 0.5f && s < S.numIn;
                S.srcRoom[s] = S.world.roomAt (S.srcX[s], S.srcY[s]);
                S.srcLin[s] = std::pow (10.0, v[pSource (s, sfLevel)] / 20.0);
            }
            updateListener (dt);
            for (auto& rs : S.roomSurf) rs.valid = false;
            const geo::V2 lis { S.lisX, S.lisY };
            for (int s = 0; s < kSources; ++s)
            {
                auto& b = S.beam[s];
                b.focus = std::clamp ((double) v[pAim (s, afFocus)] * 0.01, 0.0, 1.0);
                if (v[pAim (s, afTrack)] > 0.5f)
                {
                    const double dx = lis.x - S.srcX[s], dy = lis.y - S.srcY[s], l = std::hypot (dx, dy);
                    if (l > 0.05) { b.ax = dx / l; b.ay = dy / l; }   // (standing on the source: it keeps the way it pointed)
                }
                else { const double a = v[pAim (s, afAim)] * geo::kPi / 180.0; b.ax = std::sin (a); b.ay = -std::cos (a); }
                // what the room gets: the mean power over every direction (its square root), and duller, whichever way the source points
                const double k = 1.2 * b.focus * 2.302585093;
                S.feedG[s] = b.focus > 0.0 ? std::sqrt ((1.0 - std::exp (-k)) / k) : 1.0;
                S.feedLp[s] = 1.0 - std::exp (-2.0 * geo::kPi * std::min (0.45 * sr, 20000.0 / (1.0 + 3.0 * b.focus)) / sr);
            }
            const double wallScale = v[pWallLoss];
            double erWeight = 1.0;   // the room's first echoes fade in over the first metres inside a doorway (outside there are none), so walking in has no step
            if (S.lisRoom >= 0 && S.lisRoom < kRooms)
                for (int q = 0; q < kPortals; ++q)
                {
                    const auto& P = S.world.portal[q];
                    if (! P.on || (P.a != S.lisRoom && P.b != S.lisRoom) || P.open < 0.05) continue;
                    erWeight = std::min (erWeight, 1.0 - std::exp (-geo::dist (P.pointIn (S.lisRoom), lis) / 1.2));
                }
            const double earlyLin = std::pow (10.0, v[pEarly] / 20.0) * erWeight, echoLin = std::pow (10.0, v[pEchoRefl] / 20.0);
            const int earlyOrder = std::clamp ((int) std::lround (v[pEarlyOrder]), 1, 3);
            const double scatterAmt = v[pScatter];

            for (int s = 0; s < kSources; ++s)
            {
                const int base = s * kVoicesPerSource;
                if (! S.srcOn[s])
                {
                    for (int k = 0; k < kVoicesPerSource; ++k) setVoice (base + k, false, 0, s, 0, 0, 0, 0);
                    S.srcDist[s] = 0.0; S.srcDirectDb[s] = -120.0; S.srcHops[s] = 0; S.srcThrough[s] = false; S.srcRound[s] = -1; S.wayKey[s][0] = S.wayKey[s][1] = -2;
                    continue;
                }
                const geo::V2 src { S.srcX[s], S.srcY[s] };
                const double dz = S.srcZ[s] - S.lisZ;
                const double straight = std::sqrt (geo::dist (src, lis) * geo::dist (src, lis) + dz * dz);
                const int A = S.srcRoom[s], B = S.lisRoom;
                geo::Route rt[2]; const int nrt = geo::findRoutes (S.world, src, A, lis, B, rt, wallScale, 2, S.srcZ[s], S.lisZ);
                S.srcDist[s] = straight; S.srcHops[s] = nrt > 0 ? rt[0].n : -1; for (int k = 0; k < 3; ++k) S.srcVia[s][k] = nrt > 0 && k < rt[0].n ? rt[0].portalIdx[k] : -1;
                double Lref = straight;
                // 1.29.0: what stands between two points outdoors (a room, a big object) takes half its dB, and the same highs, off what the source sends to the air: the rest
                // of the forest still answers, but the house no longer changes nothing
                {
                    const bool out = A == kOutside && B == kOutside && nrt > 0; const double k = out ? rt[0].ifc : 0.0;
                    S.airGT[s] = out ? std::sqrt (std::min (1.0, rt[0].gain)) : 1.0;
                    S.airLpT[s] = k > 1.0e-9 ? 1.0 - std::exp (-2.0 * geo::kPi * std::min (1.0 / std::sqrt (k), 0.45 * sr) / sr) : 1.0;
                    if (S.airSnap) { S.airG[s] = S.airGT[s]; S.airLp[s] = S.airLpT[s]; }
                }
                // an object in the way takes the room's first echoes too, by half its dB (they come by other ways, so a free-standing block takes little of them
                // and one from wall to wall takes most)
                const double earlyOcc = nrt > 0 ? std::sqrt (std::min (1.0, rt[0].gain)) : 1.0;

                // the direct way (or the ways through the doors): the best two, blended by how nearly equal they are
                double w1 = 1.0;
                if (nrt == 2) { const double a = std::pow (rt[0].score, 4.0), b = std::pow (rt[1].score, 4.0); w1 = a / std::max (a + b, 1.0e-30); }
                S.srcDirectDb[s] = -120.0;
                S.srcRound[s] = nrt > 0 && rt[0].n == 0 ? rt[0].round : -1;
                // 1.29.0: a voice stays with its way (its doors), whichever of the two is louder now: when they changed places the two voices swapped delays and directions
                auto keyOf = [&rt] (int k) { int q = 0; for (int i = 0; i < rt[k].n; ++i) q = q * (kPortals + 1) + rt[k].portalIdx[i] + 1; return q; };
                int slotOf[2] = { 0, 1 };
                if (nrt > 0 && (S.wayKey[s][1] == keyOf (0) || (nrt == 2 && S.wayKey[s][0] == keyOf (1)))) { slotOf[0] = 1; slotOf[1] = 0; }
                S.wayKey[s][slotOf[0]] = nrt > 0 ? keyOf (0) : -2; S.wayKey[s][slotOf[1]] = nrt == 2 && w1 < 0.999 ? keyOf (1) : -2;
                for (int k = 0; k < 2; ++k)
                {
                    const int slot = slotOf[k] == 0 ? base : base + kVoicesPerSource - 1;
                    if (k < nrt && (k == 0 || w1 < 0.999))
                    {
                        const auto& r = rt[k];
                        const double L = std::sqrt (r.len * r.len + dz * dz);
                        if (k == 0) Lref = L;
                        const double wgt = A == B ? std::sqrt (k == 0 ? w1 : 1.0 - w1) : k == 0 ? w1 : 1.0 - w1;   // (round a room or through it: two different ways, added as power)
                        double g = S.srcLin[s] * distGain (L) * r.gain * wgt, ifcB = 0.0;
                        { const geo::V2 first = r.n > 0 ? r.pt[0] : lis; beam (S.beam[s], first.x - src.x, first.y - src.y, r.n > 0 ? 0.0 : -dz, g, ifcB); }
                        const double az = azimuthOf (r.firstFromEnd.x - lis.x, r.firstFromEnd.y - lis.y, S.heading);
                        setVoice (slot, true, 0, s, doppler ? L / geo::kSound * sr : 0.0, g, airIfc (L) + r.ifc + ifcB, az);
                        if (k == 0) S.srcDirectDb[s] = 20.0 * std::log10 (g + 1.0e-9);
                    }
                    else setVoice (slot, false, 0, s, 0, 0, 0, 0);
                }

                // through the walls
                // 1.11.1: whether the line crosses a wall is asked at Wall Loss 1, so Wall Loss 0 lets everything through (it used to switch the voice off,
                // as if the wall were not there at all: Behind the Wall was silent whatever the setting)
                const bool same = A == B && ! geo::aroundRooms (S.world, A, src, lis, S.srcZ[s], S.lisZ).blocked;   // 1.29.0: nothing in the way (or the line goes over it): there is no wall to come through
                int nWalls = 0; const double tl1 = same ? 0.0 : geo::wallLossDb (S.world, src, lis, 1.0, nullptr, nullptr, &nWalls);
                const bool crosses = nWalls > 0;   // 1.26.0: a wall that stops nothing (open air) lets the sound through; it was silent
                const double tl = tl1 * wallScale;
                double wallIfc = 0.0, wallGain = 1.0; if (crosses) geo::wallLossDb (S.world, src, lis, wallScale, &wallIfc, &wallGain);
                S.srcThrough[s] = crosses;
                if (crosses && tl1 < 100.0)
                {
                    double g = S.srcLin[s] * distGain (straight) * wallGain, ifcB = 0.0;
                    beam (S.beam[s], lis.x - src.x, lis.y - src.y, -dz, g, ifcB);
                    setVoice (base + 1, true, 0, s, doppler ? straight / geo::kSound * sr : 0.0, g, airIfc (straight) + ifcB + wallIfc, azimuthOf (src.x - lis.x, src.y - lis.y, S.heading));
                }
                else setVoice (base + 1, false, 0, s, 0, 0, 0, 0);

                // the first echoes of the room you are in, to order 3, a share of each scattered by the material's roughness
                struct Img { double g, dd, ifc, az, scat, sdelay; };
                Img cand[96]; int nc = 0;
                if (A == B && A >= 0 && A < kRooms && earlyLin > 1.0e-4)
                {
                    const auto& R = S.world.room[A];
                    const double L[3] = { R.w, R.d, R.h };
                    const double sp[3] = { src.x - R.x, src.y - R.y, S.srcZ[s] }, lp[3] = { lis.x - R.x, lis.y - R.y, S.lisZ };
                    auto& RS = S.roomSurf[A];   // W E N S floor ceiling; worked out once per control step for every source (they were once per source)
                    if (! RS.valid)
                    {
                        for (int w = 0; w < 4; ++w) { RS.surf[w] = sk::room::physicalSurface (R.wall, ch); RS.rough[w] = kScatter[std::clamp (R.wall, 0, sk::room::kNumMaterials - 1)]; }
                        RS.surf[4] = sk::room::physicalSurface (R.floor, ch); RS.rough[4] = kScatter[std::clamp (R.floor, 0, sk::room::kNumMaterials - 1)];
                        RS.surf[5] = sk::room::physicalSurface (R.ceil, ch);  RS.rough[5] = kScatter[std::clamp (R.ceil, 0, sk::room::kNumMaterials - 1)];
                        for (int w = 0; w < 6; ++w) for (int k = 0; k < 4; ++k) RS.rpow[w][k] = std::pow (RS.surf[w].reflectance, k);
                        RS.valid = true;
                    }
                    const auto* surf = RS.surf; const auto* rough = RS.rough;
                    for (int nx = -earlyOrder; nx <= earlyOrder; ++nx) for (int ny = -earlyOrder; ny <= earlyOrder; ++ny) for (int nz = -earlyOrder; nz <= earlyOrder; ++nz)
                    {
                        const int ord = std::abs (nx) + std::abs (ny) + std::abs (nz);
                        if (ord < 1 || ord > earlyOrder || nc >= 64) continue;
                        const int nn[3] = { nx, ny, nz };
                        double pos[3], rp = 1.0, ifcw = 0.0, rs = 0.0; int hits = 0;
                        for (int a = 0; a < 3; ++a)
                        {
                            const int n = nn[a], an = std::abs (n), big = (an + 1) / 2, small = an / 2;
                            pos[a] = (n % 2 == 0) ? (double) n * L[a] + sp[a] : (double) (n + 1) * L[a] - sp[a];
                            const int lowHits = n > 0 ? small : big, highHits = n > 0 ? big : small;
                            const auto& sl = surf[2 * a], & sh = surf[2 * a + 1];
                            rp *= RS.rpow[2 * a][lowHits] * RS.rpow[2 * a + 1][highHits];
                            ifcw += lowHits / (sl.cutoffHz * sl.cutoffHz) + highHits / (sh.cutoffHz * sh.cutoffHz);
                            rs += lowHits * rough[2 * a] + highHits * rough[2 * a + 1]; hits += lowHits + highHits;
                        }
                        if (rp < 1.0e-3) continue;
                        const double vx = pos[0] - lp[0], vy = pos[1] - lp[1], vz = pos[2] - lp[2];
                        const double dd = std::max (0.3, std::sqrt (vx * vx + vy * vy + vz * vz));
                        const double sc = hits > 0 ? std::clamp (rs / hits * scatterAmt, 0.0, 0.9) : 0.0;
                        const double h = S.imgHash[(size_t) (((s * 7 + nx + 3) * 7 + ny + 3) * 7 + nz + 3)];   // a fixed sign and delay per image
                        double g = S.srcLin[s] * distGain (dd) * rp * earlyLin * earlyOcc, ifcB = 0.0;
                        // the way it left the source: from the image to you, turned back over every axis it was mirrored on an odd number of times
                        beam (S.beam[s], nx % 2 == 0 ? -vx : vx, ny % 2 == 0 ? -vy : vy, vz, g, ifcB);
                        cand[nc++] = { g, dd, airIfc (dd) + ifcw + ifcB, azimuthOf (vx, vy, S.heading), h < 0.0 ? -sc : sc, (2.0 + 6.0 * std::abs (h)) * 0.001 * sr * sc };
                    }
                }
                // objects bounce sound too (1.7.0): the four faces of each box are mirrors, with the material's reflectance, weaker the less dense the object is (a thin screen hardly bounces anything)
                if (A == B && earlyLin > 1.0e-4)
                    for (int o = 0; o < kObstacles; ++o)
                    {
                        const auto& O = S.world.obstacle[o]; if (! O.on) continue;
                        const auto ps = sk::room::physicalSurface (O.mat, ch);
                        const double refl = std::clamp ((double) ps.reflectance * std::pow (std::min (O.density, 1.0), 0.7), 0.0, 0.97);
                        if (refl < 0.02) continue;
                        for (int f = 0; f < 4 && nc < 96; ++f)
                        {
                            const bool vert = f < 2;                                   // west and east faces: a plane x = c; north and south: y = c
                            const double c = f == 0 ? O.x : f == 1 ? O.x1() : f == 2 ? O.y : O.y1();
                            const double side = (f == 0 || f == 2) ? -1.0 : 1.0;      // which side of the plane is outside the box
                            const double sv = vert ? src.x : src.y, lv = vert ? lis.x : lis.y;
                            if ((sv - c) * side <= 0.0 || (lv - c) * side <= 0.0) continue;
                            const geo::V2 img = vert ? geo::V2 { 2.0 * c - src.x, src.y } : geo::V2 { src.x, 2.0 * c - src.y };
                            const double den = vert ? lis.x - img.x : lis.y - img.y;
                            if (std::abs (den) < 1.0e-9) continue;
                            const double t = (c - (vert ? img.x : img.y)) / den;
                            if (t <= 0.0 || t >= 1.0) continue;
                            const double hit = vert ? img.y + t * (lis.y - img.y) : img.x + t * (lis.x - img.x);
                            if (vert ? (hit < O.y || hit > O.y1()) : (hit < O.x || hit > O.x1())) continue;
                            if (S.srcZ[s] + (S.lisZ - S.srcZ[s]) * t > O.h) continue;   // 1.27.0: it goes over the top of a low object
                            const double vx = img.x - lis.x, vy = img.y - lis.y;
                            const double dd = std::max (0.3, std::sqrt (vx * vx + vy * vy + dz * dz));
                            double g = S.srcLin[s] * distGain (dd) * refl * earlyLin, ifcB = 0.0;
                            // 1.29.0: a face smaller than the patch a mirror needs (the first Fresnel zone at 1 kHz) sends back less: a tree trunk is not a wall
                            const double D = std::hypot (lis.x - img.x, lis.y - img.y), zone = 2.0 * std::sqrt (geo::kSound / 1000.0 * D * t * (1.0 - t));
                            g *= std::min (1.0, (vert ? O.d : O.w) / std::max (zone, 1.0e-6));
                            // and a room in the way takes its share
                            const geo::V2 at = vert ? geo::V2 { c, hit } : geo::V2 { hit, c }; const double zAt = S.srcZ[s] + (S.lisZ - S.srcZ[s]) * t;
                            for (int leg = 0; leg < 2; ++leg) { const auto rb = leg == 0 ? geo::aroundRooms (S.world, A, src, at, S.srcZ[s], zAt) : geo::aroundRooms (S.world, A, at, lis, zAt, S.lisZ); if (rb.blocked) { g *= rb.gain; ifcB += rb.ifc; } }
                            beam (S.beam[s], vert ? vx : -vx, vert ? -vy : vy, dz, g, ifcB);
                            cand[nc++] = { g, dd, airIfc (dd) + 1.0 / ((double) ps.cutoffHz * ps.cutoffHz) + ifcB, azimuthOf (vx, vy, S.heading), 0.0, 0.0 };
                        }
                    }
                std::sort (cand, cand + nc, [] (const Img& a, const Img& b) { return a.g > b.g; });
                for (int k = 0; k < kEarly; ++k)
                {
                    if (k < nc)
                    {
                        const double delay = doppler ? cand[k].dd / geo::kSound * sr : std::max (0.0, cand[k].dd - Lref) / geo::kSound * sr;
                        setVoice (base + 2 + k, true, 0, s, delay, cand[k].g, cand[k].ifc, cand[k].az, cand[k].scat, cand[k].sdelay);
                    }
                    else setVoice (base + 2 + k, false, 0, s, 0, 0, 0, 0);
                }

                // distant surfaces, outdoors
                for (int e = 0; e < kEchoes; ++e)
                {
                    bool done = false;
                    const double D = v[pEchoDist + e];
                    if (v[pEchoOn] > 0.5f && A == kOutside && B == kOutside && D > 1.0)
                    {
                        const double ang = v[pEchoAng + e] * geo::kPi / 180.0, nxv = std::sin (ang), nyv = -std::cos (ang);
                        const double p0x = v[pLisX] + nxv * D, p0y = v[pLisY] + nyv * D;
                        const double ds = (src.x - p0x) * nxv + (src.y - p0y) * nyv, dl = (lis.x - p0x) * nxv + (lis.y - p0y) * nyv;
                        if (ds < 0.0 && dl < 0.0)
                        {
                            const double ix = src.x - 2.0 * ds * nxv, iy = src.y - 2.0 * ds * nyv;
                            const double vx = ix - lis.x, vy = iy - lis.y, Le = std::sqrt (vx * vx + vy * vy + dz * dz);
                            double g = S.srcLin[s] * distGain (Le) * echoLin, ifcB = 0.0;
                            {   // 1.29.0: a room between you, or the source, and the far surface
                                const double t = ds / std::min (ds + dl, -1.0e-9); const geo::V2 at { ix + (lis.x - ix) * t, iy + (lis.y - iy) * t }; const double zAt = S.srcZ[s] + (S.lisZ - S.srcZ[s]) * t;
                                for (int leg = 0; leg < 2; ++leg) { const auto rb = leg == 0 ? geo::aroundRooms (S.world, kOutside, src, at, S.srcZ[s], zAt) : geo::aroundRooms (S.world, kOutside, at, lis, zAt, S.lisZ); if (rb.blocked) { g *= rb.gain; ifcB += rb.ifc; } }
                            }
                            { const double ox = -vx, oy = -vy, on = ox * nxv + oy * nyv; beam (S.beam[s], ox - 2.0 * on * nxv, oy - 2.0 * on * nyv, dz, g, ifcB); }
                            const double delay = doppler ? Le / geo::kSound * sr : std::max (0.0, Le - Lref) / geo::kSound * sr;
                            setVoice (base + 2 + kEarly + e, true, 0, s, delay, g, airIfc (Le) + 1.0 / (3000.0 * 3000.0) + ifcB, azimuthOf (vx, vy, S.heading));
                            done = true;
                        }
                    }
                    if (! done) setVoice (base + 2 + kEarly + e, false, 0, s, 0, 0, 0, 0);
                }
            }

            // the rooms' reverb and the outdoors' air
            const int outdoor = (int) std::lround (v[pOutdoor]);
            const double outLin = std::pow (10.0, v[pOutdoorLevel] / 20.0);
            (void) outLin;
            geo::V2 centroid { 0, 0 }; { int n = 0; for (int r = 0; r < kRooms; ++r) if (S.world.room[r].on) { centroid.x += S.world.room[r].x + 0.5 * S.world.room[r].w; centroid.y += S.world.room[r].y + 0.5 * S.world.room[r].d; ++n; } if (n) { centroid.x /= n; centroid.y /= n; } }
            const bool autoT = v[pAutoTime] > 0.5f; const float tScale = v[pTimeScale];
            for (int r = 0; r < kRN; ++r)
            {
                const bool isOut = r == kRooms;
                const auto& R = S.world.room[std::min (r, kRooms - 1)];
                if (isOut) S.air.set (outdoor - 1, v[pOutdoorLevel]);
                const bool on = isOut ? S.air.sounding() : R.on;   // (switched off, it fades out first)
                S.roomOn[r] = on;
                const int vi = kSources * kVoicesPerSource + 2 * r;
                S.rOpen[r] = 0.0;
                if (! on) { setVoice (vi, false, 1, r, 0, 0, 0, 0); setVoice (vi + 1, false, 2, r, 0, 0, 0, 0); S.wDiffuseT[r] = 0.0; extraRoutesOff (r, 1); continue; }

                // Hollow for this room (its size, materials, open doors, timing) or for the outdoors (its exterior tail)
                double openArea = 0.0;
                for (int q = 0; q < kPortals; ++q) { const auto& P = S.world.portal[q]; if (P.on && (P.a == r || P.b == r)) openArea += P.area() * P.open; }
                const float openness = isOut ? 1.0f : (float) std::clamp (openArea / (0.3 * std::max (R.wallArea(), 1.0)), 0.0, 1.0);
                S.rOpen[r] = (double) openness;
                // 1.23.0: what stands in the room absorbs its tail: the sides of each object that face into the room, by its material (less the thinner it is)
                std::array<float, 7> objA {};
                if (! isOut)
                    for (int o = 0; o < kObstacles; ++o)
                    {
                        const auto& O = S.world.obstacle[o]; if (! O.on) continue;
                        const double x0 = std::max (O.x, R.x), x1 = std::min (O.x1(), R.x1()), y0 = std::max (O.y, R.y), y1 = std::min (O.y1(), R.y1());
                        if (x1 - x0 <= 1.0e-6 || y1 - y0 <= 1.0e-6) continue;
                        const double area = std::min (R.h, O.h) * ((x1 - x0) * ((O.y > R.y + 0.01) + (O.y1() < R.y1() - 0.01)) + (y1 - y0) * ((O.x > R.x + 0.01) + (O.x1() < R.x1() - 0.01)));   // (a side against a wall is hidden)
                        const double top = O.h < R.h - 0.05 ? (x1 - x0) * (y1 - y0) : 0.0;
                        const double dens = std::pow (std::clamp (O.density, 0.0, 1.0), 0.7);
                        for (int b = 0; b < 7; ++b) objA[(size_t) b] += (float) ((area + top) * dens * sk::room::materialAlpha7 (O.mat, b, ch));
                    }
                for (auto& x : objA) x = std::round (x * 50.0f) * 0.02f;   // (so moving an object about a room does not set the reverb again for a rounding error)
                S.rObj[r] = (double) objA[3];
                std::array<float, 22> key { (float) R.w, (float) R.d, (float) R.h, (float) R.wall, (float) R.floor, (float) R.ceil, openness, v[pReverb], autoT ? 1.f : 0.f, tScale, 0, 0, 0, 0 };
                std::copy (objA.begin(), objA.end(), key.begin() + 14); key[21] = ch;
                // 2026-12-22 (CPU): a room's reverb is set again only when what it is made of changes (it used to be set again at every parameter change, whatever changed)
                if (! isOut && key != S.hollowKey[(size_t) r])
                {
                    hollow::Params hp;
                    hp.roomW = (float) R.w; hp.roomD = (float) R.d; hp.roomH = (float) R.h;
                    hp.srcX = (float) (0.5 * R.w - 0.5); hp.srcY = (float) (0.5 * R.d); hp.srcZ = (float) std::min (1.5, R.h);   // 1 m apart: the tail relative to the direct sound at 1 m
                    hp.lisX = (float) (0.5 * R.w + 0.5); hp.lisY = hp.srcY; hp.lisZ = hp.srcZ;
                    for (int w = 0; w < 4; ++w) hp.material[w] = R.wall;
                    hp.material[4] = R.floor; hp.material[5] = R.ceil;
                    hp.natural = 1; hp.character = ch; hp.seed = 100 + r; hp.openness = openness; hp.outsideLevelDb = -60.f;
                    for (int b = 0; b < 7; ++b) hp.extraAbsorb[b] = objA[(size_t) b];
                    hp.tailLevelDb = v[pReverb];
                    hp.autoTiming = autoT ? 1 : 0; hp.preDelayMs = autoT ? 10.f * tScale : 6.f; hp.onsetMs = autoT ? 40.f * tScale : 30.f;
                    S.hollow[r].setParams (hp);
                    S.hollowKey[(size_t) r] = key;
                }

                if (S.lisRoom == r)
                {
                    double w = 1.0;
                    for (int q = 0; q < kPortals; ++q)
                    {
                        const auto& P = S.world.portal[q];
                        if (! P.on || (P.a != r && P.b != r) || P.open < 0.05) continue;
                        const double c0 = std::sqrt (P.area() / (8.0 * geo::kPi)) * geo::apertureGain (P.open, geo::doorLeak (P));
                        const double dm = geo::dist (P.pointIn (r), lis);
                        w = std::min (w, 1.0 - (1.0 - std::min (c0, 1.0)) * std::exp (-dm / 1.5));
                    }
                    S.wDiffuseT[r] = w;
                    setVoice (vi, false, 1, r, 0, 0, 0, 0); setVoice (vi + 1, false, 2, r, 0, 0, 0, 0); extraRoutesOff (r, 1);
                }
                else
                {
                    S.wDiffuseT[r] = 0.0;
                    // heard from the doors of the room: two channels, a little apart
                    const geo::V2 centre = isOut ? centroid : geo::V2 { R.x + 0.5 * R.w, R.y + 0.5 * R.d };
                    const int nWays = std::clamp ((int) std::lround (v[pRoutes]), 1, kTailRoutes);
                    geo::Route rt[3]; const int nrt = geo::findRoutes (S.world, centre, r, lis, S.lisRoom, rt, wallScale, nWays > 1 ? nWays : 2, 1.5, S.lisZ);
                    bool okv = false;
                    if (nWays == 1)
                    {
                        if (nrt >= 1 && rt[0].n >= 1)
                        {
                            const auto& rr = rt[0];
                            const auto& P0 = S.world.portal[rr.portalIdx[0]];
                            const double Lp = std::max (0.0, rr.len - geo::dist (centre, rr.pt[0]));
                            const double coupling = std::sqrt (P0.area() / (8.0 * geo::kPi));
                            const double g = coupling * rr.gain * distGain (std::max (Lp, 1.0));
                            const double az = azimuthOf (rr.firstFromEnd.x - lis.x, rr.firstFromEnd.y - lis.y, S.heading);
                            const double ifc = airIfc (Lp) + rr.ifc, delay = doppler ? Lp / geo::kSound * sr : 0.0;
                            setVoice (vi, true, 1, r, delay, g, ifc, az - 0.5);   // two channels about 30 degrees apart: the opening has a width
                            setVoice (vi + 1, true, 2, r, delay, g, ifc, az + 0.5);
                            okv = true;
                        }
                        extraRoutesOff (r, 1);
                    }
                    else
                    {
                        // Routes 2 or 3 (1.21.0): every way through the doors (the best nWays), each with its own delay, level and direction. The slots follow the doors
                        // (not the ranking), so closing one door fades its way out and does not move the others. Ways that leave the room by the same door share what
                        // that door lets out (their powers add up to one door's); ways by different doors each carry their own, and add as power: they are read at
                        // different delays (a few milliseconds apart), so the copies of the tail do not add in phase.
                        int sel[3], ns = 0;
                        for (int i = 0; i < nrt; ++i) if (rt[i].n >= 1) sel[ns++] = i;
                        std::sort (sel, sel + ns, [&] (int x, int y)
                        {
                            for (int k = 0; k < 3; ++k) { if (rt[x].portalIdx[k] != rt[y].portalIdx[k]) return rt[x].portalIdx[k] < rt[y].portalIdx[k]; }
                            return false;
                        });
                        for (int k = 0; k < kTailRoutes; ++k)
                        {
                            const int v0 = k == 0 ? vi : extraRouteVoice (r, k);
                            if (k < ns)
                            {
                                const auto& rr = rt[sel[k]];
                                const auto& P0 = S.world.portal[rr.portalIdx[0]];
                                double share = 1.0;
                                { double tot = 0.0; for (int j = 0; j < ns; ++j) if (rt[sel[j]].portalIdx[0] == rr.portalIdx[0]) tot += rt[sel[j]].score; if (tot > 0.0 && tot > rr.score) share = rr.score / tot; }
                                const double Lp = std::max (0.0, rr.len - geo::dist (centre, rr.pt[0]));
                                const double coupling = std::sqrt (P0.area() / (8.0 * geo::kPi)) * std::sqrt (share);
                                const double g = coupling * rr.gain * distGain (std::max (Lp, 1.0));
                                const double az = azimuthOf (rr.firstFromEnd.x - lis.x, rr.firstFromEnd.y - lis.y, S.heading);
                                const int kl = k == 1 ? 3 : 1;   // the first way reads the first pair of mixes, the second the other (uncorrelated) pair, the third the first again, 61 ms later
                                const double ifc = airIfc (Lp) + rr.ifc, delay = (doppler ? Lp / geo::kSound * sr : 0.0) + (k == 2 ? 0.061 * sr : 0.0);
                                setVoice (v0, true, kl, r, delay, g, ifc, az - 0.5);
                                setVoice (v0 + 1, true, kl + 1, r, delay, g, ifc, az + 0.5);
                                if (k == 0) okv = true;
                            }
                            else { setVoice (v0, false, 1, r, 0, 0, 0, 0); setVoice (v0 + 1, false, 2, r, 0, 0, 0, 0); }
                        }
                        if (ns == 0) okv = false;
                        if (ns > 0) okv = true;
                    }
                    if (! okv) { setVoice (vi, false, 1, r, 0, 0, 0, 0); setVoice (vi + 1, false, 2, r, 0, 0, 0, 0); }
                }
            }
            controlRooms2 (lis, wallScale);
            S.geomChanged = false; snapDelays = false; S.airSnap = false;
        }

        std::unique_ptr<State> st;
        sk::Spatial spatial;
        sk::OutMode mode = sk::OutMode::stereo;
        sk::Limiter limiter;
        double sr = 0.0, tOut = 1.0, outG = 1.0, inP = 0.0, outP = 0.0, klG = 1.0; bool keepLevel = true; double kS = 0.001, kScatterLp = 0.3;
        double tMix = 1.0, mixG = 1.0, duck = 1.0, duckT = 1.0; bool alignKnown = false, aligned = false, snapDelays = false;   // Mix (1.18.0)
        double cplKe = 0.0, cplKo = 0.0, cplKa = 0.0, cplKr = 0.0, cplKh = 0.0, cplTurnK = 0.0;   // Coupling: the 20 ms power follower, and the smoothing of the phase's turn per control step
        int ringLen = 1, ringMask = 0;
        bool prepared = false, dirty = true, doppler = true, transportPlaying = true, haveTransport = false, hostValid = false;
        long long hostPos = 0;
    };
}
