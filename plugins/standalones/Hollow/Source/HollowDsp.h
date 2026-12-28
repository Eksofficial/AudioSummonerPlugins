// HollowDsp.h - Hollow engine: a geometry-driven late-reverb tail (companion of
// Masonry, which renders the early reflections of the same room).
// Plain C++17, header-only, no JUCE. Allocation happens only in prepare().
// Needs SkRoom.h (Common/Source/SummonerKit) on the include path.
//
// WET ONLY: the engine outputs the late tail only; dry + early reflections
// are mixed elsewhere.
//
// INPUT : inL, inR (inR may be null = mono). Default: (L + R) / 2 feeds the
//         network; stereoIn = 1 feeds L and R into different (orthogonal) lines.
// OUTPUT: 8 planar channels in KIT order  L R C LFE Ls Rs Lsr Rsr (index 0..7).
//         Ring angles: C 0, R +30, Rs +90, Rsr +150, Lsr -150, Ls -90, L -30.
//         LFE carries only the 120 Hz low-passed lfeSend share (default 0 = exact silence).
// AXES  : as Masonry / SkRoom: x West->East (roomW), y North->South (roomD),
//         z floor->ceiling (roomH). Listener faces North: y axis = front/back,
//         x axis = left/right. Material slots W E N S Floor Ceiling.
//
// SIGNAL FLOW
//   input -> pre-delay -> onset injector (sparse velvet FIR, 0..300 ms, energy
//   rising over onsetMs, unit energy) -> MAIN FDN (16 lines = 4 axis groups of 4)
//   MAIN <-> CHAMBER FDN (8 lines) through the doorway (energy exchange)
//   input -> pre-delay + outside pre-delay -> onset injector -> EXTERIOR FDN (8 lines),
//            injected with sqrt(openness)
//   line outputs -> 7 speaker buses (orthogonal Hadamard sign taps, per-axis
//   weights) -> one velvet-noise decorrelator per speaker (sparse FIR, 24 ms) -> out
//
// DECAY MODEL (the View shows exactly the numbers that set the filters)
//   Per band b (low <350 Hz uses the mean of the 125 and 250 Hz alphas, mid (to 2.8 kHz) the mean of 500 Hz, 1 kHz and 2 kHz, high the mean
//   of 4 and 8 kHz, all from the shared seven-band table in SkRoom.h; crossovers 350 Hz / 2.8 kHz, Linkwitz-Riley 4):
//     A_b    = sum_i S_i alpha'_i,b + A_door + A_occ,b
//     alpha'_i,b = (1 - f_open) alpha_i,b + f_open        (walls only; f_open = 0.3 * openness)
//     A_door = doorway * 0.1 * min(S_main, S_chamber) / 6 (only when the chamber is on)
//     A_occ,b = N_occ * a_person,b, N_occ = occupancy * min(V / 8, floor area),
//               a_person = 0.15 / 0.42 / 0.50 m^2 (people + furniture: mostly mid/high)
//     Eyring + air:  r_b = c / (4V) * (-S ln(1 - A_b / S)) + c m_b   [energy decay rate, 1/s]
//                    RT_b = 13.8155 / r_b  (= 0.161 V / (-S ln(1-a) + 4 m V)),
//                    m = 0.00023 / 0.00115 / 0.0058 1/m (20 C, 50 % RH)
//     then RT_low *= lowDecayMult, RT_high *= highDecayMult, clamp 0.05..30 s.
//   Each line l (delay d_l) gets per-pass band gains g_b = exp(-0.5 r_l,b (d_l + gd_b)),
//   gd_b = group delay of the decay filter in that band (so the loop really is d_l + gd_b long).
//
// ANISOTROPY (axisAmount)
//   The main FDN is 4 groups of 4 lines: x, y, z axial and an oblique group. Feedback
//   = Hadamard-4 inside each group, then a cross-group scatter c*I + s*J (J a 4x4
//   skew-symmetric orthogonal matrix, so the whole matrix stays orthogonal); the
//   scattered energy share per pass s^2 = 0.015 + 0.985 (1 - axisAmount)^2 (1 at 0 =
//   fully diffuse; 1.5 % at 1, so each axis keeps its own decay).
//   Group delays scale from sqrt(meanFreePath * L_axis) / c (oblique: meanFreePath / c).
//   Axial Eyring per axis: rho_a,b = c * (-0.5 ln((1-alpha'_p)(1-alpha'_q))) / L_a + c m_b,
//   (p,q) = W/E walls for x (L = roomW), N/S for y (L = roomD), floor/ceiling for z (L = roomH).
//   Group rate r_a,b = r_b * exp(axisAmount * dev_a,b), dev = ln rho_a,b minus the mean of
//   the three ln rho (clamped to +-ln 5), oblique group = r_b: the geometric mean stays the
//   isotropic Eyring rate. View.rt60 is that isotropic value, View.rtAxis the group values.
//   Speaker routing: each group's line outputs (weighted sqrt(d_l / mean d) so output
//   power follows stored energy) reach the speakers with energy weights
//   (1 - axisAmount) + axisAmount * w_dir, w_dir(x) ~ sin^2(az), w_dir(y) ~ cos^2(az),
//   z and oblique = 1 (floor 0.04, each normalised to a sum of 7 over the 7 speakers).
//   So a long N-S corridor (y lines ring longest) rings front/back (C, L, R, Lsr, Rsr);
//   a wide E-W room rings left/right (Ls, Rs).
//
// COUPLED CHAMBER: a second FDN (dims = main * cbrt(chamberSize), one material,
//   RT * chamberDecay). Diffuse coupled-room equations
//     dE1/dt = -r1 E1 + k21 E2,  dE2/dt = -r2 E2 + k12 E1
//   k12 = (door share of the main's Eyring loss), k21 = (door share of the chamber's),
//   each capped at 0.9 x the slowest band rate of its room (always stable).
//   Doorway losses are part of each room's Eyring absorption (open area, alpha = 1).
//   Realised by tapping a unit-norm sum of one network's lines into the other with
//   gain sqrt(k * totalDelaySeconds). The chamber is also heard directly at
//   chamberLevel (energy-scaled by Vmain / Vchamber). Doorway 0 = no exchange.
//
// DELAYS: lengths are distinct primes (seeded +-5 % jitter, 1.5..240 ms), spread
// 0.62..1.8 x the group scale. Light modulation: every line has a seeded sine LFO
// (main and chamber: 0.15..1.0 Hz, +-1.8 ms, at most 8 % of the line; exterior: 0.06..0.40 Hz, +-0.6 ms; 2026-11-20, was +-0.35 ms at 0.06..0.40 Hz) read through a
// first-order allpass interpolator (flat magnitude, so no HF loss in the loop) whose
// state is re-synced on integer steps.
// SILENCE: once the input has been exactly zero for ~0.9 s and every network has been
// below -160 dB for 0.3 s, all state is cleared and the output is exact zeros (and
// costs nothing) until the next non-zero input sample.
//
// TIMING / SMOOTHING: a fixed 32-sample control grid counted from reset(), so the
// output is independent of the host block size. Every gain/weight is a two-stage
// one-pole (3 ms per stage, ~10 ms to settle) at control rate, linearly
// interpolated per sample. Delay lengths glide (rate-limited to 10 % pitch, then
// two-stage 6 ms). Openness slews linearly at 1/openSpeed per second.
// Outside type changes: exterior output fades out (20 ms), the network is emptied and
// swapped, its input fades back in (~10 ms). Onset / pre-delay / seed changes crossfade
// the injector (20 ms).

#pragma once

#include "SkRoom.h"
#include "SkRoomModes.h"

#include <algorithm>
#include <atomic>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
// 1.22.1: the decay filters of the delay lines run four lines at a time (SSE2 or NEON; plain C++ elsewhere)
#if defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
 #include <emmintrin.h>
 #define HOLLOW_SSE 1
#elif defined(__ARM_NEON) || defined(_M_ARM64)
 #include <arm_neon.h>
 #define HOLLOW_NEON 1
#endif

namespace hollow
{

constexpr int   kNumOut       = 8;
constexpr int   kMainLines    = 16;
constexpr int   kSideLines    = 8;    // chamber and exterior networks
constexpr int   kEdcPoints    = 128;
constexpr float kSpeedOfSound = 343.0f;

enum OutCh { OutL = 0, OutR = 1, OutC = 2, OutLFE = 3, OutLs = 4, OutRs = 5, OutLsr = 6, OutRsr = 7 };
enum OutsideType { OutsideCourtyard = 0, OutsideCanyon, OutsideForest, OutsideOpenAir, kNumOutsideTypes };

//==============================================================================
struct Params
{
    // ---- room (same meaning as sk::room::RoomData / Masonry) ----
    float roomW = 12.0f, roomD = 9.0f, roomH = 4.0f;   // m: 2..60, 2..60, 2..30
    float srcX = 6.0f, srcY = 3.0f, srcZ = 1.6f;        // m, carried for the room file (the diffuse tail does not use positions)
    float lisX = 6.0f, lisY = 6.0f, lisZ = 1.6f;
    float sizeScale = 1.0f;          // 0.25..4 scales all dimensions
    int   seed = 1;                  // any int; same seed = bit-identical output
    int   material[6] = { sk::room::MatPlaster, sk::room::MatPlaster, sk::room::MatPlaster,
                          sk::room::MatPlaster, sk::room::MatFlagstone, sk::room::MatWood }; // W E N S Floor Ceiling
    float occupancy = 0.0f;          // 0..1 people/furniture absorption
    float openness  = 0.0f;          // 0..1 doors/windows open (up to 30 % of the wall area)
    float extraAbsorb[7] = {};       // m^2 of absorption that stands in the room, per octave band 125 Hz to 8 kHz (Atlas's objects; 0 everywhere else)

    // ---- openings / exterior ----
    float openSpeed = 0.5f;          // 0.05..5 s: time for openness to travel 0 -> 1
    int   outsideType = OutsideCourtyard; // 0 Courtyard, 1 Canyon, 2 Forest, 3 Open air
    float outsideLevelDb = 0.0f;     // -60..+12 dB (<= -60 = off)

    // ---- coupled chamber ----
    int   chamberOn = 0;             // 0/1
    float chamberSize = 2.0f;        // 0.05..4: chamber volume / main volume (same proportions)
    int   chamberMaterial = sk::room::MatStone; // 0..11, all chamber surfaces
    float chamberDecay = 1.0f;       // 0.25..4 multiplies the chamber's RT
    float doorway = 0.5f;            // 0..1 aperture (0 = closed, no exchange)
    float chamberLevelDb = -6.0f;    // -60..+12 dB direct chamber level (<= -60 = only heard through the main room)
    int   sourceChamber = 0;         // 1: the sound is made in the coupled chamber and you listen in the main room (needs chamberOn)

    // ---- tail shape ----
    float axisAmount = 0.5f;         // 0..1 isotropic -> fully axis-weighted
    float lowDecayMult = 1.0f;       // 0.25..4 RT multiplier below 250 Hz
    float highDecayMult = 1.0f;      // 0.25..4 RT multiplier above 4 kHz
    // 1.4: cinematic overrides on top of the physical model (all neutral at their defaults)
    float decayMult = 1.0f;          // 0.25..4 RT multiplier for the whole tail, whatever the walls say
    float brightness = 0.0f;         // -100..100: darker (highs die sooner, lows ring) .. brighter (highs ring, lows die sooner)
    float endless = 0.0f;            // 0..1: stretches every decay up to 6x and lifts the 30 s cap to 120 s
    float preDelayMs = 10.0f;        // 0..500 ms
    float onsetMs = 40.0f;           // 0..300 ms tail fade-in after the pre-delay
    int   stereoIn = 0;              // 0: (L+R)/2 mono feed. 1: L and R feed different lines

    // ---- levels ----
    float tailLevelDb = 0.0f;        // -60..+12 dB main room + chamber (<= -60 = off)
    int   autoTiming = 0;            // 1 = the pre-delay and the onset follow the room (the dials then multiply them: 10 ms and 40 ms are x1)
    int   natural = 0;               // 1: the tail sits where physics puts it for the source-listener distance (dry = 1/r), see View.naturalDb and View.criticalDistance
    int   afterMasonry = 0;          // the input already carries Masonry's reflections (inserts in series): it is turned down by their energy, so the tail keeps the
                                     //   level the dry sound alone would give. 0 off, 1 a stereo track (the whole ring arrives on L and R), 2 a surround track (only the front pair does)
    float masonryLevel = 1.0f;       // 1.27: the level of that Masonry's Room (its Params::roomLevel): 1 as before its 1.28, 0.316 since (SkRoomLevel.h)
    float lfeSend = 0.0f;            // 0..1 share of the 120 Hz low-passed tail sent to LFE
    float trimDb = 0.0f;             // -24..+12 dB output trim (everything)
    float character = 0.0f;          // 0..1: the materials as measured (0) to as a game would have them (SkRoom.h)
    float bassModes = 0.0f;          // 1.23: 0..2, the room's own bass resonances (SkRoomModes.h); 0 = off, as before

