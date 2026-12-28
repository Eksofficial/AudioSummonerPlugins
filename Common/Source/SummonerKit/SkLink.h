#pragma once

// Summoner Link (plain C++, no JUCE): the shared memory through which Puppeteer modulates the parameters
// of other kit plugins. Opt-in per plugin (Traits `static constexpr bool kLink = true;`); a plugin without it
// compiles exactly as before.
//
// One `Bus` lives in a memory-mapped file every plugin binary of the user maps (SkLinkHost.h does the mapping;
// tests use a plain Bus in memory). It holds:
//   - up to kPups Puppeteer slots: their source values (block rate), the definitions of their LFOs and step
//     sequencers (so a target evaluates them itself, from its own transport: no lag, exact phase), and the
//     phase anchors of the free-running ones;
//   - up to kTargets target slots: the plugin's name, track, parameter list, a few signals it publishes
//     (levels and the engine's own), the parameter last touched in its window (LINK), and one route bank per
//     Puppeteer slot (which source moves which parameter, by how much).
// Every slot has one writer. Readers copy under a sequence lock and drop the copy if it was being written.
// A slot is alive while its heartbeat (steady-clock microseconds) is under 3 s old.
//
// The target never changes its host parameters: Target::modulate() adds the offsets to a copy of the values
// it hands the engine (normalised like the host's range, skew included), and the knobs show a ring.

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
#include "SkParams.h"

namespace sk::link
{
    constexpr uint32_t kMagic = 0x4b4e4c53u;   // "SLNK"
    constexpr int kLayout = 3;                 // bump when the Bus layout changes (the file name carries it); 2: 256 parameters, 3: 384 (Conflux)
    constexpr int kTargets = 64, kParams = 384, kPups = 4, kRoutes = 24, kSignals = 4;
    constexpr int kPeriodic = 6, kSources = 25, kSteps = 16;
    constexpr int kSub = 32;                   // a modulated engine gets new values every 32 samples

    inline int64_t nowUs()
    {
        return (int64_t) std::chrono::duration_cast<std::chrono::microseconds> (std::chrono::steady_clock::now().time_since_epoch()).count();
    }
    // alive: a heartbeat under 3 s old (one "from the future" is a stale slot from before a reboot)
    inline bool fresh (int64_t beat, int64_t now) { return beat != 0 && beat <= now + 1000000 && now - beat < 3000000; }

    //==========================================================================
    // sequence lock (one writer)
    template <class F> void seqWrite (std::atomic<uint32_t>& s, F&& f)
    {
        const uint32_t v = s.load (std::memory_order_relaxed);
        s.store (v + 1, std::memory_order_relaxed);
        std::atomic_thread_fence (std::memory_order_release);
        f();
        std::atomic_thread_fence (std::memory_order_release);
        s.store (v + 2, std::memory_order_release);
    }
    template <class F> bool seqRead (const std::atomic<uint32_t>& s, F&& f, int tries = 4)
    {
        for (int t = 0; t < tries; ++t)
        {
            const uint32_t a = s.load (std::memory_order_acquire);
            if (a & 1u) continue;
            f();
            std::atomic_thread_fence (std::memory_order_acquire);
            if (s.load (std::memory_order_relaxed) == a) return true;
        }
        return false;
    }

    inline void copyStr (char* dst, int cap, const char* src)
    {
        int i = 0;
        if (src != nullptr) for (; i < cap - 1 && src[i] != 0; ++i) dst[i] = src[i];
        dst[i] = 0;
    }

    //==========================================================================
    struct ParamDesc
    {
        char id[24];
        char name[28];
        float lo, hi, def, skewCentre;
        int16_t kind, numChoices;
    };

    struct Route
    {
        int16_t src = -1, param = -1;   // Puppeteer source, the target's parameter index
        float amount = 0.0f;            // -1..1 of the parameter's normalised range
        float phase = 0.0f;             // cycles, added for LFOs and step sequencers (per-target phase)
    };

