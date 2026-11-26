// Beastiary's adaptor for the kit scan: g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/batch1/Beastiary/Source -I tools/kit-verify plugins/batch1/Beastiary/tests/kit_scan.cpp
#include <functional>
#include <limits>
#include "BeastiaryDsp.h"
#include "kit_scan.h"
struct Adaptor : kit::AdaptorBase
{
    using Dsp = bst::Dsp;
    static const char* name() { return "Beastiary"; }
    static int numParams() { return bst::kNumParams; }
    static const sk::ParamInfo* params() { return bst::kParams; }
    static const std::vector<sk::Preset>& presets() { return bst::presets(); }
    static constexpr kit::Stim stim = kit::Stim::Hum;   // a steady vowel (Voice has a gap at the click)
};
int main (int c, char** v) { return kit::scanMain<Adaptor> (c, v); }
