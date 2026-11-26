// Herald's adaptor for the kit scan: g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/alternative/Herald/Source -I tools/kit-verify plugins/alternative/Herald/tests/kit_scan.cpp
#include <functional>
#include <limits>
#include "HeraldDsp.h"
#include "kit_scan.h"
struct Adaptor : kit::AdaptorBase
{
    using Dsp = hrl::Dsp;
    static const char* name() { return "Herald"; }
    static int numParams() { return hrl::kNumParams; }
    static const sk::ParamInfo* params() { return hrl::kParams; }
    static const std::vector<sk::Preset>& presets() { return hrl::presets(); }
    static constexpr kit::Stim stim = kit::Stim::Hum;
};
int main (int c, char** v) { return kit::scanMain<Adaptor> (c, v); }