    struct RouteBank
    {
        std::atomic<uint32_t> seq;
        std::atomic<uint64_t> owner;    // the Puppeteer's id that wrote it
        int32_t count;
        Route r[kRoutes];
    };

    // An LFO or a step sequencer as the target evaluates it
    struct Periodic
    {
        int32_t kind;        // 0 none, 1 LFO, 2 steps
        int32_t shape;       // LFO shape
        int32_t sync;        // 1 = follows the host's beats
        int32_t bipolar;
        float rateHz;        // cycles per second (free)
        float beats;         // beats per cycle (sync)
        float phase0;        // cycles
        float glide;         // steps: 0..1 of a step
        int32_t len;         // steps: 1..16
        uint32_t seed;       // random shapes
        float steps[kSteps]; // -1..1
    };

    struct Anchor { double phase; double rate; int64_t us; };   // a free-running phase (cycles, no phase0) at a moment

    struct PupSlot
    {
        std::atomic<uint32_t> state;   // 0 free, 1 being claimed, 2 live
        std::atomic<uint64_t> id;
        std::atomic<int64_t> beat;
        std::atomic<uint32_t> defSeq;
        Periodic def[kPeriodic];
        std::atomic<uint32_t> ancSeq;
        Anchor anc[kPeriodic];
        std::atomic<float> value[kSources];
        std::atomic<int32_t> learning; // 1 while LINK waits for a touch (targets may show it)
    };

    struct TargetSlot
    {
        std::atomic<uint32_t> state;
        std::atomic<uint64_t> id;
        std::atomic<int64_t> beat;
        std::atomic<uint32_t> descSeq;
        char plugin[32];
        char track[48];
        uint32_t trackColour;
        int32_t numParams;
        ParamDesc params[kParams];
        int32_t numSignals;
        char signalName[kSignals][20];
        std::atomic<float> signal[kSignals];
        std::atomic<uint32_t> touchCount;
        std::atomic<int32_t> touchParam;
        RouteBank bank[kPups];
    };

    struct Bus
    {
        std::atomic<uint32_t> magic;
        uint32_t layout;
        PupSlot pups[kPups];
        TargetSlot t[kTargets];
    };

    // The bus this binary uses (set by SkLinkHost.h, or by a test). Null = linking is off.
    inline Bus*& globalBus() { static Bus* b = nullptr; return b; }

    inline void initBus (Bus& b)
    {
        uint32_t m = 0;
        if (b.magic.load() != kMagic && b.magic.compare_exchange_strong (m, kMagic)) b.layout = (uint32_t) kLayout;
    }

    //==========================================================================
    // Normalisation as the host's range does it (JUCE NormalisableRange with setSkewForCentre)
    inline double skewOf (const ParamDesc& d)
    {
        if (d.kind != 0 || ! (d.skewCentre > d.lo && d.skewCentre < d.hi)) return 1.0;
        return std::log (0.5) / std::log ((double) (d.skewCentre - d.lo) / (double) (d.hi - d.lo));
    }
    inline double to01 (const ParamDesc& d, double sk, double v)
    {
        if (d.hi <= d.lo) return 0.0;
        const double p = std::fmin (1.0, std::fmax (0.0, (v - d.lo) / (double) (d.hi - d.lo)));
        return sk == 1.0 ? p : std::pow (p, sk);
    }
    inline double from01 (const ParamDesc& d, double sk, double p)
    {
        p = std::fmin (1.0, std::fmax (0.0, p));
        if (sk != 1.0 && p > 0.0) p = std::exp (std::log (p) / sk);
        double v = d.lo + (d.hi - d.lo) * p;
        if (d.kind != 0) v = std::floor (v + 0.5);   // switches and choices step
        return v;
    }
    inline ParamDesc descOf (const ParamInfo& p)
    {
        ParamDesc d {};
        copyStr (d.id, (int) sizeof d.id, p.id);
        copyStr (d.name, (int) sizeof d.name, p.name);
        d.lo = p.lo; d.hi = p.hi; d.def = p.def; d.skewCentre = p.skewCentre;
        d.kind = (int16_t) p.kind; d.numChoices = (int16_t) p.numChoices;
        return d;
    }

