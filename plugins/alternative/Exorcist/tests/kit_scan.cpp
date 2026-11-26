// Exorcist's adaptor for the kit scan: g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/alternative/Exorcist/Source -I tools/kit-verify plugins/alternative/Exorcist/tests/kit_scan.cpp
#include <functional>
#include <limits>
#include "ExorcistDsp.h"
#include "kit_scan.h"
struct Adaptor : kit::AdaptorBase
{
    using Dsp = exo::Dsp;
    static const char* name() { return "Exorcist"; }
    static int numParams() { return exo::kNumParams; }
    static const sk::ParamInfo* params() { return exo::kParams; }
    static const std::vector<sk::Preset>& presets() { return exo::presets(); }
    static constexpr kit::Stim stim = kit::Stim::Hum;
};
int main (int c, char** v) { return kit::scanMain<Adaptor> (c, v); }
