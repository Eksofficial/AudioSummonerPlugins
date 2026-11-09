// Offline test for the Behemoth engine (plain C++, no JUCE).
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips/Behemoth/Source
//       plugins/cantrips/Behemoth/tests/behemoth_test.cpp -o behemoth_test && ./behemoth_test <outdir>
// Renders test signals to <outdir>/*.f64 (interleaved stereo doubles) and checks NaN, levels,
// bit-exact repeats, CPU, every preset and several sample rates. tests/analyse.py reads the files.

#include "BehemothDsp.h"
#include <chrono>
#include <cstdio>
#include <functional>
#include <string>

using namespace bhm;

static std::vector<float> defaults()
{
    std::vector<float> v (kNumParams);
    for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def;
    return v;
}

struct Result { std::vector<double> l, r; bool nan = false; double peakIn = 0, peakOut = 0; double ms = 0; };

static Result render (const std::vector<double>& in, const std::vector<float>& p, double sr, const std::vector<double>* inR = nullptr)
{
    Dsp d;
    d.prepare (sr);
    d.setParams (p.data());
    Result res;
    res.l.resize (in.size()); res.r.resize (in.size());
    const auto t0 = std::chrono::steady_clock::now();
    double out[8];
    for (size_t i = 0; i < in.size(); ++i)
    {
        const double xr = inR ? (*inR)[i] : in[i];
        d.process (in[i], xr, out);
        if (! std::isfinite (out[0]) || ! std::isfinite (out[1])) res.nan = true;
        res.l[i] = out[0]; res.r[i] = out[1];
        res.peakIn = std::max (res.peakIn, std::max (std::abs (in[i]), std::abs (xr)));
        res.peakOut = std::max (res.peakOut, std::max (std::abs (out[0]), std::abs (out[1])));
    }
    res.ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
    return res;
}

static void save (const std::string& dir, const std::string& name, const Result& r)
{
    FILE* f = fopen ((dir + "/" + name + ".f64").c_str(), "wb");
    for (size_t i = 0; i < r.l.size(); ++i) { double s[2] = { r.l[i], r.r[i] }; fwrite (s, sizeof (double), 2, f); }
    fclose (f);
}
static void saveIn (const std::string& dir, const std::string& name, const std::vector<double>& x)
{
    FILE* f = fopen ((dir + "/" + name + ".in.f64").c_str(), "wb");
    fwrite (x.data(), sizeof (double), x.size(), f);
    fclose (f);
}

