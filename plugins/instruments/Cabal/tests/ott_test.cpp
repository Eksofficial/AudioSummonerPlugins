// Cabal: the OTT knob by itself (Source/CabalOtt.h), no presets.
//   g++ -std=c++17 -O2 -I ../../../Common/Source/SummonerKit ott_test.cpp
#include "../Source/CabalOtt.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <vector>
static long allocs = 0;
void* operator new (std::size_t n) { ++allocs; if (void* p = std::malloc (n)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
using Buf = std::vector<std::vector<float>>;
static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what); if (! ok) ++fails; }
// bursts of noise and tone, so that there are hits, tails and silence
static Buf signal (int nch, int n, double sr)
{
    Buf b ((size_t) nch, std::vector<float> ((size_t) n)); unsigned r = 7; const int beat = (int) (0.4 * sr);
    for (int i = 0; i < n; ++i)
    {
        const double e = std::exp (-(i % beat) / (0.06 * sr)) * (i < n - beat ? 1 : 0);
        for (int c = 0; c < nch; ++c) { r = r * 1664525u + 1013904223u; b[(size_t) c][(size_t) i] = (float) (e * (0.4 * (double) (int) r / 2147483648.0 + 0.3 * std::sin (6.2831853 * 60 * (c + 1) * i / sr))); }
    }
    return b;
}
static void run (cnc::Ott& o, Buf& b, float amount)
{
    const int nch = (int) b.size(), n = (int) b[0].size(); float* ch[8];
    for (int at = 0; at < n; at += 64) { for (int c = 0; c < nch; ++c) ch[c] = b[(size_t) c].data() + at; o.process (ch, nch, amount, std::min (64, n - at)); }
}
static double power (const Buf& b) { double s = 0; for (auto& c : b) for (float x : c) s += (double) x * x; return s; }
int main()
{
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        std::printf ("%g Hz\n", sr);
        for (int nch : { 2, 6, 8 })
        {
            const auto in = signal (nch, (int) (4 * sr), sr); auto o = std::make_unique<cnc::Ott>(); o->prepare (sr);
            auto a = in; run (*o, a, 0); bool same = true; for (int c = 0; c < nch; ++c) same = same && std::memcmp (a[(size_t) c].data(), in[(size_t) c].data(), a[(size_t) c].size() * 4) == 0;
            check (same, "0 is bit-identical");
            for (float amt : { 0.3f, 0.6f, 1.0f })
            {
                o->reset(); auto y = in; const long before = allocs; const auto t0 = std::chrono::steady_clock::now(); run (*o, y, amt);
                const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); const long made = allocs - before;
                bool fin = true; float pk = 0; for (auto& c : y) for (float x : c) { fin = fin && std::isfinite (x); pk = std::max (pk, std::fabs (x)); }
                std::printf ("     %d ch, %3.0f %%: level %+.2f dB, peak %.2f, CPU %.2f %% of one core\n", nch, amt * 100, 10 * std::log10 (power (y) / power (in)), pk, 100 * secs / 4);
                check (fin && made == 0, "finite, no allocation");
            }
            // linked: the same sound on every channel comes out the same on every channel (so mono stays mono)
            o->reset(); auto m = in; for (auto& c : m) c = in[0]; run (*o, m, 1.0f); bool alike = true; for (int c = 1; c < nch; ++c) alike = alike && m[(size_t) c] == m[0];
            check (alike, "linked: equal channels stay equal");
        }
        // turned up and down again while it plays: no jump, and bit-identical again once it has gone
        auto o = std::make_unique<cnc::Ott>(); o->prepare (sr); const int n = (int) sr; Buf in (2, std::vector<float> ((size_t) n));
        for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) in[(size_t) c][(size_t) i] = (float) (0.3 * std::sin (6.2831853 * 110 * i / sr));
        auto y = in; float* ch[8];
        for (int at = 0; at < n; at += 64) { ch[0] = y[0].data() + at; ch[1] = y[1].data() + at; const double t = at / sr; o->process (ch, 2, t > 0.2 && t < 0.6 ? 1.0f : 0.0f, std::min (64, n - at)); }
        float jump = 0; for (int i = 1; i < n; ++i) jump = std::max (jump, std::fabs (y[0][(size_t) i] - y[0][(size_t) i - 1]));
        std::printf ("     largest step %.4f (dry sine %.4f)\n", jump, 0.3 * 6.2831853 * 110 / sr);
        check (std::memcmp (y[0].data() + (size_t) (0.7 * sr), in[0].data() + (size_t) (0.7 * sr), (size_t) (0.3 * sr) * 4) == 0, "bit-identical again after it is turned off");
    }
    std::printf (fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails;
}
