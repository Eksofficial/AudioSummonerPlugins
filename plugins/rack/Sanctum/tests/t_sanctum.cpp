// Sanctum engine checks (offline, synthetic sound). Build from the repo root:
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/rack/Sanctum/Source plugins/rack/Sanctum/tests/t_sanctum.cpp -o /tmp/t_sanctum && /tmp/t_sanctum
// Every preset on noise, a boomy low end, a hot sine and silence (no NaN, levels, MATCH); module switches and
// control jumps without clicks; renders repeat; the low-end fixes do what they say; CPU.
#include "SanctumDsp.h"
#include <cstdio>
#include <vector>
#include <chrono>
#include <functional>

using namespace snc;

static int fails = 0, checks = 0;
static void check (bool ok, const char* what, double v = 0.0)
{
    ++checks;
    if (! ok) { ++fails; std::printf ("FAIL  %s (%.3f)\n", what, v); }
}

constexpr double SR = 48000.0;
using Sig = std::vector<double>;   // interleaved stereo

static void defaults (float* v) { for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; }
static void preset (float* v, int i) { defaults (v); for (auto& kv : presets()[(size_t) i].values) v[kv.first] = kv.second; }

static Sig noise (double secs, double rmsDb, unsigned seed = 1)
{
    Sig s ((size_t) (secs * SR) * 2);
    an::Rng r; r.seed (seed);
    double b0 = 0, b1 = 0, b2 = 0;   // a rough pink
    const double g = an::dbToLin (rmsDb) * 3.2;
    for (size_t i = 0; i < s.size() / 2; ++i)
    {
        const double w = r.next();
        b0 = 0.99765 * b0 + w * 0.0990460; b1 = 0.96300 * b1 + w * 0.2965164; b2 = 0.57000 * b2 + w * 1.0526913;
        const double p = (b0 + b1 + b2 + w * 0.1848) * 0.11;
        s[2 * i] = p * g; s[2 * i + 1] = p * g * 0.9 + 0.1 * g * r.next() * 0.3;
    }
    return s;
}
// a boomy sound: a 55 Hz note swelling every half second over a quieter mid / high bed
static Sig boomy (double secs)
{
    Sig s = noise (secs, -30.0, 3);
    for (size_t i = 0; i < s.size() / 2; ++i)
    {
        const double t = (double) i / SR, ph = std::fmod (t, 0.5);
        const double env = std::exp (-ph * 5.0);
        const double b = 0.35 * env * std::sin (2.0 * an::kPi * 55.0 * t) + 0.08 * std::sin (2.0 * an::kPi * 110.0 * t) * env;
        s[2 * i] += b; s[2 * i + 1] += b;
    }
    return s;
}
static Sig sine (double secs, double hz, double amp)
{
    Sig s ((size_t) (secs * SR) * 2);
    for (size_t i = 0; i < s.size() / 2; ++i) s[2 * i] = s[2 * i + 1] = amp * std::sin (2.0 * an::kPi * hz * (double) i / SR);
    return s;
}

// render with an optional change of parameters at a sample
static Sig render (const Sig& in, const float* v, std::function<void (float*, size_t)> change = nullptr)
{
    Dsp d; d.prepare (SR);
    float p[kNumParams]; std::copy (v, v + kNumParams, p);
    d.setParams (p);
    Sig out (in.size());
    double o[8];
    const size_t n = in.size() / 2;
    for (size_t i = 0; i < n; ++i)
    {
        if (change && i % 256 == 0) { change (p, i); d.setParams (p); }
        d.process (in[2 * i], in[2 * i + 1], o);
        out[2 * i] = o[0]; out[2 * i + 1] = o[1];
    }
    return out;
}

static double rmsDb (const Sig& s, size_t from = 0, size_t to = 0)
{
    to = to ? to : s.size() / 2;
    double m = 0; for (size_t i = from; i < to; ++i) m += s[2 * i] * s[2 * i] + s[2 * i + 1] * s[2 * i + 1];
    return 10.0 * std::log10 (m / (2.0 * (double) (to - from)) + 1e-20);
}
// the level of one frequency (Hann-windowed correlation over the last half), dB re a full-scale sine
static double toneDb (const Sig& s, double hz)
{
    const size_t n = s.size() / 2, a = n / 2;
    double re = 0, im = 0, wsum = 0;
    for (size_t i = a; i < n; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2.0 * an::kPi * (double) (i - a) / (double) (n - a));
        const double ph = 2.0 * an::kPi * hz * (double) i / SR;
        re += w * s[2 * i] * std::cos (ph); im += w * s[2 * i] * std::sin (ph); wsum += w;
    }
    return 20.0 * std::log10 (2.0 * std::sqrt (re * re + im * im) / wsum + 1e-20);
}
static double peak (const Sig& s) { double p = 0; for (double x : s) p = std::max (p, std::abs (x)); return p; }
static bool finite (const Sig& s) { for (double x : s) if (! std::isfinite (x)) return false; return true; }
// energy in a band (Goertzel-free: an SVF band split), dB
static double bandDb (const Sig& s, double lo, double hi)
{
    an::Svf a, b; a.set (an::Svf::highpass, lo, 0.707, 0, SR); b.set (an::Svf::lowpass, hi, 0.707, 0, SR);
    an::Svf a2, b2; a2.set (an::Svf::highpass, lo, 0.707, 0, SR); b2.set (an::Svf::lowpass, hi, 0.707, 0, SR);
    double m = 0; const size_t n = s.size() / 2;
    for (size_t i = n / 4; i < n; ++i) { const double y = b2.process (b.process (a2.process (a.process (s[2 * i], 0), 0), 0), 0); m += y * y; }
    return 10.0 * std::log10 (m / (double) (n - n / 4) + 1e-20);
}
// a click is a burst of highs: the largest sample above 3 kHz (8th-order high pass) in a window round the change, against the
// largest in the steady sound before and after it (and never less than -60 dB under the peak: quieter than that is not heard as a click)
static double clickRatio (const Sig& s, size_t at, size_t win)
{
    an::Svf h[4]; for (auto& f : h) f.set (an::Svf::highpass, 3000.0, 0.707, 0, SR);
    const size_t n = s.size() / 2;
    std::vector<double> hf (n);
    for (size_t i = 0; i < n; ++i) { double y = s[2 * i]; for (auto& f : h) y = f.process (y, 0); hf[i] = std::abs (y); }
    double near = 0, before = 0, after = 0;
    for (size_t i = at - 64; i < at + win; ++i) near = std::max (near, hf[i]);
    for (size_t i = 12000; i < at - 2000; ++i) before = std::max (before, hf[i]);
    for (size_t i = at + win + 9600; i < n; ++i) after = std::max (after, hf[i]);
    return near / std::max ({ before, after, peak (s) * 1.0e-3 });
}

