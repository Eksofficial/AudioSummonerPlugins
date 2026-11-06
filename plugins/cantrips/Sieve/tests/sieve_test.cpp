// Offline test for the Sieve engine (plain C++, no JUCE).
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips/Sieve/Source plugins/cantrips/Sieve/tests/sieve_test.cpp -o sieve_test && ./sieve_test
// Checks: neutral = input delayed, a muddy hump and a harsh resonance come down, other bands stay,
// attacks get sharper, Mono Below folds the sides, loudness matches, Hear Removed, Heat, every preset,
// sample rates, extreme settings, bit-identical repeats and CPU.

#include "SieveDsp.h"
#include <chrono>
#include <cstdio>
#include <functional>
#include <string>

using namespace siv;
static const double SR = 48000.0;

static std::vector<float> defaults() { std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def; return v; }
static std::vector<float> zeros() { auto v = defaults(); v[pClean] = v[pPunch] = v[pPresence] = v[pHeat] = v[pMonoBelow] = v[pNarrow] = 0; v[pCeiling] = 0; return v; }

struct Res { std::vector<double> l, r; bool nan = false; double ms = 0; };
static Res render (const std::vector<double>& inL, const std::vector<double>& inR, const std::vector<float>& p, double sr = SR)
{
    Dsp d; d.prepare (sr); d.setParams (p.data());
    Res res; res.l.resize (inL.size()); res.r.resize (inL.size());
    double o[8]; const auto t0 = std::chrono::steady_clock::now();
    for (size_t i = 0; i < inL.size(); ++i)
    {
        d.process (inL[i], inR[i], o);
        if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) res.nan = true;
        res.l[i] = o[0]; res.r[i] = o[1];
    }
    res.ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
    return res;
}

// level (dB) of a signal in [f0,f1] over [t0,t1] using a Hann-windowed DFT sum
static double bandDb (const std::vector<double>& x, double f0, double f1, double t0, double t1, double sr = SR)
{
    const size_t a = (size_t) (t0 * sr), b = std::min (x.size(), (size_t) (t1 * sr));
    const int n = 1 << 15; double e = 0; int blocks = 0;
    std::vector<double> re ((size_t) n), im ((size_t) n);
    Fft f; f.init (n);
    for (size_t s = a; s + n <= b; s += n / 2)
    {
        for (int i = 0; i < n; ++i) { re[(size_t) i] = x[s + (size_t) i] * (0.5 - 0.5 * std::cos (sk::twoPi * i / n)); im[(size_t) i] = 0; }
        f.run (re.data(), im.data(), false);
        for (int k = (int) (f0 * n / sr); k <= (int) (f1 * n / sr); ++k) e += re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k];
        ++blocks;
    }
    return 10.0 * std::log10 (e / std::max (1, blocks) + 1.0e-30);
}
static double rmsDb (const std::vector<double>& x, size_t a, size_t b)
{ double e = 0; for (size_t i = a; i < b; ++i) e += x[i] * x[i]; return 10.0 * std::log10 (e / (double) (b - a) + 1.0e-30); }