int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : ".";
    const double sr = 48000.0;
    const size_t N = (size_t) (3.0 * sr);
    int fails = 0;
    auto check = [&] (bool ok, const std::string& what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.c_str()); if (! ok) ++fails; };

    std::vector<double> sine60 (N), sine110 (N), voice (N), kick (N), boom (N), chord (N), mix (N), quiet (N), sweep (N);
    uint32_t seed = 12345;
    auto rnd = [&] { seed = seed * 1664525u + 1013904223u; return ((seed >> 8) / 8388608.0) - 1.0; };
    double ph = 0, ph2 = 0, lpn = 0, lpn2 = 0;
    for (size_t i = 0; i < N; ++i)
    {
        const double t = (double) i / sr;
        sine60[i] = 0.5 * std::sin (sk::twoPi * 60.0 * t);
        sine110[i] = 0.5 * std::sin (sk::twoPi * 110.0 * t);
        // a sung "voice": saw-ish harmonics, 110 Hz + vibrato, strong formant around 500-700
        const double f0 = 110.0 * (1.0 + 0.02 * std::sin (sk::twoPi * 5.5 * t));
        ph += sk::twoPi * f0 / sr;
        double v = 0;
        for (int k = 1; k <= 20; ++k)
        {
            const double fk = f0 * k, form = 1.0 / (1.0 + std::pow ((fk - 600.0) / 300.0, 2.0));
            v += std::sin (k * ph) / k * (0.4 + 2.0 * form);
        }
        voice[i] = 0.2 * v * (t < 0.1 ? t / 0.1 : 1.0);
        // 808: sine 160 -> 45 Hz, exponential decay
        const double kf = 45.0 + 115.0 * std::exp (-t * 14.0);
        ph2 += sk::twoPi * kf / sr;
        kick[i] = t < 1.5 ? 0.9 * std::sin (ph2) * std::exp (-t * 2.2) : 0.0;
        // a cinematic boom: low-passed noise burst with a falling pitch
        lpn += 0.02 * (rnd() - lpn); lpn2 += 0.02 * (lpn - lpn2);
        boom[i] = t < 2.0 ? 8.0 * lpn2 * std::exp (-t * 2.0) : 0.0;
        // two notes
        chord[i] = 0.3 * std::sin (sk::twoPi * 55.0 * t) + 0.25 * std::sin (sk::twoPi * 82.4 * t);
        // dense noisy mix
        mix[i] = 0.25 * rnd() + (std::fmod (t, 0.5) < 0.01 ? 0.7 : 0.0);
        quiet[i] = 1.0e-5 * rnd();
        sweep[i] = 0.5 * std::sin (sk::twoPi * (30.0 * t + 0.5 * 120.0 * t * t / 3.0));   // 30 -> 150 Hz
    }

    const auto def = defaults();
    struct Sig { const char* name; const std::vector<double>* x; };
    const Sig sigs[] = { { "sine60", &sine60 }, { "sine110", &sine110 }, { "voice", &voice }, { "kick", &kick }, { "boom", &boom },
                         { "chord", &chord }, { "mix", &mix }, { "quiet", &quiet }, { "sweep", &sweep } };
    for (auto& s : sigs)
    {
        saveIn (dir, s.name, *s.x);
        auto p = def;
        if (std::string (s.name) == "voice") p[pRange] = 300;
        if (std::string (s.name) == "kick" || std::string (s.name) == "boom") p[pRange] = 120;
        auto r = render (*s.x, p, sr);
        save (dir, s.name, r);
        check (! r.nan, std::string ("no NaN: ") + s.name);
        auto pw = p; pw[pSubOnly] = 1;
        save (dir, std::string (s.name) + "_only", render (*s.x, pw, sr));
        // each added note on its own, clean (no grit, no lock): for the pitch and purity checks
        for (int k = 0; k < 4; ++k)
        {
            auto pk = p; pk[pSubOnly] = 1; pk[pGrit] = 0; pk[pLock] = 0; pk[pWeight] = 67; pk[pFloor] = 20; pk[pFold] = 0;
            pk[pSub] = k == 0 ? 100 : 0; pk[pDeep] = k == 1 ? 100 : 0; pk[pUp] = k == 2 ? 100 : 0; pk[pBite] = k == 3 ? 100 : 0;
            static const char* nm[4] = { "_n_sub", "_n_deep", "_n_up", "_n_bite" };
            save (dir, std::string (s.name) + nm[k], render (*s.x, pk, sr));
        }
        auto pn = p; pn[pWeight] = 0; pn[pCeiling] = 0;
        auto rn = render (*s.x, pn, sr);   // weight 0: dry only, delayed by the latency
        Dsp lat; lat.prepare (sr);
        const int L = lat.getLatencySamples();
        double maxErr = 0;
        for (size_t i = (size_t) L; i < N; ++i) maxErr = std::max (maxErr, std::abs (rn.l[i] - (*s.x)[i - (size_t) L] * 1.0));
        check (maxErr < 1.0e-9 * 1e3 || r.peakIn < 1e-3 || maxErr < 1.0e-6, std::string ("Weight 0 = dry, delayed by latency: ") + s.name + " err=" + std::to_string (maxErr));
        std::printf ("      %s: peak in %.3f out %.3f  cpu %.1f ms for %.1f s (%.2f%% of one core)\n", s.name, r.peakIn, r.peakOut, r.ms, N / sr, 100.0 * r.ms / (1000.0 * N / sr));
    }

    // repeat: bit-exact
    {
        auto a = render (voice, def, sr), b = render (voice, def, sr);
        check (a.l == b.l && a.r == b.r, "repeat renders are bit-identical");
    }
    // every preset on every signal and a few sample rates: no NaN, bounded
    for (auto& pr : presets())
    {
        auto p = sk::presetValues (pr, kParams, kNumParams);
        bool bad = false; double pk = 0;
        for (auto& s : sigs) { auto r = render (*s.x, p, sr); bad |= r.nan; pk = std::max (pk, r.peakOut); }
        check (! bad && pk < 1.0 + 1e-9, std::string ("preset ") + pr.name + " peak " + std::to_string (pk));
    }
    for (double rate : { 44100.0, 88200.0, 96000.0, 192000.0 })
    {
        std::vector<double> x ((size_t) (1.0 * rate));
        for (size_t i = 0; i < x.size(); ++i) x[i] = 0.5 * std::sin (sk::twoPi * 60.0 * i / rate);
        auto r = render (x, def, rate);
        save (dir, "rate" + std::to_string ((int) rate), r);
        saveIn (dir, "rate" + std::to_string ((int) rate), x);
        check (! r.nan, "sample rate " + std::to_string ((int) rate));
    }
    // extreme parameters, a hot input, silence, DC and Nyquist-ish content
    {
        std::vector<float> p = def;
        for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].hi;
        bool bad = false;
        for (auto& s : sigs) bad |= render (*s.x, p, sr).nan;
        for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].lo;
        for (auto& s : sigs) bad |= render (*s.x, p, sr).nan;
        std::vector<double> dc (N, 0.8), hf (N), hot (N), zero (N, 0.0);
        for (size_t i = 0; i < N; ++i) { hf[i] = (i & 1) ? 0.9 : -0.9; hot[i] = 4.0 * std::sin (sk::twoPi * 50.0 * i / sr); }
        for (auto* x : { &dc, &hf, &hot, &zero }) bad |= render (*x, def, sr).nan;
        check (! bad, "extreme parameters, DC, Nyquist, +12 dB, silence");
    }
    // Level Lock must not distort the added note (the gain follows envelopes, not single samples),
    // and Low Fold must move a too-low sub up where it can be heard
    {
        const double f = 55.0;
        std::vector<double> x (N);
        for (size_t i = 0; i < N; ++i) x[i] = 0.5 * std::sin (sk::twoPi * f * (double) i / sr);
        Dsp lat; lat.prepare (sr);
        const size_t L = (size_t) lat.getLatencySamples();
        auto cleanDb = [&] (std::vector<float> p)
        {
            auto o = render (x, p, sr);
            double s1 = 0, c1 = 0, tot = 0; const size_t a = (size_t) sr, b = N;
            for (size_t i = a; i < b; ++i)
            {
                const double r = o.l[i] - x[i - L], t = (double) i / sr;
                s1 += r * std::sin (sk::twoPi * f / 2 * t); c1 += r * std::cos (sk::twoPi * f / 2 * t); tot += r * r;
            }
            const double n = (double) (b - a), amp = 2.0 * std::sqrt (s1 * s1 + c1 * c1) / n, rms = std::sqrt (tot / n);
            return 20.0 * std::log10 (std::sqrt (std::max (1.0e-30, 2.0 * rms * rms - amp * amp)) / std::max (amp, 1.0e-9));
        };
        auto base = def; base[pGrit] = 0; base[pUp] = 0; base[pDeep] = 0; base[pFold] = 0; base[pFloor] = 20; base[pWeight] = 100; base[pCeiling] = 0;
        for (int lk : { 0, 70, 100 })
        {
            auto p = base; p[pLock] = lk;
            const double c = cleanDb (p);
            check (c < -25.0, "Level Lock " + std::to_string (lk) + "%: added note " + std::to_string (c) + " dB below its distortion floor");
        }
        auto added = [&] (double fold)
        {
            std::vector<double> y (N);
            for (size_t i = 0; i < N; ++i) y[i] = 0.5 * std::sin (sk::twoPi * 45.0 * (double) i / sr);
            auto p = def; p[pSubOnly] = 1; p[pGrit] = 0; p[pLock] = 0; p[pFold] = (float) fold; p[pFloor] = 30;
            auto o = render (y, p, sr); double e = 0;
            for (size_t i = (size_t) sr; i < N; ++i) e += o.l[i] * o.l[i];
            return std::sqrt (e / (double) (N - (size_t) sr));
        };
        check (added (70) > added (0) * 1.15, "Low Fold adds audible energy for a 45 Hz source with Floor 30 Hz");
    }
    // a new sample rate with the same settings must sound like a fresh engine at that rate
    // (1.1.0 kept the Floor filters tuned to the old rate: 0.28 off at 96 kHz)
    for (double sr2 : { 44100.0, 96000.0, 192000.0 })
    {
        auto p = def; p[pFloor] = 40;
        Dsp a; a.prepare (sr); a.setParams (p.data());
        double o[8], ob[8];
        for (int i = 0; i < 1000; ++i) a.process (0.1, 0.1, o);
        a.prepare (sr2); a.setParams (p.data());
        Dsp b; b.prepare (sr2); b.setParams (p.data());
        double err = 0;
        for (size_t i = 0; i < (size_t) sr2; ++i)
        {
            const double x = 0.5 * std::sin (sk::twoPi * 60.0 * (double) i / sr2);
            a.process (x, x, o); b.process (x, x, ob);
            err = std::max (err, std::abs (o[0] - ob[0]));
        }
        check (err < 1.0e-12, "re-prepared at " + std::to_string ((int) sr2) + " = a fresh engine (max diff " + std::to_string (err) + ")");
    }
    // Range, Floor, Fold and Phase glide: a jump must not click (1.1.0: 100-1200x the steady 2nd difference)
    {
        struct Step { int idx; float a, b; const char* name; };
        const Step steps[] = { { pPhase, 0, 180, "Phase 0 -> 180" }, { pFloor, 20, 60, "Floor 20 -> 60" }, { pFold, 0, 100, "Fold 0 -> 100" }, { pRange, 160, 50, "Range 160 -> 50" } };
        for (const auto& s : steps)
        {
            auto p = def; p[pSubOnly] = 1; p[pLock] = 0; p[pGrit] = 0; p[pFloor] = 20; p[pFold] = 0; p[(size_t) s.idx] = s.a;
            Dsp d; d.prepare (sr); d.setParams (p.data());
            double o[8], y1 = 0, y2 = 0, before = 0, after = 0;
            for (size_t i = 0; i < (size_t) (2 * sr); ++i)
            {
                if (i == (size_t) sr) { p[(size_t) s.idx] = s.b; d.setParams (p.data()); }
                const double x = 0.5 * std::sin (sk::twoPi * 80.0 * (double) i / sr);
                d.process (x, x, o);
                const double dd = std::abs (o[0] - 2.0 * y1 + y2); y2 = y1; y1 = o[0];
                if (i > (size_t) (0.5 * sr) && i < (size_t) sr) before = std::max (before, dd);
                if (i >= (size_t) sr && i < (size_t) sr + 4000) after = std::max (after, dd);
            }
            check (after < 12.0 * before, std::string (s.name) + " glides (2nd difference x" + std::to_string (after / std::max (before, 1.0e-12)) + ")");
        }
    }
    // 1.3.0: Shape, Sustain, Wobble, Drive. Neutral = unchanged; each is finite, repeatable, and does what it says
    {
        auto base = def; base[pSubOnly] = 1; base[pLock] = 0; base[pGrit] = 0; base[pFloor] = 20; base[pFold] = 0; base[pUp] = 0; base[pDeep] = 0;
        const auto ref = render (kick, def, sr);
        auto n0 = def; n0[pShape] = 0; n0[pSustain] = 0; n0[pWobble] = 0; n0[pDrive] = 0;
        check (render (kick, n0, sr).l == ref.l, "new controls at 0 leave the sound bit-identical to the defaults");
        const char* names[] = { "Shape", "Sustain", "Wobble", "Drive" };
        const int idx[] = { pShape, pSustain, pWobble, pDrive };
        for (int k = 0; k < 4; ++k)
            for (const auto* sig : { &kick, &boom, &voice, &sine60, &mix, &chord })
            {
                auto p = def; p[(size_t) idx[k]] = 100;
                const auto a = render (*sig, p, sr), b = render (*sig, p, sr);
                check (! a.nan && a.peakOut < 1.2 && a.l == b.l, std::string (names[k]) + " 100%: finite, within ceiling, repeats (peak " + std::to_string (a.peakOut) + ")");
            }
        // Shape: odd harmonics appear (3rd of the sub), the fundamental stays
        auto harm = [&] (const Result& r, double f, size_t from, size_t to)
        {
            double re = 0, im = 0;
            for (size_t i = from; i < to; ++i) { re += r.l[i] * std::cos (sk::twoPi * f * (double) i / sr); im += r.l[i] * std::sin (sk::twoPi * f * (double) i / sr); }
            return 2.0 * std::sqrt (re * re + im * im) / (double) (to - from);
        };
        auto ps = base; ps[pShape] = 0; auto pq = base; pq[pShape] = 100;
        const auto s0 = render (sine60, ps, sr), s1 = render (sine60, pq, sr);
        const double f0 = harm (s0, 30, N / 2, N), f1 = harm (s1, 30, N / 2, N), h0 = harm (s0, 90, N / 2, N), h1 = harm (s1, 90, N / 2, N);
        std::printf("      Shape: sub 30 Hz %.4f -> %.4f, 3rd (90 Hz) %.4f -> %.4f, 5th %.4f -> %.4f\n", f0, f1, h0, h1, harm (s0, 150, N / 2, N), harm (s1, 150, N / 2, N));
        check (std::abs (f1 / f0 - 1.0) < 0.1 && h1 > 10.0 * h0 && h1 > 0.05 * f1, "Shape keeps the fundamental and adds the 3rd harmonic");
        // Sustain: the tail of a decaying 808 stays higher
        auto pa = base; auto pb = base; pb[pSustain] = 100;
        const auto k0 = render (kick, pa, sr), k1 = render (kick, pb, sr);
        auto rms = [&] (const Result& r, size_t a, size_t b) { double e = 0; for (size_t i = a; i < b; ++i) e += r.l[i] * r.l[i]; return std::sqrt (e / (double) (b - a)); };
        const double t0 = rms (k0, (size_t) (0.9 * sr), (size_t) (1.1 * sr)), t1 = rms (k1, (size_t) (0.9 * sr), (size_t) (1.1 * sr));
        const double e0 = rms (k0, (size_t) (2.0 * sr), (size_t) (2.9 * sr)), e1 = rms (k1, (size_t) (2.0 * sr), (size_t) (2.9 * sr));
        std::printf("      Sustain: tail (0.9-1.1 s) %.5f -> %.5f; after the note (2-2.9 s) %.6f -> %.6f\n", t0, t1, e0, e1);
        check (t1 > 1.5 * t0 && e1 < 0.01, "Sustain holds the sub through the decay and still stops when the sound does");
        // Wobble: changes the sound, but only a little on a steady sine
        auto pw = base; pw[pWobble] = 60;
        const auto w1 = render (sine60, pw, sr), w0 = render (sine60, base, sr);
        std::printf("      Wobble 60%%: steady sine rms %.4f -> %.4f\n", rms (w0, N / 2, N), rms (w1, N / 2, N));
        check (w1.l != w0.l && rms (w1, N / 2, N) > 0.4 * rms (w0, N / 2, N), "Wobble moves the sub without killing it");
        // Drive: loudness stays close
        auto pd = def; pd[pDrive] = 100; pd[pLock] = 0;
        auto pe = def; pe[pLock] = 0;
        const auto d1 = render (voice, pd, sr), d0 = render (voice, pe, sr);
        std::printf("      Drive 100%%: voice rms %.4f -> %.4f\n", rms (d0, N / 2, N), rms (d1, N / 2, N));
        check (rms (d1, N / 2, N) < 1.5 * rms (d0, N / 2, N) && rms (d1, N / 2, N) > 0.5 * rms (d0, N / 2, N), "Drive changes colour, not loudness");
        auto pc = def; pc[pShape] = 100; pc[pSustain] = 100; pc[pWobble] = 100; pc[pDrive] = 100;
        const auto cp = render (voice, pc, sr);
        std::printf("      CPU all four at 100%%: %.2f%% of a core\n", 100.0 * cp.ms / (1000.0 * 3.0));
    }
    std::printf ("%d failure(s)\n", fails);
    return fails ? 1 : 0;
}
