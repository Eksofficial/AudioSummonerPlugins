// Masquerade's adaptor for the kit scan: g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/alternative/Masquerade/Source -I tools/kit-verify plugins/alternative/Masquerade/tests/kit_scan.cpp
#include <functional>
#include <limits>
#include "MasqueradeDsp.h"
#include "kit_scan.h"
struct Adaptor : kit::AdaptorBase
{
    using Dsp = mum::Dsp;
    static const char* name() { return "Masquerade"; }
    static int numParams() { return mum::kNumParams; }
    static const sk::ParamInfo* params() { return mum::kParams; }
    static const std::vector<sk::Preset>& presets() { return mum::presets(); }
    static constexpr kit::Stim stim = kit::Stim::Hum;
};
int main (int c, char** v) { return kit::scanMain<Adaptor> (c, v); }
