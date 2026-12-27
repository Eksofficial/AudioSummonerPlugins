#pragma once

// Cabal: one note. Its layers, ties, envelopes, drive, mix pad and filters, computed in blocks of 32 samples on the voice's own grid
// (the first block starts at the note's own sample). Plain C++; nothing allocated after prepare().

#include "CabalTies.h"
#include "CabalFilters.h"
#include "CabalMod.h"
#include "CabalGesture.h"
#include "CabalFlight.h"
#include "CabalTable.h"
#include "CabalView.h"
#include "CabalAnalog.h"
#include <atomic>
#include <memory>
#include <vector>

namespace cnc
{
    constexpr int kGhosts = 8, kVoiceObjects = kMaxVoices + kGhosts;    // a stolen note fades in a ghost's place while the new one starts

    inline std::uint32_t mixSeed (std::uint32_t a, std::uint32_t b) { std::uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u + (a << 6) + (a >> 2)); h ^= h >> 15; h *= 0x85EBCA6Bu; h ^= h >> 13; h *= 0xC2B2AE35u; return h ^ (h >> 16); }

    //==========================================================================
    // Every engine object there is, by type. The message thread adds, the audio thread borrows and gives back; no locks.
    struct SpiritPool
    {
        enum { kMax = 320 };
        struct Arena
        {
            std::array<std::unique_ptr<Spirit>, kMax> slot; std::array<bool, kMax> used {}; std::atomic<int> ready { 0 }, wanted { 0 }; int inUse = 0;
        };
        std::array<Arena, kEngines> arena;
        std::unique_ptr<Spirit> (*make) (int) = nullptr;
        double sr = 48000; int over = 2;

        // off the audio thread
        void grow (int engine, int count)
        {
            auto& a = arena[(size_t) engine]; count = std::min (count, (int) kMax);
            for (int i = a.ready.load(); i < count; ++i)
            {
                a.slot[(size_t) i] = make (engine); if (a.slot[(size_t) i] == nullptr) return;
                a.slot[(size_t) i]->prepare (sr, over); a.ready.store (i + 1, std::memory_order_release);
            }
        }
        void prepare (double rate, int oversample)          // the audio thread stands still
        {
            const bool again = rate != sr || oversample != over; sr = rate; over = oversample; freeAll();
            if (again) for (auto& a : arena) for (int i = 0; i < a.ready.load(); ++i) a.slot[(size_t) i]->prepare (sr, over);
        }
        // on the audio thread
        int take (int engine)
        {
            auto& a = arena[(size_t) engine]; const int n = a.ready.load (std::memory_order_acquire);
            for (int i = 0; i < n; ++i) if (! a.used[(size_t) i]) { a.used[(size_t) i] = true; ++a.inUse; return i; }
            return -1;
        }
        void give (int engine, int i) { auto& a = arena[(size_t) engine]; if (a.used[(size_t) i]) { a.used[(size_t) i] = false; --a.inUse; } }
        void freeAll() { for (auto& a : arena) { a.used.fill (false); a.inUse = 0; } }
        Spirit* at (int engine, int i) { return arena[(size_t) engine].slot[(size_t) i].get(); }
    };

    // Filters: the first kVoiceObjects belong to one note each, the rest are lent to layers that need their own (surround, or a tie picked up after the filter)
    struct FilterPool
    {
        enum { kMax = kVoiceObjects * 5 };
        std::array<std::unique_ptr<Filters>, kMax> slot; std::array<bool, kMax> used {}; std::atomic<int> ready { 0 }; double sr = 48000;
        void grow (int count) { count = std::min (count, (int) kMax); for (int i = ready.load(); i < count; ++i) { slot[(size_t) i] = std::make_unique<Filters>(); slot[(size_t) i]->prepare (sr); ready.store (i + 1, std::memory_order_release); } }
        void prepare (double rate) { if (rate != sr) { sr = rate; for (int i = 0; i < ready.load(); ++i) slot[(size_t) i]->prepare (sr); } used.fill (false); grow (kVoiceObjects); }
        Filters* lend() { const int n = ready.load (std::memory_order_acquire); for (int i = kVoiceObjects; i < n; ++i) if (! used[(size_t) i]) { used[(size_t) i] = true; return slot[(size_t) i].get(); } return nullptr; }
        void giveBack (Filters* f) { for (int i = kVoiceObjects; i < kMax; ++i) if (slot[(size_t) i].get() == f && f != nullptr) { used[(size_t) i] = false; return; } }
    };

    // LayerData lent to notes: freed on the message thread when nobody plays from it
    struct Held { std::shared_ptr<const LayerData> data; std::atomic<int> users { 1 }; };

    // Delay lines for the ties that use Delay
    struct LinePool
    {
        enum { kLines = 64 };
        std::vector<float> mem; int len = 0; std::array<bool, kLines> used {};
        void prepare (double sr) { len = (int) (0.05 * sr) + 40; mem.assign ((size_t) (2 * len * kLines), 0.0f); used.fill (false); }
        bool lend (TieState& t)
        {
            for (int i = 0; i < kLines; ++i) if (! used[(size_t) i])
            { used[(size_t) i] = true; t.dly = mem.data() + (size_t) (2 * len * i); t.dlyLen = len; t.dlySlot = i; t.dw = 0; std::fill (t.dly, t.dly + 2 * len, 0.0f); return true; }
            return false;
        }
        void giveBack (TieState& t) { if (t.dlySlot >= 0) used[(size_t) t.dlySlot] = false; t.dly = nullptr; t.dlySlot = -1; }
    };

    //==========================================================================
    // Twice the rate and back, by two all-pass branches (69 dB, no block delay); left and right together
    struct Half
    {
        float x[2][4][4] {}, y[2][4][4] {}, oddL = 0, oddR = 0;     // [up, down][stage][left even, left odd, right even, right odd]
        void reset() { *this = Half(); }
        struct Chain
        {
            spec::V4 c[4], x[4], y[4];
            Chain (const float (*px)[4], const float (*py)[4])
            {
                static const float a[4] = { 0.07711507983241622f, 0.4820706250610472f, 0.7968204713315797f, 0.9412514277740471f }, b[4] = { 0.2659685265210946f, 0.6651041532634957f, 0.8841015085506159f, 0.9820054141886075f };
                for (int j = 0; j < 4; ++j) { const float k[4] = { a[j], b[j], a[j], b[j] }; c[j] = spec::V4::at (k); x[j] = spec::V4::at (px[j]); y[j] = spec::V4::at (py[j]); }
            }
            inline spec::V4 run (spec::V4 v) { for (int j = 0; j < 4; ++j) { const spec::V4 t = (v - y[j]) * c[j] + x[j]; x[j] = v; y[j] = v = t; } return v; }
            void keep (float (*px)[4], float (*py)[4]) const { for (int j = 0; j < 4; ++j) { x[j].to (px[j]); y[j].to (py[j]); } spec::tidy (px[0], 16); spec::tidy (py[0], 16); }
        };
        void up (const float* l, const float* r, float* ol, float* orr, int n)
        { Chain h (x[0], y[0]); for (int i = 0; i < n; ++i) { const spec::V4 v = h.run (spec::twice (l[i], r[i])); spec::split (v, ol[2 * i], ol[2 * i + 1]); spec::split (spec::upper (v), orr[2 * i], orr[2 * i + 1]); } h.keep (x[0], y[0]); }
        void down (const float* l, const float* r, float* ol, float* orr, int n)
        {
            Chain h (x[1], y[1]);
            for (int i = 0; i < n; ++i) { const spec::V4 v = h.run (spec::join (spec::pair (l[2 * i], oddL), spec::pair (r[2 * i], oddR))); oddL = l[2 * i + 1]; oddR = r[2 * i + 1]; float t[4]; v.to (t); ol[i] = 0.5f * (t[0] + t[1]); orr[i] = 0.5f * (t[2] + t[3]); }
            h.keep (x[1], y[1]);
        }
    };

    // A layer's drive: 0 to 24 dB into a soft curve, as loud at a normal level as before
    struct LayerDrive
    {
        Half h[3]; float amt = 0, wet = 0; bool on = false, fresh = true; int warm = 0;     // fresh: nothing of this note has passed yet
        void reset() { for (auto& s : h) s.reset(); amt = wet = 0; on = false; fresh = true; warm = 0; }
        void process (float* l, float* r, float db, int over)
        {
            const float to = dbGain (std::max (0.0f, db)) - 1; const bool want = to > 0.002f, onset = fresh; fresh = false;
            if (! want && wet <= 0) { on = false; warm = 0; return; }
            if (! on) { for (auto& s : h) s.reset(); on = true; warm = onset ? 0 : 3; wet = onset ? 1.0f : 0.0f; amt = std::max (0.002f, to); }     // on a new note the drive is there from the first sample; turned up later it fades in
            const float a0 = amt, a1 = want ? to : a0, w0 = wet, w1 = warm > 0 ? 0.0f : want ? std::min (1.0f, wet + 0.25f) : std::max (0.0f, wet - 0.25f); amt = a1; wet = w1; if (warm > 0) --warm;     // the filters settle before they are heard
            const int st = over >= 4 ? 3 : over >= 2 ? 2 : 1, n = kBlock << st;      // one step above the quality setting: this curve sits before the filters and aliases first
            float a[2][kBlock * 8], b[2][kBlock * 8]; float (*p)[kBlock * 8] = a; float (*q)[kBlock * 8] = b;
            std::copy (l, l + kBlock, p[0]); std::copy (r, r + kBlock, p[1]);
            for (int s = 0; s < st; ++s) { h[s].up (p[0], p[1], q[0], q[1], kBlock << s); std::swap (p, q); }
            using namespace spec; const float sg = 4 * (a1 - a0) / (float) n, ramp[4] = { 1, 2, 3, 4 }; const V4 first = V4::all (4 * a0) + V4::at (ramp) * V4::all (sg), quarter = V4::all (0.25f);
            for (int i = 0; i < n; i += 4)
            {
                const V4 g = first + V4::all (sg * (float) i), k = quarter / tanh4 (g * quarter);                 // 4 x: a normal peak of 0.25 is 1
                (tanh4 (g * V4::at (p[0] + i)) * k).to (p[0] + i); (tanh4 (g * V4::at (p[1] + i)) * k).to (p[1] + i);
            }
            for (int s = st; s-- > 0;) { h[s].down (p[0], p[1], q[0], q[1], kBlock << s); std::swap (p, q); }
            for (int i = 0; i < kBlock; ++i) { const float w = w0 + (w1 - w0) * (float) (i + 1) / kBlock; l[i] += (p[0][i] - l[i]) * w; r[i] += (p[1][i] - r[i]) * w; }
        }
    };

    //==========================================================================
    // The mix pad (5.1). Layer i stands at -90 + 45 x i degrees on the screen: layer 1 at the top, layer 3 at the right. Pad X and Y run
    // -1 to 1, right and UP.
    inline void padLayer (int l, float& x, float& y) { const double a = (-90 + 45 * l) * 3.14159265358979 / 180; x = (float) std::cos (a); y = (float) -std::sin (a); }
    inline void padLevels (float x, float y, float closeness, float depth, float floorDb, float* g)      // closeness, depth 0..1
    {
        const float p = 1.67f * closeness; float w[kLayers], s = 0;
        static const std::array<std::array<float, 2>, kLayers> at = [] { std::array<std::array<float, 2>, kLayers> a {}; for (int l = 0; l < kLayers; ++l) padLayer (l, a[(size_t) l][0], a[(size_t) l][1]); return a; }();
        for (int l = 0; l < kLayers; ++l) { const float dx = x - at[(size_t) l][0], dy = y - at[(size_t) l][1]; w[l] = std::pow (dx * dx + dy * dy + 0.05f, -p); s += w[l] * w[l]; }
        const float k = std::sqrt (8.0f / s), fl = floorDb <= -59.95f ? 0.0f : dbGain (floorDb);
        for (int l = 0; l < kLayers; ++l) g[l] = std::max (fl, 1 + (w[l] * k - 1) * depth);
    }
    // a point on the drawn path: a closed curve through the points, t 0..1
    inline void padPath (const State& s, float t, float& x, float& y)
    {
        const int n = std::max (0, std::min (s.nPath, (int) kPath)); if (n == 0) { x = y = 0; return; } if (n == 1) { x = s.path[0].x; y = s.path[0].y; return; }
        t -= std::floor (t); const float p = t * (float) n; const int i = std::min (n - 1, (int) p); const float f = p - (float) i;
        auto at = [&] (int k) -> const CurvePt& { return s.path[(size_t) (((k % n) + n) % n)]; };
        auto cr = [&] (float a, float b, float c, float d) { return b + 0.5f * f * (c - a + f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a))); };
        x = std::max (-1.0f, std::min (1.0f, cr (at (i - 1).x, at (i).x, at (i + 1).x, at (i + 2).x))); y = std::max (-1.0f, std::min (1.0f, cr (at (i - 1).y, at (i).y, at (i + 1).y, at (i + 2).y)));
    }
    inline float rateBeats (int rate) { return 0.0625f * (float) (1 << std::max (0, std::min (11, rate))); }     // names::rate: 1/64 .. 32 bars, four beats a bar

    // where the path is after `beats`: x speed, over the length, by the repeat rule
    inline float padPhase (float beats, float len, int repeat)
    {
        const float p = std::max (0.0f, beats) / std::max (0.01f, len);
        if (repeat == 1) return std::min (0.99999f, p);
        if (repeat == 2) { const float q = p - 2 * std::floor (p * 0.5f); return q < 1 ? std::min (0.99999f, q) : std::max (0.0f, 2 - q); }
        return p - std::floor (p);
    }

    // equal power, 1 in the middle
    inline void panLaw (float p, float& l, float& r) { p = std::max (-1.0f, std::min (1.0f, p)); const float a = (p + 1) * 0.78539816f; l = 1.41421356f * std::cos (a); r = 1.41421356f * std::sin (a); }

    //==========================================================================
    // What all voices share for one block, owned by the Dsp
    struct Shared
    {
        double sr = 48000; int over = 2, driveOver = 2, filterOver = 2; int tickSamples = 16; float fadeStep = 0.03f;
        float fewer = 0, thinner = 0;                   // the CPU limit at work, 0..1 each: fewer partials and grains, then fewer unison copies
        const State* st = nullptr; const Schedule* sch = nullptr; const float* host = nullptr; ModShared mod; Gestures* gest = nullptr; FlightRun* fly = nullptr;
        ModShared modMid;      // mod as it stood after the first of a block's two ticks: a note's first tick reads this one, its second reads mod, so nothing shared moves in steps of 32
        SpiritPool pool; FilterPool filters; LinePool lines; std::array<Held*, kLayers> layer {}; LayerData none;
        bool surround = false;
        std::uint32_t anaSeed = 1;      // Analog: which instrument this is
        std::array<bool, kLayers> mute {};
        float bend[17] = {}; bool member[17] = {};      // semitones already; member: an MPE note channel
        float masterBend[17] = {};                      // what the zone's master adds
        float pathBeats = 0; double bpm = 120;
        int newest = -1; bool wantAll[kLayers] = {};
        // sound of the previous, this and the next block: 0..31, 32..63, 64..95
        enum { kLen = 3 * kBlock };
        struct Bus { float l[kLen] = {}, r[kLen] = {}; bool any = false; };
        #if CABAL_FX
        Bus input[2]; std::array<bool, kLayers> toInput {};         // the track's sound as it came in, and after its level and pan; the layers that a tie takes to it
        const Bus& inputAt (int pick) const { return input[pick > 0 ? 1 : 0]; }
#endif
        Bus sumFx, sumDir, fx[kLayers], dir[kLayers], key[kLayers], all[kLayers][3], newOne[kLayers][3], send[2];      // send: what the layers' own Send A and B add
        TieIn in; std::array<int, kLayers> turn {};     // notes each layer has started since restart()
        std::uint32_t bad = 0;                          // blocks thrown away because they were not finite
        static void shift (Bus& b) { if (! b.any) return; bool some = false; for (int i = 0; i < 2 * kBlock; ++i) { b.l[i] = b.l[i + kBlock]; b.r[i] = b.r[i + kBlock]; some = some || b.l[i] != 0 || b.r[i] != 0; } for (int i = 2 * kBlock; i < kLen; ++i) b.l[i] = b.r[i] = 0; b.any = some; }
        template <class F> void buses (F&& f) {
#if CABAL_FX
            f (input[0]); f (input[1]);
#endif
            f (send[0]); f (send[1]); f (sumFx); f (sumDir); for (int l = 0; l < kLayers; ++l) { f (fx[l]); f (dir[l]); f (key[l]); for (int p = 0; p < 3; ++p) { f (all[l][p]); f (newOne[l][p]); } } }
        void nextBlock() { buses ([] (Bus& b) { shift (b); }); }
        void clear() { buses ([] (Bus& b) { b = Bus {}; }); }
        static void add (Bus& b, int at, const float* l, const float* r) { float* x = b.l + kBlock + at; float* y = b.r + kBlock + at; for (int i = 0; i < kBlock; ++i) { x[i] += l[i]; y[i] += r[i]; } b.any = true; }
    };

    // one tie's controls in plain units. v: any control's value now
    template <class V> TieCtl readTie (V&& v, int k, int kind, float vel)
    {
            TieCtl c;
            c.amount = v (tieP (k, yAmount)) * 0.01f * (1 - v (tieS (k, zVel)) * 0.01f * (1 - vel));
            c.tone = v (tieP (k, yTone)); c.d3 = tieDialValue (kind, 0, v (tieP (k, yThresh))); c.d4 = tieDialValue (kind, 1, v (tieS (k, zDial4)));
            c.attack = v (tieS (k, zAttack)); c.hold = v (tieS (k, zHold)); c.release = v (tieS (k, zRelease));
            const float b = v (tieS (k, zBefore)), a = v (tieS (k, zAfter)); c.before = b == 0 ? 1.0f : dbGain (b); c.after = a == 0 ? 1.0f : dbGain (a);
            c.own = v (tieS (k, zOwn)) * 0.01f; c.width = v (tieS (k, zWidth)) * 0.01f; c.lowCut = v (tieS (k, zLowCut)); c.delay = v (tieS (k, zDelay)); c.mid = v (tieS (k, zStereo)) > 0.5f;
            return c;
    }

