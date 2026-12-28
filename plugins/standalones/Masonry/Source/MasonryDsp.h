// MasonryDsp.h - Masonry engine: discrete early reflections from a shoebox room
// (image-source model, order 1..3) and a Slapback mode.
// Plain C++17, header-only, no JUCE. Allocation happens only in prepare().
//
// WET ONLY: the engine outputs reflections/echoes only; the dry signal is the
// direct sound and is mixed by the host processor.
//
// OUTPUT: 8 planar channels in KIT order  L R C LFE Ls Rs Lsr Rsr
//   (index 0..7). Ring angles used by the panner (0 = front, + = clockwise/right):
//   C 0, R +30, Rs +90, Rsr +150, Lsr -150, Ls -90, L -30. LFE gets only the
//   optional low-passed lfeSend share (default 0 = exact silence).
//
// PLAN-VIEW AXES (metres, all positions inside the room):
//   x : West -> East   (x = 0 is the West wall,  x = roomW the East wall)
//   y : North -> South (y = 0 is the North wall, y = roomD the South wall)
//   z : floor -> ceiling (z = 0 floor, z = roomH ceiling)
//   Drawn as a plan with North at the top, y grows DOWN the screen. The
//   listener always faces North (towards -y): "front" = up on the plan,
//   East (+x) = listener's right, South (+y) = behind.
//   Azimuths: 0 = front, +90 = right (East), -90 = left (West), 180 = behind.
//
// Surfaces / material slots: 0 West, 1 East, 2 North, 3 South, 4 Floor, 5 Ceiling.
//
// ELEVATION: a tap whose arrival direction is steep (floor/ceiling bounces)
// is panned with a blend of its horizontal pair and an even spread over the
// ring (fully even when straight overhead/below, pair-only at <= 60 degrees
// from horizontal) and gets level x (0.85 + 0.15 * cos(elevation)), i.e. at
// most -1.4 dB.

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

namespace masonry
{

constexpr int   kMaxTaps       = 96;      // max room taps rendered (strongest kept) and in View
constexpr int   kNumOut        = 8;
constexpr float kSpeedOfSound  = 343.0f;  // m/s

// Output channel indices (kit order)
enum OutCh { OutL = 0, OutR = 1, OutC = 2, OutLFE = 3, OutLs = 4, OutRs = 5, OutLsr = 6, OutRsr = 7 };
enum Surface { West = 0, East = 1, North = 2, South = 3, Floor = 4, Ceiling = 5 };
enum Mode { ModeRoom = 0, ModeSlapback = 1 };
enum MoveMode { MoveStill = 0, MoveLine = 1, MoveOrbit = 2, MoveFigure8 = 3, MovePath = 4 };
enum Material { MatStone = 0, MatWood, MatPlaster, MatTapestry, MatGlass, MatFlagstone,
                MatVaultedStone, MatOpenAir, MatCarpet, MatMetal, MatEarth, MatWater, kNumMaterials };

//==============================================================================
struct Params
{
    // ---------- shared (both modes) ----------
    int   mode          = 0;      // 0 = Room, 1 = Slapback. Change = 20 ms crossfade.
    float preDelayMs    = 0.0f;   // 0..250 ms, added to every tap / echo
    float trimDb        = 0.0f;   // -24..+12 dB output trim
    float lfeSend       = 0.0f;   // 0..1: share of the 120 Hz low-passed wet sum sent to LFE (0 = LFE silent)
    int   useCentre     = 1;      // 0/1: 1 = pan through C, 0 = front taps use a phantom centre between L and R

    // ---------- Room mode ----------
    float roomW = 12.0f;          // 2..60 m (x, West-East)
    float roomD = 9.0f;           // 2..60 m (y, North-South)
    float roomH = 4.0f;           // 2..30 m (z)
    float srcX = 6.0f, srcY = 3.0f, srcZ = 1.6f;   // m, source (Still position; Orbit/Figure-8 centre; srcZ = height for all motion modes)
    float lisX = 6.0f, lisY = 6.0f, lisZ = 1.6f;   // m, listener (faces North / -y)
    float sizeScale     = 1.0f;   // 0.25..4: scales the whole scene (room + all positions/lengths) about the origin corner
    float distScale     = 1.0f;   // 0.25..4: scales the source-listener offset (after Size), then clamps inside the room
    float fadeOutMs     = 400.0f; // 10..3000 ms: tail window on EXCESS delay (pre-delay not counted):
                                  //   full level up to fadeOut/2, raised-cosine taper to zero at fadeOut
    float reflectPct    = 100.0f; // 0..200 %: reflection level
    // 1.7: artistic controls on top of the geometry (all neutral at their defaults)
    float exaggerate    = 0.0f;   // 0..1: lifts the quiet reflections most and everything a little, so the room is more obvious than physics says
    float brightness    = 0.0f;   // -100..100: darker .. brighter reflections (moves every tap's low-pass cutoff by up to a factor 2.8)
    float giant         = 1.0f;   // 1..10: stretches every reflection's excess delay, so the same room sounds that many times bigger (the tail window stays as set)
    float character     = 0.0f;   // 0..1: the materials as measured (0) to as a game would have them (SkRoom.h)
    float bassModes     = 0.0f;   // 1.24: 0..2, the room's own bass resonances (SkRoomModes.h); 0 = off, as before
    float roomLevel     = 1.0f;   // 1.28: 0..1, the level of all that Room makes (reflections and Bass Modes), after every other control; 1 = as before (SkRoomLevel.h)
    float diffuse       = 0.3f;   // 0..1: seeded per-tap delay/level jitter + sparse micro-taps on order 1-2 taps
    int   seed          = 1;      // any int. 0 = exact geometry (no wall jitter); != 0 = walls jittered up to +-1.5 % each (dims up to ~3 %)
    int   material[6]   = { MatPlaster, MatPlaster, MatPlaster, MatPlaster, MatFlagstone, MatWood }; // W E N S Floor Ceiling, 0..numMaterials()-1
    int   maxOrder      = 4;      // 1..4 image-source order (4 by default, a denser early field)
    int   physical      = 1;      // 1: the surfaces come from the shared absorption table (SkRoom.h), as Hollow and Atlas use; 0: the classic, deader surfaces
    int   stereoSources = 0;      // 0: (L+R)/2 one source. 1: L and R are two sources 1 m apart along x (L at x-0.5, R at x+0.5)

    // Moving source (Room mode)
    int   moveMode      = 0;      // 0 Still, 1 Line (A<->B), 2 Orbit (about srcX,srcY), 3 Figure-8 (about srcX,srcY), 4 Path (fixed closed curve about the room centre)
    float moveSpeed     = 2.0f;   // 0.1..40 m/s average speed along the path (scene metres, after Size, before Distance)
    int   moveLoop      = 1;      // 1 loop (Line ping-pongs), 0 one pass then stop (Line stops at B, others after one lap)
    float lineAx = 3.0f, lineAy = 3.0f, lineBx = 9.0f, lineBy = 3.0f;  // m, Line end points (height = srcZ)
    float orbitRadius   = 2.0f;   // 0.1..30 m: Orbit radius / Figure-8 half-width
    float pathScale     = 0.8f;   // 0.1..1: Path curve size as a fraction of the room
    int   doppler       = 0;      // 0: delay glide rate-limited to 0.5 % (<= ~9 cents), large lags crossfade; 1: physical Doppler

    // ---------- Slapback mode ----------
    float slapDistM     = 25.0f;  // 2..170 m wall distance -> echo time 2*d/c
    int   slapSync      = 0;      // 0/1: use slapNote at the host tempo instead of slapDistM
    int   slapNote      = 4;      // 0..11: 1/16T 1/16 1/16D 1/8T 1/8 1/8D 1/4T 1/4 1/4D 1/2T 1/2 1/2D (max 4 s)
    float slapLevelDb   = -3.0f;  // -60..+6 dB, first echo
    float slapRepeats   = 1.0f;   // 0..6: repeats after the first echo; feedback = 10^(-1.5/repeats)
                                  //   (repeat number `repeats` sits at -30 dB; 0 = single echo; 6 -> fb 0.56)
    float slapToneHz    = 6000.f; // 1000..16000 Hz one-pole LP per pass (plus 120 Hz HP per pass)
    float slapWidth     = 0.5f;   // 0..1: echoes alternate L/R and walk round the ring (0 = all centre)
    int   slap2On       = 0;      // 0/1 second wall
    float slap2DistM    = 60.0f;  // 2..170 m
    float slap2LevelDb  = -9.0f;  // -60..+6 dB
};

struct Tap
{
    float delayMs;    // total delay incl. pre-delay
    float levelDb;    // relative to the direct sound (incl. reflect level, fade window, materials)
    float angleDeg;   // azimuth of arrival, -180..180, 0 front, +90 right
    int   surface;    // -1 = slapback echo; 0..5 first-order wall (W E N S Floor Ceiling); 6 = 2nd/3rd order
    int   order;      // image order 1..3 (slapback: echo number 1..7)
};

struct View
{
    float srcX, srcY, srcZ;          // current (moving) source, after Size/Distance/clamp (centre of the pair in stereoSources)
    float lisX, lisY, lisZ;
    float roomW, roomD, roomH;       // after Size (nominal, without seed jitter)
    int   numTaps;
    Tap   taps[kMaxTaps];            // sorted by delay
    float firstReflectionMs;         // earliest listed tap delay (0 if none)
    float directMs;                  // time of flight of the direct sound (informative; not rendered)
    float slapMs;                    // slapback echo time (wall 1), without pre-delay
    float outPeakDb[8];              // per output channel, kit order, peak with ~1.5 s fall
};

//==============================================================================
namespace detail
{
    constexpr float kPi = 3.14159265358979f;

