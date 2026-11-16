// Aether engine offline test. g++ -std=c++17 -O2 -I plugins/alternative/Aether/Source plugins/alternative/Aether/tests/t_aether.cpp
#include "AetherEngine.h"
#include <chrono>
#include <cstdio>
#include <random>
using namespace aether;
static const double SR = 48000.0, PI = 3.14159265358979;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }

static void run (Engine& e, std::vector<float>& L, std::vector<float>& R)
{
    for (size_t i = 0; i < L.size(); ++i) { float a, b; e.process (L[i], R[i], a, b); L[i] = a; R[i] = b; }
}
// amplitude + phase of a sinusoid at f (Hz) in x[a..a+n) by a single-bin DFT (hann)
static void tone (const std::vector<float>& x, int a, int n, double f, double& amp, double& ph)
{
    double re = 0, im = 0, ws = 0;
    for (int i = 0; i < n; ++i) { const double w = 0.5 - 0.5 * std::cos (2 * PI * i / n); const double p = 2 * PI * f * (a + i) / SR; re += w * x[(size_t) (a + i)] * std::cos (p); im -= w * x[(size_t) (a + i)] * std::sin (p); ws += w; }
    amp = 2 * std::sqrt (re * re + im * im) / ws; ph = std::atan2 (im, re);
}
static double peakHz (const std::vector<float>& x, int a, int n, double lo, double hi)
{
    double best = 0, bf = lo;
    for (double f = lo; f < hi; f += 0.25) { double A, P; tone (x, a, n, f, A, P); if (A > best) { best = A; bf = f; } }
    return bf;
}
static double energyNear (const std::vector<float>& x, int a, int n, double f0, double bw, double step)
{
    double near = 0, tot = 0;
    for (double f = 40; f < 12000; f += step) { double A, P; tone (x, a, n, f, A, P); tot += A * A; if (std::fabs (f - f0) < bw) near += A * A; }
    return near / tot;
}

