// Surround test for the 2.x engine of Cataclysm (plain C++, no JUCE): sk::PairMulti on the engine, see Common/tests/SkPairMultiCheck.h.
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Cataclysm/Source plugins/alternative/Cataclysm/tests/t_multi.cpp -o t_multi && ./t_multi
#include "CataclysmClassicDsp.h"
#include "../../../../Common/tests/SkPairMultiCheck.h"

int main()
{
    using namespace cat2;
    std::vector<std::vector<float>> sets;
    std::vector<float> d ((size_t) kNumParams);
    for (int i = 0; i < kNumParams; ++i) d[(size_t) i] = kParams[i].def;
    sets.push_back (d);
    const auto& pr = presets();
    const int step = pr.size() > 6 ? (int) pr.size() / 6 : 1;
    for (size_t i = 0; i < pr.size(); i += (size_t) step) sets.push_back (sk::presetValues (pr[i], kParams, kNumParams));
    return sk::pmcheck::run<Dsp, false> ("Cataclysm", sets);
}