int main()
{
    int fails = 0;
    auto check = [&] (bool ok, const std::string& w) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", w.c_str()); if (! ok) ++fails; };
    const size_t N = (size_t) (6.0 * SR);
    uint32_t seed = 99;
    auto rnd = [&] { seed = seed * 1664525u + 1013904223u; return ((seed >> 8) / 8388608.0) - 1.0; };
    Dsp lat; lat.prepare (SR);
    const size_t L = (size_t) lat.getLatencySamples();

    // pink-ish noise as a neutral "mix"
    auto pinkNoise = [&] (size_t n, double gain)
    {
        std::vector<double> x (n); double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
        for (size_t i = 0; i < n; ++i)
        {
            const double w = rnd();
            b0 = 0.99886 * b0 + w * 0.0555179; b1 = 0.99332 * b1 + w * 0.0750759; b2 = 0.96900 * b2 + w * 0.1538520;
            b3 = 0.86650 * b3 + w * 0.3104856; b4 = 0.55000 * b4 + w * 0.5329522; b5 = -0.7616 * b5 - w * 0.0168980;
            x[i] = (b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362); b6 = w * 0.115926;
        }
        double pk = 0; for (double v : x) pk = std::max (pk, std::abs (v));
        for (auto& v : x) v *= gain / pk;     // gain = the peak level, so the limiter stays out of the way
        return x;
    };
    // noise with an exact spectrum: power 1/f (pink) times a shape in dB(f), random phases; peak normalised to 0.5
    auto shaped = [&] (size_t n, const std::function<double (double)>& dbAt)
    {
        const int M = 1 << 19; std::vector<double> re ((size_t) M, 0.0), im ((size_t) M, 0.0); Fft f; f.init (M);
        for (int k = 1; k < M / 2; ++k)
        {
            const double fr = k * SR / M, mag = std::pow (10.0, dbAt (fr) / 20.0) / std::sqrt (fr), ph = sk::twoPi * (rnd() * 0.5 + 0.5);
            re[(size_t) k] = mag * std::cos (ph); im[(size_t) k] = mag * std::sin (ph);
            re[(size_t) (M - k)] = re[(size_t) k]; im[(size_t) (M - k)] = -im[(size_t) k];
        }
        f.run (re.data(), im.data(), true);
        std::vector<double> x (n); double pk = 0;
        for (size_t i = 0; i < n; ++i) { x[i] = re[i]; pk = std::max (pk, std::abs (x[i])); }
        for (auto& v : x) v *= 0.5 / pk;
        return x;
    };
    // a biquad peak to build problems into noise
    auto peakEq = [&] (std::vector<double> x, double f, double q, double db)
    { sk::Biquad b; b.peaking (SR, f, q, db); for (auto& v : x) v = b.process (v);
      double pk = 0; for (double v : x) pk = std::max (pk, std::abs (v)); for (auto& v : x) v *= 0.5 / pk; return x; };

    // 1. neutral
    {
        auto x = pinkNoise (N, 0.5); auto y = x;
        auto r = render (x, y, zeros());
        double err = 0; for (size_t i = L; i < N; ++i) err = std::max (err, std::abs (r.l[i] - x[i - L]));
        check (err < 1.0e-9, "all controls at zero = the input delayed by the latency (max error " + std::to_string (err) + ")");
        check (! r.nan, "no NaN (neutral)");
    }
    // 2. mud: a +9 dB hump at 280 Hz (broad)
    {
        auto x = shaped (N, [] (double f) { const double o = std::log2 (f / 280.0); return 9.0 * std::exp (-0.5 * o * o / 0.36); });
        auto p = defaults(); p[pClean] = 80; p[pPunch] = 0; p[pPresence] = 0; p[pMonoBelow] = 0; p[pNarrow] = 0; p[pMatch] = 0; p[pCeiling] = 0;
        auto r = render (x, x, p);
        const double hump = bandDb (r.l, 220, 350, 3, 6) - bandDb (x, 220, 350, 3, 6);
        const double low = bandDb (r.l, 700, 1400, 3, 6) - bandDb (x, 700, 1400, 3, 6);
        const double hi = bandDb (r.l, 3000, 6000, 3, 6) - bandDb (x, 3000, 6000, 3, 6);
        std::printf ("      mud hump %.1f dB, 700-1400 Hz %.1f dB, 3-6 kHz %.1f dB\n", hump, low, hi);
        check (hump < -2.8, "a 9 dB mud hump (1.4 octaves wide) comes down by more than 2.8 dB (1.0.0: 2.0)");
        check (std::abs (low) < 1.5 && std::abs (hi) < 1.5, "bands away from the hump stay within 1.5 dB");
    }
    // 3. harsh: a narrow +18 dB ringing resonance at 3.2 kHz
    {
        auto x = shaped (N, [] (double f) { const double o = (f - 3200.0) / 55.0; return 18.0 * std::exp (-0.5 * o * o); });
        auto p = defaults(); p[pClean] = 85; p[pPunch] = 0; p[pPresence] = 0; p[pMonoBelow] = 0; p[pNarrow] = 0; p[pMatch] = 0; p[pCeiling] = 0; p[pSens] = 65;
        auto r = render (x, x, p);
        const double pk = bandDb (r.l, 3050, 3350, 3, 6) - bandDb (x, 3050, 3350, 3, 6);
        const double around = bandDb (r.l, 1500, 2500, 3, 6) - bandDb (x, 1500, 2500, 3, 6);
        std::printf ("      resonance %.1f dB, 1.5-2.5 kHz %.1f dB\n", pk, around);
        check (pk < -2.5, "a narrow 18 dB ringing resonance comes down by more than 2.5 dB");
        check (std::abs (around) < 1.0, "the bands next to it stay within 1 dB");
    }
    // 3b. do no harm: a clean pink signal and a voiced harmonic comb are left alone at the default settings
    {
        auto x = pinkNoise (N, 0.5);
        auto p = defaults(); p[pCeiling] = 0; p[pMatch] = 0; p[pPunch] = 0; p[pPresence] = 0;
        auto r = render (x, x, p);
        double worst = 0;
        for (double f0 : { 100.0, 300.0, 1000.0, 3000.0, 8000.0 }) worst = std::max (worst, std::abs (bandDb (r.l, f0, f0 * 1.3, 3, 6) - bandDb (x, f0, f0 * 1.3, 3, 6)));
        std::printf ("      pink noise: worst band change %.2f dB\n", worst);
        check (worst < 0.7, "clean pink noise is left within 0.7 dB at the default settings");

        std::vector<double> v (N);   // a sung note: 130 Hz, 40 harmonics falling 6 dB / octave
        for (size_t i = 0; i < N; ++i) { double s = 0; for (int h = 1; h <= 40; ++h) s += std::sin (sk::twoPi * 130.0 * h * (double) i / SR) / h; v[i] = 0.2 * s; }
        auto rv = render (v, v, p);
        double worstH = 0;
        for (int h : { 1, 2, 3, 8, 15, 25 })
            worstH = std::max (worstH, std::abs (bandDb (rv.l, 130.0 * h - 20, 130.0 * h + 20, 3, 6) - bandDb (v, 130.0 * h - 20, 130.0 * h + 20, 3, 6)));
        std::printf ("      voiced comb: worst harmonic change %.2f dB\n", worstH);
        check (worstH < 1.0, "a perfectly clean harmonic comb (worst case: empty valleys) keeps its harmonics within 1 dB at the default settings (1.0.0: 2.8)");

        // every harmonic up to 30 of higher, sparser voices (220 Hz to 8 kHz; 1.0.0: 2.7 dB off at 2.2 kHz)
        std::vector<double> v2 (N);
        for (size_t i = 0; i < N; ++i) { double s = 0; for (int h = 1; h <= 36; ++h) s += std::sin (sk::twoPi * 220.0 * h * (double) i / SR + h * h * 0.7) / h; v2[i] = 0.15 * s; }
        auto rv2 = render (v2, v2, p);
        double worst2 = 0;
        for (int h = 1; h <= 30; ++h)
            worst2 = std::max (worst2, std::abs (bandDb (rv2.l, 220.0 * h - 60, 220.0 * h + 60, 3, 6) - bandDb (v2, 220.0 * h - 60, 220.0 * h + 60, 3, 6)));
        std::printf ("      220 Hz comb: worst harmonic change %.2f dB\n", worst2);
        check (worst2 < 1.5, "a clean 220 Hz comb keeps every harmonic within 1.5 dB");

        // a voice with a muddy formant: 110 Hz harmonics with a +9 dB hump (1.4 octaves) at 300 Hz; the hump must be found
        // between the harmonics too (1.0.0: -0.7 dB), and the fundamental and the presence region left alone
        std::vector<double> v3 (N);
        for (size_t i = 0; i < N; ++i)
        {
            double s = 0;
            for (int h = 1; h <= 70; ++h) { const double f = 110.0 * h, o = std::log2 (f / 300.0); s += std::sin (sk::twoPi * f * (double) i / SR + h * h * 0.7) / h * std::pow (10.0, 9.0 * std::exp (-0.5 * o * o / 0.36) / 20.0); }
            v3[i] = 0.06 * s;
        }
        auto ph = p; ph[pClean] = 80;
        auto rv3 = render (v3, v3, ph);
        const double formant = bandDb (rv3.l, 220, 440, 3, 6) - bandDb (v3, 220, 440, 3, 6);
        const double fund = bandDb (rv3.l, 90, 130, 3, 6) - bandDb (v3, 90, 130, 3, 6), pres = bandDb (rv3.l, 1000, 2000, 3, 6) - bandDb (v3, 1000, 2000, 3, 6);
        std::printf ("      muddy voice: 220-440 Hz %.2f dB, 110 Hz %.2f dB, 1-2 kHz %.2f dB\n", formant, fund, pres);
        check (formant < -1.5 && std::abs (fund) < 0.5 && std::abs (pres) < 0.5, "a muddy formant on a harmonic voice comes down by more than 1.5 dB, the rest stays");

        // a source that stops at 5.2 kHz: the empty bands above it are not a reference (1.0.0: 2.8 dB off the harmonics)
        std::vector<double> v4 (N);
        for (size_t i = 0; i < N; ++i) { double s = 0; for (int h = 1; h <= 40; ++h) s += std::sin (sk::twoPi * 130.0 * h * (double) i / SR + h * h * 0.7) / h; v4[i] = 0.2 * s; }
        auto rv4 = render (v4, v4, p);
        double worst4 = 0;
        for (int h = 1; h <= 40; ++h)
            worst4 = std::max (worst4, std::abs (bandDb (rv4.l, 130.0 * h - 30, 130.0 * h + 30, 3, 6) - bandDb (v4, 130.0 * h - 30, 130.0 * h + 30, 3, 6)));
        std::printf ("      band-limited comb: worst harmonic change %.2f dB\n", worst4);
        check (worst4 < 1.0, "a comb that stops at 5.2 kHz keeps every harmonic within 1 dB");

        // one low note over a quiet bed is a note, not mud (1.0.0: -1.4 dB at 180 Hz)
        std::vector<double> v5 (N); double b0 = 0;
        for (size_t i = 0; i < N; ++i) { b0 = 0.995 * b0 + 0.05 * rnd(); v5[i] = 0.3 * std::sin (sk::twoPi * 180.0 * (double) i / SR) + 0.03 * (rnd() + b0); }
        auto rv5 = render (v5, v5, p);
        const double note = bandDb (rv5.l, 170, 190, 3, 6) - bandDb (v5, 170, 190, 3, 6);
        std::printf ("      a 180 Hz note over a bed: %.2f dB\n", note);
        check (std::abs (note) < 1.0, "a single 180 Hz note over a bed stays within 1 dB");
    }
    // 4. punch: noise bursts every 0.5 s (30 ms attack) over a bed; peak/rms of bursts should rise
    {
        std::vector<double> x (N, 0.0); auto bed = pinkNoise (N, 0.03);
        for (size_t i = 0; i < N; ++i)
        {
            const double t = (double) i / SR, ph = std::fmod (t, 0.5);
            x[i] = bed[i] + (ph < 0.2 ? 0.5 * rnd() * std::exp (-ph * 14.0) : 0.0);
        }
        auto p = zeros(); p[pPunch] = 90;
        auto r = render (x, x, p);
        double pkIn = 0, pkOut = 0; for (size_t i = (size_t) (2 * SR); i < N - L; ++i) { pkIn = std::max (pkIn, std::abs (x[i])); pkOut = std::max (pkOut, std::abs (r.l[i + L])); }
        std::printf ("      punch: peak %+.1f dB\n", 20 * std::log10 (pkOut / pkIn));
        check (pkOut > pkIn * 1.05, "Punch raises the peak of the attacks");
    }
    // 5. mono below: side-only 60 Hz tone + mid 1 kHz tone
    {
        std::vector<double> l (N), r (N);
        for (size_t i = 0; i < N; ++i)
        {
            const double t = (double) i / SR, side = 0.2 * std::sin (sk::twoPi * 60.0 * t), mid = 0.2 * std::sin (sk::twoPi * 1000.0 * t);
            l[i] = mid + side; r[i] = mid - side;
        }
        auto p = zeros(); p[pMonoBelow] = 120; p[pMatch] = 0;
        auto o = render (l, r, p);
        std::vector<double> s (N), s0 (N);
        for (size_t i = 0; i < N; ++i) { s[i] = o.l[i] - o.r[i]; s0[i] = l[i] - r[i]; }
        const double dSide = bandDb (s, 50, 70, 3, 6) - bandDb (s0, 50, 70, 3, 6);
        std::vector<double> m (N), m0 (N);
        for (size_t i = 0; i < N; ++i) { m[i] = o.l[i] + o.r[i]; m0[i] = l[i] + r[i]; }
        const double dMid = bandDb (m, 900, 1100, 3, 6) - bandDb (m0, 900, 1100, 3, 6);
        std::printf ("      60 Hz side %.1f dB, 1 kHz mid %.1f dB\n", dSide, dMid);
        check (dSide < -20.0 && std::abs (dMid) < 0.3, "Mono Below folds the 60 Hz side signal and leaves the 1 kHz mid alone");
    }
    // 6. loudness match on a processed hump + resonance signal
    {
        auto x = peakEq (peakEq (pinkNoise (N, 0.5), 280.0, 0.7, 9.0), 3200.0, 8.0, 12.0);
        auto p = defaults(); p[pCeiling] = 0;
        auto r = render (x, x, p);
        const double d = rmsDb (r.l, (size_t) (4 * SR), N - L) - rmsDb (x, (size_t) (4 * SR) - L, N - 2 * L);
        std::printf ("      default settings: output %+.2f dB vs input\n", d);
        check (std::abs (d) < 1.0, "Match Loudness keeps the level within 1 dB");
    }
    // 7. Hear Removed, Heat
    {
        auto x = peakEq (pinkNoise (N, 0.5), 280.0, 0.7, 9.0);
        auto p = defaults(); p[pClean] = 90; p[pListen] = 1; p[pCeiling] = 0;
        auto r = render (x, x, p);
        const double hump = bandDb (r.l, 220, 350, 3, 6), rest = bandDb (r.l, 3000, 6000, 3, 6);
        check (hump > rest + 10.0, "Hear Removed plays mostly the hump that was cut (" + std::to_string (hump - rest) + " dB above the highs)");
        auto ph = defaults(); ph[pClean] = 90; ph[pHeat] = 100; ph[pMaxCut] = 12; ph[pCeiling] = 0;
        auto rh = render (x, x, ph);
        check (! rh.nan, "Heat 100% renders without NaN");
        check (std::abs (rmsDb (rh.l, (size_t) (3 * SR), N - L) - rmsDb (x, (size_t) (3 * SR) - L, N - 2 * L)) < 6.0, "Heat stays within 6 dB of the input level");
    }
    // 7b. Hear Removed switched with Heat on must not click (1.0.0 started or stopped Heat at the halfway point of the fade:
    //     40 x the steady second difference)
    for (int dir = 0; dir < 2; ++dir)
    {
        auto p = defaults(); p[pHeat] = 100; p[pClean] = 90; p[pMaxCut] = 12; p[pListen] = (float) dir; p[pCeiling] = 0;
        Dsp d; d.prepare (SR); d.setParams (p.data());
        double o[8], y1 = 0, y2 = 0, before = 0, after = 0;
        for (size_t i = 0; i < (size_t) (4 * SR); ++i)
        {
            if (i == (size_t) (3 * SR)) { p[pListen] = (float) (1 - dir); d.setParams (p.data()); }
            const double t = (double) i / SR, x = 0.3 * std::sin (sk::twoPi * 250.0 * t) + 0.25 * std::sin (sk::twoPi * 310.0 * t);
            d.process (x, x, o);
            const double dd = std::abs (o[0] - 2.0 * y1 + y2); y2 = y1; y1 = o[0];
            if (i > (size_t) (2 * SR) && i < (size_t) (3 * SR)) before = std::max (before, dd);
            if (i >= (size_t) (3 * SR) && i < (size_t) (3 * SR) + 4000) after = std::max (after, dd);
        }
        const double ref = std::max (before, 0.0048);   // (the louder of the two steady states)
        check (after < 3.0 * ref, std::string ("Hear Removed ") + (dir ? "off" : "on") + " with Heat 100% does not click (" + std::to_string (after / ref) + " x)");
    }
    // 7c. a new sample rate with the same settings sounds like a fresh engine at that rate
    for (double sr2 : { 44100.0, 96000.0, 192000.0 })
    {
        auto p = defaults();
        Dsp a; a.prepare (SR); a.setParams (p.data());
        double o[8], ob[8];
        for (int i = 0; i < 30000; ++i) a.process (0.2 * rnd(), 0.2 * rnd(), o);
        a.prepare (sr2); a.setParams (p.data());
        Dsp b; b.prepare (sr2); b.setParams (p.data());
        double err = 0;
        for (size_t i = 0; i < (size_t) sr2; ++i) { const double x = 0.3 * rnd(); a.process (x, x, o); b.process (x, x, ob); err = std::max (err, std::abs (o[0] - ob[0])); }
        check (err < 1.0e-12, "re-prepared at " + std::to_string ((int) sr2) + " = a fresh engine");
    }
    // 8. repeat, presets, rates, extremes
    {
        auto x = peakEq (pinkNoise (N, 0.5), 280.0, 0.7, 9.0);
        auto a = render (x, x, defaults()), b = render (x, x, defaults());
        check (a.l == b.l && a.r == b.r, "repeat renders are bit-identical");
        std::printf ("      cpu %.0f ms for %.0f s of stereo (%.2f%% of one core)\n", a.ms, N / SR, 100.0 * a.ms / (1000.0 * N / SR));
        for (auto& pr : presets())
        {
            auto p = sk::presetValues (pr, kParams, kNumParams);
            auto r = render (x, x, p);
            double pk = 0; for (double v : r.l) pk = std::max (pk, std::abs (v));
            check (! r.nan && pk < 1.0 + 1e-9, std::string ("preset ") + pr.name + " peak " + std::to_string (pk));
        }
        for (double rate : { 44100.0, 96000.0, 192000.0 })
        {
            std::vector<double> y ((size_t) (2 * rate)); for (size_t i = 0; i < y.size(); ++i) y[i] = 0.3 * std::sin (sk::twoPi * 220.0 * i / rate) + 0.1 * rnd();
            check (! render (y, y, defaults(), rate).nan, "sample rate " + std::to_string ((int) rate));
        }
        bool bad = false;
        auto pmax = defaults(), pmin = defaults();
        for (int i = 0; i < kNumParams; ++i) { pmax[(size_t) i] = kParams[i].hi; pmin[(size_t) i] = kParams[i].lo; }
        std::vector<double> dc (N, 0.8), hf (N), hot (N), zero (N, 0.0);
        for (size_t i = 0; i < N; ++i) { hf[i] = (i & 1) ? 0.9 : -0.9; hot[i] = 4.0 * rnd(); }
        for (auto* s : { &x, &dc, &hf, &hot, &zero }) { bad |= render (*s, *s, pmax).nan; bad |= render (*s, *s, pmin).nan; }
        check (! bad, "extreme settings on noise, DC, Nyquist, +12 dB noise and silence");
    }
    std::printf ("%d failure(s)\n", fails);
    return fails ? 1 : 0;
}
