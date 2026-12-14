// The four instruments linked in 2026-12 (Carrion, Forged, Gurdy, Pestilence): every parameter is routed from a
// Puppeteer macro in turn (both ends of the range, 100 %) while the engine plays, every 32 samples, as the kit does.
// Checks: the modulated value is inside the parameter's range and differs from the host's, nothing goes non-finite,
// the engine still makes sound, and a 10 s render costs about what an unmodulated one does.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Puppeteer/Source -I plugins/instruments/Carrion/Source -I plugins/instruments/Forged/Source -I plugins/instruments/Gurdy/Source -I plugins/instruments/Pestilence/Source plugins/alternative/Puppeteer/tests/t_linknew.cpp
#include "PuppeteerDsp.h"
#include "CarrionDsp.h"
#include "ForgedDsp.h"
#include "GurdyDsp.h"
#include "PestilenceDsp.h"
#include <chrono>
#include <cstdio>
#include <memory>

using namespace sk::link;
static int fails = 0;
static void check (bool ok, const std::string& w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w.c_str()); if (! ok) ++fails; }
static std::unique_ptr<Bus> bus;
constexpr double SR = 48000.0;
constexpr int BLK = 256;

struct Pup
{
    ppt::Dsp dsp; std::array<float, ppt::kNumParams> prm {}; int slot = -1;
    void init()
    {
        for (int i = 0; i < ppt::kNumParams; ++i) prm[(size_t) i] = ppt::kParams[i].def;
        dsp.prepare (SR); dsp.regenerate (3);
        slot = claimPup (*bus, 0xABCDull);
        dsp.event (ppt::evSlot, (float) slot, 0, 0);
    }
    void block (double t0)
    {
        dsp.setTransport (120.0, t0 * 2.0, true); dsp.setParams (prm.data());
        for (int i = 0; i < BLK; ++i) { double out[8]; dsp.process (0.0, 0.0, out); }
    }
};

