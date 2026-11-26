// Dwindling's adaptor for the kit scan: g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/cantrips3/Dwindling/Source -I tools/kit-verify plugins/cantrips3/Dwindling/tests/kit_scan.cpp
#include <functional>
#include <limits>
#include "DwindlingDsp.h"
#include "kit_scan.h"
struct Adaptor : kit::AdaptorBase
{
    using Dsp = bro::Dsp;
    static const char* name() { return "Dwindling"; }
    static int numParams() { return bro::kNumParams; }
    static const sk::ParamInfo* params() { return bro::kParams; }
    static const std::vector<sk::Preset>& presets() { return bro::presets(); }
    static void setup (Dsp& d) { d.setTransport (120.0, 0.0, true); }
    static void tick (Dsp& d, long i) { if (i % 96000 == 24000) d.command (bro::cmdRun); }
    static constexpr kit::Stim stim = kit::Stim::Hum;
};
int main (int c, char** v) { return kit::scanMain<Adaptor> (c, v); }
