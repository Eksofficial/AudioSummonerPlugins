// Liturgy's adaptor for the kit scan: g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/batch4/Liturgy/Source -I tools/kit-verify plugins/batch4/Liturgy/tests/kit_scan.cpp
#include <functional>
#include <limits>
#include "LiturgyDsp.h"
#include "kit_scan.h"
struct Adaptor : kit::AdaptorBase
{
    using Dsp = ltg::Dsp;
    static const char* name() { return "Liturgy"; }
    static int numParams() { return ltg::kNumParams; }
    static const sk::ParamInfo* params() { return ltg::kParams; }
    static const std::vector<sk::Preset>& presets() { return ltg::presets(); }
    static constexpr kit::Stim stim = kit::Stim::Hum;
};
int main (int c, char** v) { return kit::scanMain<Adaptor> (c, v); }
