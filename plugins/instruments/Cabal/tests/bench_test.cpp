// Cabal Bench FX: on a track the modulators run with nothing to strike them, and hits restart the envelopes.
// g++ -std=c++17 -O2 -DCABAL_BENCH=1 -I ../../../Common/Source/SummonerKit -I Source -I ../../../retired/Ashes/Source -I ../../../retired/Gurdy/Source -I ../Forged/Source -I ../../../retired/Hailstone/Source -I ../Testudo/Source -I ../Caltrop/Source -I ../Palisade/Source -I ../Springald/Source -I ../Deadfall/Source -I ../../cantrips/Gnomicide/Source -I ../../cantrips3/Reaver/Source tests/bench_test.cpp
#define CABAL_FX 1
#include "rig.h"
using namespace rig;

// the output's level in 50 ms windows, with a steady quiet noise in, and one loud hit at `hit` seconds (below 0: none)
static std::vector<double> levels (int source, double hit, bool row, bool drive = false, std::vector<float>* wave = nullptr)
{
    Rig r; r.d->factory = &makeSpirit;
    r.engine (0, eNoise); r.h[layerP (0, lMute)] = 1; r.h[pInTrig] = 1;          // as CabalProcessor::benchDefaults
    r.st.set (glob (uStopSilent), 0); r.st.set (glob (uSubFilter), 0); r.st.set (glob (uMonoLow), 0);
    if (row) { auto& w = r.st.row[0]; w = Row(); w.on = true; w.source = (std::int16_t) source; w.dest = (std::int16_t) pFxOut; r.h[(size_t) pRows] = -40; }
    if (source == mLfo1) { r.h[(size_t) lfoP (0, oRate)] = 2; r.h[(size_t) lfoP (0, oDepth)] = 100; }
    else { r.h[(size_t) envP (1, nA)] = 0.001f; r.h[(size_t) envP (1, nD)] = 1.0f; r.h[(size_t) envP (1, nS)] = 0; }
    if (drive) { r.h[(size_t) fxOn (xDrive)] = 1; r.h[(size_t) fxP (xDrive, 1)] = 36; }
    r.prepare (48000); r.d->service();
    fgd::Rng rng (5); std::vector<double> out; double e = 0; int n = 0, at = 0;
    for (int i = 0; i < 48000 * 4; i += 480)
    {
        r.d->setParams (r.h.data()); r.d->setTransport (120, i * 2.0 / 48000, true);
        for (int j = 0; j < 480; ++j, ++n)
        {
            const bool loud = hit >= 0 && n >= (int) (hit * 48000) && n < (int) (hit * 48000) + 2400;
            const double g = loud ? 0.6 : 0.02; double in[8] {}, o[8] {}; in[0] = g * rng.sym(); in[1] = g * rng.sym(); r.d->processMulti (in, 2, o);
            if (wave) wave->push_back ((float) o[0]); const double want = loud ? 0.0 : o[0]; e += want * want; if (++at == 2400) { out.push_back (std::sqrt (e / at)); e = 0; at = 0; }
        }
    }
    return out;
}
static double spread (const std::vector<double>& x, int from, int to) { double lo = 1e9, hi = 0; for (int i = from; i < to; ++i) { lo = std::min (lo, x[(size_t) i]); hi = std::max (hi, x[(size_t) i]); } return db (hi) - db (lo); }

int main()
{
    const auto flat = levels (mLfo1, -1, false), moved = levels (mLfo1, -1, true), after = levels (mLfo1, 1.0, true);
    std::printf ("no row: %.1f dB of movement; LFO 1 on Output, no hit: %.1f dB; 2 s after a hit: %.1f dB\n", spread (flat, 10, 80), spread (moved, 10, 80), spread (after, 60, 80));
    CHECK (spread (flat, 10, 80) < 1.5, "the dry way moves by itself");
    CHECK (spread (moved, 10, 80) > 6, "the LFO does not run without a note");
    CHECK (spread (after, 60, 80) > 6, "the LFO stops after a hit has died");
    const auto quiet = levels (mEnv1 + 1, -1, true), struck = levels (mEnv1 + 1, 2.0, true);
    const double dip = db (struck[43]) - db (quiet[43]);
    std::printf ("ENV on Output: level after a hit at 2 s, against no hit: %.1f dB\n", dip);
    CHECK (dip < -3, "a hit does not restart the envelope");
    std::vector<float> dry, wet; levels (mLfo1, -1, false, false, &dry); levels (mLfo1, -1, false, true, &wet);
    double d = 0, e = 0; for (size_t i = 96000; i < dry.size(); ++i) { d += (double) (wet[i] - dry[i]) * (wet[i] - dry[i]); e += (double) dry[i] * dry[i]; }
    std::printf ("Drive on the track changes the sound by %.1f dB under it\n", db (std::sqrt (e / (d + 1e-30))));
    CHECK (d > 0.01 * e, "the track does not go through the effects");
    std::printf ("%d failed\n", fails); return fails != 0;
}