    //==========================================================================
    // LFO shapes and the step sequencer: the same function in Puppeteer and in every target
    enum Shape { shSine = 0, shTriangle, shSawUp, shSawDown, shSquare, shPulse, shSmoothRandom, shSteppedRandom, kNumShapes };

    inline float hashUnit (int64_t n, uint32_t seed)   // -1..1, the same for the same cycle and seed
    {
        uint64_t x = (uint64_t) n * 0x9E3779B97F4A7C15ull ^ ((uint64_t) seed << 17) ^ 0xD1B54A32D192ED03ull;
        x ^= x >> 31; x *= 0xBF58476D1CE4E5B9ull; x ^= x >> 27; x *= 0x94D049BB133111EBull; x ^= x >> 31;
        return (float) ((double) (x >> 11) * (1.0 / 9007199254740992.0) * 2.0 - 1.0);
    }

    inline float evalPeriodic (const Periodic& d, double cyc)
    {
        const double fl = std::floor (cyc);
        const double f = cyc - fl;
        const int64_t n = (int64_t) fl;
        if (d.kind == 2)
        {
            const int len = d.len < 1 ? 1 : (d.len > kSteps ? kSteps : d.len);
            const double pos = f * len;
            const int i = (int) pos < len ? (int) pos : len - 1;
            const double t = pos - i;
            const float a = d.steps[i], b = d.steps[(i + 1) % len];
            const double g = d.glide;
            if (g > 0.001 && t > 1.0 - g)
            {
                const double x = (t - (1.0 - g)) / g;
                return (float) (a + (b - a) * (0.5 - 0.5 * std::cos (3.14159265358979 * x)));
            }
            return a;
        }
        if (d.kind != 1) return 0.0f;
        double v = 0.0;
        switch (d.shape)
        {
            case shSine:      v = std::sin (6.28318530717959 * f); break;
            case shTriangle:  v = f < 0.25 ? 4.0 * f : (f < 0.75 ? 2.0 - 4.0 * f : 4.0 * f - 4.0); break;
            case shSawUp:     v = 2.0 * f - 1.0; break;
            case shSawDown:   v = 1.0 - 2.0 * f; break;
            case shSquare:    v = f < 0.5 ? 1.0 : -1.0; break;
            case shPulse:     v = f < 0.25 ? 1.0 : -1.0; break;
            case shSmoothRandom:
            {
                const double a = hashUnit (n, d.seed), b = hashUnit (n + 1, d.seed);
                v = a + (b - a) * (0.5 - 0.5 * std::cos (3.14159265358979 * f));
                break;
            }
            case shSteppedRandom: v = hashUnit (n, d.seed); break;
            default: break;
        }
        return (float) (d.bipolar ? v : 0.5 * (v + 1.0));
    }

    inline double cycleRate (const Periodic& d, double bpm)   // cycles per second
    {
        if (d.sync) return d.beats > 0.0f ? bpm / 60.0 / d.beats : 0.0;
        return d.rateHz;
    }

