// Shellshock's adaptor for the kit scan: g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/cantrips3/Shellshock/Source -I tools/kit-verify plugins/cantrips3/Shellshock/tests/kit_scan.cpp
#include <functional>
#include <limits>
#include "ShellshockDsp.h"
#include "kit_scan.h"
struct Adaptor : kit::AdaptorBase
{
    using Dsp = shk::Dsp;
    static const char* name() { return "Shellshock"; }
    static int numParams() { return shk::kNumParams; }
    static const sk::ParamInfo* params() { return shk::kParams; }
    static const std::vector<sk::Preset>& presets() { return shk::presets(); }
    static void setup (Dsp& d) { d.setTransport (120.0, 0.0, true); }
    static void tick (Dsp& d, long i) { if (i % 48000 == 24000) d.command (shk::cmdTrigger); }   // a blow every second
    static constexpr kit::Stim stim = kit::Stim::Hum;
};
int main (int c, char** v) { return kit::scanMain<Adaptor> (c, v); }