int main()
{
    const int B = 1024;
    const int N = 48000 * 3 / B * B;
    // 1. accuracy, purity, level for a sine
    for (int q = 0; q < 3; ++q)
        for (float st : { -12.0f, -5.0f, 3.0f, 7.0f, 12.0f, 19.0f })
        {
            Engine e; e.prepare (SR); Params p; p.semitones = st; p.quality = q; p.tonalityHz = 20000; e.set (p);
            std::vector<float> L ((size_t) N), R;
            for (int i = 0; i < N; ++i) L[(size_t) i] = 0.4f * (float) std::sin (2 * PI * 220 * i / SR);
            R = L; run (e, L, R);
            const double want = 220 * std::pow (2.0, st / 12.0), got = peakHz (L, N - 16384, 8192, want - 15, want + 15);
            double A, P; tone (L, N - 16384, 8192, got, A, P);
            const double pur = energyNear (L, N - 16384, 8192, got, 25, 4.0);
            std::printf ("q%d %+5.1f st: want %.2f got %.2f  amp %.3f (in 0.400)  purity %.4f\n", q, st, want, got, A, pur);
            if (q == 1) { check (std::fabs (got - want) < 0.6, "pitch accurate"); check (A > 0.30 && A < 0.46, "level kept"); check (pur > 0.97, "pure (few artifacts)"); }
        }
    // 2. unity is the input, delayed
    {
        Engine e; e.prepare (SR); Params p; e.set (p);
        std::mt19937 g (3); std::uniform_real_distribution<float> u (-0.3f, 0.3f);
        std::vector<float> L ((size_t) N), R, X;
        for (auto& v : L) v = u (g);
        R = L; X = L; run (e, L, R);
        double err = 0, ref = 0; const int d = e.latency();
        for (int i = d + 4096; i < N; ++i) { const double df = L[(size_t) i] - X[(size_t) (i - d)]; err += df * df; ref += X[(size_t) (i - d)] * X[(size_t) (i - d)]; }
        std::printf ("unity error %.1f dB\n", 10 * std::log10 (err / ref + 1e-30));
        check (err / ref < 1e-9, "0 st is the input delayed exactly");
    }
    // 3. chord: three tones +7 st, each lands, none leaks into the others
    {
        Engine e; e.prepare (SR); Params p; p.semitones = 7; p.tonalityHz = 20000; p.quality = 2; e.set (p);   // partials 2 bins apart need Ultra
        std::vector<float> L ((size_t) N), R;
        const double f[3] = { 196.0, 246.94, 293.66 };
        for (int i = 0; i < N; ++i) { double s = 0; for (double q : f) s += 0.18 * std::sin (2 * PI * q * i / SR); L[(size_t) i] = (float) s; }
        R = L; run (e, L, R);
        bool ok = true;
        for (double q : f) { const double w = q * std::pow (2.0, 7 / 12.0); const double g = peakHz (L, N - 16384, 8192, w - 6, w + 6); std::printf ("chord %.2f -> %.2f (want %.2f)\n", q, g, w); ok = ok && std::fabs (g - w) < 0.8; }
        check (ok, "chord partials land on pitch");
    }
    // 4. stereo image: R is L advanced by 60 degrees; the difference must survive
    {
        Engine e; e.prepare (SR); Params p; p.semitones = 5; p.tonalityHz = 20000; e.set (p);
        std::vector<float> L ((size_t) N), R ((size_t) N);
        for (int i = 0; i < N; ++i) { L[(size_t) i] = 0.3f * (float) std::sin (2 * PI * 330 * i / SR); R[(size_t) i] = 0.3f * (float) std::sin (2 * PI * 330 * i / SR + PI / 3); }
        run (e, L, R);
        const double f = 330 * std::pow (2.0, 5 / 12.0); double A1, P1, A2, P2;
        tone (L, N - 16384, 8192, f, A1, P1); tone (R, N - 16384, 8192, f, A2, P2);
        double d = (P2 - P1) * 180 / PI; while (d > 180) d -= 360; while (d < -180) d += 360;
        std::printf ("inter-channel phase %.1f deg (in 60)\n", d);
        check (std::fabs (d - 60) < 12, "stereo phase difference kept (Link)");
    }
    // 5. transient: a click in silence keeps its crest after +5 st
    {
        Engine e; e.prepare (SR); Params p; p.semitones = 5; p.transient = 0.8f; e.set (p);
        std::vector<float> L ((size_t) N), R;
        for (int i = 0; i < N; ++i) L[(size_t) i] = (i % 24000 == 12000) ? 0.8f : 0.0f;
        for (int h = 0; h < N; h += 24000) for (int i = 0; i < 400 && h + 12000 + i < N; ++i) L[(size_t) (h + 12000 + i)] += 0.3f * std::exp (-i / 60.0f) * (float) std::sin (2 * PI * 1800 * i / SR);
        R = L; run (e, L, R);
        float pk = 0, rms = 0; int n = 0;
        for (int i = 24000 + 2048; i < 24000 + 12000 + 2048 + 3000; ++i) { pk = std::max (pk, std::fabs (L[(size_t) i])); if (std::fabs (L[(size_t) i]) > 0.01f) { rms += L[(size_t) i] * L[(size_t) i]; ++n; } }
        std::printf ("click: peak %.2f, active samples %d\n", pk, n);
        check (pk > 0.4 && n < 3000, "transient stays short and strong");
    }
    // 6. formants: a vowel (f0 120, two formants) shifted +7 st. Lock keeps the formant peak, no lock moves it
    {
        auto vowel = [&] (std::vector<float>& L)
        {
            for (int i = 0; i < N; ++i)
            {
                double s = 0;
                for (int h = 1; h < 70; ++h) { const double f = 120.0 * h; const double a = std::exp (-std::pow ((f - 700) / 130, 2)) + 0.6 * std::exp (-std::pow ((f - 1800) / 220, 2)) + 0.02; s += 0.05 * a * std::sin (2 * PI * f * i / SR + h); }
                L[(size_t) i] = (float) s;
            }
        };
        auto centroid = [&] (const std::vector<float>& x)
        {
            double num = 0, den = 0; for (double f = 200; f < 4000; f += 20) { double A, P; tone (x, N - 16384, 8192, f, A, P); num += f * A * A; den += A * A; } return num / den;
        };
        std::vector<float> in ((size_t) N), R; vowel (in);
        const double c0 = centroid (in);
        for (int lock = 1; lock >= 0; --lock)
        {
            Engine e; e.prepare (SR); Params p; p.semitones = 7; p.formantLock = lock != 0; p.tonalityHz = 20000; e.set (p);
            std::vector<float> L = in; R = in; run (e, L, R);
            const double c = centroid (L);
            std::printf ("vowel centroid: in %.0f Hz, +7 st %s -> %.0f Hz (ratio %.2f; pitch ratio 1.50)\n", c0, lock ? "locked" : "free", c, c / c0);
            if (lock) check (c / c0 < 1.2, "formants held with Formant Lock"); else check (c / c0 > 1.3, "formants follow the pitch without it");
        }
    }
    // 7. no NaN, levels, CPU, every setting, odd block sizes
    {
        std::mt19937 g (9); std::uniform_real_distribution<float> u (-0.5f, 0.5f);
        bool bad = false; double worst = 0;
        for (int q = 0; q < 3; ++q) for (int link = 0; link < 2; ++link)
            for (float st : { -24.0f, -7.0f, 0.0f, 12.0f, 24.0f })
            {
                Engine e; e.prepare (SR); Params p; p.quality = q; p.link = link; p.semitones = st; p.formant = 5; p.formantLock = true; p.mix = 0.8f; e.set (p);
                const int n = 48000 * 2;
                auto t0 = std::chrono::steady_clock::now();
                float pk = 0;
                for (int i = 0; i < n; ++i)
                {
                    if (i == n / 2) { p.semitones = st + 3; e.set (p); }   // a change in the middle
                    float a, b; const float v = u (g) * (float) (0.5 + 0.5 * std::sin (i * 0.0003));
                    e.process (v, v * 0.5f, a, b);
                    if (! std::isfinite (a) || ! std::isfinite (b)) bad = true;
                    pk = std::max (pk, std::max (std::fabs (a), std::fabs (b)));
                }
                const double cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / (n / SR) * 100;
                worst = std::max (worst, cpu);
                if (pk > 2.0f) bad = true;
            }
        std::printf ("worst CPU %.1f%% of one core\n", worst);
        check (! bad, "no NaN or runaway level in any quality / link / shift");
        check (worst < 25.0, "CPU under 25% of a core (offline, -O2)");
    }
    // 8. pitching down keeps its weight and punch: a kick at -7 st, Weight and Punch off against on
    {
        auto kick = [&] (float weight, float punch, std::vector<float>& L)
        {
            Engine e; e.prepare (SR); Params p; p.semitones = -7; p.weight = weight; p.punch = punch; p.transient = 0.8f; e.set (p);
            L.assign ((size_t) N, 0.0f);
            for (int h = 0; h < N; h += 24000) for (int i = 0; i < 12000 && h + i < N; ++i)
            {
                const double t = i / SR, f = 45.0 + 95.0 * std::exp (-t * 30.0);
                static double ph = 0; ph += 2 * PI * f / SR;
                L[(size_t) (h + i)] += (float) (0.8 * std::exp (-t * 9.0) * std::sin (ph) + (i < 200 ? 0.3 * std::exp (-i / 40.0) : 0.0));
            }
            std::vector<float> R = L; run (e, L, R);
        };
        std::vector<float> a, b, in;
        kick (0.0f, 0.0f, a); kick (0.7f, 0.6f, b);
        auto low = [&] (const std::vector<float>& x) { double s = 0; for (int i = 48000; i < N - 12000; ++i) s += (double) x[(size_t) i] * x[(size_t) i]; return s; };
        auto pk = [&] (const std::vector<float>& x) { float m = 0; for (int i = 48000; i < N - 12000; ++i) m = std::max (m, std::fabs (x[(size_t) i])); return m; };
        const double gain = 10 * std::log10 (low (b) / low (a));
        std::printf ("kick -7 st: Weight 70 and Punch 60 add %.1f dB of low energy, peak %.2f -> %.2f\n", gain, pk (a), pk (b));
        check (gain > 2.0 && gain < 12.0, "Weight and Punch add a few dB of low end when pitching down");
        check (pk (b) < pk (a) * 2.0f, "the peak grows by less than 6 dB");
        std::vector<float> c; { Engine e; e.prepare (SR); Params p; p.semitones = 7; p.weight = 1.0f; p.punch = 1.0f; e.set (p); std::vector<float> L ((size_t) N), R; for (int i = 0; i < N; ++i) L[(size_t) i] = 0.3f * (float) std::sin (2 * PI * 110 * i / SR); R = L; run (e, L, R); double A, P; tone (L, N - 16384, 8192, 110 * std::pow (2.0, 7 / 12.0), A, P); check (A > 0.27 && A < 0.33, "pitching up is untouched by Weight and Punch"); }
    }
    std::printf (fails ? "FAILED %d\n" : "ALL OK\n", fails);
    return fails ? 1 : 0;
}