    //==========================================================================
    // Slot claims (message thread)
    inline int claimTarget (Bus& b, uint64_t id)
    {
        const int64_t now = nowUs();
        for (int i = 0; i < kTargets; ++i)
        {
            auto& s = b.t[i];
            uint32_t st = s.state.load();
            bool got = false;
            if (st == 0) got = s.state.compare_exchange_strong (st, 1u);
            else if (st == 2 && ! fresh (s.beat.load(), now)) got = s.state.compare_exchange_strong (st, 1u);
            if (! got) continue;
            s.id.store (id);
            s.beat.store (now);
            s.touchParam.store (-1);
            for (auto& rb : s.bank) seqWrite (rb.seq, [&] { rb.count = 0; rb.owner.store (0); });
            return i;
        }
        return -1;
    }
    inline int claimPup (Bus& b, uint64_t id)
    {
        const int64_t now = nowUs();
        for (int i = 0; i < kPups; ++i)
        {
            auto& s = b.pups[i];
            uint32_t st = s.state.load();
            bool got = false;
            if (st == 0) got = s.state.compare_exchange_strong (st, 1u);
            else if (st == 2 && ! fresh (s.beat.load(), now)) got = s.state.compare_exchange_strong (st, 1u);
            if (! got) continue;
            s.id.store (id);
            s.beat.store (now);
            s.learning.store (0);
            seqWrite (s.defSeq, [&] { std::memset (s.def, 0, sizeof s.def); });
            for (auto& v : s.value) v.store (0.0f);
            s.state.store (2u);
            return i;
        }
        return -1;
    }
    inline bool targetLive (const Bus& b, int i, int64_t now)
    {
        return i >= 0 && i < kTargets && b.t[i].state.load (std::memory_order_acquire) == 2 && fresh (b.t[i].beat.load (std::memory_order_relaxed), now);
    }
    inline bool pupLive (const Bus& b, int i, int64_t now)
    {
        return i >= 0 && i < kPups && b.pups[i].state.load (std::memory_order_acquire) == 2 && fresh (b.pups[i].beat.load (std::memory_order_relaxed), now);
    }
    inline int findTarget (const Bus& b, uint64_t id, int64_t now)
    {
        if (id == 0) return -1;
        for (int i = 0; i < kTargets; ++i)
            if (targetLive (b, i, now) && b.t[i].id.load() == id) return i;
        return -1;
    }

    //==========================================================================
    // A kit plugin's side. attach/adopt/setTrack/touched/heartbeat on the message thread (or the host's thread for
    // the track), beginBlock/modulate/publish on the audio thread.
    class Target
    {
    public:
        Target() { for (auto& o : ringOff) o.store (0.0f); }
        ~Target() { detach(); }
        Target (const Target&) = delete;
        Target& operator= (const Target&) = delete;

        // the plugin's parameters and the names of the signals it publishes. The bus carries kParams of them: `pick` (opt-in, for a plugin
        // with more) lists the ones it carries, by their place in the plugin's own table, in rising order; without it, the first kParams.
        // Everything outside this class counts parameters by the plugin's own table; inside, and on the bus, by their place in the list.
        bool attach (Bus* b, uint64_t newId, const char* pluginName, const ParamInfo* p, int n, const char* const* sigNames, int nSig,
                     const int16_t* pick = nullptr, int nPick = 0)
        {
            detach();
            bus = b;
            if (bus == nullptr) return false;
            initBus (*bus);
            id = newId;
            plugin = pluginName; params = p; numAll = n; sigs = sigNames; numSig = nSig < kSignals - 2 ? nSig : kSignals - 2;
            const int have = pick != nullptr ? nPick : n;
            numP = have < kParams ? have : kParams;
            place.assign ((size_t) numAll, (int16_t) -1);
            for (int i = 0; i < numP; ++i)
            {
                own[i] = (int16_t) (pick != nullptr ? pick[i] : i);
                place[(size_t) own[i]] = (int16_t) i;
                const auto& q = params[own[i]];
                descs[i] = descOf (q); skews[i] = skewOf (descs[i]); grown[i] = q.grownFrom;
            }
            return claim();
        }
        void detach()
        {
            const int s = slot.exchange (-1);
            if (bus != nullptr && s >= 0)
            {
                auto& t = bus->t[s];
                if (t.id.load() == id) { t.beat.store (0); t.state.store (0u); }
            }
        }
        uint64_t linkId() const { return id; }
        int slotIndex() const { return slot.load(); }

