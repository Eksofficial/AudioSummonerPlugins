// Harbinger loudness target and tail trim: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch4/Harbinger/Source plugins/batch4/Harbinger/tests/t_loud.cpp
// The measurement here is written separately from the plugin's (fixed 48 kHz BS.1770-4 filter coefficients, direct block loops).
#include "HarbingerDsp.h"
#include <cstdio>
#include <cmath>
using namespace hrb;
static const double SR = 48000.0;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
static std::vector<float> defaults() { std::vector<float> p ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def; return p; }

// BS.1770-4 at 48 kHz: pre-filter (high shelf) then RLB (high-pass)
static double refLufs (const std::vector<std::vector<float>>& ch)
{
    const double b1[3] = { 1.53512485958697, -2.69169618940638, 1.19839281085285 }, a1[3] = { 1.0, -1.69065929318241, 0.73248077421585 };
    const double b2[3] = { 1.0, -2.0, 1.0 }, a2[3] = { 1.0, -1.99004745483398, 0.99007225036621 };
    const int n = (int) ch.size(); const int N = (int) ch[0].size();
    std::vector<std::vector<double>> y ((size_t) n, std::vector<double> ((size_t) N));
    for (int c = 0; c < n; ++c)
    {
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0, u1 = 0, u2 = 0, v1 = 0, v2 = 0;
        for (int i = 0; i < N; ++i)
        {
            const double x = ch[(size_t) c][(size_t) i];
            const double w = b1[0] * x + b1[1] * x1 + b1[2] * x2 - a1[1] * y1 - a1[2] * y2; x2 = x1; x1 = x; y2 = y1; y1 = w;
            const double z = b2[0] * w + b2[1] * u1 + b2[2] * u2 - a2[1] * v1 - a2[2] * v2; u2 = u1; u1 = w; v2 = v1; v1 = z;
            y[(size_t) c][(size_t) i] = z;
        }
    }
    auto weight = [&] (int c) { if (n <= 2) return 1.0; if (c == 3) return 0.0; return c < 3 ? 1.0 : 1.41; };
    const int B = (int) (0.4 * SR), H = (int) (0.1 * SR);
    std::vector<double> z;
    for (int s = 0; s + B <= N; s += H)
    {
        double e = 0; for (int c = 0; c < n; ++c) { double q = 0; for (int i = s; i < s + B; ++i) q += y[(size_t) c][(size_t) i] * y[(size_t) c][(size_t) i]; e += weight (c) * q / B; }
        z.push_back (e);
    }
    auto L = [] (double e) { return e > 0 ? -0.691 + 10 * std::log10 (e) : -300.0; };
    double s1 = 0; int c1 = 0; for (double e : z) if (L (e) > -70) { s1 += e; ++c1; }
    if (! c1) return -300.0;
    const double gate = L (s1 / c1) - 10;
    double s2 = 0; int c2 = 0; for (double e : z) if (L (e) > -70 && L (e) > gate) { s2 += e; ++c2; }
    return c2 ? L (s2 / c2) : -300.0;
}
static double peakDb (const RenderOut& r) { double m = 0; for (auto& c : r.ch) for (float v : c) { if (! std::isfinite (v)) return 99; m = std::max (m, (double) std::abs (v)); } return 20 * std::log10 (std::max (m, 1.0e-12)); }

