#pragma once
// Bedmaker ("Ambience Bed") engine for Upmix71: turns a mono or stereo ambience
// (rain, wind, crowd, cave) into a 7.1 bed. Plain C++17, header-only, no JUCE,
// no allocation after prepare().
//
// Output (planar, 8 channels) in THIS order:  L R C LFE Ls Rs Lsr Rsr
//   (Ls/Rs = side ring, Lsr/Rsr = rear ring). Note the Upmix71 processor writes
//   L R C LFE Lb Rb Ls Rs, so map out8[4..5] -> its slots 6..7 and out8[6..7] -> 4..5.
//
//  - Front L/R: the source as is (Front level). Centre: mono sum (Centre level).
//  - Each ring channel: its own seeded, short modulated pre-delay + 6-stage allpass
//    diffuser of the matching input side, crossfaded (equal power) with the plain
//    mono sum by Width (0 = mono centre-line copy, 1 = fully decorrelated), then
//    darkened (one-pole low-pass on sides, two on rears, set by Darkness) and
//    scaled by the ring Level. Bass stays up front: the decorrelated copy is
//    high-passed at 100 Hz (12 dB/oct), the mono copy at 120 Hz (6 dB/oct, so it
//    cannot cancel against the fronts in a mono fold).
//  - Drift: slow seeded smooth-random modulation of each ring channel's pre-delay
//    (<= 1 ms, Hermite-interpolated), two allpass coefficients and its level.
//  - LFE: Linkwitz-Riley (4th order) 100 Hz low-pass of the mono sum.
//  - Zero latency. reset() returns to the exact post-prepare state for the seed.
//  - Changing the seed while running fades the rings out (~5 ms), swaps the
//    diffuser layout, clears the rings and fades them back in (no click).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace bed
{

struct Params
{
    float front     = 1.0f;   // 0..2   linear gain on L/R
    float centre    = 0.1f;   // 0..1   linear gain of the mono sum into C
    float sideLevel = 0.8f;   // 0..2   Ls/Rs level
    float sideWidth = 1.0f;   // 0..1   0 = mono copy, 1 = fully decorrelated
    float rearLevel = 0.7f;   // 0..2   Lsr/Rsr level
    float rearWidth = 1.0f;   // 0..1
    float drift     = 0.3f;   // 0..1   depth of the slow modulation
    float driftRate = 0.08f;  // 0.02..0.3 Hz
    float depthDark = 0.5f;   // 0..1   how much darker the rings get (rears more)
    float lfe       = 0.0f;   // 0..1   LFE feed level
    float seed      = 1.0f;   // integer value (rounded); same seed = same output
    float master    = 0.0f;   // dB, -24..+12
};

class Engine
{
public:
    static constexpr int kNumOut   = 8;
    static constexpr int kRings    = 4;   // Ls, Rs, Lsr, Rsr
    static constexpr int kStages   = 6;   // allpasses per ring channel
    static constexpr double kHpHz  = 100.0;   // decorrelated ring copies (12 dB/oct)
    static constexpr double kMonoHpHz = 120.0; // coherent (width 0) copy (6 dB/oct)
    static constexpr double kLfeHz = 100.0;
    static constexpr double kMaxModMs = 1.0;

    void prepare (double sampleRate)
    {
        fs = sampleRate > 1000.0 ? sampleRate : 44100.0;

        // input history: longest pre-delay + modulation + interpolation margin
        const int need = (int) std::ceil ((kPreMaxMs + kMaxModMs + 1.0) * 0.001 * fs) + 8;
        int size = 1;
        while (size < need) size <<= 1;
        histL.assign ((size_t) size, 0.0f);
        histR.assign ((size_t) size, 0.0f);
        histMask = size - 1;

        // allpass buffers sized for the longest length any seed can pick
        for (int k = 0; k < kRings; ++k)
            for (int j = 0; j < kStages; ++j)
            {
                const double maxMs = kApMs[j] * ringSpread (k) * kApJitterMax;
                ring[k].ap[j].buf.assign ((size_t) std::ceil (maxMs * 0.001 * fs) + 4, 0.0f);
            }

        makeButterworth (hpCoef, kHpHz, true);
        makeButterworth (lfeCoef, kLfeHz, false);
        hp1K = lpCoef (kMonoHpHz);

        prepared = true;
        activeSeed = seedOf (params);
        computeTargets();
        reset();
    }

    void reset()
    {
        if (! prepared) return;
        std::fill (histL.begin(), histL.end(), 0.0f);
        std::fill (histR.begin(), histR.end(), 0.0f);
        wp = 0;
        lfeA.clear(); lfeB.clear();
        midHpX = 0.0f;
        activeSeed = seedOf (params);
        applySeed (activeSeed);
        clearRings();
        fade = 1.0f; fadeDir = 0;
        snapSmoothers();
    }

    void setParams (const Params& p)
    {
        params = p;
        if (! prepared) return;
        computeTargets();
        const int s = seedOf (p);
        if (s != activeSeed && fadeDir == 0)
            fadeDir = -1;   // fade out, swap layout, fade in (handled in process)
    }

    int getLatencySamples() const { return 0; }

    // inR may be nullptr (mono). out8: 8 planar channel pointers, n samples each.
    void process (const float* inL, const float* inR, float* out8[8], int n)
    {
        if (! prepared || out8 == nullptr)
            return;
        if (inL == nullptr)
        {
            for (int c = 0; c < kNumOut; ++c)
                if (out8[c] != nullptr) std::memset (out8[c], 0, sizeof (float) * (size_t) std::max (0, n));
            return;
        }
        if (inR == nullptr) inR = inL;

        for (int i = 0; i < n; ++i)
        {
            // ---- per-sample parameter smoothing (one-pole, ~20 ms) ----
            for (int s = 0; s < kNumSm; ++s)
                sm[s] += smK * (tg[s] - sm[s]);

            // seed change: fade the rings out, re-layout, fade back in
            if (fadeDir != 0)
            {
                fade += (float) fadeDir * fadeStep;
                if (fadeDir < 0 && fade <= 0.0f)
                {
                    fade = 0.0f;
                    activeSeed = seedOf (params);
                    applySeed (activeSeed);
                    clearRings();
                    fadeDir = 1;
                }
                else if (fadeDir > 0 && fade >= 1.0f)
                {
                    fade = 1.0f;
                    fadeDir = seedOf (params) != activeSeed ? -1 : 0;
                }
            }

            const float xl = inL[i], xr = inR[i];
            const float mid = 0.5f * (xl + xr);
            histL[(size_t) wp] = xl;
            histR[(size_t) wp] = xr;

            midHpX = flush (midHpX + hp1K * (mid - midHpX));   // one-pole low-pass state
            const float midHp = mid - midHpX;                    // = 1st-order high-pass

            const float masterG = sm[smMaster];
            const float driftD  = sm[smDrift];
            const float modSamp = (float) (kMaxModMs * 0.001 * fs) * driftD;

            float ringOut[kRings];
            for (int k = 0; k < kRings; ++k)
            {
                Ring& r = ring[k];
                const bool rear = k >= 2;

                // modulators (always advanced, so the timeline does not depend on depth)
                const float mDelay = r.lfo[0].next();
                const float mG     = r.lfo[1].next();
                const float mLevel = r.lfo[2].next();

                // modulated pre-delay, 4-point Hermite read
                const float d = r.pre + modSamp * mDelay;
                const std::vector<float>& h = r.src == 0 ? histL : histR;
                float x = hermiteRead (h, d);

                // allpass diffuser; stages 1 and 3 get a drifting coefficient
                const float gMod = 0.08f * driftD * mG;
                for (int j = 0; j < kStages; ++j)
                {
                    float g = r.g[j];
                    if (j == 1) g += (g >= 0.0f ? gMod : -gMod);
                    else if (j == 3) g -= (g >= 0.0f ? gMod : -gMod);
                    x = r.ap[j].process (x, g);
                }

                // keep the bass up front: 2nd-order HP on the decorrelated copy; the
                // coherent mono copy gets a 1st-order HP (phase stays within 90 deg, so it
                // can never cancel against the fronts in a mono fold)
                x = (float) r.hp.process (hpCoef, (double) x);

                // width: equal-power blend of decorrelated copy and mono centre line
                const float wA = rear ? sm[smRearA] : sm[smSideA];
                const float wB = rear ? sm[smRearB] : sm[smSideB];
                float y = wA * x + wB * midHp;

                // darkness (rears darker: two poles at a lower cutoff)
                const float a = rear ? sm[smRearLp] : sm[smSideLp];
                r.lp1 += a * (y - r.lp1);
                y = r.lp1;
                if (rear)
                {
                    r.lp2 += a * (y - r.lp2);
                    y = r.lp2;
                }
                r.lp1 = flush (r.lp1); r.lp2 = flush (r.lp2);

                // level, with up to +-1.5 dB of drift
                const float lvl = (rear ? sm[smRear] : sm[smSide]) * (1.0f + 0.17f * driftD * mLevel);
                ringOut[k] = y * lvl * fade * masterG;
            }

            const float lfeOut = (float) lfeB.process (lfeCoef, lfeA.process (lfeCoef, (double) mid)) * sm[smLfe];

            put (out8[0], i, xl * sm[smFront] * masterG);
            put (out8[1], i, xr * sm[smFront] * masterG);
            put (out8[2], i, mid * sm[smCentre] * masterG);
            put (out8[3], i, lfeOut * masterG);
            put (out8[4], i, ringOut[0]);
            put (out8[5], i, ringOut[1]);
            put (out8[6], i, ringOut[2]);
            put (out8[7], i, ringOut[3]);

            wp = (wp + 1) & histMask;
        }
    }

private:
    // ---------------------------------------------------------------- helpers
    static constexpr double kPreMaxMs    = 32.0;
    static constexpr double kApJitterMax = 1.15;
    static constexpr double kApMs[kStages] = { 1.7, 2.9, 4.3, 6.1, 8.3, 11.9 };

    static double ringSpread (int k) { return 1.0 + 0.11 * k; }

    static float flush (float v) { return std::fabs (v) < 1.0e-20f ? 0.0f : v; }
    static void put (float* p, int i, float v) { if (p != nullptr) p[i] = v; }
    static int seedOf (const Params& p) { return (int) std::lround ((double) p.seed); }

    struct Rng
    {
        uint64_t s = 1;
        void seed (uint64_t v) { s = v * 0x9E3779B97F4A7C15ull + 0xD1B54A32D192ED03ull; next(); }
        uint64_t next()
        {
            uint64_t z = (s += 0x9E3779B97F4A7C15ull);
            z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
            z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
            return z ^ (z >> 31);
        }
        double uni() { return (double) (next() >> 11) * (1.0 / 9007199254740992.0); }   // [0,1)
        double bip() { return 2.0 * uni() - 1.0; }
    };

    // smooth random: a new random point each period, smoothstep between points
    struct Lfo
    {
        Rng rng;
        float a = 0, b = 0, ph = 0, inc = 0, rateMul = 1;
        void start (uint64_t s)
        {
            rng.seed (s);
            rateMul = (float) (0.7 + 0.6 * rng.uni());
            a = (float) rng.bip(); b = (float) rng.bip();
            ph = (float) rng.uni();
        }
        float next()
        {
            ph += inc;
            if (ph >= 1.0f)
            {
                ph -= 1.0f;
                a = b;
                b = (float) rng.bip();
            }
            const float s = ph * ph * (3.0f - 2.0f * ph);
            return a + (b - a) * s;
        }
    };

    struct Allpass
    {
        std::vector<float> buf;
        int len = 1, pos = 0;
        float process (float x, float g)
        {
            const float bo = buf[(size_t) pos];
            const float v = flush (x - g * bo);
            buf[(size_t) pos] = v;
            if (++pos >= len) pos = 0;
            return bo + g * v;
        }
        void clear() { std::fill (buf.begin(), buf.end(), 0.0f); pos = 0; }
    };

    struct BqCoef { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };
    struct Bq
    {
        double z1 = 0, z2 = 0;
        double process (const BqCoef& c, double x)
        {
            const double y = c.b0 * x + z1;
            z1 = c.b1 * x - c.a1 * y + z2;
            z2 = c.b2 * x - c.a2 * y;
            if (std::fabs (z1) < 1.0e-30) z1 = 0.0;
            if (std::fabs (z2) < 1.0e-30) z2 = 0.0;
            return y;
        }
        void clear() { z1 = z2 = 0.0; }
    };

    struct Ring
    {
        int src = 0;            // 0 = L, 1 = R
        float pre = 1.0f;       // pre-delay in samples
        float g[kStages] = {};
        Allpass ap[kStages];
        Lfo lfo[3];             // delay, coefficient, level
        float lp1 = 0, lp2 = 0;
        Bq hp;
    };

    void makeButterworth (BqCoef& c, double f, bool highpass) const
    {
        const double w0 = 2.0 * 3.14159265358979323846 * f / fs;
        const double cw = std::cos (w0), al = std::sin (w0) / (2.0 * 0.70710678118654752);
        const double a0 = 1.0 + al;
        if (highpass) { c.b0 = (1.0 + cw) * 0.5; c.b1 = -(1.0 + cw); c.b2 = c.b0; }
        else          { c.b0 = (1.0 - cw) * 0.5; c.b1 =  (1.0 - cw); c.b2 = c.b0; }
        c.b0 /= a0; c.b1 /= a0; c.b2 /= a0;
        c.a1 = -2.0 * cw / a0;
        c.a2 = (1.0 - al) / a0;
    }

    float hermiteRead (const std::vector<float>& h, float d) const
    {
        const int di = (int) d;              // d >= 1 always
        const float t = d - (float) di;
        const float pm1 = h[(size_t) ((wp - di + 1) & histMask)];
        const float p0  = h[(size_t) ((wp - di)     & histMask)];
        const float p1  = h[(size_t) ((wp - di - 1) & histMask)];
        const float p2  = h[(size_t) ((wp - di - 2) & histMask)];
        const float c1 = 0.5f * (p1 - pm1);
        const float c2 = pm1 - 2.5f * p0 + 2.0f * p1 - 0.5f * p2;
        const float c3 = 0.5f * (p2 - pm1) + 1.5f * (p0 - p1);
        return ((c3 * t + c2) * t + c1) * t + p0;
    }

    // seed -> pre-delays, allpass lengths/coefficients, modulator sequences
    void applySeed (int seedVal)
    {
        Rng r;
        r.seed ((uint64_t) (uint32_t) seedVal + 0x5EEDull);
        const double ms = 0.001 * fs;
        const double sideL = 7.0 + 5.0 * r.uni(),  sideOff = 2.5 + 3.5 * r.uni();
        const double rearL = 17.0 + 8.0 * r.uni(), rearOff = 2.5 + 3.5 * r.uni();
        const bool swapSide = r.uni() < 0.5, swapRear = r.uni() < 0.5;
        const double preMs[kRings] = {
            swapSide ? sideL + sideOff : sideL, swapSide ? sideL : sideL + sideOff,
            swapRear ? rearL + rearOff : rearL, swapRear ? rearL : rearL + rearOff };

        for (int k = 0; k < kRings; ++k)
        {
            Ring& rg = ring[k];
            rg.src = k & 1;
            rg.pre = (float) std::max (4.0, std::min (kPreMaxMs, preMs[k]) * ms);
            for (int j = 0; j < kStages; ++j)
            {
                const double jit = 0.85 + (kApJitterMax - 0.85) * r.uni();
                const int cap = (int) rg.ap[j].buf.size();
                rg.ap[j].len = std::max (2, std::min (cap, (int) std::lround (kApMs[j] * ringSpread (k) * jit * ms)));
                const double mag = 0.5 + 0.15 * r.uni();
                rg.g[j] = (float) ((r.uni() < 0.5 ? -1.0 : 1.0) * mag);
            }
            for (int m = 0; m < 3; ++m)
                rg.lfo[m].start (r.next());
        }
        updateLfoRates();
    }

    void clearRings()
    {
        for (auto& rg : ring)
        {
            for (auto& a : rg.ap) a.clear();
            rg.lp1 = rg.lp2 = 0.0f;
            rg.hp.clear();
        }
    }

    void updateLfoRates()
    {
        const double rate = std::max (0.02, std::min (0.3, (double) params.driftRate));
        for (auto& rg : ring)
            for (auto& l : rg.lfo)
                l.inc = (float) (rate * l.rateMul / fs);
    }

    static float clamp (float v, float lo, float hi) { return std::max (lo, std::min (hi, v)); }

    float lpCoef (double hz) const
    {
        hz = std::min (hz, 0.45 * fs);
        return (float) (1.0 - std::exp (-2.0 * 3.14159265358979323846 * hz / fs));
    }

    void computeTargets()
    {
        const Params& p = params;
        tg[smFront]  = clamp (p.front, 0.0f, 2.0f);
        tg[smCentre] = clamp (p.centre, 0.0f, 2.0f);
        tg[smSide]   = clamp (p.sideLevel, 0.0f, 2.0f);
        tg[smRear]   = clamp (p.rearLevel, 0.0f, 2.0f);
        const float sw = clamp (p.sideWidth, 0.0f, 1.0f), rw = clamp (p.rearWidth, 0.0f, 1.0f);
        tg[smSideA] = std::sin (sw * 1.5707963f); tg[smSideB] = std::cos (sw * 1.5707963f);
        tg[smRearA] = std::sin (rw * 1.5707963f); tg[smRearB] = std::cos (rw * 1.5707963f);
        tg[smDrift]  = clamp (p.drift, 0.0f, 1.0f);
        tg[smLfe]    = clamp (p.lfe, 0.0f, 2.0f);
        tg[smMaster] = (float) std::pow (10.0, (double) clamp (p.master, -60.0f, 24.0f) / 20.0);
        const double dk = clamp (p.depthDark, 0.0f, 1.0f);
        tg[smSideLp] = lpCoef (16000.0 * std::pow (7000.0 / 16000.0, dk));
        tg[smRearLp] = lpCoef (14000.0 * std::pow (3500.0 / 14000.0, dk));
        smK = (float) (1.0 - std::exp (-1.0 / (0.020 * fs)));
        fadeStep = (float) (1.0 / (0.005 * fs));
        updateLfoRates();
    }

    void snapSmoothers() { for (int s = 0; s < kNumSm; ++s) sm[s] = tg[s]; }

    // smoothed parameter slots
    enum { smFront, smCentre, smSide, smRear, smSideA, smSideB, smRearA, smRearB,
           smDrift, smLfe, smMaster, smSideLp, smRearLp, kNumSm };

    Params params;
    double fs = 44100.0;
    bool prepared = false;
    int activeSeed = 1;

    std::vector<float> histL, histR;
    int histMask = 0, wp = 0;

    Ring ring[kRings];
    BqCoef hpCoef, lfeCoef;
    Bq lfeA, lfeB;
    float midHpX = 0.0f, hp1K = 0.01f;

    float tg[kNumSm] = {}, sm[kNumSm] = {};
    float smK = 0.001f;
    float fade = 1.0f, fadeStep = 0.005f;
    int fadeDir = 0;
};

} // namespace bed
