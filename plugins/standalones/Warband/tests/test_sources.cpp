// Offline test for WarbandSources.h. Build: g++ -std=c++17 test_sources.cpp -o t && ./t
#include "../Source/WarbandSources.h"
#include <cstdio>
#include <cmath>
int main()
{
    using namespace wb;
    WarbandSources s; s.prepare (48000); s.assign (12345);
    int fail = 0;
    s.setParams (0, 0, ResponseMode::Together, 0, 0);
    int n0 = 0; for (int i = 0; i < 128; i++) n0 += s.voiceOnSide (i);
    if (n0 != 0) { puts ("FAIL split0"); fail++; }
    if (s.active()) { puts ("FAIL active"); fail++; }
    s.setParams (35, 0, ResponseMode::Together, 0, 0);
    int n = 0; for (int i = 0; i < 128; i++) n += s.voiceOnSide (i);
    printf ("split35 -> %d/128\n", n);
    if (std::abs (n - 45) > 6) { puts ("FAIL share"); fail++; }
    s.assign (12345); int m = 0; for (int i = 0; i < 128; i++) m += s.voiceOnSide (i);
    if (m != n) { puts ("FAIL determinism"); fail++; }
    s.setParams (35, 6.0206, ResponseMode::Answer, 240, 100);
    for (int i = 0; i < 1000; i++) s.push (i == 0 ? 0.25 : 0.0);
    double g = s.read (999); printf ("impulse read-back %.4f (expect 0.5)\n", g);
    if (std::abs (g - 0.5) > 1e-6) { puts ("FAIL read"); fail++; }
    if (std::abs (s.responseDelay() - 240 * 48.0) > 1e-6) { puts ("FAIL delay"); fail++; }
    s.setParams (35, 0, ResponseMode::Together, 0, 100);
    for (int i = 0; i < 4800; i++) s.push (0.5 * std::sin (i * 0.1));
    printf ("duck while leader plays %.3f\n", s.duckGain());
    if (s.duckGain() > 0.2) { puts ("FAIL duck"); fail++; }
    for (int i = 0; i < 96000; i++) s.push (0.0);
    printf ("duck after release %.3f\n", s.duckGain());
    if (s.duckGain() < 0.99) { puts ("FAIL release"); fail++; }
    if (! s.leaderPaused()) { puts ("FAIL pause"); fail++; }
    printf (fail ? "FAILED %d\n" : "ALL PASS\n", fail);
    return fail;
}