        // take on a saved id (a reopened project); false if another live instance has it (a copy): keep ours
        bool adopt (uint64_t savedId)
        {
            if (bus == nullptr || savedId == 0 || savedId == id) return savedId == id;
            if (findTarget (*bus, savedId, nowUs()) >= 0) return false;
            id = savedId;
            const int s = slot.load();
            if (s >= 0) { auto& t = bus->t[s]; seqWrite (t.descSeq, [&] { t.id.store (id); }); }
            return true;
        }

        void setTrack (const char* name, uint32_t colour)
        {
            copyStr (trackName, (int) sizeof trackName, name);
            trackColour = colour;
            const int s = slot.load();
            if (bus != nullptr && s >= 0) writeDesc (bus->t[s]);
        }

        // message-thread heartbeat; re-claims a slot that was taken while this process slept
        void heartbeat()
        {
            if (bus == nullptr) return;
            const int s = slot.load();
            if (s < 0 || bus->t[s].id.load() != id || bus->t[s].state.load() != 2u) { slot.store (-1); claim(); return; }
            bus->t[s].beat.store (nowUs());
        }

        void touched (int param)
        {
            const int s = slot.load(), at = placeOf (param);
            if (bus == nullptr || s < 0 || at < 0) return;
            bus->t[s].touchParam.store (at);
            bus->t[s].touchCount.fetch_add (1u);
        }

        //======================================================================
        // audio thread: once per block. Returns true if any route moves this plugin now.
        bool beginBlock (double sampleRate, bool playing, double bpm, double ppq)
        {
            sr = sampleRate > 0 ? sampleRate : 48000.0;
            nRoutes = 0;
            const int s = slot.load (std::memory_order_relaxed);
            if (bus == nullptr || s < 0) { clearRing(); return false; }
            auto& t = bus->t[s];
            const int64_t now = nowUs();
            t.beat.store (now, std::memory_order_relaxed);
            isPlaying = playing; tempo = bpm > 1.0 ? bpm : 120.0; ppq0 = ppq;
            for (int p = 0; p < kPups; ++p)
            {
                auto& P = bus->pups[p];
                if (! pupLive (*bus, p, now)) { pupSeen[p] = false; continue; }
                const uint64_t pid = P.id.load (std::memory_order_relaxed);
                auto& B = t.bank[p];
                int cnt = 0; uint64_t owner = 0;
                Route tmp[kRoutes];
                if (! seqRead (B.seq, [&] { owner = B.owner.load (std::memory_order_relaxed); cnt = B.count; if (cnt > kRoutes) cnt = kRoutes; if (cnt < 0) cnt = 0;
                                            std::memcpy (tmp, B.r, sizeof (Route) * (size_t) cnt); }))
                {
                    cnt = 0;
                    // being written: keep last block's routes of this Puppeteer
                    for (int r = 0; r < lastCount[p]; ++r) if (nRoutes < kMaxLocal) local[nRoutes++] = lastRoutes[p][r];
                    continue;
                }
                if (owner != pid) cnt = 0;
                lastCount[p] = 0;
                if (cnt == 0) { pupSeen[p] = false; continue; }

                // the Puppeteer's LFO and step definitions (re-read when they change) and its free-running phases
                const uint32_t ds = P.defSeq.load (std::memory_order_acquire);
                if (! pupSeen[p] || ds != defSeen[p] || pid != pupId[p])
                    if (seqRead (P.defSeq, [&] { std::memcpy (defs[p], P.def, sizeof defs[p]); })) defSeen[p] = ds;
                Anchor anc[kPeriodic];
                const bool haveAnc = seqRead (P.ancSeq, [&] { std::memcpy (anc, P.anc, sizeof anc); });
                if (pid != pupId[p]) { for (auto& h : phaseInit[p]) h = false; for (auto& h : smInit[p]) h = false; pupId[p] = pid; }
                pupSeen[p] = true;

                for (int k = 0; k < kPeriodic; ++k)
                {
                    const auto& d = defs[p][k];
                    if (d.kind == 0) continue;
                    const double rate = cycleRate (d, tempo);
                    rates[p][k] = rate;
                    if (d.sync && isPlaying) continue;   // from the transport, per sample
                    if (haveAnc && anc[k].us != 0)
                    {
                        const double want = anc[k].phase + anc[k].rate * (double) (now - anc[k].us) * 1.0e-6;
                        const double err = want - phase[p][k];
                        if (! phaseInit[p][k] || std::fabs (err) > 0.25) { phase[p][k] = want; phaseInit[p][k] = true; }
                        else phase[p][k] += 0.1 * err;   // a gentle pull: no jumps from the threads' timing
                    }
                    else if (! phaseInit[p][k]) { phase[p][k] = 0.0; phaseInit[p][k] = true; }
                }

                for (int r = 0; r < cnt; ++r)
                {
                    const auto& rt = tmp[r];
                    if (rt.param < 0 || rt.param >= numP || rt.src < 0 || rt.src >= kSources) continue;
                    Local L { (int8_t) p, rt.src, rt.param, rt.amount, rt.phase };
                    if (nRoutes < kMaxLocal) local[nRoutes++] = L;
                    if (lastCount[p] < kRoutes) lastRoutes[p][lastCount[p]++] = L;
                    // values that are not evaluated here: read once a block, smoothed per step
                    const int k = rt.src - 8;
                    if (! (k >= 0 && k < kPeriodic && defs[p][k].kind != 0))
                    {
                        target[p][rt.src] = P.value[rt.src].load (std::memory_order_relaxed);
                        if (! smInit[p][rt.src]) { sm[p][rt.src] = target[p][rt.src]; smInit[p][rt.src] = true; }
                    }
                }
            }
            blockPos = 0;
            if (nRoutes == 0) clearRing();
            return nRoutes > 0;
        }