    static Params fromRoom (const sk::room::RoomData& r)
    {
        Params p;
        sk::room::RoomData q = r;
        sk::room::clamp (q);
        p.roomW = q.w; p.roomD = q.d; p.roomH = q.h;
        p.srcX = q.srcX; p.srcY = q.srcY; p.srcZ = q.srcZ;
        p.lisX = q.lisX; p.lisY = q.lisY; p.lisZ = q.lisZ;
        p.sizeScale = q.sizeScale; p.seed = q.seed;
        for (int i = 0; i < 6; ++i) p.material[i] = q.material[i];
        p.occupancy = q.occupancy; p.openness = q.openness;
        return p;
    }

    void toRoom (sk::room::RoomData& r) const
    {
        r.w = roomW; r.d = roomD; r.h = roomH;
        r.srcX = srcX; r.srcY = srcY; r.srcZ = srcZ;
        r.lisX = lisX; r.lisY = lisY; r.lisZ = lisZ;
        r.sizeScale = sizeScale; r.seed = seed;
        for (int i = 0; i < 6; ++i) r.material[i] = material[i];
        r.occupancy = occupancy; r.openness = openness;
        sk::room::clamp (r);
    }
};

struct View
{
    float rt7[7];           // s, main room per octave band 125 Hz to 8 kHz
    float rt60[3];          // s, main room low / mid / high (the 250 Hz, 1 kHz and 4 kHz bands) (isotropic Eyring incl. openings, occupancy, doorway, air, tilt)
    float rtAxis[3];        // s, mid-band RT of the x / y / z line groups at the current axisAmount
    float rtChamber;        // s, chamber mid RT (0 when the chamber is off)
    float eff_open;         // 0..1 current (slewed) openness
    float edc[kEdcPoints];  // dB (edc[0] = 0), modelled mid-band energy decay curve of the whole tail output
                            //   (main + chamber + exterior) from the tail onset; edc[i] at t = i * edcSeconds / 127
    float edcSeconds;       // = 2 * the longest RT shown (0.2..60 s)
    float axisWeight[3];    // x / y / z share of the main tail energy (sum 1)
    float outPeakDb[8];     // per output channel, kit order, peak with ~1.5 s fall
    // extras
    float rtExterior;       // s, exterior mid RT of the current outside type
    float exteriorDb;       // dB, current exterior gain (sqrt(openness) * outside level * type level), -120 = silent
    float openArea;         // m^2 open (windows/doors) in the main room
    float doorArea;         // m^2 doorway to the chamber (0 when off)
    float volume;           // m^3 main room (after Size)
    float chamberVolume;    // m^3 (0 when off)
    float meanFreePath;     // m, 4V/S of the main room
    float criticalDistance; // m, where the direct sound and the reverberant field are equally loud (sqrt (S a / (16 pi (1 - a))), mid band)
    float naturalDb;        // dB, the gain Natural adds to the tail for the current source-listener distance (0 when Natural is off)
    float afterMasonryDb;   // dB the input is turned down by After Masonry (0 when off)
    float roomW, roomD, roomH; // m after Size
    float preDelayMsEff, onsetMsEff;   // ms actually used (after Auto Timing worked the dials into multipliers)
};

//==============================================================================
namespace detail
{
    constexpr double kPi = 3.14159265358979323846;
    constexpr float  kLn60 = 13.815510558f;      // ln(10^6): energy rate * RT60
    constexpr float  kOpenMax = 0.3f;            // max open fraction of each wall
    constexpr float  kDoorMax = 0.1f;            // doorway 1 = 10 % of the smaller room's mean face
    constexpr float  kAirM[3] = { 0.00023f, 0.0018f, 0.010f };      // 1/m intensity attenuation (20 C, 50 % RH): ~200 Hz, 500 Hz to 2 kHz, 4 and 8 kHz
    constexpr float  kPerson[3] = { 0.15f, 0.42f, 0.50f };         // m^2 absorption per occupant
    // the decay has seven bands (the octaves 125 Hz to 8 kHz), as the shared absorption table has
    constexpr int    kB = 7;
    constexpr float  kAir7[kB] = { 0.00009f, 0.0003f, 0.00062f, 0.00108f, 0.0023f, 0.0068f, 0.024f };   // 1/m intensity attenuation (ISO 9613, 20 C, 50 % RH)
    constexpr float  kPerson7[kB] = { 0.10f, 0.18f, 0.30f, 0.42f, 0.46f, 0.50f, 0.50f };               // m^2 absorption per occupant
    constexpr int    kMap3[kB] = { 0, 0, 1, 1, 1, 2, 2 };                                             // a three-band number (chamber, exterior) for each band
    constexpr double kXoverLow = 350.0, kXoverHigh = 2800.0;   // the decay bands: below 350 Hz (125 and 250 Hz octaves), to 2.8 kHz (500 Hz, 1 kHz, 2 kHz), above (4 and 8 kHz). 2026-11-19: was 250 Hz / 4 kHz
    constexpr int    kCtrl = 32;                 // control period (samples)
    constexpr int    kInjTaps = 71;              // onset injector taps (0..300 ms: 2.5 ms grid to 50 ms, then 5 ms)
    constexpr int    kApN = 4;                   // all-pass sections of each speaker's decorrelator
    constexpr int    kVelTaps = kApN;
    constexpr int    kSpk = 7;                   // non-LFE speakers
    constexpr int    kSpkCh[kSpk] = { OutL, OutR, OutC, OutLs, OutRs, OutLsr, OutRsr };
    constexpr float  kSpkAz[kSpk] = { -30.f, 30.f, 0.f, -90.f, 90.f, -150.f, 150.f };
    constexpr float  kQuiet = 1.0e-8f;

    struct OutsideInfo { const char* name; float tauMs, rtMid, lowMult, highMult, levelDb, preMs; };
    inline const OutsideInfo& outside (int i)
    {
        static const OutsideInfo t[kNumOutsideTypes] = {
            { "Courtyard", 26.f, 1.4f, 1.00f, 0.55f,  -6.f, 16.f },
            { "Canyon",    70.f, 3.8f, 1.15f, 0.40f,  -4.f, 70.f },
            { "Forest",    13.f, 1.1f, 0.80f, 0.35f,  -9.f,  5.f },
            { "Open air",  18.f, 0.5f, 0.60f, 0.90f, -15.f, 10.f },
        };
        return t[std::clamp (i, 0, kNumOutsideTypes - 1)];
    }

    inline uint64_t splitmix (uint64_t x)
    {
        x += 0x9E3779B97F4A7C15ull;
        x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
        x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
        return x ^ (x >> 31);
    }
    // deterministic uniform in [-1, 1)
    inline float urand (int seed, int a, int b)
    {
        const uint64_t h = splitmix (splitmix ((uint64_t) (uint32_t) seed) ^ ((uint64_t) (uint32_t) a << 24) ^ (uint64_t) (uint32_t) b);
        return (float) ((double) (h >> 40) * (1.0 / 8388608.0)) - 1.0f;
    }
    inline float u01 (int seed, int a, int b) { return 0.5f * (urand (seed, a, b) + 1.0f); }
    inline float sgn (int seed, int a, int b) { return urand (seed, a, b) >= 0.f ? 1.f : -1.f; }

    inline float fin (float v, float def, float lo, float hi)
    {
        if (! std::isfinite (v)) v = def;
        return std::clamp (v, lo, hi);
    }
    inline float dbToLin (float db) { return db <= -60.f ? 0.f : std::pow (10.f, db / 20.f); }

    inline bool isPrime (int n)
    {
        if (n < 2) return false;
        if (n % 2 == 0) return n == 2;
        for (int d = 3; d * d <= n; d += 2) if (n % d == 0) return false;
        return true;
    }

    // acc[0..7] += w[0..7] * y
    inline void mac8 (float* acc, const float* w, float y)
    {
       #if HOLLOW_SSE
        const __m128 v = _mm_set1_ps (y);
        _mm_storeu_ps (acc,     _mm_add_ps (_mm_loadu_ps (acc),     _mm_mul_ps (_mm_loadu_ps (w), v)));
        _mm_storeu_ps (acc + 4, _mm_add_ps (_mm_loadu_ps (acc + 4), _mm_mul_ps (_mm_loadu_ps (w + 4), v)));
       #elif HOLLOW_NEON
        const float32x4_t v = vdupq_n_f32 (y);
        vst1q_f32 (acc,     vaddq_f32 (vld1q_f32 (acc),     vmulq_f32 (vld1q_f32 (w), v)));
        vst1q_f32 (acc + 4, vaddq_f32 (vld1q_f32 (acc + 4), vmulq_f32 (vld1q_f32 (w + 4), v)));
       #else
        for (int i = 0; i < 8; ++i) acc[i] += w[i] * y;
       #endif
    }
    template <int N> inline void fwht (float* a)
    {
        int h = 1;
       #if HOLLOW_SSE
        if constexpr (N % 4 == 0)
        {
            // the first two stages inside each four (the same sums and differences as the loop below)
            const __m128 odd = _mm_setr_ps (0.0f, -0.0f, 0.0f, -0.0f), half = _mm_setr_ps (0.0f, 0.0f, -0.0f, -0.0f);
            for (int i = 0; i < N; i += 4)
            {
                const __m128 x = _mm_loadu_ps (a + i);
                const __m128 y = _mm_add_ps (_mm_shuffle_ps (x, x, _MM_SHUFFLE (2, 2, 0, 0)), _mm_xor_ps (_mm_shuffle_ps (x, x, _MM_SHUFFLE (3, 3, 1, 1)), odd));
                _mm_storeu_ps (a + i, _mm_add_ps (_mm_movelh_ps (y, y), _mm_xor_ps (_mm_movehl_ps (y, y), half)));
            }
            for (h = 4; h < N; h <<= 1)
                for (int i = 0; i < N; i += 2 * h)
                    for (int j = i; j < i + h; j += 4)
                    {
                        const __m128 x = _mm_loadu_ps (a + j), y = _mm_loadu_ps (a + j + h);
                        _mm_storeu_ps (a + j, _mm_add_ps (x, y));
                        _mm_storeu_ps (a + j + h, _mm_sub_ps (x, y));
                    }
            return;
        }
       #endif
        for (; h < N; h <<= 1)
            for (int i = 0; i < N; i += 2 * h)
                for (int j = i; j < i + h; ++j) { const float x = a[j], y = a[j + h]; a[j] = x + y; a[j + h] = x - y; }
    }
    inline float hadamard (int row, int col)
    {
        unsigned v = (unsigned) (row & col), par = 0;
        while (v) { par ^= v & 1u; v >>= 1; }
        return par ? -1.f : 1.f;
    }

    struct BQ { float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };
    inline float bq (const BQ& c, float x, float& s1, float& s2)
    {
        const float y = c.b0 * x + s1;
        s1 = c.b1 * x - c.a1 * y + s2;
        s2 = c.b2 * x - c.a2 * y;
        return y;
    }
    // one biquad step for four lines at once: the same operations in the same order as bq() for each of them
    inline void bq4 (const float* b0, const float* b1, const float* b2, const float* a1, const float* a2, float* xy, float* s1, float* s2)
    {
       #if HOLLOW_SSE
        const __m128 x = _mm_loadu_ps (xy);
        const __m128 y = _mm_add_ps (_mm_mul_ps (_mm_loadu_ps (b0), x), _mm_loadu_ps (s1));
        _mm_storeu_ps (s1, _mm_add_ps (_mm_sub_ps (_mm_mul_ps (_mm_loadu_ps (b1), x), _mm_mul_ps (_mm_loadu_ps (a1), y)), _mm_loadu_ps (s2)));
        _mm_storeu_ps (s2, _mm_sub_ps (_mm_mul_ps (_mm_loadu_ps (b2), x), _mm_mul_ps (_mm_loadu_ps (a2), y)));
        _mm_storeu_ps (xy, y);
       #elif HOLLOW_NEON
        const float32x4_t x = vld1q_f32 (xy);
        const float32x4_t y = vaddq_f32 (vmulq_f32 (vld1q_f32 (b0), x), vld1q_f32 (s1));
        vst1q_f32 (s1, vaddq_f32 (vsubq_f32 (vmulq_f32 (vld1q_f32 (b1), x), vmulq_f32 (vld1q_f32 (a1), y)), vld1q_f32 (s2)));
        vst1q_f32 (s2, vsubq_f32 (vmulq_f32 (vld1q_f32 (b2), x), vmulq_f32 (vld1q_f32 (a2), y)));
        vst1q_f32 (xy, y);
       #else
        for (int i = 0; i < 4; ++i)
        {
            const float x = xy[i], y = b0[i] * x + s1[i];
            s1[i] = b1[i] * x - a1[i] * y + s2[i];
            s2[i] = b2[i] * x - a2[i] * y;
            xy[i] = y;
        }
       #endif
    }
    // Butterworth (Q = 1/sqrt2) bilinear, prewarped; lp/hp and the matching allpass
    inline void design (double fc, double sr, BQ& lp, BQ& hp, BQ& ap)
    {
        const double w = 2.0 * kPi * std::min (fc, sr * 0.45) / sr;
        const double cw = std::cos (w), al = std::sin (w) / (2.0 * 0.7071067811865476);
        const double a0 = 1.0 + al;
        const double a1 = -2.0 * cw / a0, a2 = (1.0 - al) / a0;
        lp.b0 = (float) ((1.0 - cw) * 0.5 / a0); lp.b1 = (float) ((1.0 - cw) / a0); lp.b2 = lp.b0;
        hp.b0 = (float) ((1.0 + cw) * 0.5 / a0); hp.b1 = (float) (-(1.0 + cw) / a0); hp.b2 = hp.b0;
        lp.a1 = hp.a1 = ap.a1 = (float) a1; lp.a2 = hp.a2 = ap.a2 = (float) a2;
        ap.b0 = (float) a2; ap.b1 = (float) a1; ap.b2 = 1.f;
    }
    // phase (radians) of a biquad at normalised angular frequency w
    inline double bqPhase (const BQ& c, double w)
    {
        const double cr = std::cos (w), ci = -std::sin (w), c2r = std::cos (2 * w), c2i = -std::sin (2 * w);
        const double nr = c.b0 + c.b1 * cr + c.b2 * c2r, ni = c.b1 * ci + c.b2 * c2i;
        const double dr = 1.0 + c.a1 * cr + c.a2 * c2r, di = c.a1 * ci + c.a2 * c2i;
        return std::atan2 (ni, nr) - std::atan2 (di, dr);
    }

