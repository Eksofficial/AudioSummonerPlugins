// Castbound's adaptor for the kit scan: g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/batch2/Castbound/Source -I tools/kit-verify plugins/batch2/Castbound/tests/kit_scan.cpp
#include <cstdlib>
#include <functional>
#include <limits>
#include "CastboundDsp.h"
#include "kit_scan.h"
struct Adaptor : kit::AdaptorBase
{
    using Dsp = cbd::Dsp;
    static const char* name() { return "Castbound"; }
    static int numParams() { return cbd::kNumParams; }
    static const sk::ParamInfo* params() { return cbd::kParams; }
    static const std::vector<sk::Preset>& presets() { return cbd::presets(); }
    // CBD_VARIANT=flight|impact: start a cast at once with no charge, and a long flight (flight) or a short one (impact), so the 0.9 s jump lands while that
    // stage plays (the default scan casts at 0.5 s and 1.5 s, and the jump lands in the charge)
    static const char* variant() { const char* v = std::getenv ("CBD_VARIANT"); return v ? v : ""; }
    static void tune (std::vector<float>& p)
    {
        if (variant()[0] == 0) return;
        p[(size_t) cbd::pCharge] = 0.0f; p[(size_t) cbd::pFlightTime] = variant()[0] == 'f' ? 2.0f : 0.3f; p[(size_t) cbd::pAuraTime] = 3.0f;
    }
    static void tick (Dsp& d, long i)
    {
        if (variant()[0] != 0) { if (i == 0) d.command (cbd::cmdCast); }
        else if (i % 48000 == 24000) d.command (cbd::cmdCast);   // a cast every second
    }
    static constexpr kit::Stim stim = kit::Stim::Hum;
};
int main (int c, char** v) { return kit::scanMain<Adaptor> (c, v); }
