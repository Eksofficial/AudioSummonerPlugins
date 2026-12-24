// Palisade, stage 1: the hide drum. stage1 check | stage1 strokes <dir> | stage1 phrases <dir>
#include "../Source/PalisadeStake.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
using namespace pal;
using Buf = std::vector<double>;
static int failed = 0;
static void check (bool ok, const char* what, double x) { std::printf ("%s  %-66s %.4g\n", ok ? "pass" : "FAIL", what, x); if (! ok) ++failed; }
static void wav (const std::string& f, const Buf& l, const Buf& r, int sr)
{
    FILE* o = std::fopen (f.c_str(), "wb"); if (! o) { ++failed; return; } const std::uint32_t n = (std::uint32_t) l.size(), d = n * 6; auto p32 = [o] (std::uint32_t v) { std::fwrite (&v, 4, 1, o); }; auto p16 = [o] (std::uint16_t v) { std::fwrite (&v, 2, 1, o); };
    std::fwrite ("RIFF", 1, 4, o); p32 (36 + d); std::fwrite ("WAVEfmt ", 1, 8, o); p32 (16); p16 (1); p16 (2); p32 ((std::uint32_t) sr); p32 ((std::uint32_t) sr * 6); p16 (6); p16 (24); std::fwrite ("data", 1, 4, o); p32 (d);
    for (std::uint32_t i = 0; i < n; ++i) for (double x : { l[i], r[i] }) { const int v = (int) std::lround (std::clamp (x, -1.0, 1.0) * 8388607.0); std::fwrite (&v, 3, 1, o); }
    std::fclose (o);
}
struct Hit { double at; int drum; Blow b; };
struct Bend { double at; int drum; double to; double over; };
// drums with their places, and a small wooden room behind them (only here, so that the phrases can be judged as drums in a place)
static void play (const std::string& file, std::vector<Skin> skins, std::vector<double> pans, std::vector<double> gains, std::vector<Hit> hits, std::vector<Bend> bends, double secs, double room)
{
    const int sr = 48000; const size_t n = (size_t) (secs * sr); Buf L (n), R (n), S (n); std::uint32_t take = 1; for (auto& h : hits) h.b.take = take++;
    for (size_t d = 0; d < skins.size(); ++d)
    {
        Stake s; s.prepare (sr); s.setSkin (skins[d]); const double a = (pans[d] + 1) * kPi / 4, gl = std::cos (a) * gains[d], gr = std::sin (a) * gains[d]; double cur = 0, from = 0, to = 0, t0 = 0, over = 0.01; 
        for (size_t i = 0; i < n; ++i)
        {
            const double t = (double) i / sr;
            for (auto& b : bends) if (b.drum == (int) d && (size_t) (b.at * sr) == i) { from = cur; to = b.to; t0 = t; over = std::max (0.001, b.over); }
            const double u = std::clamp ((t - t0) / over, 0.0, 1.0); cur = from + (to - from) * u * u * (3 - 2 * u); if (i % 16 == 0) s.setPress (cur);
            for (auto& h : hits) if (h.drum == (int) d && (size_t) (h.at * sr) == i) s.strike (h.b);
            const double y = s.process(); L[i] += y * gl; R[i] += y * gr; S[i] += y * gains[d];
        }
    }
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
static Skin conga (double hz, double ring) { Skin s; s.hz = hz; s.ring = ring; return s; }
static Skin dayan() { Skin s; s.hz = 293.66; s.ring = 1.5; s.loaded = 1; s.body = 0.25; s.dark = 0.85; s.sag = 0.05; return s; }
static Skin bayan() { Skin s; s.hz = 87.3; s.ring = 1.3; s.loaded = 0.85; s.body = 0.6; s.dark = 1.0; s.sag = 0.5; s.range = 9; s.pressLoss = 0.35; return s; }
static Skin talker() { Skin s; s.hz = 146.8; s.ring = 0.75; s.loaded = 0.15; s.body = 0.45; s.dark = 0.95; s.sag = 0.3; s.range = 12; s.pressLoss = 0.35; return s; }
static Blow bl (int k, double v, double stick = 0, double place = -1, double choke = 0) { Blow b; b.stroke = k; b.vel = v; b.stick = stick; b.place = place; b.choke = choke; return b; }

static void phrases (const std::string& dir)
{
    {   // three congas: a marcha, then the quinto answers
        const double s8 = 60.0 / 104 / 2; std::vector<Hit> h; Rng r; r.seed (9, 1); auto put = [&] (double at8, int d, int k, double v) { h.push_back ({ 0.1 + at8 * s8 + r.b() * 0.004, d, bl (k, std::clamp (v + r.b() * 0.05, 0.1, 1.0)) }); };
        for (int bar = 0; bar < 6; ++bar)
        {
            const double b = bar * 8; put (b, 1, bass, 0.55); put (b + 1, 1, mute, 0.45); put (b + 2, 1, slap, 0.85); put (b + 3, 1, mute, 0.42); put (b + 4, 1, bass, 0.52); put (b + 5, 1, mute, 0.45);
            if (bar % 2) { put (b + 3, 0, open, 0.75); put (b + 3.5, 0, open, 0.8); } put (b + 6, 1, open, 0.8); put (b + 7, 1, open, 0.9);
            if (bar >= 3) { static constexpr double at[3][7] = { { 0.5, 1, 1.5, 2.5, 4, 4.5, 5.5 }, { 0, 0.5, 1.5, 2, 3, 4.5, 5 }, { 0, 0.33, 0.67, 1, 3, 3.5, 5 } }; static constexpr int k[3][7] = { { 0, 0, 1, 1, 0, 0, 1 }, { 1, 0, 0, 1, 1, 0, 1 }, { 0, 0, 0, 1, 0, 0, 1 } }; for (int i = 0; i < 7; ++i) put (b + at[bar - 3][i], 2, k[bar - 3][i], k[bar - 3][i] ? 0.95 : 0.75); }
        }
        put (48, 1, open, 0.9); put (48, 0, open, 0.95); put (48, 2, slap, 1.0);
        play (dir + "/1_conga.wav", { conga (146.8, 0.75), conga (196.0, 0.62), conga (261.6, 0.5) }, { -0.35, 0.05, 0.4 }, { 1, 1, 0.9 }, h, {}, 0.1 + 48 * s8 + 1.8, 0.22);
    }
    {   // tabla: tintal, twice; the left hand bends every "ge"
        const double bt = 60.0 / 150; std::vector<Hit> h; std::vector<Bend> q; Rng r; r.seed (4, 2);
        auto na = [&] (double t, double v) { h.push_back ({ t, 0, bl (open, v, 0.35, 0.86, 1.0) }); }; auto tin = [&] (double t, double v) { h.push_back ({ t, 0, bl (open, v, 0.2, 0.55) }); }; auto te = [&] (double t, double v) { h.push_back ({ t, 0, bl (mute, v, 0, 0.25) }); };
        auto ge = [&] (double t, double v, double a, double b, double over) { q.push_back ({ t - 0.012, 1, a, 0.01 }); h.push_back ({ t, 1, bl (bass, v, 0.25, 0.35) }); q.push_back ({ t + 0.05, 1, b, over }); }; auto ke = [&] (double t, double v) { h.push_back ({ t, 1, bl (mute, v) }); };
        for (int c = 0; c < 2; ++c) for (int m = 0; m < 16; ++m)
        {
            const double t = 0.1 + (c * 16 + m) * bt + r.b() * 0.003, acc = m % 4 == 0 ? 0.12 : 0; const int g = m % 4; const bool khali = m >= 9 && m <= 12, dhin = g == 1 || g == 2;
            if (dhin) tin (t, 0.7); else na (t, 0.75 + acc); if (! khali) { if (dhin) ge (t, 0.75, g == 1 ? 0.1 : 0.45, g == 1 ? 0.6 : 0.1, 0.2); else ge (t, 0.8, 0.0, m == 0 ? 0.75 : 0.35, 0.25); }
            if (c == 1 || m >= 14) { if (g == 3) { te (t + bt * 0.25, 0.5); te (t + bt * 0.5, 0.42); ke (t + bt * 0.62, 0.5); te (t + bt * 0.75, 0.5); } else if (g == 1) { ke (t + bt * 0.5, 0.4); te (t + bt * 0.75, 0.38); } }
        }
        const double e = 0.1 + 32 * bt; na (e, 0.95); ge (e, 0.95, 0.0, 0.9, 0.45); q.push_back ({ e + 0.65, 1, 0.15, 0.5 });
        play (dir + "/2_tabla.wav", { dayan(), bayan() }, { 0.25, -0.25 }, { 1.5, 0.85 }, h, q, e + 2.4, 0.16);
    }
    {   // a talking drum: a stick, and the arm that squeezes the cords
        std::vector<Hit> h; std::vector<Bend> q; Rng r; r.seed (3, 3); double t = 0.1; auto say = [&] (double gap, double v, double a, double b, double over, int k = open) { q.push_back ({ t - 0.03, 0, a, 0.03 }); h.push_back ({ t + r.b() * 0.004, 0, bl (k, v, 0.85, 0.35) }); if (b != a) q.push_back ({ t + 0.045, 0, b, over }); t += gap; };
        for (int c = 0; c < 2; ++c)
        {
            say (0.30, 0.8, 0.0, 0.0, 0); say (0.30, 0.7, 0.5, 0.5, 0); say (0.52, 0.9, 0.3, 1.0, 0.2); say (0.2, 0.55, 0.6, 0.6, 0); say (0.2, 0.6, 0.6, 0.6, 0); say (0.62, 0.9, 0.95, 0.05, 0.3);
            say (0.15, 0.5, 0, 0, 0); say (0.15, 0.55, 0.2, 0.2, 0); say (0.15, 0.6, 0.4, 0.4, 0); say (0.15, 0.7, 0.6, 0.6, 0); say (0.55, 0.95, 0.8, 1.0, 0.1); say (0.3, 0.6, 0.3, 0.3, 0, mute); say (0.75, 0.9, 0.5, 0.0, 0.35);
        }
        q.push_back ({ t - 0.03, 0, 0.0, 0.03 }); h.push_back ({ t, 0, bl (open, 1.0, 0.85, 0.35) }); q.push_back ({ t + 0.06, 0, 1.0, 0.25 }); q.push_back ({ t + 0.36, 0, 0.2, 0.4 });
        play (dir + "/3_talking_drum.wav", { talker() }, { 0.0 }, { 1.0 }, h, q, t + 1.8, 0.2);
    }
}
static Buf one (double sr, const Skin& s, const Blow& b, double secs, double p0 = 0, double p1 = 0, double from = 0, double over = 1) { Stake k; k.prepare (sr); k.setSkin (s); k.setPress (p0); for (int i = 0; i < (int) (sr * 0.15); ++i) k.process(); k.strike (b); Buf o; for (int i = 0; i < (int) (sr * secs); ++i) { if (i % 16 == 0) k.setPress (p0 + (p1 - p0) * std::clamp ((i / sr - from) / over, 0.0, 1.0)); o.push_back (k.process()); } return o; }
static double power (const Buf& x, double sr, double f, double a, double b) { double c = 0, s = 0; const int i0 = (int) (a * sr), i1 = std::min ((int) x.size(), (int) (b * sr)); for (int i = i0; i < i1; ++i) { const double w = 0.5 - 0.5 * std::cos (kTau * (i - i0) / (i1 - i0)); c += w * x[(size_t) i] * std::cos (kTau * f * i / sr); s += w * x[(size_t) i] * std::sin (kTau * f * i / sr); } return (c * c + s * s) / ((double) (i1 - i0) * (i1 - i0)); }
static double rms (const Buf& x, double sr, double a, double b) { double e = 0; int n = 0; for (int i = (int) (a * sr); i < (int) (b * sr) && i < (int) x.size(); ++i, ++n) e += x[(size_t) i] * x[(size_t) i]; return std::sqrt (e / std::max (1, n)); }
static double centroid (const Buf& x, double sr) { double a = 0, b = 0; for (double f = 60; f < 9000; f *= 1.03) { const double p = power (x, sr, f, 0, 0.12) * f; a += p * std::log (f); b += p; } return std::exp (a / b); }
static double lowShare (const Buf& x, double sr, double edge) { double a = 0, b = 0; for (double f = 40; f < 9000; f *= 1.03) { const double p = power (x, sr, f, 0, 0.25) * f; b += p; if (f < edge) a += p; } return a / b; }
static double fall (const Buf& x, double sr) { double pk = 0; for (double t = 0; t < 0.05; t += 0.005) pk = std::max (pk, rms (x, sr, t, t + 0.01)); for (double t = 0.02; t < 1.5; t += 0.005) if (rms (x, sr, t, t + 0.01) < pk * 0.1) return t; return 1.5; }
static void checks()
{
    double worst = 0; for (double sr : { 44100.0, 48000.0, 96000.0 }) for (double hz : { 65.4, 110.0, 220.0, 440.0, 880.0 }) for (double L : { 0.0, 1.0 }) { Skin s; s.hz = hz; s.loaded = L; s.ring = 2; s.sag = 0; s.body = 0; auto x = one (sr, s, bl (open, 0.5), 1.4); double best = 0, at = 0; for (double c = -20; c <= 20; c += 0.5) { const double p = power (x, sr, hz * std::exp2 (c / 1200), 0.2, 1.4); if (p > best) { best = p; at = c; } } worst = std::max (worst, std::abs (at)); }
    check (worst <= 3, "the note, 65 to 880 Hz, three rates, plain and loaded (cents off)", worst);
    Buf o[4]; double c[4], l[4], f[4], pk[4]; for (int k = 0; k < 4; ++k) { o[k] = one (48000, conga (196, 0.62), bl (k, 0.8), 1.5); c[k] = centroid (o[k], 48000); l[k] = lowShare (o[k], 48000, 150); f[k] = fall (o[k], 48000); pk[k] = 0; for (double x : o[k]) pk[k] = std::max (pk[k], std::abs (x)); std::printf ("      %s: centre %.0f Hz, below 150 Hz %.0f %%, 20 dB down after %.0f ms, peak %.3f\n", k == 0 ? "open" : k == 1 ? "slap" : k == 2 ? "mute" : "bass", c[k], l[k] * 100, f[k] * 1000, pk[k]); }
    check (c[slap] > 2.0 * c[open], "a slap is brighter than an open stroke (times)", c[slap] / c[open]); check (l[bass] > 0.5 && l[bass] > 3 * l[open], "a bass is lower", l[bass]); check (f[mute] < 0.5 * f[open], "a mute is shorter", f[mute] / f[open]); check (l[slap] < 0.12, "a slap has no low end", l[slap]);
    { auto a = centroid (one (48000, conga (196, 0.62), bl (open, 0.3), 0.5), 48000), b = centroid (one (48000, conga (196, 0.62), bl (open, 1.0), 0.5), 48000); check (b > a * 1.05, "harder is brighter (times)", b / a); }
    { double up = 0; for (int drum = 0; drum < 3; ++drum) { const Skin s = drum == 0 ? conga (196, 0.62) : drum == 1 ? bayan() : talker(); auto x = one (48000, s, bl (open, 0.8), 0.7), y = one (48000, s, bl (open, 0.8), 0.7, 0, 1, 0.08, 0.2); for (double t = 0.08; t < 0.6; t += 0.02) up = std::max (up, 20 * std::log10 (rms (y, 48000, t, t + 0.03) / std::max (1e-9, rms (x, 48000, t, t + 0.03)))); } check (up < 1.0, "a press never makes it louder (dB)", up); }
    { Skin s = talker(); s.sag = 0; Stake k; k.prepare (48000); k.setSkin (s); k.strike (bl (open, 0.8)); double last = 0, jump = 0; for (int i = 0; i < 24000; ++i) { k.setPress (i / 24000.0); k.process(); const double n = 12 * std::log2 (k.noteNow() / s.hz); if (i) jump = std::max (jump, std::abs (n - last)); last = n; } check (jump < 0.02 && last > 11, "a press slides without steps (semitones at once)", jump); }
    { Rng r; r.seed (8, 8); int bad = 0, silent = 0; double top = 0; for (int q = 0; q < 300; ++q) { const double sr = q % 3 == 0 ? 44100 : q % 3 == 1 ? 48000 : 96000; Stake k; k.prepare (sr); Skin s; s.hz = 40 * std::pow (40.0, r.u()); s.ring = 0.05 + 4 * r.u(); s.loaded = r.u(); s.body = r.u(); s.dark = 0.4 + r.u() * 1.4; s.sag = r.u() * 2; s.range = 12 * r.u(); k.setSkin (s); double p = 0; for (int i = 0; i < (int) sr; ++i) { if (i % ((int) sr / 9) == 0) k.strike (bl ((int) (r.u() * 4), r.u(), r.u() < 0.5 ? 0 : r.u(), r.u() < 0.5 ? -1 : r.u(), r.u())); if (i % 2000 == 0) k.setPress (r.u()); const double y = k.process(); if (! std::isfinite (y)) ++bad; p = std::max (p, std::abs (y)); } silent += p < 1e-3; top = std::max (top, p); } check (bad == 0, "300 random drums: no bad samples", bad); check (silent == 0, "none silent", silent); check (top < 12, "loudest (the limiter comes with stage 4)", top); }
    { double e[3]; int i = 0; for (double sr : { 44100.0, 48000.0, 96000.0 }) e[i++] = rms (one (sr, conga (196, 0.62), bl (open, 0.8), 0.5), sr, 0, 0.4); check (std::abs (20 * std::log10 (e[0] / e[1])) < 0.5 && std::abs (20 * std::log10 (e[2] / e[1])) < 0.5, "alike at every rate (dB, 96 kHz)", 20 * std::log10 (e[2] / e[1])); }
    check (one (48000, dayan(), bl (slap, 0.8), 0.5) == one (48000, dayan(), bl (slap, 0.8), 0.5), "a take repeats", 1); { auto b = bl (slap, 0.8); b.take = 2; check (one (48000, dayan(), bl (slap, 0.8), 0.5) != one (48000, dayan(), b, 0.5), "another take differs", 1); }
    { std::vector<Stake> k (8); for (auto& s : k) { s.prepare (48000); s.setSkin (conga (196, 0.62)); } double sum = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 48000 * 5; ++i) { if (i % 6000 == 0) for (auto& s : k) s.strike (bl (i / 6000 % 4, 0.8)); for (auto& s : k) sum += s.process(); } const double c1 = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 5 * 100; check (c1 < 10 && std::isfinite (sum), "CPU: eight stakes, all struck eight times a second (% of a core)", c1); }
}
int main (int n, char** a)
{
    const std::string what = n > 1 ? a[1] : "check", dir = n > 2 ? a[2] : ".";
    if (what == "check") checks();
    if (what == "phrases") phrases (dir);
    if (what == "strokes") for (int k = 0; k < 4; ++k) { auto x = one (48000, conga (196, 0.62), bl (k, 0.8), 1.0); for (auto& y : x) y *= 0.25; wav (dir + "/s" + std::to_string (k) + ".wav", x, x, 48000); }
    std::printf ("%s: %d failed\n", what.c_str(), failed); return failed > 0;
}