int main()
{
    // sanity of the plugin's own measure against the separate one on one render
    {
        auto p = defaults(); p[pSeconds] = 3.0f; p[pTail] = 3.0f; RenderOut r; renderFile (p, 5, SR, 0, 120.0, {}, {}, nullptr, r);
        const double a = loud::integrated (r.ch, SR), b = refLufs (r.ch);
        CHECK (std::abs (a - b) < 0.05, "measures disagree: %.3f vs %.3f", a, b);
        std::printf ("measure check: plugin %.3f LUFS, reference %.3f LUFS\n", a, b);
        // BS.1770 calibration: a 1 kHz sine at -20 dBFS peak in both channels of a stereo file reads -20.0 LUFS (-3.01 dB rms, +3.01 dB for two channels, K-weighting ~0 dB at 1 kHz)
        std::vector<std::vector<float>> sine (2, std::vector<float> ((size_t) (3 * SR)));
        for (size_t i = 0; i < sine[0].size(); ++i) sine[0][i] = sine[1][i] = (float) (0.1 * std::sin (6.283185307 * 1000.0 * i / SR));
        CHECK (std::abs (refLufs (sine) - (-20.0)) < 0.1 && std::abs (loud::integrated (sine, SR) - (-20.0)) < 0.1, "sine calibration: %.3f / %.3f", refLufs (sine), loud::integrated (sine, SR));
    }
    const double tv[6] = { 0, -1, -3, -14, -16, -23 };
    for (int fmt : { 1, 4 })
        for (int ch = 0; ch < 6; ++ch)
            for (int t = 1; t <= 5; ++t)
                for (double ceil : { -1.0, -6.0 })
                {
                    auto p = defaults(); p[pCharacter] = (float) ch; p[pFormat] = (float) fmt; p[pSeconds] = 3.0f; p[pTail] = 3.0f; p[pLoudTarget] = (float) t; p[pCeiling] = (float) ceil;
                    p[pOutput] = 7.0f;       // (must not matter with a target)
                    RenderOut r; renderFile (p, 3 + ch, SR, 0, 120.0, {}, {}, nullptr, r);
                    const double pk = peakDb (r), lu = refLufs (r.ch);
                    CHECK (pk <= ceil + 0.02, "char %d fmt %d target %d ceil %.0f: peak %.2f dB above the ceiling", ch, fmt, t, ceil, pk);
                    if (t <= 2) CHECK (std::abs (pk - std::min (tv[t], ceil)) < 0.05, "char %d fmt %d peak target %.0f ceil %.0f: peak %.2f", ch, fmt, tv[t], ceil, pk);
                    else
                    {
                        const bool landed = std::abs (lu - tv[t]) <= 0.5;
                        const bool held = pk >= ceil - 0.5 && lu < tv[t];       // the limiter had to act: the ceiling is the limit
                        CHECK (landed || held, "char %d fmt %d target %.0f LUFS ceil %.0f: got %.2f LUFS, peak %.2f", ch, fmt, tv[t], ceil, lu, pk);
                        CHECK (std::abs (lu - r.lufs) < 0.05, "RenderOut::lufs %.2f vs %.2f", r.lufs, lu);
                        if (fmt == 1 && ch % 3 == 0 && ceil < -2) std::printf ("char %d target %.0f ceil %.0f: %.2f LUFS peak %.2f dB %s\n", ch, tv[t], ceil, lu, pk, landed ? "landed" : "ceiling held");
                    }
                }
    // Off is today's render; a target ignores Output; the live gain is the same
    {
        auto a = defaults(); a[pSeconds] = 3.0f; auto b = a; b[pLoudTarget] = 0;
        RenderOut ra, rb; renderFile (a, 3, SR, 0, 120.0, {}, {}, nullptr, ra); renderFile (b, 3, SR, 0, 120.0, {}, {}, nullptr, rb);
        CHECK (ra.ch == rb.ch, "target Off changed the render");
        auto c = a; c[pLoudTarget] = 3; auto d = c; d[pOutput] = -9;
        RenderOut rc, rd; renderFile (c, 3, SR, 0, 120.0, {}, {}, nullptr, rc); renderFile (d, 3, SR, 0, 120.0, {}, {}, nullptr, rd);
        CHECK (rc.ch == rd.ch, "Output changed a targeted render");
        // live: with the gain set the audition lands on the same level (peak-limited path, same chain)
        auto dsp = std::make_unique<Dsp>(); dsp->prepare (SR); dsp->setOutput (sk::OutMode::stereo, 0.5); dsp->setParams (c.data()); dsp->setLoudGain (rc.loudGain); dsp->command (cmdPlay);
        std::vector<std::vector<float>> live (2); double o[8];
        for (int i = 0; i < rc.length + 20000; ++i) { dsp->process (0, 0, o); live[0].push_back ((float) o[0]); live[1].push_back ((float) o[1]); }
        const double ll = loud::integrated (live, SR);
        std::printf("live audition with the render's gain: %.2f LUFS (file %.2f)\n", ll, rc.lufs);
        CHECK (std::abs (ll - rc.lufs) < 1.5, "live loudness %.2f vs file %.2f", ll, rc.lufs);
    }
    // tail trim
    for (int fmt : { 1, 4 })
        for (int ch : { 0, 1, 5 })
        {
            auto p = defaults(); p[pCharacter] = (float) ch; p[pFormat] = (float) fmt; p[pSeconds] = 2.0f; p[pTail] = 8.0f;
            auto q = p; q[pTailTrim] = 1;
            RenderOut a, b; renderFile (p, 3, SR, 0, 120.0, {}, {}, nullptr, a); renderFile (q, 3, SR, 0, 120.0, {}, {}, nullptr, b);
            CHECK (b.length < a.length && b.length > b.hit && (int) b.ch[0].size() == b.length, "trim: length %d -> %d (hit %d)", a.length, b.length, b.hit);
            double endLvl = 0; for (int i = b.length - 4; i < b.length; ++i) endLvl = std::max (endLvl, (double) std::abs (b.ch[0][(size_t) i]));
            CHECK (endLvl < 1.0e-4, "trim: the file does not fade to zero (%g)", endLvl);
            // what is cut was below -60 dB of the peak
            double pk = 0, cut = 0; for (auto& c : a.ch) for (float v : c) pk = std::max (pk, (double) std::abs (v));
            for (auto& c : a.ch) for (int i = b.length; i < a.length; ++i) cut = std::max (cut, (double) std::abs (c[(size_t) i]));
            CHECK (cut <= pk * 0.0011, "trim cut audible material: %g of peak %g", cut, pk);
            // before the fade the two are identical
            bool same = true; for (int i = 0; i < b.length - (int) (0.06 * SR); ++i) if (std::abs (a.ch[0][(size_t) i] - b.ch[0][(size_t) i]) > 1.0e-5) { same = false; break; }
            CHECK (same, "trim changed the audio before the fade");
            std::printf ("trim char %d fmt %d: %.2f s -> %.2f s\n", ch, fmt, a.length / SR, b.length / SR);
        }
    if (fails == 0) std::printf ("all loudness checks passed\n");
    return fails ? 1 : 0;
}
