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
        for (const Sig* s : { &pink, &boom, &hot, &quiet })
        {
            const Sig o = render (*s, v);
            char what[160];
            std::snprintf (what, sizeof what, "preset %s: finite", presets()[pi].name); check (finite (o), what);
            std::snprintf (what, sizeof what, "preset %s: peak under +3 dBFS", presets()[pi].name); check (peak (o) < 1.42, what, peak (o));
            if (s == &quiet) { std::snprintf (what, sizeof what, "preset %s: silence in, silence out", presets()[pi].name); check (peak (o) < 1e-9, what, peak (o)); }
            else
            {
                // MATCH is on in every preset: never louder than the input (plain RMS; allow 1 dB for the K-weighting)
                const double din = rmsDb (*s, s->size() / 4), dout = rmsDb (o, o.size() / 4);
                std::snprintf (what, sizeof what, "preset %s: not louder than the input", presets()[pi].name);
                check (dout - din < 1.0, what, dout - din);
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
        defaults (v); v[pMatch] = 0;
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
            { "Delta on", [] (float* p) { p[pDelta] = 1; } }, { "Match off", [] (float* p) { p[pMatch] = 0; } },
            { "Veil HP 20 -> 1000", [] (float* p) { p[vlHp] = 1000; } }, { "Veil slope 12 -> 48", [] (float* p) { p[vlSlope] = 2; } },
            { "Litany low -12 -> +12", [] (float* p) { p[eqLg] = 12; } }, { "Binding FET -> Opto", [] (float* p) { p[cpChar] = 0; } },
            { "Binding threshold -60", [] (float* p) { p[cpThr] = -60; } }, { "Undertow -100 -> +100", [] (float* p) { p[unWeight] = 100; } },
            { "Input +12 dB", [] (float* p) { p[pInput] = 12; } }, { "Output -24 dB", [] (float* p) { p[pOutput] = -24; } },
        };
        for (auto& cs : cases)
        {
            defaults (v); v[vlHp] = 20; v[vlSlope] = 0; v[eqLg] = -12; v[cpChar] = 2; v[unWeight] = -100; v[pMatch] = 1;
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
        check (cut < -3.0 && cut > -9.0, "Make Room: the low mids down 3..9 dB while the lows play", cut);
    }
    {
        // Binding: 4:1 at -18 on a -6 dBFS sine takes about 9 dB; the characters differ
        defaults (v); v[pMatch] = 0;
        for (int m : { vlIn, eqIn, hsIn, brIn, unIn, rvIn, lmIn }) v[m] = 0;
        v[cpAuto] = 0; v[cpMake] = 0; v[cpThr] = -18; v[cpRatio] = 4;
        const Sig s = sine (1.5, 1000, an::dbToLin (-6.0));
        double prev = 999;
        for (int ch = 0; ch < 4; ++ch)
        {
            v[cpChar] = (float) ch;
            const Sig o = render (s, v);
            const double gr = rmsDb (s, 48000) - rmsDb (o, 48000);
            std::printf ("Binding %s: %.1f dB taken off a -6 dBFS sine (4:1 at -18)\n", kChar[ch], gr);
            check (gr > 5.0 && gr < 13.0, "Binding: about 9 dB of gain reduction", gr);
            check (std::abs (gr - prev) > 0.05, "Binding: the characters differ", gr - prev);
            prev = gr;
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

    // 6. surround: a 7.1 frame, LFE untouched, nothing above 8
    {
        Dsp d; d.prepare (SR); defaults (v); v[pMatch] = 0; v[unWeight] = -100; d.setParams (v);
        double in[8], o[8], lfeErr = 0; bool ok = true;
        for (int i = 0; i < 48000; ++i)
        {
            for (int c = 0; c < 8; ++c) in[c] = 0.2 * std::sin (2.0 * an::kPi * (40.0 + 13.0 * c) * i / SR);
            d.processMulti (in, 8, o);
            for (int c = 0; c < 8; ++c) ok &= std::isfinite (o[c]);
            lfeErr = std::max (lfeErr, std::abs (o[3] - in[3]));
        }
        check (ok, "7.1: finite");
        check (lfeErr < 1e-9, "7.1: the LFE passes untouched", lfeErr);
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
