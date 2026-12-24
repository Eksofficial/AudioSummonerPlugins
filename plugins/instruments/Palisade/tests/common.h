#pragma once
// What the stage tests share: WAV files, single blows, and a few measurements.
#include "../Source/PalisadeRow.h"
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>
using namespace pal;
using Buf = std::vector<double>;
[[maybe_unused]] static int failed = 0;
[[maybe_unused]] static void check (bool ok, const char* what, double x) { std::printf ("%s  %-66s %.4g\n", ok ? "pass" : "FAIL", what, x); if (! ok) ++failed; }
[[maybe_unused]] static void wav (const std::string& f, const Buf& l, const Buf& r, int sr)
{
    FILE* o = std::fopen (f.c_str(), "wb"); if (! o) { ++failed; return; } const std::uint32_t n = (std::uint32_t) l.size(), d = n * 6; auto p32 = [o] (std::uint32_t v) { std::fwrite (&v, 4, 1, o); }; auto p16 = [o] (std::uint16_t v) { std::fwrite (&v, 2, 1, o); };
    std::fwrite ("RIFF", 1, 4, o); p32 (36 + d); std::fwrite ("WAVEfmt ", 1, 8, o); p32 (16); p16 (1); p16 (2); p32 ((std::uint32_t) sr); p32 ((std::uint32_t) sr * 6); p16 (6); p16 (24); std::fwrite ("data", 1, 4, o); p32 (d);
    for (std::uint32_t i = 0; i < n; ++i) for (double x : { l[i], r[i] }) { const int v = (int) std::lround (std::clamp (x, -1.0, 1.0) * 8388607.0); std::fwrite (&v, 3, 1, o); }
    std::fclose (o);
}
[[maybe_unused]] static Buf one (double sr, const Skin& s, const Blow& b, double secs, double p0 = 0, double p1 = 0, double from = 0, double over = 1) { Stake k; k.prepare (sr); k.setSkin (s); k.setPress (p0); for (int i = 0; i < (int) (sr * 0.15); ++i) k.process(); k.strike (b); Buf o; for (int i = 0; i < (int) (sr * secs); ++i) { if (i % 16 == 0) k.setPress (p0 + (p1 - p0) * std::clamp ((i / sr - from) / over, 0.0, 1.0)); o.push_back (k.process()); } return o; }
[[maybe_unused]] static double power (const Buf& x, double sr, double f, double a, double b) { double c = 0, s = 0; const int i0 = (int) (a * sr), i1 = std::min ((int) x.size(), (int) (b * sr)); for (int i = i0; i < i1; ++i) { const double w = 0.5 - 0.5 * std::cos (kTau * (i - i0) / (i1 - i0)); c += w * x[(size_t) i] * std::cos (kTau * f * i / sr); s += w * x[(size_t) i] * std::sin (kTau * f * i / sr); } return (c * c + s * s) / ((double) (i1 - i0) * (i1 - i0)); }
[[maybe_unused]] static double rms (const Buf& x, double sr, double a, double b) { double e = 0; int n = 0; for (int i = (int) (a * sr); i < (int) (b * sr) && i < (int) x.size(); ++i, ++n) e += x[(size_t) i] * x[(size_t) i]; return std::sqrt (e / std::max (1, n)); }
[[maybe_unused]] static double centroid (const Buf& x, double sr) { double a = 0, b = 0; for (double f = 60; f < 9000; f *= 1.03) { const double p = power (x, sr, f, 0, 0.12) * f; a += p * std::log (f); b += p; } return std::exp (a / b); }
[[maybe_unused]] static double lowShare (const Buf& x, double sr, double edge) { double a = 0, b = 0; for (double f = 40; f < 9000; f *= 1.03) { const double p = power (x, sr, f, 0, 0.25) * f; b += p; if (f < edge) a += p; } return a / b; }
[[maybe_unused]] static double fall (const Buf& x, double sr) { double pk = 0; for (double t = 0; t < 0.05; t += 0.005) pk = std::max (pk, rms (x, sr, t, t + 0.01)); for (double t = 0.02; t < 1.5; t += 0.005) if (rms (x, sr, t, t + 0.01) < pk * 0.1) return t; return 1.5; }
[[maybe_unused]] static Blow bl (int k, double v, double stick = 0, double place = -1, double choke = 0) { Blow b; b.stroke = k; b.vel = v; b.stick = stick; b.place = place; b.choke = choke; return b; }
// a small wooden room, the same loudness for every phrase, the tallest peaks rounded
[[maybe_unused]] static void finish (const std::string& file, Buf L, Buf R, const Buf& S, double secs, double room)
{
    const int sr = 48000; const size_t n = L.size();
    static constexpr int len[8] = { 1123, 1327, 1559, 1801, 2053, 2297, 2539, 2801 }; std::vector<Buf> q; for (int m : len) q.emplace_back ((size_t) m, 0.0); double lp[8] {}; size_t at[8] {};
    static constexpr int tap[6] = { 271, 433, 607, 823, 1061, 1373 };
    double pk = 0; for (size_t i = 0; i < n; ++i)
    {
        double e[2] {}; for (int k = 0; k < 6; ++k) if (i >= (size_t) tap[k]) e[k & 1] += S[i - (size_t) tap[k]] * (0.34 - 0.04 * k);
        double o[8], sum = 0; for (int k = 0; k < 8; ++k) { o[k] = q[(size_t) k][at[k]]; lp[k] += (o[k] - lp[k]) * 0.42; sum += lp[k]; } double wl = 0, wr = 0;
        for (int k = 0; k < 8; ++k) { q[(size_t) k][at[k]] = (e[k & 1] * 0.5 + (lp[k] - sum * 0.25) * std::pow (0.001, len[k] / (0.55 * sr))); at[k] = (at[k] + 1) % (size_t) len[k]; (k & 1 ? wr : wl) += o[k]; }
        L[i] += room * (e[0] * 0.5 + wl * 0.5); R[i] += room * (e[1] * 0.5 + wr * 0.5); pk = std::max ({ pk, std::abs (L[i]), std::abs (R[i]) });
    }
    double e = 0; for (size_t i = 0; i < n; ++i) e += L[i] * L[i] + R[i] * R[i]; const double g = 0.115 / std::sqrt (e / (2.0 * n));   // the same loudness for each, the tallest peaks rounded
    for (size_t i = 0; i < n; ++i) for (double* x : { &L[i], &R[i] }) { const double y = *x * g, m = std::abs (y); *x = m < 0.4 ? y : std::copysign (0.4 + 0.5 * std::tanh ((m - 0.4) / 0.5), y); }
    wav (file, L, R, sr); std::printf ("%s  %.1f s, peak before levelling %.3f\n", file.c_str(), secs, pk);
}
