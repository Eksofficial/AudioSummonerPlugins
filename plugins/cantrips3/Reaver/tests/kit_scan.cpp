// Reaver's adaptor for the kit scan: g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/cantrips3/Reaver/Source -I tools/kit-verify plugins/cantrips3/Reaver/tests/kit_scan.cpp
#include <functional>
#include <limits>
#include "ReaverDsp.h"
#include "kit_scan.h"
struct Adaptor : kit::AdaptorBase
{
    using Dsp = rvr::Dsp;
    static const char* name() { return "Reaver"; }
    static int numParams() { return rvr::kNumParams; }
    static const sk::ParamInfo* params() { return rvr::kParams; }
    static const std::vector<sk::Preset>& presets() { return rvr::presets(); }
    static void tick (Dsp& d, long i) { if (i % 48000 == 38400) d.command (rvr::cmdFire); }   // a swing every second, 0.1 s before the 0.9 s change
    static constexpr kit::Stim stim = kit::Stim::Hum;
};
int main (int c, char** v) { return kit::scanMain<Adaptor> (c, v); }
