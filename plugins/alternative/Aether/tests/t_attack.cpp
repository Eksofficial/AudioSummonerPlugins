// Aether 1.6.0 checks: the time-domain attack pass-through and the steadier pitch tracker / formant gain.
// Synthetic signals only: these numbers cannot say a real voice or a real drum sounds better.
// g++ -std=c++17 -O2 -I plugins/alternative/Aether/Source plugins/alternative/Aether/tests/t_attack.cpp
// Add -DOLD_API and -I <dir with the 1.5.7 AetherEngine.h> (first) to measure the old engine for comparison.
#include "AetherEngine.h"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>
using namespace aether;
static const double SR = 48000.0, PI = 3.14159265358979;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }

// ---- attack ---------------------------------------------------------------------------------------------
// a hit: 60 Hz thump + noise burst, fast attack, ~25 ms decay; peak about 0.8
static void addHit (std::vector<float>& x, int at, std::mt19937& g)
{
    std::normal_distribution<double> nd (0, 1);
    for (int i = 0; i < 3000 && at + i < (int) x.size(); ++i)
    {
        const double t = i / SR, e = std::exp (-t / 0.012) * (1.0 - std::exp (-t / 0.0002));
        x[(size_t) (at + i)] += (float) (e * (0.5 * std::sin (2 * PI * 60 * t) + 0.35 * nd (g)));
    }
}
static void addBurst (std::vector<float>& x, int at, std::mt19937& g)
{
    std::normal_distribution<double> nd (0, 1);
    for (int i = 0; i < 1500 && at + i < (int) x.size(); ++i) { const double t = i / SR; x[(size_t) (at + i)] += (float) (0.5 * nd (g) * std::exp (-t / 0.008) * std::min (1.0, i / 4.0)); }
}
struct Atk { double peak = 0, rise = 0, pre = 0, late = 0; };
// the hit at input sample 'at' in the output (latency L): peak, 10-90 % rise of a 0.25 ms smoothed envelope (samples),
// the loudest thing in the 20 ms before the hit (dB re the peak: pre-echo), and where the 50 % point sits against the input's (samples)
static Atk measure (const std::vector<float>& y, int at, int L)
{
    Atk a; const int c = at + L;
    std::vector<double> env ((size_t) 900); double s = 0; const double al = 1.0 - std::exp (-1.0 / (0.00025 * SR));
    for (int i = 0; i < 900; ++i) { s += al * (std::fabs (y[(size_t) (c - 300 + i)]) - s); env[(size_t) i] = s; }
    for (double v : env) a.peak = std::max (a.peak, v);
    int i10 = -1, i50 = -1, i90 = -1;
    for (int i = 0; i < 900; ++i) { if (i10 < 0 && env[(size_t) i] > 0.1 * a.peak) i10 = i; if (i50 < 0 && env[(size_t) i] > 0.5 * a.peak) i50 = i; if (i90 < 0 && env[(size_t) i] > 0.9 * a.peak) i90 = i; }
    a.rise = i10 >= 0 && i90 >= 0 ? i90 - i10 : -1; a.late = i50 - 300;
    double pk = 0; for (int i = c - 960; i < c - 20; ++i) pk = std::max (pk, (double) std::fabs (y[(size_t) i]));
    double hp = 0; for (int i = c - 20; i < c + 600; ++i) hp = std::max (hp, (double) std::fabs (y[(size_t) i]));
    a.pre = 20.0 * std::log10 (std::max (pk, 1e-9) / std::max (hp, 1e-9));
    return a;
}
static std::vector<float> render (const std::vector<float>& in, float st, float attack, int quality, int* onsets = nullptr, int mode = 0)
{
    Engine e; e.prepare (SR);
    Params p; p.semitones = st; p.quality = quality; p.tonalityHz = 20000.0f; p.mode = mode;
#ifndef OLD_API
    p.attack = attack;
#else
    (void) attack;
#endif
    e.set (p);
    std::vector<float> y (in.size()); int base = 0;
    for (size_t i = 0; i < in.size(); ++i) {
#ifndef OLD_API
        if (i == 19200) base = e.onsetCount();   // the first 0.4 s (a start from silence is an onset) is not counted
#endif
        float a, b; e.process (in[i], in[i], a, b); y[i] = a; if (! std::isfinite (a)) { std::printf ("NaN\n"); ++fails; } }
#ifndef OLD_API
    if (onsets) *onsets = e.onsetCount() - (in.size() > 19200 ? base : 0);
#else
    (void) onsets;
#endif
    return y;
}

