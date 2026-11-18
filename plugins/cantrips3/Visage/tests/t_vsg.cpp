// Offline test for the Visage engine (plain C++, no JUCE).
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Visage/Source plugins/cantrips3/Visage/tests/t_vsg.cpp -o t_vsg && ./t_vsg
// SYNTHETIC input only (noise, and a buzz through formants with syllable swells): it shows the maths, levels and
// behaviour of the controls, not how it sounds on a real voice in a DAW.

#include "VisageDsp.h"
#include <chrono>
#include <cstdio>

using namespace vsg;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static std::vector<float> defaults() { std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def; return v; }

static std::vector<double> voice (double sr, double total, double f0 = 120.0)
{
    std::vector<double> y ((size_t) (total * sr), 0.0);
    sk::Biquad f1, f2, f3; f1.bandpass (sr, 600, 4); f2.bandpass (sr, 1500, 5); f3.bandpass (sr, 2600, 6);
    double ph = 0.0;
    for (size_t i = 0; i < y.size(); ++i)
    {
        const double t = (double) i / sr;
        ph += f0 / sr; if (ph >= 1.0) ph -= 1.0;
        const double saw = 2.0 * ph - 1.0, s = f1.process (saw) + 0.7 * f2.process (saw) + 0.4 * f3.process (saw);
        const double ph2 = std::fmod (t, 0.6);                       // a syllable every 0.6 s: 0.3 s of voice, 0.3 s of quiet
        const double on = ph2 < 0.3 ? std::pow (std::sin (3.14159 * ph2 / 0.3), 1.2) : 0.0;
        y[i] = 0.12 * s * on;
    }
    return y;
}
static std::vector<double> noise (double sr, double len, double amp, unsigned seed = 5)
{
    sk::Rng r; r.seed (seed); std::vector<double> y ((size_t) (len * sr));
    for (auto& v : y) v = amp * r.bip() * 1.732;
    return y;
}
static void run (Dsp& d, const std::vector<double>& in, const std::vector<float>& p, std::vector<double>& oL, std::vector<double>& oR)
{
    d.setParams (p.data());
    oL.assign (in.size(), 0.0); oR.assign (in.size(), 0.0);
    double o[sk::MaxOut];
    for (size_t i = 0; i < in.size(); ++i)
    {
        if ((i & 255) == 0) d.setParams (p.data());
        d.process (in[i], in[i], o);
        oL[i] = o[0]; oR[i] = o[1];
    }
}
static double rms (const std::vector<double>& v, size_t a = 0, size_t b = 0)
{
    if (! b) b = v.size();
    double s = 0; for (size_t i = a; i < b; ++i) s += v[i] * v[i];
    return std::sqrt (s / std::max<size_t> (1, b - a));
}
// level of a sine-probe at hz in the signal (Goertzel, normalised to the amplitude of a sine)
static double bin (const std::vector<double>& v, double sr, double hz, size_t a = 0)
{
    const double w = 2.0 * 3.14159265358979 * hz / sr, cw = 2.0 * std::cos (w);
    double s1 = 0, s2 = 0;
    for (size_t i = a; i < v.size(); ++i) { const double s = v[i] + cw * s1 - s2; s2 = s1; s1 = s; }
    const double re = s1 - s2 * std::cos (w), im = s2 * std::sin (w);
    return 2.0 * std::sqrt (re * re + im * im) / (double) (v.size() - a);
}
static double db (double x) { return 20.0 * std::log10 (std::max (x, 1.0e-12)); }