    // Per surface: pressure reflectance per bounce, a one-pole low-pass cutoff per bounce (soft surfaces lose the highs),
    // a one-pole high-pass per bounce (panel / pane surfaces lose the bass) and a scatter (0..1, 0.5 = Stone) that scales how
    // much a wall smears its reflection with the diffuse micro-echoes. (1.5: wider spread so each material is plainly audible.)
    struct MaterialInfo { const char* name; float reflectance; float cutoffHz; float hpHz; float scatter; };
    inline const MaterialInfo& material (int i)
    {
        static const MaterialInfo t[kNumMaterials] = {
            { "Stone",         0.92f,  8000.f,   0.f, 0.50f },
            { "Wood",          0.66f,  3200.f, 140.f, 0.60f },
            { "Plaster",       0.84f,  6000.f,   0.f, 0.35f },
            { "Tapestry",      0.22f,   700.f,   0.f, 0.90f },
            { "Glass",         0.90f, 14000.f, 260.f, 0.10f },
            { "Flagstone",     0.90f,  7000.f,   0.f, 0.60f },
            { "Vaulted stone", 0.95f,  6000.f,   0.f, 0.30f },
            { "Open air",      0.55f,  3000.f,   0.f, 0.80f },   // (1.4: a far wall, buildings, trees or a cliff: a faint dull echo, see computeRoomTargets)
            { "Carpet",        0.16f,   600.f,   0.f, 0.90f },
            { "Metal",         1.00f, 20000.f,   0.f, 0.05f },
            { "Earth",         0.42f,  1400.f,   0.f, 0.80f },
            { "Water",         0.95f, 11000.f,   0.f, 0.10f },
        };
        return t[std::clamp (i, 0, kNumMaterials - 1)];
    }

    // the share of a reflection a wall scatters (stone 0.10, wood 0.30, plaster 0.20, tapestry and carpet 0.70, glass and metal 0.05), a first guess
    constexpr float kPhysScatter[12] = { 0.10f, 0.30f, 0.20f, 0.70f, 0.05f, 0.15f, 0.08f, 0.0f, 0.70f, 0.05f, 0.60f, 0.05f };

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

    struct Img { int n[3]; int order; int hits[6]; int surface; };
    constexpr int kNumImg = 128;      // all images with |nx|+|ny|+|nz| in 1..4 (62 in orders 1..3, 66 in order 4)
    constexpr int kNumImgLow = 24;    // orders 1..2 (first in the table)

    struct ImgTable
    {
        Img img[kNumImg];
        ImgTable()
        {
            int c = 0;
            for (int ord = 1; ord <= 4; ++ord)
                for (int nx = -4; nx <= 4; ++nx)
                    for (int ny = -4; ny <= 4; ++ny)
                        for (int nz = -4; nz <= 4; ++nz)
                        {
                            if (std::abs (nx) + std::abs (ny) + std::abs (nz) != ord) continue;
                            Img& m = img[c++];
                            m.n[0] = nx; m.n[1] = ny; m.n[2] = nz; m.order = ord;
                            const int nn[3] = { nx, ny, nz };
                            for (int a = 0; a < 3; ++a)
                            {
                                const int an = std::abs (nn[a]);
                                const int big = (an + 1) / 2, small = an / 2;
                                // n > 0 hits the high wall (E/S/ceiling) first
                                m.hits[2 * a]     = nn[a] > 0 ? small : big;   // low wall: W, N, Floor
                                m.hits[2 * a + 1] = nn[a] > 0 ? big : small;   // high wall: E, S, Ceiling
                            }
                            m.surface = 6;
                            if (ord == 1)
                                for (int w = 0; w < 6; ++w) if (m.hits[w]) m.surface = w;
                        }
        }
    };
    inline const ImgTable& images() { static const ImgTable t; return t; }

    // image coordinate along one axis, walls at lo/hi, source at s, index n
    inline float imgCoord (float lo, float hi, float s, int n)
    {
        const float L = hi - lo, rel = s - lo;
        return (n % 2 == 0) ? lo + (float) n * L + rel : lo + (float) (n + 1) * L - rel;
    }

    // ring index -> output channel; ring angles clockwise from front
    constexpr int   kRingOut[7] = { OutC, OutR, OutRs, OutRsr, OutLsr, OutLs, OutL };
    constexpr float kRingAng[8] = { 0.f, 30.f, 90.f, 150.f, 210.f, 270.f, 330.f, 360.f };

    // Pairwise constant-power pan around the 7-speaker ring (fraction normalised
    // to each pair's angular gap, so the 30-degree front pairs and 60-degree side/
    // rear pairs behave alike). h = cos(elevation) blends towards an even spread.
    inline void panRing (float azDeg, float h, bool useC, float* g)
    {
        for (int k = 0; k < 7; ++k) g[k] = 0.f;
        float a = std::fmod (azDeg, 360.f);
        if (a < 0.f) a += 360.f;
        if (! (a >= 0.f && a < 360.f)) a = 0.f;
        int k0, k1; float a0, a1;
        if (useC)
        {
            int k = 0;
            while (k < 6 && a >= kRingAng[k + 1]) ++k;
            k0 = k; k1 = (k + 1) % 7; a0 = kRingAng[k]; a1 = kRingAng[k + 1];
        }
        else if (a >= 330.f || a < 30.f)
        {
            k0 = 6; k1 = 1; a0 = 330.f; a1 = 390.f;
            if (a < 30.f) a += 360.f;
        }
        else
        {
            int k = 1;
            while (k < 5 && a >= kRingAng[k + 1]) ++k;
            k0 = k; k1 = k + 1; a0 = kRingAng[k]; a1 = kRingAng[k + 1];
        }
        const float f = std::clamp ((a - a0) / (a1 - a0), 0.f, 1.f);
        g[k0] = std::cos (f * kPi * 0.5f);
        g[k1] += std::sin (f * kPi * 0.5f);
        const float wp = std::min (1.f, 2.f * std::max (0.f, h));
        if (wp < 1.f)
        {
            const float u = useC ? 0.37796447f : 0.40824829f;  // 1/sqrt(7), 1/sqrt(6)
            float ss = 0.f;
            for (int k = 0; k < 7; ++k)
            {
                if (! useC && k == 0) continue;
                g[k] = wp * g[k] + (1.f - wp) * u;
                ss += g[k] * g[k];
            }
            const float nrm = 1.f / std::sqrt (std::max (ss, 1e-12f));
            for (int k = 0; k < 7; ++k) g[k] *= nrm;
        }
    }

    inline float fadeWindow (float exMs, float F)
    {
        const float h = 0.5f * F;
        if (exMs <= h) return 1.f;
        if (exMs >= F) return 0.f;
        return 0.5f * (1.f + std::cos (kPi * (exMs - h) / h));
    }

    inline float dbToLin (float db) { return std::pow (10.f, db * 0.05f); }

    inline float fin (float v, float def, float lo, float hi)
    {
        if (! std::isfinite (v)) v = def;
        return std::clamp (v, lo, hi);
    }

    // unit lemniscate (x = sin t, y = sin t cos t) perimeter
    inline double fig8UnitPerimeter()
    {
        static const double per = [] {
            double s = 0, px = 0, py = 0;
            const int N = 4096;
            for (int i = 1; i <= N; ++i)
            {
                const double t = 2.0 * 3.14159265358979323846 * i / N;
                const double x = std::sin (t), y = std::sin (t) * std::cos (t);
                s += std::hypot (x - px, y - py); px = x; py = y;
            }
            return s;
        }();
        return per;
    }
} // namespace detail

//==============================================================================
class Engine
{
public:
    Engine() { detail::images(); detail::fig8UnitPerimeter(); }

    static const char* materialName (int i)        { return detail::material (i).name; }
    static int         numMaterials()              { return kNumMaterials; }
    static float       materialReflectance (int i) { return detail::material (i).reflectance; }
    static float       materialCutoffHz (int i)    { return detail::material (i).cutoffHz; }
    static int         numSlapNotes()              { return 12; }
    static const char* slapNoteName (int i)
    {
        static const char* n[12] = { "1/16T", "1/16", "1/16D", "1/8T", "1/8", "1/8D",
                                     "1/4T", "1/4", "1/4D", "1/2T", "1/2", "1/2D" };
        return n[std::clamp (i, 0, 11)];
    }
    static double slapNoteBeats (int i)
    {
        static const double b[12] = { 0.25 * 2 / 3, 0.25, 0.375, 0.5 * 2 / 3, 0.5, 0.75,
                                      2.0 / 3, 1.0, 1.5, 4.0 / 3, 2.0, 3.0 };
        return b[std::clamp (i, 0, 11)];
    }

    int getLatencySamples() const { return 0; }

    // Seconds from an input to the last thing the engine plays for these settings (the host's tail length).
    static double tailSeconds (const Params& p, double bpm)
    {
        const double pre = std::clamp ((double) p.preDelayMs, 0.0, 250.0) * 0.001;
        if (p.mode == ModeSlapback)
        {
            const double t1 = p.slapSync ? slapNoteBeats (p.slapNote) * 60.0 / std::clamp (bpm, 20.0, 999.0) : 2.0 * p.slapDistM / kSpeedOfSound;
            const double t2 = p.slap2On ? 2.0 * p.slap2DistM / kSpeedOfSound : 0.0;
            const double n = p.slapRepeats > 0.0f ? 7.0 : 1.0;
            return std::clamp (pre + n * std::clamp (std::max (t1, t2), 0.002, 4.0) + 0.1, 0.2, 11.0);
        }
        return std::clamp (pre + p.fadeOutMs * 0.001 * std::max (1.0f, p.giant) + 0.1, 0.2, 11.0);
    }

