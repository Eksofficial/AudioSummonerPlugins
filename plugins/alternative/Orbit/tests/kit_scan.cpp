// Orbit's adaptor for the kit scan: g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/alternative/Orbit/Source -I tools/kit-verify plugins/alternative/Orbit/tests/kit_scan.cpp
#include <functional>
#include <limits>
#include "OrbitDsp.h"
#include "kit_scan.h"
struct Adaptor : kit::AdaptorBase
{
    using Dsp = orb::Dsp;
    static const char* name() { return "Orbit"; }
    static int numParams() { return orb::kNumParams; }
    static const sk::ParamInfo* params() { return orb::kParams; }
    static const std::vector<sk::Preset>& presets() { return orb::presets(); }
    static void feed (Dsp& d, double x, double* out) { double in[8] = { x, 0.8 * x, 0.5 * x, 0.1 * x, 0.6 * x, 0.4 * x, 0, 0 }; d.processMulti (in, 6, out); }   // a 5.1 track in
    static constexpr kit::Stim stim = kit::Stim::Pink;
};
int main (int c, char** v) { return kit::scanMain<Adaptor> (c, v); }