    // Control-rate two-stage one-pole, read per sample as base + inc * k.
    struct Ramp
    {
        float t = 0, s1 = 0, s2 = 0, base = 0, inc = 0;
        void snap (float v) { t = s1 = s2 = base = v; inc = 0; }
        void step (float a, float invK)
        {
            const float prev = s2;
            s1 += a * (t - s1); if (std::fabs (t - s1) < 1e-9f) s1 = t;
            s2 += a * (s1 - s2); if (std::fabs (s1 - s2) < 1e-9f) s2 = s1;
            base = prev; inc = (s2 - prev) * invK;
        }
        float at (float k) const { return base + inc * k; }
    };

    // The seven-band decay filter: a low shelf (corner 177 Hz), five bells (250 Hz to 4 kHz, Q 1.4) and a high shelf (corner 5.7 kHz),
    // in series, every line with its own gains. The filter gains are solved (a ridge inverse of how much each filter moves every band's centre) so the response at each
    // band's centre is the per-pass gain that band needs; every filter gain is held at or below 0 dB, so the loop gain never reaches 1.
    constexpr double kBandHz[kB] = { 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0 };
    constexpr double kFiltHz[kB] = { 177.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 5657.0 };
    struct Coefs
    {
        float gd[kB] = {};          // group delay per band (the cascade's is small: left at 0)
        double cw[kB] = {}, sw[kB] = {}, inv[kB][kB] = {};
        void prepare (double sr);
        // RBJ: band 0 low shelf, 1 to 5 bells (Q 1.4), 6 high shelf; gain in dB
        void design (BQ& q, int b, double gdb) const
        {
            const double A = std::pow (10.0, gdb / 40.0);
            double b0, b1, b2, a0, a1, a2;
            if (b == 0 || b == kB - 1)
            {
                const double al = sw[b] * 0.5 * std::sqrt (2.0), tsa = 2.0 * std::sqrt (A) * al, cs = cw[b];
                if (b == 0) { b0 = A * ((A + 1) - (A - 1) * cs + tsa); b1 = 2 * A * ((A - 1) - (A + 1) * cs); b2 = A * ((A + 1) - (A - 1) * cs - tsa);
                              a0 = (A + 1) + (A - 1) * cs + tsa; a1 = -2 * ((A - 1) + (A + 1) * cs); a2 = (A + 1) + (A - 1) * cs - tsa; }
                else        { b0 = A * ((A + 1) + (A - 1) * cs + tsa); b1 = -2 * A * ((A - 1) + (A + 1) * cs); b2 = A * ((A + 1) + (A - 1) * cs - tsa);
                              a0 = (A + 1) - (A - 1) * cs + tsa; a1 = 2 * ((A - 1) - (A + 1) * cs); a2 = (A + 1) - (A - 1) * cs - tsa; }
            }
            else
            {
                const double al = sw[b] / (2.0 * 1.4);
                b0 = 1 + al * A; b1 = -2 * cw[b]; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * cw[b]; a2 = 1 - al / A;
            }
            q.b0 = (float) (b0 / a0); q.b1 = (float) (b1 / a0); q.b2 = (float) (b2 / a0); q.a1 = (float) (a1 / a0); q.a2 = (float) (a2 / a0);
        }
        static double respDb (const BQ& q, double hz, double sr)
        {
            const double w = 2.0 * 3.14159265358979323846 * hz / sr, c1 = std::cos (w), s1 = -std::sin (w), c2 = std::cos (2 * w), s2 = -std::sin (2 * w);
            const double nr = q.b0 + q.b1 * c1 + q.b2 * c2, ni = q.b1 * s1 + q.b2 * s2, dr = 1.0 + q.a1 * c1 + q.a2 * c2, di = q.a1 * s1 + q.a2 * s2;
            return 10.0 * std::log10 ((nr * nr + ni * ni) / (dr * dr + di * di) + 1.0e-30);
        }
    };
    inline void Coefs::prepare (double sr)
    {
        for (int b = 0; b < kB; ++b) { const double w = 2.0 * 3.14159265358979323846 * std::min (kFiltHz[b], sr * 0.45) / sr; cw[b] = std::cos (w); sw[b] = std::sin (w); gd[b] = 0.f; }
        double M[kB][kB];
        for (int j = 0; j < kB; ++j) { BQ q; design (q, j, 6.0); for (int i = 0; i < kB; ++i) M[i][j] = respDb (q, std::min (kBandHz[i], sr * 0.45), sr) / 6.0; }
        constexpr double lambda = 0.003; double A[kB][2 * kB];
        for (int i = 0; i < kB; ++i) for (int j = 0; j < kB; ++j)
        { double acc = 0; for (int k = 0; k < kB; ++k) acc += M[k][i] * M[k][j]; A[i][j] = acc + (i == j ? lambda : 0.0); A[i][kB + j] = i == j ? 1.0 : 0.0; }
        for (int c = 0; c < kB; ++c)
        {
            int piv = c; for (int r = c + 1; r < kB; ++r) if (std::abs (A[r][c]) > std::abs (A[piv][c])) piv = r;
            for (int k = 0; k < 2 * kB; ++k) std::swap (A[c][k], A[piv][k]);
            const double d = A[c][c] != 0.0 ? A[c][c] : 1.0e-9; for (int k = 0; k < 2 * kB; ++k) A[c][k] /= d;
            for (int r = 0; r < kB; ++r) if (r != c) { const double f = A[r][c]; for (int k = 0; k < 2 * kB; ++k) A[r][k] -= f * A[c][k]; }
        }
        for (int i = 0; i < kB; ++i) for (int j = 0; j < kB; ++j) { double acc = 0; for (int k = 0; k < kB; ++k) acc += A[i][kB + k] * M[j][k]; inv[i][j] = acc; }
    }

    //--------------------------------------------------------------------------
    // One feedback delay network: N lines, Hadamard feedback, per-line 3-band
    // decay filter (LR4 250 Hz / 4 kHz), first-order allpass fractional delay.
    template <int N>
    struct Fdn
    {
        std::vector<float> buf;
        int len = 0; uint32_t mask = 0; uint32_t w = 0;
        float dTarget[N] {}, dGlide[N] {}, dS1[N] {}, dS2[N] {}, dEnd[N] {}, dBase[N] {}, dInc[N] {};
        float modDepth[N] {}, modRate[N] {}, modPhase[N] {};
        float gT[kB][N] {}, gS1[kB][N] {}, gS2[kB][N] {}, gBase[kB][N] {}, gInc[kB][N] {};
        static_assert (N % 4 == 0, "the filters run four lines at a time");
        float fb0[kB][N] {}, fb1[kB][N] {}, fb2[kB][N] {}, fa1[kB][N] {}, fa2[kB][N] {};   // the lines' decay filters, one array a coefficient
        float zf1[kB][N] {}, zf2[kB][N] {};
        float ap[N] {};
        int   lastM[N] {};
        float z[12][N] {};
        float xr[N] {};
        float y[N] {};
        float in[N] {};
        float tw[N] {};   // output tap weight sqrt(d_l / mean d): line output power ~ stored energy

        void allocate (int length)
        {
            len = length; mask = (uint32_t) (length - 1);
            buf.assign ((size_t) N * (size_t) length, 0.f);
        }
        void clearAudio()
        {
            std::fill (buf.begin(), buf.end(), 0.f);
            std::memset (ap, 0, sizeof (ap)); std::memset (z, 0, sizeof (z)); std::memset (zf1, 0, sizeof (zf1)); std::memset (zf2, 0, sizeof (zf2)); std::memset (lastM, 0, sizeof (lastM));
            std::memset (y, 0, sizeof (y)); std::memset (in, 0, sizeof (in));
            w = 0;
        }
        float maxAbsY() const { float m = 0; for (int l = 0; l < N; ++l) m = std::max (m, std::fabs (y[l])); return m; }
        float totalDelaySec (double sr) const { double s = 0; for (int l = 0; l < N; ++l) s += dS2[l]; return (float) (s / sr); }
        void updateTapWeights()
        {
            double s = 0; for (int l = 0; l < N; ++l) s += dS2[l];
            const float inv = (float) (N / std::max (s, 1.0));
            for (int l = 0; l < N; ++l) tw[l] = std::sqrt (dS2[l] * inv);
        }

        void snapDelays (double tSec)
        {
            for (int l = 0; l < N; ++l)
            {
                dGlide[l] = dS1[l] = dS2[l] = dTarget[l];
                dEnd[l] = dBase[l] = dS2[l] + modAt (l, tSec); dInc[l] = 0;
            }
        }
        float modAt (int l, double tSec) const
        {
            double ph = modRate[l] * tSec + modPhase[l];
            ph -= std::floor (ph);
            return modDepth[l] * (float) std::sin (2.0 * kPi * ph);
        }
        // returns true while still gliding
        bool stepDelays (double tEndSec, float maxStep, float a, float invK)
        {
            bool moving = false;
            const float hi = (float) (len - 4);
            for (int l = 0; l < N; ++l)
            {
                const float diff = dTarget[l] - dGlide[l];
                dGlide[l] += std::clamp (diff, -maxStep, maxStep);
                dS1[l] += a * (dGlide[l] - dS1[l]);
                dS2[l] += a * (dS1[l] - dS2[l]);
                if (std::fabs (dGlide[l] - dS2[l]) < 1e-3f && std::fabs (dGlide[l] - dS1[l]) < 1e-3f) dS1[l] = dS2[l] = dGlide[l];
                if (dS2[l] != dTarget[l]) moving = true;
                const float e = std::clamp (dS2[l] + modAt (l, tEndSec), 2.0f, hi);
                dBase[l] = dEnd[l]; dInc[l] = (e - dEnd[l]) * invK; dEnd[l] = e;
            }
            return moving;
        }
        // the filters of every line from the smoothed per-pass gains (once per control block)
        void updateFilters (const Coefs& c)
        {
            for (int l = 0; l < N; ++l)
            {
                double g[kB]; for (int b = 0; b < kB; ++b) g[b] = 20.0 * std::log10 (std::max ((double) gS2[b][l], 1.0e-4));
                for (int b = 0; b < kB; ++b)
                {
                    double f = 0; for (int j = 0; j < kB; ++j) f += c.inv[b][j] * g[j];
                    BQ q;
                    c.design (q, b, std::clamp (f, -90.0, 0.0));   // never above 0 dB: the loop cannot gain
                    fb0[b][l] = q.b0; fb1[b][l] = q.b1; fb2[b][l] = q.b2; fa1[b][l] = q.a1; fa2[b][l] = q.a2;
                }
            }
        }
        void snapGains()
        {
            for (int b = 0; b < kB; ++b)
                for (int l = 0; l < N; ++l) { gS1[b][l] = gS2[b][l] = gBase[b][l] = gT[b][l]; gInc[b][l] = 0; }
        }
        bool stepGains (float a, float invK)   // true while a gain moves
        {
            bool moved = false;
            for (int b = 0; b < kB; ++b)
                for (int l = 0; l < N; ++l)
                {
                    const float prev = gS2[b][l];
                    gS1[b][l] += a * (gT[b][l] - gS1[b][l]); if (std::fabs (gT[b][l] - gS1[b][l]) < 1e-9f) gS1[b][l] = gT[b][l];
                    gS2[b][l] += a * (gS1[b][l] - gS2[b][l]); if (std::fabs (gS1[b][l] - gS2[b][l]) < 1e-9f) gS2[b][l] = gS1[b][l];
                    gBase[b][l] = prev; gInc[b][l] = (gS2[b][l] - prev) * invK;
                    moved = moved || gS2[b][l] != prev;
                }
            return moved;
        }

