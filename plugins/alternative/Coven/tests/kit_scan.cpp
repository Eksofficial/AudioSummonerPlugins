// Coven's adaptor for the kit scan: g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/alternative/Coven/Source -I tools/kit-verify plugins/alternative/Coven/tests/kit_scan.cpp
#include <functional>
#include <limits>
#include "CovenDsp.h"
#include "kit_scan.h"
struct Adaptor : kit::AdaptorBase
{
    using Dsp = cov::Dsp;
    static const char* name() { return "Coven"; }
    static int numParams() { return cov::kNumParams; }
    static const sk::ParamInfo* params() { return cov::kParams; }
    static const std::vector<sk::Preset>& presets() { return cov::presets(); }
    static constexpr int maxThreads = 1;   // Coven's engine keeps its state in a static (st()): threaded renders would not match single-threaded ones
    static constexpr kit::Stim stim = kit::Stim::Hum;
};
int main (int c, char** v) { return kit::scanMain<Adaptor> (c, v); }
