// Liturgy 1.22: Tune To, the wavetable voice, vibrato and the finishing tools.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch4/Liturgy/Source plugins/batch4/Liturgy/tests/t_wave.cpp -o <out>
#include <chrono>
#include <cstdio>
#include <memory>
#include <string>
#include "LiturgyDsp.h"
using namespace ltg;

static int fails = 0;
static void check (bool ok, const std::string& what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.c_str()); if (! ok) ++fails; }

// a sung vowel: harmonics of `f` under two formants
static std::vector<float> sung (double sr, double sec, double f, double f1 = 700.0, double f2 = 1150.0)
{
    std::vector<float> a ((size_t) (sec * sr)); double ph = 0.0;
    for (size_t i = 0; i < a.size(); ++i)
    {
        ph += f / sr; ph -= std::floor (ph);
        double s = 0.0;
        for (int h = 1; h * f < 5000.0; ++h)
            s += std::sin (sk::twoPi * ph * h) * (1.0 / (1.0 + std::pow ((h * f - f1) / 120.0, 2.0)) + 0.6 / (1.0 + std::pow ((h * f - f2) / 150.0, 2.0)) + 0.02 / h);
        a[(size_t) i] = (float) (0.15 * s);
    }
    return a;
}
static std::vector<float> hiss (double sr, double sec) { std::vector<float> a ((size_t) (sec * sr)); sk::Rng r; r.seed (5); for (auto& x : a) x = (float) (0.2 * r.bip()); return a; }

struct Res { std::vector<float> L, R; bool finite = true; double peak = 0.0, sec = 0.0; };
static Res run (double sr, const std::vector<float>& in, const std::vector<float>& p, unsigned seed = 7)
{
    auto d = std::make_unique<Dsp>(); d->prepare (sr); d->regenerate (seed); d->setParams (p.data());
    Res r; double o[8];
    const auto t0 = std::chrono::steady_clock::now();
    for (float x : in)
    {
        d->process (x, x, o);
        if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) r.finite = false;
        r.peak = std::max (r.peak, std::max (std::abs (o[0]), std::abs (o[1])));
        r.L.push_back ((float) o[0]); r.R.push_back ((float) o[1]);
    }
    r.sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    return r;
}
static std::vector<float> defaults() { std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def; return v; }
// only the tuned voice: no vocoder, cant, choir, damage or room
static std::vector<float> lead()
{
    auto v = defaults();
    for (int i : { pVocoder, pCant, pChoir, pDepth, pMetal, pCrush, pGlitch, pChamber, pRobot, pSource }) v[(size_t) i] = 0.0f;
    v[pAwakening] = 100.0f; v[pLead] = 100.0f; v[pIntone] = 100.0f;
    return v;
}
static double rms (const std::vector<float>& a, size_t from) { double s = 0; for (size_t i = from; i < a.size(); ++i) s += (double) a[i] * a[i]; return std::sqrt (s / (a.size() - from)); }
// the level of one frequency over the second half
static double tone (const std::vector<float>& a, double sr, double f)
{
    const size_t from = a.size() / 2, n = a.size() - from; double re = 0, im = 0, w = 0;
    for (size_t i = 0; i < n; ++i) { const double h = 0.5 - 0.5 * std::cos (sk::twoPi * i / n), ph = sk::twoPi * f * i / sr; re += h * a[from + i] * std::cos (ph); im += h * a[from + i] * std::sin (ph); w += h; }
    return 2.0 * std::sqrt (re * re + im * im) / w;
}
// the period of the second half, by autocorrelation, between 60 and 500 Hz
static double pitch (const std::vector<float>& a, double sr)
{
    const size_t from = a.size() / 2, n = (size_t) (sr * 0.2);
    std::vector<double> c; int lo = (int) (sr / 500.0), hi = (int) (sr / 60.0); double best = 0;
    for (int t = lo; t <= hi; ++t) { double s = 0; for (size_t i = 0; i < n; ++i) s += (double) a[from + i] * a[from + i + t]; c.push_back (s); best = std::max (best, s); }
    for (size_t k = 1; k + 1 < c.size(); ++k)
        if (c[k] > 0.85 * best && c[k] >= c[k - 1] && c[k] >= c[k + 1])
        {
            const double den = c[k - 1] - 2 * c[k] + c[k + 1];
            return sr / (lo + k + (den != 0.0 ? 0.5 * (c[k - 1] - c[k + 1]) / den : 0.0));
        }
    return 0;
}
static double cents (double a, double b) { return 1200.0 * std::log2 (a / b); }

