// Pan71 engine: angle-based 7.1 panner with motion. Plain C++17, no JUCE.
//
// One source (mono) or a stereo pair (two sources `width` degrees apart) is placed
// on the 7-speaker ring by azimuth and distance.
//   - Panning: pairwise constant-power (VBAP-style) between adjacent ring speakers,
//     MDAP-style spread (32 virtual sources over an arc of spread x 360 degrees,
//     blended to an even ring at spread 1), focus pulls each virtual source to its
//     nearest speaker. Every gain vector is normalised to unit energy.
//   - Distance: level law (rolloff dB per doubling beyond refDistM, floored), air
//     absorption (1-pole low-pass, 20 kHz at dist 0 to 2.5 kHz at dist 1, faded in
//     over dist 0..0.125 so dist 0 is exactly transparent), optional
//     pre-delay (distance / 343 m/s) with or without Doppler, optional distance spread.
//   - LFE: 4th-order Butterworth 120 Hz low-pass of the (delayed) input sum.
//   - Motion: Still / Line / Orbit / Figure-8 / Random walk / Sweep, free (deg/s)
//     or tempo-synced, offsets the base angle and distance.
// Wet only (no dry/mix). Kit channel order L R C LFE Ls Rs Lsr Rsr.
// Azimuth: 0 = front, +90 = right, +-180 = behind. Ring: C 0, R +30, Rs +90,
// Rsr +150, Lsr -150, Ls -90, L -30.
//
// Timing: everything is computed at a fixed 32-sample control period anchored to
// absolute sample position, then linearly ramped per sample, so the output does
// not depend on how the host splits blocks (bit-identical), and setParams() takes
// effect at the next control boundary.
#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace pan71
{

constexpr int   kNumOut       = 8;
constexpr float kSpeedOfSound = 343.0f;   // m/s
constexpr float kMaxDistM     = 300.0f;   // upper limit of distMaxM (sizes the delay line)

// Output channel indices (kit order)
enum OutCh { OutL = 0, OutR = 1, OutC = 2, OutLFE = 3, OutLs = 4, OutRs = 5, OutLsr = 6, OutRsr = 7 };

enum Mode { ModeStill = 0, ModeLine = 1, ModeOrbit = 2, ModeFigure8 = 3, ModeRandom = 4, ModeSweep = 5, kNumModes = 6 };

//==============================================================================
struct Params
{
    // ---------- placement ----------
    float angle      = 0.0f;    // -180..180 deg, base azimuth (0 front, +90 right). Motion is added to it.
    float dist       = 0.0f;    // 0..1, base distance (a log curve up to distMaxM metres, see metresAt). Motion is added to it.
    float distMaxM   = 30.0f;   // 1..300 m, metres at dist = 1
    float spread     = 0.0f;    // 0..1: 0 = point source on a speaker pair, 1 = even over the whole ring
    float focus      = 0.0f;    // 0..1: 1 = each (virtual) source snaps to its nearest speaker
    float width      = 60.0f;   // 0..180 deg, stereo input only: L at angle - width/2, R at angle + width/2
    int   useCentre  = 1;       // 0/1: 0 = C unused, phantom centre between L and R
    int   keepLR     = 0;       // 0/1, stereo input only: 1 = L stays on the listener's left and R on the right when the source is
                                //      behind (|angle| > 90); 0 = L is always the counter-clockwise one (the image turns with the source)
    int   hardOut    = 0;       // 0 = pan on the ring; 1 front L R, 2 centre, 3 side Ls Rs, 4 rear Lsr Rsr, 5 LFE only:
                                //     the sound goes to that fixed place (stereo keeps its left and right); distance level still applies

    // ---------- distance ----------
    float rolloff    = 6.0f;    // 0..24 dB per doubling of distance beyond refDistM (6 = 1/r)
    float refDistM   = 1.0f;    // 0.1..10 m: distances <= this are at 0 dB
    float floorDb    = -60.0f;  // -96..0 dB: the level law never goes below this
    float air        = 1.0f;    // 0..1 air absorption amount: cutoff = 20 kHz * 8^(-air * dist)
    float closeBright = 0.0f;   // 0..1: highs stay fully open up to closeM metres, beyond that the cutoff falls as (closeM / distance)^(1.5 * closeBright)
                                //       (works with Air: the lower cutoff wins). 0 = off, the old sound.
    float closeM     = 3.0f;    // 0.5..30 m: the distance up to which a sound keeps all its highs (Close Brightness)
    float rearDark   = 0.0f;    // 0..1: low-pass on the four surround outputs, the sides to 20 kHz * 10^(-0.5 * x), the rears to 20 kHz * 10^(-x)
                                //       (0 = off, bit for bit the old sound)
    int   delayOn    = 0;       // 0/1: pre-delay = distance / 343 m/s (toggle = 40 ms crossfade)
    int   doppler    = 0;       // 0/1 (needs delayOn): 1 = delay follows distance (pitch shift);
                                //      0 = delay slews <= 0.1 % (~1.7 cents), gaps > 20 ms crossfade (40 ms)
    int   distSpreadOn = 0;     // 0/1: distance changes spread (near = more diffuse, far = narrower)
    float distSpread = 0.5f;    // 0..1 amount of that

    // ---------- output ----------
    float lfeSend    = 0.0f;    // 0..1 linear: 120 Hz low-passed input sum to LFE (follows distance level and trim, not angle)
    float trimDb     = 0.0f;    // -24..+12 dB output trim

    // ---------- motion ----------
    int   mode       = ModeStill; // Mode enum
    float speed      = 45.0f;   // 1..720 deg/s. Orbit/Figure-8: period = 360/speed s.
                                //   Line/Sweep: period (A-B-A) = 2*span/speed s (span = |B-A|, Line: shortest arc). Not Random.
    int   orbitDir   = 1;       // +1 = clockwise (towards the right), -1 = anticlockwise. Orbit only.
    int   sync       = 0;       // 0/1: one cycle per syncBeats beats instead of speed (not Random)
    float syncBeats  = 4.0f;    // 0.25..16 beats per cycle (revolution / A-B-A / figure)
    int   loop       = 1;       // 0/1: 0 = one shot then stop (Orbit/Figure-8: one cycle; Line/Sweep: A->B). Not Random.
    float phase      = 0.0f;    // 0..1 cycle offset (not Random)
    int   restartOnPlay = 0;    // 0/1: restart motion when the transport starts
    int   restartCount  = 0;    // any change restarts the motion (map a "restart" button to ++)
    float pathA      = -45.0f;  // -180..180 deg offset from angle: Line / Sweep start
    float pathB      = 45.0f;   // -180..180 deg offset from angle: Line / Sweep end
    float fig8Angle  = 60.0f;   // 0..180 deg: Figure-8 angle swing (+-)
    float fig8Dist   = 0.2f;    // 0..1: Figure-8 distance swing (+-, result clamped to 0..1)
    float wanderAmount = 45.0f; // 0..180 deg: Random walk stays within angle +- this
    float wanderRate = 0.5f;    // 0.01..10 Hz: Random walk new-target rate
    int   seed       = 1;       // Random walk seed (same seed = same walk)
};

struct View
{
    float angleDeg;             // -180..180, current source centre (trajectory target)
    float distance;             // 0..1, current trajectory distance
    float distM;                // metres
    float gain[8];              // linear, kit order, gain actually applied (pan x distance level x trim;
                                //   stereo = rms of the L and R sources; [OutLFE] = LFE send gain)
    float outPeakDb[8];         // per output, peak with ~1.5 s fall
    float pathAngleA, pathAngleB; // absolute Line/Sweep endpoints (base angle otherwise)
    float phase;                // 0..1 cycle phase (Random: 0)
    int   moving;               // 1 while motion is running
    // extras
    int   numSources;           // 1 mono, 2 stereo
    float srcAngleDeg[2];       // per source (stereo: L, R)
    float levelDb;              // distance law level
    float delayMs;              // current pre-delay
    float airHz;                // current air-absorption cutoff
};

//==============================================================================
namespace detail
{
    constexpr float  kPi  = 3.14159265358979f;
    constexpr double kPiD = 3.14159265358979323846;
    constexpr int    kVirt = 32;      // MDAP virtual sources

    // ring index (clockwise from front) -> output channel
    constexpr int   kRingOut[7] = { OutC, OutR, OutRs, OutRsr, OutLsr, OutLs, OutL };
    constexpr float kRingAng[8] = { 0.f, 30.f, 90.f, 150.f, 210.f, 270.f, 330.f, 360.f };
    // amplitude weight per speaker = 60 / (sum of its two gaps), keeps MDAP even
    constexpr float kWC[7]  = { 1.f, 0.6666667f, 0.5f, 0.5f, 0.5f, 0.5f, 0.6666667f };
    constexpr float kWNC[7] = { 0.f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f };

    inline float wrap360 (float a)
    {
        if (! std::isfinite (a)) return 0.f;
        a = std::fmod (a, 360.f);
        if (a < 0.f) a += 360.f;
        if (a >= 360.f) a -= 360.f;
        return a;
    }
    inline float wrap180 (float a) { a = wrap360 (a); return a > 180.f ? a - 360.f : a; }

    inline float fin (float v, float def, float lo, float hi)
    {
        if (! std::isfinite (v)) v = def;
        return std::clamp (v, lo, hi);
    }

    inline float smooth01 (float x) { return x * x * (3.f - 2.f * x); }

    // Pan one (virtual) source; adds w * pair gains into acc[7] (ring order).
    inline void panPoint (float azDeg, float focus, bool useC, float* acc)
    {
        float a = wrap360 (azDeg);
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
        float f = std::clamp ((a - a0) / (a1 - a0), 0.f, 1.f);
        const float* W = useC ? kWC : kWNC;
        const float w = W[k0] + (W[k1] - W[k0]) * f;
        if (focus > 0.f)
        {
            // narrow the crossfade zone around the pair midpoint to 8 % of the gap at focus 1
            const float zw = 1.f - focus * 0.92f;
            const float lin = std::clamp ((f - 0.5f) / zw + 0.5f, 0.f, 1.f);
            f = lin + (smooth01 (lin) - lin) * focus;
        }
        acc[k0] += w * std::cos (f * kPi * 0.5f);
        acc[k1] += w * std::sin (f * kPi * 0.5f);
    }

    // share of the even ring mixed in at a given spread (reaches 1 at spread 1)
    inline float evenBlend (float spread)
    {
        const float x = std::clamp ((spread - 0.5f) * 2.f, 0.f, 1.f);
        return smooth01 (x);
    }

    // Unit-energy ring gains (ring order, 7 entries; C = 0 when ! useC).
    inline void ringGains (float azDeg, float spread, float focus, bool useC, float* g)
    {
        for (int k = 0; k < 7; ++k) g[k] = 0.f;
        spread = fin (spread, 0.f, 0.f, 1.f);
        focus  = fin (focus, 0.f, 0.f, 1.f);
        if (! std::isfinite (azDeg)) azDeg = 0.f;
        if (spread <= 0.f)
            panPoint (azDeg, focus, useC, g);
        else
        {
            const float arc = spread * 360.f;
            for (int i = 0; i < kVirt; ++i)
                panPoint (azDeg + ((i + 0.5f) / kVirt - 0.5f) * arc, focus, useC, g);
        }
        float ss = 0.f;
        for (int k = 0; k < 7; ++k) ss += g[k] * g[k];
        float nrm = 1.f / std::sqrt (std::max (ss, 1e-20f));
        for (int k = 0; k < 7; ++k) g[k] *= nrm;
        const float b = evenBlend (spread);
        if (b > 0.f)
        {
            const float u = useC ? 0.37796447f : 0.40824829f;   // 1/sqrt(7), 1/sqrt(6)
            ss = 0.f;
            for (int k = 0; k < 7; ++k)
            {
                if (! useC && k == 0) continue;
                g[k] = (1.f - b) * g[k] + b * u;
                ss += g[k] * g[k];
            }
            nrm = 1.f / std::sqrt (std::max (ss, 1e-20f));
            for (int k = 0; k < 7; ++k) g[k] *= nrm;
        }
    }

    inline uint64_t splitmix (uint64_t x)
    {
        x += 0x9E3779B97F4A7C15ull;
        x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
        x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
        return x ^ (x >> 31);
    }
    // random knot value in [-1, 1], pushed outwards (sign * sqrt|u|)
    inline double knot (int seed, int64_t k)
    {
        const uint64_t h = splitmix (((uint64_t) (uint32_t) seed << 32) ^ (uint64_t) k ^ 0x5DEECE66Dull * (uint64_t) (uint32_t) seed);
        const double u = (double) (h >> 11) * (1.0 / 9007199254740992.0) * 2.0 - 1.0;
        return u < 0.0 ? -std::sqrt (-u) : std::sqrt (u);
    }
    // uniform cubic B-spline through random knots: smooth (C2), stays inside [-1, 1]
    inline double wander (int seed, double kp)
    {
        const double fl = std::floor (kp);
        const int64_t i = (int64_t) fl;
        const double t = kp - fl, t2 = t * t, t3 = t2 * t;
        const double b0 = (1.0 - t) * (1.0 - t) * (1.0 - t) / 6.0;
        const double b1 = (3.0 * t3 - 6.0 * t2 + 4.0) / 6.0;
        const double b2 = (-3.0 * t3 + 3.0 * t2 + 3.0 * t + 1.0) / 6.0;
        const double b3 = t3 / 6.0;
        return b0 * knot (seed, i - 1) + b1 * knot (seed, i) + b2 * knot (seed, i + 1) + b3 * knot (seed, i + 2);
    }

    struct Biquad
    {
        float b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void lowpass (double fc, double q, double sr)
        {
            const double w = 2.0 * kPiD * fc / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q), a0 = 1.0 + al;
            b0 = (float) ((1.0 - c) * 0.5 / a0); b1 = (float) ((1.0 - c) / a0); b2 = b0;
            a1 = (float) (-2.0 * c / a0); a2 = (float) ((1.0 - al) / a0);
        }
        float run (float x)
        {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
        void flush() { if (std::fabs (z1) < 1e-15f) z1 = 0.f; if (std::fabs (z2) < 1e-15f) z2 = 0.f; }
    };
} // namespace detail

//==============================================================================
class Engine
{
public:
    static constexpr int P = 32;   // control period (samples)

    // Message thread or audio thread while not processing. Allocates.
    void prepare (double sampleRate, int /*maxBlock*/)
    {
        sr_ = (std::isfinite (sampleRate) && sampleRate > 1000.0) ? sampleRate : 48000.0;
        const int need = (int) std::ceil (kMaxDistM / kSpeedOfSound * sr_) + 4 * P + 16;
        int sz = 1; while (sz < need) sz <<= 1;
        for (auto& l : line_) l.assign ((size_t) sz, 0.f);
        mask_ = (uint32_t) sz - 1u;
        maxDelay_ = (double) (need - 2 * P - 8);
        lfe1_.lowpass (120.0, 0.54119610, sr_);
        lfe2_.lowpass (120.0, 1.30656296, sr_);
        aG_ = (float) std::exp (-P / (0.006 * sr_));   // pan gains, 6 ms two-pole
        aD_ = (float) std::exp (-P / (0.040 * sr_));   // distance, 40 ms two-pole
        aT_ = (float) std::exp (-P / (0.020 * sr_));   // trim / LFE send, 20 ms two-pole
        peakFall_ = (float) std::exp (-P / (0.3 * sr_)); // ~26 dB/s
        xfLen_ = std::max (P, (int) std::lround (0.040 * sr_ / P) * P);
        prepared_ = true;
        reset();
    }

    // Clears all state; the next control period snaps every smoother to its target.
    void reset()
    {
        for (auto& l : line_) std::fill (l.begin(), l.end(), 0.f);
        w_ = 0; ph_ = 0; snap_ = true;
        acc_ = 0.0; kp_ = 0.0; stopped_ = false;
        wasPlaying_ = playing_;
        prevMode_ = p_.mode; prevRestart_ = p_.restartCount;
        prevDelayOn_ = p_.delayOn; prevDoppler_ = p_.doppler;
        std::memset (gCur_, 0, sizeof (gCur_)); std::memset (gStep_, 0, sizeof (gStep_)); std::memset (gTgt_, 0, sizeof (gTgt_));
        std::memset (gs1_, 0, sizeof (gs1_)); std::memset (gs2_, 0, sizeof (gs2_));
        lfeCur_ = lfeStep_ = lfeTgt_ = 0.f;
        ax1_[0] = ax1_[1] = ay1_[0] = ay1_[1] = 0.f; amCur_ = amStep_ = amTgt_ = 0.f;
        lfe1_.z1 = lfe1_.z2 = lfe2_.z1 = lfe2_.z2 = 0.f;
        for (int c = 0; c < 4; ++c) rdX_[c] = rdY_[c] = 0.f;
        rdCur_ = rdStep_ = rdTgt_ = 0.f; pn1_ = pn2_ = 1.f;
        dCur_ = dStep_ = dOld_ = 0.0; xfActive_ = false; xfPos_ = 0;
        xgCur_[0] = 1.f; xgCur_[1] = 0.f; xgStep_[0] = xgStep_[1] = 0.f;
        for (int c = 0; c < kNumOut; ++c) peak_[c] = 0.f;
        publishView();
    }

    // Audio thread (between process() calls). Values are sanitised (clamped, NaN -> default).
    void setParams (const Params& in)
    {
        using detail::fin;
        const Params d;
        Params p = in;
        p.angle     = fin (in.angle, d.angle, -180.f, 180.f);
        p.dist      = fin (in.dist, d.dist, 0.f, 1.f);
        p.distMaxM  = fin (in.distMaxM, d.distMaxM, 1.f, kMaxDistM);
        p.spread    = fin (in.spread, d.spread, 0.f, 1.f);
        p.focus     = fin (in.focus, d.focus, 0.f, 1.f);
        p.width     = fin (in.width, d.width, 0.f, 180.f);
        p.useCentre = in.useCentre ? 1 : 0;
        p.rolloff   = fin (in.rolloff, d.rolloff, 0.f, 24.f);
        p.refDistM  = fin (in.refDistM, d.refDistM, 0.1f, 10.f);
        p.floorDb   = fin (in.floorDb, d.floorDb, -96.f, 0.f);
        p.air       = fin (in.air, d.air, 0.f, 1.f);
        p.closeBright = fin (in.closeBright, d.closeBright, 0.f, 1.f);
        p.closeM    = fin (in.closeM, d.closeM, 0.5f, 30.f);
        p.rearDark  = fin (in.rearDark, d.rearDark, 0.f, 1.f);
        p.keepLR    = in.keepLR ? 1 : 0;
        p.hardOut   = std::clamp (in.hardOut, 0, 5);
        p.delayOn   = in.delayOn ? 1 : 0;
        p.doppler   = in.doppler ? 1 : 0;
        p.distSpreadOn = in.distSpreadOn ? 1 : 0;
        p.distSpread = fin (in.distSpread, d.distSpread, 0.f, 1.f);
        p.lfeSend   = fin (in.lfeSend, d.lfeSend, 0.f, 1.f);
        p.trimDb    = fin (in.trimDb, d.trimDb, -24.f, 12.f);
        p.mode      = std::clamp (in.mode, 0, kNumModes - 1);
        p.speed     = fin (in.speed, d.speed, 1.f, 720.f);
        p.orbitDir  = in.orbitDir < 0 ? -1 : 1;
        p.sync      = in.sync ? 1 : 0;
        p.syncBeats = fin (in.syncBeats, d.syncBeats, 0.25f, 16.f);
        p.loop      = in.loop ? 1 : 0;
        p.phase     = fin (in.phase, d.phase, 0.f, 1.f);
        p.restartOnPlay = in.restartOnPlay ? 1 : 0;
        p.pathA     = fin (in.pathA, d.pathA, -180.f, 180.f);
        p.pathB     = fin (in.pathB, d.pathB, -180.f, 180.f);
        p.fig8Angle = fin (in.fig8Angle, d.fig8Angle, 0.f, 180.f);
        p.fig8Dist  = fin (in.fig8Dist, d.fig8Dist, 0.f, 1.f);
        p.wanderAmount = fin (in.wanderAmount, d.wanderAmount, 0.f, 180.f);
        p.wanderRate = fin (in.wanderRate, d.wanderRate, 0.01f, 10.f);
        p_ = p;
    }

    // Audio thread, once per block before process(): ppq = position at the block's first sample.
    void setTransport (double bpm, double ppq, bool playing)
    {
        bpm_ = (std::isfinite (bpm) && bpm > 1.0) ? std::min (bpm, 999.0) : 120.0;
        ppq_ = std::isfinite (ppq) ? ppq : 0.0;
        playing_ = playing;
        blockOff_ = 0;
    }

    // inR == nullptr: mono. out: 8 planar channels (kit order), all written.
    // out[c] may alias inL / inR (in-place is safe: each sample's inputs are read before its outputs are written).
    void process (const float* inL, const float* inR, float* const* out, int n)
    {
        if (! prepared_ || n <= 0) return;
        const bool stereo = inR != nullptr;
        const uint32_t mask = mask_;
        float* lineL = line_[0].data();
        float* lineR = line_[1].data();
        int i = 0;
        while (i < n)
        {
            if (ph_ == 0) control (stereo);
            const int len = std::min (n - i, P - ph_);
            const bool useDelay = xfActive_ || dCur_ > 0.0 || dStep_ != 0.0;
            const bool rdOn = rdTgt_ > 0.f || rdCur_ > 0.f || rdStep_ != 0.f;
            for (int j = 0; j < len; ++j, ++i)
            {
                const float xL = inL[i];
                const float xR = stereo ? inR[i] : 0.f;
                lineL[w_] = xL;
                if (stereo) lineR[w_] = xR;
                float dL = xL, dR = xR;
                if (useDelay)
                {
                    dCur_ += dStep_;
                    if (xfActive_)
                    {
                        xgCur_[0] += xgStep_[0]; xgCur_[1] += xgStep_[1];
                        dL = xgCur_[0] * read (lineL, dOld_) + xgCur_[1] * read (lineL, dCur_);
                        if (stereo) dR = xgCur_[0] * read (lineR, dOld_) + xgCur_[1] * read (lineR, dCur_);
                    }
                    else
                    {
                        dL = read (lineL, dCur_);
                        if (stereo) dR = read (lineR, dCur_);
                    }
                }
                w_ = (w_ + 1u) & mask;

                const float m = stereo ? 0.5f * (dL + dR) : dL;
                // air absorption (bilinear 1-pole low-pass, faded in over the first 1/8 of the
                // distance range so dist 0 / air 0 is exactly transparent)
                amCur_ += amStep_;
                float lL = ab0_ * (dL + ax1_[0]) - aa1_ * ay1_[0];
                if (std::fabs (lL) < 1e-20f) lL = 0.f;   // fast-decaying pole: flush per sample
                ax1_[0] = dL; ay1_[0] = lL;
                const float yL = dL + amCur_ * (lL - dL);
                float yR = 0.f;
                if (stereo)
                {
                    float lR = ab0_ * (dR + ax1_[1]) - aa1_ * ay1_[1];
                    if (std::fabs (lR) < 1e-20f) lR = 0.f;
                    ax1_[1] = dR; ay1_[1] = lR;
                    yR = dR + amCur_ * (lR - dR);
                }
                const float lf = lfe2_.run (lfe1_.run (m));

                lfeCur_ += lfeStep_;
                for (int k = 0; k < 7; ++k) { gCur_[0][k] += gStep_[0][k]; gCur_[1][k] += gStep_[1][k]; }

                float o[8];
                if (stereo)
                    for (int k = 0; k < 7; ++k) o[detail::kRingOut[k]] = gCur_[0][k] * yL + gCur_[1][k] * yR;
                else
                    for (int k = 0; k < 7; ++k) o[detail::kRingOut[k]] = gCur_[0][k] * yL;
                o[OutLFE] = lfeCur_ * lf;
                if (rdOn)
                {
                    rdCur_ += rdStep_;
                    for (int c = 0; c < 4; ++c)
                    {
                        const float x = o[OutLs + c];
                        float y = rdB0_[c] * (x + rdX_[c]) - rdA1_[c] * rdY_[c];
                        if (std::fabs (y) < 1e-20f) y = 0.f;
                        rdX_[c] = x; rdY_[c] = y;
                        o[OutLs + c] = x + rdCur_ * (y - x);
                    }
                }
                for (int c = 0; c < kNumOut; ++c)
                {
                    out[c][i] = o[c];
                    const float a = std::fabs (o[c]);
                    if (a > peak_[c]) peak_[c] = a;
                }
            }
            ph_ = (ph_ + len) % P;
            blockOff_ += len;
        }
        publishView();
    }

    // Any thread (seqlock snapshot, updated at the end of every process() call).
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
        std::memcpy (&v, &snapView_, sizeof (View));
    }

    // Always 0: the pre-delay is a distance effect, not processing latency (reporting it
    // would make the host compensate it away).
    int getLatencySamples() const { return 0; }

    // Pure function (any thread): unit-energy speaker gains, kit order, [OutLFE] = 0.
    static void speakerGains (float angleDeg, float spread, float focus, bool useCentre, float gains[8])
    {
        float g[7];
        detail::ringGains (angleDeg, spread, focus, useCentre, g);
        for (int c = 0; c < 8; ++c) gains[c] = 0.f;
        for (int k = 0; k < 7; ++k) gains[detail::kRingOut[k]] = g[k];
    }

    // Helpers (pure, exposed for the UI and tests)
    static float distanceGainDb (float distM, float refDistM, float rolloffDb, float floorDb)
    {
        const float r = std::max (distM, refDistM);
        return std::max (floorDb, -rolloffDb * std::log2 (r / refDistM));
    }
    // The Distance control is a log curve over the metres: metres = max * (e^(4 d) - 1) / (e^4 - 1). The first part of the
    // control stays close (the level falls gently there) and the metres pile up toward 1. (Linear in metres made the
    // level drop 20 dB by mid-control.) distFor() is the inverse.
    static float metresAt (float dist01, float maxM)
    {
        const float d = std::min (1.f, std::max (0.f, dist01));
        return maxM * (std::exp (4.f * d) - 1.f) / (std::exp (4.f) - 1.f);
    }
    static float distFor (float metres, float maxM)
    {
        const float u = std::min (1.f, std::max (0.f, metres / std::max (1e-6f, maxM)));
        return std::log (1.f + u * (std::exp (4.f) - 1.f)) * 0.25f;
    }
    static float airCutoffHz (float dist01, float air) { return 20000.f * std::pow (8.f, -air * dist01); }

    // Effective spread after the distance-spread option (dist01 = 0..1).
    static float effectiveSpread (float spread, float dist01, bool on, float amount)
    {
        if (! on) return spread;
        const float nf = std::max (0.f, 1.f - 4.f * dist01);
        const float s = spread + amount * ((1.f - spread) * 0.5f * nf * nf - spread * 0.5f * dist01);
        return std::clamp (s, 0.f, 1.f);
    }

private:
    // fractional delay read (d in samples, d >= 0); w_ holds the newest sample
    float read (const float* buf, double d) const
    {
        const double fl = std::floor (d);
        const float fr = (float) (d - fl);
        const uint32_t i0 = (w_ - (uint32_t) fl) & mask_;          // delay fl
        const uint32_t i1 = (i0 - 1u) & mask_;                      // delay fl + 1
        if (fl < 1.0) return buf[i0] + fr * (buf[i1] - buf[i0]);
        const float ym1 = buf[(i0 + 1u) & mask_], y0 = buf[i0], y1 = buf[i1], y2 = buf[(i1 - 1u) & mask_];
        const float c1 = 0.5f * (y1 - ym1);
        const float c2 = ym1 - 2.5f * y0 + 2.f * y1 - 0.5f * y2;
        const float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
        return ((c3 * fr + c2) * fr + c1) * fr + y0;
    }

    static double frac (double x) { return x - std::floor (x); }

    // two-pole (two cascaded one-poles) smoother step; lands exactly on the target
    // when within 1e-9 (no endless decay into denormals)
    static void sm2 (float& a, float& b, float target, float c)
    {
        a += (target - a) * c;
        b += (a - b) * c;
        if (std::fabs (target - a) < 1e-9f && std::fabs (target - b) < 1e-9f) a = b = target;
    }

    // ---- motion: advances one control period, returns the trajectory at its end ----
    void advanceMotion()
    {
        const Params& p = p_;
        const double dt = P / sr_;
        const bool play = playing_;
        if (p.mode != prevMode_ || p.restartCount != prevRestart_) { acc_ = 0.0; kp_ = 0.0; stopped_ = false; }
        if (play && ! wasPlaying_ && p.restartOnPlay) { acc_ = 0.0; kp_ = 0.0; stopped_ = false; }
        prevMode_ = p.mode; prevRestart_ = p.restartCount; wasPlaying_ = play;

        const int mode = p.mode;
        float span = 1.f;
        if (mode == ModeLine)  span = std::max (1.f, std::fabs (detail::wrap180 (p.pathB - p.pathA)));
        if (mode == ModeSweep) span = std::max (1.f, std::fabs (p.pathB - p.pathA));

        double rate = 0.0; // cycles per second
        if (p.sync) rate = bpm_ / (60.0 * p.syncBeats);
        else if (mode == ModeOrbit || mode == ModeFigure8) rate = p.speed / 360.0;
        else if (mode == ModeLine || mode == ModeSweep)    rate = p.speed / (2.0 * span);
        const double endAcc = (mode == ModeLine || mode == ModeSweep) ? 0.5 : 1.0;

        moving_ = 0;
        if (mode == ModeRandom)
        {
            kp_ += p.wanderRate * dt;
            moving_ = 1;
        }
        else if (mode != ModeStill)
        {
            if (p.sync && play && p.loop)
            {
                const double ppqEnd = ppq_ + (double) (blockOff_ + P) * bpm_ / (60.0 * sr_);
                acc_ = ppqEnd / p.syncBeats;
                stopped_ = false;
                moving_ = 1;
            }
            else if (! stopped_)
            {
                acc_ += rate * dt;
                if (! p.loop && acc_ >= endAcc) { acc_ = endAcc; stopped_ = true; }
                moving_ = stopped_ ? 0 : 1;
            }
        }

        const double ph = frac (acc_ + p.phase);
        phaseView_ = (mode == ModeStill || mode == ModeRandom) ? 0.f : (float) ph;
        double off = 0.0, d = p.dist;
        pathA_ = pathB_ = p.angle;
        switch (mode)
        {
            case ModeOrbit: off = p.orbitDir * 360.0 * ph; break;
            case ModeLine:
            {
                // straight chord between the two ring points; distance dips mid-path
                const double a = (p.angle + p.pathA) * detail::kPiD / 180.0;
                const double b = (p.angle + p.pathA + detail::wrap180 (p.pathB - p.pathA)) * detail::kPiD / 180.0;
                const double t = ph < 0.5 ? 2.0 * ph : 2.0 - 2.0 * ph;
                const double x = std::sin (a) + (std::sin (b) - std::sin (a)) * t;
                const double y = std::cos (a) + (std::cos (b) - std::cos (a)) * t;
                const double r = std::sqrt (x * x + y * y);
                off = (r > 1e-9 ? std::atan2 (x, y) * 180.0 / detail::kPiD : p.angle + p.pathA + (p.pathB - p.pathA) * t) - p.angle;
                d = p.dist * std::min (1.0, r);
                pathA_ = detail::wrap180 (p.angle + p.pathA); pathB_ = detail::wrap180 (p.angle + p.pathB);
                break;
            }
            case ModeSweep:
                off = p.pathA + (p.pathB - p.pathA) * 0.5 * (1.0 - std::cos (2.0 * detail::kPiD * ph));
                pathA_ = detail::wrap180 (p.angle + p.pathA); pathB_ = detail::wrap180 (p.angle + p.pathB);
                break;
            case ModeFigure8:
                off = p.fig8Angle * std::sin (2.0 * detail::kPiD * ph);
                d = p.dist + p.fig8Dist * std::sin (4.0 * detail::kPiD * ph);
                break;
            case ModeRandom: off = p.wanderAmount * detail::wander (p.seed, kp_); break;
            default: break;
        }
        posAngle_ = detail::wrap180 ((float) (p.angle + off));
        posDist_ = std::clamp ((float) d, 0.f, 1.f);
    }

    void control (bool stereo)
    {
        const Params& p = p_;
        const bool snap = snap_;
        snap_ = false;

        advanceMotion();

        // distance (two-pole smoothed)
        if (snap) { d1_ = d2_ = posDist_; }
        else sm2 (d1_, d2_, posDist_, 1.f - aD_);
        const float dsm = d2_;
        const float distM = metresAt (dsm, p.distMaxM);
        levelDb_ = distanceGainDb (distM, p.refDistM, p.rolloff, p.floorDb);
        const float level = std::pow (10.f, levelDb_ * 0.05f);

        // trim / LFE send
        const float trimT = std::pow (10.f, p.trimDb * 0.05f);
        if (snap) { tr1_ = tr2_ = trimT; ls1_ = ls2_ = (p.hardOut == 5 ? 1.f : p.lfeSend); }
        else
        {
            sm2 (tr1_, tr2_, trimT, 1.f - aT_);
            sm2 (ls1_, ls2_, p.hardOut == 5 ? 1.f : p.lfeSend, 1.f - aT_);
        }
        const float outG = level * tr2_;

        // air absorption coefficients
        // Close Brightness: full highs up to closeM metres, then the cutoff falls with distance (the lower of it and the air cutoff wins)
        float closeCut = 20000.f, amClose = 0.f;
        if (p.closeBright > 0.f && distM > p.closeM)
        {
            const float r = distM / p.closeM;
            closeCut = 20000.f * std::pow (r, -1.5f * p.closeBright);
            amClose = std::clamp (2.f * p.closeBright * (r - 1.f), 0.f, 1.f);
        }
        airHz_ = std::min ({ airCutoffHz (dsm, p.air), closeCut, (float) (0.45 * sr_) });
        const double K = std::tan (detail::kPiD * airHz_ / sr_);
        ab0_ = (float) (K / (1.0 + K));
        aa1_ = (float) ((K - 1.0) / (K + 1.0));
        const float amT = std::max (std::clamp (p.air * dsm * 8.f, 0.f, 1.f), amClose);
        amCur_ = snap ? amT : amTgt_;
        amTgt_ = amT;
        amStep_ = (amT - amCur_) * (1.f / P);

        // pan targets
        const float sp = effectiveSpread (p.spread, dsm, p.distSpreadOn != 0, p.distSpread);
        const bool useC = p.useCentre != 0;
        float t[2][7];
        if (stereo)
        {
            const float h = (p.keepLR && std::fabs (posAngle_) > 90.f) ? -0.5f * p.width : 0.5f * p.width;
            srcAng_[0] = detail::wrap180 (posAngle_ - h);
            srcAng_[1] = detail::wrap180 (posAngle_ + h);
            detail::ringGains (srcAng_[0], sp, p.focus, useC, t[0]);
            detail::ringGains (srcAng_[1], sp, p.focus, useC, t[1]);
        }
        else
        {
            srcAng_[0] = srcAng_[1] = posAngle_;
            detail::ringGains (posAngle_, sp, p.focus, useC, t[0]);
            std::memcpy (t[1], t[0], sizeof (t[0]));
        }
        // Hard Output: a fixed place instead of the ring (ring index: 0 C, 1 R, 2 Rs, 3 Rsr, 4 Lsr, 5 Ls, 6 L)
        constexpr int kHardL[6] = { 0, 6, 0, 5, 4, 0 }, kHardR[6] = { 0, 1, 0, 2, 3, 0 };
        if (p.hardOut >= 1 && p.hardOut <= 4)
        {
            for (int s = 0; s < 2; ++s) for (int k = 0; k < 7; ++k) t[s][k] = 0.f;
            const int kl = kHardL[p.hardOut], kr = kHardR[p.hardOut];
            if (p.hardOut == 2)
            {
                if (stereo) { t[0][0] = 0.7071068f; t[1][0] = 0.7071068f; }
                else { t[0][0] = 1.f; t[1][0] = 1.f; }
            }
            else if (stereo) { t[0][kl] = 1.f; t[1][kr] = 1.f; }
            else { t[0][kl] = t[0][kr] = 0.7071068f; t[1][kl] = t[1][kr] = 0.7071068f; }
        }
        // LFE only: the pan gains fade to nothing (a plain ramp, so the renormalisation below cannot lift the tail), the LFE send goes to 1
        const float panOnT = p.hardOut == 5 ? 0.f : 1.f;
        if (snap) pn1_ = pn2_ = panOnT; else sm2 (pn1_, pn2_, panOnT, 1.f - aT_);
        if (snap || stereo != wasStereo_)
            for (int s = 0; s < 2; ++s)
                for (int k = 0; k < 7; ++k) gs1_[s][k] = gs2_[s][k] = t[s][k];
        wasStereo_ = stereo;
        const float cg = 1.f - aG_;
        for (int s = 0; s < 2; ++s)
        {
            float ss = 0.f;
            for (int k = 0; k < 7; ++k)
            {
                sm2 (gs1_[s][k], gs2_[s][k], t[s][k], cg);
                ss += gs2_[s][k] * gs2_[s][k];
            }
            // renormalise: a crossfade between two gain vectors never dips in energy
            const float nrm = pn2_ * outG / std::sqrt (std::max (ss, 1e-20f));
            for (int k = 0; k < 7; ++k)
            {
                const float tg = gs2_[s][k] * nrm;
                gCur_[s][k] = snap ? tg : gTgt_[s][k];      // exact end of the previous ramp
                gTgt_[s][k] = tg;
                gStep_[s][k] = (tg - gCur_[s][k]) * (1.f / P);
            }
        }
        const float lfeT = ls2_ * outG;
        lfeCur_ = snap ? lfeT : lfeTgt_;
        lfeTgt_ = lfeT;
        lfeStep_ = (lfeT - lfeCur_) * (1.f / P);

        // pre-delay
        const double T = p.delayOn ? std::min (maxDelay_, (double) distM / kSpeedOfSound * sr_) : 0.0;
        dCur_ = dEnd_;                  // exact end of the previous ramp
        if (xfActive_)
        {
            xfPos_ += P;
            if (xfPos_ >= xfLen_) { xfActive_ = false; xgCur_[0] = 0.f; xgCur_[1] = 1.f; }
        }
        const bool toggled = p.delayOn != prevDelayOn_ || p.doppler != prevDoppler_;
        prevDelayOn_ = p.delayOn; prevDoppler_ = p.doppler;
        double end = dCur_;
        if (snap) { dCur_ = end = T; xfActive_ = false; }
        else
        {
            const double diff = T - dCur_;
            const bool dop = p.doppler && p.delayOn;
            const double jump = dop ? 0.1 * sr_ : 0.02 * sr_;
            if (! xfActive_ && (toggled || std::fabs (diff) > jump))
            {
                xfActive_ = true; xfPos_ = 0;
                dOld_ = dCur_; dCur_ = end = T;
            }
            else
            {
                const double maxRate = dop ? 0.5 : 0.001;   // samples of delay change per sample
                end = dCur_ + std::clamp (diff, -maxRate * P, maxRate * P);
            }
        }
        if (end < 1e-9) end = 0.0;
        dEnd_ = end;
        dStep_ = (end - dCur_) / P;
        if (xfActive_)
        {
            const float a0 = (float) xfPos_ / (float) xfLen_, a1 = (float) (xfPos_ + P) / (float) xfLen_;
            const float o0 = std::cos (a0 * detail::kPi * 0.5f), o1 = std::cos (std::min (a1, 1.f) * detail::kPi * 0.5f);
            const float n0 = std::sin (a0 * detail::kPi * 0.5f), n1 = std::sin (std::min (a1, 1.f) * detail::kPi * 0.5f);
            xgCur_[0] = o0; xgCur_[1] = n0;
            xgStep_[0] = (o1 - o0) / P; xgStep_[1] = (n1 - n0) / P;
        }
        else { xgStep_[0] = xgStep_[1] = 0.f; }

        // Rear Darkness: one-pole low-pass on Ls Rs (sides) and Lsr Rsr (rears), faded in with the amount
        {
            const float a = p.rearDark;
            const float hz[4] = { 20000.f * std::pow (10.f, -0.5f * a), 20000.f * std::pow (10.f, -0.5f * a),
                                  20000.f * std::pow (10.f, -a),        20000.f * std::pow (10.f, -a) };
            for (int c = 0; c < 4; ++c)
            {
                const double Kd = std::tan (detail::kPiD * std::min ((double) hz[c], 0.45 * sr_) / sr_);
                rdB0_[c] = (float) (Kd / (1.0 + Kd));
                rdA1_[c] = (float) ((Kd - 1.0) / (Kd + 1.0));
            }
            const float rdT = std::clamp (a * 8.f, 0.f, 1.f);
            rdCur_ = snap ? rdT : rdTgt_;
            rdTgt_ = rdT;
            rdStep_ = (rdT - rdCur_) * (1.f / P);
            if (rdT == 0.f && rdCur_ == 0.f) for (int c = 0; c < 4; ++c) rdX_[c] = rdY_[c] = 0.f;
        }

        // denormal / tail flush (exact zero after silence)
        auto fl = [] (float& v) { if (std::fabs (v) < 1e-15f) v = 0.f; };
        fl (ax1_[0]); fl (ax1_[1]); fl (ay1_[0]); fl (ay1_[1]);
        lfe1_.flush(); lfe2_.flush();

        for (int c = 0; c < kNumOut; ++c) peak_[c] *= peakFall_;
    }

    void publishView()
    {
        View v {};
        v.angleDeg = posAngle_;
        v.distance = posDist_;
        v.distM = metresAt (posDist_, p_.distMaxM);
        for (int c = 0; c < 8; ++c) v.gain[c] = 0.f;
        for (int k = 0; k < 7; ++k)
        {
            const float a = gCur_[0][k], b = gCur_[1][k];
            v.gain[detail::kRingOut[k]] = wasStereo_ ? std::sqrt (0.5f * (a * a + b * b)) : a;
        }
        v.gain[OutLFE] = lfeCur_;
        for (int c = 0; c < kNumOut; ++c) v.outPeakDb[c] = 20.f * std::log10 (std::max (peak_[c], 1e-6f));
        v.pathAngleA = pathA_; v.pathAngleB = pathB_;
        v.phase = phaseView_;
        v.moving = moving_;
        v.numSources = wasStereo_ ? 2 : 1;
        v.srcAngleDeg[0] = srcAng_[0]; v.srcAngleDeg[1] = srcAng_[1];
        v.levelDb = levelDb_;
        v.delayMs = (float) (dCur_ / sr_ * 1000.0);
        v.airHz = airHz_;

        const uint32_t s0 = seq_.load (std::memory_order_relaxed);
        seq_.store (s0 + 1u, std::memory_order_relaxed);
        std::atomic_thread_fence (std::memory_order_release);
        std::memcpy (&snapView_, &v, sizeof (View));
        std::atomic_thread_fence (std::memory_order_release);
        seq_.store (s0 + 2u, std::memory_order_release);
    }

    //--------------------------------------------------------------------------
    Params p_;
    double sr_ = 48000.0, bpm_ = 120.0, ppq_ = 0.0;
    bool prepared_ = false, playing_ = false, wasPlaying_ = false, snap_ = true, stopped_ = false, wasStereo_ = false;
    int blockOff_ = 0, ph_ = 0, prevMode_ = 0, prevRestart_ = 0, prevDelayOn_ = 0, prevDoppler_ = 0, moving_ = 0;
    double acc_ = 0.0, kp_ = 0.0;

    std::vector<float> line_[2];
    uint32_t mask_ = 0, w_ = 0;
    double maxDelay_ = 0.0;
    double dCur_ = 0.0, dStep_ = 0.0, dEnd_ = 0.0, dOld_ = 0.0;
    bool xfActive_ = false; int xfPos_ = 0, xfLen_ = 1920;
    float xgCur_[2] = { 1.f, 0.f }, xgStep_[2] = {};

    float aG_ = 0.f, aD_ = 0.f, aT_ = 0.f, peakFall_ = 0.f;
    float gs1_[2][7] = {}, gs2_[2][7] = {}, gCur_[2][7] = {}, gStep_[2][7] = {}, gTgt_[2][7] = {};
    float d1_ = 0.f, d2_ = 0.f, tr1_ = 1.f, tr2_ = 1.f, ls1_ = 0.f, ls2_ = 0.f;
    float lfeCur_ = 0.f, lfeStep_ = 0.f, lfeTgt_ = 0.f;
    float ab0_ = 1.f, aa1_ = 0.f, ax1_[2] = {}, ay1_[2] = {}, amCur_ = 0.f, amStep_ = 0.f, amTgt_ = 0.f;
    detail::Biquad lfe1_, lfe2_;
    float rdB0_[4] = {}, rdA1_[4] = {}, rdX_[4] = {}, rdY_[4] = {}, rdCur_ = 0.f, rdStep_ = 0.f, rdTgt_ = 0.f;
    float pn1_ = 1.f, pn2_ = 1.f;

    float posAngle_ = 0.f, posDist_ = 0.f, srcAng_[2] = {}, pathA_ = 0.f, pathB_ = 0.f, phaseView_ = 0.f;
    float levelDb_ = 0.f, airHz_ = 20000.f;
    float peak_[kNumOut] = {};
    View snapView_ {};
    std::atomic<uint32_t> seq_ { 0 };
};

} // namespace pan71
