// Surround test for Conflux (plain C++, no JUCE): sk::PairMulti on the engine, see Common/tests/SkPairMultiCheck.h.
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Conflux/Source plugins/alternative/Conflux/tests/t_multi.cpp -o t_multi && ./t_multi
#include "ConfluxDsp.h"
#include "../../../../Common/tests/SkPairMultiCheck.h"

int main()
{
    using namespace cfx;
    std::vector<std::vector<float>> sets;
    std::vector<float> d ((size_t) kNumParams);
    for (int i = 0; i < kNumParams; ++i) d[(size_t) i] = kParams[i].def;
    sets.push_back (d);
    const auto& pr = presets();
    const int step = pr.size() > 6 ? (int) pr.size() / 6 : 1;
    for (size_t i = 0; i < pr.size(); i += (size_t) step) sets.push_back (sk::presetValues (pr[i], kParams, kNumParams));
    return sk::pmcheck::run<Dsp, false> ("Conflux", sets);
}