    //--------------------------------------------------------------------------
    void prepare (double sampleRate, int /*maxBlock*/)
    {
        sr_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
        modes_.prepare (sr_);
        const size_t need = (size_t) std::ceil (7.4 * sr_) + 16;   // seven echoes off a wall 170 m away end at 6.94 s, plus 250 ms of pre-delay (2026-12-22: it was 4.6 s and the last echoes piled up at its end)
        size_t n = 1;
        while (n < need) n <<= 1;
        for (auto& l : line_) l.assign (n, 0.f);
        mask_ = (uint32_t) (n - 1);
        maxDelay_ = (double) (n - 16);
        shLo_ = sk::room::onePole (sk::room::kShelfLoHz, sr_); shHi_ = sk::room::onePole (sk::room::kShelfHiHz, sr_);
        geomEvery_ = std::max (1, (int) std::lround (0.0025 * sr_ / P));
        prepared_ = true;
        reset();
    }

    void reset()
    {
        for (auto& l : line_) std::fill (l.begin(), l.end(), 0.f);
        modes_.reset();
        w_ = 0; pos_ = 0; geomCount_ = 0;
        for (auto& s : slots_) { s = Slot{}; }
        for (int i = 0; i < kNumSlots; ++i) slots_[i].line = slotLine (i);
        std::fill (std::begin (selected_), std::end (selected_), false);
        roomFadeE_ = p_.mode == ModeRoom ? 1.f : 0.f;
        slapFadeE_ = 1.f - roomFadeE_;
        trimE_ = detail::dbToLin (p_.trimDb);
        lfeE_ = p_.lfeSend;
        lfeZ1_ = lfeZ2_ = 0.f;
        std::fill (std::begin (peak_), std::end (peak_), 0.f);
        restartMotion();
        dirty_ = true; snap_ = true;
        viewCounter_ = 1 << 30;
        computeAllTargets();
        publishView();
    }

    void setParams (const Params& in)
    {
        using detail::fin;
        Params q = in;
        q.mode       = q.mode == 1 ? 1 : 0;
        q.preDelayMs = fin (q.preDelayMs, 0.f, 0.f, 250.f);
        q.trimDb     = fin (q.trimDb, 0.f, -24.f, 12.f);
        q.lfeSend    = fin (q.lfeSend, 0.f, 0.f, 1.f);
        q.useCentre  = q.useCentre ? 1 : 0;
        q.roomW = fin (q.roomW, 12.f, 2.f, 60.f);
        q.roomD = fin (q.roomD, 9.f, 2.f, 60.f);
        q.roomH = fin (q.roomH, 4.f, 2.f, 30.f);
        q.srcX = fin (q.srcX, 6.f, 0.f, q.roomW); q.srcY = fin (q.srcY, 3.f, 0.f, q.roomD); q.srcZ = fin (q.srcZ, 1.6f, 0.f, q.roomH);
        q.lisX = fin (q.lisX, 6.f, 0.f, q.roomW); q.lisY = fin (q.lisY, 6.f, 0.f, q.roomD); q.lisZ = fin (q.lisZ, 1.6f, 0.f, q.roomH);
        q.sizeScale  = fin (q.sizeScale, 1.f, 0.25f, 4.f);
        q.distScale  = fin (q.distScale, 1.f, 0.25f, 4.f);
        q.fadeOutMs  = fin (q.fadeOutMs, 400.f, 10.f, 3000.f);
        q.reflectPct = fin (q.reflectPct, 100.f, 0.f, 200.f);
        q.exaggerate = fin (q.exaggerate, 0.f, 0.f, 1.f);
        q.brightness = fin (q.brightness, 0.f, -100.f, 100.f);
        q.giant = fin (q.giant, 1.f, 1.f, 10.f);
        q.bassModes = fin (q.bassModes, 0.f, 0.f, 2.f);
        q.roomLevel = fin (q.roomLevel, 1.f, 0.f, 1.f);
        q.character = fin (q.character, 0.f, 0.f, 1.f);
        q.diffuse    = fin (q.diffuse, 0.f, 0.f, 1.f);
        for (int& m : q.material) m = std::clamp (m, 0, kNumMaterials - 1);
        q.maxOrder      = std::clamp (q.maxOrder, 1, 4);
        q.physical      = q.physical ? 1 : 0;
        q.stereoSources = q.stereoSources ? 1 : 0;
        q.moveMode    = std::clamp (q.moveMode, 0, 4);
        q.moveSpeed   = fin (q.moveSpeed, 2.f, 0.1f, 40.f);
        q.moveLoop    = q.moveLoop ? 1 : 0;
        q.lineAx = fin (q.lineAx, 3.f, 0.f, q.roomW); q.lineAy = fin (q.lineAy, 3.f, 0.f, q.roomD);
        q.lineBx = fin (q.lineBx, 9.f, 0.f, q.roomW); q.lineBy = fin (q.lineBy, 3.f, 0.f, q.roomD);
        q.orbitRadius = fin (q.orbitRadius, 2.f, 0.1f, 30.f);
        q.pathScale   = fin (q.pathScale, 0.8f, 0.1f, 1.f);
        q.doppler     = q.doppler ? 1 : 0;
        q.slapDistM    = fin (q.slapDistM, 25.f, 2.f, 170.f);
        q.slapSync     = q.slapSync ? 1 : 0;
        q.slapNote     = std::clamp (q.slapNote, 0, 11);
        q.slapLevelDb  = fin (q.slapLevelDb, -3.f, -60.f, 6.f);
        q.slapRepeats  = fin (q.slapRepeats, 1.f, 0.f, 6.f);
        q.slapToneHz   = fin (q.slapToneHz, 6000.f, 1000.f, 16000.f);
        q.slapWidth    = fin (q.slapWidth, 0.5f, 0.f, 1.f);
        q.slap2On      = q.slap2On ? 1 : 0;
        q.slap2DistM   = fin (q.slap2DistM, 60.f, 2.f, 170.f);
        q.slap2LevelDb = fin (q.slap2LevelDb, -9.f, -60.f, 6.f);

        if (std::memcmp (&q, &p_, sizeof (Params)) != 0)
        {
            if (q.moveMode != p_.moveMode || (q.moveLoop && ! p_.moveLoop)) restartMotion();
            p_ = q;
            dirty_ = true;
        }
        const double sc = p_.sizeScale;   // the bass resonances: the room modes only (a slapback wall has none)
        modes_.set (p_.roomW * sc, p_.roomD * sc, p_.roomH * sc, p_.srcX * sc, p_.srcY * sc, p_.srcZ * sc, p_.lisX * sc, p_.lisY * sc, p_.lisZ * sc,
                    p_.material, 0.0, p_.mode == ModeRoom ? p_.bassModes : 0.0);
    }

    void setTransport (double bpm, bool playing)
    {
        if (std::isfinite (bpm) && bpm > 1.0 && std::clamp (bpm, 20.0, 999.0) != bpm_)
        {
            bpm_ = std::clamp (bpm, 20.0, 999.0);
            if (p_.slapSync) dirty_ = true;
        }
        if (playing && ! playing_) restartMotion();
        playing_ = playing;
    }

    // out[0..7] planar, kit order. inR may be nullptr (mono). Each 64-sample control
    // period's input is copied before its output is written, so in-place is tolerated.
    void process (const float* inL, const float* inR, float* const* out, int n)
    {
        if (! prepared_ || n <= 0)
        {
            for (int c = 0; c < kNumOut; ++c) if (out[c]) std::fill (out[c], out[c] + std::max (n, 0), 0.f);
            return;
        }
        if (! inR) inR = inL;
        float* lm = line_[0].data(); float* ll = line_[1].data(); float* lr = line_[2].data();
        int done = 0;
        while (done < n)
        {
            if (pos_ == 0) controlPeriod();
            const int len = std::min (P - pos_, n - done);

            for (int i = 0; i < len; ++i)
            {
                float l = inL[done + i], r = inR[done + i];
                if (! std::isfinite (l)) l = 0.f;
                if (! std::isfinite (r)) r = 0.f;
                const uint32_t idx = (w_ + (uint32_t) i) & mask_;
                ll[idx] = l; lr[idx] = r; lm[idx] = 0.5f * (l + r);
            }

            for (int k = 0; k < 7; ++k) std::fill (acc_[k], acc_[k] + len, 0.f);
            for (int a = 0; a < numActive_; ++a)
            {
                Slot& s = slots_[active_[a]];
                const bool room = s.group == 0;
                const float fs = room ? roomFadeS_ : slapFadeS_, fe = room ? roomFadeE_ : slapFadeE_;
                renderSlot (s, pos_, len, fs, fe);
            }

            // output: trim, LFE, peaks
            const float invP = 1.f / (float) P;
            for (int k = 0; k < 7; ++k)
            {
                float* o = out[detail::kRingOut[k]] + done;
                const float* ac = acc_[k];
                float pk = 0.f;
                for (int i = 0; i < len; ++i)
                {
                    const float t = (float) (pos_ + i + 1) * invP;
                    const float y = ac[i] * (trimS_ + (trimE_ - trimS_) * t);
                    o[i] = y;
                    pk = std::max (pk, std::fabs (y));
                }
                peakBlock_[detail::kRingOut[k]] = std::max (peakBlock_[detail::kRingOut[k]], pk);
            }
            float* lo = out[OutLFE] + done;
            if (lfeS_ == 0.f && lfeE_ == 0.f)
            {
                std::fill (lo, lo + len, 0.f);
                lfeZ1_ = lfeZ2_ = 0.f;
            }
            else
            {
                float pk = 0.f;
                for (int i = 0; i < len; ++i)
                {
                    float sum = 0.f;
                    for (int k = 0; k < 7; ++k) sum += acc_[k][i];
                    lfeZ1_ += lfeA_ * (sum - lfeZ1_);
                    lfeZ2_ += lfeA_ * (lfeZ1_ - lfeZ2_);
                    const float t = (float) (pos_ + i + 1) * invP;
                    const float y = lfeZ2_ * 0.5f * (lfeS_ + (lfeE_ - lfeS_) * t) * (trimS_ + (trimE_ - trimS_) * t);
                    lo[i] = y;
                    pk = std::max (pk, std::fabs (y));
                }
                peakBlock_[OutLFE] = std::max (peakBlock_[OutLFE], pk);
            }

            if (modes_.active())
            {
                float mono[P];
                for (int i = 0; i < len; ++i) mono[i] = lm[(w_ + (uint32_t) i) & mask_];
                modes_.process (mono, out[0] + done, out[1] + done, len, trimE_ * roomLvlE_);
            }

            w_ += (uint32_t) len;
            pos_ += len;
            if (pos_ >= P) pos_ = 0;
            done += len;
        }

        // meters + view snapshot (~60 Hz)
        const float fall = (float) std::pow (0.001, (double) n / (1.5 * sr_));
        for (int c = 0; c < kNumOut; ++c) { peak_[c] = std::max (peak_[c] * fall, peakBlock_[c]); peakBlock_[c] = 0.f; }
        viewCounter_ += n;
        if (viewCounter_ >= (int) (sr_ / 60.0)) publishView();
    }

