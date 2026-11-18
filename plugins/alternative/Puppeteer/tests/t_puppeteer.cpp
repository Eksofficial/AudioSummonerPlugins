// Puppeteer + Summoner Link offline test: one Puppeteer and two real engines (Slumber, Aether) on one bus.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Puppeteer/Source -I plugins/alternative/Slumber/Source -I plugins/alternative/Aether/Source plugins/alternative/Puppeteer/tests/t_puppeteer.cpp
#include "PuppeteerDsp.h"
#include "SlumberDsp.h"
#include "AetherDsp.h"
#include <chrono>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

using namespace sk::link;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }

static std::unique_ptr<Bus> bus;
constexpr double SR = 48000.0;
constexpr int BLK = 256;

// a host's view of a linked plugin: its engine, its Target, its host values
template <class D, int N>
struct Host
{
    D dsp;
    Target link;
    std::array<float, N> base {}, mod {};
    std::vector<float> lastL;
    bool finite = true;
    double peak = 0.0, cpu = 0.0;
    std::array<float, N> lo {}, hi {};
    bool inRange = true;

    void init (const sk::ParamInfo* p, uint64_t id, const char* name, const char* const* sig)
    {
        dsp.prepare (SR); dsp.regenerate (7);
        for (int i = 0; i < N; ++i) base[(size_t) i] = p[i].def;
        for (int i = 0; i < N; ++i) { lo[(size_t) i] = p[i].lo; hi[(size_t) i] = p[i].hi; }
        link.attach (bus.get(), id, name, p, N, sig, 2);
    }
    void block (bool playing, double bpm, double ppq, double t0, bool linked = true)
    {
        const auto c0 = std::chrono::steady_clock::now();
        const bool on = linked && link.beginBlock (SR, playing, bpm, ppq);
        if (on) link.modulate (base.data(), mod.data(), 0); else mod = base;
        dsp.setParams (mod.data());
        for (int i = 0; i < BLK; ++i)
        {
            if (on && i > 0 && i % kSub == 0) { link.modulate (base.data(), mod.data(), i); dsp.setParams (mod.data()); }
            for (int k = 0; k < N; ++k) if (mod[(size_t) k] < lo[(size_t) k] - 1e-4f || mod[(size_t) k] > hi[(size_t) k] + 1e-4f) inRange = false;
            const double t = t0 + i / SR;
            const double x = 0.25 * std::sin (6.2831853 * 180.0 * t) * (std::fmod (t, 0.5) < 0.25 ? 1.0 : 0.2);
            double out[8] = {};
            dsp.process (x, x, out);
            for (double o : out) { if (! std::isfinite (o)) finite = false; peak = std::max (peak, std::fabs (o)); }
        }
        if (on) link.endBlock (BLK);
        float sig[2] = { dsp.linkSignal (0), dsp.linkSignal (1) };
        link.publish (0.5f, 0.5f, sig);
        cpu += std::chrono::duration<double> (std::chrono::steady_clock::now() - c0).count();
    }
};

static const char* const kSlmSig[2] = { "Echo Level", "Fog Level" };
static const char* const kAetSig[2] = { "Voice Pitch", "Transient" };

struct Pup
{
    ppt::Dsp dsp;
    std::array<float, ppt::kNumParams> prm {};
    int slot = -1;
    void init (unsigned seed)
    {
        for (int i = 0; i < ppt::kNumParams; ++i) prm[(size_t) i] = ppt::kParams[i].def;
        dsp.prepare (SR); dsp.regenerate (seed);
        slot = claimPup (*bus, 0xABCDEFull + seed);
        dsp.event (ppt::evSlot, (float) slot, 0, 0);
    }
    void block (bool playing, double bpm, double ppq, double t0)
    {
        dsp.setTransport (bpm, ppq, playing);
        dsp.setParams (prm.data());
        for (int i = 0; i < BLK; ++i)
        {
            const double t = t0 + i / SR;
            const double x = std::fmod (t, 0.5) < 0.01 ? 0.6 * std::sin (6.28 * 900.0 * t) : 0.002 * std::sin (6.28 * 90.0 * t);   // a click every 0.5 s
            double out[8];
            dsp.process (x, x, out);
        }
    }
};

