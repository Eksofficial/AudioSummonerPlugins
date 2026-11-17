// Aether quality metrics (synthetic signals only: these numbers cannot prove a real-voice improvement).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Aether/Source plugins/alternative/Aether/tests/t_quality.cpp
// Add -DOLD_API to measure the 1.1.0 engine (no modes, Body, Formant Tracking or Low Detail).
// Prints, per mode / quality / shift:
//  sine   worst level error over 8 fractional bin positions (dB), hop-rate sideband level (dB re the partial)
//  phase  frame-to-frame phase jitter of a steady partial (degrees RMS)
//  harm   110 / 220 Hz harmonic tones (1/n, formant filtered): mean harmonic error against an ideal tape-shifted
//         reference (dB), harmonics lost (> 10 dB down), ghost tones between harmonics (dB re the harmonics), RMS change
//  noise  the same plus white noise at -30 dB: valley level against the input's (dB), Body off / on
//  vib    the same plus 5 Hz vibrato (1 %): energy near the shifted harmonics (%), RMS change
//  chord  three notes: worst pitch error (cents), energy near the targets (%)
//  click  click train: mean peak (in 0.8), 50 % width (samples), energy within +-48 samples of the peak (%)
//  anti   L = -R with Stereo Link: output RMS against input (dB)
//  formant 250 Hz voice with Keep Formants: ripple of the harmonic levels about the true envelope (dB RMS)
//  cpu    % of one core per mode / quality
#include "AetherEngine.h"
#include <chrono>
#include <complex>
#include <cstdio>
#include <random>
#include <string>
using namespace aether;
using cd = std::complex<double>;
static const double SR = 48000.0, PI = 3.14159265358979;
static const int LEN = 48000 * 3, A0 = 48000 * 2, WN = 8192;
static int fails = 0;
static void check (bool ok, const char* w) { if (! ok) { std::printf ("FAIL %s\n", w); ++fails; } }

struct Cfg { int mode = 0, q = 1; bool low = false, ftrack = false; float body = 0.0f; };
static const char* modeName (int m) { return m == 0 ? "Spectral" : m == 1 ? "Voice" : "PSOLA"; }

static Params params (const Cfg& c, float st)
{
    Params p; p.semitones = st; p.quality = c.q; p.tonalityHz = 20000.0f;
#ifndef OLD_API
    p.mode = c.mode; p.lowDetail = c.low; p.formantTrack = c.ftrack; p.body = c.body;
#endif
    return p;
}
static bool g_bad = false;
static void run (const Params& p, std::vector<float>& L, std::vector<float>& R)
{
    Engine e; e.prepare (SR); e.set (p);
    for (size_t i = 0; i < L.size(); ++i)
    {
        float a, b; e.process (L[i], R[i], a, b);
        if (! std::isfinite (a) || ! std::isfinite (b) || std::fabs (a) > 4.0f || std::fabs (b) > 4.0f) g_bad = true;
        L[i] = a; R[i] = b;
    }
}
static cd tone (const std::vector<float>& x, int a, int n, double f)
{
    double re = 0, im = 0, ws = 0;
    for (int i = 0; i < n; ++i) { const double w = 0.5 - 0.5 * std::cos (2 * PI * i / n); const double p = 2 * PI * f * (a + i) / SR; re += w * x[(size_t) (a + i)] * std::cos (p); im -= w * x[(size_t) (a + i)] * std::sin (p); ws += w; }
    return cd (re, im) * (2.0 / ws);
}
static double db (double x) { return 20.0 * std::log10 (std::max (x, 1e-12)); }
static double rms (const std::vector<float>& x, int a, int n) { double s = 0; for (int i = a; i < a + n; ++i) s += (double) x[(size_t) i] * x[(size_t) i]; return std::sqrt (s / n); }
static double formantEnv (double f) { return 0.12 + std::exp (-std::pow ((f - 700) / 160, 2)) + 0.7 * std::exp (-std::pow ((f - 1200) / 220, 2)) + 0.35 * std::exp (-std::pow ((f - 2600) / 320, 2)); }