        // One sample. `in` must hold what is added to each line's input.
        // mc/ms: main network only (N == 16): 4 groups of 4 lines, Hadamard inside
        // each group, then cross-group scatter mc * I + ms * J (J skew-orthogonal,
        // so the matrix stays orthogonal; ms = 1 is full diffusion).
        inline void tick (float kf, const Coefs& /*c*/, float mc = 0.f, float ms = 1.f)
        {
            float* const B = buf.data();
            for (int l = 0; l < N; ++l)
            {
                const float d = dBase[l] + dInc[l] * kf;
                const int   M = (int) (d - 0.5f);
                const float D = d - (float) M;                      // 0.5 .. 1.5
                const float eta = (1.f - D) / (1.f + D);
                const float* L = B + (size_t) l * (size_t) len;
                if (M != lastM[l])
                {
                    // integer step: re-run the allpass over the last 12 inputs at the new
                    // offset so its state matches (no switching transient; |eta| <= 1/3)
                    float yy = 0.f;
                    for (int k = 12; k >= 1; --k)
                        yy = eta * (L[(w - (uint32_t) (M + k)) & mask] - yy) + L[(w - (uint32_t) (M + k) - 1u) & mask];
                    ap[l] = yy;
                    lastM[l] = M;
                }
                const float x0 = L[(w - (uint32_t) M) & mask];
                const float x1 = L[(w - (uint32_t) M - 1u) & mask];
                const float x = eta * (x0 - ap[l]) + x1;
                ap[l] = x;
                xr[l] = x;
            }
            // the seven-band decay filter of every line
            for (int l = 0; l < N; ++l) y[l] = xr[l];
            for (int b = 0; b < kB; ++b)
                for (int l = 0; l < N; l += 4)
                    bq4 (fb0[b] + l, fb1[b] + l, fb2[b] + l, fa1[b] + l, fa2[b] + l, y + l, zf1[b] + l, zf2[b] + l);
            float m[N];
            for (int l = 0; l < N; ++l) m[l] = y[l];
            if constexpr (N == 16)
            {
                for (int g = 0; g < 4; ++g) fwht<4> (m + 4 * g);
                const float a = 0.5f * mc, b = 0.5f * ms * 0.57735027f;
                for (int i = 0; i < 4; ++i)
                {
                    const float v0 = m[i], v1 = m[4 + i], v2 = m[8 + i], v3 = m[12 + i];
                    m[i]      = a * v0 + b * ( v1 + v2 + v3);
                    m[4 + i]  = a * v1 + b * (-v0 + v2 - v3);
                    m[8 + i]  = a * v2 + b * (-v0 - v1 + v3);
                    m[12 + i] = a * v3 + b * (-v0 + v1 - v2);
                }
                for (int l = 0; l < N; ++l) B[(size_t) l * (size_t) len + w] = m[l] + in[l];
            }
            else
            {
                fwht<N> (m);
                const float norm = 1.0f / std::sqrt ((float) N);
                for (int l = 0; l < N; ++l) B[(size_t) l * (size_t) len + w] = m[l] * norm + in[l];
            }
            w = (w + 1u) & mask;
        }
    };

    // Model numbers kept for the View / EDC.
    struct Model
    {
        float rt60[3], rt7[7], rtAxis[3], rtChamber, rtExterior;
        float rAx[4];                // mid line rates per group (x y z oblique), 4 lines each
        float scatter;               // cross-group energy exchange rate (1/s)
        float r2, k12, k21;          // chamber mid rate, couplings (1/s)
        float mainOut, chOut, extOut, extE0, extPre;
        float openArea, doorArea, volume, chamberVolume, mfp, W, D, H, exteriorDb, critDist, naturalDb, afterDb, preMs, onMs;
        bool  chamber;
    };
} // namespace detail

//==============================================================================
class Engine
{
public:
    static int         numMaterials()            { return sk::room::numMaterials(); }
    static const char* materialName (int i)      { return sk::room::materialName (i); }
    static int         numOutsideTypes()         { return kNumOutsideTypes; }
    static const char* outsideTypeName (int i)   { return detail::outside (i).name; }

    int getLatencySamples() const { return 0; }

    //--------------------------------------------------------------------------
    void prepare (double sampleRate, int /*maxBlock*/)
    {
        using namespace detail;
        sr_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
        modes_.prepare (sr_);
        int need = (int) std::ceil (0.25 * sr_) + 8, n = 1;
        while (n < need) n <<= 1;
        main_.allocate (n); ch_.allocate (n); ext_.allocate (n);
        need = (int) std::ceil (0.95 * sr_) + 8; n = 1;
        while (n < need) n <<= 1;
        histLen_ = n; histMask_ = (uint32_t) (n - 1);
        histL_.assign ((size_t) n, 0.f); histR_.assign ((size_t) n, 0.f); histM_.assign ((size_t) n, 0.f);
        need = (int) std::ceil (0.013 * sr_) + 4; n = 1;
        while (n < need) n <<= 1;
        velLen_ = n; velMask_ = (uint32_t) (n - 1);
        velBuf_.assign ((size_t) n * kSpk * kApN, 0.f);
        need = (int) std::ceil (0.08 * sr_) + 4; n = 1;
        while (n < need) n <<= 1;
        irMask_ = (uint32_t) (n - 1);
        injRing_.assign ((size_t) n, 0.f);

        co_.prepare (sr_);
        BQ hpl, apDummy2, lfeHp; design (120.0, sr_, lfeLp_, hpl, apDummy_);
        if (decorSr_ != sr_) { buildDecorrelators(); decorSr_ = sr_; }   // ~40 ms, only when the rate changes
        regenRandoms();
        injFadeLen_ = kCtrl * (int) std::ceil (0.02 * sr_ / kCtrl);
        aSmooth_ = 1.f - (float) std::exp (-kCtrl / (0.003 * sr_));
        aDelay_  = 1.f - (float) std::exp (-kCtrl / (0.006 * sr_));   // (1.6: was 20 ms: presets glide faster)
        prepared_ = true;
        reset();
    }

    void reset()
    {
        if (! prepared_) return;
        modes_.reset();
        main_.clearAudio(); ch_.clearAudio(); ext_.clearAudio();
        for (float& x : echoLp_) x = 0.f;
        std::fill (histL_.begin(), histL_.end(), 0.f);
        std::fill (histR_.begin(), histR_.end(), 0.f);
        std::fill (histM_.begin(), histM_.end(), 0.f);
        std::fill (velBuf_.begin(), velBuf_.end(), 0.f);
        std::fill (injRing_.begin(), injRing_.end(), 0.f);
        hw_ = 0; vw_ = 0; irw_ = 0; s2Prev_ = 0; lfeS1_ = lfeS2_ = 0;
        sampleCount_ = 0; k_ = 0;
        idle_ = true; lastInput_ = INT64_MIN / 2; mainQuiet_ = chQuiet_ = extQuiet_ = 1 << 30;
        chRun_ = extRun_ = false;
        std::fill (std::begin (peak_), std::end (peak_), 0.f);
        std::fill (std::begin (peakBlock_), std::end (peakBlock_), 0.f);
        snapAll();
        viewCounter_ = 0;
        publishView();
    }

    void setParams (const Params& in)
    {
        using detail::fin;
        Params q = in;
        q.roomW = fin (q.roomW, 12.f, 2.f, 60.f);
        q.roomD = fin (q.roomD, 9.f, 2.f, 60.f);
        q.roomH = fin (q.roomH, 4.f, 2.f, 30.f);
        q.srcX = fin (q.srcX, 6.f, 0.f, q.roomW); q.srcY = fin (q.srcY, 3.f, 0.f, q.roomD); q.srcZ = fin (q.srcZ, 1.6f, 0.f, q.roomH);
        q.lisX = fin (q.lisX, 6.f, 0.f, q.roomW); q.lisY = fin (q.lisY, 6.f, 0.f, q.roomD); q.lisZ = fin (q.lisZ, 1.6f, 0.f, q.roomH);
        q.sizeScale = fin (q.sizeScale, 1.f, 0.25f, 4.f);
        q.bassModes = fin (q.bassModes, 0.f, 0.f, 2.f); q.character = fin (q.character, 0.f, 0.f, 1.f);
        for (int& m : q.material) m = std::clamp (m, 0, sk::room::kNumMaterials - 1);
        q.occupancy = fin (q.occupancy, 0.f, 0.f, 1.f);
        for (auto& x : q.extraAbsorb) x = fin (x, 0.f, 0.f, 1.0e5f);
        q.openness  = fin (q.openness, 0.f, 0.f, 1.f);
        q.openSpeed = fin (q.openSpeed, 0.5f, 0.05f, 5.f);
        q.outsideType = std::clamp (q.outsideType, 0, kNumOutsideTypes - 1);
        q.outsideLevelDb = fin (q.outsideLevelDb, 0.f, -60.f, 12.f);
        q.chamberOn = q.chamberOn ? 1 : 0;
        q.sourceChamber = (q.sourceChamber && q.chamberOn) ? 1 : 0;
        q.chamberSize = fin (q.chamberSize, 2.f, 0.05f, 4.f);
        q.chamberMaterial = std::clamp (q.chamberMaterial, 0, sk::room::kNumMaterials - 1);
        q.chamberDecay = fin (q.chamberDecay, 1.f, 0.25f, 4.f);
        q.doorway = fin (q.doorway, 0.5f, 0.f, 1.f);
        q.chamberLevelDb = fin (q.chamberLevelDb, -6.f, -60.f, 12.f);
        q.axisAmount = fin (q.axisAmount, 0.5f, 0.f, 1.f);
        q.lowDecayMult = fin (q.lowDecayMult, 1.f, 0.25f, 4.f);
        q.highDecayMult = fin (q.highDecayMult, 1.f, 0.25f, 4.f);
        q.decayMult = fin (q.decayMult, 1.f, 0.25f, 4.f);
        q.brightness = fin (q.brightness, 0.f, -100.f, 100.f);
        q.endless = fin (q.endless, 0.f, 0.f, 1.f);
        q.preDelayMs = fin (q.preDelayMs, 10.f, 0.f, 500.f);
        q.onsetMs = fin (q.onsetMs, 40.f, 0.f, 300.f);
        q.stereoIn = q.stereoIn ? 1 : 0;
        q.tailLevelDb = fin (q.tailLevelDb, 0.f, -60.f, 12.f);
        q.natural = q.natural ? 1 : 0;
        q.autoTiming = q.autoTiming ? 1 : 0;
        if (q.autoTiming)
        {
            // pre-delay: the first reflection's excess path over the direct sound; onset: when the early field reaches 1000 reflections a second, N' (t) = 4 pi c^3 t^2 / V
            const float sc = q.sizeScale, W = q.roomW * sc, D = q.roomD * sc, H = q.roomH * sc, c = kSpeedOfSound;
            const float s[3] = { q.srcX * sc, q.srcY * sc, q.srcZ * sc }, l[3] = { q.lisX * sc, q.lisY * sc, q.lisZ * sc }, L[3] = { W, D, H };
            const float direct = std::max (0.3f, std::sqrt ((s[0] - l[0]) * (s[0] - l[0]) + (s[1] - l[1]) * (s[1] - l[1]) + (s[2] - l[2]) * (s[2] - l[2])));
            float first = 1e9f;
            for (int a = 0; a < 3; ++a)
                for (int hi = 0; hi < 2; ++hi)
                {
                    float im[3] = { s[0], s[1], s[2] }; im[a] = hi ? 2.f * L[a] - s[a] : -s[a];
                    first = std::min (first, std::sqrt ((im[0] - l[0]) * (im[0] - l[0]) + (im[1] - l[1]) * (im[1] - l[1]) + (im[2] - l[2]) * (im[2] - l[2])));
                }
            const float preMs = std::clamp (1000.f * (first - direct) / c, 2.f, 80.f);
            const float V = W * D * H, onMs = std::clamp (1000.f * std::sqrt (1000.f * V / (4.f * 3.14159265f * c * c * c)), 8.f, 200.f);
            q.preDelayMs = std::clamp (preMs * (q.preDelayMs / 10.f), 0.f, 500.f);
            q.onsetMs = std::clamp (onMs * (q.onsetMs / 40.f), 0.f, 300.f);
        }
        q.lfeSend = fin (q.lfeSend, 0.f, 0.f, 1.f);
        q.trimDb = fin (q.trimDb, 0.f, -24.f, 12.f);

        q.afterMasonry = std::clamp (q.afterMasonry, 0, 2);
        q.masonryLevel = std::isfinite (q.masonryLevel) ? std::clamp (q.masonryLevel, 0.f, 1.f) : 1.f;
        if (hasParams_ && std::memcmp (&q, &p_, sizeof (Params)) == 0) return;   // nothing moved: the model and the filters stand

        // the shares are measured (tests/pair_test.cpp): how much of the reflections reaches the tail through (L + R) / 2 of a stereo track, and of a surround track, where most of them sit in other channels
        inT_ = 1.f;
        if (q.afterMasonry != 0)
        {
            sk::room::RoomData rd; q.toRoom (rd);
            inT_ = 1.f / std::sqrt (1.f + (q.afterMasonry == 1 ? 0.38f : 0.08f) * q.masonryLevel * q.masonryLevel * sk::room::earlyEnergy (rd));
        }

        const bool geom = ! hasParams_ || q.roomW != p_.roomW || q.roomD != p_.roomD || q.roomH != p_.roomH
                          || q.sizeScale != p_.sizeScale || q.seed != p_.seed || q.chamberSize != p_.chamberSize;
        const bool seedCh = ! hasParams_ || q.seed != p_.seed;
        p_ = q;
        updateModes (q);
        if (seedCh) regenRandoms();
        if (geom)  computeDelayTargets (false);
        modelDirty_ = true;
        if (! hasParams_) { hasParams_ = true; snapAll(); }
    }

