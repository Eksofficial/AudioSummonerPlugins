// Thud Bass offline test: Sub 1 and Sub 2 (frequency, octave, silence), Tone, Stabilise, Swap, Solo, old settings unchanged, NaN, CPU.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console2/Thud/Source plugins/console2/Thud/tests/t_bass.cpp
#include "ThudDsp.h"
#include <chrono>
#include <cstdio>
#include <functional>
using namespace thd;
static int fails = 0, total = 0;
static void check (bool ok, const char* w) { ++total; std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0;
struct Rig
{
    Dsp d; float v[kNumParams];
    Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pMix] = 100; v[pRoom] = 0; d.setParams (v); }
    void set (int p, float x) { v[p] = x; d.setParams (v); }
};
using Sig = std::function<double (int)>;
static std::vector<double> render (Rig& r, int n, Sig sig, int ch = 0)
{
    std::vector<double> o ((size_t) n); double in[8] = {}, out[8];
    for (int i = 0; i < n; ++i) { const double x = sig ? sig (i) : 0.0; in[0] = in[1] = x; r.d.processMulti (in, 2, out); o[(size_t) i] = out[ch]; }
    return o;
}
static double rms (const std::vector<double>& x, size_t a, size_t b) { double e = 0; for (size_t i = a; i < b; ++i) e += x[i] * x[i]; return std::sqrt (e / (double) std::max<size_t> (1, b - a)); }
static double gz (const std::vector<double>& x, size_t a, size_t b, double f) { double re = 0, im = 0; for (size_t i = a; i < b; ++i) { const double w = 6.283185307179586 * f * (double) i / SR; re += x[i] * std::cos (w); im += x[i] * std::sin (w); } return 2.0 * std::sqrt (re * re + im * im) / (double) (b - a); }
static double peakHz (const std::vector<double>& x, size_t a, size_t b, double lo, double hi) { double bst = 0, bf = 0; for (double f = lo; f <= hi; f += 0.25) { const double g = gz (x, a, b, f); if (g > bst) { bst = g; bf = f; } } return bf; }
static double db (double x) { return 20.0 * std::log10 (x + 1.0e-12); }
static Sig tone (double f, double a) { return [=] (int i) { return a * std::sin (6.283185307179586 * f * i / SR); }; }

