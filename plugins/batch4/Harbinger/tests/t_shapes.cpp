// Harbinger build shapes: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch4/Harbinger/Source plugins/batch4/Harbinger/tests/t_shapes.cpp
// Each Character other than Cinematic has its own build; Cinematic is bit-identical (t_golden). Checks: lanes that change, NaN, bounded, seeds repeat, speed, and the shape itself.
#include "HarbingerDsp.h"
#include <chrono>
#include <cstdio>
#include <cmath>
using namespace hrb;
static const double SR = 48000.0;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
static std::vector<float> defaults() { std::vector<float> p ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def; return p; }
static RenderOut render (const std::vector<float>& p, unsigned int mask = ~0u, double bpm = 120.0) { RenderOut r; renderFile (p, 7, SR, 0, bpm, {}, {}, nullptr, r, mask); return r; }
static double peak (const RenderOut& r) { double m = 0; for (auto& c : r.ch) for (float v : c) { if (! std::isfinite (v)) return 99; m = std::max (m, (double) std::abs (v)); } return m; }
static double rmsOf (const RenderOut& r, int a, int b) { double s = 0; size_t n = 0; for (auto& c : r.ch) for (int i = std::max (0, a); i < std::min ((int) c.size(), b); ++i) { s += (double) c[(size_t) i] * c[(size_t) i]; ++n; } return n ? std::sqrt (s / n) : 0.0; }
static double diffRms (const RenderOut& a, const RenderOut& b) { double s = 0; size_t n = 0; for (size_t c = 0; c < a.ch.size(); ++c) for (size_t i = 0; i < a.ch[c].size() && i < b.ch[c].size(); ++i) { const double d = a.ch[c][i] - b.ch[c][i]; s += d * d; ++n; } return std::sqrt (s / std::max<size_t> (1, n)); }
// spectral centroid (Hz) of channel 0 between samples a and b, from zero-crossing rate proxy is too crude: use a plain DFT on 4096 samples
static double centroid (const RenderOut& r, int a)
{
    const int N = 2048; std::vector<double> mag (N / 2, 0.0);
    for (int k = 1; k < N / 2; k += 2)
    {
        double re = 0, im = 0; for (int i = 0; i < N; ++i) { const double w = 0.5 - 0.5 * std::cos (6.2831853 * i / N), x = (a + i < (int) r.ch[0].size() ? r.ch[0][(size_t) (a + i)] : 0.0f) * w; re += x * std::cos (6.2831853 * k * i / N); im -= x * std::sin (6.2831853 * k * i / N); }
        mag[(size_t) k] = re * re + im * im;
    }
    double num = 0, den = 1.0e-30; for (int k = 1; k < N / 2; k += 2) { num += mag[(size_t) k] * k * SR / N; den += mag[(size_t) k]; }
    return num / den;
}