    //--------------------------------------------------------------------------
    void process (const float* inL, const float* inR, float* const* out, int n)
    {
        if (! modes_.active() || ! prepared_ || n <= 0 || out == nullptr || inL == nullptr)
        {
            processTail (inL, inR, out, n);
            return;
        }
        for (int c = 0; c < kNumOut; ++c) if (out[c] == nullptr) return;
        // the bass resonances are fed from a copy of the input, so an output that shares a buffer with an input does no harm
        for (int done = 0; done < n; )
        {
            const int len = std::min (256, n - done);
            float mono[256];
            for (int i = 0; i < len; ++i) mono[i] = 0.5f * (inL[done + i] + (inR != nullptr ? inR : inL)[done + i]);
            float* o[kNumOut]; for (int c = 0; c < kNumOut; ++c) o[c] = out[c] + done;
            processTail (inL + done, inR != nullptr ? inR + done : nullptr, o, len);
            modes_.process (mono, o[0], o[1], len, std::pow (10.0f, p_.trimDb / 20.0f));
            done += len;
        }
    }

private:
    void processTail (const float* inL, const float* inR, float* const* out, int n)
    {
        using namespace detail;
        if (! prepared_ || n <= 0 || out == nullptr)
            return;
        for (int c = 0; c < kNumOut; ++c) if (out[c] == nullptr) return;
        if (inL == nullptr)
        {
            for (int c = 0; c < kNumOut; ++c) std::memset (out[c], 0, sizeof (float) * (size_t) n);
            return;
        }
        if (inR == nullptr) inR = inL;

        int i = 0;
        while (i < n)
        {
            if (k_ == 0) control();
            const int len = std::min (n - i, kCtrl - k_);
            if (idle_)
            {
                bool any = false;
                for (int j = i; j < i + len && ! any; ++j) any = inL[j] != 0.f || inR[j] != 0.f;
                if (! any)
                {
                    for (int c = 0; c < kNumOut; ++c) std::memset (out[c] + i, 0, sizeof (float) * (size_t) len);
                    advance (len); i += len;
                    continue;
                }
                idle_ = false;
            }
            renderSegment (inL + i, inR + i, out, i, len);
            advance (len); i += len;
        }
    }

public:
    // Any thread (seqlock snapshot of the control-rate model, ~30 x per second
    // of processed audio). Computes the EDC on the caller's thread.
    void fillView (View& v) const
    {
        Snap s;
        bool ok = false;
        for (int tries = 0; tries < 64 && ! ok; ++tries)
        {
            const uint32_t s1 = seq_.load (std::memory_order_acquire);
            if (s1 & 1u) continue;
            std::memcpy (&s, &snap_, sizeof (Snap));
            std::atomic_thread_fence (std::memory_order_acquire);
            ok = seq_.load (std::memory_order_relaxed) == s1;
        }
        if (! ok) std::memcpy (&s, &snap_, sizeof (Snap));
        const auto& m = s.m;
        for (int b = 0; b < 3; ++b) { v.rt60[b] = m.rt60[b]; v.rtAxis[b] = m.rtAxis[b]; }
        for (int b = 0; b < 7; ++b) v.rt7[b] = m.rt7[b];
        v.rtChamber = m.chamber ? m.rtChamber : 0.f;
        v.preDelayMsEff = m.preMs; v.onsetMsEff = m.onMs;
        v.eff_open = s.openEff;
        for (int c = 0; c < kNumOut; ++c) v.outPeakDb[c] = s.peakDb[c];
        v.rtExterior = m.rtExterior; v.exteriorDb = m.exteriorDb;
        v.openArea = m.openArea; v.doorArea = m.doorArea; v.volume = m.volume;
        v.chamberVolume = m.chamber ? m.chamberVolume : 0.f; v.meanFreePath = m.mfp; v.criticalDistance = m.critDist; v.naturalDb = m.naturalDb; v.afterMasonryDb = m.afterDb;
        v.roomW = m.W; v.roomD = m.D; v.roomH = m.H;
        computeEdc (m, v);
    }

private:
    struct Snap { detail::Model m; float openEff; float peakDb[kNumOut]; };
    struct InjCfg { int pre = 0, n = 1, seed = 0; float onsetMs = 0; uint32_t pos[detail::kInjTaps] {}; float a[detail::kInjTaps] {}; };

    //--------------------------------------------------------------------------
    void advance (int len)
    {
        k_ += len;
        if (k_ >= detail::kCtrl) k_ = 0;
        sampleCount_ += len;
    }

    // A delay that sweeps by +-D samples at f Hz shifts the pitch of what passes by up to 2 pi f D / sr (1.14.3: the modulation made the tail glide up and
    // down, 19 cents at 1 Hz). The depth is cut so no line shifts more than kModPitch (0.0006 = 1 cent): slow lines keep their depth, fast ones get less.
    float pitchSafe (float rateHz, float depthSamples) const
    {
#ifndef HOLLOW_MOD_PITCH
        constexpr float kModPitch = 0.0006f;
#else
        constexpr float kModPitch = HOLLOW_MOD_PITCH;
#endif
        const float cap = kModPitch * (float) sr_ / (6.2831853f * std::max (rateHz, 0.01f));
        return std::min (depthSamples, cap);
    }

    void regenRandoms()
    {
        using namespace detail;
        const int sd = p_.seed;
        auto lfo = [&] (auto& f, int salt, float depthSec)
        {
            constexpr int N = (int) (sizeof (f.y) / sizeof (float));
            for (int l = 0; l < N; ++l)
            {
                f.modRate[l]  = (0.06f + 0.34f * u01 (sd, salt, l)) * (salt == 30 ? 1.0f : 2.5f);   // 2026-11-20: main and chamber 2.5x faster (the exterior, salt 30, as before)
                f.modPhase[l] = u01 (sd, salt + 1, l);
                f.modDepth[l] = depthSec;   // samples set in computeDelayTargets
            }
        };
        lfo (main_, 10, 0.00035f); lfo (ch_, 20, 0.00035f); lfo (ext_, 30, 0.0006f);
        for (int l = 0; l < kMainLines; ++l)
        {
            bM_[l]  = sgn (sd, 40, l) * 0.25f;
            u1_[l]  = sgn (sd, 41, l) * 0.25f;
            bL_[l]  = (l & 1) ? 0.f : sgn (sd, 42, l) * 0.25f;   // L, R: each 1/sqrt2 of a unit vector, so
            bR_[l]  = (l & 1) ? sgn (sd, 43, l) * 0.25f : 0.f;   // L = R gives the same level as mono
            v1_[l]  = sgn (sd, 44, l) * 0.25f;
        }
        for (int l = 0; l < kSideLines; ++l)
        {
            v2_[l] = sgn (sd, 45, l) * 0.35355339f;
            u2_[l] = sgn (sd, 46, l) * 0.35355339f;
            bX_[l] = sgn (sd, 47, l) * 0.35355339f;
        }
    }

    // Delay lengths (samples, distinct primes) from the geometry and the seed.
    void computeDelayTargets (bool snapExt)
    {
        using namespace detail;
        const float W = p_.roomW * p_.sizeScale, D = p_.roomD * p_.sizeScale, H = p_.roomH * p_.sizeScale;
        int used[kMainLines + 2 * kSideLines]; int nUsed = 0;
        auto pick = [&] (float sec) -> int
        {
            int n = std::max (5, (int) std::lround (std::clamp (sec, 0.0015f, 0.24f) * (float) sr_));
            for (;; ++n)
            {
                if (! isPrime (n)) continue;
                bool dup = false;
                for (int i = 0; i < nUsed; ++i) dup |= used[i] == n;
                if (! dup) break;
            }
            used[nUsed++] = n;
            return n;
        };
        auto taus = [&] (float w, float d, float h, float* tau)
        {
            const float V = w * d * h, S = 2.f * (w * d + w * h + d * h), mfp = 4.f * V / S;
            const float Ls[3] = { w, d, h };
            for (int a = 0; a < 3; ++a) tau[a] = std::clamp (std::sqrt (mfp * Ls[a]) / kSpeedOfSound, 0.005f, 0.08f);
        };
        float tau[4];
        taus (W, D, H, tau);
        {
            const float V = W * D * H, S = 2.f * (W * D + W * H + D * H);
            tau[3] = std::clamp (4.f * V / S / kSpeedOfSound, 0.005f, 0.08f);   // oblique group: mean free path
        }
        for (int l = 0; l < kMainLines; ++l)
        {
            const int rank = (l % 4) * 4 + l / 4;   // spread every group over the whole length range
            const float f = 0.62f * std::pow (2.9f, (float) rank / (kMainLines - 1)) * (1.f + 0.05f * urand (p_.seed, 60, l));
            main_.dTarget[l] = (float) pick (tau[l / 4] * f);
            main_.modDepth[l] = pitchSafe (main_.modRate[l], std::min (0.0018f * (float) sr_, 0.08f * main_.dTarget[l]));   // 2026-11-20: was 0.35 ms / 3 %; 1.14.3: never more than ~1 cent of pitch
        }
        const float k = std::cbrt (p_.chamberSize);
        taus (W * k, D * k, H * k, tau);
        for (int l = 0; l < kSideLines; ++l)
        {
            const float f = 0.62f * std::pow (2.9f, (float) l / (kSideLines - 1)) * (1.f + 0.05f * urand (p_.seed, 61, l));
            ch_.dTarget[l] = (float) pick (tau[l % 3] * f);
            ch_.modDepth[l] = pitchSafe (ch_.modRate[l], std::min (0.0018f * (float) sr_, 0.08f * ch_.dTarget[l]));
        }
        const auto& o = outside (extType_);
        for (int l = 0; l < kSideLines; ++l)
        {
            const float f = 0.62f * std::pow (2.9f, (float) l / (kSideLines - 1)) * (1.f + 0.05f * urand (p_.seed, 62, l));
            ext_.dTarget[l] = (float) pick (o.tauMs * 0.001f * f);
            ext_.modDepth[l] = pitchSafe (ext_.modRate[l], std::min (0.0006f * (float) sr_, 0.03f * ext_.dTarget[l]));
        }
        if (snapExt) ext_.snapDelays ((double) sampleCount_ / sr_);
    }