int main()
{
    const double SR = 48000.0;
    // ---- Tune To: a voice a little sharp of C#3 (140.5 Hz)
    const auto in = sung (SR, 2.0, 141.0);
    struct T { int mode; double hz; const char* name; };
    for (const T t : { T { 1, 138.59, "Chromatic -> C#3" }, T { 2, 146.83, "C Major -> D3" } })
        for (int wave : { 0, 1 })
        {
            auto p = lead(); p[pRoot] = 0; p[pTune] = (float) t.mode; p[pWave] = wave ? 100.0f : 0.0f;
            const double f = pitch (run (SR, in, p).L, SR);
            check (std::abs (cents (f, t.hz)) < 20.0, std::string (t.name) + (wave ? " (wavetable)" : " (your voice)") + ": " + std::to_string (f) + " Hz");
        }
    {
        auto p = lead(); p[pTune] = (float) kTuneOwn;
        for (int i = 0; i < 12; ++i) p[(size_t) (pNote + i)] = i == 4 ? 1.0f : 0.0f;   // E only
        const double f = pitch (run (SR, in, p).L, SR);
        check (std::abs (cents (f, 164.81)) < 20.0, "Own Notes, only E -> E3: " + std::to_string (f) + " Hz");
        p[pNote + 4] = 0.0f;
        const double g = pitch (run (SR, in, p).L, SR);
        check (std::abs (cents (g, 141.0)) < 20.0, "Own Notes, every note off -> not tuned: " + std::to_string (g) + " Hz");
    }

    // ---- the wavetable voice keeps the vowel: two vowels, same note, each formant pair where it belongs
    for (int table = 0; table < kWaveTables; ++table)
    {
        auto p = lead(); p[pTune] = 1; p[pWave] = 100.0f; p[pTable] = (float) table; p[pWavePos] = 50.0f;
        const auto a = run (SR, sung (SR, 1.5, 138.6, 700, 1150), p), b = run (SR, sung (SR, 1.5, 138.6, 300, 2300), p);
        auto band = [&] (const Res& r, double lo, double hi) { double s = 0; for (int h = 1; h < 40; ++h) { const double f = h * 138.59; if (f >= lo && f < hi) s += std::pow (tone (r.L, SR, f), 2.0); } return std::sqrt (s); };
        const double ah = band (a, 550, 900) / (band (a, 200, 420) + 1e-9), oo = band (b, 550, 900) / (band (b, 200, 420) + 1e-9);
        check (a.finite && b.finite && ah > 2.0 * oo, std::string (kTables[table]) + ": the two vowels stay apart (700 Hz against 300 Hz, " + std::to_string (ah) + " and " + std::to_string (oo) + ")");
        const double db = 20 * std::log10 (rms (a.L, a.L.size() / 2) / rms (run (SR, sung (SR, 1.5, 138.6, 700, 1150), lead()).L, a.L.size() / 2));
        check (std::abs (db) < 4.0, std::string (kTables[table]) + ": level against your tuned voice " + std::to_string (db) + " dB");
        for (double pos : { 0.0, 100.0 }) for (double f : { 75.0, 600.0 })
        {
            p[pWavePos] = (float) pos; p[pWaveFm] = 100.0f;
            const auto r = run (SR, sung (SR, 0.6, f), p);
            if (! r.finite || r.peak > 1.0) check (false, std::string (kTables[table]) + " extreme at " + std::to_string (f));
        }
    }
    {   // consonants: with no pitch, the wavetable voice passes your own sound
        auto p = lead(); const auto a = run (SR, hiss (SR, 1.0), p); p[pWave] = 100.0f; const auto b = run (SR, hiss (SR, 1.0), p);
        double d = 0; for (size_t i = a.L.size() / 2; i < a.L.size(); ++i) d = std::max (d, (double) std::abs (a.L[i] - b.L[i]));
        check (d < 0.02, "noise (a consonant) sounds the same with Wave on: largest difference " + std::to_string (d));
    }

    // ---- other sample rates
    for (double sr : { 44100.0, 96000.0 })
    {
        auto p = lead(); p[pTune] = 1; p[pWave] = 100.0f;
        const auto r = run (sr, sung (sr, 1.5, 141.0), p);
        const double f = pitch (r.L, sr);
        check (r.finite && std::abs (cents (f, 138.59)) < 20.0, std::to_string ((int) sr) + " Hz: on C#3, " + std::to_string (f));
    }

    // ---- vibrato moves the note
    {
        auto p = lead(); p[pTune] = 1; p[pWave] = 100.0f;
        const auto a = run (SR, in, p); p[pVibrato] = 100.0f; p[pVibRate] = 6.0f; const auto b = run (SR, in, p);
        const double x = tone (a.L, SR, 5 * 138.59), y = tone (b.L, SR, 5 * 138.59);
        check (b.finite && y < 0.6 * x, "Vibrato smears the 5th harmonic: " + std::to_string (y / x));
    }

    // ---- finishing
    {
        auto p = lead(); const auto n = hiss (SR, 1.5); const auto v = sung (SR, 1.5, 141.0, 300, 2300);
        const auto dry = run (SR, n, p);
        auto q = p; q[pHighCut] = 2000.0f; check (tone (run (SR, n, q).L, SR, 10000) < 0.15 * tone (dry.L, SR, 10000), "High Cut 2 kHz takes 10 kHz away");
        q = p; q[pLowCut] = 800.0f; check (tone (run (SR, v, q).L, SR, 138.59) < 0.1 * tone (run (SR, v, p).L, SR, 138.59), "Low Cut 800 Hz takes the fundamental away");
        q = p; q[pDeEss] = 100.0f; const auto de = run (SR, n, q); const double db = 20 * std::log10 (rms (de.L, de.L.size() / 2) / rms (dry.L, dry.L.size() / 2));
        check (db < -3.0, "De-ess 100 turns hiss down: " + std::to_string (db) + " dB");
        const double dv = 20 * std::log10 (rms (run (SR, sung (SR, 1.5, 141.0), q).L, (size_t) SR / 2) / rms (run (SR, sung (SR, 1.5, 141.0), p).L, (size_t) SR / 2));
        check (std::abs (dv) < 1.5, "De-ess 100 leaves a vowel alone: " + std::to_string (dv) + " dB");
        q = p; q[pWiden] = 100.0f; const auto w = run (SR, v, q);
        double diff = 0; for (size_t i = w.L.size() / 2; i < w.L.size(); ++i) diff += std::abs (w.L[i] - w.R[i]);
        check (w.finite && diff / (w.L.size() / 2) > 0.005, "Widen makes left and right differ");
        q = p; q[pClean] = -20.0f; auto quiet = v; for (auto& x : quiet) x *= 0.02f;
        check (rms (run (SR, quiet, q).L, quiet.size() / 2) < 0.05 * rms (run (SR, quiet, p).L, quiet.size() / 2), "Clean Gate -20 dB silences a quiet input");
        q = p; q[pClean] = -60.0f;
        check (std::abs (20 * std::log10 (rms (run (SR, v, q).L, v.size() / 2) / rms (run (SR, v, p).L, v.size() / 2))) < 0.5, "Clean Gate -60 dB lets a loud input through");
    }

    // ---- new presets: finite, audible, repeatable, CPU
    {
        const auto v = sung (SR, 3.0, 131.0);
        bool mine = false;
        for (const auto& pr : presets())
        {
            mine = mine || std::string (pr.name) == "Glass Android";
            if (! mine) continue;
            const auto p = sk::presetValues (pr, kParams, kNumParams);
            const auto a = run (SR, v, p), b = run (SR, v, p);
            const double db = 20 * std::log10 (rms (a.L, v.size() / 3) / rms (v, v.size() / 3) + 1e-9);
            check (a.finite && a.peak <= 1.0 && a.L == b.L && db > -12.0 && db < 6.0,
                   std::string (pr.name) + ": " + std::to_string (db) + " dB against the input, " + std::to_string (100.0 * a.sec / 3.0) + " % of a core");
        }
        check (mine, "the new presets were found");
    }
    std::printf ("%s (%d failures)\n", fails ? "SOME CHECKS FAILED" : "ALL OK", fails);
    return fails ? 1 : 0;
}