int main()
{
    const int N = (int) (2.0 * SR);
    {   // silence in gives silence out, with every module on
        Rig r; r.set (pS1On, 1); r.set (pS2On, 1); r.set (pToneAmt, 100); r.set (pStabAmt, 100); r.set (pSwapAmt, 100);
        auto o = render (r, N, nullptr); check (rms (o, (size_t) SR, (size_t) N) < 1.0e-6, "silence in is silence out with every module on");
        Rig q; q.set (pS1On, 1); auto o2 = render (q, N, [] (int i) { return i < 24000 ? 0.4 * std::sin (6.283185307179586 * 80.0 * i / SR) : 0.0; });
        check (rms (o2, (size_t) (1.5 * SR), (size_t) N) < 1.0e-4, "Sub 1 falls silent when the input stops");
    }
    {   // the old sound is unchanged with everything off
        Rig a, b; auto x = render (a, N / 2, tone (90.0, 0.3)); auto y = render (b, N / 2, tone (90.0, 0.3));
        b.set (pS1Freq, 70); b.set (pS2Width, 20); b.set (pToneType, 1); b.set (pSwapFreq, 150);   // dials of modules that are off
        Rig b2; b2.set (pS1Freq, 70); b2.set (pS2Width, 20); b2.set (pToneType, 1); b2.set (pSwapFreq, 150); auto z = render (b2, N / 2, tone (90.0, 0.3)); double dmax = 0; for (size_t i = 0; i < x.size(); ++i) dmax = std::max (dmax, std::abs (x[i] - z[i]));
        check (dmax < 1.0e-9, "settings of modules that are off change nothing");
    }
    {   // Sub 1 fixed: a 90 Hz input gives a 45 Hz tone that follows its level
        Rig r; r.set (pS1On, 1); r.set (pS1Gain, 0); r.set (pS1Freq, 45); r.set (pListen, 1);
        auto o = render (r, N, tone (90.0, 0.4));
        const double f = peakHz (o, (size_t) SR, (size_t) N, 30, 60); std::printf("  sub1 peak %.2f Hz, level %.1f dB\n", f, db (gz (o, (size_t) SR, (size_t) N, 45.0)));
        check (std::abs (f - 45.0) < 0.6, "Sub 1 sits at its Freq");
        const double lv = gz (o, (size_t) SR, (size_t) N, 45.0); check (lv > 0.2 && lv < 0.6, "Sub 1 at 0 dB is about the input's level");
        Rig q; q.set (pS1On, 1); q.set (pS1Gain, 0); q.set (pListen, 1);
        auto lo = render (q, N, tone (90.0, 0.04)); check (gz (lo, (size_t) SR, (size_t) N, 45.0) < 0.6 * lv * 0.2, "Sub 1 follows the input's level (-20 dB in, about -20 dB out)");
        // follow note: 98 Hz input folds to a semitone near 49 Hz: G1 = 49 Hz
        Rig n; n.set (pS1On, 1); n.set (pS1Mode, 1); n.set (pS1Gain, 0); n.set (pS2Freq, 98); n.set (pListen, 1);
        auto on = render (n, N, tone (98.0, 0.4)); const double fn = peakHz (on, (size_t) SR, (size_t) N, 30, 120);
        std::printf("  follow peak %.2f Hz\n", fn); check (std::abs (fn - 49.0) < 0.8, "Follow Note locks to a note of the input's pitch");
    }
    {   // Sub 2: an octave down of the tracked pitch, glides, inverts
        for (double fin : { 70.0, 100.0, 130.0 })
        {
            Rig r; r.set (pS2On, 1); r.set (pS2Gain, 0); r.set (pS2Freq, (float) fin); r.set (pListen, 1);
            auto o = render (r, N, tone (fin, 0.4)); const double f = peakHz (o, (size_t) SR, (size_t) N, 20, 80);
            std::printf("  sub2 in %.0f -> %.2f Hz\n", fin, f); char w[80]; std::snprintf (w, 80, "Sub 2 is an octave under a %.0f Hz input", fin);
            check (std::abs (f - fin * 0.5) < 0.04 * fin, w);
        }
        Rig a, b; a.set (pS2On, 1); b.set (pS2On, 1); b.set (pS2Inv, 1); a.set (pListen, 1); b.set (pListen, 1);
        auto x = render (a, N, tone (100.0, 0.4)), y = render (b, N, tone (100.0, 0.4)); double s = 0; for (size_t i = (size_t) SR; i < x.size(); ++i) s += std::abs (x[i] + y[i]); s /= (double) x.size();
        check (s < 1.0e-6, "Invert flips Sub 2's polarity");
        Rig w; w.set (pS2On, 1); w.set (pS2Freq, 100); w.set (pS2Width, 10); w.set (pListen, 1);
        auto ow = render (w, N, tone (300.0, 0.4)); check (rms (ow, (size_t) SR, (size_t) N) < 0.01, "an input far outside Sub 2's range makes no sub");
        // a bass-note sweep through a real-ish bass: harmonics in, only an octave out
        Rig h; h.set (pS2On, 1); h.set (pS2Gain, 0); h.set (pS2Freq, 80); h.set (pListen, 1);
        auto oh = render (h, N, [] (int i) { const double t = i / SR; return 0.3 * (std::sin (6.283185307179586 * 80 * t) + 0.5 * std::sin (6.283185307179586 * 160 * t) + 0.3 * std::sin (6.283185307179586 * 240 * t)); });
        const double f1 = gz (oh, (size_t) SR, (size_t) N, 40.0), f2 = gz (oh, (size_t) SR, (size_t) N, 80.0); std::printf("  rich bass: 40 Hz %.3f, 80 Hz %.3f\n", f1, f2);
        check (f1 > 0.1 && f1 > 3.0 * f2, "Sub 2 follows the fundamental of a bass with harmonics");
    }
    {   // Tone adds harmonics; Stabilise lowers a loud low end and not a quiet one; Swap cuts the input's lows
        Rig r; r.set (pToneAmt, 100); r.set (pS1On, 1); r.set (pS1Freq, 50); r.set (pListen, 1); r.set (pBassSolo, 3);
        auto o = render (r, N, tone (50.0, 0.4)); const double h2 = gz (o, (size_t) SR, (size_t) N, 100.0), h3 = gz (o, (size_t) SR, (size_t) N, 150.0);
        std::printf("  tone harmonics 100 Hz %.4f 150 Hz %.4f\n", h2, h3); check (h2 + h3 > 0.01, "Tone makes harmonics of the low end (Solo: Tone)");
        Rig t2; t2.set (pToneAmt, 100); t2.set (pToneType, 1); t2.set (pBassSolo, 3); auto o2 = render (t2, N, tone (50.0, 0.4)); check (gz (o2, (size_t) SR, (size_t) N, 150.0) > 0.01, "Tape makes harmonics too");
        Rig s; s.set (pStabAmt, 100); s.set (pListen, 0); auto loud = render (s, N, tone (60.0, 0.8)); auto base = render (*new Rig, N, tone (60.0, 0.8));
        std::printf("  stabilise: loud 60 Hz %.3f -> %.3f\n", gz (base, (size_t) SR, (size_t) N, 60.0), gz (loud, (size_t) SR, (size_t) N, 60.0));
        check (gz (loud, (size_t) SR, (size_t) N, 60.0) < gz (base, (size_t) SR, (size_t) N, 60.0) * 0.8, "Stabilise brings a loud low end down");
        Rig s2; s2.set (pStabAmt, 20); auto q1 = render (s2, N, tone (60.0, 0.002)); auto q0 = render (*new Rig, N, tone (60.0, 0.002));
        check (std::abs (db (gz (q1, (size_t) SR, (size_t) N, 60.0)) - db (gz (q0, (size_t) SR, (size_t) N, 60.0))) < 1.0, "Stabilise leaves a quiet low end alone");
        Rig w; w.set (pSwapAmt, 100); w.set (pSwapFreq, 100); auto sw = render (w, N, [] (int i) { const double t = i / SR; return 0.3 * std::sin (6.283185307179586 * 50 * t) + 0.3 * std::sin (6.283185307179586 * 1000 * t); });
        const double lo = gz (sw, (size_t) SR, (size_t) N, 50.0), hi = gz (sw, (size_t) SR, (size_t) N, 1000.0); std::printf("  swap: 50 Hz %.3f, 1 kHz %.3f\n", lo, hi);
        check (lo < 0.08 && hi > 0.25, "Swap cuts the input's lows and keeps the rest");
    }
    {   // Solo: only the added signal, no dry
        Rig r; r.set (pS1On, 1); r.set (pS1Freq, 45); r.set (pS1Gain, 0); r.set (pBassSolo, 1);
        auto o = render (r, N, [] (int i) { const double t = i / SR; return 0.3 * std::sin (6.283185307179586 * 90 * t) + 0.3 * std::sin (6.283185307179586 * 2000 * t); });
        check (gz (o, (size_t) SR, (size_t) N, 2000.0) < 0.005 && gz (o, (size_t) SR, (size_t) N, 45.0) > 0.1, "Solo Sub 1 is the sub alone, no dry sound");
        Rig a; a.set (pS1On, 1); a.set (pS1Freq, 60); a.set (pS2On, 1); a.set (pBassSolo, 5); r.set (pMix, 0); auto z = render (a, N, tone (90, 0.4)); check (rms (z, (size_t) SR, (size_t) N) > 0.05, "Solo All Added is heard");
    }
    {   // every combination finite, and the CPU
        int bad = 0; Rig r; double in[8] = {}, out[8]; unsigned s = 7;
        for (int combo = 0; combo < 64; ++combo)
        {
            r.set (pS1On, combo & 1); r.set (pS2On, (combo >> 1) & 1); r.set (pToneAmt, (combo & 4) ? 100.f : 0.f); r.set (pStabAmt, (combo & 8) ? 100.f : 0.f); r.set (pSwapAmt, (combo & 16) ? 100.f : 0.f); r.set (pS1Mode, (combo >> 5) & 1);
            for (int i = 0; i < 20000; ++i) { s = s * 1664525u + 1013904223u; const double x = ((s >> 8) / 8388608.0 - 1.0) * 0.8 + 0.5 * std::sin (i * 0.013); in[0] = in[1] = x; r.d.processMulti (in, 2, out); for (int k = 0; k < 8; ++k) if (! std::isfinite (out[k]) || std::abs (out[k]) > 4.0) ++bad; }
        }
        check (bad == 0, "every module combination stays finite on loud noise");
        Rig c, p; for (int m : { pS1On, pS2On }) c.set (m, 1); c.set (pToneAmt, 100); c.set (pStabAmt, 100); c.set (pSwapAmt, 50);
        auto t0 = std::chrono::steady_clock::now(); render (p, (int) (10 * SR), tone (80, 0.3)); auto t1 = std::chrono::steady_clock::now(); render (c, (int) (10 * SR), tone (80, 0.3)); auto t2 = std::chrono::steady_clock::now();
        const double a = std::chrono::duration<double, std::milli> (t1 - t0).count(), b = std::chrono::duration<double, std::milli> (t2 - t1).count(); std::printf ("  CPU for 10 s: off %.0f ms, all on %.0f ms\n", a, b);
        check (b < 10000.0 * 0.05, "all modules on: under 5 % of real time");
    }
    std::printf ("%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}