    //--------------------------------------------------------------------------
    // The model: RT per band (Eyring + air), axis rates, coupling, gains.
    void computeModel()
    {
        using namespace detail;
        namespace R = sk::room;
        const float c = kSpeedOfSound;
        const float W = p_.roomW * p_.sizeScale, D = p_.roomD * p_.sizeScale, H = p_.roomH * p_.sizeScale;
        const float V = W * D * H;
        const float Sx = D * H, Sy = W * H, Sz = W * D;    // one wall of each pair
        const float S = 2.f * (Sx + Sy + Sz);
        const float area[6] = { Sx, Sx, Sy, Sy, Sz, Sz };
        const float fOpen = kOpenMax * openEff_;
        const bool  chOn = p_.chamberOn != 0;
        const float kc = std::cbrt (p_.chamberSize);
        const float Vc = V * p_.chamberSize, Sc = S * kc * kc;
        const float Adoor = chOn ? p_.doorway * kDoorMax * std::min (S, Sc) / 6.f : 0.f;
        const float Nocc = p_.occupancy * std::min (V / 8.f, Sz);

        float alpha[6][kB];
        for (int s = 0; s < 6; ++s)
            for (int b = 0; b < kB; ++b)
            {
                const float a0 = R::materialAlpha7 (p_.material[s], b, p_.character);
                alpha[s][b] = s < 4 ? (1.f - fOpen) * a0 + fOpen : a0;
            }

        // 1.4: the cinematic overrides (decayMult, brightness, endless) multiply the physical RT; at their defaults nothing changes
        const float br = p_.brightness * 0.01f, endlessK = 1.f + 5.f * p_.endless, rtCap = 30.f + 90.f * p_.endless;
        const float mult[3] = { p_.lowDecayMult * p_.decayMult * endlessK * std::pow (2.f, -1.0f * br),
                                p_.decayMult * endlessK,
                                p_.highDecayMult * p_.decayMult * endlessK * std::pow (2.f, 1.5f * br) };
        // the three overrides spread over the seven bands: the low multiplier on 125 and 250 Hz (fading out by 500 Hz), the high one on 4 and 8 kHz (from 2 kHz)
        static const float wLow[kB] = { 1.f, 0.7f, 0.25f, 0.f, 0.f, 0.f, 0.f }, wHigh[kB] = { 0.f, 0.f, 0.f, 0.f, 0.25f, 0.7f, 1.f };
        float mult7[kB];
        for (int b = 0; b < kB; ++b)
            mult7[b] = p_.decayMult * endlessK * std::pow (p_.lowDecayMult, wLow[b]) * std::pow (p_.highDecayMult, wHigh[b]) * std::pow (2.f, -1.0f * br * wLow[b]) * std::pow (2.f, 1.5f * br * wHigh[b]);
        float rate[kB], Amid = 1.f, lossMid = 0.f;
        for (int b = 0; b < kB; ++b)
        {
            float A = Adoor + Nocc * kPerson7[b] + p_.extraAbsorb[b];
            for (int s = 0; s < 6; ++s) A += area[s] * alpha[s][b];
            const float ab = std::min (A / S, 0.98f);
            const float loss = c / (4.f * V) * (-S * std::log (1.f - ab));
            const float rt = std::clamp (kLn60 / (loss + c * kAir7[b]) * mult7[b], 0.05f, rtCap);
            rate[b] = kLn60 / rt;
            mo_.rt7[b] = rt;
            if (b == 1) mo_.rt60[0] = rt;
            if (b == 3) { mo_.rt60[1] = rt; Amid = A; lossMid = loss; }
            if (b == 5) mo_.rt60[2] = rt;
        }
        // axial rates and per-line rates
        const float Ls[3] = { W, D, H };
        float lineRate[4][kB];   // [group][band]: x y z axial, 3 = oblique (isotropic)
        const float amt = p_.axisAmount;
        for (int b = 0; b < kB; ++b)
        {
            float lr[3], mean = 0;
            for (int a = 0; a < 3; ++a)
            {
                const float ap = std::min (alpha[2 * a][b], 0.98f), aq = std::min (alpha[2 * a + 1][b], 0.98f);
                const float loss = -0.5f * (std::log (1.f - ap) + std::log (1.f - aq));
                lr[a] = std::log (c * loss / Ls[a] + c * kAir7[b]);
                mean += lr[a] / 3.f;
            }
            for (int a = 0; a < 3; ++a)
            {
                const float dev = std::clamp (lr[a] - mean, -1.6094f, 1.6094f);
                lineRate[a][b] = rate[b] * std::exp (amt * dev);
            }
            lineRate[3][b] = rate[b];
        }
        for (int a = 0; a < 4; ++a) mo_.rAx[a] = lineRate[a][3];
        for (int a = 0; a < 3; ++a) mo_.rtAxis[a] = kLn60 / lineRate[a][3];
        // cross-group scatter per pass: 1 at axisAmount 0, 1.5 % at 1
        const float sc2 = 0.015f + 0.985f * (1.f - amt) * (1.f - amt);
        mixC_.t = std::sqrt (1.f - sc2); mixS_.t = std::sqrt (sc2);
        {
            double dm = 0; for (int l = 0; l < kMainLines; ++l) dm += main_.dS2[l];
            const float pass = (float) (dm / kMainLines / sr_);
            mo_.scatter = std::min (-std::log (std::max (1.f - sc2, 1e-3f)), 3.f) / std::max (pass, 1e-3f);
        }

        const float invSr = (float) (1.0 / sr_);
        main_.updateTapWeights(); ch_.updateTapWeights(); ext_.updateTapWeights();
        float minRate1 = 1e9f;
        for (int l = 0; l < kMainLines; ++l)
            for (int b = 0; b < kB; ++b)
            {
                const float r = lineRate[l / 4][b];
                minRate1 = std::min (minRate1, r);
                main_.gT[b][l] = std::exp (-0.5f * r * (main_.dS2[l] + co_.gd[b]) * invSr);
            }

        // chamber
        float rate2[3], loss2Mid = 0, A2mid = 1;
        for (int b = 0; b < 3; ++b)
        {
            const float A = Sc * R::materialAlpha (p_.chamberMaterial, b, p_.character) + Adoor;
            const float ab = std::min (A / Sc, 0.98f);
            const float loss = c / (4.f * Vc) * (-Sc * std::log (1.f - ab));
            const float rt = std::clamp (kLn60 / (loss + c * kAirM[b]) * p_.chamberDecay * mult[b], 0.05f, 30.f);
            rate2[b] = kLn60 / rt;
            if (b == 1) { loss2Mid = loss; A2mid = A; mo_.rtChamber = rt; }
        }
        for (int l = 0; l < kSideLines; ++l)
            for (int b = 0; b < kB; ++b)
                ch_.gT[b][l] = std::exp (-0.5f * rate2[kMap3[b]] * (ch_.dS2[l] + co_.gd[b]) * invSr);
        const float minRate2 = std::min ({ rate2[0], rate2[1], rate2[2] });
        float k12 = chOn ? std::min (lossMid * Adoor / Amid, 0.9f * minRate1) : 0.f;
        float k21 = chOn ? std::min (loss2Mid * Adoor / A2mid, 0.9f * minRate2) : 0.f;
        if (chOn && k12 > 0.f && k21 > 0.f)
        {
            // Stability (2026-12-14 audit): the exchange loop gain k12 * k21 must stay under the product of the two rooms'
            // own decay rates in EVERY band, or the pair grows without limit. The caps (30 s) and Decay multipliers can make the
            // rates smaller than the physical losses the couplings were worked out from, so scale both down together.
            float worst = 1e9f;
            for (int b = 0; b < kB; ++b)
            {
                float r1b = 1e9f;
                for (int g = 0; g < 4; ++g) r1b = std::min (r1b, lineRate[g][b]);
                worst = std::min (worst, r1b * rate2[kMap3[b]]);
            }
            const float lim = 0.0005f * worst;   // measured: the energy model above is off by a large factor in the real network; 150 random chamber settings (45 s each) are all stable and all decay at this value, 6 of 150 grew at 0.02
            if (k12 * k21 > lim) { const float s = std::sqrt (lim / (k12 * k21)); k12 *= s; k21 *= s; }
        }
        const float D1 = main_.totalDelaySec (sr_), D2 = ch_.totalDelaySec (sr_);
        kap12_.t = std::sqrt (k12 * D1);
        kap21_.t = std::sqrt (k21 * D2);

        // exterior
        const auto& o = outside (extType_);
        const float extMult[3] = { o.lowMult, 1.f, o.highMult };
        for (int l = 0; l < kSideLines; ++l)
            for (int b = 0; b < kB; ++b)
            {
                const float r = kLn60 / std::clamp (o.rtMid * extMult[kMap3[b]], 0.05f, 30.f);
                ext_.gT[b][l] = std::exp (-0.5f * r * (ext_.dS2[l] + co_.gd[b]) * invSr);
            }
        const float Dx = ext_.totalDelaySec (sr_);

        // output gains: per-speaker power = 13.8155 * stored energy / 7
        // Natural: the tail at the level a room of this size and absorption gives it at the distance between source and listener.
        // Reverberant / direct energy = 16 pi r^2 (1 - a) / (S a) (direct = 1 / r); the engine's tail holds about 0.55 x RT(mid) of energy per unit of input
        // energy (measured in tests/room_audit.cpp, within about 2 dB from a living room to a cathedral).
        float naturalG = 1.f;
        {
            const float aMid = std::min (Amid / S, 0.98f);
            const float dx = (p_.srcX - p_.lisX) * p_.sizeScale, dy = (p_.srcY - p_.lisY) * p_.sizeScale, dz = (p_.srcZ - p_.lisZ) * p_.sizeScale;
            const float r = std::max (1.f, std::sqrt (dx * dx + dy * dy + dz * dz));
            mo_.critDist = std::sqrt (S * aMid / (16.f * 3.14159265f * std::max (1.f - aMid, 0.02f)));
            if (p_.natural)
            {
                const float ratio = 16.f * 3.14159265f * r * r * (1.f - aMid) / std::max (S * aMid, 1e-3f);
                naturalG = std::sqrt (ratio / std::max (0.55f * mo_.rt60[1], 1e-3f));
                naturalG = std::clamp (naturalG, 0.05f, 12.f);
            }
            mo_.afterDb = p_.afterMasonry ? 20.f * std::log10 (std::max (inT_, 1.0e-3f)) : 0.f;
            mo_.naturalDb = p_.natural ? 20.f * std::log10 (naturalG) : 0.f;
        }
        const float tail = dbToLin (p_.tailLevelDb) * naturalG;
        const float chL = dbToLin (p_.chamberLevelDb);
        const float outL = dbToLin (p_.outsideLevelDb) * dbToLin (o.levelDb);
        gMain_.t = std::sqrt (kLn60 * D1 / 7.f) * tail;
        // with the sound made in the chamber, you are in the main room: the chamber itself is heard less, mostly through the doorway
        gCh_.t   = chOn ? std::sqrt (kLn60 * D2 / 7.f * V / Vc) * chL * tail * (p_.sourceChamber ? 0.4f : 1.f) : 0.f;
        gExt_.t  = std::sqrt (kLn60 * Dx / 7.f) * outL * extFade_;
        extIn_.t = std::sqrt (openEff_);
        trim_.t  = std::pow (10.f, p_.trimDb / 20.f);
        lfe_.t   = p_.lfeSend;
        stereo_.t = (float) p_.stereoIn;

        // speaker weights per axis
        for (int a = 0; a < 3; ++a)
        {
            float e[kSpk], sum = 0;
            for (int s = 0; s < kSpk; ++s)
            {
                const float az = kSpkAz[s] * (float) (kPi / 180.0);
                const float dir = a == 0 ? std::sin (az) * std::sin (az) : a == 1 ? std::cos (az) * std::cos (az) : 1.f;
                e[s] = dir + 0.04f; sum += e[s];
            }
            for (int s = 0; s < kSpk; ++s)
                wSpk_[s][a].t = std::sqrt ((1.f - amt) + amt * e[s] * (float) kSpk / sum);
        }

        // model snapshot
        mo_.r2 = rate2[1]; mo_.k12 = k12; mo_.k21 = k21;
        mo_.mainOut = tail * tail;
        mo_.chOut = chOn ? chL * chL * tail * tail * V / Vc : 0.f;
        mo_.extOut = outL * outL;
        mo_.extE0 = openEff_;
        mo_.extPre = o.preMs * 0.001f;
        mo_.rtExterior = o.rtMid;
        mo_.exteriorDb = (outL * std::sqrt (openEff_) > 1e-6f) ? 20.f * std::log10 (outL * std::sqrt (openEff_)) : -120.f;
        mo_.openArea = fOpen * 2.f * (Sx + Sy);
        mo_.doorArea = Adoor; mo_.volume = V; mo_.chamberVolume = Vc; mo_.mfp = 4.f * V / S;
        mo_.W = W; mo_.D = D; mo_.H = H; mo_.preMs = p_.preDelayMs; mo_.onMs = p_.onsetMs;
        mo_.chamber = chOn;
    }

    // Onset injector: tap 0 at 0, then one tap per cell (2.5 ms cells to 50 ms, 5 ms
    // cells to 300 ms; seeded jitter and signs); taps up to onsetMs, amplitude sin(pi/2 * (t + 2.5ms) / (onset + 2.5ms)),
    // unit energy. Changes of onset / pre-delay / seed crossfade (20 ms) between configs.
    void makeInj (InjCfg& c) const
    {
        using namespace detail;
        const float T = p_.onsetMs * 0.001f, dlt = 0.0025f;
        c.pre = (int) std::lround (p_.preDelayMs * 0.001 * sr_);
        c.onsetMs = p_.onsetMs; c.seed = p_.seed;
        float sum = 0; int n = 0;
        for (int k = 0; k < kInjTaps; ++k)
        {
            const double cell = k < 20 ? 0.0025 : 0.005, start = k < 20 ? 0.0025 * k : 0.05 + 0.005 * (k - 20);
            const float t = k == 0 ? 0.f : (float) (start - 0.9 * cell + 0.8 * cell * u01 (p_.seed, 50, k));
            if (t > T && k > 0) break;
            c.pos[k] = (uint32_t) std::lround (t * sr_);
            const float u = (t + dlt) / (T + dlt);
            c.a[k] = std::sin (0.5f * (float) kPi * std::min (u, 1.f)) * (k == 0 ? 1.f : sgn (p_.seed, 51, k));
            sum += c.a[k] * c.a[k];
            n = k + 1;
        }
        const float nrm = 1.f / std::sqrt (std::max (sum, 1e-12f));
        for (int k = 0; k < n; ++k) c.a[k] *= nrm;
        c.n = n;
    }
    static float injSum (const InjCfg& c, const float* H, uint32_t base, uint32_t mask)
    {
        base -= (uint32_t) c.pre;
        float acc = 0;
        for (int k = 0; k < c.n; ++k) acc += c.a[k] * H[(base - c.pos[k]) & mask];
        return acc;
    }

