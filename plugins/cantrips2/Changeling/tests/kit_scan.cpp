// Changeling's adaptor for the kit scan: g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/cantrips2/Changeling/Source -I tools/kit-verify plugins/cantrips2/Changeling/tests/kit_scan.cpp
#include <functional>
#include <limits>
#include "ChangelingDsp.h"
#include "kit_scan.h"
struct Adaptor : kit::AdaptorBase
{
    using Dsp = chn::Dsp;
    static const char* name() { return "Changeling"; }
    static int numParams() { return chn::kNumParams; }
    static const sk::ParamInfo* params() { return chn::kParams; }
    static const std::vector<sk::Preset>& presets() { return chn::presets(); }
    static constexpr kit::Stim stim = kit::Stim::Hum;
};
int main (int c, char** v) { return kit::scanMain<Adaptor> (c, v); }