// ---- tracker --------------------------------------------------------------------------------------------
struct Seg { double t0, t1, f0a, f0b, vib, noiseDb, h1, jit; bool voiced; };
static double truthF0 (const std::vector<Seg>& s, double t, bool& voiced)
{
    for (auto& g : s) if (t >= g.t0 && t < g.t1) { voiced = g.voiced; return g.f0a + (g.f0b - g.f0a) * (t - g.t0) / (g.t1 - g.t0); }
    voiced = false; return 0.0;
}
static std::vector<float> voice (const std::vector<Seg>& segs, double len, unsigned seed, double* trueF = nullptr)
{
    std::mt19937 g (seed); std::normal_distribution<double> nd (0, 1);
    std::vector<float> x ((size_t) (len * SR), 0.0f);
    double phase = 0;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double t = i / SR; double s = 0;
        for (auto& sg : segs) if (t >= sg.t0 && t < sg.t1)
        {
            const double fr = sg.f0a + (sg.f0b - sg.f0a) * (t - sg.t0) / (sg.t1 - sg.t0);
            if (sg.voiced)
            {
                const double f = fr * (1.0 + sg.vib * std::sin (2 * PI * 5.5 * t) + sg.jit * 0.3 * nd (g) * 0.0);
                phase += 2 * PI * f / SR;
                double v = 0; for (int h = 1; h < 24 && h * f < 6000; ++h) { double a = (h == 1 ? sg.h1 : 1.0 / h) * (0.15 + std::exp (-std::pow ((h * f - 700) / 300, 2)) + 0.5 * std::exp (-std::pow ((h * f - 1800) / 500, 2))); v += a * std::sin (h * phase); }
                s += 0.2 * v;
            }
            s += 0.2 * std::pow (10.0, sg.noiseDb / 20.0) * nd (g);
        }
        x[i] = (float) s;
    }
    (void) trueF;
    return x;
}
struct Trk { double covered = 0, octave = 0, off50 = 0, falseV = 0; int flicker = 0; };
static Trk track (const std::vector<float>& in, const std::vector<Seg>& segs, bool invertR, int quality = 1)
{
    Engine e; e.prepare (SR);
    Params p; p.semitones = 3.0f; p.quality = quality; p.mode = 1; p.formantLock = true; e.set (p);
    Trk r; int nv = 0, nTrue = 0, nUn = 0, nFalse = 0, nOct = 0, nOff = 0, nCov = 0; bool prevV = false; double prevT = 0;
    for (size_t i = 0; i < in.size(); ++i)
    {
        float a, b; e.process (in[i], invertR ? -in[i] : in[i], a, b);
        if (i % 48 != 0 || i < 4800) continue;
        const double tNow = i / SR - (640 + 48) / SR;   // the newest estimate looks one longest period back
        bool tv = false; const double f0 = truthF0 (segs, tNow, tv);
        bool edge = false; { bool v1, v2; truthF0 (segs, tNow - 0.03, v1); truthF0 (segs, tNow + 0.03, v2); edge = (v1 != tv) || (v2 != tv); }
        if (edge) { prevV = e.voiceHz() > 0; continue; }
        const double hz = e.voiceHz(); const bool v = hz > 0;
        if (tv) { ++nTrue; if (v) { ++nCov; const double c = 1200.0 * std::log2 (hz / f0); if (std::fabs (c) > 500) { ++nOct; if (getenv ("TRK_DEBUG")) std::printf ("   oct t=%.2f f0=%.0f est=%.0f\n", tNow, f0, hz); } else if (std::fabs (c) > 50) ++nOff; ++nv; } if (prevV && ! v && prevT > 0) ++r.flicker; }
        else { ++nUn; if (v) ++nFalse; }
        prevV = v; prevT = tNow;
    }
    r.covered = 100.0 * nCov / std::max (1, nTrue); r.octave = 100.0 * nOct / std::max (1, nv); r.off50 = 100.0 * nOff / std::max (1, nv); r.falseV = 100.0 * nFalse / std::max (1, nUn);
    return r;
}