    // Any thread (seqlock snapshot, updated ~60x per second of processed audio).
    void fillView (View& v) const
    {
        for (int tries = 0; tries < 64; ++tries)
        {
            const uint32_t s1 = seq_.load (std::memory_order_acquire);
            if (s1 & 1u) continue;
            std::memcpy (&v, &snapView_, sizeof (View));
            std::atomic_thread_fence (std::memory_order_acquire);
            if (seq_.load (std::memory_order_relaxed) == s1) return;
        }
        std::memcpy (&v, &snapView_, sizeof (View)); // give up waiting; very unlikely
    }

private:
    static constexpr int P = 64;                         // control period (samples)
    static constexpr int kRoomMain = 3 * detail::kNumImg; // banks: 0 mono, 1 L, 2 R
    static constexpr int kSlapBase = kRoomMain;
    static constexpr int kSlap = 14;                     // 2 walls x 7 echoes
    static constexpr int kNumSlots = kSlapBase + kSlap;

    struct Slot
    {
        // targets
        double tDelay = 2.0; float tGain = 0.f; float tPan[7] = {}; float tLp = 1.f, tHp = 0.f;
        // period start/end state
        double dAs = 2.0, dAe = 2.0, dBs = 2.0, dBe = 2.0, dAm = 2.0, dBm = 2.0, offM = 0.0;  // *m = first smoothing stage
        float xfs = -1.f, xfe = -1.f;
        float gs = 0.f, ge = 0.f;
        float ps[7] = {}, pe[7] = {};
        float lp = 1.f, lpS = 1.f, hp = 0.f, zLp = 0.f, zHp = 0.f;   // lp ramps lpS -> lp per sample
        float gm = 0.f, pm[7] = {}, lpm = 1.f, hpm = 0.f, mixM = 0.f;   // first smoothing stage (two-pole smoothing: no slope jumps)
        // diffusion micro-read (room taps): offset (samples) and relative level
        double tOff = 0.0, offS = 0.0, offE = 0.0; float tMix = 0.f, mixS = 0.f, mixE = 0.f;
        float tSh[3] = { 1.f, 0.f, 0.f }, shS[3] = { 1.f, 0.f, 0.f }, shE[3] = { 1.f, 0.f, 0.f }, shM[3] = { 1.f, 0.f, 0.f }, zShL = 0.f, zShH = 0.f;   // physical surfaces: two shelves (sk::room::fitShelves)
        int line = 0, group = 0;
    };
    struct DelayCfg { double k; double maxStep; double jump; };

    static int slotLine (int i)
    {
        if (i < kRoomMain) return i / detail::kNumImg;
        return 0;
    }

    //--------------------------------------------------------------------------
    void restartMotion() { motPhase_ = 0.0; motStopped_ = false; }

    double motionPerimeter() const
    {
        const float S = p_.sizeScale;
        switch (p_.moveMode)
        {
            case MoveLine:    return std::hypot ((double) (p_.lineBx - p_.lineAx), (double) (p_.lineBy - p_.lineAy)) * S;
            case MoveOrbit:   return 2.0 * 3.14159265358979 * p_.orbitRadius * S;
            case MoveFigure8: return detail::fig8UnitPerimeter() * p_.orbitRadius * S;
            case MovePath:    return pathPerim_;
            default:          return 1.0;
        }
    }

    void pathPoint (double th, float* o) const
    {
        const float S = p_.sizeScale;
        const double W = p_.roomW * S, D = p_.roomD * S, H = p_.roomH * S;
        const double ax = p_.pathScale * 0.45 * W, ay = p_.pathScale * 0.45 * D;
        o[0] = (float) (0.5 * W + ax * (0.75 * std::sin (th) + 0.25 * std::sin (2.0 * th)));
        o[1] = (float) (0.5 * D - ay * (0.7 * std::cos (th) + 0.3 * std::sin (3.0 * th)));
        o[2] = (float) (p_.srcZ * S + 0.15 * H * p_.pathScale * std::sin (th));
    }

    void motionPosition (float* o) const   // scene coords (after Size, before Distance)
    {
        const float S = p_.sizeScale;
        const float cx = p_.srcX * S, cy = p_.srcY * S, cz = p_.srcZ * S;
        o[0] = cx; o[1] = cy; o[2] = cz;
        const double th = motPhase_;
        switch (p_.moveMode)
        {
            case MoveLine:
            {
                const float ax = p_.lineAx * S, ay = p_.lineAy * S, bx = p_.lineBx * S, by = p_.lineBy * S;
                const double L = std::hypot ((double) (bx - ax), (double) (by - ay));
                double u = 0.0;
                if (L > 1e-3)
                {
                    if (p_.moveLoop) { const double m = std::fmod (motPhase_, 2.0 * L); u = m <= L ? m / L : 2.0 - m / L; }
                    else u = std::min (motPhase_ / L, 1.0);
                }
                o[0] = (float) (ax + (bx - ax) * u); o[1] = (float) (ay + (by - ay) * u);
                break;
            }
            case MoveOrbit:
            {
                const double r = p_.orbitRadius * S;
                o[0] = (float) (cx + r * std::sin (th)); o[1] = (float) (cy - r * std::cos (th));
                break;
            }
            case MoveFigure8:
            {
                const double r = p_.orbitRadius * S;
                o[0] = (float) (cx + r * std::sin (th)); o[1] = (float) (cy - r * std::sin (th) * std::cos (th));
                break;
            }
            case MovePath: pathPoint (th, o); break;
            default: break;
        }
    }

    // returns true while moving
    bool advanceMotion (int nSamples)
    {
        if (p_.moveMode == MoveStill || motStopped_) return false;
        const double dist = p_.moveSpeed * nSamples / sr_;
        const double per = std::max (1e-4, motionPerimeter());
        const double twoPi = 2.0 * 3.14159265358979323846;
        if (p_.moveMode == MoveLine)
        {
            motPhase_ += dist;
            if (p_.moveLoop) motPhase_ = std::fmod (motPhase_, 2.0 * per);
            else if (motPhase_ >= per) { motPhase_ = per; motStopped_ = true; }
        }
        else
        {
            motPhase_ += twoPi * dist / per;
            if (p_.moveLoop) { if (motPhase_ >= twoPi) motPhase_ = std::fmod (motPhase_, twoPi); }
            else if (motPhase_ >= twoPi) { motPhase_ = twoPi; motStopped_ = true; }
        }
        return true;
    }

    //--------------------------------------------------------------------------
    void regenRandoms()
    {
        using detail::urand;
        const int sd = p_.seed;
        for (int i = 0; i < kRoomMain; ++i) { uD_[i] = urand (sd, 1, i); uL_[i] = urand (sd, 2, i); }
        for (int i = 0; i < kRoomMain; ++i) { uMo_[i] = urand (sd, 3, i); uMl_[i] = urand (sd, 4, i); }
        for (int w = 0; w < 6; ++w) wallJit_[w] = sd == 0 ? 0.f : urand (sd, 6, w);
        seedCached_ = sd;
    }

    float lpCoef (float invFc2) const
    {
        if (invFc2 <= 0.f) return 1.f;
        const float fc = 1.f / std::sqrt (invFc2);
        if (fc >= 0.45f * (float) sr_) return 1.f;
        return 1.f - std::exp (-2.f * detail::kPi * fc / (float) sr_);
    }
    float hpCoef (float fc) const { return (float) (1.0 - std::exp (-2.0 * 3.14159265358979 * fc / sr_)); }
    double msToSamples (double ms) const { return std::clamp (ms * 0.001 * sr_, 2.0, maxDelay_); }

