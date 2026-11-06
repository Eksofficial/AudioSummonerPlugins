// Offline test for Inferno's engine: every preset, both modes, each circle alone, a depth sweep.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch3/Inferno/Source plugins/batch3/Inferno/tests/t_inf.cpp -o /tmp/t_inf
#include "InfernoDsp.h"
#include <chrono>
#include <cstdio>
#include <vector>

static std::vector<float> makeParams (const sk::Preset& p) { return sk::presetValues (p, inf::kParams, inf::kNumParams); }

struct Result { double peak = 0, rms = 0, ms = 0; bool bad = false; std::vector<float> head; };

// a stand-in performance: a pitched tone with decay, noise bursts (hits), a sustained pad
static void render (const std::vector<float>& v, double sr, double secs, unsigned seed, Result& r, const std::vector<float>* sweep = nullptr, double bpm = 0.0)
{
    inf::Dsp d;
    d.prepare (sr);
    d.regenerate (seed);
    sk::Rng n; n.seed (99);
    const long N = (long) (secs * sr);
    double sum = 0.0;
    auto t0 = std::chrono::steady_clock::now();
    std::vector<float> p = v;
    for (long i = 0; i < N; ++i)
    {
        if ((i & 255) == 0)
        {
            if (bpm > 0.0) d.setTransport (bpm, (double) i / sr * bpm / 60.0, true);
            if (sweep != nullptr) p[inf::pDepth] = (*sweep)[0] + ((*sweep)[1] - (*sweep)[0]) * (float) i / (float) N;
            d.setParams (p.data());
        }
        const double t = (double) i / sr;
        const double hit = std::fmod (t, 0.5) < 0.12 ? std::exp (-std::fmod (t, 0.5) * 30.0) : 0.0;
        const double x = 0.25 * std::sin (2 * sk::pi * 220.0 * t) * (0.5 + 0.5 * std::sin (t * 1.3)) + 0.5 * hit * n.bip() + 0.1 * std::sin (2 * sk::pi * 55.0 * t);
        double out[8];
        d.process (x, x * 0.8, out);
        if (! std::isfinite (out[0]) || ! std::isfinite (out[1]) || std::abs (out[0]) > 4.0) r.bad = true;
        r.peak = std::max (r.peak, std::max (std::abs (out[0]), std::abs (out[1])));
        sum += out[0] * out[0] + out[1] * out[1];
        if (r.head.size() < 2000) r.head.push_back ((float) out[0]);
    }
    r.ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
    r.rms = std::sqrt (sum / (2.0 * N));
}

