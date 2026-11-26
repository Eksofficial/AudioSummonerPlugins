// Slumber's adaptor for the kit scan: g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/alternative/Slumber/Source -I tools/kit-verify plugins/alternative/Slumber/tests/kit_scan.cpp
#include <functional>
#include <limits>
#include "SlumberDsp.h"
#include "kit_scan.h"
struct Adaptor : kit::AdaptorBase
{
    using Dsp = slm::Dsp;
    static const char* name() { return "Slumber"; }
    static int numParams() { return slm::kNumParams; }
    static const sk::ParamInfo* params() { return slm::kParams; }
    static const std::vector<sk::Preset>& presets() { return slm::presets(); }
    static constexpr kit::Stim stim = kit::Stim::Pink;
};
int main (int c, char** v) { return kit::scanMain<Adaptor> (c, v); }
