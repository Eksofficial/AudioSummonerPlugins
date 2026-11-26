// Siegecraft's adaptor for the kit scan: g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/batch1/Siegecraft/Source -I tools/kit-verify plugins/batch1/Siegecraft/tests/kit_scan.cpp
#include <functional>
#include <limits>
#include "SiegecraftDsp.h"
#include "kit_scan.h"
struct Adaptor : kit::AdaptorBase
{
    using Dsp = sgc::Dsp;
    static const char* name() { return "Siegecraft"; }
    static int numParams() { return sgc::kNumParams; }
    static const sk::ParamInfo* params() { return sgc::kParams; }
    static const std::vector<sk::Preset>& presets() { return sgc::presets(); }
    // loads a synthetic sound bank (as the plugin's own test does) and starts the host transport
    static void setup (Dsp& d)
    {
        using namespace sgc;
        auto& a = d.memAudio(); auto& m = d.memMeta(); const int cap = d.memSlotCap(); sk::Rng r; r.seed (1234u);
        static const double lenS[kBanks] = { 0.5, 0.9, 0.3, 0.2, 1.6, 0.7, 2.0, 2.5 }; static const double tone[kBanks] = { 1800, 3200, 400, 120, 70, 90, 140, 250 };
        for (int bk = 0; bk < kBanks; ++bk)
            for (int k = 0; k < kBankCount[bk]; ++k)
            {
                const int s = kBankFirst[bk] + k; const int len = std::min (cap - 1, (int) ((lenS[bk] * (0.7 + 0.3 * k)) * 48000.0)); float pk = 0;
                for (int i = 0; i < len; ++i)
                {
                    const double t = i / 48000.0, f = tone[bk] * (1.0 + 0.3 * k);
                    const double env = bk >= 6 ? std::min (1.0, t / 0.08) * std::min (1.0, (len - i) / (0.1 * 48000.0)) : std::exp (-t / (lenS[bk] * 0.25));
                    const double x = (0.6 * r.bip() + std::sin (6.2831853 * f * t)) * env;
                    a[(size_t) s * (size_t) cap + (size_t) i] = (float) x; pk = std::max (pk, (float) std::abs (x));
                }
                m[(size_t) (s * 3)] = (float) len; m[(size_t) (s * 3 + 1)] = pk; m[(size_t) (s * 3 + 2)] = 1.0f;
            }
        d.setTransport (120.0, 0.0, true);
    }
    static constexpr kit::Stim stim = kit::Stim::Hum;
};
int main (int c, char** v) { return kit::scanMain<Adaptor> (c, v); }
