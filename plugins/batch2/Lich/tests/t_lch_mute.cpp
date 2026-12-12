// 3.4.0: a module's power button mutes what Tier / Size add to it too (Tier Mute)
#include <cstdio>
#include <cmath>
#include <vector>
#include <sstream>
#include <string>
#include <algorithm>
#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <random>
#include <map>
#include <mutex>
#include <thread>
#include <fstream>
#include <iostream>
#include <deque>
#include <cstring>
#define private public  // (test only: read the engine targets)
#include "LichDsp.h"
#undef private
using namespace lch;
static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what); if (! ok) ++fails; }
int main()
{
    std::vector<float> p (kNumParams);
    for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
    p[pTier] = 2; p[pSize] = 3;   // Boss, Colossal
    Dsp d; d.prepare (48000); d.setOutput (sk::OutMode::stereo, 0);
    d.setParams (p.data());
    check (d.tSub > 0.5 && d.tDbl > 0.3 && d.tHarm > 0.2 && d.tGrowl > 0.1 && d.second >= 0, "Boss Colossal adds Sub, Doubles, Harmony, Growl and a lower voice");
    p[pMacroMute] = 31; d.setParams (p.data());
    check (d.tSub == 0 && d.tDbl == 0 && d.tHarm == 0 && d.tGrowl == 0 && d.second < 0, "all five muted: none of them play");
    p[pMacroMute] = 1 << Dsp::kMuteSub; p[pSub] = 30; d.setParams (p.data());
    check (std::abs (d.tSub - 0.30) < 1e-9 && d.tDbl > 0.3, "Sub muted keeps its own knob; Doubles still plays");
    p[pMacroMute] = 0; p[pSub] = 0; d.setParams (p.data());
    check (d.tSub > 0.5, "mute lifted: back as before");
    // the processing runs with them muted
    p[pMacroMute] = 31; d.setParams (p.data());
    double e = 0, peak = 0;
    for (int i = 0; i < 48000; ++i)
    {
        const double x = 0.3 * std::sin (2 * M_PI * 140.0 * i / 48000.0) * (i % 9600 < 6000 ? 1 : 0);
        double o[8] {}; d.process (x, x, o);
        e += o[0] * o[0]; peak = std::max (peak, std::abs (o[0]));
        if (! std::isfinite (o[0])) { check (false, "finite"); return 1; }
    }
    check (e > 0 && peak <= 0.95, "muted Boss still plays the voice, no overs");
    std::printf ("%d failed\n", fails);
    return fails;
}