        // the values for the engine at sample `i` of the block (call at i = 0, 32, 64 ...): base = the host's
        // values (all of the plugin's own, also those the bus does not carry), out = base with the offsets added.
        // `span`: how many samples these values stand for (a plugin that takes them once per block says its block, or a macro would trail behind)
        void modulate (const float* base, float* out, int i, int span = kSub)
        {
            for (int k = 0; k < numAll; ++k) out[k] = base[k];
            for (int k = 0; k < numP; ++k) off[k] = 0.0f;
            if (nRoutes == 0) return;
            const double dt = (double) (i - blockPos) / sr;
            blockPos = i;
            const double ppqNow = ppq0 + (double) i / sr * tempo / 60.0;
            const float a = (float) (1.0 - std::exp (-(double) span / (0.008 * sr)));   // published values: about 8 ms
            for (int p = 0; p < kPups; ++p)
                for (int s = 0; s < kSources; ++s)
                    if (smInit[p][s]) sm[p][s] += (target[p][s] - sm[p][s]) * a;
            for (int p = 0; p < kPups; ++p)
                for (int k = 0; k < kPeriodic; ++k)
                    if (phaseInit[p][k] && dt > 0.0) phase[p][k] += rates[p][k] * dt;

            bool touchedP[kParams] = {};
            for (int r = 0; r < nRoutes; ++r)
            {
                const auto& L = local[r];
                float v;
                const int k = L.src - 8;
                if (k >= 0 && k < kPeriodic && defs[L.pup][k].kind != 0)
                {
                    const auto& d = defs[L.pup][k];
                    const double cyc = (d.sync && isPlaying ? ppqNow / (d.beats > 0.0f ? d.beats : 1.0f) : phase[L.pup][k]) + d.phase0 + L.phase;
                    v = evalPeriodic (d, cyc);
                }
                else v = sm[L.pup][L.src];
                off[L.param] += L.amount * v;
                touchedP[L.param] = true;
            }
            for (int k = 0; k < numP; ++k)
            {
                if (! touchedP[k]) { if (i == 0) ringOff[k].store (0.0f, std::memory_order_relaxed); continue; }
                const float b = base[own[k]];
                const double b01 = grown[k] > 1 ? grownPlace (grown[k], b) : to01 (descs[k], skews[k], b);
                const double m01 = std::fmin (1.0, std::fmax (0.0, b01 + off[k]));
                out[own[k]] = grown[k] > 1 ? (float) grownIndex (grown[k], descs[k].numChoices, m01) : (float) from01 (descs[k], skews[k], m01);
                ringOff[k].store ((float) (m01 - b01), std::memory_order_relaxed);
            }
        }

