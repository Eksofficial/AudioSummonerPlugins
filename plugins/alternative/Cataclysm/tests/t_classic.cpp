// The 2.x engine (CataclysmClassicDsp.h), as it was in 2.6.1: old sessions play on it. Engine tests (plain C++, synthetic only):
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Cataclysm/Source plugins/alternative/Cataclysm/tests/t_classic.cpp
#include "CataclysmClassicDsp.h"
#include "SkMeter.h"
#include <chrono>
#include <cstdio>
#include <functional>
#include <string>

using namespace cat2;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (! (c)) { ++fails; std::printf ("FAIL line %d: ", __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
static const double SR = 48000.0;
using P = std::vector<float>;
struct Sig { std::vector<double> L, R; };
static P defaults() { P p (kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def; return p; }
static P presetParams (int k) { return sk::presetValues (presets()[(size_t) k], kParams, kNumParams); }
static double db (double x) { return 20.0 * std::log10 (std::max (1e-12, x)); }

static uint32_t hsh (uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
static double noise (int i, uint32_t salt) { return (double) (hsh ((uint32_t) i * 2654435761u + salt) >> 8) / 8388608.0 - 1.0; }

// ---- synthetic sounds
static Sig kick (double sec, double amp = 0.8)
{
    Sig s; const int n = (int) (sec * SR); s.L.assign ((size_t) n, 0.0); s.R = s.L;
    double ph = 0;
    for (int i = 0; i < n; ++i) { const double t = (double) i / SR; const double f = 50.0 + 90.0 * std::exp (-t / 0.03); ph += f / SR; s.L[(size_t) i] = s.R[(size_t) i] = amp * std::sin (6.2831853 * ph) * std::exp (-t / 0.13); }
    return s;
}
static Sig repeat (const Sig& one, double every, double sec)
{
    Sig s; const int n = (int) (sec * SR); s.L.assign ((size_t) n, 0.0); s.R = s.L;
    for (int k = 0; (double) k * every < sec; ++k) { const size_t o = (size_t) ((double) k * every * SR); for (size_t i = 0; i < one.L.size() && o + i < (size_t) n; ++i) { s.L[o + i] += one.L[i]; s.R[o + i] += one.R[i]; } }
    return s;
}
static Sig footstep (double amp = 0.5)   // a low thud: noise through a low-pass at 160 Hz, a quick decay, and a click
{
    Sig s; const int n = (int) (0.5 * SR); s.L.assign ((size_t) n, 0.0); s.R = s.L; double lp = 0, lp2 = 0; const double c = std::exp (-6.2831853 * 160.0 / SR);
    for (int i = 0; i < n; ++i) { const double t = (double) i / SR; lp = c * lp + (1 - c) * noise (i, 11); lp2 = c * lp2 + (1 - c) * lp; const double x = (lp2 * 9.0 + 0.2 * noise (i, 12) * std::exp (-t / 0.004)) * std::exp (-t / 0.07) * amp; s.L[(size_t) i] = x; s.R[(size_t) i] = x * 0.9; }
    return s;
}
static Sig voice (double sec, double f0 = 120.0, double amp = 0.3)   // a pulse train through two resonators: the low content is the pitch and its first harmonics
{
    Sig s; const int n = (int) (sec * SR); s.L.assign ((size_t) n, 0.0); s.R = s.L;
    sk::Biquad a, b; a.bandpass (SR, 500.0, 5.0); b.bandpass (SR, 1500.0, 7.0); double ph = 0;
    for (int i = 0; i < n; ++i) { ph += f0 / SR; double e = 0; if (ph >= 1.0) { ph -= 1.0; e = 1.0; } const double x = (a.process (e) * 1.0 + b.process (e) * 0.6 + 0.05 * e) * amp * 3.0 * (0.6 + 0.4 * std::sin (6.2831853 * 3.0 * (double) i / SR)); s.L[(size_t) i] = s.R[(size_t) i] = x; }
    return s;
}
static Sig mix (double sec)   // a kick on every beat, a noise snare on the 2s and 4s, a hat, a bass line and a pad
{
    Sig s = repeat (kick (0.45, 0.7), 0.5, sec);
    const int n = (int) (sec * SR);
    for (int i = 0; i < n; ++i)
    {
        const double t = (double) i / SR, beat = std::fmod (t, 0.5), bar = std::fmod (t, 1.0);
        const double snare = bar >= 0.5 && beat < 0.15 ? noise (i, 3) * std::exp (-beat / 0.05) * 0.35 : 0.0;
        const double hat = beat < 0.03 ? noise (i, 4) * std::exp (-beat / 0.01) * 0.12 : 0.0;
        const double bass = 0.18 * std::sin (6.2831853 * 55.0 * t) * (0.5 + 0.5 * std::sin (6.2831853 * 0.5 * t)) + 0.05 * std::sin (6.2831853 * 110.0 * t);
        const double pad = 0.05 * std::sin (6.2831853 * 440.0 * t) + 0.04 * std::sin (6.2831853 * 660.0 * t);
        s.L[(size_t) i] += snare + hat + bass + pad; s.R[(size_t) i] += snare * 0.9 + hat * 1.1 + bass + pad * 0.8;
    }
    for (auto& x : s.L) x *= 0.5;
    for (auto& x : s.R) x *= 0.5;
    return s;
}
static Sig sineAt (double hz, double amp, double sec, double until = -1)
{
    Sig s; const int n = (int) (sec * SR); s.L.assign ((size_t) n, 0.0); s.R = s.L;
    for (int i = 0; i < n; ++i) { const double t = (double) i / SR; if (until >= 0 && t > until) break; s.L[(size_t) i] = s.R[(size_t) i] = amp * std::sin (6.2831853 * hz * t); }
    return s;
}

struct Run { std::vector<double> L, R; bool finite = true; double peak = 0; int lat = 0; };
static Run run (const P& p, const Sig& in, bool pad = true)
{
    Dsp d; d.prepare (SR); d.setParams (p.data());
    Run r; r.lat = d.getLatencySamples(); double o[8];
    const size_t n = in.L.size() + (pad ? (size_t) r.lat : 0);
    for (size_t i = 0; i < n; ++i)
    {
        const double l = i < in.L.size() ? in.L[i] : 0.0, rr = i < in.R.size() ? in.R[i] : 0.0;
        d.process (l, rr, o);
        if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) r.finite = false;
        r.L.push_back (o[0]); r.R.push_back (o[1]); r.peak = std::max (r.peak, std::max (std::abs (o[0]), std::abs (o[1])));
    }
    return r;
}
static double goertzel (const std::vector<double>& v, size_t a, size_t b, double f)
{
    double re = 0, im = 0; for (size_t i = a; i < std::min (b, v.size()); ++i) { const double ph = 6.2831853 * f * (double) i / SR; re += v[i] * std::cos (ph); im += v[i] * std::sin (ph); }
    return std::sqrt (re * re + im * im) / (double) (b - a) * 2.0;
}
// rms of a band (a 2nd-order high-pass and low-pass pair, twice)
static double bandRms (const std::vector<double>& v, double lo, double hi, size_t a = 0, size_t b = 0)
{
    if (b == 0) b = v.size();
    sk::Biquad h1, h2, l1, l2; h1.highpass (SR, lo, 0.7071); h2.highpass (SR, lo, 0.7071); l1.lowpass (SR, hi, 0.7071); l2.lowpass (SR, hi, 0.7071);
    double s = 0; size_t n = 0;
    for (size_t i = 0; i < b && i < v.size(); ++i) { const double y = l2.process (l1.process (h2.process (h1.process (v[i])))); if (i >= a) { s += y * y; ++n; } }
    return n ? std::sqrt (s / (double) n) : 0.0;
}
static double lufs (const std::vector<double>& v) { sk::LoudMeter m; m.prepare (SR); for (double x : v) m.process (x, x); return m.shortTerm(); }
static std::vector<double> delayed (const std::vector<double>& v, int lat) { std::vector<double> r (v.size(), 0.0); for (size_t i = (size_t) lat; i < v.size(); ++i) r[i] = v[i - (size_t) lat]; return r; }

int main()
{
    // ---- 1. with nothing added the loudness at every frequency is the input's (the crossover only turns the phase), and every preset leaves Output at 0 dB
    {
        P p = defaults(); p[pAmount] = 0; p[pMono] = 0; p[pTight] = 0; p[pSat] = 0; p[pDryLows] = 0; p[pDrop] = 0;
        const Sig m = mix (4.0);
        const Run r = run (p, m);
        const auto ref = delayed (m.L, r.lat);
        double worst = 0;
        for (double edge : { 25.0, 50.0, 80.0, 120.0, 200.0, 600.0, 3000.0 })
        {
            const double a = db (bandRms (r.L, edge, edge * 1.6, (size_t) (1 * SR))), b = db (bandRms (ref, edge, edge * 1.6, (size_t) (1 * SR)));
            worst = std::max (worst, std::abs (a - b));
        }
        const double dLoud = lufs (r.L) - lufs (ref);
        std::printf ("nothing added: the loudness of every band within %.2f dB of the input, the whole %+.3f LU\n", worst, dLoud);
        CHECK (worst < 0.35, "not the input: %f dB", worst);
        CHECK (std::abs (dLoud) < 0.05, "loudness changed by %f", dLoud);
        for (size_t k = 0; k < presets().size(); ++k)
            CHECK (std::abs (presetParams ((int) k)[pOutput]) < 1e-6, "preset %zu has Output at %.1f dB", k, presetParams ((int) k)[pOutput]);
    }

    // ---- 2. the sub is an octave down, made from the sound, and follows its level; it is silent when the sound is
    {
        P p = defaults(); p[pListen] = 1; p[pSub] = 100; p[pHarm] = 0; p[pBody] = 0; p[pPunch] = 0; p[pTight] = 0; p[pSat] = 0;
        const Run r = run (p, sineAt (80.0, 0.3, 2.0, 1.0));
        const size_t a = (size_t) (0.4 * SR), b = (size_t) (0.9 * SR), c = (size_t) (1.4 * SR);
        const double s40 = goertzel (r.L, a, b, 40.0), s80 = goertzel (r.L, a, b, 80.0), s20 = goertzel (r.L, a, b, 20.0);
        const double after = bandRms (r.L, 20.0, 400.0, c, r.L.size());
        std::printf ("80 Hz sine 0.3: the sub at 40 Hz %.3f, left at 80 Hz %.3f, at 20 Hz %.3f; after the sound stops %.1f dB\n", s40, s80, s20, db (after));
        CHECK (s40 > 0.25 && s40 > 4.0 * s80 && s40 > 4.0 * s20, "no clean octave down: 40 Hz %f, 80 Hz %f, 20 Hz %f", s40, s80, s20);
        CHECK (db (after) < -60.0, "the sub rings on after the sound stops (%f dB)", db (after));
        // it follows the level: half the input is half the sub
        const Run r2 = run (p, sineAt (80.0, 0.15, 2.0, 1.0));
        const double half = goertzel (r2.L, a, b, 40.0);
        std::printf ("half the level: the sub is %.1f dB lower\n", db (s40) - db (half));
        CHECK (std::abs (db (s40) - db (half) - 6.0) < 1.5, "the sub does not follow the level: %f dB", db (s40) - db (half));
        // 2 octaves: 20 Hz
        P q = p; q[pSubOct] = 1;
        const Run r4 = run (q, sineAt (80.0, 0.3, 2.0, 1.0));
        const double o2 = goertzel (r4.L, a, b, 20.0), o1 = goertzel (r4.L, a, b, 40.0);
        std::printf ("2 octaves: 20 Hz %.3f, 40 Hz %.3f\n", o2, o1);
        CHECK (o2 > 0.2 && o2 > 3.0 * o1, "no second octave");
        // it does not make a sub of what is not low: a 1 kHz sine adds nothing below 400 Hz
        const Run hi = run (p, sineAt (1000.0, 0.3, 1.5, 1.0));
        CHECK (db (bandRms (hi.L, 20.0, 400.0, (size_t) (0.3 * SR), (size_t) (0.9 * SR))) < -70.0, "a sub from a 1 kHz tone");
        // the gate: quiet noise does not become rumble
        Sig nz; nz.L.assign ((size_t) (2 * SR), 0.0); nz.R = nz.L; for (size_t i = 0; i < nz.L.size(); ++i) nz.L[i] = nz.R[i] = 0.004 * noise ((int) i, 5);
        const Run rn = run (p, nz);
        std::printf ("-48 dB noise in: the added sub %.1f dB\n", db (bandRms (rn.L, 20.0, 100.0, (size_t) (0.5 * SR))));
        CHECK (db (bandRms (rn.L, 20.0, 100.0, (size_t) (0.5 * SR))) < -75.0, "noise became rumble");
    }

    // ---- 3. harmonics: a 60 Hz sine gains 120 and 180 Hz, level with the sound; nothing else
    {
        P p = defaults(); p[pListen] = 1; p[pSub] = 0; p[pHarm] = 100; p[pBody] = 0; p[pPunch] = 0; p[pTight] = 0; p[pSat] = 0;
        const Run r = run (p, sineAt (60.0, 0.4, 2.0));
        const size_t a = (size_t) (0.5 * SR), b = (size_t) (1.8 * SR);
        const double h2 = goertzel (r.L, a, b, 120.0), h3 = goertzel (r.L, a, b, 180.0), f1 = goertzel (r.L, a, b, 60.0);
        std::printf ("60 Hz sine 0.4: added 120 Hz %.3f, 180 Hz %.3f, 60 Hz %.3f\n", h2, h3, f1);
        CHECK (h2 > 0.05 && h2 > 2.0 * f1, "no harmonics: 120 Hz %f, 60 Hz %f", h2, f1);
        const Run r2 = run (p, sineAt (60.0, 0.2, 2.0));
        const double h2b = goertzel (r2.L, a, b, 120.0);
        CHECK (std::abs (db (h2) - db (h2b) - 6.0) < 2.0, "the harmonics do not follow the level: %f dB", db (h2) - db (h2b));
        P q = p; q[pHarm] = 0;
        const Run r0 = run (q, sineAt (60.0, 0.4, 2.0));
        CHECK (db (bandRms (r0.L, 20.0, 2000.0, a, b)) < -80.0, "Harmonics 0 adds something");
    }

    // ---- 4. body: a shelf of the dial's size at the low end, nothing at 1 kHz
    {
        P p = defaults(); p[pListen] = 0; p[pSub] = 0; p[pHarm] = 0; p[pBody] = 6; p[pPunch] = 0; p[pTight] = 0; p[pSat] = 0; p[pBodyFreq] = 80; p[pMono] = 0;
        const Run lo = run (p, sineAt (45.0, 0.1, 2.0)), hi = run (p, sineAt (1000.0, 0.1, 2.0));
        const size_t a = (size_t) (0.5 * SR), b = (size_t) (1.8 * SR);
        const double gLo = db (goertzel (lo.L, a, b, 45.0)) - db (0.1), gHi = db (goertzel (hi.L, a, b, 1000.0)) - db (0.1);
        std::printf ("Body 6 dB at 80 Hz: 45 Hz %+.1f dB, 1 kHz %+.2f dB\n", gLo, gHi);
        CHECK (gLo > 4.0 && gLo < 7.5, "body gain at 45 Hz %f", gLo);
        CHECK (std::abs (gHi) < 0.05, "body changes 1 kHz by %f dB", gHi);
    }

    // ---- 5. punch lands the attack harder, and Tight evens the low band out
    {
        P base = defaults(); base[pSub] = 0; base[pHarm] = 0; base[pBody] = 0; base[pPunch] = 0; base[pTight] = 0; base[pSat] = 0;
        P pun = base; pun[pPunch] = 100;
        const Sig k = repeat (kick (0.45, 0.6), 0.5, 3.0);
        const Run r0 = run (base, k), r1 = run (pun, k);
        auto peakIn = [&] (const std::vector<double>& v, double a, double b) { double m = 0; for (size_t i = (size_t) (a * SR); i < (size_t) (b * SR); ++i) m = std::max (m, std::abs (v[i])); return m; };
        const double a0 = peakIn (r0.L, 1.0, 1.1), a1 = peakIn (r1.L, 1.0, 1.1), t0 = peakIn (r0.L, 1.2, 1.4) + 1e-9, t1 = peakIn (r1.L, 1.2, 1.4) + 1e-9;
        std::printf ("punch 100: the attack peak %+.1f dB, the tail %+.1f dB\n", db (a1) - db (a0), db (t1) - db (t0));
        CHECK (db (a1) - db (a0) > 1.5, "the attack is not louder");
        CHECK (db (a1) - db (a0) > db (t1) - db (t0) + 1.0, "the tail grew as much as the attack");
        // tight: the loudest low-band level against the average falls
        P ti = base; ti[pTight] = 100; ti[pBody] = 6;
        P no = base; no[pBody] = 6;
        const Sig m = mix (4.0);
        const Run a = run (no, m), b = run (ti, m);
        auto range = [&] (const std::vector<double>& v)   // the spread of the low band's level (30 to 120 Hz, 50 ms windows): the lower, the more even
        {
            sk::Biquad h1, h2, l1, l2; h1.highpass (SR, 30.0, 0.7071); h2.highpass (SR, 30.0, 0.7071); l1.lowpass (SR, 120.0, 0.7071); l2.lowpass (SR, 120.0, 0.7071);
            std::vector<double> e; double s = 0; int n = 0;
            for (size_t i = 0; i < v.size(); ++i) { const double y = l2.process (l1.process (h2.process (h1.process (v[i])))); s += y * y; if (++n == 2400) { if (i > (size_t) SR) e.push_back (db (std::sqrt (s / n))); s = 0; n = 0; } }
            std::sort (e.begin(), e.end());
            return e[(size_t) ((double) e.size() * 0.95)] - e[(size_t) ((double) e.size() * 0.2)];
        };
        std::printf ("tight 100: the spread of the low band's level %.1f dB -> %.1f dB\n", range (a.L), range (b.L));
        CHECK (range (b.L) < range (a.L) - 1.0, "Tight does not tighten");
    }

    // ---- 6. dry lows, mono lows and the untouched highs
    {
        P p = defaults(); p[pAmount] = 0; p[pTight] = 0; p[pSat] = 0; p[pDryLows] = -60;
        const Sig m = mix (3.0);
        const Run r = run (p, m);
        const auto ref = delayed (m.L, r.lat);
        CHECK (db (bandRms (r.L, 25.0, 45.0, (size_t) (1 * SR))) < db (bandRms (ref, 25.0, 45.0, (size_t) (1 * SR))) - 24.0, "Dry Lows off leaves the lows");
        const double hiOut = db (bandRms (r.L, 800.0, 8000.0, (size_t) (1 * SR))), hiIn = db (bandRms (ref, 800.0, 8000.0, (size_t) (1 * SR)));
        std::printf ("lows off: highs %.2f dB against %.2f dB in\n", hiOut, hiIn);
        CHECK (std::abs (hiOut - hiIn) < 0.2, "the highs changed by %f dB", hiOut - hiIn);
        // mono lows: a side-only 60 Hz sine has no low side left
        Sig side; side.L = sineAt (40.0, 0.3, 1.5).L; side.R = side.L; for (auto& x : side.R) x = -x;
        P q = defaults(); q[pAmount] = 0; q[pMono] = 1; q[pTight] = 0; q[pSat] = 0;
        const Run rs = run (q, side);
        CHECK (db (bandRms (rs.L, 20.0, 110.0, (size_t) (0.5 * SR))) < -45.0, "the lows are not mono");
    }

    // ---- 7. every preset on four kinds of sound: it adds low end, leaves everything above it alone, stays under the ceiling, keeps its loudness in check
    {
        struct Case { const char* name; Sig s; };
        const Case cases[4] = { { "kick", repeat (kick (0.45, 0.35), 0.5, 5.0) }, { "footsteps", repeat (footstep (0.3), 0.5, 5.0) }, { "voice", voice (5.0) }, { "mix", mix (5.0) } };
        double lowest = 99, highest = -99, loudest = -99;
        for (size_t k = 0; k < presets().size(); ++k)
        {
            const P p = presetParams ((int) k);
            for (const auto& c : cases)
            {
                const Run r = run (p, c.s);
                const auto ref = delayed (c.s.L, r.lat);
                const size_t a = (size_t) (1.0 * SR);
                const double lowIn = db (bandRms (ref, 20.0, 140.0, a)), lowOut = db (bandRms (r.L, 20.0, 140.0, a));
                const double hiIn = db (bandRms (ref, 900.0, 12000.0, a)), hiOut = db (bandRms (r.L, 900.0, 12000.0, a));
                const double dl = lowOut - lowIn, dh = hiOut - hiIn;
                const double dLoud = lufs (r.L) - lufs (ref);
                lowest = std::min (lowest, dl); highest = std::max (highest, dl); loudest = std::max (loudest, dLoud);
                CHECK (r.finite && r.peak < 1.0, "%s on %s: finite %d peak %f", presets()[k].name, c.name, r.finite, r.peak);
                if (std::string (c.name) == "mix" || std::string (c.name) == "voice")   // (a kick has no highs to speak of; saturation adds some)
                    CHECK (std::abs (dh) < 0.6, "%s on %s: the highs changed by %.2f dB", presets()[k].name, c.name, dh);
                CHECK (dLoud < 10.5, "%s on %s: %+.1f LU louder", presets()[k].name, c.name, dLoud);
                CHECK (dl < 16.0, "%s on %s: %+.1f dB of low end is too much", presets()[k].name, c.name, dl);
                if (std::string (presets()[k].name) != "Gentle Lift" && std::string (presets()[k].name) != "Voice Body" && std::string (presets()[k].name) != "Dialogue Warmth" && std::string (presets()[k].name) != "Small Speakers")
                    if (std::string (c.name) != "voice") CHECK (dl > 1.5, "%s on %s adds only %+.1f dB of low end", presets()[k].name, c.name, dl);
            }
        }
        std::printf ("all presets on four sounds: the low band (20 to 140 Hz) changes by %+.1f to %+.1f dB, the loudest preset is %+.1f LU\n", lowest, highest, loudest);
    }

    // ---- 8. the drop only appears on hits, and not at all at 0
    {
        P p = defaults(); p[pListen] = 1; p[pSub] = 0; p[pHarm] = 0; p[pBody] = 0; p[pPunch] = 0; p[pTight] = 0; p[pSat] = 0; p[pMono] = 0; p[pDrop] = 100; p[pDropFreq] = 40; p[pDropTime] = 0.6f;
        const Sig fs = repeat (footstep (0.6), 1.0, 3.0);
        const Run r = run (p, fs);
        const double on = bandRms (r.L, 25.0, 80.0, (size_t) (1.0 * SR), (size_t) (1.4 * SR)), gap = bandRms (r.L, 25.0, 80.0, (size_t) (1.9 * SR), (size_t) (1.99 * SR));
        std::printf ("drop: %.1f dB after a hit, %.1f dB just before the next\n", db (on), db (gap));
        CHECK (db (on) > -40.0 && db (on) > db (gap) + 12.0, "the drop is not on the hits");
        P q = p; q[pDrop] = 0;
        const Run r0 = run (q, fs);
        CHECK (db (bandRms (r0.L, 25.0, 400.0, (size_t) (1 * SR))) < -80.0, "Drop 0 adds something");
    }

    // ---- 9. robustness: same input, same output; extremes; sample rates; fuzz; speed
    {
        const Sig m = mix (3.0);
        const P p = presetParams (5);
        const Run a = run (p, m), b = run (p, m);
        CHECK (a.L == b.L && a.R == b.R, "two runs differ");
        sk::Rng rng; rng.seed (21);
        for (int t = 0; t < 40; ++t)
        {
            P q = defaults();
            for (int i = 0; i < kNumParams; ++i)
            {
                const auto& pi = kParams[i];
                if (pi.kind == 0) q[(size_t) i] = (float) rng.range (pi.lo, pi.hi); else if (pi.kind == 1) q[(size_t) i] = rng.chance (0.5) ? 1.0f : 0.0f; else q[(size_t) i] = (float) rng.below ((int) pi.hi + 1);
            }
            q[pOutput] = 0.0f; q[pCeiling] = -1.0f;
            const Run r = run (q, m);
            CHECK (r.finite && r.peak < 1.0, "fuzz %d finite %d peak %f", t, r.finite, r.peak);
        }
        Sig loud = mix (2.0); for (auto& x : loud.L) x *= 3.0; for (auto& x : loud.R) x *= 3.0;
        P h = presetParams ((int) presets().size() - 1); h[pCeiling] = -1.0f;
        const Run rl = run (h, loud);
        CHECK (rl.finite && rl.peak < 0.9, "loud input over the ceiling: %f", rl.peak);
        const auto t0 = std::chrono::steady_clock::now();
        const Run rt = run (presetParams ((int) presets().size() - 1), mix (20.0));
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("cost: %.0f x real time (Huge, with the analyser)\n", 20.0 / sec);
        CHECK (rt.finite && 20.0 / sec > 12.0, "too slow: %.1f x", 20.0 / sec);
    }


    // ---- 2.1: it never clips and never sizzles (every preset, every sub shape and octave, loud and quiet, low and busy sounds)
    {
        auto sweep = [] () { Sig s; const int n = (int) (3.0 * SR); s.L.assign ((size_t) n, 0.0); s.R = s.L; double ph = 0; for (int i = 0; i < n; ++i) { const double t = (double) i / SR; ph += (30.0 + 120.0 * t / 3.0) / SR; s.L[(size_t) i] = s.R[(size_t) i] = 0.9 * std::sin (6.2831853 * ph); } return s; };
        const std::vector<std::pair<const char*, Sig>> sounds = { { "kick", repeat (kick (0.5, 0.95), 0.5, 3.0) }, { "sweep", sweep() }, { "voice", voice (2.0) },
                                                                    { "footstep", repeat (footstep (0.9), 0.5, 3.0) }, { "mix", mix (4.0) }, { "full-scale kick", repeat (kick (0.5, 1.0), 0.5, 3.0) } };
        double worstPeak = 0, worstHf = -200, worstJump = 0; int runs = 0;
        // (a) the output stays under the ceiling, in every preset, on every sound at full scale
        for (int k = 0; k < (int) presets().size(); ++k)
            for (const auto& s : sounds)
            {
                Sig loud = s.second; for (auto& x : loud.L) x = std::max (-1.0, std::min (1.0, x * 1.6)); for (auto& x : loud.R) x = std::max (-1.0, std::min (1.0, x * 1.6));
                const P q = presetParams (k); const Run r = run (q, loud);
                const double ceil = std::pow (10.0, q[pCeiling] / 20.0);
                worstPeak = std::max (worstPeak, r.peak / ceil); ++runs;
                CHECK (r.finite && r.peak <= ceil * 1.002 + 1e-4, "preset %d (%s) on %s peaks %.4f over ceiling %.4f", k, presets()[(size_t) k].name, s.first, r.peak, ceil);
            }
        // (b) the added sound (Listen: only what is added) has no sizzle: almost nothing above the low band, and no steps, whatever the sub shape
        for (int shape = 0; shape < 6; ++shape)
            for (int oct = 0; oct < 3; ++oct)
                for (const auto& s : sounds)
                {
                    P q = defaults(); q[pSub] = 100; q[pSubOct] = (float) oct; q[pSubShape] = (float) shape; q[pHarm] = 0; q[pBody] = 0; q[pPunch] = 0; q[pTight] = 0; q[pSat] = 0; q[pListen] = 1; q[pCeiling] = 0.0f;
                    const Run r = run (q, s.second);
                    const size_t a = (size_t) (0.5 * SR);
                    const double hf = bandRms (r.L, 700.0, 20000.0, a), lf = bandRms (r.L, 20.0, 300.0, a);
                    double jump = 0, pk = 1e-9; for (size_t i = a + 1; i < r.L.size(); ++i) { jump = std::max (jump, std::abs (r.L[i] - r.L[i - 1])); pk = std::max (pk, std::abs (r.L[i])); }
                    const double hfDb = db (hf / std::max (lf, 1e-9));
                    worstHf = std::max (worstHf, lf > 1e-4 ? hfDb : -200.0); worstJump = std::max (worstJump, jump / pk); ++runs;
                    CHECK (lf < 1e-4 || hfDb < -34.0, "sizzle: shape %d octaves %d on %s: %.1f dB of the added sound is above 700 Hz", shape, oct, s.first, hfDb);
                    CHECK (jump < 0.12 * std::max (pk, 0.05), "sizzle: shape %d octaves %d on %s steps by %.3f of peak %.3f", shape, oct, s.first, jump, pk);
                }
        // (c) the sound above the low band is not touched: the high band of the output is the input's, delayed
        for (int k = 0; k < (int) presets().size(); ++k)
        {
            const Sig m4 = mix (3.0); const P q = presetParams (k); const Run r = run (q, m4);
            if (q[pDryLows] <= -59.0f) continue;
            const auto dly = delayed (m4.L, r.lat);
            const double a = bandRms (r.L, 1500.0, 12000.0, (size_t) (0.5 * SR)), b = bandRms (dly, 1500.0, 12000.0, (size_t) (0.5 * SR));
            CHECK (std::abs (db (a / std::max (b, 1e-9))) < 1.2, "preset %d (%s): the band above 1.5 kHz changed by %.2f dB", k, presets()[(size_t) k].name, db (a / std::max (b, 1e-9)));
        }
        std::printf ("no clip, no sizzle: %d runs; worst peak %.4f of the ceiling, worst added-sound highs %.1f dB below the lows, worst step %.3f of peak\n", runs, worstPeak, -worstHf, worstJump);
    }

    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
