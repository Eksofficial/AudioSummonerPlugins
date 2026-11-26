// Canopy's adaptor for the kit scan: g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/alternative/Canopy/Source -I tools/kit-verify plugins/alternative/Canopy/tests/kit_scan.cpp
#include <functional>
#include <limits>
#include "CanopyDsp.h"
#include "kit_scan.h"
struct Adaptor : kit::AdaptorBase
{
    using Dsp = cny::Dsp;
    static const char* name() { return "Canopy"; }
    static int numParams() { return cny::kNumParams; }
    static const sk::ParamInfo* params() { return cny::kParams; }
    static const std::vector<sk::Preset>& presets() { return cny::presets(); }
    static void feed (Dsp& d, double x, double* out) { double in[8] = { x, 0.8 * x, 0, 0 }; d.processMulti (in, 2, out); }   // stereo in, 5.1 out
    static constexpr kit::Stim stim = kit::Stim::Pink;
};
int main (int c, char** v) { return kit::scanMain<Adaptor> (c, v); }
