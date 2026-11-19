// Test for Temper's hit report, template match and variations (plain C++, no JUCE).
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Temper/Source plugins/cantrips3/Temper/tests/t_tpr2.cpp -o t_tpr2 && ./t_tpr2
// SYNTHETIC sounds only (tone bursts and noise bursts with a chosen attack and decay).

#include "TemperAnalysis.h"
#include <chrono>
#include <cstdio>

using namespace tpr;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static std::vector<float> defaults() { std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def; v[(size_t) pCeiling] = 0; return v; }
// one hit: a tone (f) with a linear rise of riseMs then an exponential decay tau, amplitude amp; the file is 'len' seconds, the hit starts at 0.1 s
static std::vector<float> hit (double sr, double f, double riseMs, double tau, double amp, double len = 2.5, double noiseMix = 0.0)
{
    std::vector<float> x ((size_t) (len * sr), 0.0f); sk::Rng r; r.seed (3);
    for (size_t i = (size_t) (0.1 * sr); i < x.size(); ++i)
    {
        const double t = (double) i / sr - 0.1, rise = std::min (1.0, t / (riseMs * 0.001));
        const double s = (1.0 - noiseMix) * std::sin (6.2831853 * f * t) + noiseMix * r.bip();
        x[i] = (float) (amp * s * rise * std::exp (-t / tau));
    }
    return x;
}