    void snapAll()
    {
        using namespace detail;
        openEff_ = p_.openness;
        extType_ = p_.outsideType; extFade_ = 1.f;
        srcMix_ = srcT_ = (p_.chamberOn && p_.sourceChamber) ? 1.f : 0.f;   // (2026-12-22: these glided in from 0, so the first hit after a start was in the wrong room)
        inG_ = inT_;
        aEcho_ = 1.f - (float) std::pow (1.0 - 0.002, 48000.0 / sr_);
        aEchoLp_ = 1.f - (float) std::pow (1.0 - 0.45, 48000.0 / sr_);
        echoTy_ = std::clamp (extType_, 0, kNumOutsideTypes - 1);
        setEchoDelays();
        echoG_ = echoT_ = echoTarget (echoTy_);
        makeInj (injCur_); injFading_ = false;
        computeDelayTargets (false);
        const double t0 = (double) sampleCount_ / sr_;
        main_.snapDelays (t0); ch_.snapDelays (t0); ext_.snapDelays (t0);
        computeModel();
        main_.snapGains(); ch_.snapGains(); ext_.snapGains();
        main_.updateFilters (co_); ch_.updateFilters (co_); ext_.updateFilters (co_);
        for (Ramp* r : globals()) r->snap (r->t);
        for (auto& row : wSpk_) for (auto& r : row) r.snap (r.t);
        modelDirty_ = false;
    }

    // the first echoes off what stands outside
    void setEchoDelays()
    {
        using namespace detail;
        static const float kEchoMs[kNumOutsideTypes][kSpk] = {
            { 19.f, 27.f, 34.f, 41.f, 23.f, 52.f, 31.f },     // courtyard: slapback off the far walls
            { 48.f, 62.f, 75.f, 56.f, 69.f, 44.f, 72.f },     // canyon: late, distant
            {  7.f, 12.f, 17.f, 22.f, 10.f, 28.f, 15.f },     // forest: close trees
            { 30.f, 38.f, 46.f, 34.f, 42.f, 26.f, 50.f } };   // open air: faint and far
        for (int sp = 0; sp < kSpk; ++sp) echoD_[sp] = (uint32_t) std::lround (kEchoMs[echoTy_][sp] * 0.001 * sr_);
    }
    float echoTarget (int ty) const
    {
        using namespace detail;
        return p_.outsideLevelDb <= -59.f ? 0.f : std::sqrt (std::max (0.f, openEff_)) * dbToLin (p_.outsideLevelDb) * dbToLin (outside (ty).levelDb) * 0.6f;
    }

    struct GlobalList { detail::Ramp* const* b; int n; detail::Ramp* const* begin() const { return b; } detail::Ramp* const* end() const { return b + n; } };
    GlobalList globals() { return { gl_, 11 }; }

    //--------------------------------------------------------------------------
    void control()
    {
        using namespace detail;
        const float invK = 1.f / (float) kCtrl;
        bool dirty = modelDirty_;
        modelDirty_ = false;

        // openness slew
        const float step = (float) (kCtrl / (sr_ * p_.openSpeed));
        if (openEff_ != p_.openness)
        {
            const float d = p_.openness - openEff_;
            openEff_ = std::fabs (d) <= step ? p_.openness : openEff_ + (d > 0 ? step : -step);
            dirty = true;
        }
        // outside type change: fade out 20 ms, swap, fade in
        const float fstep = (float) (kCtrl / (0.02 * sr_));
        if (p_.outsideType != extType_)
        {
            extFade_ = std::max (0.f, extFade_ - fstep);
            if (extFade_ <= 0.f && gExt_.s2 < 1e-7f)
            {
                // silent: swap the network, empty it, restart its input from zero
                extType_ = p_.outsideType;
                computeDelayTargets (true);
                ext_.clearAudio();
                extIn_.snap (0.f);
                extFade_ = 1.f;
            }
            dirty = true;
        }
        else if (extFade_ < 1.f)   // changed back before the swap: fade in again (2026-12-22: it stayed at whatever level it had reached)
        {
            extFade_ = std::min (1.f, extFade_ + fstep);
            dirty = true;
        }

        // onset / pre-delay / seed: crossfade to a new injector config
        if (injFading_ && sampleCount_ >= injFadeStart_ + injFadeLen_) { injCur_ = injNext_; injFading_ = false; }
        if (! injFading_ && (injCur_.onsetMs != p_.onsetMs || injCur_.seed != p_.seed
                             || injCur_.pre != (int) std::lround (p_.preDelayMs * 0.001 * sr_)))
        {
            makeInj (injNext_);
            injFading_ = true; injFadeStart_ = sampleCount_;
        }

        // delays
        const double tEnd = (double) (sampleCount_ + kCtrl) / sr_;
        const float maxStep = 0.10f * kCtrl;   // (1.6: was 2 %: a preset change settles in well under a second)
        dirty |= main_.stepDelays (tEnd, maxStep, aDelay_, invK);
        dirty |= ch_.stepDelays (tEnd, maxStep, aDelay_, invK);
        dirty |= ext_.stepDelays (tEnd, maxStep, aDelay_, invK);

        if (dirty) computeModel();
        if (main_.stepGains (aSmooth_, invK)) main_.updateFilters (co_);   // (the filters are designed again only while a gain moves)
        if (ch_.stepGains (aSmooth_, invK))   ch_.updateFilters (co_);
        if (ext_.stepGains (aSmooth_, invK))  ext_.updateFilters (co_);
        for (Ramp* r : globals()) r->step (aSmooth_, invK);
        for (auto& row : wSpk_) for (auto& r : row) r.step (aSmooth_, invK);

        // run flags / idle
        const int64_t now = sampleCount_;
        const int quietNeed = (int) (0.3 * sr_);
        auto quiet = [&] (float m, int& run) { run = m < kQuiet ? std::min (run + kCtrl, 1 << 30) : 0; };
        quiet (main_.maxAbsY(), mainQuiet_);
        quiet (chRun_ ? ch_.maxAbsY() : 0.f, chQuiet_);
        quiet (extRun_ ? ext_.maxAbsY() : 0.f, extQuiet_);
        {
            const int ty = std::clamp (extType_, 0, kNumOutsideTypes - 1);
            // a new outside type fades the echoes out, changes their delays while silent, and fades them back in (no clicks)
            if (ty != echoTy_ && echoG_ < 1.0e-4f)
            {
                echoTy_ = ty;
                setEchoDelays();
            }
            echoT_ = ty != echoTy_ ? 0.f : echoTarget (ty);
        }
        srcT_ = (p_.chamberOn && p_.sourceChamber) ? 1.f : 0.f;
        const bool chWant = p_.chamberOn && (kap12_.t > 0.f || kap12_.s2 > 0.f || srcT_ > 0.f || srcMix_ > 0.001f);
        if (chWant) chRun_ = true;
        else if (chRun_ && kap12_.s2 == 0.f && gCh_.s2 == 0.f && chQuiet_ >= quietNeed) { chRun_ = false; ch_.clearAudio(); s2Prev_ = 0; }
        const bool extWant = extIn_.t > 0.f || extIn_.s2 > 0.f;
        if (extWant) extRun_ = true;
        else if (extRun_ && extIn_.s2 == 0.f && extQuiet_ >= quietNeed) { extRun_ = false; ext_.clearAudio(); }

        if (! idle_ && now - lastInput_ > (int64_t) histLen_ && mainQuiet_ >= quietNeed
            && (! chRun_ || chQuiet_ >= quietNeed) && (! extRun_ || extQuiet_ >= quietNeed))
        {
            main_.clearAudio(); ch_.clearAudio(); ext_.clearAudio();
            std::fill (velBuf_.begin(), velBuf_.end(), 0.f);
            s2Prev_ = 0; lfeS1_ = lfeS2_ = 0;
            idle_ = true;
        }
        // safety: a non-finite state (should never happen) clears everything
        if (! std::isfinite (main_.y[0] + ch_.y[0] + ext_.y[0] + s2Prev_))
        {
            main_.clearAudio(); ch_.clearAudio(); ext_.clearAudio();
            std::fill (velBuf_.begin(), velBuf_.end(), 0.f);
            s2Prev_ = 0; lfeS1_ = lfeS2_ = 0;
        }

        viewCounter_ += kCtrl;
        if (viewCounter_ >= (int) (sr_ / 30.0)) publishView();
    }

    //--------------------------------------------------------------------------
    void renderSegment (const float* inL, const float* inR, float* const* out, int off, int len)
    {
        using namespace detail;
        float* const HL = histL_.data(); float* const HR = histR_.data(); float* const HM = histM_.data();
        const uint32_t xPre = (uint32_t) std::lround (outside (extType_).preMs * 0.001 * sr_);
        const bool fading = injFading_;
        const float lamInv = 1.f / (float) injFadeLen_;
        const bool runCh = chRun_, runExt = extRun_;
        const bool lfeOn = lfe_.base != 0.f || lfe_.inc != 0.f;
        const float stA = stereo_.base, stB = stereo_.inc;
        float* V = velBuf_.data();

        for (int j = 0; j < len; ++j)
        {
            const float kf = (float) (k_ + j);
            float xl = inL[j], xr = inR[j];
            if (! std::isfinite (xl)) xl = 0.f;
            if (! std::isfinite (xr)) xr = 0.f;
            if (xl != 0.f || xr != 0.f) lastInput_ = sampleCount_ + j;
            if (inG_ != inT_) { inG_ += (inT_ - inG_) * aEcho_; if (std::fabs (inT_ - inG_) < 1.0e-6f) inG_ = inT_; }
            if (inG_ != 1.f) { xl *= inG_; xr *= inG_; }
            HL[hw_] = xl; HR[hw_] = xr; HM[hw_] = 0.5f * (xl + xr);

            // onset injector
            const float st = stA + stB * kf;
            float injM = 0, injL = 0, injR = 0, injX = 0;
            const uint32_t m = histMask_;
            auto inj = [&] (const float* Hb, uint32_t extra, float lam)
            {
                const float a = injSum (injCur_, Hb, hw_ - extra, m);
                return fading ? a + lam * (injSum (injNext_, Hb, hw_ - extra, m) - a) : a;
            };
            const float lam = fading ? std::min (1.f, (float) (sampleCount_ + j - injFadeStart_) * lamInv) : 0.f;
            if (st < 1.f) injM = inj (HM, 0u, lam);
            if (st > 0.f) { injL = inj (HL, 0u, lam); injR = inj (HR, 0u, lam); }
            echoHw_ = hw_;
            hw_ = (hw_ + 1u) & histMask_;
            // exterior: the mono injection, delayed by the outside pre-delay
            injRing_[irw_] = st <= 0.f ? injM : (st >= 1.f ? 0.5f * (injL + injR) : injM);
            if (runExt) injX = injRing_[(irw_ - xPre) & irMask_];
            irw_ = (irw_ + 1u) & irMask_;

            // main (the sound goes to the chamber instead when it is made there)
            srcMix_ += (srcT_ - srcMix_) * aEcho_;
            const float inMain = 1.f - srcMix_;
            const float injC = st <= 0.f ? injM : (st >= 1.f ? 0.5f * (injL + injR) : injM);
            const float mono = inMain * (1.f - st) * injM, sl = inMain * st * injL, sr = inMain * st * injR;
            const float back = kap21_.at (kf) * s2Prev_;
            for (int l = 0; l < kMainLines; ++l)
                main_.in[l] = mono * bM_[l] + sl * bL_[l] + sr * bR_[l] + back * v1_[l];
            main_.tick (kf, co_, mixC_.at (kf), mixS_.at (kf));

            float bus[kSpk];
            {
                float P[3][8] = {};   // one row a line group, a lane a speaker (the eighth is spare)
                for (int l = 0; l < kMainLines; ++l)
                {
                    const float y = main_.y[l] * main_.tw[l];
                    const int a = std::min (l >> 2, 2);   // z and oblique groups route the same
                    mac8 (P[a], hMt_[l], y);
                }
                const float g = gMain_.at (kf);
                for (int s = 0; s < kSpk; ++s)
                    bus[s] = g * (wSpk_[s][0].at (kf) * P[0][s] + wSpk_[s][1].at (kf) * P[1][s] + wSpk_[s][2].at (kf) * P[2][s]);
            }
            if (runCh)
            {
                float s1 = 0;
                for (int l = 0; l < kMainLines; ++l) s1 += u1_[l] * main_.tw[l] * main_.y[l];
                const float fwd = kap12_.at (kf) * s1;
                for (int l = 0; l < kSideLines; ++l) ch_.in[l] = fwd * v2_[l] + srcMix_ * 1.6f * injC * bX_[l];
                ch_.tick (kf, co_);
                float s2 = 0;
                float yw[kSideLines];
                for (int l = 0; l < kSideLines; ++l) { yw[l] = ch_.tw[l] * ch_.y[l]; s2 += u2_[l] * yw[l]; }
                s2Prev_ = s2;
                const float g = gCh_.at (kf);
                float acc[8] = {};
                for (int l = 0; l < kSideLines; ++l) mac8 (acc, hSt_[l], yw[l]);
                for (int s = 0; s < kSpk; ++s) bus[s] += g * acc[s];
            }
            if (runExt)
            {
                const float xin = extIn_.at (kf) * injX;
                for (int l = 0; l < kSideLines; ++l) ext_.in[l] = xin * bX_[l];
                ext_.tick (kf, co_);
                float yw[kSideLines];
                for (int l = 0; l < kSideLines; ++l) yw[l] = ext_.tw[l] * ext_.y[l];
                const float g = gExt_.at (kf);
                float acc[8] = {};
                for (int l = 0; l < kSideLines; ++l) mac8 (acc, hSt_[l], yw[l]);
                for (int s = 0; s < kSpk; ++s) bus[s] += g * acc[(s + 3) % kSpk];
            }

            // the openings' echoes: the raw sound thrown back from outside, one tap per speaker
            echoG_ += (echoT_ - echoG_) * aEcho_;
            if (echoG_ > 1.0e-5f)
            {
                for (int sp = 0; sp < kSpk; ++sp)
                {
                    const float e = HM[(echoHw_ - echoD_[sp]) & m] * ((sp & 1) ? -1.f : 1.f);
                    echoLp_[sp] += (e - echoLp_[sp]) * aEchoLp_;   // outside air takes the highs
                    bus[sp] += echoLp_[sp] * echoG_;
                }
            }

            // decorrelate and write
            const float trim = trim_.at (kf);
            float lfeIn = 0;
            for (int s = 0; s < kSpk; ++s)
            {
                lfeIn += bus[s];
                float x = bus[s];
                for (int k = 0; k < kApN; ++k)   // w[n] = x[n] - g w[n-D], y[n] = g w[n] + w[n-D]
                {
                    float* ring = V + ((size_t) s * kApN + (size_t) k) * (size_t) velLen_;
                    const float g = velA_[s][k], wd = ring[(vw_ - (uint32_t) velP_[s][k]) & velMask_];
                    const float w = x - g * wd;
                    ring[vw_] = w;
                    x = g * w + wd;
                }
                const float o = x * trim;
                out[kSpkCh[s]][off + j] = o;
                peakBlock_[kSpkCh[s]] = std::max (peakBlock_[kSpkCh[s]], std::fabs (o));
            }
            vw_ = (vw_ + 1u) & velMask_;
            if (lfeOn)
            {
                const float o = bq (lfeLp_, lfeIn * 0.37796447f, lfeS1_, lfeS2_) * lfe_.at (kf) * trim;
                out[OutLFE][off + j] = o;
                peakBlock_[OutLFE] = std::max (peakBlock_[OutLFE], std::fabs (o));
            }
            else
                out[OutLFE][off + j] = 0.f;
        }
    }

