// Aether Listen offline test: how often it reads synthetic chords right, and that it keeps quiet on what is no chord.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Aether/Source -pthread plugins/alternative/Aether/tests/t_listen.cpp
// All synthetic (plucked strings through tanh and a 5 kHz low-pass): it cannot say how it does with a real guitar and amp.
#include "AetherListen.h"
#include <cstdio>
#include <functional>
#include <mutex>
#include <random>
#include <string>
#include <thread>
using namespace aether;
static const double PI = 3.14159265358979, SR = 48000; static int fails = 0;
static void check (bool ok, const char* w, double v = 0) { std::printf ("%s %s (%.3g)\n", ok ? "ok  " : "FAIL", w, v); if (! ok) ++fails; }
using V = std::vector<float>;
static V strum (std::vector<int> notes, double drive, unsigned seed, double cents = 0, double secs = 2.2)
{
    std::mt19937 g (seed); std::uniform_real_distribution<double> U (0, 1); std::normal_distribution<double> Z (0, 1); std::vector<double> s ((size_t) (SR * secs), 0.0);
    for (int m : notes)
    {
        const double f = 440 * std::pow (2, (m - 69 + (cents + 5 * Z (g)) / 100) / 12), a = std::pow (10, -5 * U (g) / 20), at = 0.08 + 0.17 * U (g);
        for (int k = 1; k <= 15; ++k) { const double fk = k * f * std::sqrt (1 + 1e-4 * k * k); if (fk > 9000) break; const double h = a / k * std::fabs (std::sin (PI * k * at)) * 3, ph = 2 * PI * U (g), de = std::exp (-(0.8 + 0.25 * k) / SR), w = 2 * PI * fk / SR; double e = h; for (size_t i = 0; i < s.size(); ++i) { s[i] += e * std::sin (w * i + ph); e *= de; } }
    }
    double pk = 0; for (double v : s) pk = std::max (pk, std::fabs (v)); V x (s.size()); double l = 0; const double c = 1 - std::exp (-2 * PI * 5000 / SR);
    for (size_t i = 0; i < s.size(); ++i) { double v = s[i] / pk; if (drive > 0) v = std::tanh (drive * v + .2) - std::tanh (.2); l += c * (v - l); x[i] = (float) (0.4 * l + 0.001 * Z (g)); }
    return x;
}
static Heard ask (const V& x, double sr = SR) { Ear e; e.prepare (sr); for (float v : x) e.push (v, v); return hear (e.last (4.0), e.rate()); }
int main()
{
    struct Kind { const char* n; std::function<void (std::mt19937&, std::vector<int>&, std::vector<int>&)> make; };
    const auto pick = [] (std::mt19937& g, int n) { return (int) (g() % (unsigned) n); };
    const Kind kinds[] = {
        { "three notes", [&] (std::mt19937& g, auto& n, auto& t) { const int sh[5][3] = { { 0, 7, 4 }, { 0, 7, 3 }, { 0, 7, 5 }, { 0, 7, 2 }, { 0, 6, 3 } }; const int r = 40 + pick (g, 16); const auto& s = sh[pick (g, 5)]; t = { r, r + s[1] + 12 * pick (g, 2), r + s[2] + 12 * pick (g, 2) }; n = t; } },
        { "power chord", [&] (std::mt19937& g, auto& n, auto& t) { const int r = 33 + pick (g, 17); t = { r, r + 7, 0 }; n = { r, r + 7 }; if (pick (g, 2)) n.push_back (r + 12); } },
        { "six strings", [&] (std::mt19937& g, auto& n, auto& t) { const int r = 40 + pick (g, 8), q = 3 + pick (g, 2); t = { r, r + 7, r + 12 + q }; n = { r, r + 7, r + 12, r + 12 + q, r + 19 }; if (pick (g, 2)) n.push_back (r + 24); } },
        { "with a seventh", [&] (std::mt19937& g, auto& n, auto& t) { const int r = 40 + pick (g, 12); t = { r, r + 7, r + 4 }; n = { r, r + 4, r + 7, r + 10 }; } } };
    double sumNames = 0, sumAll = 0; int groups = 0;
    std::vector<std::thread> pool; std::mutex lock;
    for (const auto& k : kinds) pool.emplace_back ([&, k] { for (double drive : { 0.0, 3.0, 10.0 })
    {
        const int R = 24; int names = 0, all = 0, none = 0, wrongSure = 0;
        for (int i = 0; i < R; ++i)
        {
            std::mt19937 g ((unsigned) (i * 7 + 1)); std::vector<int> n, t; k.make (g, n, t);
            const Heard h = ask (strum (n, drive, (unsigned) i + 100, i % 3 == 2 ? 35.0 : 0.0));
            if (h.why != Heard::chord) { ++none; continue; }
            bool a = true, b = true; for (int j = 0; j < 3; ++j) { b = b && h.note[j] == t[(size_t) j]; a = a && (h.note[j] == 0) == (t[(size_t) j] == 0) && (h.note[j] - t[(size_t) j]) % 12 == 0; if (h.sure[j] && h.note[j] != t[(size_t) j]) ++wrongSure; }
            if (k.n[0] == 'w') { a = true; for (int v : h.note) { bool in = v == 0; for (int q : n) in = in || (v - q) % 12 == 0; a = a && in; } b = a; }      // (three columns, four notes: any of them will do)
            names += a; all += b;
        }
        const std::lock_guard<std::mutex> hold (lock);
        std::printf ("     %-14s drive %2.0f: names right %3d %%, octaves too %3d %%, said nothing %3d %%, wrong notes not marked unsure %.2f a chord\n", k.n, drive, 100 * names / R, 100 * all / R, 100 * none / R, (double) wrongSure / R);
        if (k.n[0] != 'w') { sumNames += 100.0 * names / R; sumAll += 100.0 * all / R; ++groups; }
    } });
    for (auto& th : pool) th.join();
    check (sumNames / groups > 70, "names right on average, %", sumNames / groups); check (sumAll / groups > 45, "octaves too, %", sumAll / groups);
    // what is no chord
    std::mt19937 g (3); std::normal_distribution<float> Z (0, 1); const size_t L = (size_t) (3 * SR);
    { V x (L, 0.0f); check (ask (x).why == Heard::silent, "silence: silent"); for (auto& v : x) v = 1e-4f * Z (g); check (ask (x).why == Heard::silent, "hiss at -80 dB: silent"); for (auto& v : x) v *= 2000; check (ask (x).why != Heard::chord, "loud noise: no chord", ask (x).score); }
    { V x (L, 0.0f); for (int k = 0; k < 6; ++k) for (size_t i = 0; i < (size_t) (0.24 * SR); ++i) { const double t = i / SR; const size_t p = (size_t) (k * 0.5 * SR) + i; x[p] += (float) (0.6 * std::sin (2 * PI * (50 * t + 5 * (1 - std::exp (-40 * t)))) * std::exp (-14 * t)); x[p + (size_t) (0.25 * SR)] += 0.3f * Z (g) * (float) std::exp (-25 * t); } check (ask (x).why != Heard::chord, "kick and snare: no chord", ask (x).score); }
    { int bad = 0; for (int m = 33; m < 64; m += 3) for (double dr : { 0.0, 5.0 }) bad += ask (strum ({ m }, dr, (unsigned) m)).why == Heard::chord; check (bad <= 2, "one note by itself (22 tries): read as a chord", bad); }
    { V a = strum ({ 45, 52, 61 }, 3, 1, 0, 1.0), b = strum ({ 43, 50, 59 }, 3, 2, 0, 2.0); a.insert (a.end(), b.begin(), b.end()); const Heard h = ask (a); check (h.note[0] % 12 == 7 && h.note[2] % 12 == 11, "A then G: reads the newer, longer G", h.note[0]); }
    { V x = strum ({ 45, 52, 61 }, 3, 1); x.resize (x.size() + (size_t) SR, 0.0f); const Heard h = ask (x); check (h.note[0] == 45 && h.note[1] == 52 && h.note[2] == 61, "still right a second after it stopped", h.note[2]); }
    for (double sr : { 44100.0, 96000.0, 192000.0 }) { Ear e; e.prepare (sr); for (size_t i = 0; i < (size_t) (2 * sr); ++i) { double s = 0; for (double f : { 110.0, 164.81, 277.18 }) for (int k = 1; k < 9; ++k) s += std::sin (2 * PI * k * f * i / sr) / k; e.push ((float) (0.1 * s), (float) (-0.1 * s)); } const Heard h = hear (e.last (4), e.rate()); check (h.note[0] == 45 && h.note[1] == 52 && h.note[2] == 61, "A major at this rate, channels out of phase", sr); }
    std::printf (fails ? "%d FAILED\n" : "all passed\n", fails); return fails != 0;
}