#if CABAL_FX
    // Duck where one end is the Input: worked out at its full amount and mixed in by the fade. At a slope of 20 : 1 the amount alone, faded, jumps at its first step
    inline void duckFaded (TieState& t, float* l, float* r)
    {
        alignas (32) float a[kBlock], b[kBlock]; for (int i = 0; i < kBlock; ++i) { a[i] = l[i]; b[i] = r[i]; t.am[i] = t.smooth; }
        t.duck (a, b); for (int i = 0; i < kBlock; ++i) { const float q = t.fade0 + (t.fade - t.fade0) * (float) (i + 1) / kBlock; l[i] += (a[i] - l[i]) * q; r[i] += (b[i] - r[i]) * q; }
    }
#endif
    //==========================================================================
    struct Voice
    {
        struct Layer
        {
            bool on = false, frozen = false; unsigned asleep = 0; int engine = eEmpty, nUni = 0;      // asleep: unison copies the CPU limit has faded out
            Held* held = nullptr;
            Spirit* sp[8] {}; int idx[8] {}; unsigned accepts = 0;
            Env amp; LayerDrive drive;
            float swap = 1; int swapStep = 0;           // engine change: down over 20 ms, then the new engine
            float dial[kDials] {}, unit[kDials] {}, seen[kDials] {}; int seenKind = 0; bool snap = true;
            float semis = 60, hz = 261.63f, hzOf = -1, ratio[8] {}, uL[8] {}, uR[8] {};
            float gl = 0, gr = 0, muteG = 1, route[4] {}, snd[2] {}, tone = 0, tz[2][2] {}, pad = 1, padSm = 1; bool gainSnap = true;
            float level = 0, wave[96] {}; int waveAt = 0; float subPh = 0, subG = 0; int quiet = 0; int wait = 0;                 // blocks until a layer that starts at its delay begins (0: it has begun)
            alignas (32) float pre[2][kBlock] {}, post[2][kBlock] {}, filt[2][kBlock] {};
            bool live = false;                          // the three buffers hold sound
        };
        std::array<Layer, kLayers> layer;
        TieState* tie = nullptr;                        // kTies of them
        Filters* mine = nullptr; Filters* filter[kLayers] {};   // one of its own, and those lent for this note
        ModVoice mod;
        Schedule sch; std::uint32_t schSeen = 0;

        // ---- the note
        bool active = false, held = false, relPending = false, ghost = false, starting = false; int swell = 0, letGo = -1;
        int note = 60, ch = 1, phase = 0; float vel = 1; std::uint8_t mask = 255; std::uint32_t seed = 1; std::uint64_t born = 0; int lit = 0;
        float glide = 0, glideStep = 0, press = 0, bendNow = 0, side = 0;
        float fadeG = 1, tailG = 1; int fadeLen = 0, fadeAt = 0;
        std::uint8_t ownFilter = 0; float level = 0; int padBlocks = 0; float padOffX = 0, padOffY = 0, padX = 0, padY = 0, padPh = 0; bool filterOn[kLayers] {};
        Analog ana; AnalogSat anaSat[kLayers]; float anaGainWas[kLayers] {}; double anaT = 0; std::uint32_t anaSd = 1; bool anaNew = true;
        float driftA = 0, driftB = 0, driftA2 = 0, driftB2 = 0, driftT = 0; std::uint32_t driftN = 0; float driftP = 0, driftC = 0;
        float newW = 1;
        // for the window
        float tieWave[3][256] {}; int tieWaveAt = 0, tieShown = 0; Filters::Set lastSet[2];

        void prepare (double sr, TieState* t, Filters* f) { tie = t; mine = f; for (auto& x : filter) x = nullptr; mod.prepare (sr); for (auto& l : layer) l.amp.prepare (sr); }

        void dropLayer (Shared& s, int l)
        {
            auto& y = layer[(size_t) l];
            for (int u = 0; u < y.nUni; ++u) s.pool.give (y.engine, y.idx[u]);
            y.nUni = 0; y.engine = eEmpty; y.accepts = 0;
            if (y.held) { y.held->users.fetch_sub (1, std::memory_order_release); y.held = nullptr; }
        }
        void stop (Shared& s)
        {
            for (int l = 0; l < kLayers; ++l) { dropLayer (s, l); layer[(size_t) l].on = false; }
            for (int k = 0; k < kTies; ++k) s.lines.giveBack (tie[k]);
            for (auto& f : filter) { if (f != nullptr && f != mine) s.filters.giveBack (f); f = nullptr; }
            active = held = ghost = false;
        }

        void start (Shared& s, int n, int channel, float velocity, std::uint8_t layers, std::uint32_t sd, int at, float glideFrom, float glideSeconds, float sideways)
        {
            active = held = starting = true; relPending = ghost = false; letGo = -1; swell = (int) std::lround (s.st->get (glob (uSwellWait)) * s.sr / kBlock); note = n; ch = channel; vel = velocity; mask = layers; seed = sd; phase = at; press = 0; side = sideways;
            for (auto& q : anaSat) q.reset(); for (auto& g : anaGainWas) g = 0; anaSd = sd; anaNew = true;
            fadeG = tailG = 1; fadeLen = fadeAt = 0; level = 0; padBlocks = 0; newW = 1; bendNow = bendTarget (s);
            glide = 0; glideStep = 0; if (glideSeconds > 0.0005f && glideFrom >= 0) { glide = glideFrom - (float) n; glideStep = std::fabs (glide) * kBlock / (glideSeconds * (float) s.sr); }
            sch = *s.sch; schSeen = s.sch->version;
            for (int k = 0; k < kTies; ++k) tie[k].start (std::max (0, (int) sch.tie[(size_t) k].kind));
            ownFilter = s.surround ? 255 : 0;
            for (int k = 0; k < kTies; ++k) if (sch.tie[(size_t) k].used() && (int) (s.st->get (tieS (k, zPick)) + 0.5f) == 2) ownFilter |= (std::uint8_t) (1 << sch.tie[(size_t) k].from);
            for (int l = 0; l < kLayers; ++l) filterOn[l] = false;
            fgd::Rng r (mixSeed (sd, 77)); const double a = r.next() * 6.283185307, d = std::sqrt (r.next()); padOffX = (float) (d * std::cos (a)); padOffY = (float) (d * std::sin (a));
            driftA = (float) r.sym(); driftB = (float) r.sym(); driftA2 = (float) r.sym(); driftB2 = (float) r.sym(); driftT = (float) r.next(); driftN = 0;
            for (auto& w : tieWave) for (auto& x : w) x = 0;
            tieWaveAt = 0;
            lit = 0;
            for (int l = 0; l < kLayers; ++l)
            {
                auto& y = layer[(size_t) l]; const State& t = *s.st;
                const int v = (int) (velocity * 127 + 0.5f);
                y.on = ((layers >> l) & 1) && (int) (t.get (layerS (l, sEngine)) + 0.5f) < kEngines && n >= (int) t.get (layerS (l, sKeyLo)) && n <= (int) t.get (layerS (l, sKeyHi))
                       && v >= (int) t.get (layerS (l, sVelLo)) && v <= (int) t.get (layerS (l, sVelHi));
                y.wait = 0; y.frozen = false; y.swap = 1; y.swapStep = 0; y.snap = y.gainSnap = true; y.level = 0; y.quiet = 0; y.hzOf = -1; y.waveAt = 0; y.subPh = 0; y.subG = 0;
                clearLayer (y); y.amp.reset(); y.drive.reset(); for (auto& w : y.wave) w = 0;
                if (y.on && lit == 0) lit = l + 1;
            }
            // the note's own filters go to the sum (or to the first layer when there is no sum); a layer that finds none left joins the sum
            for (int l = 0; l < kLayers; ++l) filter[l] = nullptr;
            for (int l = 0; l < kLayers; ++l) if (((ownFilter >> l) & 1) && layer[(size_t) l].on) { filter[l] = s.filters.lend(); if (filter[l] == nullptr) ownFilter &= (std::uint8_t) ~(1 << l); }
            for (int l = 0; l < kLayers; ++l) if (! ((ownFilter >> l) & 1)) { filter[l] = mine; break; }
            mod.setChannel (channel);
            NoteInfo i = info (s, 0); mod.start (i, mixSeed (sd, 5));
        }
        static void clearLayer (Layer& y) { for (int c = 0; c < 2; ++c) for (int i = 0; i < kBlock; ++i) y.pre[c][i] = y.post[c][i] = y.filt[c][i] = 0; y.live = false; }

        // another key for the same note (legato, a slide)
        void moveTo (int n, float glideSeconds, int channel)
        {
            const float from = (float) note + glide; note = n; ch = channel; glide = 0; glideStep = 0;
            if (glideSeconds > 0.0005f) { glide = from - (float) n; glideSec = glideSeconds; glideStep = -1; }
        }
        float glideSec = 0;
        // after a swell everything is that much later, the letting go of the key too: a short tap still reaches the hit (a gesture's length already has it)
        void release() { if (! held) return; if (swell > 0 && gest < 0) { if (letGo < 0) letGo = swell; return; } held = false; relPending = true; }
        void steal (double sr, double seconds = 0.005) { if (! ghost) { ghost = true; held = false; fadeLen = std::max (1, (int) std::ceil (seconds * sr / kBlock)); fadeAt = 0; } }

        float bendTarget (const Shared& s) const { return s.bend[ch] + s.masterBend[ch]; }
        float keySemis (const Shared& s) const
        {
            float n = (float) note + glide + gestSemis; const State& t = *s.st;
            if (t.tuned) n += (float) t.tuning[(size_t) std::max (0, std::min (127, note))] * 0.01f;
            return n;
        }
        template <class G> float layerSemis (const Shared& s, int l, G&& v) const
        {
            const float root = s.st->get (layerS (l, sRoot)), key = keySemis (s);
            return root + (key - root) * v (layerP (l, lKeyFollow)) * 0.01f + 12 * std::round (v (layerP (l, lOct))) + v (layerP (l, lSemi)) + v (layerP (l, lFine)) * 0.01f + bendNow + driftP + (ana.amt > 0 ? ana.pitch[l] : 0.0f);
        }
        float hzAt (const Shared& s, float semis) const { return std::max (4.0f, std::min ((float) s.sr * 0.45f, s.st->get (glob (uA4)) * std::pow (2.0f, (semis - 69) / 12))); }
        NoteInfo info (const Shared& s, int l) const
        {
            NoteInfo i; i.note = note; i.velocity = vel; i.random = 0; i.legato = false; i.hz = hzAt (s, (float) note); (void) l; return i;
        }

        void startLayer (Shared& s, int l, int engine)
        {
            auto& y = layer[(size_t) l]; auto v = [this] (int c) { return mod.value (c); };
            dropLayer (s, l); y.engine = engine; if (engine >= kEngines) return;
            const int want = std::max (1, std::min (8, (int) (v (layerP (l, lUniVoices)) + 0.5f)));
            y.semis = layerSemis (s, l, v); y.hz = hzAt (s, y.semis); y.hzOf = y.semis;
            int got = 0; for (; got < want; ++got) { const int i = s.pool.take (engine); if (i < 0) break; y.idx[got] = i; y.sp[got] = s.pool.at (engine, i); }
            y.nUni = got; y.asleep = 0; if (got == 0) { y.engine = eEmpty; return; }
            y.held = s.layer[(size_t) l]; if (y.held) y.held->users.fetch_add (1, std::memory_order_relaxed);
            const LayerData* d = y.held && y.held->data ? y.held->data.get() : &s.none;
            const int turn = s.turn[(size_t) l]; s.turn[(size_t) l] = (turn + 1) & 0x3fffffff;
            const bool ownHit = ! struckByTie (s, l);
            for (int u = 0; u < got; ++u)
            {
                const auto sd = mixSeed (seed, (std::uint32_t) (l * 16 + u + 1)); fgd::Rng r (sd);
                NoteInfo i = info (s, l); i.hz = y.hz * std::pow (2.0f, v (layerP (l, lUniDetune)) * uniPos (u, got) / 1200);
                if (ana.amt > 0 && got > 1) i.hz *= std::pow (2.0f, Analog::detune (s.anaSeed, index, l, u, ana.amt) / 1200);
                i.unison = u; i.unisonCount = got; i.turn = turn; i.ownHit = ownHit; i.random = (float) r.next() * v (layerS (l, sStartRand)) * 0.01f;
                y.sp[u]->start (i, d, sd);
            }
            y.accepts = y.sp[0]->accepts(); y.snap = true; y.quiet = 0; y.frozen = false;
            if (! held) for (int u = 0; u < got; ++u) y.sp[u]->release();
        }
        // a Strike tie with Own hits at 0 gives the note's first hit itself: an engine that also hit itself would be heard twice, a millisecond or two apart
        bool struckByTie (const Shared& s, int l) const
        {
            for (int k = 0; k < kTies; ++k)
            {
                const auto& t = sch.tie[(size_t) k]; if (! t.used() || t.to != l || t.kind != tStrike) continue;
                if (s.host[tieP (k, yOn)] > 0.5f && s.st->get (tieS (k, zMute)) < 0.5f && mod.value (tieP (k, yAmount)) > 0 && mod.value (tieS (k, zOwn)) <= 0) return true;
            }
            return false;
        }
        static float uniPos (int u, int n) { return n < 2 ? 0.0f : -1 + 2 * (float) u / (float) (n - 1); }

        TieCtl tieCtl (int k, int kind, const Shared&) const { return readTie ([this] (int c) { return mod.value (c); }, k, kind, vel); }

        void filterSets (const Shared& s, Filters::Set* f) const
        {
            auto v = [this] (int c) { return mod.value (c); };
            for (int i = 0; i < 2; ++i)
            {
                f[i].on = s.st->get (filterS (i, gOn)) > 0.5f; f[i].type = (int) (s.st->get (filterS (i, gType)) + 0.5f);
                const float kf = v (filterP (i, fKey)) * 0.01f, oct = ((float) note + glide - 60) / 12 * kf + driftC;
                const bool shifts = f[i].type == flt::spShift; f[i].keyOct = shifts ? oct : 0;          // a shift in Hz follows the key by its size, not by the dial's octaves
                f[i].cutoffHz = std::max (20.0f, std::min (20000.0f, v (filterP (i, fCutoff)) * (oct == 0 || shifts ? 1.0f : std::pow (2.0f, oct))));
                f[i].reso = v (filterP (i, fReso)) * 0.01f; f[i].driveDb = v (filterP (i, fDrive)); f[i].own = v (filterP (i, fOwn)) * 0.01f; f[i].mix = v (filterP (i, fMix)) * 0.01f;
                f[i].pan = v (filterP (i, fPan)) * 0.01f; f[i].levelDb = v (filterP (i, fLevel)); f[i].spread = v (spreadP (i)) * 0.01f;
                if (ana.amt > 0) { f[i].cutoffHz = std::max (20.0f, std::min (20000.0f, f[i].cutoffHz * std::pow (2.0f, ana.cut[i]))); f[i].reso = std::min (1.0f, f[i].reso * ana.reso[i]); }
            }
        }

        //----------------------------------------------------------------------
        void render (Shared& s)
        {
            const State& st = *s.st; const float dt = (float) (kBlock / s.sr);
            gestSemis = s.gest->pitch (st, gest, phase); s.gest->gains (st, gest, phase, gestG);
            // drift: slow, smooth, its own for every note; 100 % is 15 cents and a tenth of an octave on the filters
            driftT += dt * 0.7f; if (driftT >= 1) { driftT -= 1; ++driftN; fgd::Rng r (mixSeed (seed, 1000 + driftN)); driftA = driftA2; driftB = driftB2; driftA2 = (float) r.sym(); driftB2 = (float) r.sym(); }
            // Analog: this voice card's tolerances, and where its wander stands now
            { const float to = std::min (1.0f, std::max (0.0f, st.get (glob (uAnalog)) * 0.01f)); ana.amt = anaNew ? to : ana.amt + std::min (dt * 8, std::max (-dt * 8, to - ana.amt)); anaNew = false; }      // turned while notes sound: over an eighth of a second
            if (ana.amt > 0) { anaT += dt; ana.work (s.anaSeed, index, anaT, anaSd); mod.stretch[0] = ana.timeA; mod.stretch[1] = ana.timeD; mod.stretch[2] = ana.timeR; }
            else mod.stretch[0] = mod.stretch[1] = mod.stretch[2] = 1;
            // ---- modulation
            float lev[kLayers]; for (int l = 0; l < kLayers; ++l) lev[l] = layer[(size_t) l].level;
            mod.setLayerLevels (lev); mod.setAmp (lit > 0 ? layer[(size_t) lit - 1].amp.value() : 0);     // ENV 1 in the matrix: the first layer that plays
            const int parts = kBlock / s.tickSamples; Filters::Set set[2][2];
            auto v = [this] (int c) { return mod.value (c); };
            for (int p = 0; p < parts; ++p)
            {
                float lanes[4]; s.gest->lanes (st, gest, phase + p * s.tickSamples, lanes); mod.setGesture (lanes); mod.setFlight (s.fly->modSources());
                mod.tick (p + 1 < parts ? s.modMid : s.mod, st, s.host, s.tickSamples);
                if (p == 0)
                {
                    const float dr = v (glob (uDrift)) * 0.01f, q = driftT * driftT * (3 - 2 * driftT);
                    driftP = dr * 0.15f * (driftA + (driftA2 - driftA) * q); driftC = dr * 0.1f * (driftB + (driftB2 - driftB) * q);
                }
                filterSets (s, set[p]);
            }
            if (starting)
            {
                for (int l = 0; l < kLayers; ++l) if (layer[(size_t) l].on)
                {
                    auto& y = layer[(size_t) l]; const EnvSet e = ampEnvSet (v, l, st, s.bpm);
                    const int blocks = st.get (layerS (l, sFromDelay)) > 0.5f ? (int) std::lround (e.delay * s.sr / kBlock) : 0;
                    y.wait = blocks > 0 ? blocks + 1 : 0;       // counted down once before the first block is made
                    if (y.wait > 0) continue;
                    startLayer (s, l, (int) (st.get (layerS (l, sEngine)) + 0.5f));
                    y.amp.set (e); y.amp.start (vel, false);
                }
            }
            if (letGo >= 0 && letGo-- == 0) { held = false; relPending = true; }
            if (relPending) { relPending = false; mod.release(); for (auto& y : layer) if (y.on) { y.amp.release(); for (int u = 0; u < y.nUni; ++u) y.sp[u]->release(); } }

            // ---- glide and bend
            if (glideStep < 0) glideStep = std::fabs (glide) * kBlock / (glideSec * (float) s.sr);
            if (glide > 0) glide = std::max (0.0f, glide - glideStep); else if (glide < 0) glide = std::min (0.0f, glide + glideStep);
            bendNow += (bendTarget (s) - bendNow) * 0.25f; if (std::fabs (bendTarget (s) - bendNow) < 1e-5f) bendNow = bendTarget (s);

            // ---- a new tie table: what changed fades out in the old order, then the new one takes over
            bool changed = false;
            if (schSeen != s.sch->version)
            {
                bool gone = true;
                for (int k = 0; k < kTies; ++k) if (! sch.same (*s.sch, k)) { changed = true; if (sch.tie[(size_t) k].used() && tie[k].ran && tie[k].fade > 0) gone = false; }
                if (gone)
                {
                    for (int k = 0; k < kTies; ++k) if (! sch.same (*s.sch, k)) { s.lines.giveBack (tie[k]); tie[k].start (std::max (0, (int) s.sch->tie[(size_t) k].kind)); }
                    sch = *s.sch; schSeen = sch.version; changed = false;
                }
            }

            // ---- which layers are needed: heard, or driving a tie
            bool drives[kLayers] = {}, pushed[kLayers] = {}, tiedTo[kLayers] = {}; float want[kTies] = {};
            for (int k = 0; k < kTies; ++k)
            {
                const auto& t = sch.tie[(size_t) k]; if (! t.used() || t.to >= kLayers) continue;
                tiedTo[t.to] = true; want[k] = s.host[tieP (k, yOn)] > 0.5f && st.get (tieS (k, zMute)) < 0.5f && ! (changed && ! sch.same (*s.sch, k)) ? 1.0f : 0.0f;
                if (want[k] > 0 || tie[k].fade > 0) { if (t.from < kLayers) drives[t.from] = true; if (t.kind == tStrike || t.kind == tExcite) pushed[t.to] = true; }
            }

#if CABAL_FX
            for (int l = 0; l < kLayers; ++l) drives[l] = drives[l] || s.toInput[(size_t) l];
#endif
            for (int k = 0; k < kTies; ++k) tie[k].ran = false;
            padBlock (s, v);
            fadeNow (s);
            newTo = s.newest == index && ! ghost ? 1.0f : 0.0f; newFrom = starting ? newTo : newW; newW = newTo;

            const int at = phase; alignas (32) float inL[2][kBlock] {}, inR[2][kBlock] {}; bool any = false; int group = -1;
            for (int l = 0; l < kLayers; ++l) if (! ((ownFilter >> l) & 1)) { group = l; break; }
            float peak = 0; bool alive = false;
            for (int o = 0; o < kLayers; ++o)
            {
                const int l = sch.order[(size_t) o]; auto& y = layer[(size_t) l];
                if (! y.on) continue;
                alive = true;
                if (y.wait > 0)      // it has not begun: no engine, no envelope. The key let go first: it never does
                {
                    if (! held) { y.wait = 0; y.on = false; continue; }
                    if (--y.wait > 0) { y.level = 0; continue; }
                    startLayer (s, l, (int) (st.get (layerS (l, sEngine)) + 0.5f));
                    EnvSet e = ampEnvSet (v, l, st, s.bpm); e.delay = 0; y.amp.set (e); y.amp.start (vel, false);
                    y.snap = y.gainSnap = true;
                }
                const int hitAt = ghost ? -1 : s.fly->strikeAt (l, at); if (hitAt >= 0) { pushed[l] = true; y.frozen = false; }     // the flight's nearest moment
                const bool audible = ! s.mute[(size_t) l] || y.muteG > 0;
                // ---- an engine that changed
                const int wantEngine = (int) (st.get (layerS (l, sEngine)) + 0.5f);
                if (wantEngine != y.engine && ! (y.nUni == 0 && y.engine == eEmpty && wantEngine >= kEngines))
                {
                    if (y.swap <= 0 || y.nUni == 0) { startLayer (s, l, wantEngine); y.swap = 0; y.swapStep = 1; }
                    else y.swapStep = -1;
                }
                else if (y.swapStep < 0) y.swapStep = 1;
                const float sw0 = y.swap; if (y.swapStep < 0) y.swap = std::max (0.0f, y.swap - s.fadeStep); else if (y.swapStep > 0) { y.swap = std::min (1.0f, y.swap + 0.25f); if (y.swap >= 1) y.swapStep = 0; }

                { EnvSet e = ampEnvSet (v, l, st, s.bpm); if (st.get (layerS (l, sFromDelay)) > 0.5f) e.delay = 0; if (ana.amt > 0) { e.attack *= ana.timeA; e.decay *= ana.timeD; e.release *= ana.timeR; } y.amp.set (e); }
                alignas (32) float env[kBlock]; y.amp.render (env, kBlock);
                if (ana.amt > 0) { const float to = ana.gain[l], from = anaGainWas[l] > 0 ? anaGainWas[l] : to; anaGainWas[l] = to; for (int i = 0; i < kBlock; ++i) env[i] *= from + (to - from) * (float) (i + 1) / kBlock; }
                else anaGainWas[l] = 0;
                if ((! audible && ! drives[l]) || (y.frozen && ! pushed[l]) || y.nUni == 0)
                {
                    if (y.live) clearLayer (y);
                    y.level = 0; gains (s, l, v); y.gainSnap = false;
                    if (y.amp.done()) endLayer (s, l);
                    continue;
                }
                y.frozen = false;
                layerPitch (s, l, v);

                // ---- ties into this layer, before
                TieIn& in = s.in; in.clear();
                if (y.engine == eLegion) y.accepts = SpiritLegion::acceptsOf (modelIndex (st.get (layerS (l, sOpt))));      // it depends on the model
                if (tiedTo[l]) for (int k = 0; k < kTies; ++k)
                {
                    const auto& t = sch.tie[(size_t) k]; if (! t.used() || t.to != l || (want[k] <= 0 && tie[k].fade <= 0)) continue;
                    const TieCtl c = tieCtl (k, t.kind, s);
                    if (c.delay > 0.01f && tie[k].dly == nullptr) { const bool first = tie[k].fresh; if (s.lines.lend (tie[k]) && ! first) tie[k].delayNow = 0; }
                    const int pick = std::max (0, std::min (2, (int) (st.get (tieS (k, zPick)) + 0.5f))), notes = (int) (st.get (tieS (k, zNotes)) + 0.5f);
                    const auto& from = layer[(size_t) (t.from < kLayers ? t.from : 0)]; const float* sl; const float* sr;
#if CABAL_FX
                    if (t.from == kInput) { const auto& b = s.inputAt (pick); sl = b.l + at; sr = b.r + at; }       // 32 samples late: a note runs ahead of the input
                    else
#endif
                    if (notes > 0) { const auto& b = notes == 1 ? s.all[t.from][pick] : s.newOne[t.from][pick]; sl = b.l + at; sr = b.r + at; }
                    else { const auto& b = pick == 0 ? from.pre : pick == 2 && ((ownFilter >> t.from) & 1) ? from.filt : from.post; sl = b[0]; sr = b[1]; }
                    tie[k].drive (sl, sr, c, want[k], starting, sch.loop[(size_t) k], s.fadeStep);
                    tie[k].before (t.kind, y.accepts, in, t.from < kLayers ? from.hz : 110.0f, y.hz, y.engine == eIron ? kRingIron : y.engine == eStrings ? kRingStrings : 0.0f);
                }

                if (hitAt >= 0) { if (in.strikeAt < 0 || hitAt < in.strikeAt) in.strikeAt = hitAt; in.strikeVel = std::max (in.strikeVel, s.fly->flight()->hit); }
                // ---- the engine
                renderLayer (s, l, v, in);
                subOsc (s, l, v);
                const bool shown = sch.tie[(size_t) tieShown].used() && sch.tie[(size_t) tieShown].to == l;
                // ---- ties, after
                if (tiedTo[l]) for (int q = 0; q < kTieKinds; ++q) for (int k = 0; k < kTies; ++k)
                {
                    const auto& t = sch.tie[(size_t) k]; if (! t.used() || t.to != l || t.kind != kTieAfter[q] || ! tie[k].ran) continue;
#if CABAL_FX
                    if (t.from == kInput && t.kind == tDuck) duckFaded (tie[k], y.pre[0], y.pre[1]); else
#endif
                    tie[k].after (t.kind, y.accepts, y.engine == eIron, y.sp[0], y.pre[0], y.pre[1], y.hz);
                    if (want[k] <= 0 && tie[k].fade <= 0) { s.lines.giveBack (tie[k]); const auto h = tie[k].hits; const auto f = tie[k].flow; tie[k].start (t.kind); tie[k].hits = h; tie[k].flow = f; }
                }
                using spec::V4; static const float upTo[4] = { 1, 2, 3, 4 }; const V4 t4 = V4::at (upTo) * V4::all (1.0f / kBlock), step4 = V4::all (4.0f / kBlock);
                auto line = [&] (float from, float to, V4 t) { return V4::all (from) + V4::all (to - from) * t; };
                auto peakOf = [] (V4 m) { float q[4]; m.to (q); return std::max (std::max (q[0], q[1]), std::max (q[2], q[3])); };
                bool finite = true; for (int c = 0; c < 2; ++c) for (int i = 0; i < kBlock; ++i) finite = finite & (std::fabs (y.pre[c][i]) < 1e9f);
                float big = 0;
                if (finite)
                {
                    V4 m = V4::all (0); for (int c = 0; c < 2; ++c) { V4 t = t4; for (int i = 0; i < kBlock; i += 4, t = t + step4) { V4 x = V4::at (y.pre[c] + i); if (sw0 != 1 || y.swap != 1) x = x * line (sw0, y.swap, t); m = most (m, x.abs()); x.to (y.pre[c] + i); } }
                    big = peakOf (m); if (big > 2.0f) { big = 0; for (int c = 0; c < 2; ++c) for (int i = 0; i < kBlock; ++i) { y.pre[c][i] = guard (y.pre[c][i]); big = std::max (big, std::fabs (y.pre[c][i])); } }
                }
                if (! finite)       // never let one bad number out: this layer of this note ends here
                {
                    ++s.bad; clearLayer (y); endLayer (s, l); for (int k = 0; k < kTies; ++k) if (sch.tie[(size_t) k].used() && sch.tie[(size_t) k].to == l) tie[k].start (sch.tie[(size_t) k].kind); continue;
                }
                y.live = true;
                // ---- silent layers stop: after the key is up at once, while it is held after four seconds
                bool silent = big < 3e-5f; if (silent) for (int u = 0; u < y.nUni; ++u) silent = silent && ((y.asleep >> u & 1) || y.sp[u]->silent());
                y.quiet = silent ? y.quiet + kBlock : 0;
                if (! pushed[l]) { if (! held && y.quiet > 0.05 * s.sr) { clearLayer (y); endLayer (s, l); continue; } if (held && y.quiet > 4 * s.sr && st.get (glob (uStopSilent)) > 0.5f) y.frozen = true; }

                // ---- amp, drive
                float pk = 0;
                for (int c = 0; c < 2; ++c) for (int i = 0; i < kBlock; i += 4) (V4::at (y.pre[c] + i) * V4::at (env + i)).to (y.post[c] + i);
                y.drive.process (y.post[0], y.post[1], v (layerP (l, lDrive)), s.driveOver);
                if (ana.amt > 0) anaSat[l].process (y.post[0], y.post[1], kBlock, ana.drive, ana.lean); else if (anaSat[l].k > 0) anaSat[l].reset();
                { V4 m = V4::all (0); for (int c = 0; c < 2; ++c) for (int i = 0; i < kBlock; i += 4) m = most (m, V4::at (y.post[c] + i).abs()); pk = peakOf (m); if (! (pk <= 2.0f)) { pk = 0; for (int c = 0; c < 2; ++c) for (int i = 0; i < kBlock; ++i) { y.post[c][i] = guard (y.post[c][i]); pk = std::max (pk, std::fabs (y.post[c][i])); } } }
                y.level = pk; peak = std::max (peak, pk);
                if (shown && tieShown < kTies) tieWaves (y);
                for (int i = 0; i < kBlock; i += 4) { y.wave[y.waveAt] = 0.5f * (y.post[0][i] + y.post[1][i]); y.waveAt = (y.waveAt + 1) % 96; }

                // ---- level, pan, pad, routes
                const float gl0 = y.gl, gr0 = y.gr, m0 = y.muteG; float r0[4]; for (int i = 0; i < 4; ++i) r0[i] = y.route[i];
                const bool first = y.gainSnap; gains (s, l, v); y.gainSnap = false;
                alignas (32) float a[2][kBlock], f1[2][kBlock], f2[2][kBlock], fx[2][kBlock], dr[2][kBlock];
                const float n0l = first ? y.gl : gl0, n0r = first ? y.gr : gr0, nm = first ? y.muteG : m0; if (first) for (int i = 0; i < 4; ++i) r0[i] = y.route[i];
                const bool own = (ownFilter >> l) & 1;
                { V4 t = t4; for (int i = 0; i < kBlock; i += 4, t = t + step4) { (V4::at (y.post[0] + i) * line (n0l, y.gl, t)).to (a[0] + i); (V4::at (y.post[1] + i) * line (n0r, y.gr, t)).to (a[1] + i); } }
                // the layer's own filter, before everything it goes to: low-pass to the left, high-pass to the right, off in the middle
                {
                    const float want = s.st->get (layerTone (l)) * 0.01f; if (first) { y.tone = want; for (auto& c : y.tz) c[0] = c[1] = 0; } else y.tone += (want - y.tone) * 0.2f; if (std::fabs (y.tone - want) < 1.0e-4f) y.tone = want;
                    if (std::fabs (y.tone) <= 0.004f) { for (auto& c : y.tz) c[0] = c[1] = 0; }
                    else
                    {
                        const bool hp = y.tone > 0; const float u = std::min (1.0f, std::fabs (y.tone)), at_ = std::min (hp ? 20.0f * std::pow (300.0f, u) : 20000.0f * std::pow (0.006f, u), 0.45f * (float) s.sr), w = std::tan (3.14159265f * at_ / (float) s.sr), k = 1.2f, a1 = 1 / (1 + w * (w + k)), a2 = w * a1, a3 = w * a2;
                        for (int c = 0; c < 2; ++c) { float z1 = y.tz[c][0], z2 = y.tz[c][1]; for (int i = 0; i < kBlock; ++i) { const float x = a[c][i], v3 = x - z2, v1 = a1 * z1 + a2 * v3, v2 = z2 + a2 * z1 + a3 * v3; z1 = 2 * v1 - z1; z2 = 2 * v2 - z2; a[c][i] = hp ? x - k * v1 - v2 : v2; } y.tz[c][0] = std::fabs (z1) < 1.0e-15f ? 0.0f : z1; y.tz[c][1] = std::fabs (z2) < 1.0e-15f ? 0.0f : z2; }
                    }
                }
                float (*to4[4])[kBlock] = { f1, f2, fx, dr };       // filter 1, filter 2, effects, straight out: only the ones in use
                for (int q = 0; q < 4; ++q)
                {
                    if (r0[q] <= 0 && y.route[q] <= 0) { if (q < 2) for (int c = 0; c < 2; ++c) std::fill (to4[q][c], to4[q][c] + kBlock, 0.0f); continue; }
                    const float q0 = own && q < 2 ? 1.0f : nm, q1 = own && q < 2 ? 1.0f : y.muteG; V4 t = t4;
                    for (int i = 0; i < kBlock; i += 4, t = t + step4) { const V4 g = line (r0[q], y.route[q], t) * line (q0, q1, t); (V4::at (a[0] + i) * g).to (to4[q][0] + i); (V4::at (a[1] + i) * g).to (to4[q][1] + i); }
                }
                const bool toF = r0[0] > 0 || r0[1] > 0 || y.route[0] > 0 || y.route[1] > 0;
                if (own)
                {
                    if (toF || filterOn[l])
                    {
                        runFilter (s, l, f1, f2, set, parts, y.filt); filterOn[l] = true;
                        for (int i = 0; i < kBlock; ++i) { const float mu = nm + (y.muteG - nm) * (float) (i + 1) / kBlock; f1[0][i] = y.filt[0][i] * mu; f1[1][i] = y.filt[1][i] * mu; }
                        out (s, l, at, f1, false);
                    }
                    else for (int c = 0; c < 2; ++c) for (int i = 0; i < kBlock; ++i) y.filt[c][i] = a[c][i];
                }
                else if (toF) { any = true; for (int c = 0; c < 2; ++c) for (int q = 0; q < 2; ++q) if (r0[q] > 0 || y.route[q] > 0) { float* o = (c ? inR : inL)[q]; const float* f = to4[q][c]; for (int i = 0; i < kBlock; i += 4) (V4::at (o + i) + V4::at (f + i)).to (o + i); } }
                for (int k = 0; k < 2; ++k)      // the layer's own sends: after its level and pan, before the filters
                {
                    const float db = s.st->get (layerSend (l, k)), want = db <= -59.95f ? 0.0f : dbGain (db), was = first ? want : y.snd[k]; y.snd[k] = was + (want - was) * 0.2f; if (std::fabs (y.snd[k] - want) < 1e-4f) y.snd[k] = want;
                    if (was <= 0 && y.snd[k] <= 0) continue;
                    alignas (32) float q[2][kBlock]; for (int c = 0; c < 2; ++c) { V4 t = t4; for (int i = 0; i < kBlock; i += 4, t = t + step4) (V4::at (a[c] + i) * line (was, y.snd[k], t) * line (nm, y.muteG, t) * line (fadeA, fadeB, t) * V4::at (gestG + i)).to (q[c] + i); }
                    Shared::add (s.send[k], at, q[0], q[1]);
                }
                if (r0[2] > 0 || y.route[2] > 0) out (s, l, at, fx, false);
                if (r0[3] > 0 || y.route[3] > 0) out (s, l, at, dr, true);
                if (audible) { for (int c = 0; c < 2; ++c) { V4 t = t4; for (int i = 0; i < kBlock; i += 4, t = t + step4) (V4::at (a[c] + i) * line (nm, y.muteG, t) * line (fadeA, fadeB, t) * V4::at (gestG + i)).to (a[c] + i); } Shared::add (s.key[l], at, a[0], a[1]); }
                if (s.wantAll[l]) shareSource (s, l, at, y);
                if (y.amp.done()) endLayer (s, l);
            }
            // ---- the filters on the sum
            if (group >= 0 && (any || filterOn[group]))
            {
                alignas (32) float a[2][kBlock], b[2][kBlock], y[2][kBlock];
                for (int i = 0; i < kBlock; ++i) { a[0][i] = inL[0][i]; a[1][i] = inR[0][i]; b[0][i] = inL[1][i]; b[1][i] = inR[1][i]; }
                runFilter (s, group, a, b, set, parts, y); filterOn[group] = true; out (s, group, at, y, false);
                if (! alive) for (int i = 0; i < kBlock; ++i) peak = std::max (peak, std::max (std::fabs (y[0][i]), std::fabs (y[1][i])));
            }
            // ---- filters of layers that have ended ring on; when all have, for 0.3 s at most
            for (int l = 0; l < kLayers; ++l) if (((ownFilter >> l) & 1) && filterOn[l] && ! layer[(size_t) l].on)
            {
                alignas (32) float z[2][kBlock] {}, y[2][kBlock]; float pk = 0; runFilter (s, l, z, z, set, parts, y); if (! s.mute[(size_t) l]) out (s, l, at, y, false);
                for (int i = 0; i < kBlock; ++i) pk = std::max (pk, std::max (std::fabs (y[0][i]), std::fabs (y[1][i])));
                if (pk < 3e-5f) filterOn[l] = false; else peak = std::max (peak, pk);
            }
            if (! alive && (tailG <= 0 || peak < 3e-5f)) { stop (s); starting = false; return; }
            lastSet[0] = set[parts - 1][0]; lastSet[1] = set[parts - 1][1];
            level = peak; starting = false;
            if (ghost && fadeAt >= fadeLen) stop (s);
        }
        int index = 0, gest = -1; float gestSemis = 0, gestG[kBlock] = {};   // gest: this note's gesture, -1 = none

        // ---- pieces of render()
        float fadeA = 1, fadeB = 1;
        void fadeNow (const Shared& s)
        {
            bool alive = false; for (const auto& y : layer) alive = alive || y.on;
            fadeA = tailG * fadeG;
            if (ghost) { ++fadeAt; fadeG = 0.5f + 0.5f * std::cos (3.14159265f * std::min (1.0f, (float) fadeAt / (float) fadeLen)); if (fadeAt >= fadeLen) fadeG = 0; }
            if (! alive) tailG = std::max (0.0f, tailG - (float) (kBlock / (0.3 * s.sr)));
            fadeB = tailG * fadeG;
        }

        void endLayer (Shared& s, int l)
        {
            auto& y = layer[(size_t) l]; dropLayer (s, l); y.on = false; y.level = 0; clearLayer (y);
        }

        template <class G> void padBlock (Shared& s, G&& v)
        {
            const State& st = *s.st; const int m = (int) (st.get (glob (uPadMode)) + 0.5f);
            float x = v (pPadX), y = v (pPadY);
            if (m == 1 && st.nPath > 0)
            {
                const float len = rateBeats ((int) (st.get (glob (uPadLength)) + 0.5f)) / std::max (0.25f, st.get (glob (uPadSpeed)));
                const float beats = (int) (st.get (glob (uPadStart)) + 0.5f) == 1 ? (float) (padBlocks * (double) kBlock / s.sr * s.bpm / 60) : s.pathBeats;
                padPh = padPhase (beats, len, (int) (st.get (glob (uPadRepeat)) + 0.5f)); padPath (st, padPh, x, y);
            }
            else if (m == 2) { x = mod.source ((int) (st.get (glob (uPadFollowX)) + 0.5f)); y = mod.source ((int) (st.get (glob (uPadFollowY)) + 0.5f)); }
            const float sp = v (pPadSpread) * 0.01f; x += padOffX * sp; y += padOffY * sp; padX = x; padY = y;
            float g[kLayers]; padLevels (x, y, v (pCloseness) * 0.01f, v (pPadDepth) * 0.01f, v (pPadFloor), g);
            const float t = v (pPadSmooth), k = t < 0.0005f ? 1.0f : 1.0f - std::exp (-kBlock * 3.0f / (t * (float) s.sr));      // 95 % there after Smooth
            for (int l = 0; l < kLayers; ++l) { auto& q = layer[(size_t) l]; if (padBlocks == 0) q.padSm = g[l]; else q.padSm += (g[l] - q.padSm) * k; q.pad = q.padSm; }
            ++padBlocks;
        }

        template <class G> void gains (Shared& s, int l, G&& v)
        {
            auto& y = layer[(size_t) l]; const State& st = *s.st;
            const float db = v (layerP (l, lLevel)), g = (db <= -59.95f ? 0.0f : dbGain (db)) * y.pad; float a, b;
            panLaw (v (layerP (l, lPan)) * 0.01f + side * v (glob (uSpread)) * 0.01f, a, b);
            const float k = y.gainSnap ? 1.0f : 0.2f; if (y.gainSnap) { y.gl = y.gr = 0; for (auto& q : y.route) q = 0; } y.gl += (g * a - y.gl) * k; y.gr += (g * b - y.gr) * k;
            const float mt = s.mute[(size_t) l] ? 0.0f : 1.0f; y.muteG = y.gainSnap ? mt : mt > y.muteG ? std::min (mt, y.muteG + 2 * s.fadeStep) : std::max (mt, y.muteG - 2 * s.fadeStep);
            const bool f1 = st.get (layerS (l, sToF1)) > 0.5f, f2 = st.get (layerS (l, sToF2)) > 0.5f; const float bal = v (layerP (l, lBalance)) * 0.01f;
            const float t[4] = { f1 ? (f2 ? 1 - bal : 1.0f) : 0.0f, f2 ? (f1 ? bal : 1.0f) : 0.0f, st.get (layerS (l, sToFx)) > 0.5f ? 1.0f : 0.0f, st.get (layerS (l, sToDir)) > 0.5f ? 1.0f : 0.0f };
            for (int i = 0; i < 4; ++i) { y.route[i] += (t[i] - y.route[i]) * k; if (std::fabs (y.route[i] - t[i]) < 1e-4f) y.route[i] = t[i]; }
        }

        // the layer's sub oscillator: mono, one to three octaves under the layer's pitch, added before the ties, the amp and the filters
        template <class G> void subOsc (Shared& s, int l, G&& v)
        {
            auto& y = layer[(size_t) l]; const float want = std::max (0.0f, std::min (1.0f, v (layerS (l, sSub)) * 0.01f)), to = want * want * 0.7f;
            if (y.snap) y.subG = to;
            if (to <= 0 && y.subG < 1e-5f) { y.subG = 0; return; }
            const int oct = std::max (1, std::min (3, (int) (v (layerS (l, sSubOct)) + 0.5f))), shape = (int) (s.st->get (layerS (l, sSubShape)) + 0.5f);
            const float drive = std::max (0.0f, std::min (1.0f, v (layerS (l, sSubDrive)) * 0.01f)) * 5.0f, norm = 1.0f + drive;
            float up = 1.0f; while (y.hz * up / (float) (1 << oct) < 25.0f && up < 32.0f) up *= 2.0f;      // never under 25 Hz: an octave up instead
            const float a = hz0 * up / (float) (1 << oct), b = y.hz * up / (float) (1 << oct), sr = (float) s.sr, g0 = y.subG; y.subG += (to - y.subG) * 0.2f;
            auto blep = [] (float t, float d) { if (t < d) { t /= d; return t + t - t * t - 1; } if (t > 1 - d) { t = (t - 1) / d; return t * t + t + t + 1; } return 0.0f; };
            for (int i = 0; i < kBlock; ++i)
            {
                const float at = (float) (i + 1) / kBlock, inc = std::max (0.0f, std::min (0.45f, (a + (b - a) * at) / sr)), p = y.subPh; float x;
                if (shape == 1) x = p < 0.25f ? 4 * p : p < 0.75f ? 2 - 4 * p : 4 * p - 4;
                else if (shape == 2) { x = p < 0.5f ? 1.0f : -1.0f; x += blep (p, inc); float q = p + 0.5f; if (q >= 1) q -= 1; x -= blep (q, inc); x *= 0.7f; }
                else if (shape == 3) { float q = p + 0.5f; if (q >= 1) q -= 1; x = 2 * q - 1 - blep (q, inc); x *= 0.8f; }
                else x = std::sin (6.2831853f * p);
                x = x * norm / (1.0f + drive * std::fabs (x));
                const float out = x * (g0 + (y.subG - g0) * at); y.pre[0][i] += out; y.pre[1][i] += out;
                y.subPh += inc; if (y.subPh >= 1) y.subPh -= 1;
            }
        }
        template <class G> void layerPitch (Shared& s, int l, G&& v)
        {
            auto& y = layer[(size_t) l]; const float to = layerSemis (s, l, v); y.semis = to; hz0 = y.hz;
            if (to != y.hzOf) { y.hz = hzAt (s, to); y.hzOf = to; }
        }
        float hz0 = 261;

        template <class G> void renderLayer (Shared& s, int l, G&& v, const TieIn& in)
        {
            auto& y = layer[(size_t) l]; const State& st = *s.st;
            SpiritBlock b; const int kind = (int) (st.get (layerS (l, sOpt)) + 0.5f);
            for (int d = 0; d < kDials; ++d)
            {
                const float t = v (layerP (l, lDial + d)); if (y.snap) y.dial[d] = t; else { y.dial[d] += (t - y.dial[d]) * 0.12f; if (std::fabs (t - y.dial[d]) < 1e-5f) y.dial[d] = t; }
                if (y.snap || y.dial[d] != y.seen[d] || kind != y.seenKind) { const auto& i = dialInfo (y.engine, d, kind); y.unit[d] = warp (y.dial[d], i.lo, i.hi, i.centre); y.seen[d] = y.dial[d]; }
                b.dial[d] = y.unit[d];
            }
            if (y.engine == eRelic) b.dial[6] = std::min (b.dial[6], st.get (glob (uPartials)));       // Most partials
            if (s.fewer > 0)            // over the CPU limit: down to 16 partials, a quarter of the grains
            {
                if (y.engine == eRelic) { const float top = std::max (16.0f, st.get (glob (uPartials))); b.dial[6] = std::min (b.dial[6], top * std::exp2 (-s.fewer * std::log2 (top / 16))); }
                else if (y.engine == eDust) b.dial[3] *= 1 - 0.75f * s.fewer;
            }
            y.seenKind = kind; const bool snap = y.snap; y.snap = false;
            for (int o = 0; o < kOpts; ++o) b.opt[o] = v (layerS (l, sOpt + o));
            alignas (32) float base[kBlock], hz[kBlock], ol[kBlock], ork[kBlock];
            for (int i = 0; i < kBlock; ++i) base[i] = hz0 + (y.hz - hz0) * (float) (i + 1) / kBlock;
            b.fm = in.hasFm ? in.fm : nullptr; b.excite = in.hasEx ? in.ex : nullptr; b.strikeAt = in.strikeAt; b.strikeVel = in.strikeVel; b.bpm = (float) s.bpm;
            for (int c = 0; c < 2; ++c) for (int i = 0; i < kBlock; ++i) y.pre[c][i] = 0;
            const int n = y.nUni; const float det = n > 1 ? v (layerP (l, lUniDetune)) : 0, bl = v (layerP (l, lUniBlend)) * 0.01f, wd = v (layerP (l, lUniWidth)) * 0.01f;
            float w[8], sum = 0; for (int u = 0; u < n; ++u) { const float q = std::fabs (uniPos (u, n)); w[u] = q <= 1.0f / (float) std::max (1, n - 1) + 1e-3f ? 1.0f : bl;
                if (s.thinner > 0 && n > 2) { const int out = std::abs (2 * u - (n - 1)) / 2, most = (n + 1) / 2; w[u] *= std::min (1.0f, std::max (0.0f, (float) most - (float) (most - 1) * s.thinner - (float) out)); }     // the outer copies go first, in pairs
                sum += w[u] * w[u]; }
            sum = 1 / std::sqrt (std::max (1e-6f, sum));
            for (int u = 0; u < n; ++u)
            {
                const float p = uniPos (u, n); float r = n > 1 ? std::pow (2.0f, det * p / 1200) : 1.0f; if (n > 1 && ana.amt > 0) r *= std::pow (2.0f, Analog::detune (s.anaSeed, index, l, u, ana.amt) / 1200); float gl, gr; panLaw ((u & 1 ? -1.0f : 1.0f) * std::fabs (p) * (n > 1 ? wd : 0), gl, gr);
                gl *= w[u] * sum; gr *= w[u] * sum;
                if (snap) { y.ratio[u] = r; y.uL[u] = gl; y.uR[u] = gr; }
                if (n > 1) { const float q0 = y.ratio[u], q1 = r; for (int i = 0; i < kBlock; ++i) hz[i] = base[i] * (q0 + (q1 - q0) * (float) (i + 1) / kBlock); b.pitchHz = hz; } else b.pitchHz = base;
                b.outL = ol; b.outR = ork; if (in.choke) y.sp[u]->choke();
                if ((y.asleep >> u & 1) && (gl + gr <= 0 || ! held)) { y.ratio[u] = r; y.uL[u] = y.uR[u] = 0; continue; }
                if (s.thinner > 0 && gl + gr <= 0 && y.uL[u] + y.uR[u] <= 0 && ! snap) { y.asleep |= 1u << u; continue; } y.asleep &= ~(1u << u);
                y.sp[u]->render (b);
                const float l0 = y.uL[u], r0 = y.uR[u]; { using spec::V4; static const float upTo[4] = { 1, 2, 3, 4 }; V4 t = V4::at (upTo) * V4::all (1.0f / kBlock); const V4 st4 = V4::all (4.0f / kBlock), a0 = V4::all (l0), a1 = V4::all (gl - l0), b0 = V4::all (r0), b1 = V4::all (gr - r0); for (int i = 0; i < kBlock; i += 4, t = t + st4) { (V4::at (y.pre[0] + i) + V4::at (ol + i) * (a0 + a1 * t)).to (y.pre[0] + i); (V4::at (y.pre[1] + i) + V4::at (ork + i) * (b0 + b1 * t)).to (y.pre[1] + i); } }
                y.ratio[u] = r; y.uL[u] = gl; y.uR[u] = gr;
            }
        }

        void runFilter (const Shared& s, int slot, const float (&a)[2][kBlock], const float (&b)[2][kBlock], const Filters::Set (&set)[2][2], int parts, float (&y)[2][kBlock])
        {
            if (filter[slot] == nullptr) { for (int c = 0; c < 2; ++c) for (int i = 0; i < kBlock; ++i) y[c][i] = 0; return; }
            Filters& f = *filter[slot]; const State& st = *s.st; if (! filterOn[slot]) f.reset();
            for (int p = 0; p < parts; ++p)
            {
                const int o = p * s.tickSamples;
                f.set (set[p][0], set[p][1], (int) (st.get (glob (uRouting)) + 0.5f), mod.value (pFilterBalance) * 0.01f, s.filterOver, st.get (glob (uMatch)) > 0.5f);
                f.process (a[0] + o, a[1] + o, b[0] + o, b[1] + o, nullptr, nullptr, y[0] + o, y[1] + o, s.tickSamples);
            }
            for (int c = 0; c < 2; ++c) for (int i = 0; i < kBlock; ++i) y[c][i] = std::isfinite (y[c][i]) ? guard (y[c][i]) : 0.0f;
        }
        void out (Shared& s, int l, int at, const float (&x)[2][kBlock], bool direct)
        {
            auto& b = s.surround ? (direct ? s.dir[l] : s.fx[l]) : direct ? s.sumDir : s.sumFx;
            if (gest < 0 && fadeA == 1 && fadeB == 1) { Shared::add (b, at, x[0], x[1]); return; }
            alignas (32) float q[2][kBlock]; for (int i = 0; i < kBlock; ++i) { const float g = (fadeA + (fadeB - fadeA) * (float) (i + 1) / kBlock) * gestG[i]; q[0][i] = x[0][i] * g; q[1][i] = x[1][i] * g; }
            Shared::add (b, at, q[0], q[1]);
        }
        // this note's part of "all together", and of "newest"
        void shareSource (Shared& s, int l, int at, const Layer& y)
        {
            const float to = newTo, from = newFrom;
            const float* p[3][2] = { { y.pre[0], y.pre[1] }, { y.post[0], y.post[1] }, { ((ownFilter >> l) & 1) ? y.filt[0] : y.post[0], ((ownFilter >> l) & 1) ? y.filt[1] : y.post[1] } };
            for (int k = 0; k < 3; ++k)
            {
                alignas (32) float a[2][kBlock], b[2][kBlock];
                for (int i = 0; i < kBlock; ++i) { const float t = (float) (i + 1) / kBlock, g = fadeA + (fadeB - fadeA) * t, n = from + (to - from) * t; for (int c = 0; c < 2; ++c) { a[c][i] = p[k][c][i] * g; b[c][i] = a[c][i] * n; } }
                Shared::add (s.all[l][k], at, a[0], a[1]); if (from > 0 || to > 0) Shared::add (s.newOne[l][k], at, b[0], b[1]);
            }
        }
        float newFrom = 1, newTo = 1;

        void tieWaves (const Layer& y)
        {
            const auto& t = sch.tie[(size_t) tieShown]; const auto& f = layer[(size_t) (t.from < kLayers ? t.from : 0)];
            for (int i = 0; i < kBlock; i += 4) { tieWave[0][tieWaveAt] = t.from < kLayers ? 0.5f * (f.post[0][i] + f.post[1][i]) : tie[tieShown].M[i]; tieWave[1][tieWaveAt] = tie[tieShown].M[i]; tieWave[2][tieWaveAt] = 0.5f * (y.pre[0][i] + y.pre[1][i]); tieWaveAt = (tieWaveAt + 1) & 255; }
        }
    };
}