    //--------------------------------------------------------------------------
    // Fixed (seed-independent) decorrelators, one per speaker: a chain of four Schroeder all-passes (delays 0.9..1.7, 2.1..3.3, 4.1..6.1 and
    // 7.3..10.3 ms, a different set for every speaker, g = +-0.5..0.62). All-passes have a flat magnitude, so they decorrelate the speakers
    // without colouring the tail. (2026-11-20: this was a 30-tap velvet-noise FIR; any sparse FIR has a random, ripply magnitude of its own,
    // which put about 5 dB of fine structure on every tail: the main source of the metallic sound.)
    void buildDecorrelators()
    {
        using namespace detail;
        static const float lo[kApN] = { 0.9f, 2.1f, 4.1f, 7.3f }, span[kApN] = { 0.8f, 1.2f, 2.0f, 3.0f };
        for (int s = 0; s < kSpk; ++s)
            for (int k = 0; k < kApN; ++k)
            {
                const double ms = lo[k] + span[k] * u01 (0x7e11, s, k);
                velP_[s][k] = std::max (2, (int) std::lround (ms * 0.001 * sr_));
                velA_[s][k] = (0.5f + 0.12f * u01 (0x7e13, s, k)) * (sgn (0x7e12, s, k) > 0.f ? 1.f : -1.f);
            }
        // speaker sign taps: distinct Hadamard rows (orthogonal)
        static const int rowsM[kSpk] = { 1, 2, 4, 8, 7, 11, 13 };
        static const int rowsS[kSpk] = { 1, 2, 3, 4, 5, 6, 7 };
        for (int s = 0; s < kSpk; ++s)
        {
            for (int l = 0; l < kMainLines; ++l) hMt_[l][s] = hadamard (rowsM[s], l) * 0.25f;
            for (int l = 0; l < kSideLines; ++l) hSt_[l][s] = hadamard (rowsS[s], l) * 0.35355339f;
        }
    }

    //--------------------------------------------------------------------------
    // Diffuse energy model of the tail (mid band): 4 line groups (x y z axial,
    // oblique) with their own rates exchanging energy at the scatter rate, the
    // chamber coupled through the doorway, the exterior tail after its pre-delay.
    static void computeEdc (const detail::Model& m, View& v)
    {
        float rtMax = std::max ({ m.rt60[0], m.rt60[1], m.rt60[2], m.rtAxis[0], m.rtAxis[1], m.rtAxis[2] });
        const bool coupled = m.chamber && m.k12 > 0.f;
        if (coupled) rtMax = std::max (rtMax, m.rtChamber);
        const bool ext = m.extE0 > 0.f && m.extOut > 0.f;
        if (ext) rtMax = std::max (rtMax, m.rtExterior + m.extPre);
        const float T = std::clamp (2.f * rtMax, 0.2f, 60.f);
        v.edcSeconds = T;
        const double h = (double) T / (kEdcPoints - 1);
        const double rx = detail::kLn60 / std::max (m.rtExterior, 0.05f);
        double rMax = std::max ({ m.rAx[0], m.rAx[1], m.rAx[2], m.rAx[3], m.k12, m.k21 });
        const int sub = std::clamp ((int) std::ceil (rMax * h / 0.05), 4, 512);
        const double dt = h / sub;
        const double mixK = std::exp (-(4.0 / 3.0) * m.scatter * dt);
        double eA[4];
        for (int a = 0; a < 4; ++a) eA[a] = std::exp (-m.rAx[a] * dt);
        const double e2 = std::exp (-m.r2 * dt), ex = std::exp (-rx * dt);
        double Ea[4] = { 0.25, 0.25, 0.25, 0.25 }, E2 = 0, Ex = m.extE0, integ[3] = { 0, 0, 0 };
        double p[kEdcPoints];
        auto power = [&] (double t)
        {
            double s = (Ea[0] + Ea[1] + Ea[2] + Ea[3]) * m.mainOut + E2 * m.chOut;
            if (t >= m.extPre) s += Ex * m.extOut;
            return s;
        };
        p[0] = power (0);
        double t = 0;
        for (int i = 1; i < kEdcPoints; ++i)
            for (int k = 0; k < sub; ++k)
            {
                t += dt;
                const double E1 = Ea[0] + Ea[1] + Ea[2] + Ea[3];
                const double mean = 0.25 * E1;
                for (int a = 0; a < 4; ++a)
                {
                    const double x = mean + (Ea[a] - mean) * mixK;
                    Ea[a] = x * eA[a] + 0.25 * m.k21 * E2 * dt;
                }
                E2 = E2 * e2 + m.k12 * E1 * dt;
                if (t >= m.extPre) Ex *= ex;
                for (int a = 0; a < 3; ++a) integ[a] += Ea[a] * dt;
                if (k == sub - 1) p[i] = power (t);
            }
        const double isum = integ[0] + integ[1] + integ[2];
        for (int a = 0; a < 3; ++a) v.axisWeight[a] = isum > 0 ? (float) (integ[a] / isum) : 1.f / 3.f;
        // Schroeder backward integral (+ analytic tail beyond T at the slowest rate)
        double rMin = std::min ({ m.rAx[0], m.rAx[1], m.rAx[2], m.rAx[3] });
        if (coupled) rMin = std::min (rMin, (double) m.r2);
        if (ext) rMin = std::min (rMin, rx);
        double acc = p[kEdcPoints - 1] / std::max (rMin, 1e-3);
        double e[kEdcPoints];
        for (int i = kEdcPoints - 1; i >= 0; --i)
        {
            if (i < kEdcPoints - 1) acc += 0.5 * (p[i] + p[i + 1]) * h;
            e[i] = acc;
        }
        for (int i = 0; i < kEdcPoints; ++i)
            v.edc[i] = (e[0] > 0 && e[i] > 0) ? std::max (-150.f, (float) (10.0 * std::log10 (e[i] / e[0]))) : -150.f;
    }

    void publishView()
    {
        const float fall = (float) std::pow (10.0, -(viewCounter_ / sr_) * 60.0 / 1.5 / 20.0);
        Snap s;
        s.m = mo_;
        s.openEff = openEff_;
        for (int c = 0; c < kNumOut; ++c)
        {
            peak_[c] = std::max (peak_[c] * fall, peakBlock_[c]); peakBlock_[c] = 0.f;
            if (peak_[c] < 1e-7f) peak_[c] = 0.f;
            s.peakDb[c] = 20.f * std::log10 (std::max (peak_[c], 1e-6f));
        }
        viewCounter_ = 0;
        const uint32_t s0 = seq_.load (std::memory_order_relaxed);
        seq_.store (s0 + 1u, std::memory_order_relaxed);
        std::atomic_thread_fence (std::memory_order_release);
        std::memcpy (&snap_, &s, sizeof (Snap));
        std::atomic_thread_fence (std::memory_order_release);
        seq_.store (s0 + 2u, std::memory_order_release);
    }

    //--------------------------------------------------------------------------
    Params p_;
    bool hasParams_ = false, prepared_ = false, modelDirty_ = true;
    double sr_ = 48000.0, decorSr_ = 0.0;

    detail::Fdn<kMainLines> main_;
    detail::Fdn<kSideLines> ch_, ext_;
    detail::Coefs co_;
    detail::BQ hp250dummy_, apDummy_, lfeLp_;
    float lfeS1_ = 0, lfeS2_ = 0;

    std::vector<float> histL_, histR_, histM_;
    int histLen_ = 0; uint32_t histMask_ = 0, hw_ = 0;
    std::vector<float> velBuf_, injRing_;
    uint32_t irMask_ = 0, irw_ = 0;
    int velLen_ = 0; uint32_t velMask_ = 0, vw_ = 0;
    int   velP_[detail::kSpk][detail::kVelTaps] {};
    float velA_[detail::kSpk][detail::kVelTaps] {};
    float hMt_[kMainLines][8] {}, hSt_[kSideLines][8] {};   // the speaker taps, a line's row of speakers

    float bM_[kMainLines] {}, bL_[kMainLines] {}, bR_[kMainLines] {}, u1_[kMainLines] {}, v1_[kMainLines] {};
    float v2_[kSideLines] {}, u2_[kSideLines] {}, bX_[kSideLines] {};
    InjCfg injCur_, injNext_;
    bool injFading_ = false;
    int64_t injFadeStart_ = 0;
    int injFadeLen_ = 1024;

    // open doors and windows also throw back discrete echoes from outside (1.2): one tap per speaker, each a different delay
    uint32_t echoD_[detail::kSpk] {}, echoHw_ = 0; int echoTy_ = -1;
    float echoT_ = 0.f, echoG_ = 0.f, echoLp_[detail::kSpk] {};
    float inT_ = 1.f, inG_ = 1.f;           // After Masonry: the input's level
    float aEcho_ = 0.002f, aEchoLp_ = 0.45f;   // the echoes' glide and tone, at this sample rate
    float srcT_ = 0.f, srcMix_ = 0.f;   // sound made in the chamber: target and smoothed share
    detail::Ramp gMain_, gCh_, gExt_, extIn_, kap12_, kap21_, trim_, lfe_, stereo_, mixC_, mixS_;
    detail::Ramp* gl_[11] = { &gMain_, &gCh_, &gExt_, &extIn_, &kap12_, &kap21_, &trim_, &lfe_, &stereo_, &mixC_, &mixS_ };
    detail::Ramp wSpk_[detail::kSpk][3];
    float aSmooth_ = 0.1f, aDelay_ = 0.05f;

    float openEff_ = 0.f, extFade_ = 1.f;
    int   extType_ = 0;
    float s2Prev_ = 0.f;

    int64_t sampleCount_ = 0, lastInput_ = 0;
    int k_ = 0;
    bool idle_ = true, chRun_ = false, extRun_ = false;
    sk::room::Modes modes_;
    void updateModes (const Params& q)
    {
        const double sc = q.sizeScale, W = q.roomW * sc, D = q.roomD * sc, H = q.roomH * sc;
        const double open = 0.3 * std::clamp ((double) q.openness, 0.0, 1.0) * 2.0 * (W + D) * H;
        modes_.set (W, D, H, q.srcX * sc, q.srcY * sc, q.srcZ * sc, q.lisX * sc, q.lisY * sc, q.lisZ * sc, q.material, open, q.bassModes);
    }
    int mainQuiet_ = 0, chQuiet_ = 0, extQuiet_ = 0;

    detail::Model mo_ {};
    float peak_[kNumOut] {}, peakBlock_[kNumOut] {};
    int viewCounter_ = 0;
    Snap snap_ {};
    mutable std::atomic<uint32_t> seq_ { 0 };
};

} // namespace hollow