int main()
{
    const double sr = 48000.0;
    const auto p0 = defaults();
    auto rep = [&] (const std::vector<float>& x) { return analyze (x.data(), (int) x.size(), sr, p0[(size_t) pXLow], p0[(size_t) pXHigh], p0[(size_t) pAtkTime], p0[(size_t) pSusTime]); };

    // 1. the report: attack length, tail length and crest follow what was fed; none of it depends on the level
    {
        const auto fast = rep (hit (sr, 1000.0, 1.0, 0.08, 0.5)), slow = rep (hit (sr, 1000.0, 12.0, 0.08, 0.5)), quiet = rep (hit (sr, 1000.0, 1.0, 0.08, 0.02));
        const auto longT = rep (hit (sr, 1000.0, 1.0, 0.3, 0.5));
        std::printf ("attack: a 1 ms rise reads %.1f ms, a 12 ms rise %.1f ms; tail: tau 80 ms reads %.0f ms (expected about %.0f), tau 300 ms %.0f ms\n", fast.attackMs, slow.attackMs, fast.tailMs, 4.6 * 80.0, longT.tailMs);
        CHECK (fast.valid && slow.valid, "no report");
        CHECK (slow.attackMs > fast.attackMs * 3.0, "the attack length does not follow the rise (%.1f against %.1f ms)", slow.attackMs, fast.attackMs);
        CHECK (fast.tailMs > 250.0 && fast.tailMs < 480.0 && longT.tailMs > 2.5 * fast.tailMs, "the tail length is off (%.0f, %.0f ms)", fast.tailMs, longT.tailMs);
        std::printf ("level independence: a hit at 0.5 and at 0.02: attack %.1f / %.1f ms, crest %.1f / %.1f dB, Mid attack %.1f / %.1f dB, Mid sustain %.1f / %.1f dB\n", fast.attackMs, quiet.attackMs, fast.crestDb, quiet.crestDb, fast.attackDb[1], quiet.attackDb[1], fast.sustainDb[1], quiet.sustainDb[1]);
        CHECK (std::abs (fast.crestDb - quiet.crestDb) < 0.5 && std::abs (fast.attackDb[1] - quiet.attackDb[1]) < 1.0 && std::abs (fast.sustainDb[1] - quiet.sustainDb[1]) < 1.0, "the report depends on the level");
        // a sharper attack reads sharper in its band; a longer decay reads as more sustain
        CHECK (fast.attackDb[1] > slow.attackDb[1] + 6.0, "a sharp attack does not read sharper (%.1f against %.1f dB)", fast.attackDb[1], slow.attackDb[1]);
        CHECK (longT.sustainDb[1] > fast.sustainDb[1] + 6.0, "a longer decay does not read as more sustain (%.1f against %.1f dB)", longT.sustainDb[1], fast.sustainDb[1]);
        // a low hit is in the Low band, a high one in the High band
        const auto lo = rep (hit (sr, 70.0, 3.0, 0.2, 0.5)), hi = rep (hit (sr, 7000.0, 0.5, 0.05, 0.5));
        CHECK (lo.levelDb[0] > lo.levelDb[1] + 15.0 && hi.levelDb[2] > hi.levelDb[1] + 15.0, "the bands do not see their own hits");
        const auto sil = rep (std::vector<float> ((size_t) (2 * sr), 0.0f)); CHECK (! sil.valid, "silence gives a report");
    }
    // 2. the template match: a soft, long-ringing hit is brought toward a sharp, dry template
    {
        const auto templ = rep (hit (sr, 1000.0, 3.0, 0.05, 0.5, 2.5, 0.2));
        const auto sound = hit (sr, 1000.0, 9.0, 0.12, 0.3, 2.5, 0.2);
        const auto before = rep (sound);
        std::printf ("template: Mid attack %.1f dB, sustain %.1f dB; the sound: Mid attack %.1f dB, sustain %.1f dB\n", templ.attackDb[1], templ.sustainDb[1], before.attackDb[1], before.sustainDb[1]);
        const auto t0 = std::chrono::steady_clock::now();
        const auto m = matchToTemplate (templ, sound, sr, p0);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        auto q = p0; for (int d = 0; d < 6; ++d) q[(size_t) bandParam (d / 2, d % 2 == 0 ? fAttack : fSustain)] = m.dials[(size_t) d];
        Dsp dsp; dsp.prepare (sr); dsp.setParams (q.data());
        const int lat = dsp.getLatencySamples(); std::vector<float> out; double o[sk::MaxOut];
        for (size_t i = 0; i < sound.size() + (size_t) lat; ++i) { dsp.process (i < sound.size() ? sound[i] : 0.0, i < sound.size() ? sound[i] : 0.0, o); if (i >= (size_t) lat) out.push_back ((float) o[0]); }
        const auto after = rep (out);
        std::printf ("matched in %.1f s: dials Low %.0f/%.0f Mid %.0f/%.0f High %.0f/%.0f; distance %.2f -> %.2f; Mid attack %.1f dB, sustain %.1f dB\n", secs, m.dials[0], m.dials[1], m.dials[2], m.dials[3], m.dials[4], m.dials[5], m.costBefore, m.costAfter, after.attackDb[1], after.sustainDb[1]);
        CHECK (m.ok, "the match did not run");
        CHECK (m.costAfter < m.costBefore * 0.6, "the match did not get closer (%.2f -> %.2f)", m.costBefore, m.costAfter);
        CHECK (std::abs (after.attackDb[1] - templ.attackDb[1]) < std::abs (before.attackDb[1] - templ.attackDb[1]) * 0.8, "the Mid attack is not closer to the template");
        CHECK (std::abs (after.sustainDb[1] - templ.sustainDb[1]) < std::abs (before.sustainDb[1] - templ.sustainDb[1]) * 0.6, "the Mid sustain is not closer to the template");
        CHECK (secs < 20.0, "the match is too slow (%.1f s)", secs);
        // matching a sound to its own report changes (almost) nothing
        const auto self = matchToTemplate (before, sound, sr, p0);
        double mx = 0; for (int d = 0; d < 6; ++d) mx = std::max (mx, (double) std::abs (self.dials[(size_t) d]));
        std::printf ("matching a sound to itself: the biggest dial %.0f\n", mx);
        CHECK (mx < 20.0, "a sound matched to itself moves the dials (%.0f)", mx);
        // cancelling stops it
        int calls = 0; const auto stopped = matchToTemplate (templ, sound, sr, p0, [&] (double) { return ++calls < 5; });
        CHECK (! stopped.ok, "cancel did not stop the match");
    }
    // 3. variations: the same seed is the same set, different seeds differ, Variance 0 is no change, the ranges hold
    {
        auto base = p0; base[(size_t) bandParam (bMid, fAttack)] = 90.0f; base[(size_t) bandParam (bLow, fSustain)] = -95.0f;
        const auto a = jitterParams (base, 123u, 2, 0.5), b = jitterParams (base, 123u, 2, 0.5), c = jitterParams (base, 124u, 2, 0.5), d = jitterParams (base, 123u, 3, 0.5), z = jitterParams (base, 123u, 2, 0.0);
        CHECK (a == b, "the same seed gives a different variation");
        CHECK (a != c && a != d, "different seeds or numbers give the same variation");
        CHECK (z == base, "Variance 0 changes the settings");
        double maxMove = 0; bool inRange = true;
        for (int k = 0; k < 50; ++k) { const auto v = jitterParams (base, 7u, k, 1.0); for (int i = 0; i < kBands * kFields; ++i) { maxMove = std::max (maxMove, (double) std::abs (v[(size_t) i] - base[(size_t) i]) / (i % kFields == fLevel ? 4.0 : 40.0)); if (v[(size_t) i] < kParams[i].lo || v[(size_t) i] > kParams[i].hi) inRange = false; } }
        CHECK (maxMove <= 1.0 + 1e-6 && inRange, "a variation strays too far or leaves the range");
        // the variations render finite and differ from each other
        const auto sound = hit (sr, 1000.0, 2.0, 0.15, 0.3, 2.5, 0.2);
        auto bp = base; bp[(size_t) bandParam (bMid, fSustain)] = 30.0f;
        std::vector<std::vector<float>> outs;
        for (int k = 0; k < 4; ++k) outs.push_back (renderSegment (sound, 0, (int) sound.size(), sr, jitterParams (bp, 5u, k, 0.6)));
        bool fin = true; for (auto& o : outs) for (float v : o) if (! std::isfinite (v)) fin = false;
        CHECK (fin && outs[0] != outs[1] && outs[1] != outs[2], "the variations are not finite or not different");
        std::printf ("four variations of one hit: peak %.2f, %.2f, %.2f, %.2f\n", *std::max_element (outs[0].begin(), outs[0].end()), *std::max_element (outs[1].begin(), outs[1].end()), *std::max_element (outs[2].begin(), outs[2].end()), *std::max_element (outs[3].begin(), outs[3].end()));
    }
    // 4. the meters in the engine's view
    {
        Dsp d; d.prepare (sr); auto p = defaults(); d.setParams (p.data()); double o[sk::MaxOut];
        for (size_t i = 0; i < (size_t) (4 * sr); ++i) { const double x = 0.1 * std::sin (6.2831853 * 1000.0 * (double) i / sr); d.process (x, x, o); }
        Dsp::View v; d.fillView (v);
        std::printf ("the view: in %.1f LUFS crest %.1f dB; out %.1f LUFS crest %.1f dB, peak %.1f dB\n", v.inLufs, v.inCrest, v.outLufs, v.outCrest, v.outPeak);
        CHECK (std::abs (v.inLufs - v.outLufs) < 0.3 && v.inLufs < -15.0 && v.inLufs > -25.0, "the meters are off");
    }
    std::printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}