int main()
{
    const double sr = 48000.0;
    auto vin = voice (sr, 6.0);
    auto nin = noise (sr, 4.0, 0.1);

    // 1. every object x every preset: finite, bounded, and CPU
    {
        double worst = 0.0; double rt = 0.0; int n = 0;
        for (size_t pi = 0; pi < presets().size(); ++pi)
        {
            auto p = presets()[pi].values;
            auto v = defaults(); for (auto& kv : p) v[(size_t) kv.first] = kv.second;
            Dsp d; d.prepare (sr); d.regenerate (7); d.reset();
            std::vector<double> oL, oR;
            const auto t0 = std::chrono::steady_clock::now();
            run (d, vin, v, oL, oR);
            rt += std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); ++n;
            for (size_t i = 0; i < oL.size(); ++i)
            {
                CHECK (std::isfinite (oL[i]) && std::isfinite (oR[i]), "preset %zu NaN at %zu", pi, i);
                worst = std::max (worst, std::max (std::abs (oL[i]), std::abs (oR[i])));
            }
        }
        std::printf ("presets: %d rendered, worst peak %.3f, mean render time %.1f ms for 6 s (%.1fx real time)\n", n, worst, rt / n * 1000.0, 6.0 / (rt / n));
        CHECK (worst <= 1.0, "peak above the ceiling: %.3f", worst);
    }

    // 2. level of each object at its defaults on the voice (Dry 0): the makeup should keep it near the input level
    std::printf ("level (out/in, dB) at defaults:");
    for (int o = 0; o < 7; ++o)
    {
        auto v = defaults(); v[pObject] = (float) o;
        Dsp d; d.prepare (sr); d.regenerate (3); d.reset();
        std::vector<double> oL, oR; run (d, vin, v, oL, oR);
        const double r = db (rms (oL) / rms (vin));
        std::printf (" %s %+.1f", kObjectNames[o], r);
        CHECK (std::abs (r) < 6.0, "%s level off by %.1f dB", kObjectNames[o], r);
    }
    std::printf ("\n");

    // 3. Body: noise through Helmet, Body 0 vs 100: a resonance at the first mode (220 Hz at Size 50 %: x 1 )
    {
        auto v = defaults(); v[pObject] = 0; v[pSize] = 50; v[pRattle] = 0; v[pRust] = 0; v[pBreath] = 0;
        std::vector<double> a, b, c, d2;
        Dsp x; x.prepare (sr); x.regenerate (1); x.reset(); v[pBody] = 0;   run (x, nin, v, a, c);
        Dsp y; y.prepare (sr); y.regenerate (1); y.reset(); v[pBody] = 100; run (y, nin, v, b, d2);
        const size_t skip = (size_t) (0.5 * sr);
        const double f = 220.0;   // the helmet's first mode at Size 50 %
        double rise = db (bin (b, sr, f, skip)) - db (bin (a, sr, f, skip));
        double off = db (bin (b, sr, 3200.0, skip)) - db (bin (a, sr, 3200.0, skip));
        std::printf ("body: +%.1f dB at the first mode, %+.1f dB far away\n", rise, off);
        CHECK (rise > 4.0, "Body does not raise the mode (%.1f dB)", rise);
        CHECK (std::abs (off) < 1.5, "Body changes a far band by %.1f dB", off);
    }

    // 4. Size moves the resonance: find the strongest of the first mode's neighbourhood
    {
        auto v = defaults(); v[pObject] = 4; v[pRattle] = 0; v[pRust] = 0; v[pBreath] = 0; v[pBody] = 100; v[pClosed] = 20;
        double best[2] = { 0, 0 };
        for (int k = 0; k < 2; ++k)
        {
            v[pSize] = k ? 100.0f : 0.0f;
            Dsp x; x.prepare (sr); x.regenerate (1); x.reset();
            std::vector<double> a, b; run (x, nin, v, a, b);
            double bv = 0;
            for (double f = 60; f < 2500; f *= 1.03) { const double m = bin (a, sr, f, (size_t) (0.5 * sr)); if (m > bv) { bv = m; best[k] = f; } }
        }
        std::printf ("size: strongest resonance %.0f Hz at 0 %%, %.0f Hz at 100 %%\n", best[0], best[1]);
        CHECK (best[0] > best[1] * 2.0, "Size does not lower the pitch");
    }

    // 5. Closed: less treble when closed
    {
        auto v = defaults(); v[pObject] = 0; v[pRattle] = 0; v[pRust] = 0; v[pBreath] = 0; v[pBody] = 0;
        double hf[2];
        for (int k = 0; k < 2; ++k)
        {
            v[pClosed] = k ? 100.0f : 0.0f;
            Dsp x; x.prepare (sr); x.regenerate (1); x.reset();
            std::vector<double> a, b; run (x, nin, v, a, b);
            hf[k] = db (bin (a, sr, 6000.0, (size_t) (0.5 * sr)));
        }
        std::printf ("closed: 6 kHz level %.1f dB open, %.1f dB closed\n", hf[0], hf[1]);
        CHECK (hf[0] - hf[1] > 10.0, "Closed does not darken (%.1f dB)", hf[0] - hf[1]);
    }

    // 6. Rattle: ticks only after onsets; none with Rattle 0; silence in = silence out
    {
        auto v = defaults(); v[pObject] = 2; v[pBody] = 0; v[pBreath] = 0; v[pRust] = 0;
        std::vector<double> a, b, c, d2;
        Dsp x; x.prepare (sr); x.regenerate (4); x.reset(); v[pRattle] = 0;   run (x, vin, v, a, b);
        Dsp y; y.prepare (sr); y.regenerate (4); y.reset(); v[pRattle] = 100; run (y, vin, v, c, d2);
        std::vector<double> diff (a.size()); for (size_t i = 0; i < a.size(); ++i) diff[i] = c[i] - a[i];
        const double e = rms (diff);
        std::printf ("rattle: added %.1f dB below the voice\n", db (e / rms (a)));
        CHECK (e > 1.0e-4, "Rattle adds nothing");
        // the quiet half of each syllable still has some ringing, but total silence in must be silence out
        std::vector<double> zero (48000, 0.0);
        Dsp z; z.prepare (sr); z.regenerate (4); z.reset(); std::vector<double> zl, zr; run (z, zero, v, zl, zr);
        CHECK (rms (zl) < 1.0e-9, "silence in gives sound out (%.2e)", rms (zl));
    }

    // 7. Seed: the same seed repeats; another seed rattles differently; Lock Randomness style restart repeats
    {
        auto v = defaults(); v[pRattle] = 100; v[pRust] = 80;
        std::vector<double> a, b, c, d1;
        Dsp x; x.prepare (sr); x.regenerate (11); x.reset(); run (x, vin, v, a, d1);
        Dsp y; y.prepare (sr); y.regenerate (11); y.reset(); run (y, vin, v, b, d1);
        Dsp z; z.prepare (sr); z.regenerate (12); z.reset(); run (z, vin, v, c, d1);
        double same = 0, other = 0; for (size_t i = 0; i < a.size(); ++i) { same = std::max (same, std::abs (a[i] - b[i])); other = std::max (other, std::abs (a[i] - c[i])); }
        std::printf ("seed: same seed max diff %.2e, other seed %.3f\n", same, other);
        CHECK (same == 0.0, "the same seed did not repeat");
        CHECK (other > 1.0e-3, "another seed sounds the same");
    }

    // 8. Dry: Dry 100 with the object very closed still carries the voice
    {
        auto v = defaults(); v[pDry] = 100; v[pClosed] = 100; v[pBody] = 0; v[pBreath] = 0; v[pRattle] = 0;
        Dsp x; x.prepare (sr); x.regenerate (1); x.reset();
        std::vector<double> a, b; run (x, nin, v, a, b);
        const double h = db (bin (a, sr, 6000.0, (size_t) (0.5 * sr)) / bin (nin, sr, 6000.0, (size_t) (0.5 * sr)));
        std::printf ("dry: 6 kHz at %+.1f dB of the input with Dry 100 %%\n", h);
        CHECK (h > -3.0, "Dry does not restore the treble");
    }

    std::printf (fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