        // after the block's last sample: the free-running phases move on to the next block's start
        void endBlock (int n)
        {
            if (nRoutes == 0) return;
            const double dt = (double) (n - blockPos) / sr;
            for (int p = 0; p < kPups; ++p)
                for (int k = 0; k < kPeriodic; ++k)
                    if (phaseInit[p][k] && dt > 0.0) phase[p][k] += rates[p][k] * dt;
            blockPos = 0;
        }

        // levels (0..1) and the engine's own signals, once a block
        void publish (float inLevel, float outLevel, const float* engineSignals)
        {
            const int s = slot.load (std::memory_order_relaxed);
            if (bus == nullptr || s < 0) return;
            auto& t = bus->t[s];
            t.signal[0].store (inLevel, std::memory_order_relaxed);
            t.signal[1].store (outLevel, std::memory_order_relaxed);
            for (int k = 0; k < numSig; ++k) t.signal[2 + k].store (engineSignals != nullptr ? engineSignals[k] : 0.0f, std::memory_order_relaxed);
        }

        // the editor: how far the modulation moves a parameter now (normalised, signed)
        float offsetOf (int param) const { const int at = placeOf (param); return at >= 0 ? ringOff[at].load (std::memory_order_relaxed) : 0.0f; }
        int numParams() const { return numP; }

    private:
        int placeOf (int param) const { return param >= 0 && param < numAll ? place[(size_t) param] : -1; }
        bool claim()
        {
            const int s = claimTarget (*bus, id);
            if (s < 0) return false;
            writeDesc (bus->t[s]);
            bus->t[s].state.store (2u, std::memory_order_release);
            slot.store (s);
            return true;
        }
        void writeDesc (TargetSlot& t)
        {
            seqWrite (t.descSeq, [&]
            {
                copyStr (t.plugin, (int) sizeof t.plugin, plugin);
                copyStr (t.track, (int) sizeof t.track, trackName);
                t.trackColour = trackColour;
                t.numParams = numP;
                for (int i = 0; i < numP; ++i) t.params[i] = descs[i];
                t.numSignals = 2 + numSig;
                copyStr (t.signalName[0], 20, "In Level");
                copyStr (t.signalName[1], 20, "Out Level");
                for (int k = 0; k < numSig; ++k) copyStr (t.signalName[2 + k], 20, sigs[k]);
            });
        }
        void clearRing() { for (int k = 0; k < numP; ++k) ringOff[k].store (0.0f, std::memory_order_relaxed); }

        struct Local { int8_t pup; int16_t src, param; float amount, phase; };
        static constexpr int kMaxLocal = kPups * kRoutes;

        Bus* bus = nullptr;
        uint64_t id = 0;
        std::atomic<int> slot { -1 };
        const char* plugin = "";
        const ParamInfo* params = nullptr;
        const char* const* sigs = nullptr;
        int numP = 0, numSig = 0, numAll = 0;
        int16_t own[kParams] {};         // a place in the list -> the plugin's own table
        std::vector<int16_t> place;      // and back: -1 = the bus does not carry it
        ParamDesc descs[kParams] {};
        double skews[kParams] {};
        int grown[kParams] {};       // a choice list that grew: its old places (sk::choiceGrown)
        char trackName[48] {};
        uint32_t trackColour = 0;