int main()
{
    float v[kNumParams];
    const Sig pink = noise (3.0, -18.0), boom = boomy (3.0), hot = sine (1.0, 220.0, 1.0), quiet = Sig ((size_t) SR * 2, 0.0);

    // 1. every preset on every signal
    for (size_t pi = 0; pi < presets().size(); ++pi)
    {
        preset (v, (int) pi);
        v[pMatch] = 1;   // 0.15: Match is off for a new rack; a preset leaves it as it is, so the level checks turn it on
        for (const Sig* s : { &pink, &boom, &hot, &quiet })
        {
            const Sig o = render (*s, v);
            char what[160];
            std::snprintf (what, sizeof what, "preset %s: finite", presets()[pi].name); check (finite (o), what);
            std::snprintf (what, sizeof what, "preset %s: peak under +3 dBFS", presets()[pi].name); check (peak (o) < 1.42, what, peak (o));
            if (s == &quiet) { std::snprintf (what, sizeof what, "preset %s: silence in, silence out", presets()[pi].name); check (peak (o) < 1e-9, what, peak (o)); }
            else
            {
                // with MATCH on: never louder than the input (plain RMS; allow 1.5 dB for the K-weighting,
                // which counts Brand's oversampled Fold on pink noise about a dB quieter than plain RMS does)
                const double din = rmsDb (*s, s->size() / 4), dout = rmsDb (o, o.size() / 4);
                std::snprintf (what, sizeof what, "preset %s: not louder than the input", presets()[pi].name);
                check (dout - din < 1.5, what, dout - din);
                if (s == &pink) { std::snprintf (what, sizeof what, "preset %s: pink noise within 8 dB of the input", presets()[pi].name); check (dout - din > -8.0, what, dout - din); }
            }
        }
        std::printf ("preset %-26s pink %+5.1f dB  boomy %+5.1f dB  hot sine %+5.1f dB\n", presets()[pi].name,
                     rmsDb (render (pink, v), 36000) - rmsDb (pink, 36000), rmsDb (render (boom, v), 36000) - rmsDb (boom, 36000), rmsDb (render (hot, v), 12000) - rmsDb (hot, 12000));
    }

    // 2. renders repeat exactly (the drift starts from fixed seeds)
    defaults (v);
    { const Sig a = render (pink, v), b = render (pink, v); bool same = true; for (size_t i = 0; i < a.size(); ++i) same &= a[i] == b[i]; check (same, "renders repeat"); }

    // 3. the drift is there: two channels fed the same sound differ a little (not by much)
    {
        defaults (v); v[pMatch] = 0; v[rvIn] = 0;   // the room is meant to differ left and right
        const Sig o = render (sine (2.0, 1000.0, 0.25), v);
        double diff = 0, sum = 0; for (size_t i = 24000; i < o.size() / 2; ++i) { diff += (o[2 * i] - o[2 * i + 1]) * (o[2 * i] - o[2 * i + 1]); sum += o[2 * i] * o[2 * i]; }
        const double rel = 10.0 * std::log10 (diff / sum + 1e-20);
        std::printf ("drift: left minus right on the same 1 kHz sine: %.1f dB\n", rel);
        check (rel < -40.0 && rel > -110.0, "the channels drift apart a little (between -110 and -40 dB)", rel);
    }

    // 4. no clicks: each module switched in and out, and big control jumps, on a 100 Hz sine
    {
        const Sig s = sine (2.0, 100.0, 0.3);
        const size_t at = 48128;   // a multiple of 256 (the render changes parameters every 256 samples)
        struct Case { const char* name; std::function<void (float*)> fn; };
        const Case cases[] = {
            { "Veil out", [] (float* p) { p[vlIn] = 0; } }, { "Litany out", [] (float* p) { p[eqIn] = 0; } },
            { "Binding out", [] (float* p) { p[cpIn] = 0; } }, { "Undertow out", [] (float* p) { p[unIn] = 0; } },
            { "Delta on", [] (float* p) { p[pDelta] = 1; } }, { "Match on", [] (float* p) { p[pMatch] = 1; } },
            { "Veil HP 20 -> 1000", [] (float* p) { p[vlHp] = 1000; } }, { "Veil slope 12 -> 48", [] (float* p) { p[vlSlope] = 2; } },
            { "Litany low -12 -> +12", [] (float* p) { p[eqLg] = 12; } }, { "Binding FET -> Opto", [] (float* p) { p[cpChar] = 0; } },
            { "Binding threshold -60", [] (float* p) { p[cpThr] = -60; } }, { "Undertow -100 -> +100", [] (float* p) { p[unWeight] = 100; } },
            { "Input +12 dB", [] (float* p) { p[pInput] = 12; } }, { "Output -24 dB", [] (float* p) { p[pOutput] = -24; } },
            { "Hush out", [] (float* p) { p[hsIn] = 0; } }, { "Hush listen", [] (float* p) { p[hsListen] = 1; } },
            { "Brand out", [] (float* p) { p[brIn] = 0; } }, { "Brand Tape -> Fold", [] (float* p) { p[brType] = 4; } },
            { "Brand drive 0 -> 100", [] (float* p) { p[brDrive] = 100; } },
            { "Apse out", [] (float* p) { p[rvIn] = 0; } }, { "Apse Freeze", [] (float* p) { p[rvFreeze] = 1; } },
            { "Apse Small Hall -> Crypt", [] (float* p) { p[rvRoom] = 4; } }, { "Blend 18 -> 100", [] (float* p) { p[pBlend] = 100; } },
            { "Measure out", [] (float* p) { p[lmIn] = 0; } }, { "Measure look-ahead 1.5 -> 5", [] (float* p) { p[lmLook] = 5; } },
            { "Low latency on", [] (float* p) { p[pLowLat] = 1; } }, { "Measure gain +24", [] (float* p) { p[lmGain] = 24; } },
        };
        for (auto& cs : cases)
        {
            defaults (v); v[vlHp] = 20; v[vlSlope] = 0; v[eqLg] = -12; v[cpChar] = 2; v[unWeight] = -100; v[pMatch] = 0; v[brDrive] = 0;   // 0.15: Match off, as a new rack
            const Sig o = render (s, v, [&] (float* p, size_t i) { if (i == at) cs.fn (p); });
            const double r = clickRatio (o, at, 2400);
            char what[120]; std::snprintf (what, sizeof what, "no click: %s", cs.name);
            check (finite (o) && r < 3.0, what, r);
            std::printf ("click %-24s ratio %.2f\n", cs.name, r);
        }
    }

    // 5. the low-end fixes
    {
        defaults (v); v[pMatch] = 0;
        for (int m : { eqIn, hsIn, cpIn, brIn, unIn, rvIn, lmIn }) v[m] = 0;
        // Veil's high pass at 100 Hz, 24 dB: 50 Hz well down, 400 Hz untouched
        v[vlHp] = 100; v[vlSlope] = 1; v[vlLp] = 20000;
        const double a50 = rmsDb (render (sine (1, 50, 0.25), v), 24000) - rmsDb (sine (1, 50, 0.25), 24000);
        const double a100 = rmsDb (render (sine (1, 100, 0.25), v), 24000) - rmsDb (sine (1, 100, 0.25), 24000);
        const double a400 = rmsDb (render (sine (1, 400, 0.25), v), 24000) - rmsDb (sine (1, 400, 0.25), 24000);
        std::printf ("Veil HP 100 Hz 24 dB: 50 Hz %.1f dB, 100 Hz %.1f dB, 400 Hz %.1f dB\n", a50, a100, a400);
        check (a50 < -18.0 && a50 > -30.0, "Veil: 50 Hz down 18..30 dB an octave under", a50);
        check (a100 < -2.0 && a100 > -8.0, "Veil: about -3 to -7 dB at the corner", a100);
        check (std::abs (a400) < 0.5, "Veil: 400 Hz untouched", a400);
        // Drive raises harmonics but not the level
        v[vlDrive] = 100;
        const Sig hd = render (sine (1, 400, 0.25), v);
        check (std::abs (rmsDb (hd, 24000) - rmsDb (sine (1, 400, 0.25), 24000)) < 3.0, "Veil drive 100 on a -12 dBFS sine: level within 3 dB", rmsDb (hd, 24000) - rmsDb (sine (1, 400, 0.25), 24000));
        const double h2 = toneDb (hd, 800) - toneDb (hd, 400);
        v[vlDrive] = 30; const Sig hd3 = render (sine (1, 400, 0.25), v);
        std::printf ("Veil drive 30: second harmonic %.1f dB under\n", toneDb (hd3, 800) - toneDb (hd3, 400));
        std::printf ("Veil drive 100: second harmonic %.1f dB under the fundamental\n", h2);
        check (h2 > -60.0 && h2 < -10.0, "Veil drive: a second harmonic (even, from the bias)", h2);
    }
    {
        // Undertow on the boomy sound: Weight -100 against 0 (the module in, the rest out)
        defaults (v); v[pMatch] = 0;
        for (int m : { vlIn, eqIn, hsIn, cpIn, brIn, rvIn, lmIn }) v[m] = 0;
        v[unWeight] = 0; v[unRoom] = 0;
        const Sig o0 = render (boom, v);
        v[unWeight] = -100;
        const Sig o1 = render (boom, v);
        const double low0 = bandDb (o0, 30, 90) - bandDb (o0, 1000, 4000), low1 = bandDb (o1, 30, 90) - bandDb (o1, 1000, 4000);
        std::printf ("Undertow -100 on the boomy sound: lows against the mids %.1f dB -> %.1f dB\n", low0, low1);
        check (low0 - low1 > 6.0, "Undertow -100: the lows down more than 6 dB against the mids", low0 - low1);
        check (std::abs ((bandDb (o1, 1000, 4000) - bandDb (o0, 1000, 4000))) < 0.5, "Undertow: the mids untouched", bandDb (o1, 1000, 4000) - bandDb (o0, 1000, 4000));
        // Weight 0, Make Room 0: adds back to the original (exact split)
        const double err = rmsDb (o0) ; (void) err;
        double e = 0; for (size_t i = 0; i < boom.size(); ++i) e = std::max (e, std::abs (o0[i] - boom[i]));
        check (e < 1e-6, "Undertow at 0: the sound passes untouched", e);
        // Weight +100 adds harmonics of a 50 Hz sine at 100 / 150 Hz
        v[unWeight] = 100; v[unTune] = 50;
        const Sig h = render (sine (1, 50, 0.2), v);
        const double h2 = toneDb (h, 100) - toneDb (h, 50);
        std::printf ("Undertow +100: second harmonic of a 50 Hz sine %.1f dB under it, third %.1f dB\n", h2, toneDb (h, 150) - toneDb (h, 50));
        check (h2 > -30.0, "Undertow +100: harmonics of the lows", h2);
        // Make Room: 250 Hz down while the lows play
        v[unWeight] = 0; v[unTune] = 70; v[unRoom] = 100;
        Sig mix = boomy (3.0); { const Sig m = sine (3.0, 245.0, 0.05); for (size_t i = 0; i < mix.size(); ++i) mix[i] += m[i]; }
        const Sig r = render (mix, v);
        const double cut = bandDb (r, 220, 270) - bandDb (mix, 220, 270);
        std::printf ("Undertow Make Room 100: 245 Hz %.1f dB\n", cut);
        check (cut < -3.0 && cut > -13.0, "Make Room: the low mids down 3..13 dB while the lows play", cut);   // 3..9 before 0.10 (stronger)
    }
    {
        // Binding: 4:1 at -18 on a -6 dBFS sine takes about 9 dB; the characters differ in how they move (0.9.0: all clean,
        // so the steady sine no longer tells them apart; a sine that steps up from -30 to -12 dBFS does, by its first 30 ms)
        defaults (v); v[pMatch] = 0;
        for (int m : { vlIn, eqIn, hsIn, brIn, unIn, rvIn, lmIn }) v[m] = 0;
        v[cpAuto] = 0; v[cpMake] = 0; v[cpThr] = -18; v[cpRatio] = 4;
        const Sig s = sine (1.5, 1000, an::dbToLin (-6.0));
        double prevOn = 999, prevAfter = 999;
        for (int ch = 0; ch < 4; ++ch)
        {
            v[cpChar] = (float) ch;
            const Sig o = render (s, v);
            const double gr = rmsDb (s, 48000) - rmsDb (o, 48000);
            std::printf ("Binding %s: %.1f dB taken off a -6 dBFS sine (4:1 at -18)\n", kChar[ch], gr);
            check (gr > 5.0 && gr < 13.0, "Binding: about 9 dB of gain reduction", gr);
            // -30 dBFS, a step up to -12 for 0.6 s, back to -30: how much it takes in the first 30 ms of the step (attack),
            // and in the 50..150 ms after it lets go (release)
            Sig st = sine (1.8, 1000, an::dbToLin (-30.0)); const size_t third = st.size() / 3;
            for (size_t i = third; i < 2 * third; ++i) st[i] *= an::dbToLin (18.0);
            const Sig so = render (st, v);
            auto takeDb = [&] (size_t a, size_t b) { double ei = 0, eo = 0; for (size_t i = a; i < b; ++i) { ei += st[i] * st[i]; eo += so[i] * so[i]; }
                                                       return 10.0 * std::log10 ((ei + 1e-30) / (eo + 1e-30)); };
            const size_t ms = (size_t) (0.001 * SR) * 2;
            const double onset = takeDb (third, third + 30 * ms), after = takeDb (2 * third + 50 * ms, 2 * third + 150 * ms);
            std::printf ("Binding %s: %.1f dB taken off the first 30 ms of a step to -12 dBFS, %.1f dB still taken 50..150 ms after it\n", kChar[ch], onset, after);
            if (ch > 0) check (std::max (std::abs (onset - prevOn), std::abs (after - prevAfter)) > 0.3, "Binding: the characters differ in how they grab or let go",
                               std::max (std::abs (onset - prevOn), std::abs (after - prevAfter)));
            prevOn = onset; prevAfter = after;
        }
        // SC HP: a heavy 50 Hz note under a 1 kHz tone pumps it less with SC HP on
        Sig mix = sine (2.0, 1000, 0.1); { Sig b = boomy (2.0); for (size_t i = 0; i < mix.size(); ++i) mix[i] += b[i]; }
        v[cpChar] = 1; v[cpThr] = -24; v[cpRatio] = 6;
        v[cpSchp] = 0; const double p0 = bandDb (render (mix, v), 900, 1100);
        v[cpSchp] = 1; const double p1 = bandDb (render (mix, v), 900, 1100);
        std::printf ("Binding SC HP: the 1 kHz tone under a boomy low end %.1f dB -> %.1f dB\n", p0, p1);
        check (p1 - p0 > 2.0, "Binding SC HP: the low end pumps the rest less", p1 - p0);
    }
    {
        // Litany's low shelf: -6 dB at 40 Hz with the default 80 Hz shelf, and the dip / bump above it
        defaults (v); v[pMatch] = 0;
        for (int m : { vlIn, hsIn, cpIn, brIn, unIn, rvIn, lmIn }) v[m] = 0;
        v[eqHg] = 0; v[eqPg] = 0; v[eqBg] = 0; v[eqLg] = -6; v[eqShape] = 1;
        const double a40 = rmsDb (render (sine (1, 40, 0.1), v), 24000) - rmsDb (sine (1, 40, 0.1), 24000);
        const double a250 = rmsDb (render (sine (1, 250, 0.1), v), 24000) - rmsDb (sine (1, 250, 0.1), 24000);
        std::printf ("Litany low shelf -6 dB at 80 Hz: 40 Hz %.1f dB, 250 Hz %+.2f dB (the bump above a cut)\n", a40, a250);
        check (a40 < -4.0 && a40 > -8.0, "Litany: the shelf cut at 40 Hz", a40);
        check (a250 > 0.2 && a250 < 2.0, "Litany: a small lift above a low cut (the passive-EQ interaction)", a250);
        // the iron: a hot 50 Hz sine gets harmonics, a hot 2 kHz sine much less
        v[eqLg] = 0;
        const Sig l = render (sine (1, 50, 0.9), v), hh = render (sine (1, 2000, 0.9), v);
        const double hl = std::max (toneDb (l, 100), toneDb (l, 150)) - toneDb (l, 50), hhh = std::max (toneDb (hh, 4000), toneDb (hh, 6000)) - toneDb (hh, 2000);
        std::printf ("Litany iron on a hot sine: harmonics at 50 Hz %.1f dB, at 2 kHz %.1f dB\n", hl, hhh);
        check (hl > hhh + 10.0, "Litany: the transformer colours the lows first", hl - hhh);
    }

    // 5b. the four newer modules, each on its own (the rest out, MATCH off)
    auto only = [&] (int in) { defaults (v); v[pMatch] = 0; for (int m : { vlIn, eqIn, hsIn, cpIn, brIn, unIn, rvIn, lmIn }) v[m] = m == in ? 1.0f : 0.0f; };
    {
        // Hush: a voice-like 250 Hz tone with bursts of 7 kHz hiss ("s"): the hiss comes down, the tone stays
        Sig vx = sine (3.0, 250.0, 0.2);
        { an::Rng r; r.seed (9); an::Svf b1, b2; b1.set (an::Svf::highpass, 5500, 0.7, 0, SR); b2.set (an::Svf::lowpass, 9000, 0.7, 0, SR);
          for (size_t i = 0; i < vx.size() / 2; ++i) { const double t = std::fmod ((double) i / SR, 0.5); const double e = t > 0.2 && t < 0.35 ? 0.35 : 0.0;
            const double sn = b2.process (b1.process (r.next(), 0), 0) * e; vx[2 * i] += sn; vx[2 * i + 1] += sn; } }
        only (hsIn);
        const Sig o = render (vx, v);
        const double sib = bandDb (o, 6000, 9000) - bandDb (vx, 6000, 9000), body = bandDb (o, 200, 300) - bandDb (vx, 200, 300);
        std::printf ("Hush on bursts of 7 kHz hiss over a 250 Hz tone: hiss %.1f dB, tone %.2f dB\n", sib, body);
        check (sib < -3.0 && sib > -20.0, "Hush: the sibilance down 3..20 dB", sib);
        check (std::abs (body) < 0.3, "Hush: the voice under it untouched", body);
        // nothing to catch: a plain tone passes exactly
        const Sig t = sine (1.0, 300.0, 0.2), to = render (t, v);
        double e = 0; for (size_t i = 0; i < t.size(); ++i) e = std::max (e, std::abs (to[i] - t[i]));
        check (e < 1e-6, "Hush with nothing to catch: the sound passes untouched", e);
        // Listen: only the band
        v[hsListen] = 1;
        const Sig ol = render (vx, v);
        check (bandDb (ol, 200, 300) < bandDb (vx, 200, 300) - 30.0, "Hush Listen: the voice gone, the band left", bandDb (ol, 200, 300) - bandDb (vx, 200, 300));
    }
    {
        // Brand: unity for small signals, harmonics only on the peaks, every type sound and silent in silence
        only (brIn);
        const Sig q = sine (1.0, 500.0, an::dbToLin (-40.0));
        double worstSmall = 0.0, tapeH = 0.0, foldH = 0.0;
        for (int ty = 0; ty < 6; ++ty)
        {
            v[brType] = (float) ty; v[brDrive] = 35; v[brMix] = 100; v[brAuto] = 0;
            const Sig o = render (q, v);
            worstSmall = std::max (worstSmall, std::abs (rmsDb (o, 24000) - rmsDb (q, 24000)));
            v[brDrive] = 100;
            const Sig h = render (sine (1.0, 500.0, 0.7), v), z = render (Sig ((size_t) SR * 2, 0.0), v);
            char what[120]; std::snprintf (what, sizeof what, "Brand %s drive 100: finite, under +3 dBFS, silent in silence", kSatType[ty]);
            check (finite (h) && peak (h) < 1.41 && peak (z) < 1e-9, what, peak (h));
            double hs = 0; for (int k = 2; k <= 6; ++k) hs += std::pow (10.0, (toneDb (h, 500.0 * k) - toneDb (h, 500.0)) / 10.0);
            if (ty == 0) tapeH = 10.0 * std::log10 (hs);
            if (ty == 4) foldH = 10.0 * std::log10 (hs);
        }
        std::printf ("Brand: small signals within %.2f dB of the input; drive 100 on a -3 dBFS sine: Tape %.1f dB, Fold %.1f dB of harmonics\n", worstSmall, tapeH, foldH);
        check (worstSmall < 0.3, "Brand: unity for small signals (Drive does not turn the sound up)", worstSmall);
        check (foldH > tapeH + 3.0, "Brand: Fold is the strongest", foldH - tapeH);
        // the default: gentle
        defaults (v); only (brIn);
        const Sig d = render (sine (1.0, 1000.0, an::dbToLin (-18.0)), v);
        double hd = 0; for (int k = 2; k <= 6; ++k) hd += std::pow (10.0, (toneDb (d, 1000.0 * k) - toneDb (d, 1000.0)) / 10.0);
        std::printf ("Brand default on a -18 dBFS sine: harmonics %.1f dB under\n", 10.0 * std::log10 (hd));
        check (10.0 * std::log10 (hd) < -45.0, "Brand default: harmonics more than 45 dB under at -18 dBFS", 10.0 * std::log10 (hd));   // 50 before 0.10 (stronger)
    }
    {
        // Apse: a click rings for about Decay; Freeze holds it; the lows stay out; Duck steps back under the sound
        only (rvIn); v[pBlend] = 100; v[rvMix] = 100; v[rvPre] = 0;
        Sig imp ((size_t) (SR * 4) * 2, 0.0); imp[2 * 100] = imp[2 * 100 + 1] = 0.9;
        auto envDb = [] (const Sig& s, double t0, double t1) { double m = 0; for (size_t i = (size_t) (t0 * SR); i < (size_t) (t1 * SR); ++i) m += s[2 * i] * s[2 * i]; return 10.0 * std::log10 (m / ((t1 - t0) * SR) + 1e-30); };
        v[rvDecay] = 1.2;
        const Sig o = render (imp, v);
        const double fall = envDb (o, 0.15, 0.25) - envDb (o, 0.75, 0.85);   // over 0.6 s: about 60 * 0.6 / 1.2 = 30 dB
        const double rt = 60.0 * 0.6 / std::max (1.0, fall);
        std::printf ("Apse Small Hall, Decay 1.2 s: RT60 measured about %.2f s\n", rt);
        check (rt > 0.8 && rt < 1.7, "Apse: the tail lasts about Decay", rt);
        for (int rm = 0; rm < 6; ++rm)
        {
            v[rvRoom] = (float) rm; v[rvDecay] = 10.0f;
            const Sig r = render (pink, v);
            char what[120]; std::snprintf (what, sizeof what, "Apse %s, Decay 10 s on noise: finite, under +6 dBFS", kRoom[rm]);
            check (finite (r) && peak (r) < 2.0, what, peak (r));
        }
        v[rvRoom] = 1; v[rvDecay] = 1.2f;
        const Sig fz = render (imp, v, [] (float* p, size_t i) { if (i >= 9600) p[rvFreeze] = 1; });
        const double held = envDb (fz, 3.0, 3.5) - envDb (fz, 0.25, 0.35);
        std::printf ("Apse Freeze: the tail 3 s later %.1f dB against at the start\n", held);
        check (held > -8.0 && held < 3.0, "Apse Freeze: the tail holds", held);
        v[pDelta] = 1;   // the room alone (the chain against the dry sound)
        const Sig lo = render (sine (2.0, 40.0, 0.5), v), mi = render (sine (2.0, 1000.0, 0.5), v);
        check (rmsDb (lo, 48000) < rmsDb (mi, 48000) - 12.0, "Apse: the lows stay out of the room", rmsDb (lo, 48000) - rmsDb (mi, 48000));
        // Duck: noise bursts, the room under the bursts quieter with Duck on
        Sig bursts = pink; for (size_t i = 0; i < bursts.size() / 2; ++i) if (std::fmod ((double) i / SR, 1.0) > 0.5) bursts[2 * i] = bursts[2 * i + 1] = 0.0;
        v[pBlend] = 100; v[rvMix] = 100;
        const Sig d0 = render (bursts, v); v[rvDuck] = 1; const Sig d1 = render (bursts, v);
        const double under = envDb (d1, 2.2, 2.45) - envDb (d0, 2.2, 2.45), gap = envDb (d1, 2.75, 2.95) - envDb (d0, 2.75, 2.95);
        std::printf ("Apse Duck: the room under the sound %.1f dB, in the gaps %.1f dB\n", under, gap);
        check (under < -3.0 && gap > under + 2.0, "Apse Duck: steps back under the sound, blooms in the gaps", under);
        // Blend 0: the chapel adds nothing
        only (rvIn); v[pBlend] = 0;
        const Sig b0 = render (pink, v); double e = 0; for (size_t i = 0; i < pink.size(); ++i) e = std::max (e, std::abs (b0[i] - pink[i]));
        check (e < 1e-9, "Blend 0: the Side Chapel adds nothing", e);
    }
    {
        // Measure: the ceiling holds, the latency is the look-ahead, LUFS reads right, the LFE alone
        only (lmIn); v[lmGain] = 12; v[lmCeil] = -1; v[lmTp] = 1;
        Dsp d; d.prepare (SR); d.setParams (v);
        check (d.getLatencySamples() == 72, "Measure: latency 1.5 ms (72 samples at 48 kHz)", d.getLatencySamples());
        const Sig o = render (pink, v);
        const double pk = an::linToDb (peak (o));
        std::printf ("Measure +12 dB into a -1 dB ceiling on noise: peak %.2f dBFS\n", pk);
        check (pk <= -1.0 + 1e-6, "Measure: the sample peak never passes the ceiling", pk);
        v[pLowLat] = 1; d.setParams (v);
        check (d.getLatencySamples() == 0, "LOW LATENCY: Measure's look-ahead dropped", d.getLatencySamples());
        const Sig ol = render (pink, v);
        check (an::linToDb (peak (ol)) <= -1.0 + 1e-6, "Measure without look-ahead: the ceiling still holds", an::linToDb (peak (ol)));
        // a -20 dBFS 1 kHz sine in both channels reads -20 LUFS (BS.1770: one channel of a full-scale 1 kHz sine is -3.01 LUFS)
        only (lmIn); v[lmGain] = 0;
        Dsp m; m.prepare (SR); m.setParams (v); double out8[8];
        for (int i = 0; i < 48000 * 20; ++i) { const double x = 0.1 * std::sin (2.0 * an::kPi * 1000.0 * i / SR); m.process (x, x, out8); }
        Dsp::View vw; m.fillView (vw);
        std::printf ("Measure: a -20 dBFS 1 kHz sine reads %.2f LUFS\n", vw.lufs);
        check (std::abs (vw.lufs - (-20.0)) < 0.3, "Measure: the loudness reading", vw.lufs);
        // DELTA lines up: with every module out and Measure at 0 dB, DELTA is silence
        only (lmIn); v[lmGain] = 0; v[pDelta] = 1;
        const Sig dz = render (sine (1.0, 300.0, 0.2), v);
        double e = 0; for (size_t i = 9600; i < dz.size(); ++i) e = std::max (e, std::abs (dz[i]));
        check (e < 1e-9, "DELTA with the look-ahead: the dry sound lined up (silence when nothing changes)", e);
    }

    // 5c. distortion does not pile up: harmonics of a sine through the whole chain (synthetic test)
    {
        auto thd = [&] (double hz, double dbfs) {
            const Sig o = render (sine (2.0, hz, an::dbToLin (dbfs)), v);
            double h = 0; for (int k = 2; k <= 8; ++k) if (k * hz < 20000) h += std::pow (10.0, (toneDb (o, hz * k) - toneDb (o, hz)) / 10.0);
            return 10.0 * std::log10 (h + 1e-30); };
        defaults (v); v[rvIn] = 0;
        const double a = thd (1000, -18), b = thd (1000, -6), c = thd (100, -6);
        std::printf ("default chain (room out): harmonics at 1 kHz -18 dBFS %.1f dB, -6 dBFS %.1f dB, 100 Hz -6 dBFS %.1f dB\n", a, b, c);
        check (a < -45.0, "default chain: harmonics under -45 dB at -18 dBFS", a);   // -55 before 0.10 (stronger cards)
        check (b < -32.0 && c < -32.0, "default chain: harmonics under -32 dB at -6 dBFS", std::max (b, c));   // -40 before 0.10
        defaults (v); for (int m : { hsIn, brIn, rvIn, lmIn }) v[m] = 0;
        const double e = thd (1000, -18);
        std::printf ("the four first modules at their defaults: %.1f dB at -18 dBFS\n", e);
        check (e < -60.0, "Veil, Litany, Binding, Undertow at their defaults: harmonics under -60 dB at -18 dBFS", e);
    }

    // 6. surround: a 7.1 frame, LFE untouched, nothing above 8
    {
        Dsp d; d.prepare (SR); defaults (v); v[pMatch] = 0; v[unWeight] = -100; d.setParams (v);
        double in[8], o[8], lfeErr = 0; bool ok = true;
        const int lat = d.getLatencySamples();
        auto lfe = [] (int i) { return i < 0 ? 0.0 : 0.2 * std::sin (2.0 * an::kPi * 79.0 * i / SR); };
        for (int i = 0; i < 48000; ++i)
        {
            for (int c = 0; c < 8; ++c) in[c] = 0.2 * std::sin (2.0 * an::kPi * (40.0 + 13.0 * c) * i / SR);
            d.processMulti (in, 8, o);
            for (int c = 0; c < 8; ++c) ok &= std::isfinite (o[c]);
            lfeErr = std::max (lfeErr, std::abs (o[3] - lfe (i - lat)));   // only delayed, by Measure's look-ahead
        }
        check (ok, "7.1: finite");
        check (lfeErr < 1e-9, "7.1: the LFE passes untouched", lfeErr);
    }

    // 8. the rack (0.4): any card in any bay, swaps without clicks, the latency lined up
    {
        auto only = [] (float* p, int id, int bay)   // one card alone in the rack
        { for (int b = 0; b < 8; ++b) p[slot1 + b] = (float) mEmpty; p[slot1 + bay] = (float) id; };
        const Sig pk = noise (2.0, -18.0, 7), hot = sine (1.0, 220.0, 1.4), quiet (pk.size(), 0.0);
        char what[160];
        for (int id = 1; id < kNumModules; ++id)
        {
            defaults (v); v[pMatch] = 0; only (v, id, id == mApse ? 6 : 0);
            const Sig o = render (pk, v), oh = render (hot, v), oq = render (quiet, v);
            const double g = rmsDb (o, 48000) - rmsDb (pk, 48000);
            std::printf ("%-11s alone: pink noise %+.1f dB, peak %.2f\n", kModule[id], g, peak (o));
            std::snprintf (what, sizeof what, "%s alone: finite on noise and a hot sine", kModule[id]); check (finite (o) && finite (oh), what);
            std::snprintf (what, sizeof what, "%s alone: silence in, silence out", kModule[id]); check (peak (oq) < 1e-6, what, peak (oq));
            std::snprintf (what, sizeof what, "%s alone: within 12 dB of the input", kModule[id]); check (std::abs (g) < 12.0, what, g);
            std::snprintf (what, sizeof what, "%s alone: a hot sine stays under +6 dBFS", kModule[id]); check (peak (oh) < (id == mStrike ? 3.0 : 2.0), what, peak (oh));   // Strike's Attack (25 % by default since 0.15) lifts every onset
        }
        // the empty rack passes the sound untouched
        {
            defaults (v); v[pMatch] = 0; for (int b = 0; b < 8; ++b) v[slot1 + b] = (float) mEmpty;
            const Sig o = render (pk, v); double e = 0; for (size_t i = 0; i < o.size(); ++i) e = std::max (e, std::abs (o[i] - pk[i]));
            check (e < 1e-12, "the empty rack: the sound passes untouched", e);
        }
        // swaps and reorders, on a steady tone
        const Sig tone = sine (2.0, 330.0, 0.25);
        struct Sw { const char* what; int bay, to; int bay2, to2; };
        const Sw sws[] = { { "swapping Litany for Vigil in Bay II", 1, mVigil, -1, 0 },
                           { "reordering Bays I and II (Veil and Litany change places)", 0, mLitany, 1, mVeil },
                           { "emptying Bay IV (Binding out)", 3, mEmpty, -1, 0 },
                           { "Scroll into Bay V (the latency grows)", 4, mScroll, -1, 0 },
                           { "Flagellant into the Side Chapel", 6, mFlagellant, -1, 0 } };
        for (auto& sw : sws)
        {
            defaults (v); v[pMatch] = 0; v[rvIn] = 0;
            const size_t at = 48000;
            const Sig o = render (tone, v, [&] (float* p, size_t i) { if (i == at) { p[slot1 + sw.bay] = (float) sw.to; if (sw.bay2 >= 0) p[slot1 + sw.bay2] = (float) sw.to2; } });
            const double cr = clickRatio (o, at, 2400);
            std::snprintf (what, sizeof what, "%s: no click", sw.what); check (finite (o) && cr < 3.0, what, cr);
        }
        // the latency: Scroll and Measure in the chain, everything out, Blend 0 -> DELTA nulls
        {
            defaults (v); v[pMatch] = 0; v[pDelta] = 1; v[pBlend] = 0;
            for (int b = 0; b < 8; ++b) v[slot1 + b] = (float) mEmpty;
            v[slot1 + 1] = (float) mScroll; v[slot1 + 7] = (float) mMeasure; v[scIn] = 0; v[lmIn] = 0;
            Dsp d; d.prepare (SR); d.setParams (v);
            const int lat = d.getLatencySamples();
            const Sig o = render (pk, v);
            const double r = rmsDb (o, 24000) - rmsDb (pk, 24000);
            std::printf ("Scroll + Measure, both out: latency %d samples, DELTA %.1f dB\n", lat, r);
            check (lat == (int) std::lround (0.004 * SR), "Scroll + Measure out: the latency is Scroll's heads (Measure out adds none)", lat);
            check (r < -80.0, "Scroll + Measure out: DELTA nulls (the dry path lines up)", r);
        }
        // the Side Chapel lined up: Wings (neutral; a chapel card that is out adds nothing since 0.14.2) in the chapel, Scroll (out, 4 ms of heads) between the tap and the return, Blend 100:
        // the two paths sum to twice the input, delayed
        {
            defaults (v); v[pMatch] = 0; v[pBlend] = 100;
            for (int b = 0; b < 8; ++b) v[slot1 + b] = (float) mEmpty;
            v[slot1 + 6] = (float) mWings; v[wgWidth] = 100.0f; v[slot1 + 4] = (float) mScroll; v[scIn] = 0; v[lmGain] = 0; v[lmCeil] = 0; v[lmIron] = 0;
            Dsp d; d.prepare (SR); d.setParams (v);
            const int lat = d.getLatencySamples();
            const Sig o = render (pk, v);
            double e = 0, m = 0;
            for (size_t i = 48000; i < pk.size() / 2; ++i) { const double want = 2.0 * pk[2 * (i - (size_t) lat)]; e += (o[2 * i] - want) * (o[2 * i] - want); m += want * want; }
            const double r = 10.0 * std::log10 (e / m + 1e-30);
            std::printf ("Side Chapel alignment: latency %d samples, error %.1f dB\n", lat, r);
            check (lat == (int) std::lround (0.004 * SR), "Side Chapel: the latency is the longer path", lat);
            check (r < -40.0, "Side Chapel: the chapel and the chain line up", r);
        }
        // 7.1 with the new cards: the LFE untouched
        {
            Dsp d; d.prepare (SR); defaults (v); v[pMatch] = 0;
            const int ids[8] = { mFlagellant, mChoir, mWings, mCovenant, mShackle, mEchoes, mPilgrim, mSeal };
            for (int b = 0; b < 8; ++b) v[slot1 + b] = (float) ids[b];
            d.setParams (v);
            double in[8], o[8], lfeErr = 0; bool ok = true;
            const int lat = d.getLatencySamples();
            for (int i = 0; i < 48000; ++i)
            {
                for (int c = 0; c < 8; ++c) in[c] = 0.2 * std::sin (2.0 * an::kPi * (40.0 + 13.0 * c) * i / SR);
                d.processMulti (in, 8, o);
                for (int c = 0; c < 8; ++c) ok &= std::isfinite (o[c]);
                const double want = (i - lat) < 0 ? 0.0 : 0.2 * std::sin (2.0 * an::kPi * 79.0 * (i - lat) / SR);
                lfeErr = std::max (lfeErr, std::abs (o[3] - want));
            }
            check (ok, "7.1 with eight new cards: finite");
            check (lfeErr < 1e-6, "7.1 with eight new cards: the LFE passes untouched", lfeErr);
        }
    }

    // 6b. 0.14.2 audit fixes (synthetic sound)
    {
        auto only1 = [&] (int card, float* vv) { defaults (vv); for (int b = 0; b < 8; ++b) vv[slot1 + b] = (float) mEmpty; vv[slot1] = (float) card; vv[pMatch] = 0; };
        // (a) a Side Chapel card that is switched out adds nothing (it used to add a dry copy at Blend)
        {
            const Sig in = noise (3.0, -24.0, 9);
            defaults (v); for (int b = 0; b < 8; ++b) v[slot1 + b] = (float) mEmpty; v[pMatch] = 0; v[pBlend] = 100;
            const Sig none = render (in, v);
            v[slot7] = (float) mCovenant; v[cvIn] = 0;
            const Sig off = render (in, v);
            double e = 0; for (size_t i = 0; i < in.size(); ++i) e = std::max (e, std::abs (off[i] - none[i]));
            check (e < 1e-9, "Side Chapel card out: adds nothing at Blend 100", e);
            v[cvIn] = 1; const Sig on = render (in, v);
            check (rmsDb (on, 48000) > rmsDb (none, 48000) + 3.0, "Side Chapel card in: adds its parallel copy", rmsDb (on, 48000) - rmsDb (none, 48000));
        }
        // (b) Brand Diode / Fold / Rust and Flagellant: Mix / Communion under 100 % no longer combs the highs
        {
            const Sig in = noise (4.0, -20.0, 5);
            auto hf = [&] (const Sig& o) { return bandDb (o, 6000, 10000) - bandDb (o, 700, 1400); };
            const double base = hf (in);
            for (int t = 3; t <= 5; ++t)
            {
                only1 (mBrand, v); v[brType] = (float) t; v[brDrive] = 35; v[brMix] = 50;
                const double d = hf (render (in, v)) - base;
                char what[96]; std::snprintf (what, sizeof what, "Brand %s at Mix 50 %%: the highs stay with the mids", kSatType[t]);
                check (d > -3.0, what, d);
            }
            only1 (mFlagellant, v); v[flVow] = 0; v[flCommunion] = 50;
            const double d = hf (render (in, v)) - base;
            check (d > -4.0, "Flagellant at Communion 50 %: the highs stay with the mids", d);
        }
        // (c) the loudness screen reads the output (after Output and MATCH)
        {
            defaults (v); for (int b = 0; b < 8; ++b) v[slot1 + b] = (float) mEmpty; v[pMatch] = 0; v[pOutput] = -12.0f;
            Dsp m; m.prepare (SR); m.setParams (v); double o8[8];
            for (int i = 0; i < 48000 * 20; ++i) { const double x = 0.1 * std::sin (2.0 * an::kPi * 1000.0 * i / SR); m.process (x, x, o8); }
            Dsp::View vw; m.fillView (vw);
            check (std::abs (vw.lufs - (-32.0)) < 0.4, "loudness screen: -20 dBFS sine with Output -12 dB reads -32 LUFS", vw.lufs);
        }
        // (d) Apse's diffusers fit their buffers at every host rate (the right side overran at 44.1 and 88.2 kHz: run with ASan to see it)
        {
            for (double r : { 22050.0, 44100.0, 88200.0, 96000.0, 192000.0 })
            {
                defaults (v); v[rvRoom] = 2; v[rvSize] = 100; v[pBlend] = 100;
                Dsp d; d.prepare (r); d.setParams (v);
                double o8[8]; bool ok = true; an::Rng rg; rg.seed (4);
                for (int i = 0; i < (int) (r * 0.5); ++i) { const double x = 0.2 * rg.next(); d.process (x, x, o8); ok &= std::isfinite (o8[0]) && std::isfinite (o8[1]); }
                char what[96]; std::snprintf (what, sizeof what, "Apse Cathedral Size 100 at %.0f Hz: finite", r);
                check (ok, what);
            }
        }
    }

    // 7. CPU: the default chain, stereo
    {
        defaults (v);
        const Sig s = noise (10.0, -18.0);
        const auto t0 = std::chrono::steady_clock::now();
        const Sig o = render (s, v);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("CPU: 10 s of stereo through the default chain in %.3f s (%.1f %% of one core at 48 kHz)\n", secs, secs * 10.0);
        check (secs < 2.0, "CPU: under 20 % of a core", secs);
        (void) o;
    }

    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
