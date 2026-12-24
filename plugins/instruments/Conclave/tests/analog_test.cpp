// Conclave, "Analog": analog_test. Synthetic notes; how warm it sounds is for the ear.
#include "rig.h"
#include <chrono>
using namespace rig;

static double power (const std::vector<float>& x, size_t a, size_t n, double f) { double s = 0, c = 0; for (size_t i = 0; i < n; ++i) { const double w = 0.5 - 0.5 * std::cos (6.283185307 * i / n), p = 6.283185307 * std::fmod (f * i / 48000.0, 1.0); s += w * x[a + i] * std::sin (p); c += w * x[a + i] * std::cos (p); } return std::hypot (s, c) / n * 4; }
static std::vector<float> play (float analog, std::uint32_t seed, int voices, double secs, double* cpu = nullptr, bool turn = false, bool sine = false)
{
    Rig r; r.engine (0, eIdol); r.st.set (glob (uAnalog), turn ? 0.0f : analog); if (sine) r.h[(size_t) layerP (0, 0)] = 0; r.prepare(); r.d->regenerate (seed); for (int k = 0; k < voices; ++k) r.on (45 + 7 * k);
    const auto t = std::chrono::steady_clock::now();
    if (turn) { r.run (12000); for (float a : { 30.0f, 100.0f, 0.0f, 60.0f }) { r.st.set (glob (uAnalog), a); r.push(); r.run (6000); } }
    else r.run ((int) (secs * 48000));
    if (cpu) *cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count() / secs * 100;
    CHECK (r.finite, "not finite"); return r.L;
}

int main()
{
    CHECK (play (30, 7, 3, 1) == play (30, 7, 3, 1), "the same seed gave another take");
    CHECK (play (30, 7, 3, 1) != play (30, 8, 3, 1), "another seed gave the same instrument");
    CHECK (play (30, 7, 3, 1) != play (0, 7, 3, 1), "Analog does nothing");

    // the tolerances over 32 voice cards and a minute
    for (float a : { 0.3f, 1.0f })
    {
        float pitch = 0, gain = 0, cut = 0, time = 0;
        for (int card = 0; card < 32; ++card) for (int k = 0; k < 600; ++k) { Analog q; q.amt = a; q.work (7, card, k * 0.1, 5); pitch = std::max (pitch, std::fabs (q.pitch[0])); gain = std::max (gain, std::fabs (20 * std::log10 (q.gain[0]))); cut = std::max (cut, std::fabs (q.cut[0])); time = std::max (time, std::fabs (q.timeD - 1)); }
        std::printf ("  Analog %3.0f, the most of 32 voices: pitch %.1f cents, cutoff %.1f %%, envelope times %.1f %%, level %.2f dB\n", a * 100, pitch * 100, (std::pow (2.0, cut) - 1) * 100, time * 100, gain);
        CHECK (pitch * 100 < 21 * a && cut < 0.28f * a && time < 0.26f * a && gain < 1.3f * a, "out of bounds");
        std::vector<float> x (48000); for (size_t i = 0; i < x.size(); ++i) x[i] = 0.25f * (float) std::sin (6.283185307 * 220 * i / 48000.0);
        auto y = x; AnalogSat sat; const float drive = 2.0f * std::pow (a, 0.6f); for (size_t i = 0; i + kBlock <= y.size(); i += kBlock) sat.process (x.data() + i, y.data() + i, kBlock, drive, 0.12f);
        const double h1 = power (y, 8000, 32768, 220), h2 = power (y, 8000, 32768, 440), h3 = power (y, 8000, 32768, 660);
        std::printf ("               the mix saturation on a sine of 0.25: 2nd %.2f %%, 3rd %.2f %%, level %+.2f dB\n", 100 * h2 / h1, 100 * h3 / h1, db (h1 / 0.25));
        CHECK (h3 / h1 < 0.025 && h2 / h1 < 0.04, "too much saturation");
    }
    // the amount turned while notes sound: no clicks
    { const auto still = play (0, 7, 3, 1, nullptr, false, true), moved = play (0, 7, 3, 1, nullptr, true, true); const double a = click (still, 12000, 36000), b = click (moved, 12000, 36000); std::printf ("  loudest above 8 kHz, still %.4f, with Analog turned %.4f\n", a, b); CHECK (b < a * 1.5 + 0.001, "a click"); }
    // what it costs, 8 voices
    { double off = 1e9, on = 1e9; for (int k = 0; k < 5; ++k) { double c; play (0, 7, 8, 2, &c); off = std::min (off, c); play (100, 7, 8, 2, &c); on = std::min (on, c); } std::printf ("  8 voices: %.2f %% of a core, with Analog %.2f %%\n", off, on); CHECK ((on - off) / 8 < 1.0, "cpu"); }
    std::printf ("analog: %s\n", fails ? "FAILED" : "ok"); return fails != 0;
}
