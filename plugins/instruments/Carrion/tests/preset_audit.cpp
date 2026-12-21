// Carrion preset audit (plain C++): Carrion's presets are master-section presets, so each one is rendered over the sixteen
// factory pads (stereo, 48 kHz, velocity 100, note held 2.5 s, 6 s each). Prints per preset: mean and worst loudness
// (K-weighted momentary max, LUFS), worst true peak (dBTP), the low-end (< 120 Hz) share, silent pads, and the closest
// preset pairs. Synthetic measurement only, nothing is heard.
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Carrion/Source plugins/instruments/Carrion/tests/preset_audit.cpp -o preset_audit && ./preset_audit
#include "CarrionDsp.h"
#include <cstdio>
#include <cstring>
#include <xmmintrin.h>
using namespace crn;

struct KW { double b0, b1, b2, a1, a2, z1 = 0, z2 = 0; double run (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; } };
static void kweights (double fs, KW& s, KW& h)
{
    { const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196, K = std::tan (kPi * f0 / fs);
      const double Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416), a0 = 1 + K / Q + K * K;
      s.b0 = (Vh + Vb * K / Q + K * K) / a0; s.b1 = 2 * (K * K - Vh) / a0; s.b2 = (Vh - Vb * K / Q + K * K) / a0; s.a1 = 2 * (K * K - 1) / a0; s.a2 = (1 - K / Q + K * K) / a0; }
    { const double f0 = 38.13547087602444, Q = 0.5003270373238773, K = std::tan (kPi * f0 / fs), a0 = 1 + K / Q + K * K;
      h.b0 = 1; h.b1 = -2; h.b2 = 1; h.a1 = 2 * (K * K - 1) / a0; h.a2 = (1 - K / Q + K * K) / a0; }
}
static double truePeak (const std::vector<float>& x)   // x: one channel; 8x, 48-tap windowed sinc, only near loud samples
{
    static std::vector<double> h; const int R = 8, H = 24;
    if (h.empty()) { h.resize ((size_t) R * 2 * H); for (int p = 0; p < R; ++p) for (int k = -H + 1; k <= H; ++k)
    { const double t = k - (double) p / R, s = std::abs (t) < 1e-12 ? 1.0 : std::sin (kPi * t) / (kPi * t), w = 0.5 + 0.5 * std::cos (kPi * t / (H + 1)); h[(size_t) p * 2 * H + (size_t) (k + H - 1)] = s * w; } }
    const long n = (long) x.size(); double pk = 0, mx = 0; for (float v : x) mx = std::max (mx, (double) std::abs (v));
    for (long i = 0; i < n; ++i)
    {
        pk = std::max (pk, (double) std::abs (x[i]));
        if (std::abs (x[i]) < 0.8 * mx || mx < 0.3) continue;
        for (int p = 1; p < R; ++p) { double s = 0; for (int k = -H + 1; k <= H; ++k) { const long j = i + k; if (j >= 0 && j < n) s += h[(size_t) p * 2 * H + (size_t) (k + H - 1)] * x[j]; } pk = std::max (pk, std::abs (s)); }
    }
    return pk;
}

struct PadRes { double lufs, tp, low, rms; };
static PadRes renderPad (Dsp& d, const float* params, int pad, double sr)
{
    d.prepare (sr); d.regenerate (4321); d.setOutput (sk::OutMode::stereo, 0.5); d.reset();
    d.setParams (params);
    const long n = (long) (6.0 * sr); std::vector<float> L (n), R (n); std::vector<double> e (n); double o[kMaxCh];
    KW s[2], h[2]; for (int c = 0; c < 2; ++c) kweights (sr, s[c], h[c]);
    double lp = 0, lowE = 0, totE = 0; const double k = 1.0 - std::exp (-2 * kPi * 120.0 / sr);
    for (long i = 0; i < n; ++i)
    {
        if (i == 0) d.midiEvent (1, 1, 36 + pad, 100);
        if (i == (long) (2.5 * sr)) d.midiEvent (2, 1, 36 + pad, 0);
        d.process (0, 0, o); L[i] = (float) o[0]; R[i] = (float) o[1];
        double ee = 0; for (int c = 0; c < 2; ++c) { const double y = h[c].run (s[c].run (o[c])); ee += y * y; } e[i] = ee;
        const double m = 0.5 * (o[0] + o[1]); lp += (m - lp) * k; lowE += lp * lp; totE += m * m;
    }
    std::vector<double> cs (n + 1, 0.0); for (long i = 0; i < n; ++i) cs[i + 1] = cs[i] + e[i];
    const long blk = (long) (0.4 * sr), hop = (long) (0.01 * sr); double best = 0;
    for (long st = 0; st + blk <= n; st += hop) best = std::max (best, (cs[st + blk] - cs[st]) / blk);
    PadRes r; r.lufs = -0.691 + 10 * std::log10 (best + 1e-30);
    r.tp = std::max (truePeak (L), truePeak (R)); r.low = lowE / (totE + 1e-30); r.rms = std::sqrt (totE / n);
    return r;
}

int main()
{
    _mm_setcsr (_mm_getcsr() | 0x8040);
    const auto& P = presets(); const int N = (int) P.size();
    auto d = std::make_unique<Dsp>();
    std::vector<std::vector<PadRes>> R (N);
    std::printf ("%-18s %8s %8s %8s %9s %8s %7s\n", "preset", "meanLUFS", "minLUFS", "maxLUFS", "worstdBTP", "low<120", "silent");
    for (int i = 0; i < N; ++i)
    {
        const auto v = sk::presetValues (P[i], kParams, kNumParams);
        double sum = 0, mn = 1e9, mx = -1e9, tp = 0, low = 0; int silent = 0;
        for (int pad = 0; pad < kPads; ++pad)
        {
            const PadRes r = renderPad (*d, v.data(), pad, 48000.0); R[i].push_back (r);
            sum += r.lufs; mn = std::min (mn, r.lufs); mx = std::max (mx, r.lufs); tp = std::max (tp, r.tp); low += r.low; if (r.rms < 1e-4) ++silent;
        }
        std::printf ("%-18s %8.1f %8.1f %8.1f %9.2f %8.2f %7d\n", P[i].name, sum / kPads, mn, mx, 20 * std::log10 (tp + 1e-12), low / kPads, silent);
        std::fflush (stdout);
    }
    std::printf ("loudness per pad (LUFS momentary max; rows presets, columns pads 0 to 15):\n");
    for (int i = 0; i < N; ++i) { std::printf ("  %-16s", P[i].name); for (int pad = 0; pad < kPads; ++pad) std::printf ("%6.1f", R[i][pad].lufs); std::printf ("\n"); }
    std::printf ("closest pairs (rms difference of per-pad loudness and low share, dB):\n");
    struct Pr { double d; int a, b; }; std::vector<Pr> prs;
    for (int a = 0; a < N; ++a) for (int b = a + 1; b < N; ++b)
    { double s = 0; for (int p = 0; p < kPads; ++p) { const double dl = R[a][p].lufs - R[b][p].lufs, dw = 10 * std::log10 ((R[a][p].low + 1e-6) / (R[b][p].low + 1e-6)); s += dl * dl + dw * dw; } prs.push_back ({ std::sqrt (s / kPads), a, b }); }
    std::sort (prs.begin(), prs.end(), [] (const Pr& x, const Pr& y) { return x.d < y.d; });
    for (int i = 0; i < 6; ++i) std::printf ("  %-16s ~ %-16s %.2f\n", P[prs[i].a].name, P[prs[i].b].name, prs[i].d);
    return 0;
}
