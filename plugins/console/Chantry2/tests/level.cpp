// Measures kHold (ChantryDsp.h): how much each effect changes the loudness of five kinds of synthetic sound at Amount 25, 50, 75 and 100.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Chantry2/Source plugins/console/Chantry2/tests/level.cpp -o level && ./level [hold]
//   ./level       the table to paste (the hold is off)          ./level hold   what is left with the hold on
#include "ChantryDsp.h"
#include "TestSounds.h"
#include <cstdio>
#include <memory>
#include <thread>
using namespace chy;
int main (int argc, char**)
{
    const bool hold = argc > 1; const double sr = 48000.0; const auto snd = tst::sounds (sr);
    static double res[kNumFx][4][5]; std::vector<std::thread> th;
    for (int t = 0; t < 4; ++t) th.emplace_back ([&, t] { for (int j = t; j < kNumFx * 4; j += 4)
    {
        const int f = j / 4, q = j % 4;
        for (int m = 0; m < 5; ++m)
        {
            auto d = std::make_unique<Dsp>(); d->holdOn = hold; d->prepare (sr); float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = params()[i].def;
            v[pPlace0] = (float) (f + 1); for (int k = 1; k < 4; ++k) v[pPlace0 + k] = 0.0f; v[fxParam (f, oAmount)] = 25.0f * (q + 1); v[pCeiling] = 0.0f; v[pOutput] = -12.0f;
            d->setParams (v); d->reset(); double o[8]; tst::Loud a, b; a.prepare (sr); b.prepare (sr);
            for (size_t i = 0; i < snd[m].size() / 2; ++i) { if (i % 512 == 0) d->setTransport (120.0, i / sr * 2.0, true); d->process (snd[m][2 * i], snd[m][2 * i + 1], o); a.add (snd[m][2 * i], snd[m][2 * i + 1]); b.add (o[0], o[1]); }
            res[f][q][m] = b.db() - a.db() + 12.0;
        }
    } });
    for (auto& t : th) t.join();
    double worst = 0.0;
    for (int f = 0; f < kNumFx; ++f)
    {
        std::printf ("            { "); double sp = 0.0;
        for (int q = 0; q < 4; ++q) { double s = 0.0, lo = 99, hi = -99; for (double x : res[f][q]) { s += x / 5.0; lo = std::min (lo, x); hi = std::max (hi, x); } sp = std::max (sp, hi - lo); worst = std::max (worst, std::abs (s)); std::printf ("%.1f%s", hold ? s : -s, q < 3 ? ", " : " },"); }
        std::printf ("   // %s, spread %.1f dB:", kFxNames[f], sp); for (double x : res[f][3]) std::printf (" %+.1f", x); std::printf ("\n");
    }
    std::printf ("worst mean %.1f dB\n", worst); return hold && worst > 1.0;
}
