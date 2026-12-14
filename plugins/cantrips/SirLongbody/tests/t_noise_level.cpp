// Sir Longbody: level of steady noise after the stretch, by band and Smear (should stay within about 1 dB of the source)
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips/SirLongbody/Source plugins/cantrips/SirLongbody/tests/t_noise_level.cpp -lpthread
#include <sstream>
#include <map>
#include <mutex>
#include "SirLongbodyDsp.h"
#include <cstdio>
using namespace slb;
int main()
{
    std::atomic<bool> cancel { false };
    const double sr = 48000.0; unsigned tok = 5000;
    struct K { const char* name; double lpC; double hpC; };
    for (K k : { K { "white", 1.0, 0.0 }, K { "low (<380 Hz)", 0.05, 0.0 }, K { "mid (1-4 kHz)", 0.4, 0.12 }, K { "high (>4 kHz)", 1.0, 0.5 } })
        for (float st : { 1.01f, 2.0f, 4.0f, 8.0f })
            for (float smear : { 0.0f, 85.0f })
            {
                const int n = (int) (3 * sr);
                std::vector<float> L (n), R (n);
                sk::Rng r; r.seed (3); double lp = 0, lp2 = 0;
                for (int i = 0; i < n; ++i) { const double x = r.bip(); lp += k.lpC * (x - lp); lp2 += k.hpC * (lp - lp2); L[i] = R[i] = (float) (0.5 * (lp - lp2)); }
                std::vector<float> a = L, m { (float) sr, 2, (float) n, 1, 1, (float) n, 1, 1 }; a.insert (a.end(), R.begin(), R.end());
                std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
                v[pStretch] = st; v[pSmear] = smear; v[pCeiling] = 0; v[pVoice] = 1;
                auto o = renderMemory (a, m, v, 7u, ++tok, sr, cancel);
                auto rms = [] (const std::vector<float>& x, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b; ++i) s += (double) x[i] * x[i]; return 10 * std::log10 (s / (b - a) + 1e-30); };
                const double in = rms (L, n / 4, 3 * n / 4), out = rms (o->L, o->L.size() / 4, 3 * o->L.size() / 4);
                std::printf ("%-14s stretch %4.2f smear %3.0f: %+5.1f dB\n", k.name, st, smear, out - in);
            }
}