// harmonic tone: amplitudes a_n = env(n f0) / n (or flat), random phases, optional vibrato and noise
static std::vector<double> amps;
static void harmonic (std::vector<float>& x, double f0, bool overN, double vib, double noiseDb, unsigned seed = 5, bool pulse = false)
{
    std::mt19937 g (seed); std::uniform_real_distribution<double> u (0, 2 * PI); std::normal_distribution<double> nd (0, 1);
    const int H = (int) (4000.0 / f0);
    amps.assign ((size_t) H + 1, 0.0); std::vector<double> ph ((size_t) H + 1);
    double norm = 0;
    for (int h = 1; h <= H; ++h) { amps[(size_t) h] = formantEnv (h * f0) / (overN ? h : 1); ph[(size_t) h] = pulse ? PI / 2 : u (g); norm += amps[(size_t) h] * amps[(size_t) h] * 0.5; }
    const double sc = 0.2 / std::sqrt (norm);   // RMS 0.2
    for (auto& a : amps) a *= sc;
    x.assign ((size_t) LEN, 0.0f);
    double phase = 0;
    for (int i = 0; i < LEN; ++i)
    {
        const double f = f0 * (1.0 + vib * std::sin (2 * PI * 5.0 * i / SR));
        phase += 2 * PI * f / SR;
        double s = 0; for (int h = 1; h <= H; ++h) s += amps[(size_t) h] * std::sin (h * phase + ph[(size_t) h]);
        if (noiseDb > -200) s += 0.2 * std::pow (10.0, noiseDb / 20) * nd (g);
        x[(size_t) i] = (float) s;
    }
}

struct Harm { double err = 0, ghost = 0, rmsDb = 0; int lost = 0; };
static Harm harmMetric (const std::vector<float>& in, const std::vector<float>& out, double f0, double ratio)
{
    Harm m; double mx = 0; for (double a : amps) mx = std::max (mx, a);
    double eh = 0, eg = 0; int n = 0;
    for (int h = 1; h < (int) amps.size(); ++h)
    {
        const double ft = h * f0 * ratio; if (ft > 20000) break;
        const double got = std::abs (tone (out, A0, WN, ft));
        eh += got * got;
        eg += std::norm (tone (out, A0, WN, ft + 0.5 * f0 * ratio));
        if (amps[(size_t) h] < mx * 0.01) continue;
        const double e = db (got / amps[(size_t) h]); m.err += std::fabs (e); ++n; if (e < -10) ++m.lost;
    }
    m.err /= std::max (1, n); m.ghost = 10 * std::log10 (std::max (eg, 1e-20) / std::max (eh, 1e-20));
    m.rmsDb = db (rms (out, A0, WN) / rms (in, A0, WN));
    return m;
}

