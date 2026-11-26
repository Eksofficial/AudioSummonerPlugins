// Gauntlet's adaptor for the kit scan: g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/batch2/Gauntlet/Source -I tools/kit-verify plugins/batch2/Gauntlet/tests/kit_scan.cpp
#include <functional>
#include <limits>
#include "GauntletDsp.h"
#include "kit_scan.h"
struct Adaptor : kit::AdaptorBase
{
    using Dsp = gnt::Dsp;
    static const char* name() { return "Gauntlet"; }
    static int numParams() { return gnt::kNumParams; }
    static const sk::ParamInfo* params() { return gnt::kParams; }
    static const std::vector<sk::Preset>& presets() { return gnt::presets(); }
    static constexpr kit::Stim stim = kit::Stim::Hum;
};
int main (int c, char** v) { return kit::scanMain<Adaptor> (c, v); }
