// The sub oscillator of a layer: off changes nothing, every shape and octave is finite and sits where it should, at 44.1 to 96 kHz.
#include "rig.h"
#include <cmath>
using namespace rig;

static std::vector<float> play (double sr, float level, int oct, int shape, float drive, int engine = eIdol)
{
    Rig r; r.engine (0, engine); r.st.set (layerS (0, sSub), level); r.st.set (layerS (0, sSubOct), (float) oct); r.st.set (layerS (0, sSubShape), (float) shape); r.st.set (layerS (0, sSubDrive), drive);
    r.prepare (sr); r.on (57); r.run ((int) sr / 2); CHECK (r.finite && r.last[0] < 2.0, "finite and bounded"); return r.L;
}
static double tone (const std::vector<float>& x, double sr, double hz)        // the amplitude of one frequency
{
    double a = 0, b = 0; size_t n = 0; for (size_t i = x.size() / 2; i < x.size(); ++i, ++n) { const double w = 6.283185307 * hz * (double) i / sr; a += x[i] * std::sin (w); b += x[i] * std::cos (w); }
    return n ? 2 * std::sqrt (a * a + b * b) / (double) n : 0;
}
int main()
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        const auto off = play (sr, 0, 1, 0, 0), again = play (sr, 0, 3, 2, 80);
        CHECK (off == again, "level 0 is silent whatever the other settings say");
        for (int oct = 1; oct <= 3; ++oct) for (int shape = 0; shape < 4; ++shape)
        {
            const auto on = play (sr, 80, oct, shape, 0); std::vector<float> only (on.size()); for (size_t i = 0; i < on.size(); ++i) only[i] = on[i] - off[i];
            const double at = tone (only, sr, 220.0 / (1 << oct)), under = tone (only, sr, 110.0 / (1 << oct));
            CHECK (at > 0.01 && at > 6 * under, "%.0f Hz oct %d shape %d: %.4f at its note, %.4f an octave below", sr, oct, shape, at, under);
            if (oct == 1) std::printf ("  %6.0f Hz shape %d: %.1f dB at the sub's note\n", sr, shape, db (at));
        }
        play (sr, 100, 3, 2, 100);
    }
    std::printf (fails ? "%d FAILED\n" : "all passed\n", fails); return fails != 0;
}