int main (int argc, char** argv)
{
    const bool quick = argc > 1 && std::string (argv[1]) == "quick";
    const float shifts[5] = { 7, 12, 19, -5, -12 };
#ifdef OLD_API
    std::vector<Cfg> cfgs = { { 0, 0 }, { 0, 1 }, { 0, 2 } };
    std::printf ("=== Aether 1.1.0 engine ===\n");
#else
    std::vector<Cfg> cfgs;
    for (int m = 0; m < 3; ++m) for (int q = 0; q < 3; ++q) { Cfg c; c.mode = m; c.q = q; cfgs.push_back (c); if (m < 2 && ! quick) { c.low = true; cfgs.push_back (c); } if (m == 2) break; }
    std::printf ("=== Aether 1.2.0 engine ===\n");
#endif
    auto label = [] (const Cfg& c) { char b[64]; std::snprintf (b, sizeof b, "%-8s q%d%s", modeName (c.mode), c.q, c.low ? " low" : c.mode == 2 ? "    " : "    "); return std::string (b); };
    std::printf ("shifts: +7 +12 +19 -5 -12 st\n");

    // 1. fractional-bin sines: level error and hop-rate sidebands; phase jitter
    std::printf ("\n[sine] worst level error over 8 fractional bin positions (dB) | sideband at +-sr/hop (dB) | phase jitter (deg RMS)\n");
    for (const auto& c : cfgs)
    {
        if (c.mode == 1) continue;   // a sine is no voice
        std::printf ("%s", label (c).c_str());
        const int hopQ = c.q == 0 ? 256 : 512;
        double worstLv = 0, sbAll = 0, jit = 0; int ns = 0;
        for (float st : shifts)
        {
            const double ratio = std::pow (2.0, st / 12.0);
            double wl = 0, sb = 0;
            for (int j = 0; j < (quick ? 3 : 8); ++j)
            {
                const double f = 440.0 + j * (SR / 2048.0) / 8.0;
                std::vector<float> L ((size_t) LEN), R; for (int i = 0; i < LEN; ++i) L[(size_t) i] = 0.4f * (float) std::sin (2 * PI * f * i / SR); R = L;
                run (params (c, st), L, R);
                const double ft = f * ratio, a = std::abs (tone (L, A0, WN, ft));
                wl = std::max (wl, std::fabs (db (a / 0.4)));
                const double s1 = std::max (std::abs (tone (L, A0, WN, ft + SR / hopQ)), std::abs (tone (L, A0, WN, ft - SR / hopQ)));
                sb = std::max (sb, s1 / a);
                if (j == 3)
                {
                    // phase of the partial in windows 512 apart, against a straight line
                    std::vector<double> ph; for (int w = 0; w < 40; ++w) ph.push_back (std::arg (tone (L, A0 - 30000 + w * 512, 2048, ft)));
                    double sq = 0; int k = 0;
                    for (size_t w = 2; w < ph.size(); ++w) { double d2 = ph[w] - 2 * ph[w - 1] + ph[w - 2]; while (d2 > PI) d2 -= 2 * PI; while (d2 < -PI) d2 += 2 * PI; sq += d2 * d2; ++k; }
                    jit += std::sqrt (sq / k) * 180 / PI / std::sqrt (6.0); ++ns;
                }
            }
            worstLv = std::max (worstLv, wl); sbAll = std::max (sbAll, sb);
            std::printf ("  %5.2f|%5.0f", wl, db (sb));
        }
        std::printf ("   worst %.2f dB, sideband %.0f dB, jitter %.2f deg\n", worstLv, db (sbAll), jit / ns);
    }

    // 2. harmonic tones 110 / 220 Hz, 1/n with formants, against the tape-shifted ideal
    for (double f0 : { 110.0, 220.0 })
    {
        std::printf ("\n[harm %.0f Hz] mean harmonic error dB / lost / ghosts dB / RMS change dB\n", f0);
        std::vector<float> in; harmonic (in, f0, true, 0.0, -300);
        const auto keep = amps;
        for (const auto& c : cfgs)
        {
            std::printf ("%s", label (c).c_str());
            double worstRms = 0;
            for (float st : shifts)
            {
                std::vector<float> L = in, R = in; run (params (c, st), L, R);
                amps = keep;
                const Harm m = harmMetric (in, L, f0, std::pow (2.0, st / 12.0));
                worstRms = std::max (worstRms, std::fabs (m.rmsDb));
                std::printf ("  %4.1f/%d/%4.0f/%+4.1f", m.err, m.lost, m.ghost, m.rmsDb);
            }
            std::printf ("\n");
#ifndef OLD_API
            if (c.mode != 2) check (worstRms < 1.5, "harmonic tone RMS within 1.5 dB (Spectral, Voice)");
#endif
        }
    }

    // 3. noise valleys (Body), and vibrato
    {
        std::printf ("\n[noise] 110 Hz + white noise at -30 dB: valley level out - in (dB), +7 / +12 / +19 st\n");
        std::vector<float> in; harmonic (in, 110.0, true, 0.0, -30.0);
        auto valley = [&] (const std::vector<float>& x, double f0) { double s = 0; int n = 0; for (int h = 2; h * f0 < 3500; ++h) { s += std::norm (tone (x, A0, WN, (h + 0.5) * f0)); ++n; } return 10 * std::log10 (s / n); };
        const double vin = valley (in, 110.0);
        std::vector<Cfg> vc;
#ifdef OLD_API
        vc = { { 0, 1 } };
#else
        for (float b : { 0.0f, 0.5f, 1.0f }) for (int m = 0; m < 2; ++m) { Cfg c; c.mode = m; c.body = b; vc.push_back (c); }
#endif
        for (const auto& c : vc)
        {
            std::printf ("%s body %3.0f%%", label (c).c_str(), c.body * 100);
            for (float st : { 7.0f, 12.0f, 19.0f })
            {
                std::vector<float> L = in, R = in; run (params (c, st), L, R);
                const double r = std::pow (2.0, st / 12.0);
                std::printf ("  %+5.1f (rms %+4.1f)", valley (L, 110.0 * r) - vin, db (rms (L, A0, WN) / rms (in, A0, WN)));
            }
            // and on the clean tone: Body must not add ghosts where there is no noise
            std::vector<float> cl; harmonic (cl, 110.0, true, 0.0, -300); const auto keep = amps;
            std::vector<float> L = cl, R = cl; run (params (c, 12.0f), L, R); amps = keep;
            std::printf ("   clean +12: ghosts %4.0f dB", harmMetric (cl, L, 110.0, 2.0).ghost);
            std::printf ("\n");
        }
        std::printf ("\n[vib] 110 Hz + noise -30 dB + 5 Hz vibrato: energy within the shifted harmonics' vibrato band (%%) / RMS change (dB)\n");
        std::vector<float> vin2; harmonic (vin2, 110.0, true, 0.01, -30.0);
        for (const auto& c : cfgs)
        {
            if (c.low) continue;
            std::printf ("%s", label (c).c_str());
            for (float st : shifts)
            {
                std::vector<float> L = vin2, R = vin2; run (params (c, st), L, R);
                const double r = std::pow (2.0, st / 12.0);
                double near = 0, tot = 0;
                for (double f = 50; f < 9000; f += 3.0) { const double e = std::norm (tone (L, A0, WN, f)); tot += e; const double h = std::round (f / (110 * r)); if (h >= 1 && std::fabs (f - h * 110 * r) < 0.012 * h * 110 * r + 8) near += e; }
                std::printf ("  %5.1f/%+4.1f", 100 * near / tot, db (rms (L, A0, WN) / rms (vin2, A0, WN)));
            }
            std::printf ("\n");
        }
    }

    // 3b. a harder voice: 140 Hz, 3 % vibrato at 6 Hz, noise at -15 dB (where locking the harmonics should matter)
    {
        std::printf ("\n[voice-stress] 140 Hz, 3 %% vibrato, noise -15 dB: energy within the shifted harmonics' band (%%) / RMS change (dB)\n");
        std::vector<float> vin3; harmonic (vin3, 140.0, true, 0.03, -15.0, 9);
        for (const auto& c : cfgs)
        {
            if (c.low || c.q == 2) continue;
            std::printf ("%s", label (c).c_str());
            for (float st : shifts)
            {
                std::vector<float> L = vin3, R = vin3; run (params (c, st), L, R);
                const double r = std::pow (2.0, st / 12.0);
                double near = 0, tot = 0;
                for (double f = 50; f < 6000; f += 3.0) { const double e = std::norm (tone (L, A0, WN, f)); tot += e; const double h = std::round (f / (140 * r)); if (h >= 1 && std::fabs (f - h * 140 * r) < 0.035 * h * 140 * r + 8) near += e; }
                std::printf ("  %5.1f/%+4.1f", 100 * near / tot, db (rms (L, A0, WN) / rms (vin3, A0, WN)));
            }
            std::printf ("\n");
        }
        // reference: the same measure on the input itself, at its own pitch
        double near = 0, tot = 0;
        for (double f = 50; f < 6000; f += 3.0) { const double e = std::norm (tone (vin3, A0, WN, f)); tot += e; const double h = std::round (f / 140); if (h >= 1 && std::fabs (f - h * 140) < 0.035 * h * 140 + 8) near += e; }
        std::printf ("input            %5.1f\n", 100 * near / tot);
    }

    // 4. chord
    {
        std::printf ("\n[chord] G3 B3 D4: worst pitch error (cents) / energy within +-10 Hz of the targets (%%)\n");
        const double f[3] = { 196.0, 246.94, 293.66 };
        std::vector<float> in ((size_t) LEN); for (int i = 0; i < LEN; ++i) { double s = 0; for (double q : f) s += 0.18 * std::sin (2 * PI * q * i / SR + q); in[(size_t) i] = (float) s; }
        for (const auto& c : cfgs)
        {
            if (c.mode != 0 && (c.q != 2 || c.low)) continue;   // Voice and PSOLA: one row each (Voice falls back on a chord; PSOLA is for one voice)
            std::printf ("%s", label (c).c_str());
            for (float st : shifts)
            {
                std::vector<float> L = in, R = in; run (params (c, st), L, R);
                const double r = std::pow (2.0, st / 12.0);
                double worst = 0, near = 0, tot = 0;
                for (double q : f)
                {
                    const double w = q * r; double best = 0, bf = w;
                    for (double x = w - 6; x < w + 6; x += 0.25) { const double a = std::abs (tone (L, A0, WN, x)); if (a > best) { best = a; bf = x; } }
                    worst = std::max (worst, std::fabs (1200 * std::log2 (bf / w)));
                }
                for (double x = 40; x < 4000; x += 2.0) { const double e = std::norm (tone (L, A0, WN, x)); tot += e; for (double q : f) if (std::fabs (x - q * r) < 10) near += e; }
                std::printf ("  %5.1f/%5.1f", worst, 100 * near / tot);
            }
            std::printf ("\n");
        }
    }

    // 5. click train
    {
        std::printf ("\n[click] click train: mean peak (in 0.8) / 50%% width (samples) / energy within +-48 samples (%%)\n");
        std::vector<float> in ((size_t) LEN, 0.0f); for (int i = 4800; i < LEN; i += 9600) in[(size_t) i] = 0.8f;
        for (const auto& c : cfgs)
        {
            if (c.mode == 1) continue;
            std::printf ("%s", label (c).c_str());
            for (float st : shifts)
            {
                std::vector<float> L = in, R = in; run (params (c, st), L, R);
                double pk = 0, wid = 0, conc = 0; int n = 0;
                for (int s = 48000; s + 9600 < LEN; s += 9600)
                {
                    int bi = s; for (int i = s; i < s + 9600; ++i) if (std::fabs (L[(size_t) i]) > std::fabs (L[(size_t) bi])) bi = i;
                    const float p = std::fabs (L[(size_t) bi]); int w = 0; double e1 = 0, e2 = 0;
                    for (int i = std::max (s, bi - 2400); i < std::min (s + 9600, bi + 2400); ++i) { const double v = L[(size_t) i]; e2 += v * v; if (std::abs (i - bi) <= 48) e1 += v * v; if (std::fabs (v) > 0.5 * p) ++w; }
                    pk += p; wid += w; conc += e1 / std::max (e2, 1e-20); ++n;
                }
                std::printf ("  %4.2f/%3.0f/%3.0f", pk / n, wid / n, 100 * conc / n);
            }
            std::printf ("\n");
        }
    }

    // 6. anti-phase stereo with Link
    {
        std::printf ("\n[anti] L = -R, Stereo Link on: output RMS against input (dB), and R + L residue (dB)\n");
        std::vector<float> in; harmonic (in, 220.0, true, 0.0, -300);
        for (const auto& c : cfgs)
        {
            if (c.low) continue;
            std::printf ("%s", label (c).c_str());
            for (float st : shifts)
            {
                std::vector<float> L = in, R = in; for (auto& v : R) v = -v;
                run (params (c, st), L, R);
                std::vector<float> S ((size_t) LEN); for (int i = 0; i < LEN; ++i) S[(size_t) i] = L[(size_t) i] + R[(size_t) i];
                std::printf ("  %+6.1f/%5.0f", db (rms (L, A0, WN) / rms (in, A0, WN)), db (rms (S, A0, WN) / rms (in, A0, WN)));
            }
            std::printf ("\n");
        }
    }

    // 7. formant ripple with Keep Formants at 250 Hz
    {
        std::printf ("\n[formant] 250 Hz pulse-train voice, Keep Formants: harmonic levels about the true envelope, ripple (dB RMS) / mean offset (dB)\n");
        std::vector<float> in; harmonic (in, 250.0, false, 0.0, -300, 5, true);
        const int H = (int) amps.size() - 1;
        const double a1 = amps[1] / formantEnv (250.0);   // level per unit of envelope
        std::vector<Cfg> fc;
#ifdef OLD_API
        fc = { { 0, 0 }, { 0, 1 }, { 0, 2 } };
#else
        for (int m = 0; m < 3; ++m) for (int ft = 0; ft < 2; ++ft) { if (m == 2 && ft) continue; Cfg c; c.mode = m; c.ftrack = ft != 0; fc.push_back (c); }
#endif
        for (const auto& c : fc)
        {
            std::printf ("%s%s", label (c).c_str(), c.ftrack ? " track" : "      ");
            for (float st : shifts)
            {
                Params p = params (c, st); p.formantLock = true;
                std::vector<float> L = in, R = in; run (p, L, R);
                const double r = std::pow (2.0, st / 12.0);
                std::vector<double> dv;
                for (int h = 1; h * 250 * r < 5000; ++h) { const double f = h * 250 * r; if (f < 200 || f > H * 250.0 || f / r > H * 250.0) continue; dv.push_back (db (std::abs (tone (L, A0, WN, f)) / (a1 * formantEnv (f)))); }
                double mean = 0; for (double v : dv) mean += v; mean /= std::max<size_t> (1, dv.size());
                double sd = 0; for (double v : dv) sd += (v - mean) * (v - mean); sd = std::sqrt (sd / std::max<size_t> (1, dv.size()));
                std::printf ("  %4.1f/%+5.1f", sd, mean);
            }
            std::printf ("\n");
        }
    }

    // 8. 0 st is the input delayed, bit for bit, in every mode; CPU
    {
        std::printf ("\n[unity and cpu]\n");
        std::mt19937 g (3); std::uniform_real_distribution<float> u (-0.3f, 0.3f);
        std::vector<float> noise ((size_t) LEN); for (auto& v : noise) v = u (g);
        std::vector<float> voice; harmonic (voice, 160.0, true, 0.01, -30.0);
        for (const auto& c : cfgs)
        {
            Engine e; e.prepare (SR); e.set (params (c, 0.0f));
            double maxd = 0; const int d = e.latency();
            std::vector<float> L = noise, R = noise;
            for (int i = 0; i < LEN; ++i) { float a, b; e.process (L[(size_t) i], R[(size_t) i], a, b); if (i >= d) maxd = std::max (maxd, (double) std::fabs (a - noise[(size_t) (i - d)])); }
            Params p = params (c, 7.0f); p.formantLock = true; p.formant = 2.0f;
#ifndef OLD_API
            p.body = 0.5f;
#endif
            Engine e2; e2.prepare (SR); e2.set (p);
            const auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < LEN; ++i) { float a, b; e2.process (voice[(size_t) i], voice[(size_t) i] * 0.9f, a, b); if (! std::isfinite (a) || std::fabs (a) > 4.0f) g_bad = true; }
            const double cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / (LEN / SR) * 100;
            std::printf ("%s latency %5d (%5.1f ms)  0 st max diff %.3g  cpu %.1f%%\n", label (c).c_str(), d, d * 1000.0 / SR, maxd, cpu);
#ifndef OLD_API
            check (maxd == 0.0, "0 st is the input delayed, bit for bit");
            check (cpu < 30.0, "CPU under 30% of a core");
#endif
        }
    }
    check (! g_bad, "no NaN, inf or runaway level in any render");
    std::printf (fails ? "\nFAILED %d\n" : "\nALL OK\n", fails);
    return fails ? 1 : 0;
}
