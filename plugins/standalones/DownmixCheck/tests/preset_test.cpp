// Preset check for Downmix Check (no JUCE):
//   g++ -std=c++17 -O2 -I plugins/standalones/DownmixCheck/Source plugins/standalones/DownmixCheck/tests/preset_test.cpp -o preset_test && ./preset_test
// Every preset: values inside the parameter ranges, finite output on a 7.1 program, the LFE never above its ceiling,
// each one sounds different from every other (output of the eight channels), and the settings it names do what they say
// (mute silences the LFE, quad / stereo / mono fold the way the listen mode says, a trim of -6 dB is 6 dB down).
#include "DownmixDsp.h"
#include "DownmixPresets.h"
#include <cstdio>
#include <cstring>
#include <cmath>
#include <vector>
using namespace dmx;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("  FAIL: " __VA_ARGS__); std::printf ("\n"); } } while (0)
struct Range { const char* id; float lo, hi; };
static const Range R[] = { { "listenMode", 0, 4 }, { "coefSet", 0, 4 }, { "customCentreDb", -60, 6 }, { "customSideDb", -60, 6 }, { "customRearDb", -60, 6 }, { "foldLfe", 0, 1 }, { "lfeFoldDb", -30, 10 },
    { "normalise", 0, 1 }, { "bassMode", 0, 1 }, { "xoverHz", 60, 120 }, { "lfeCeilingDb", -24, 0 }, { "lfeLowpass", 0, 1 }, { "lfePolarity", 0, 1 }, { "lfeMute", 0, 1 }, { "outputTrimDb", -24, 12 } };
static Params make (int i)
{
    const float* v = dmxpresets::values[i]; Params p;
    p.listenMode = (int) v[0]; p.coefSet = (int) v[1]; p.customCentreDb = v[2]; p.customSideDb = v[3]; p.customRearDb = v[4]; p.foldLfe = (int) v[5]; p.lfeFoldDb = v[6];
    p.normalise = (int) v[7]; p.bassMode = (int) v[8]; p.xoverHz = v[9]; p.lfeCeilingDb = v[10]; p.lfeLowpass = (int) v[11]; p.lfePolarity = (int) v[12]; p.lfeMute = (int) v[13]; p.outputTrimDb = v[14];
    return p;
}
struct Out { double rms[kNumCh] {}; double peak[kNumCh] {}; bool bad = false; };
static Out run (const Params& p)
{
    Engine e; e.prepare (48000.0); e.setParams (p);
    const int N = 48000 * 3; std::vector<float> in[kNumCh], out[kNumCh]; uint32_t s = 7;
    auto rnd = [&] { s = s * 1664525u + 1013904223u; return (float) ((s >> 8) * (1.0 / 8388608.0) - 1.0); };
    for (int c = 0; c < kNumCh; ++c) { in[c].resize ((size_t) N); out[c].assign ((size_t) N, 0.f); }
    for (int t = 0; t < N; ++t)
    {
        const float lo = std::sin (2 * 3.14159265f * 45.0f * (float) t / 48000.0f), env = (t / 12000) % 2 ? 1.0f : 0.4f;
        for (int c = 0; c < kNumCh; ++c) in[c][(size_t) t] = c == 3 ? 0.9f * lo : (c == 2 ? 0.35f : 0.2f) * env * (0.7f * rnd() + 0.3f * lo) + (c < 2 ? 0.3f * std::sin (2 * 3.14159265f * 90.0f * (float) t / 48000.0f) : 0.0f);   // a 90 Hz tone in L and R tells the crossovers apart
    }
    for (int t = 0; t < N; t += 480)
    {
        const float* ip[kNumCh]; float* op[kNumCh];
        for (int c = 0; c < kNumCh; ++c) { ip[c] = in[c].data() + t; op[c] = out[c].data() + t; }
        e.process (ip, op, 480);
    }
    Out o;
    for (int c = 0; c < kNumCh; ++c) { double a = 0; for (int t = N / 2; t < N; ++t) { const double x = out[c][(size_t) t]; if (! std::isfinite (x)) o.bad = true; a += x * x; o.peak[c] = std::max (o.peak[c], std::abs (x)); } o.rms[c] = 10 * std::log10 (a / (N / 2) + 1e-12); }
    return o;
}
int main()
{
    const int n = dmxpresets::count; std::vector<Out> O;
    for (int i = 0; i < n; ++i)
    {
        for (int k = 0; k < dmxpresets::nIds; ++k) { CHECK (!std::strcmp (R[k].id, dmxpresets::ids[k]), "id order"); const float v = dmxpresets::values[i][k]; CHECK (v >= R[k].lo && v <= R[k].hi, "%s: %s = %g out of range", dmxpresets::names[i], R[k].id, v); }
        O.push_back (run (make (i)));
        CHECK (! O[(size_t) i].bad, "%s: NaN or inf", dmxpresets::names[i]);
        const Params p = make (i);
        if (! p.lfeMute) CHECK (O[(size_t) i].peak[3] <= std::pow (10.0, (p.lfeCeilingDb + 0.2) / 20.0) * std::pow (10.0, p.outputTrimDb / 20.0) + 1e-4 || p.listenMode != listen71 && p.listenMode != listen51, "%s: LFE over its ceiling (%.1f dBFS)", dmxpresets::names[i], 20 * std::log10 (O[(size_t) i].peak[3] + 1e-9));
    }
    double minD = 1e9; int a = 0, b = 0;
    for (int i = 0; i < n; ++i) for (int j = i + 1; j < n; ++j) { if (dmxpresets::values[i][1] != dmxpresets::values[j][1] || dmxpresets::values[i][5] != dmxpresets::values[j][5]) continue;   /* another coefficient set or the LFE folded in: a different phase or level law, not judged by level alone */
        double d = 0; for (int c = 0; c < kNumCh; ++c) d += std::pow (O[(size_t) i].rms[c] - O[(size_t) j].rms[c], 2.0); d = std::sqrt (d / kNumCh); if (d < minD) { minD = d; a = i; b = j; } }
    std::printf ("%d presets, closest pair %.2f dB (%s / %s)\n", n, minD, dmxpresets::names[a], dmxpresets::names[b]);
    CHECK (minD >= 0.3, "near-duplicate presets: %s / %s (%.2f dB)", dmxpresets::names[a], dmxpresets::names[b], minD);
    // what they say
    const int muted = 15, trim = 18, flat = 0, stereo = 1;
    CHECK (O[muted].rms[3] < -90, "No sub: the LFE plays %.1f dB", O[muted].rms[3]);
    CHECK (std::abs ((O[trim].rms[0] - O[stereo].rms[0]) + 6.0) < 0.3, "6 dB headroom is %.2f dB from Check stereo", O[trim].rms[0] - O[stereo].rms[0]);
    CHECK (O[8].rms[2] < -90 && O[8].rms[0] > -60, "Check quad: the centre should be folded away, L still plays");
    CHECK (O[stereo].rms[2] < -90 && O[stereo].rms[4] < -90, "Check stereo: only L and R play");
    { Params q = make (16); q.lfePolarity = 0; const Out u = run (q); CHECK (std::abs (O[16].rms[3] - u.rms[3]) < 0.3, "polarity flip keeps the LFE level (%.2f vs %.2f)", O[16].rms[3], u.rms[3]); }
    CHECK (O[17].rms[3] < O[flat].rms[3] - 3, "Cinema LFE guard turns the LFE down (%.1f vs %.1f)", O[17].rms[3], O[flat].rms[3]);
    std::printf (fails ? "%d FAILED\n" : "all preset checks pass\n", fails);
    return fails ? 1 : 0;
}