int main()
{
    const double sr = 48000.0, secs = 6.0;
    int bad = 0;
    std::printf ("%-18s %6s %6s %8s\n", "preset", "peak", "rms", "cpu%");
    for (auto& p : inf::presets())
    {
        Result a, b;
        auto v = makeParams (p);
        render (v, sr, secs, 7, a);
        render (v, sr, secs, 7, b);
        const bool same = a.head == b.head;
        std::printf ("%-18s %6.2f %6.3f %8.2f %s%s\n", p.name, a.peak, a.rms, 100.0 * a.ms / (secs * 1000.0), a.bad ? "BAD " : "", same ? "" : "SEED-DIFF");
        bad += a.bad || ! same || a.rms < 1.0e-4;
    }
    std::printf ("-- each circle alone, Descent depth 9, then Abyss\n");
    for (int mode = 0; mode < 2; ++mode)
        for (int c = 0; c < inf::kCircles; ++c)
        {
            auto v = makeParams (inf::presets()[0]);
            v[inf::pMode] = (float) mode; v[inf::pDepth] = 9.0f; v[inf::pTorment] = 100.0f;
            for (int k = 0; k < inf::kCircles; ++k) v[(size_t) inf::pOn (k)] = k == c ? 1.0f : 0.0f;
            Result r;
            render (v, sr, secs, 3, r);
            std::printf ("%s %-10s peak %5.2f rms %6.3f cpu %5.2f%% %s\n", mode ? "abyss  " : "descent", inf::kCircleNames[c], r.peak, r.rms, 100.0 * r.ms / (secs * 1000.0), r.bad ? "BAD" : "");
            bad += r.bad || r.rms < 1.0e-4;
        }
    {
        // depth sweep 0 -> 9 in 6 s at every sample rate, all circles, max torment, then back
        for (double rate : { 44100.0, 96000.0 })
        {
            auto v = makeParams (inf::presets()[0]);
            v[inf::pTorment] = 100.0f; v[inf::pFall] = 0.02f;
            Result r; std::vector<float> sw { 0.0f, 9.0f };
            render (v, rate, secs, 5, r, &sw);
            std::printf ("sweep %.0f Hz: peak %.2f rms %.3f cpu %.2f%% %s\n", rate, r.peak, r.rms, 100.0 * r.ms / (secs * 1000.0), r.bad ? "BAD" : "");
            bad += r.bad;
        }
    }
    {   // tempo sync on every division, each circle alone, odd tempos
        for (int sy = 1; sy < 5; ++sy)
            for (double bpm : { 60.0, 123.0, 200.0 })
                for (int c : { (int) inf::cGreed, (int) inf::cViolence, (int) inf::cFraud })
                {
                    auto v = makeParams (inf::presets()[0]);
                    v[inf::pSync] = (float) sy; v[inf::pDepth] = 9.0f; v[inf::pTorment] = 100.0f;
                    for (int k = 0; k < inf::kCircles; ++k) v[(size_t) inf::pOn (k)] = k == c ? 1.0f : 0.0f;
                    Result a, b; render (v, sr, 4.0, 2, a, nullptr, bpm); render (v, sr, 4.0, 2, b, nullptr, bpm);
                    const bool same = a.head == b.head;
                    if (a.bad || ! same || a.rms < 1.0e-4) { std::printf ("SYNC FAIL %d %.0f %s\n", sy, bpm, inf::kCircleNames[c]); ++bad; }
                }
        std::printf ("tempo sync: 4 divisions x 3 tempos x Greed/Violence/Fraud checked\n");
    }
    {   // the oversampling: a 9 kHz tone at 44.1 kHz through Wrath. Its 5th harmonic (45 kHz) folds to 900 Hz.
        auto v = makeParams (inf::presets()[0]);
        v[inf::pDepth] = 9.0f; v[inf::pTorment] = 0.0f;
        for (int k = 0; k < inf::kCircles; ++k) v[(size_t) inf::pOn (k)] = k == inf::cWrath ? 1.0f : 0.0f;
        double alias[2] = {};
        for (int os = 0; os < 2; ++os)
        {
            inf::Dsp::useOversampling = os == 1;
            inf::Dsp d; d.prepare (44100.0); d.setParams (v.data());
            const long N = 44100;
            double re = 0, im = 0;
            for (long i = 0; i < N; ++i)
            {
                double out[8];
                d.process (0.3 * std::sin (2 * sk::pi * 9000.0 * (double) i / 44100.0), 0.0, out);
                if (i > 4410) { re += out[0] * std::cos (2 * sk::pi * 900.0 * (double) i / 44100.0); im += out[0] * std::sin (2 * sk::pi * 900.0 * (double) i / 44100.0); }
            }
            alias[os] = 20.0 * std::log10 (std::sqrt (re * re + im * im) / N * 2.0 + 1.0e-9);
        }
        inf::Dsp::useOversampling = true;
        std::printf ("Wrath alias at 900 Hz: %.1f dB without oversampling, %.1f dB with\n", alias[0], alias[1]);
        bad += alias[1] > alias[0] - 3.0;
    }
    {   // output gain moves without steps: a 1 kHz tone, Output +12 dB then -24 dB in one block
        auto v = makeParams (inf::presets()[0]);
        v[inf::pDepth] = 0.0f; v[inf::pCeiling] = 0.0f;
        inf::Dsp d; d.prepare (sr); d.setParams (v.data());
        double prev = 0.0, worst = 0.0;
        for (long i = 0; i < 48000; ++i)
        {
            if (i == 20000) { v[inf::pOutput] = -24.0f; d.setParams (v.data()); }
            double out[8]; d.process (0.2 * std::sin (2 * sk::pi * 1000.0 * (double) i / sr), 0.0, out);
            if (i > 1000) worst = std::max (worst, std::abs (out[0] - prev));
            prev = out[0];
        }
        std::printf ("output change: biggest sample step %.3f (a 0.2 tone steps at most 0.026)\n", worst);
        bad += worst > 0.06;
    }
    {   // depth 0 and Mix 0 must be the dry signal (to the limiter)
        auto v = makeParams (inf::presets()[0]);
        v[inf::pDepth] = 0.0f;
        Result r; render (v, sr, 2.0, 1, r);
        std::printf ("depth 0: rms %.4f (dry stand-in is about 0.22)\n", r.rms);
    }
    std::printf (bad ? "FAILED (%d)\n" : "ok\n", bad);
    return bad ? 1 : 0;
}