    void computeAllTargets()
    {
        if (seedCached_ != p_.seed) regenRandoms();
        if (p_.moveMode == MovePath)
        {
            double s = 0; float a[3], b[3];
            pathPoint (0.0, a);
            for (int i = 1; i <= 256; ++i)
            {
                pathPoint (2.0 * 3.14159265358979323846 * i / 256, b);
                s += std::sqrt ((double) (b[0] - a[0]) * (b[0] - a[0]) + (double) (b[1] - a[1]) * (b[1] - a[1]) + (double) (b[2] - a[2]) * (b[2] - a[2]));
                std::memcpy (a, b, sizeof a);
            }
            pathPerim_ = std::max (s, 1e-3);
        }
        // per-image material constants and diffusion level jitter (change only on param edits)
        float refl[6], ifc[6], ihp[6], scat[6];
        bool shelved[6] = {}, refit = shelfPhysical_ != p_.physical || shelfSr_ != sr_ || shelfChar_ != p_.character;   // the shelves are fitted again only when a surface changes
        for (int w = 0; w < 6; ++w) refit = refit || shelfMat_[w] != p_.material[w];
        if (refit) { shelfPhysical_ = p_.physical; shelfSr_ = sr_; shelfChar_ = p_.character; std::memcpy (shelfMat_, p_.material, sizeof shelfMat_); }
        for (int w = 0; w < 6; ++w)
        {
            const auto& m = detail::material (p_.material[w]);
            refl[w] = m.reflectance;
            ifc[w] = 1.f / (m.cutoffHz * m.cutoffHz);
            ihp[w] = m.hpHz * m.hpHz;
            scat[w] = m.scatter;
            if (p_.physical && p_.material[w] != MatOpenAir)   // the shared table: reflectance and tone follow the absorption per band (Open air keeps its far-wall echo)
            {
                const auto ps = sk::room::physicalSurface (p_.material[w], p_.character);
                refl[w] = ps.reflectance; ifc[w] = 0.f; ihp[w] = 0.f; shelved[w] = true;   // 1.23.0: its tone is the two shelves below (one low-pass and one high-pass per tap were up to 11 dB out after four bounces)
                scat[w] = detail::kPhysScatter[std::clamp (p_.material[w], 0, kNumMaterials - 1)];   // how rough a material is, not the classic number
            }
        }
        float refl0[6]; std::memcpy (refl0, refl, sizeof refl0);
        if (p_.material[5] == MatOpenAir) refl[5] = 0.f;   // 2026-12-14 audit: an open ceiling is the sky, it sends nothing back (the far-wall echo is for the four sides)
        const auto& tab = detail::images();
        for (int j = 0; j < detail::kNumImg; ++j)
        {
            const auto& im = tab.img[j];
            float rp = 1.f, fsum = 0.f, hsum = 0.f, ssum = 0.f; int nh = 0;
            for (int w = 0; w < 6; ++w)
                if (im.hits[w])
                {
                    rp *= im.hits[w] == 1 ? refl[w] : refl[w] * refl[w];
                    fsum += (float) im.hits[w] * ifc[w];
                    hsum += (float) im.hits[w] * ihp[w];
                    ssum += (float) im.hits[w] * scat[w]; nh += im.hits[w];
                }
            imgRefl_[j] = rp; imgIfc_[j] = fsum; imgHp_[j] = std::sqrt (hsum);
            imgScat_[j] = nh > 0 ? ssum / (float) nh : 0.5f;
            if (refit)
            {
                float* c = imgShelf_[j]; c[0] = 1.f; c[1] = c[2] = 0.f;
                float tgt[sk::room::kAlphaBands]; bool any = false;
                for (int b = 0; b < sk::room::kAlphaBands; ++b)
                {
                    tgt[b] = 1.f;
                    for (int w = 0; w < 6; ++w)
                        if (im.hits[w] && shelved[w])
                        {
                            any = true;
                            const float rr = std::sqrt (std::max (0.f, 1.f - sk::room::materialAlpha7 (p_.material[w], b, p_.character))) / std::max (1.0e-3f, refl0[w]);
                            tgt[b] *= im.hits[w] == 1 ? rr : rr * rr;
                        }
                }
                if (any) sk::room::fitShelves (tgt, sr_, c);
            }
        }
        for (int i = 0; i < kRoomMain; ++i) jitGain_[i] = std::exp (uL_[i] * p_.diffuse * 0.23f);
        computeRoomTargets();
        computeSlapTargets();
    }

    void computeRoomTargets()
    {
        using namespace detail;
        const float S = p_.sizeScale;
        const float dims[3] = { p_.roomW * S, p_.roomD * S, p_.roomH * S };
        float lo[3], hi[3];
        for (int a = 0; a < 3; ++a)
        {
            lo[a] = wallJit_[2 * a] * 0.015f * dims[a];
            hi[a] = dims[a] + wallJit_[2 * a + 1] * 0.015f * dims[a];
        }
        // Open air walls (west, east, north, south) are not silent: a far wall, trees or buildings 24 m further out send back
        // a faint, dull echo. The listener and source stay inside the room; only the images see the far walls.
        float loI[3] = { lo[0], lo[1], lo[2] }, hiI[3] = { hi[0], hi[1], hi[2] };
        constexpr float kFarM = 24.f;
        for (int a = 0; a < 2; ++a)
        {
            if (p_.material[2 * a] == MatOpenAir)     loI[a] -= kFarM;
            if (p_.material[2 * a + 1] == MatOpenAir) hiI[a] += kFarM;
        }
        auto clampIn = [&] (float* v) { for (int a = 0; a < 3; ++a) v[a] = std::clamp (v[a], lo[a] + 0.05f, hi[a] - 0.05f); };
        float lis[3] = { p_.lisX * S, p_.lisY * S, p_.lisZ * S };
        clampIn (lis);
        float src[3];
        motionPosition (src);
        for (int a = 0; a < 3; ++a) src[a] = lis[a] + (src[a] - lis[a]) * p_.distScale;
        clampIn (src);
        std::memcpy (vSrc_, src, sizeof src);
        std::memcpy (vLis_, lis, sizeof lis);
        vDirect_ = std::sqrt ((src[0] - lis[0]) * (src[0] - lis[0]) + (src[1] - lis[1]) * (src[1] - lis[1]) + (src[2] - lis[2]) * (src[2] - lis[2]));

        if (p_.mode != ModeRoom && roomFadeE_ == 0.f)
        {
            for (int i = 0; i < kSlapBase; ++i) slots_[i].tGain = 0.f;
            return;
        }

        const float reflGain = p_.reflectPct * 0.01f;
        const float dif = p_.diffuse, F = p_.fadeOutMs;
        const bool useC = p_.useCentre != 0;
        const auto& tab = images();

        int nCand = 0;
        for (int b = 0; b < 3; ++b)
        {
            const bool on = (b == 0) ? ! p_.stereoSources : (p_.stereoSources != 0);
            for (int j = 0; j < kNumImg; ++j) lvl_[b * kNumImg + j] = 0.f;
            if (! on) continue;
            float sb[3] = { src[0], src[1], src[2] };
            if (b == 1) sb[0] -= 0.5f;
            if (b == 2) sb[0] += 0.5f;
            clampIn (sb);
            const float dv = std::sqrt ((sb[0] - lis[0]) * (sb[0] - lis[0]) + (sb[1] - lis[1]) * (sb[1] - lis[1]) + (sb[2] - lis[2]) * (sb[2] - lis[2]));
            const float direct = std::max (0.3f, dv);
            for (int j = 0; j < kNumImg; ++j)
            {
                const Img& im = tab.img[j];
                const int si = b * kNumImg + j;
                if (im.order > p_.maxOrder) continue;
                const float rp = imgRefl_[j], fsum = imgIfc_[j];
                if (rp <= 0.f) continue;
                const float vx = imgCoord (loI[0], hiI[0], sb[0], im.n[0]) - lis[0];
                const float vy = imgCoord (loI[1], hiI[1], sb[1], im.n[1]) - lis[1];
                const float vz = imgCoord (loI[2], hiI[2], sb[2], im.n[2]) - lis[2];
                const float hd = std::sqrt (vx * vx + vy * vy);
                const float dd = std::max (0.01f, std::sqrt (hd * hd + vz * vz));
                const float exMs = std::max (0.f, dd - dv) / kSpeedOfSound * 1000.f;
                const float h = hd / dd;
                float lin0 = std::min (1.f, direct / dd) * rp * reflGain * (0.85f + 0.15f * h);
                if (p_.exaggerate > 0.f) lin0 = std::min (1.5f, std::pow (lin0, 1.f - 0.4f * p_.exaggerate) * (1.f + 0.1f * p_.exaggerate));   // quiet taps are lifted most
                float jit = 0.f;
                if (dif > 0.f)
                {
                    lin0 *= jitGain_[si];                                       // +-2 dB
                    jit = uD_[si] * dif * std::min (3.f, 0.2f + 0.03f * exMs); // ms
                }
                const float lin = lin0 * fadeWindow (exMs, F);
                lvl_[si] = lin; lvl0_[si] = lin0; ex_[si] = exMs; h_[si] = h;
                vx_[si] = vx; vy_[si] = vy;
                vDelayMs_[si] = p_.preDelayMs + exMs * p_.giant + jit;   // (the tail window above used the real excess delay)
                {
                    const float br = p_.brightness * 0.01f;
                    float ifc = fsum + dd * 4.0e-10f;   // air: 5 kHz equivalent at 100 m
                    if (br != 0.f) ifc = (ifc + (br < 0.f ? -br * 1.2e-8f : 0.f)) * std::exp2 (-3.f * br);   // cutoff x 2^(1.5 br); darker adds a 9 kHz base to roll off
                    ifcTot_[si] = ifc;
                }
                vSurf_[si] = im.surface; vOrder_[si] = im.order;
                if ((double) vDelayMs_[si] * 0.001 * sr_ > maxDelay_) { lvl_[si] = 0.f; continue; }   // 2026-12-14 audit: past the end of the delay line a tap was clamped to it (Size 4 x Giant 10 piled 91 % of the energy there): drop it
                if (lin > 1e-6f) cand_[nCand++] = si;
            }
        }

        // keep the strongest kMaxTaps (hysteresis for those already playing)
        bool sel[kRoomMain] = {};
        const int tapCap = p_.stereoSources ? 64 : kMaxTaps;   // (a stereo pair costs two banks, so it keeps the older 64)
        if (nCand > tapCap)
        {
            for (int c = 0; c < nCand; ++c) score_[cand_[c]] = lvl_[cand_[c]] * (selected_[cand_[c]] ? 1.12f : 1.f);
            std::nth_element (cand_, cand_ + tapCap, cand_ + nCand,
                              [this] (int a, int b) { return score_[a] > score_[b] || (score_[a] == score_[b] && a < b); });
            nCand = tapCap;
        }
        for (int c = 0; c < nCand; ++c) sel[cand_[c]] = true;
        std::memcpy (selected_, sel, sizeof sel);

        for (int si = 0; si < kRoomMain; ++si)
        {
            Slot& s = slots_[si];
            if (! sel[si]) { s.tGain = 0.f; continue; }
            s.tGain = lvl_[si] * p_.roomLevel;
            az_[si] = std::atan2 (vx_[si], -vy_[si]) * (180.f / kPi);
            s.tDelay = msToSamples (vDelayMs_[si]);
            panRing (az_[si], h_[si], useC, s.tPan);
            s.tLp = lpCoef (ifcTot_[si]);
            s.tHp = imgHp_[si % kNumImg] > 0.f ? hpCoef (imgHp_[si % kNumImg]) : 0.f;   // per-material bass loss
            std::memcpy (s.tSh, imgShelf_[si % kNumImg], sizeof s.tSh);
            // diffusion micro-tap on order 1-2 taps: a second read 1.5..12 ms later
            // through the same filter/pan, at 0.2..0.45 x diffuse of the tap level
            const int j = si % kNumImg;
            if (dif > 0.f && j < kNumImgLow)
            {
                const float sc = imgScat_[j];                       // 0.5 (Stone) leaves the smear as it was
                const float off = (1.5f + 5.25f * (uMo_[si] + 1.f)) * (0.6f + 0.8f * sc);
                const float fw = fadeWindow (ex_[si], F);
                s.tMix = fw > 0.f ? dif * (0.2f + 0.125f * (uMl_[si] + 1.f)) * (0.4f + 1.2f * sc) * fadeWindow (ex_[si] + off, F) / fw : 0.f;
                s.tOff = off * 0.001 * sr_;
            }
            else s.tMix = 0.f;
        }
    }