int main()
{
    bus = std::make_unique<Bus>();
    std::memset (static_cast<void*> (bus.get()), 0, sizeof (Bus));
    globalBus() = bus.get();
    std::printf ("Bus size: %.0f KB\n", sizeof (Bus) / 1024.0);

    // ---- normalisation as the host's range (JUCE setSkewForCentre)
    {
        ParamDesc d = descOf (slm::kParams[slm::pTime]);   // 20..2000 ms, centre 400
        const double sk = skewOf (d);
        const double mid = from01 (d, sk, 0.5);
        double worst = 0.0;
        for (int i = 0; i <= 100; ++i) { const double x = i / 100.0; worst = std::max (worst, std::fabs (to01 (d, sk, from01 (d, sk, x)) - x)); }
        check (std::fabs (mid - 400.0) < 0.5 && worst < 1e-9, "skewed range: centre at 0.5, round trip exact");
    }

    Pup pup; pup.init (11);
    check (pup.slot == 0, "Puppeteer claims a slot");

    Host<slm::Dsp, slm::kNumParams> slumber;
    Host<aet::Dsp, aet::kNumParams> aether;
    slumber.init (slm::kParams, 1001, "Slumber", kSlmSig);
    aether.init (aet::kParams, 2002, "Aether", kAetSig);
    check (slumber.link.slotIndex() >= 0 && aether.link.slotIndex() >= 0 && slumber.link.slotIndex() != aether.link.slotIndex(), "two targets claim slots");
    {
        TargetInfo ti;
        const bool ok = readTarget (*bus, slumber.link.slotIndex(), ti);
        check (ok && std::string (ti.plugin) == "Slumber" && ti.numParams == slm::kNumParams && std::string (ti.params[slm::pFog].id) == "fog"
               && ti.numSignals == 4 && std::string (ti.signalName[3]) == "Fog Level", "the Puppeteer reads a target's name, parameters and signals");
    }

    // a copy of a plugin with the same saved id keeps its own
    {
        Target dup; dup.attach (bus.get(), 5555, "Slumber", slm::kParams, slm::kNumParams, kSlmSig, 2);
        check (! dup.adopt (1001) && dup.linkId() == 5555, "a duplicate id is refused (the copy keeps its own)");
        check (dup.adopt (7777) && dup.linkId() == 7777, "a free saved id is taken");
    }

    // routes: LFO 1 (synced, 1/4) -> Slumber Fog 40 %; Macro 1 -> Slumber Tone 50 % and Aether Mix -60 %;
    // Steps 1 -> Slumber Model (a choice) 100 %; Chaos -> Aether Formant 30 %; Random 1 -> Slumber Echo 20 %;
    // LFO 2 free (0.7 Hz) -> Aether Pitch 10 % with a quarter-cycle phase offset
    pup.prm[(size_t) ppt::pMacro1] = 80.0f;
    pup.prm[(size_t) ppt::lfoP (0, ppt::lDiv)] = 8.0f;                // 1/4
    pup.prm[(size_t) ppt::lfoP (1, ppt::lSync)] = 0.0f;
    pup.prm[(size_t) ppt::lfoP (1, ppt::lRate)] = 0.7f;
    const int sS = slumber.link.slotIndex(), sA = aether.link.slotIndex();
    {
        Route r[4] = { { ppt::srcLfo, slm::pFog, 0.4f, 0.0f }, { ppt::srcMacro, slm::pTone, 0.5f, 0.0f },
                       { ppt::srcSteps, slm::pModel, 1.0f, 0.0f }, { ppt::srcRandom, slm::pEcho, 0.2f, 0.0f } };
        writeRoutes (*bus, sS, pup.slot, bus->pups[pup.slot].id.load(), r, 4);
        Route a[3] = { { ppt::srcMacro, aet::pMix, -0.6f, 0.0f }, { ppt::srcChaos, aet::pFormant, 0.3f, 0.0f }, { ppt::srcLfo + 1, aet::pPitch, 0.1f, 0.25f } };
        writeRoutes (*bus, sA, pup.slot, bus->pups[pup.slot].id.load(), a, 3);
    }

    // ---- run 8 s, playing at 120 bpm; follow what the targets apply
    const double bpm = 120.0;
    double worstSync = 0.0, worstFree = 0.0, macroErr = 1.0;
    bool modelInt = true, modelMoved = false;
    float minModel = 9, maxModel = -9;
    const int blocks = (int) (8.0 * SR / BLK);
    for (int b = 0; b < blocks; ++b)
    {
        const double t0 = b * BLK / SR, ppq = t0 * bpm / 60.0;
        pup.block (true, bpm, ppq, t0);
        slumber.block (true, bpm, ppq, t0);
        aether.block (true, bpm, ppq, t0);

        // the synced LFO at the block start, as the target worked it out, against the formula from the transport
        const auto& d = pup.dsp.periodic (0);
        // slumber.mod holds the last sub-block's values: recompute the offset at that sample
        const int lastSub = BLK - kSub;
        const double ppqS = ppq + lastSub / SR * bpm / 60.0;
        const float lfo = evalPeriodic (d, ppqS / d.beats + d.phase0);
        ParamDesc fd = descOf (slm::kParams[slm::pFog]);
        const double want = from01 (fd, 1.0, to01 (fd, 1.0, slumber.base[slm::pFog]) + 0.4 * lfo);
        if (b > 4) worstSync = std::max (worstSync, std::fabs (want - slumber.mod[slm::pFog]));

        // the free LFO with its phase offset: the target's against the Puppeteer's own phase
        if (b > 200)
        {
            const float pv = pup.dsp.value (ppt::srcLfo + 1);   // the Puppeteer's value at its last control tick (phase 0 offset)
            (void) pv;
            const double off = aether.link.offsetOf (aet::pPitch) / 0.1;   // = LFO at (phase + 0.25)
            // the Puppeteer's phase, a quarter turned, at about the same moment
            const auto& d2 = pup.dsp.periodic (1);
            Anchor an[kPeriodic]; std::memcpy (an, bus->pups[pup.slot].anc, sizeof an);
            const double ph = an[1].phase + an[1].rate * (BLK - kSub) / SR;
            const double ref = evalPeriodic (d2, ph + d2.phase0 + 0.25);
            if (ref > -0.9 && ref < 0.9) worstFree = std::max (worstFree, std::fabs (off - ref));
        }
        if (b > 50) macroErr = std::fabs (aether.mod[aet::pMix] - (100.0 + (-0.6 * 0.8) * 100.0));
        const float mv = slumber.mod[slm::pModel];
        if (std::fabs (mv - std::round (mv)) > 1e-6f) modelInt = false;
        minModel = std::min (minModel, mv); maxModel = std::max (maxModel, mv);
    }
    modelMoved = maxModel > minModel;
    std::printf ("     synced LFO error %.2e, free LFO error %.3f, macro error %.3f, Model %.0f..%.0f\n", worstSync, worstFree, macroErr, minModel, maxModel);
    check (worstSync < 1e-3, "a synced LFO in the target matches the transport formula (no lag)");
    check (worstFree < 0.08, "a free LFO in the target follows the Puppeteer's phase (with its phase offset)");
    check (macroErr < 0.5, "a macro moves Aether's Mix by amount x value");
    check (modelInt && modelMoved, "a choice is stepped (whole values) and moves");
    check (slumber.inRange && aether.inRange, "modulated values stay inside their ranges");
    check (slumber.finite && aether.finite, "no NaN or inf in either engine");
    std::printf ("     peaks: Slumber %.3f, Aether %.3f\n", slumber.peak, aether.peak);
    check (slumber.peak < 4.0 && aether.peak < 4.0 && slumber.peak > 1e-3 && aether.peak > 1e-3, "levels are sane");

    // ---- signals: the Puppeteer listens to Slumber's fog level
    {
        pup.dsp.event (ppt::evListen, 0, (float) sS, 3);
        const double t0 = blocks * BLK / SR;
        pup.block (true, bpm, t0 * 2.0, t0);
        const float want = bus->t[sS].signal[3].load();
        check (std::fabs (pup.dsp.value (ppt::srcListen) - want) < 1e-6 && want > 0.0f, "Listen reads a target's signal");
    }

    // ---- every source moves and stays in range
    {
        bool ok = true;
        float mn[ppt::kNumSources], mx[ppt::kNumSources];
        for (int s = 0; s < ppt::kNumSources; ++s) { mn[s] = 9; mx[s] = -9; }
        for (int b = 0; b < (int) (6.0 * SR / BLK); ++b)
        {
            const double t0 = b * BLK / SR;
            pup.block (true, bpm, t0 * 2.0, t0);
            for (int s = 0; s < ppt::kNumSources; ++s) { const float v = pup.dsp.value (s); if (! std::isfinite (v) || v < -1.0001f || v > 1.0001f) ok = false; mn[s] = std::min (mn[s], v); mx[s] = std::max (mx[s], v); }
        }
        const int moving[] = { 8, 9, 10, 11, 12, 14, 15, 16, 17, 18, 19 };
        for (int s : moving) if (mx[s] - mn[s] < 0.05f) { std::printf ("     %s does not move (%.3f..%.3f)\n", ppt::kSourceNames[s], mn[s], mx[s]); ok = false; }
        std::printf ("     hits seen: %d (a click every 0.5 s for 14 s)\n", pup.dsp.hitCount());
        check (ok, "every running source moves, in -1..1, no NaN");
        check (pup.dsp.hitCount() >= 24 && pup.dsp.hitCount() <= 32, "the transient fires once per click");
    }

    // ---- chaos types and math ops, all finite
    {
        bool ok = true;
        for (int type = 0; type < 3; ++type)
            for (int op = 0; op < 12; ++op)
            {
                Pup p2; p2.init (3); p2.prm[(size_t) ppt::pChType] = (float) type; p2.prm[(size_t) ppt::mathP (0, ppt::xOp)] = (float) op;
                p2.prm[(size_t) ppt::pChSpeed] = 10.0f; p2.prm[(size_t) ppt::pChChar] = 100.0f;
                for (int b = 0; b < 400; ++b) p2.block (false, 120, 0, b * BLK / SR);
                for (int s = 0; s < ppt::kNumSources; ++s) if (! std::isfinite (p2.dsp.value (s))) ok = false;
                bus->pups[p2.slot].state.store (0);
            }
        check (ok, "every chaos type and math operation stays finite (fast and wild)");
    }

    // ---- seeds repeat: the same seed gives the same randoms and chaos; another seed does not
    {
        auto run = [&] (unsigned seed) {
            Pup p; p.init (seed);
            p.prm[(size_t) ppt::rndP (1, ppt::rMode)] = 0;
            p.prm[(size_t) ppt::lfoP (2, ppt::lShape)] = 6;
            std::vector<float> v;
            for (int b = 0; b < 600; ++b) { p.block (true, 120, b * BLK / SR * 2.0, b * BLK / SR); v.push_back (p.dsp.value (16)); v.push_back (p.dsp.value (17)); v.push_back (p.dsp.value (18)); v.push_back (p.dsp.value (10)); }
            bus->pups[p.slot].state.store (0);
            return v;
        };
        const auto a = run (21), b = run (21), c = run (22);
        check (a == b, "the same seed repeats exactly");
        check (a != c, "another seed differs");
    }

    // ---- Lock Randomness restart: the engine copy keeps its slot and starts the randoms over
    {
        Pup p; p.init (31);
        ppt::Dsp pristine; pristine.prepare (SR); pristine.regenerate (31);
        std::vector<float> first, second;
        for (int b = 0; b < 300; ++b) { p.block (true, 120, b * BLK / SR * 2.0, b * BLK / SR); first.push_back (p.dsp.value (16)); }
        p.dsp = pristine;
        for (int b = 0; b < 300; ++b) { p.block (true, 120, b * BLK / SR * 2.0, b * BLK / SR); second.push_back (p.dsp.value (16)); }
        check (p.dsp.slotIndex() == p.slot && first == second, "a restart keeps the link and repeats the randoms");
        bus->pups[p.slot].state.store (0);
    }

    // ---- a Puppeteer that goes away: its routes stop at once
    {
        bus->pups[pup.slot].beat.store (nowUs() - 5000000);   // as if it crashed 5 s ago
        const double t0 = 30.0;
        bool on = slumber.link.beginBlock (SR, true, bpm, t0 * 2.0);
        check (! on && slumber.link.offsetOf (slm::pFog) == 0.0f, "a stale Puppeteer is ignored and the rings clear");
        bus->pups[pup.slot].beat.store (nowUs());
        on = slumber.link.beginBlock (SR, true, bpm, t0 * 2.0);
        check (on, "it comes back when its heartbeat does");
        writeRoutes (*bus, sS, pup.slot, bus->pups[pup.slot].id.load(), nullptr, 0);
        check (! slumber.link.beginBlock (SR, true, bpm, t0 * 2.0), "cleared routes leave the target alone");
    }

    // ---- CPU: modulated (new values every 32 samples) against plain
    {
        Route r[3] = { { ppt::srcLfo, slm::pFog, 0.4f, 0.0f }, { ppt::srcLfo + 2, slm::pTone, 0.3f, 0.0f }, { ppt::srcMacro, slm::pTime, 0.2f, 0.0f } };
        writeRoutes (*bus, sS, pup.slot, bus->pups[pup.slot].id.load(), r, 3);
        Route a[2] = { { ppt::srcLfo, aet::pPitch, 0.2f, 0.0f }, { ppt::srcLfo + 1, aet::pFormant, 0.3f, 0.0f } };
        writeRoutes (*bus, sA, pup.slot, bus->pups[pup.slot].id.load(), a, 2);
        Host<slm::Dsp, slm::kNumParams> s2; s2.init (slm::kParams, 3003, "Slumber", kSlmSig);
        Host<aet::Dsp, aet::kNumParams> a2; a2.init (aet::kParams, 4004, "Aether", kAetSig);
        a2.base[aet::pPitch] = 5.0f; a2.base[aet::pFormant] = 2.0f;   // the plain one shifts too (an unshifted Aether costs less)
        slumber.cpu = aether.cpu = 0.0;
        const int nb = (int) (10.0 * SR / BLK);
        for (int b = 0; b < nb; ++b)
        {
            const double t0 = b * BLK / SR, ppq = t0 * 2.0;
            pup.block (true, bpm, ppq, t0);
            slumber.block (true, bpm, ppq, t0); s2.block (true, bpm, ppq, t0, false);
            aether.block (true, bpm, ppq, t0);  a2.block (true, bpm, ppq, t0, false);
        }
        std::printf ("     10 s: Slumber %.0f ms modulated / %.0f ms plain; Aether %.0f ms / %.0f ms\n",
                     slumber.cpu * 1e3, s2.cpu * 1e3, aether.cpu * 1e3, a2.cpu * 1e3);
        check (slumber.cpu < s2.cpu * 1.6 + 0.02 && aether.cpu < a2.cpu * 1.6 + 0.02, "modulation costs little CPU");
        check (slumber.finite && aether.finite, "no NaN under fast modulation");
    }

    std::printf (fails == 0 ? "ALL PASSED\n" : "%d FAILED\n", fails);
    return fails == 0 ? 0 : 1;
}
