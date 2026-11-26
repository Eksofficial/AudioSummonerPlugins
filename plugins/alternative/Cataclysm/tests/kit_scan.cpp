// Cataclysm's adaptor for the kit scan: g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/alternative/Cataclysm/Source -I tools/kit-verify plugins/alternative/Cataclysm/tests/kit_scan.cpp
#include <functional>
#include <limits>
#include "CataclysmDsp.h"
#include "kit_scan.h"
struct Adaptor : kit::AdaptorBase
{
    using Dsp = cat::Dsp;
    static const char* name() { return "Cataclysm"; }
    static int numParams() { return cat::kNumParams; }
    static const sk::ParamInfo* params() { return cat::kParams; }
    static const std::vector<sk::Preset>& presets() { return cat::presets(); }
    static constexpr kit::Stim stim = kit::Stim::Hum;
};
int main (int c, char** v) { return kit::scanMain<Adaptor> (c, v); }