int main()
{
    // 1. attack: one hit alone, shifted; the hit's own attack should come through
    {
        std::printf ("[attack] one hit alone, Live (21 ms), 0.25 ms envelope: 10-90%% rise (samples) / 50%% point against the input's (samples) / loudest thing in the 20 ms before it (dB re the hit)\n");
        for (int kind = 0; kind < 2; ++kind)
        {
            std::mt19937 g (3);
            std::vector<float> x ((size_t) (SR * 1.2), 0.0f); const int at = 24000;
            if (kind == 0) addBurst (x, at, g); else addHit (x, at, g);
            Engine probe; probe.prepare (SR); { Params q; q.quality = 0; probe.set (q); } const int L = probe.latency();
            const Atk d = measure (render (x, 0.0f, 0.0f, 0), at, L);
            std::printf (" %s: input delayed:            rise %4.0f  50%% %+5.0f  pre %6.1f dB\n", kind == 0 ? "noise burst" : "thump+noise", d.rise, d.late, d.pre);
            for (float st : { 7.0f, -5.0f })
                for (float atk : { 0.0f, 0.7f, 1.0f })
                {
#ifdef OLD_API
                    if (atk > 0) continue;
#endif
                    const Atk a = measure (render (x, st, atk, 0), at, L);
                    std::printf ("   %+3.0f st attack %.1f:         rise %4.0f  50%% %+5.0f  pre %6.1f dB\n", st, atk, a.rise, a.late, a.pre);
                }
        }
    }
    // 2. detector: hits are found once each, nothing else fires
    {
        std::mt19937 g (4); std::normal_distribution<double> nd (0, 1);
        std::vector<float> loop ((size_t) (SR * 7), 0.0f); int hits = 0;
        for (int b = 0; b < 12; ++b) { addHit (loop, 24000 + b * 22000, g); ++hits; }
        int n = 0; render (loop, 5.0f, 0.7f, 1, &n);
        std::printf ("[detector] drum loop: %d hits in, %d found\n", hits, n);
        // sustained sounds
        std::vector<float> sine ((size_t) (SR * 4), 0), pad = sine, noise = sine, vox = sine, bass = sine;
        for (size_t i = 0; i < sine.size(); ++i)
        {
            const double t = i / SR;
            sine[i] = (float) (0.5 * std::sin (2 * PI * 440 * t));
            bass[i] = (float) (0.6 * std::sin (2 * PI * 41 * t));
            pad[i] = (float) (0.2 * (std::sin (2 * PI * 220 * t) + std::sin (2 * PI * 277.2 * t) + std::sin (2 * PI * 329.6 * t)) * (0.8 + 0.2 * std::sin (2 * PI * 0.5 * t)));
            noise[i] = (float) (0.15 * nd (g));
            const float fade = (float) std::min (1.0, t / 0.2);   // a sustained sound starts with a fade, not a click
            sine[i] *= fade; bass[i] *= fade; pad[i] *= fade; noise[i] *= fade;
        }
        std::vector<Seg> one = { { 0, 4, 150, 150, 0.012, -30, 1.0, 0 } };
        vox = voice (one, 4.0, 7); for (size_t i = 0; i < 9600; ++i) vox[i] *= (float) i / 9600.0f;
        int c[5] = {};
        render (sine, 5, 0.7f, 1, &c[0]); render (pad, 5, 0.7f, 1, &c[1]); render (noise, 5, 0.7f, 1, &c[2]); render (vox, 5, 0.7f, 1, &c[3]); render (bass, 5, 0.7f, 1, &c[4]);
        std::printf ("[detector] false hits on 4 s of: sine %d, pad %d, noise %d, vibrato voice %d, 41 Hz bass %d\n", c[0], c[1], c[2], c[3], c[4]);
#ifndef OLD_API
        check (n == hits, "every hit of a drum loop is found once");
        check (c[0] + c[1] + c[2] + c[3] + c[4] <= 1, "sustained sounds do not fire the detector");
#endif
    }
    // 3. tracker on a hard synthetic voice
    {
        std::vector<Seg> s =
        {
            { 0.0, 0.2, 0, 0, 0, -25, 1, 0, false },
            { 0.2, 1.2, 140, 140, 0.012, -25, 1.0, 0, true },
            { 1.2, 1.3, 0, 0, 0, -22, 1, 0, false },
            { 1.3, 2.5, 140, 210, 0.006, -25, 0.15, 0, true },    // a glide with a weak fundamental
            { 2.5, 2.6, 0, 0, 0, -22, 1, 0, false },
            { 2.6, 3.8, 330, 330, 0.01, -14, 1.0, 0, true },       // noisy
            { 3.8, 4.0, 0, 0, 0, -22, 1, 0, false },
            { 4.0, 5.2, 100, 100, 0.015, -25, 0.2, 0, true },     // low, weak fundamental
            { 5.2, 5.4, 0, 0, 0, -22, 1, 0, false },
            { 5.4, 6.6, 200, 150, 0.02, -18, 0.5, 0, true },      // a slide down with strong vibrato and noise
            { 6.6, 6.8, 0, 0, 0, -22, 1, 0, false },
        };
        const auto x = voice (s, 6.8, 11);
        const Trk t = track (x, s, false);
        std::printf ("[tracker] hard synthetic voice: voiced %.1f %% of the voiced time, octave errors %.2f %%, off by > 50 ct %.2f %%, voiced in the gaps %.1f %%, drop-outs %d\n", t.covered, t.octave, t.off50, t.falseV, t.flicker);
        const Trk inv = track (x, s, true);
        std::printf ("[tracker] the same with R = -L: voiced %.1f %%, octave errors %.2f %%\n", inv.covered, inv.octave);
#ifndef OLD_API
        check (t.octave < 1.0 && t.covered > 85.0, "tracker: few octave errors, voiced through the notes");
        check (inv.covered > 85.0, "tracker follows a voice whose channels are out of phase");
#endif
    }
    // 4. formant gain flutter: a voice with vibrato and noise, Keep Formants, +5 st: the level of a band (1.5-2.5 kHz) from 10 ms
    // to the next, as a standard deviation in dB (lower is steadier; the input's own is the floor)
    {
        std::vector<Seg> s = { { 0, 3, 150, 150, 0.01, -22, 1.0, 0, true } };
        const auto x = voice (s, 3.0, 21);
        auto flutter = [&] (const std::vector<float>& y)
        {
            std::vector<double> v;
            for (int a = 24000; a + 1024 < 3 * 48000 - 4800; a += 480)
            {
                double e = 0;
                for (double f = 1500; f <= 2500; f += 40)
                {
                    double re = 0, im = 0; for (int i = 0; i < 1024; ++i) { const double w = 0.5 - 0.5 * std::cos (2 * PI * i / 1024), ph = 2 * PI * f * (a + i) / SR; re += w * y[(size_t) (a + i)] * std::cos (ph); im -= w * y[(size_t) (a + i)] * std::sin (ph); }
                    e += re * re + im * im;
                }
                v.push_back (10.0 * std::log10 (e + 1e-12));
            }
            double m = 0, q = 0; for (size_t i = 1; i < v.size(); ++i) { const double d = v[i] - v[i - 1]; m += d; q += d * d; }
            const double n = (double) v.size() - 1; return std::sqrt (q / n - (m / n) * (m / n));
        };
        double fin = flutter (x);
        for (int q : { 0, 1 })
        {
            Engine e; e.prepare (SR); Params p; p.semitones = 5.0f; p.quality = q; p.formantLock = true; p.tonalityHz = 20000.0f; e.set (p);
            std::vector<float> y (x.size()); for (size_t i = 0; i < x.size(); ++i) { float a, b; e.process (x[i], x[i], a, b); y[i] = a; }
            std::printf ("[formant] band level change per 10 ms (std dB), %s: input %.2f, output %.2f\n", q == 0 ? "Live" : "Balanced", fin, flutter (y));
        }
    }
    std::printf (fails ? "FAILED\n" : "ALL OK\n");
    return fails;
}
