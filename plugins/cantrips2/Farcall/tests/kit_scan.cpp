// Farcall's adaptor for the kit scan: g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/cantrips2/Farcall/Source -I tools/kit-verify plugins/cantrips2/Farcall/tests/kit_scan.cpp
// Farcall plays a sound from memory, so the adaptor loads a decaying tone pair into memory and plays it again every half second (the NaN scan shows a NaN input still reaches it).
#include <functional>
#include <limits>
#include "FarcallDsp.h"
#include "kit_scan.h"
struct Adaptor : kit::AdaptorBase
{
    using Dsp = fcl::Dsp;
    static const char* name() { return "Farcall"; }
    static int numParams() { return fcl::kNumParams; }
    static const sk::ParamInfo* params() { return fcl::kParams; }
    static const std::vector<sk::Preset>& presets() { return fcl::presets(); }
    static constexpr kit::Stim stim = kit::Stim::Tone;   // (unused by the engine)
    static constexpr int kLen = 24000;                    // half a second
    static void setup (Dsp& d)
    {
        auto& a = d.memAudio(); auto& m = d.memMeta();
        for (int i = 0; i < kLen; ++i) a[(size_t) i] = (float) (0.4 * std::exp (-i / 20000.0) * (std::sin (6.2831853 * 220.0 * i / 48000.0) + 0.4 * std::sin (6.2831853 * 1100.0 * i / 48000.0)));
        m[0] = (float) kLen; m[1] = 0.5f; m[2] = 1.0f; d.memorySwapped();
    }
    static void tick (Dsp& d, long i) { if (i % kLen == 0) d.command (fcl::cmdPlay); }
};
int main (int c, char** v) { return kit::scanMain<Adaptor> (c, v); }