    double slapSeconds (bool second) const
    {
        double T;
        if (! second && p_.slapSync) T = slapNoteBeats (p_.slapNote) * 60.0 / bpm_;
        else T = 2.0 * (second ? p_.slap2DistM : p_.slapDistM) / kSpeedOfSound;
        return std::clamp (T, 0.002, 4.0);
    }

    void computeSlapTargets()
    {
        static const float pattern[7] = { -30.f, 30.f, -90.f, 90.f, -150.f, 150.f, 180.f };
        const bool on = p_.mode == ModeSlapback || slapFadeE_ > 0.f;
        const float fb = p_.slapRepeats > 0.f ? std::pow (10.f, -1.5f / p_.slapRepeats) : 0.f;
        const bool useC = p_.useCentre != 0;
        for (int w = 0; w < 2; ++w)
        {
            const bool wOn = on && (w == 0 || p_.slap2On);
            const double T = slapSeconds (w == 1);
            const float lvl = detail::dbToLin (w == 0 ? p_.slapLevelDb : p_.slap2LevelDb);
            float g = lvl;
            for (int k = 0; k < 7; ++k)
            {
                const int si = kSlapBase + w * 7 + k;
                Slot& s = slots_[si];
                s.group = 1;
                const double ms = p_.preDelayMs + (k + 1) * T * 1000.0;
                const float lin = (wOn && g > 1e-5f && ms * 0.001 * sr_ <= maxDelay_) ? g : 0.f;   // an echo past the end of the line is dropped, not clamped to it
                s.tGain = lin;
                s.tDelay = msToSamples (ms);
                const float ang = p_.slapWidth * pattern[k] * (w == 0 ? 1.f : -1.f);
                detail::panRing (ang, 1.f, useC, s.tPan);
                const float kk = (float) (k + 1);
                s.tLp = lpCoef (kk / (p_.slapToneHz * p_.slapToneHz));
                s.tHp = hpCoef (120.f * std::sqrt (kk));
                vDelayMs_[si] = (float) ms; vLevel_[si] = lin; vAzS_[si - kSlapBase] = ang;
                g *= fb;
            }
        }
    }

    //--------------------------------------------------------------------------
    // two cascaded one-poles (so the read rate never jumps) + rate limit
    static double glide (double cur, double& mid, double tgt, const DelayCfg& c)
    {
        mid += (tgt - mid) * c.k;
        if (std::fabs (tgt - mid) < 1e-7) mid = tgt;
        const double lag = mid - cur;
        if (std::fabs (lag) < 1e-7) return mid;
        return cur + std::clamp (lag * c.k, -c.maxStep, c.maxStep);
    }

    static float smooth01 (float x) { return x * x * (3.f - 2.f * x); }

    void controlPeriod()
    {
        const bool moving = advanceMotion (P);
        if (dirty_)
        {
            computeAllTargets();
        }
        else if ((moving && ++geomCount_ >= geomEvery_) || (wasMoving_ && ! moving))
        {
            // moving source: geometry at ~2.5 ms control rate (all targets are smoothed)
            geomCount_ = 0;
            computeRoomTargets();
        }
        wasMoving_ = moving;
        dirty_ = false;

        // bank fades (20 ms, smoothstep shape applied at render), trim/LFE smoothing
        const float fstep = (float) (P / (0.02 * sr_));
        auto ramp = [fstep] (float cur, float tgt) { return tgt > cur ? std::min (tgt, cur + fstep) : std::max (tgt, cur - fstep); };
        roomFadeS_ = roomFadeE_; slapFadeS_ = slapFadeE_;
        if (snap_) { roomFadeE_ = p_.mode == ModeRoom ? 1.f : 0.f; slapFadeE_ = 1.f - roomFadeE_; roomFadeS_ = roomFadeE_; slapFadeS_ = slapFadeE_; }
        else { roomFadeE_ = ramp (roomFadeE_, p_.mode == ModeRoom ? 1.f : 0.f); slapFadeE_ = ramp (slapFadeE_, p_.mode == ModeSlapback ? 1.f : 0.f); }
        const float kG = (float) (1.0 - std::exp (-(double) P / (0.005 * sr_)));   // per stage (two stages)
        trimS_ = trimE_; lfeS_ = lfeE_;
        const float tT = detail::dbToLin (p_.trimDb);
        if (snap_) { trimM_ = trimE_ = tT; lfeM_ = lfeE_ = p_.lfeSend; }
        else
        {
            trimM_ += (tT - trimM_) * kG; trimE_ += (trimM_ - trimE_) * kG;
            if (std::fabs (trimE_ - tT) < 1e-6f && std::fabs (trimM_ - tT) < 1e-6f) trimE_ = trimM_ = tT;
            lfeM_ += (p_.lfeSend - lfeM_) * kG; lfeE_ += (lfeM_ - lfeE_) * kG;
            if (std::fabs (lfeE_ - p_.lfeSend) < 1e-6f && std::fabs (lfeM_ - p_.lfeSend) < 1e-6f) lfeE_ = lfeM_ = p_.lfeSend;
        }
        if (snap_) { trimS_ = trimE_; lfeS_ = lfeE_; }
        if (snap_) roomLvlM_ = roomLvlE_ = p_.roomLevel;   // (for Bass Modes; the reflections take the level in their own gains)
        else
        {
            roomLvlM_ += (p_.roomLevel - roomLvlM_) * kG; roomLvlE_ += (roomLvlM_ - roomLvlE_) * kG;
            if (std::fabs (roomLvlE_ - p_.roomLevel) < 1e-6f && std::fabs (roomLvlM_ - p_.roomLevel) < 1e-6f) roomLvlE_ = roomLvlM_ = p_.roomLevel;
        }
        lfeA_ = (float) (1.0 - std::exp (-2.0 * 3.14159265358979 * 120.0 / sr_));
        if (std::fabs (lfeZ1_) < 1e-15f) lfeZ1_ = 0.f;
        if (std::fabs (lfeZ2_) < 1e-15f) lfeZ2_ = 0.f;

        const double kD15 = 1.0 - std::exp (-(double) P / (0.015 * sr_));
        const double kD60 = 1.0 - std::exp (-(double) P / (0.060 * sr_));
        // room delay rate limit glides (~100 ms) when Doppler is toggled
        const float rateTgt = p_.doppler ? 0.5f : 0.005f;
        roomRate_ = snap_ ? rateTgt : roomRate_ + (rateTgt - roomRate_) * (float) (1.0 - std::exp (-(double) P / (0.1 * sr_)));
        const DelayCfg roomCfg { kD15, (double) roomRate_ * P, (p_.doppler ? 0.050 : 0.025) * sr_ };
        const DelayCfg slapCfg { kD60, 0.6 * P, 0.300 * sr_ };
        xfStep_ = (float) (P / (0.020 * sr_));

        numActive_ = 0;
        for (int i = 0; i < kNumSlots; ++i)
        {
            Slot& s = slots_[i];
            const bool room = s.group == 0;
            const float fs = room ? roomFadeS_ : slapFadeS_, fe = room ? roomFadeE_ : slapFadeE_;
            if (fs == 0.f && fe == 0.f)
            {
                // bank silent: drop to idle; targets are recomputed when the mode returns
                s.tGain = 0.f; s.gs = s.ge = 0.f; s.xfe = -1.f;
                continue;
            }
            updateSlot (s, room ? roomCfg : slapCfg, kG, fs == 0.f);
            if (s.gs > 0.f || s.ge > 0.f) active_[numActive_++] = i;
        }
        snap_ = false;
    }