template <class D, int N>
void run (const char* name, const sk::ParamInfo* P, uint64_t id)
{
    Pup pup; pup.init();
    D dsp; dsp.prepare (SR); dsp.regenerate (5);
    Target link; link.attach (bus.get(), id, name, P, N, nullptr, 0);
    const int slot = link.slotIndex();
    check (slot >= 0, std::string (name) + ": takes a slot");
    std::array<float, N> base {}, mod {};
    for (int i = 0; i < N; ++i) base[(size_t) i] = P[i].def;
    int moved = 0, still = 0, bad = 0; bool finite = true; double peak = 0.0;
    double t0 = 0.0;
    for (int param = 0; param < N; ++param)
        for (int hi = 0; hi < 2; ++hi)
        {
            pup.prm[(size_t) ppt::pMacro1] = hi ? 100.0f : 0.0f;
            Route r[1] = { { ppt::srcMacro, (int16_t) param, 1.0f, 0.0f } };
            writeRoutes (*bus, slot, pup.slot, bus->pups[pup.slot].id.load(), r, 1);
            // several blocks so the 8 ms smoothing settles
            for (int b = 0; b < 12; ++b)
            {
                pup.block (t0);
                const bool on = link.beginBlock (SR, true, 120.0, t0 * 2.0);
                if (on) link.modulate (base.data(), mod.data(), 0); else mod = base;
                dsp.setParams (mod.data());
                if (b == 0) { dsp.midiEvent (1, 1, 38, 100); dsp.midiEvent (1, 1, 52, 100); }
                for (int i = 0; i < BLK; ++i)
                {
                    if (on && i > 0 && i % kSub == 0) { link.modulate (base.data(), mod.data(), i); dsp.setParams (mod.data()); }
                    double out[8] = {};
                    dsp.process (0.0, 0.0, out);
                    for (double o : out) { if (! std::isfinite (o)) finite = false; peak = std::max (peak, std::fabs (o)); }
                }
                if (on) link.endBlock (BLK);
                t0 += BLK / SR;
            }
            for (int k = 0; k < N; ++k)
                if (mod[(size_t) k] < P[k].lo - 1e-3f || mod[(size_t) k] > P[k].hi + 1e-3f) ++bad;
            if (hi && std::fabs (mod[(size_t) param] - base[(size_t) param]) > 1e-4f) ++moved;
            if (hi && std::fabs (mod[(size_t) param] - base[(size_t) param]) <= 1e-4f && P[param].def < P[param].hi - 1e-6f) ++still;
            dsp.midiEvent (3, 1, 0, 0);
        }
    char buf[160];
    std::snprintf (buf, sizeof buf, "%s: %d of %d parameters move; every modulated value in range; output finite, peak %.2f", name, moved, N, peak);
    check (finite && bad == 0 && moved > 0 && still == 0, buf);
    writeRoutes (*bus, slot, pup.slot, bus->pups[pup.slot].id.load(), nullptr, 0);

    // CPU: 10 s with the Macro threaded onto the first three parameters against none
    auto cost = [&] (bool linked)
    {
        D d; d.prepare (SR); d.regenerate (5);
        if (linked)
        {
            Route r[3] = { { ppt::srcMacro, 0, 1.0f, 0.0f }, { ppt::srcMacro, 1, 0.5f, 0.0f }, { ppt::srcMacro, 2, -0.5f, 0.0f } };
            writeRoutes (*bus, slot, pup.slot, bus->pups[pup.slot].id.load(), r, 3);
        }
        else writeRoutes (*bus, slot, pup.slot, bus->pups[pup.slot].id.load(), nullptr, 0);
        const auto c0 = std::chrono::steady_clock::now();
        double tt = 100.0;
        for (int b = 0; b < (int) (10.0 * SR / BLK); ++b)
        {
            pup.prm[(size_t) ppt::pMacro1] = (float) (50.0 + 50.0 * std::sin (tt));
            pup.block (tt);
            const bool on = linked && link.beginBlock (SR, true, 120.0, tt * 2.0);
            if (on) link.modulate (base.data(), mod.data(), 0); else mod = base;
            d.setParams (mod.data());
            if (b % 100 == 0) d.midiEvent (1, 1, 36 + (b / 100) % 16, 110);
            for (int i = 0; i < BLK; ++i)
            {
                if (on && i > 0 && i % kSub == 0) { link.modulate (base.data(), mod.data(), i); d.setParams (mod.data()); }
                double out[8]; d.process (0.0, 0.0, out);
            }
            if (on) link.endBlock (BLK);
            tt += BLK / SR;
        }
        return std::chrono::duration<double> (std::chrono::steady_clock::now() - c0).count();
    };
    const double plain = cost (false), mod3 = cost (true);
    std::snprintf (buf, sizeof buf, "%s: 10 s plain %.0f ms, modulated %.0f ms (%.1fx real time)", name, plain * 1000, mod3 * 1000, 10.0 / mod3);
    check (mod3 < 1.5 * plain + 0.2, buf);   // (the time includes the Puppeteer engine itself; what matters is modulated vs plain)
    writeRoutes (*bus, slot, pup.slot, bus->pups[pup.slot].id.load(), nullptr, 0);
    link.detach();
}

int main()
{
    bus = std::make_unique<Bus>();
    std::memset (static_cast<void*> (bus.get()), 0, sizeof (Bus));
    globalBus() = bus.get();
    run<crn::Dsp, crn::kNumParams> ("Carrion", crn::kParams, 11);
    run<fgd::Dsp, fgd::kNumParams> ("Forged", fgd::kParams, 12);
    run<gdy::Dsp, gdy::kNumParams> ("Gurdy", gdy::kParams, 13);
    run<pst::Dsp, pst::kNumParams> ("Pestilence", pst::kParams, 14);
    std::printf (fails ? "%d FAILED\n" : "all checks pass\n", fails);
    return fails ? 1 : 0;
}
