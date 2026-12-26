// Per-slice level, pitch, fades and reverse: flat settings change nothing, each one does what it says, and they survive the text of a sound.
#include "rig.h"
#include "CabalStateText.h"
using namespace rig;

static std::vector<float> play (const cnc::SliceFx* fx)
{
    Rig r; r.engine (0, eWitness, false); r.st.set (layerS (0, sOpt), 1); r.st.set (glob (uDrift), 0); r.st.set (filterS (0, gOn), 0);
    auto d = std::make_shared<LayerData>(); d->sound = recording(); d->slices = { 0.0f, 0.25f, 0.5f, 0.75f }; if (fx) d->sliceFx = { *fx };
    r.d->setLayer (0, d); r.prepare(); r.on (36); r.run (24000); CHECK (r.finite, "not finite"); return r.L;
}
static double rmsOf (const std::vector<float>& x, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b && i < x.size(); ++i) s += (double) x[i] * x[i]; return std::sqrt (s / (double) (b - a)); }
static int crossings (const std::vector<float>& x) { int n = 0; for (size_t i = 481; i < 9600; ++i) n += (x[i - 1] < 0) != (x[i] < 0); return n; }

int main()
{
    const auto base = play (nullptr); cnc::SliceFx flat; CHECK (play (&flat) == base, "a flat setting changes the sound");
    cnc::SliceFx q; q.gain = -6; const auto quiet = play (&q); const double drop = 20 * std::log10 (rmsOf (quiet, 480, 9600) / rmsOf (base, 480, 9600)); CHECK (std::abs (drop + 6) < 2.0, "level -6 dB gives %.1f dB", drop);
    cnc::SliceFx up; up.tune = 12; CHECK (crossings (play (&up)) > crossings (base) * 3 / 2, "an octave up does not raise the pitch");
    cnc::SliceFx in; in.attack = 50; CHECK (rmsOf (play (&in), 0, 1000) < 0.3 * rmsOf (base, 0, 1000), "fade in does not soften the start");
    cnc::SliceFx out; out.release = 60; CHECK (rmsOf (play (&out), 18000, 23000) < 0.5 * rmsOf (base, 18000, 23000), "fade out does not soften the end");
    cnc::SliceFx back; back.reverse = true; const auto rev = play (&back); CHECK (rev != base && rmsOf (rev, 0, 12000) > 0.001, "reverse does nothing or is silent");

    cnc::State s; s.nSlices[2] = 4; for (int i = 0; i < 4; ++i) s.slice[2][(size_t) i] = 0.25f * (float) i; const std::string plain_ = cnc::text::write (s, false);
    CHECK (plain_.find ("slfx") == std::string::npos, "flat slices are written");
    s.sliceFx[2][3] = { -6, 7, 10, 20, true }; const std::string t = cnc::text::write (s, false); cnc::State b; std::vector<float> h ((size_t) kNumParams);
    CHECK (cnc::text::read (t, b, h.data()) && b.sliceFx[2][3] == s.sliceFx[2][3] && b.sliceFx[2][0].flat(), "the setting does not come back");
    if (fails == 0) std::printf ("slice_test: all passed\n"); else std::printf ("%d FAILED\n", fails); return fails != 0;
}