    // bankEntering: the bank's fade starts at 0 this period, so the bank fade
    // alone ramps the level in and the slot gain snaps to its target.
    void updateSlot (Slot& s, const DelayCfg& dc, float kG, bool bankEntering)
    {
        if (s.xfe >= 1.f) { s.dAe = s.dBe; s.dAm = s.dBm; s.xfe = -1.f; }
        s.dAs = s.dAe; s.dBs = s.dBe; s.xfs = s.xfe; s.gs = s.ge;
        s.offS = s.offE; s.mixS = s.mixE; s.lpS = s.lp;
        std::memcpy (s.ps, s.pe, sizeof s.ps);
        std::memcpy (s.shS, s.shE, sizeof s.shS);
        if (std::fabs (s.zShL) < 1e-15f) s.zShL = 0.f;
        if (std::fabs (s.zShH) < 1e-15f) s.zShH = 0.f;
        if (std::fabs (s.zLp) < 1e-15f) s.zLp = 0.f;
        if (std::fabs (s.zHp) < 1e-15f) s.zHp = 0.f;

        if (snap_ || s.ge == 0.f)
        {
            s.dAs = s.dAe = s.dBs = s.dBe = s.dAm = s.dBm = s.tDelay;
            s.offM = s.tOff;
            s.xfs = s.xfe = -1.f;
            std::memcpy (s.ps, s.tPan, sizeof s.ps);
            std::memcpy (s.pe, s.tPan, sizeof s.pe);
            std::memcpy (s.pm, s.tPan, sizeof s.pm);
            s.lp = s.lpS = s.lpm = s.tLp; s.hp = s.hpm = s.tHp;
            std::memcpy (s.shS, s.tSh, sizeof s.shS); std::memcpy (s.shE, s.tSh, sizeof s.shE); std::memcpy (s.shM, s.tSh, sizeof s.shM);
            s.offS = s.offE = s.tOff; s.mixS = s.mixE = s.mixM = s.tMix;
            if (snap_ || bankEntering) { s.gs = s.ge = s.gm = s.tGain; if (snap_) return; }
            s.zLp = s.zHp = s.zShL = s.zShH = 0.f;
            if (bankEntering) return;
            s.gs = 0.f;
            s.gm = s.tGain * kG;
            s.ge = s.gm * kG;
            return;
        }
        auto sm2 = [kG] (float& mid, float& out, float tgt) {
            mid += (tgt - mid) * kG;
            out += (mid - out) * kG;
            if (tgt == 0.f && std::fabs (mid) < 1e-6f && std::fabs (out) < 1e-6f) mid = out = 0.f;
            else if (std::fabs (tgt - mid) < 1e-7f && std::fabs (tgt - out) < 1e-7f) mid = out = tgt;
        };
        sm2 (s.gm, s.ge, s.tGain);
        for (int k = 0; k < 7; ++k) sm2 (s.pm[k], s.pe[k], s.tPan[k]);
        for (int k = 0; k < 3; ++k) sm2 (s.shM[k], s.shE[k], s.tSh[k]);
        sm2 (s.lpm, s.lp, s.tLp);
        sm2 (s.hpm, s.hp, s.tHp);
        sm2 (s.mixM, s.mixE, s.tMix);
        s.offE = glide (s.offE, s.offM, s.tOff, dc);

        if (s.xfe >= 0.f)
        {
            s.dBe = glide (s.dBe, s.dBm, s.tDelay, dc);
            s.xfe = std::min (1.f, s.xfe + xfStep_);
        }
        else if (std::fabs (s.tDelay - s.dAe) > dc.jump)
        {
            s.dBs = s.dBe = s.dBm = s.tDelay;
            s.xfs = 0.f;
            s.xfe = std::min (1.f, xfStep_);
        }
        else s.dAe = glide (s.dAe, s.dAm, s.tDelay, dc);
    }

    // Catmull-Rom read of the value (di + fr) samples behind write index W (di >= 2, 0 <= fr < 1)
    static inline float readCubic (const float* buf, uint32_t mask, uint32_t W, int di, float fr)
    {
        const float t = 1.f - fr;
        const uint32_t b = W - (uint32_t) di - 1u;
        const float ym1 = buf[(b - 1u) & mask], y0 = buf[b & mask], y1 = buf[(b + 1u) & mask], y2 = buf[(b + 2u) & mask];
        const float c1 = 0.5f * (y1 - ym1);
        const float c2 = ym1 - 2.5f * y0 + 2.f * y1 - 0.5f * y2;
        const float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
        return ((c3 * t + c2) * t + c1) * t + y0;
    }

    // Linear delay ramp over the control period, evaluated in float relative to an
    // integer base (keeps sub-sample precision at multi-second delays).
    struct Ramp
    {
        int base; float f0, df;
        Ramp (double d0, double d1)
        {
            const int i0 = (int) d0;
            base = i0 - 64;                                 // |ramp| <= 0.6 * P < 64 keeps f0 + df*k > 0
            f0 = (float) (d0 - (double) i0) + 64.f;
            df = (float) ((d1 - d0) / (double) P);
        }
    };

    void renderSlot (Slot& s, int o, int len, float fsLin, float feLin)
    {
        const bool micro = s.mixS > 0.f || s.mixE > 0.f;
        const bool xf = ! (s.xfs < 0.f && s.xfe < 0.f);
        const bool hp = s.hp > 0.f;
        if (xf)            renderT<true, true> (s, o, len, fsLin, feLin, micro);
        else if (micro && hp) renderT<false, true, true> (s, o, len, fsLin, feLin, true);
        else if (micro)    renderT<false, true, false> (s, o, len, fsLin, feLin, true);
        else if (hp)       renderT<false, false, true> (s, o, len, fsLin, feLin, false);
        else               renderT<false, false, false> (s, o, len, fsLin, feLin, false);
    }

