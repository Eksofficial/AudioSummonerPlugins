// Portal's adaptor for the kit scan: g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/batch2/Portal/Source -I tools/kit-verify plugins/batch2/Portal/tests/kit_scan.cpp
#include <functional>
#include <limits>
#include "PortalDsp.h"
#include "kit_scan.h"
struct Adaptor : kit::AdaptorBase
{
    using Dsp = prt::Dsp;
    static const char* name() { return "Portal"; }
    static int numParams() { return prt::kNumParams; }
    static const sk::ParamInfo* params() { return prt::kParams; }
    static const std::vector<sk::Preset>& presets() { return prt::presets(); }
    static constexpr kit::Stim stim = kit::Stim::Hum;
};
int main (int c, char** v) { return kit::scanMain<Adaptor> (c, v); }