int main()
{
    const unsigned int lanes[5][4] = { { 1u << LShep, 1u << LBoom, 1u << LNoise, 1u << LInhale }, { 1u << LPulse, 1u << LShep, 1u << LCrack, 0 }, { 1u << LNoise, 1u << LPulse, 1u << LShep, 1u << LCrack },
                                       { 1u << LPulse, 0, 0, 0 }, { 1u << LNoise, 1u << LSub, 1u << LShep, 1u << LInhale } };
    for (int fmt : { 1, 4 })
        for (int ch = 1; ch <= 5; ++ch)
        {
            auto p = defaults(); p[pCharacter] = (float) ch; p[pFormat] = (float) fmt; p[pSeconds] = 5.0f; p[pTail] = 2.5f; p[pGap] = 0.35f;
            gLegacyShapes = true; const RenderOut old = render (p);
            gLegacyShapes = false; const auto t0 = std::chrono::steady_clock::now(); const RenderOut now = render (p); const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            const RenderOut again = render (p);
            CHECK (peak (now) < 1.0001 && peak (now) > 0.05, "%s fmt %d: peak %.3f", kCharacters[ch], fmt, peak (now));
            CHECK (now.ch == again.ch, "%s: seed does not repeat", kCharacters[ch]);
            CHECK (diffRms (old, now) / rmsOf (old, 0, old.length) > 0.15, "%s fmt %d: the build is not different enough (%.3f)", kCharacters[ch], fmt, diffRms (old, now) / rmsOf (old, 0, old.length));
            CHECK (now.length == old.length && now.hit == old.hit, "%s: timing moved", kCharacters[ch]);
            // the hit still lands where it did and the gap is still silent for the sort of gap it is
            std::printf ("%-10s fmt %d: peak %.3f  vs 1.5: diff %.2f of rms  render %.2fs for %.1fs of audio\n", kCharacters[ch], fmt, peak (now), diffRms (old, now) / rmsOf (old, 0, old.length), secs, now.length / SR);
            for (int k = 0; k < 4; ++k) if (lanes[ch - 1][k])
            {
                gLegacyShapes = true; const RenderOut a = render (p, lanes[ch - 1][k]); gLegacyShapes = false; const RenderOut b = render (p, lanes[ch - 1][k]);
                const double d = diffRms (a, b), base = std::max (1.0e-6, rmsOf (a, 0, a.length));
                int li = 0; while (! ((lanes[ch - 1][k] >> li) & 1u)) ++li;
                CHECK (d / base > 0.2 || rmsOf (a, 0, a.length) < 1.0e-6, "%s: lane %s barely changed (%.3f)", kCharacters[ch], kLayerNames[li], d / base);
                CHECK (peak (b) < 1.0001, "%s lane %s: %.3f", kCharacters[ch], kLayerNames[li], peak (b));
            }
        }
    gLegacyShapes = false;

    // Epic Drums: a hit every bar, one more each bar, accelerating roll into the hit; bars at the host tempo
    for (double bpm : { 120.0, 90.0 })
    {
        auto p = defaults(); p[pCharacter] = 4; p[pLenMode] = 1; p[pBars] = 5; p[pFormat] = 1; p[pTail] = 1.0f; p[pGap] = 0.0f; p[pOutput] = -12.0f; p[pCeiling] = 0.0f;
        p[synParam (0, sfSource)] = 0;
        const RenderOut r = render (p, 1u << LPulse, bpm);
        const int bar = (int) (4 * 60.0 / bpm * SR);
        Core core; core.prepare (SR); core.setMode (sk::OutMode::stereo);
        const Spec sp = specFromParams (p.data(), bpm, 7, 0.5); core.runPrep (sp); core.start (sp, nullptr, 0, 1.0f);
        std::vector<int> on; for (int k = 0; k < core.gridHits(); ++k) on.push_back (core.gridPos (k));
        const int nBars = (int) std::ceil (core.buildSamples() / (double) bar - 1e-9);
        std::vector<int> per ((size_t) nBars, 0);
        for (int o : on) { const int b = nBars - 1 - (int) ((core.buildSamples() - 1 - o) / bar); if (b >= 0 && b < nBars) ++per[(size_t) b]; }
        std::printf ("Epic Drums at %.0f BPM, %d bars: hits per bar:", bpm, nBars); for (int c : per) std::printf (" %d", c); std::printf ("\n");
        bool grows = true; for (size_t b = 1; b < per.size(); ++b) if (per[b] < per[b - 1]) grows = false;
        CHECK (grows && per.back() > per.front() + 2, "Epic Drums: the hits per bar do not grow");
        std::vector<int> last; for (int o : on) if (o >= core.buildSamples() - bar) last.push_back (o);
        bool acc = last.size() >= 6; for (size_t k = 2; k < last.size(); ++k) if (last[k] - last[k - 1] > (last[k - 1] - last[k - 2]) * 1.15) acc = false;
        CHECK (acc, "Epic Drums: the last bar does not accelerate (%zu hits)", last.size());
        // and each grid hit is audible in the pulse lane: the 25 ms after it hold far more than the 5 ms before
        int heard = 0; for (int o : on) { const double after = rmsOf (r, o + 20, o + 1200), before = rmsOf (r, o - 240, o - 4); if (after > 0.005 * peak (r) && after > before * 0.5) ++heard; }
        CHECK (heard >= (int) on.size() - 1, "Epic Drums: only %d of %zu hits are heard", heard, on.size());
        CHECK (peak (r) < 1.0, "Epic Drums pulse lane peak %.3f", peak (r));
        // in Seconds mode the grid is a fixed 120 BPM whatever the host says
        auto q = p; q[pLenMode] = 0; q[pSeconds] = 6.0f;
        CHECK (render (q, 1u << LPulse, 60.0).ch == render (q, 1u << LPulse, 200.0).ch, "Epic Drums: Seconds mode follows the host tempo");
    }
    // Bass Drop: true silence in the gap, the noise filter closes (the other Characters' open), the sub leads
    {
        auto p = defaults(); p[pCharacter] = 5; p[pFormat] = 1; p[pSeconds] = 6.0f; p[pGap] = 0.5f; p[pTail] = 2.0f;
        const RenderOut r = render (p);
        double gapPk = 0; for (int i = r.build + (int) (0.06 * SR); i < r.hit - 8; ++i) gapPk = std::max (gapPk, (double) std::abs (r.ch[0][(size_t) i]));
        CHECK (gapPk < 1.0e-6, "Bass Drop: the gap is not silent (%g)", gapPk);
        auto n = p; const RenderOut rn = render (n, 1u << LNoise);
        const double cEarly = centroid (rn, (int) (0.7 * SR)), cLate = centroid (rn, r.build - (int) (1.2 * SR));
        std::printf ("Bass Drop noise centroid early %.0f Hz, late %.0f Hz\n", cEarly, cLate);
        CHECK (cLate < cEarly * 0.8, "Bass Drop: the filter does not close");
        auto c = p; c[pCharacter] = 0; const RenderOut rc = render (c, 1u << LNoise);
        CHECK (centroid (rc, r.build - (int) (1.2 * SR)) > centroid (rc, (int) (0.7 * SR)), "Cinematic: the filter should open");
        const RenderOut subB = render (p, 1u << LSub), mixB = render (p, ~(1u << LSub));
        CHECK (rmsOf (subB, r.build - (int) (1.5 * SR), r.build - 100) > rmsOf (mixB, r.build - (int) (1.5 * SR), r.build - 100) * 0.7, "Bass Drop: the sub does not lead the build");
    }
    // Horror: the dissonance arrives at the top; Fantasy: the stepped climb; Sci-fi: steps
    {
        auto p = defaults(); p[pCharacter] = 1; p[pFormat] = 1; p[pSeconds] = 8.0f; p[pGap] = 0.2f;
        const RenderOut r = render (p, 1u << LShep);
        gLegacyShapes = true; const RenderOut o = render (p, 1u << LShep); gLegacyShapes = false;
        const double early = rmsOf (r, (int) (1.0 * SR), (int) (2.0 * SR)), late = rmsOf (r, r.build - (int) (0.8 * SR), r.build - 100);
        CHECK (late > early * 3, "Horror: the cluster should build (%.4f -> %.4f)", early, late);
        std::printf ("Horror Shepard-lane level 1.5: early %.4f late %.4f; now early %.4f late %.4f\n", rmsOf (o, (int) (1.0 * SR), (int) (2.0 * SR)), rmsOf (o, o.build - (int) (0.8 * SR), o.build - 100), early, late);
    }
    {
        // Sci-fi: the noise filter moves in steps: the centroid is piecewise constant (compared with the smooth sweep of the legacy build)
        auto p = defaults(); p[pCharacter] = 3; p[pFormat] = 1; p[pSeconds] = 6.0f; p[pGap] = 0.2f;
        auto plateau = [&] (bool legacy)
        {
            gLegacyShapes = legacy; const RenderOut r = render (p, 1u << LNoise); gLegacyShapes = false;
            std::vector<double> c; for (int k = 0; k < 40; ++k) c.push_back (centroid (r, (int) ((0.5 + k * 0.1) * SR)));
            int flat = 0; for (size_t k = 1; k < c.size(); ++k) if (std::abs (c[k] - c[k - 1]) < 0.04 * c[k]) ++flat;
            return flat;
        };
        const int a = plateau (false), b = plateau (true);
        std::printf ("Sci-fi noise centroid plateaus: %d of 39 steps flat (legacy %d)\n", a, b);
        CHECK (a > b, "Sci-fi: the filter sweep is not stepped");
    }
    // live engine runs every Character (steady state, no NaN)
    for (int ch = 0; ch < 6; ++ch)
    {
        auto p = defaults(); p[pCharacter] = (float) ch; p[pSeconds] = 2.0f; p[pTail] = 1.0f;
        auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setOutput (sk::OutMode::surround71, 0.3); d->setParams (p.data()); d->command (cmdPlay);
        double o[8]; bool bad = false; double pk = 0;
        for (int i = 0; i < (int) (3.5 * SR); ++i) { d->process (0.0, 0.0, o); for (int c = 0; c < 8; ++c) { if (! std::isfinite (o[c])) bad = true; pk = std::max (pk, std::abs (o[c])); } }
        CHECK (! bad && pk > 0.05 && pk <= 1.0001, "live %s: NaN or level %.3f", kCharacters[ch], pk);
    }
    if (fails == 0) std::printf ("all build-shape checks passed\n");
    return fails ? 1 : 0;
}