    template <bool XF, bool MICRO, bool HP = true>
    void renderT (Slot& s, int o, int len, float fsLin, float feLin, bool microOn)
    {
        const float* buf = line_[s.line].data();
        const uint32_t mask = mask_;
        const float invP = 1.f / (float) P;
        const float fs = smooth01 (fsLin), fe = smooth01 (feLin);
        const float g0 = s.gs * fs, g1 = s.ge * fe;
        if (g0 == 0.f && g1 == 0.f) return;
        const float dg = (g1 - g0) * invP;
        const float a0 = s.lpS, da = (s.lp - s.lpS) * invP, b = s.hp;
        float z = s.zLp, zh = s.zHp;
        const uint32_t w0 = w_;
        const float m0 = s.mixS, dm = (s.mixE - s.mixS) * invP;
        const float o0 = (float) s.offS, dof = (float) ((s.offE - s.offS) / (double) P);

        auto readAt = [buf, mask, microOn, o0, dof] (const Ramp& r, int k, uint32_t W, float mix) {
            const float fl = r.f0 + r.df * (float) k;
            const int fi = (int) fl;
            float x = readCubic (buf, mask, W, r.base + fi, fl - (float) fi);
            if (MICRO && microOn)
            {
                // micro-read: linear interpolation is enough (low level, low-passed)
                const float fm = fl + o0 + dof * (float) k;
                const int mi = (int) fm;
                const float fr = fm - (float) mi;
                const uint32_t bi = W - (uint32_t) (r.base + mi);
                const float ya = buf[bi & mask], yb = buf[(bi - 1u) & mask];
                x += mix * (ya + fr * (yb - ya));
            }
            return x;
        };

        const Ramp ra (s.dAs, s.dAe);
        bool still = false;
        if constexpr (! XF)
        {
            // a source that stands still (most of the time): the read is a fixed four-point filter over a straight run of the line
            still = s.dAs == s.dAe && (! microOn || s.offS == s.offE);
            if (still)
            {
                const int fi = (int) ra.f0;
                const float t = 1.f - (ra.f0 - (float) fi), t2 = t * t, t3 = t2 * t;
                const float h0 = -0.5f * t3 + t2 - 0.5f * t, h1 = 1.5f * t3 - 2.5f * t2 + 1.f, h2 = -1.5f * t3 + 2.f * t2 + 0.5f * t, h3 = 0.5f * t3 - 0.5f * t2;
                const uint32_t b0 = (w0 - (uint32_t) (ra.base + fi) - 2u) & mask;
                float mfr = 0.f; uint32_t m0i = 1u;
                if (microOn)
                {
                    const float fm = ra.f0 + o0; const int mi = (int) fm; mfr = fm - (float) mi;
                    m0i = (w0 - (uint32_t) (ra.base + mi) - 1u) & mask;
                }
                const float* q = buf + b0; const float* qm = buf + m0i;
                if (b0 + (uint32_t) len + 3u <= mask && (! microOn || m0i + (uint32_t) len + 1u <= mask))
                {
                    if (microOn)
                        for (int i = 0; i < len; ++i)
                            tmp_[i] = h0 * q[i] + h1 * q[i + 1] + h2 * q[i + 2] + h3 * q[i + 3] + (m0 + dm * (float) (o + i + 1)) * (qm[i + 1] + mfr * (qm[i] - qm[i + 1]));
                    else
                        for (int i = 0; i < len; ++i) tmp_[i] = h0 * q[i] + h1 * q[i + 1] + h2 * q[i + 2] + h3 * q[i + 3];
                }
                else   // across the end of the line: the same sums, index by index
                    for (int i = 0; i < len; ++i)
                    {
                        auto at = [buf, mask] (uint32_t j) { return buf[j & mask]; };
                        const uint32_t j = b0 + (uint32_t) i, jm = m0i + (uint32_t) i;
                        tmp_[i] = h0 * at (j) + h1 * at (j + 1u) + h2 * at (j + 2u) + h3 * at (j + 3u);
                        if (microOn) tmp_[i] += (m0 + dm * (float) (o + i + 1)) * (at (jm + 1u) + mfr * (at (jm) - at (jm + 1u)));
                    }
            }
        }
        if constexpr (! XF)
        {
            if (! still)
                for (int i = 0; i < len; ++i)
                {
                    const int k = o + i + 1;
                    tmp_[i] = readAt (ra, k, w0 + (uint32_t) i, m0 + dm * (float) k);
                }
        }
        else
        {
            const float x0 = std::max (0.f, s.xfs), x1 = s.xfe;
            const float wA0 = std::cos (x0 * detail::kPi * 0.5f), wA1 = std::cos (x1 * detail::kPi * 0.5f);
            const float wB0 = std::sin (x0 * detail::kPi * 0.5f), wB1 = std::sin (x1 * detail::kPi * 0.5f);
            const Ramp rb (s.dBs, s.dBe);
            for (int i = 0; i < len; ++i)
            {
                const int k = o + i + 1;
                const float t = (float) k * invP;
                const uint32_t W = w0 + (uint32_t) i;
                const float mix = m0 + dm * (float) k;
                tmp_[i] = (wA0 + (wA1 - wA0) * t) * readAt (ra, k, W, mix)
                              + (wB0 + (wB1 - wB0) * t) * readAt (rb, k, W, mix);
            }
        }

        // the filters and the level, in one loop: air and tone low-pass, the bass loss of a classic surface, the shelves of a physical one
        {
            const bool shelf = s.shS[1] != 0.f || s.shE[1] != 0.f || s.shS[2] != 0.f || s.shE[2] != 0.f || s.shS[0] != 1.f || s.shE[0] != 1.f;
            const int kb = o + 1;   // every ramp is read at its place in the control period, so the host's block size changes nothing
            if (! shelf)
                for (int i = 0; i < len; ++i)
                {
                    z += (a0 + da * (float) (kb + i)) * (tmp_[i] - z);
                    float y = z;
                    if constexpr (HP) { zh += b * (y - zh); y -= zh; }
                    tmp_[i] = y * (g0 + dg * (float) (kb + i));
                }
            else
            {
                const float al = shLo_, ah = shHi_;
                const float d0 = (s.shE[0] - s.shS[0]) * invP, d1 = (s.shE[1] - s.shS[1]) * invP, d2 = (s.shE[2] - s.shS[2]) * invP;
                const float c0 = s.shS[0], c1 = s.shS[1], c2 = s.shS[2];
                const bool fixed = d0 == 0.f && d1 == 0.f && d2 == 0.f;
                float zl = s.zShL, zu = s.zShH;
                if (fixed)
                    for (int i = 0; i < len; ++i)
                    {
                        z += (a0 + da * (float) (kb + i)) * (tmp_[i] - z);
                        float y = z;
                        if constexpr (HP) { zh += b * (y - zh); y -= zh; }
                        zl += al * (y - zl); zu += ah * (y - zu);
                        tmp_[i] = (c0 * y + c1 * zl + c2 * (y - zu)) * (g0 + dg * (float) (kb + i));
                    }
                else
                    for (int i = 0; i < len; ++i)
                    {
                        const float fi = (float) (kb + i);
                        z += (a0 + da * fi) * (tmp_[i] - z);
                        float y = z;
                        if constexpr (HP) { zh += b * (y - zh); y -= zh; }
                        zl += al * (y - zl); zu += ah * (y - zu);
                        tmp_[i] = ((c0 + d0 * fi) * y + (c1 + d1 * fi) * zl + (c2 + d2 * fi) * (y - zu)) * (g0 + dg * fi);
                    }
                s.zShL = std::fabs (zl) < 1e-20f ? 0.f : zl; s.zShH = std::fabs (zu) < 1e-20f ? 0.f : zu;
            }
        }
        s.zLp = std::fabs (z) < 1e-20f ? 0.f : z; s.zHp = std::fabs (zh) < 1e-20f ? 0.f : zh;

        for (int c = 0; c < 7; ++c)
        {
            const float p0 = s.ps[c], p1 = s.pe[c];
            if (p0 == 0.f && p1 == 0.f) continue;
            const float dp = (p1 - p0) * invP;
            float* ac = acc_[c];
            const float* tp = tmp_;
            for (int i = 0; i < len; ++i) ac[i] += tp[i] * (p0 + dp * (float) (o + i + 1));
        }
    }

    //--------------------------------------------------------------------------
    void publishView()
    {
        viewCounter_ = 0;
        View v {};
        const float S = p_.sizeScale;
        v.srcX = vSrc_[0]; v.srcY = vSrc_[1]; v.srcZ = vSrc_[2];
        v.lisX = vLis_[0]; v.lisY = vLis_[1]; v.lisZ = vLis_[2];
        v.roomW = p_.roomW * S; v.roomD = p_.roomD * S; v.roomH = p_.roomH * S;
        v.directMs = vDirect_ / kSpeedOfSound * 1000.f;
        v.slapMs = (float) (slapSeconds (false) * 1000.0);
        int n = 0;
        auto add = [&] (float dMs, float lin, float az, int surf, int ord) {
            if (n >= kMaxTaps || lin <= 0.f) return;
            Tap t { dMs, 20.f * std::log10 (lin), az, surf, ord };
            int j = n++;
            while (j > 0 && v.taps[j - 1].delayMs > t.delayMs) { v.taps[j] = v.taps[j - 1]; --j; }
            v.taps[j] = t;
        };
        if (p_.mode == ModeRoom)
        {
            for (int si = 0; si < kRoomMain; ++si)
                if (selected_[si] && slots_[si].tGain > 0.f)
                    add (vDelayMs_[si], slots_[si].tGain, az_[si], vSurf_[si], vOrder_[si]);
        }
        else
        {
            for (int i = 0; i < kSlap; ++i)
                add (vDelayMs_[kSlapBase + i], vLevel_[kSlapBase + i], vAzS_[i], -1, i % 7 + 1);
        }
        v.numTaps = n;
        v.firstReflectionMs = n > 0 ? v.taps[0].delayMs : 0.f;
        for (int c = 0; c < kNumOut; ++c) v.outPeakDb[c] = 20.f * std::log10 (std::max (peak_[c], 1e-6f));

        const uint32_t s0 = seq_.load (std::memory_order_relaxed);
        seq_.store (s0 + 1u, std::memory_order_relaxed);
        std::atomic_thread_fence (std::memory_order_release);
        std::memcpy (&snapView_, &v, sizeof (View));
        std::atomic_thread_fence (std::memory_order_release);
        seq_.store (s0 + 2u, std::memory_order_release);
    }

    //--------------------------------------------------------------------------
    Params p_;
    double sr_ = 48000.0, bpm_ = 120.0;
    bool prepared_ = false, playing_ = false, dirty_ = true, snap_ = true, wasMoving_ = false;
    std::vector<float> line_[3];             // 0 mono (L+R)/2, 1 L, 2 R
    uint32_t mask_ = 0, w_ = 0;
    sk::room::Modes modes_;
    double maxDelay_ = 2.0;
    int pos_ = 0, geomEvery_ = 2, geomCount_ = 0;

    Slot slots_[kNumSlots];
    int active_[kNumSlots] = {}; int numActive_ = 0;
    float acc_[7][P] = {}; float tmp_[P] = {};

    // per-slot geometry scratch / view info
    float lvl_[kRoomMain] = {}, lvl0_[kRoomMain] = {}, ex_[kRoomMain] = {}, h_[kRoomMain] = {}, az_[kRoomMain] = {}, ifcTot_[kRoomMain] = {}, score_[kRoomMain] = {};
    float vx_[kRoomMain] = {}, vy_[kRoomMain] = {}, jitGain_[kRoomMain] = {}, imgRefl_[detail::kNumImg] = {}, imgIfc_[detail::kNumImg] = {}, imgHp_[detail::kNumImg] = {}, imgScat_[detail::kNumImg] = {};
    int cand_[kRoomMain] = {}, vSurf_[kRoomMain] = {}, vOrder_[kRoomMain] = {};
    bool selected_[kRoomMain] = {};
    float vDelayMs_[kNumSlots] = {}, vLevel_[kNumSlots] = {}, vAzS_[kSlap] = {};
    float uD_[kRoomMain] = {}, uL_[kRoomMain] = {}, uMo_[kRoomMain] = {}, uMl_[kRoomMain] = {}, wallJit_[6] = {};
    int seedCached_ = INT_MIN;
    float imgShelf_[detail::kNumImg][3] = {}, shLo_ = 0.04f, shHi_ = 0.28f;
    int shelfMat_[6] = { -1, -1, -1, -1, -1, -1 }, shelfPhysical_ = -1;
    double shelfSr_ = 0.0; float shelfChar_ = 0.f;

    double motPhase_ = 0.0, pathPerim_ = 1.0;
    bool motStopped_ = false;
    float vSrc_[3] = {}, vLis_[3] = {}, vDirect_ = 0.f;

    float roomFadeS_ = 1.f, roomFadeE_ = 1.f, slapFadeS_ = 0.f, slapFadeE_ = 0.f;
    float trimM_ = 1.f, lfeM_ = 0.f, roomRate_ = 0.f, roomLvlM_ = 1.f, roomLvlE_ = 1.f;
    float trimS_ = 1.f, trimE_ = 1.f, lfeS_ = 0.f, lfeE_ = 0.f, lfeA_ = 0.f, lfeZ1_ = 0.f, lfeZ2_ = 0.f;
    float xfStep_ = 0.05f;

    float peak_[kNumOut] = {}, peakBlock_[kNumOut] = {};
    int viewCounter_ = 0;
    View snapView_ {};
    std::atomic<uint32_t> seq_ { 0 };
};

} // namespace masonry
