// Castbound's adaptor for the kit scan: g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/batch2/Castbound/Source -I tools/kit-verify plugins/batch2/Castbound/tests/kit_scan.cpp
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
    static void tick (Dsp& d, long i) { if (i % 48000 == 24000) d.command (cbd::cmdCast); }   // a cast every second
    static constexpr kit::Stim stim = kit::Stim::Hum;
};
int main (int c, char** v) { return kit::scanMain<Adaptor> (c, v); }