        // audio thread
        double sr = 48000.0, tempo = 120.0, ppq0 = 0.0;
        bool isPlaying = false;
        int nRoutes = 0, blockPos = 0;
        Local local[kMaxLocal] {};
        Local lastRoutes[kPups][kRoutes] {};
        int lastCount[kPups] {};
        Periodic defs[kPups][kPeriodic] {};
        uint32_t defSeen[kPups] {};
        uint64_t pupId[kPups] {};
        bool pupSeen[kPups] {};
        double phase[kPups][kPeriodic] {}, rates[kPups][kPeriodic] {};
        bool phaseInit[kPups][kPeriodic] {};
        float target[kPups][kSources] {}, sm[kPups][kSources] {};
        bool smInit[kPups][kSources] {};
        float off[kParams] {};
        std::atomic<float> ringOff[kParams];
    };

    //==========================================================================
    // Puppeteer's audio side: publish values, definitions and anchors into its slot
    struct PupWriter
    {
        static void beat (Bus& b, int slot) { b.pups[slot].beat.store (nowUs(), std::memory_order_relaxed); }
        static void values (Bus& b, int slot, const float* v)
        {
            for (int s = 0; s < kSources; ++s) b.pups[slot].value[s].store (v[s], std::memory_order_relaxed);
        }
        static void defs (Bus& b, int slot, const Periodic* d)
        {
            auto& P = b.pups[slot];
            seqWrite (P.defSeq, [&] { std::memcpy (P.def, d, sizeof P.def); });
        }
        static void anchors (Bus& b, int slot, const Anchor* a)
        {
            auto& P = b.pups[slot];
            seqWrite (P.ancSeq, [&] { std::memcpy (P.anc, a, sizeof P.anc); });
        }
    };

    // Puppeteer's message-thread side: its routes into a target's bank (count 0 clears it)
    inline void writeRoutes (Bus& b, int target, int pupSlot, uint64_t pupId, const Route* r, int count)
    {
        auto& B = b.t[target].bank[pupSlot];
        if (count > kRoutes) count = kRoutes;
        seqWrite (B.seq, [&]
        {
            B.owner.store (pupId, std::memory_order_relaxed);
            B.count = count;
            if (count > 0) std::memcpy (B.r, r, sizeof (Route) * (size_t) count);
        });
    }

    // A copy of a target's description (false if it is being written or not live)
    struct TargetInfo
    {
        uint64_t id = 0;
        char plugin[32] {}, track[48] {};
        uint32_t trackColour = 0;
        int numParams = 0, numSignals = 0;
        ParamDesc params[kParams] {};
        char signalName[kSignals][20] {};
    };
    inline bool readTarget (const Bus& b, int i, TargetInfo& out)
    {
        if (! targetLive (b, i, nowUs())) return false;
        const auto& t = b.t[i];
        return seqRead (t.descSeq, [&]
        {
            out.id = t.id.load();
            std::memcpy (out.plugin, t.plugin, sizeof out.plugin);
            std::memcpy (out.track, t.track, sizeof out.track);
            out.plugin[31] = 0; out.track[47] = 0;
            out.trackColour = t.trackColour;
            out.numParams = t.numParams < 0 ? 0 : (t.numParams > kParams ? kParams : t.numParams);
            std::memcpy (out.params, t.params, sizeof (ParamDesc) * (size_t) out.numParams);
            out.numSignals = t.numSignals < 0 ? 0 : (t.numSignals > kSignals ? kSignals : t.numSignals);
            std::memcpy (out.signalName, t.signalName, sizeof out.signalName);
        });
    }
}
