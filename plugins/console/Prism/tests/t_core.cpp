// Times, pitch, place, silence, terrain in sound, block of settings. One program, about 20 s.
#include "../Source/PrismDsp.h"
#include "../Source/PrismPresets.h"
#include <cstdio>
#include <cstring>
#include <complex>
#include <chrono>
using namespace prm;
static int fails = 0;
#define CHECK(c, ...) do { const bool ok_ = (c); printf ("%s ", ok_ ? "ok  " : "FAIL"); printf (__VA_ARGS__); printf ("\n"); if (! ok_) ++fails; } while (0)
using P = std::vector<float>;
static P defaults() { P v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = params()[i].def; return v; }
struct Out { std::vector<double> c[8]; };
static Out run (Dsp& d, const P& p, const std::vector<double>& in, OutMode m = OutMode::stereo, double lfe = 0)
{
    Out o; for (auto& c : o.c) c.resize (in.size()); d.setOutput (m, lfe);
    for (size_t i = 0; i < in.size(); ++i) { if (i % 256 == 0) { d.setParams (p.data()); d.setOutput (m, lfe); } double y[8]; d.process (in[i], in[i], y); for (int k = 0; k < 8; ++k) o.c[k][i] = y[k]; }
    return o;
}
static P one (float ms, float semi = 0, float az = 0) { P p = defaults(); p[pCount] = 1; p[pLength] = ms; p[pTime0] = 100; p[pLevel0] = 100; p[pSemi0] = semi; p[pAz0] = az; p[pDist0] = 1; p[pMix] = 100; p[pCeiling] = 0; p[pSpread] = 100; return p; }
// the frequency of a tone by the phase slope of a windowed single-bin transform
static double freqOf (const std::vector<double>& x, size_t a, size_t n, double guess, double sr)
{
    double f = guess;
    for (int it = 0; it < 4; ++it) { auto ph = [&] (size_t s) { std::complex<double> z = 0; for (size_t i = 0; i < n; ++i) { const double w = 0.5 - 0.5 * cos (2 * M_PI * i / n); z += w * x[s + i] * std::polar (1.0, -2 * M_PI * f * (double) i / sr); } return z; };
        const size_t h = n / 4; const auto z1 = ph (a), z2 = ph (a + h); double dp = std::arg (z2 / z1 * std::polar (1.0, -2 * M_PI * f * (double) h / sr)); f += dp / (2 * M_PI) * sr / h; }
    return f;
}
int main()
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {   // 16 drawn echoes of a click, bare: every one on its sample
        auto dp = std::make_unique<Dsp>(); auto& d = *dp; d.prepare (sr); P p = defaults(); p[pMix] = 100; p[pLength] = 2000; p[pSpread] = 0; p[pDistance] = 0;
        std::vector<double> in ((size_t) (sr * 2.6), 0.0); const size_t at = 12345; in[at] = 0.8;
        auto o = run (d, p, in); Pattern pt; Flight f; makePattern (p.data(), 120, 1, 0, pt, f);
        int good = 0, stray = 0; std::vector<char> want (in.size(), 0);
        for (int i = 0; i < 16; ++i) { const size_t k = at + (size_t) std::lround (pt.e[i].t * sr) + (size_t) d.getLatencySamples(); want[k] = 1; const double g = 0.8 * pt.e[i].gain * std::sqrt (0.5); if (std::abs (o.c[0][k]) > 0.8 * g) ++good; }
        for (size_t i = 0; i < in.size(); ++i) if (! want[i] && std::abs (o.c[0][i]) > 1e-4) ++stray;
        CHECK (good == 16 && stray == 0, "%.0f Hz: %d of 16 echoes on their sample, %d strays", sr, good, stray);
    }
    {   // pitched echoes: the attack is on time, and tones are in tune
        const double sr = 48000; double worstC = 0, worstT = 0, worstRip = 0, lo = 1e9, hi = -1e9;
        for (float semi : { -24.f, -12.f, -7.f, -1.f, 0.5f, 3.f, 7.f, 12.f, 19.f, 24.f }) for (double f0 : { 82.4, 220.0, 997.0, 2400.0 })
        {
            auto dp = std::make_unique<Dsp>(); auto& d = *dp; d.prepare (sr); P p = one (500, semi);
            std::vector<double> in ((size_t) (sr * 3.0), 0.0); for (size_t i = 9600; i < in.size(); ++i) in[i] = 0.25 * std::sin (2 * M_PI * f0 * (double) (i - 9600) / sr);
            auto o = run (d, p, in); const double want = f0 * std::pow (2.0, semi / 12.0);
            const double got = freqOf (o.c[0], (size_t) (1.2 * sr), 65536, want, sr), cents = 1200 * std::log2 (got / want);
            worstC = std::max (worstC, std::abs (cents));
            double mn = 9, mx = 0, tot = 0; int n = 0; for (size_t a = (size_t) (1.2 * sr); a + 2400 < o.c[0].size(); a += 2400) { double e = 0; for (size_t i = 0; i < 2400; ++i) e += o.c[0][a + i] * o.c[0][a + i]; e = std::sqrt (e / 2400); mn = std::min (mn, e); mx = std::max (mx, e); tot += e * e; ++n; }
            const double lev = 20 * std::log10 (std::sqrt (tot / n) / (0.25 * std::sqrt (0.5))), rip = 20 * std::log10 (mx / mn);
            lo = std::min (lo, lev); hi = std::max (hi, lev); worstRip = std::max (worstRip, rip);
            if (std::abs (cents) > 3 || rip > 2 || std::abs (lev) > 0.7) printf ("     %+.1f st at %.0f Hz: %.2f cents, level %.2f dB, ripple %.2f dB\n", semi, f0, cents, lev, rip);
        }
        for (float semi : { -24.f, -12.f, -5.f, 5.f, 12.f, 24.f })
        {
            auto dp = std::make_unique<Dsp>(); auto& d = *dp; d.prepare (sr); P p = one (300, semi);
            std::vector<double> in ((size_t) (sr * 2.0), 0.0); Roll r (3); for (int h = 0; h < 7; ++h) for (int i = 0; i < 6000; ++i) in[(size_t) (6000 + h * 9600 + i)] = 0.6 * r.bip() * std::exp (-i / 1200.0);
            auto o = run (d, p, in);
            for (int h = 0; h < 7; ++h) { const int due = 6000 + h * 9600 + 14400 + d.getLatencySamples(); double pk = 0; for (int i = -100; i < 700; ++i) pk = std::max (pk, std::abs (o.c[0][(size_t) (due + i)])); int first = 0; for (int i = -480; i < 700; ++i) if (std::abs (o.c[0][(size_t) (due + i)]) > 0.25 * pk) { first = i; break; } if (std::abs (first) > 30) printf ("     %+.0f st hit %d: %.2f ms\n", semi, h, first * 1000.0 / sr); worstT = std::max (worstT, std::abs (first) * 1000.0 / sr); }
        }
        CHECK (worstC < 3.0, "pitch on held tones: worst %.2f cents (10 shifts x 4 tones)", worstC);
        CHECK (lo > -1.5 && hi < 1.0, "pitched level against unpitched: %.2f to %.2f dB; worst ripple %.2f dB", lo, hi, worstRip);
        CHECK (worstT < 0.7, "pitched attacks: worst %.3f ms off the set time (7 noise hits x 6 shifts)", worstT);
    }
    {   // terrain: the click lands when the independent solution says (flat ground, closed form)
        const double sr = 48000; P p = defaults(); p[pSource] = 1; p[pOldStone] = 1; p[pSkip] = 0; p[pStartX] = 50; p[pStartY] = 100; p[pLaunch] = 0; p[pBounce] = 70; p[pMix] = 100; p[pSpread] = 0; p[pDistance] = 0; for (int i = 0; i < kGround; ++i) p[(size_t) (pGround0 + i)] = 0;
        auto dp = std::make_unique<Dsp>(); auto& d = *dp; d.prepare (sr); std::vector<double> in ((size_t) (sr * 4), 0.0); in[1000] = 0.8; auto o = run (d, p, in);
        double t = std::sqrt (2 * 1.5 / 9.81), v = std::sqrt (2 * 9.81 * 1.5), worst = 0; int n = 0;
        for (int i = 0; i < 9; ++i) { const int k = 1000 + d.getLatencySamples() + (int) std::lround (t * sr); int bj = 0; double b = 0; for (int j = -200; j <= 200; ++j) if (std::abs (o.c[0][(size_t) (k + j)]) > b) { b = std::abs (o.c[0][(size_t) (k + j)]); bj = j; } if (b > 1e-3) ++n; worst = std::max (worst, std::abs (bj) / sr * 1000); v *= 0.7; t += 2 * v / 9.81; }
        CHECK (n == 9 && worst <= 0.05, "the old stone in the sound: %d landings, worst %.3f ms from the closed form", n, worst);
    }
    {   // place
        const double sr = 48000; struct T { float az; int spk; const char* n; }; bool all = true;
        for (T t : { T { -30, 0, "L" }, T { 30, 1, "R" }, T { 0, 2, "C" }, T { -90, 4, "Lss" }, T { 90, 5, "Rss" }, T { -150, 6, "Lsr" }, T { 150, 7, "Rsr" } })
        {
            auto dp = std::make_unique<Dsp>(); auto& d = *dp; d.prepare (sr); P p = one (100, 0, t.az); std::vector<double> in (12000, 0.0); in[2000] = 0.7; auto o = run (d, p, in, OutMode::surround71);
            double e[8]; int b = 0; double tot = 0; for (int c = 0; c < 8; ++c) { e[c] = 0; for (double x : o.c[c]) e[c] += x * x; tot += e[c]; if (e[c] > e[b]) b = c; } if (b != t.spk || e[b] < 0.99 * tot) { all = false; printf ("     %s: went to %d (%.2f)\n", t.n, b, e[b] / tot); }
        }
        CHECK (all, "7.1: echoes at the seven speakers' angles come from those speakers only");
        auto dp = std::make_unique<Dsp>(); auto& d = *dp; d.prepare (sr); P p = one (100, 0, 90); std::vector<double> in (12000, 0.0); in[2000] = 0.7; auto o = run (d, p, in); double el = 0, er = 0; for (double x : o.c[0]) el += x * x; for (double x : o.c[1]) er += x * x;
        auto dq = std::make_unique<Dsp>(); dq->prepare (sr); auto ob = run (*dq, p, in, OutMode::binaural); double bl = 0, br = 0; for (double x : ob.c[0]) bl += x * x; for (double x : ob.c[1]) br += x * x; double rest = 0; for (int c = 2; c < 8; ++c) for (double x : ob.c[c]) rest += std::abs (x);
        CHECK (er > 1000 * el && br > 2 * bl && rest == 0, "stereo: right only; binaural: right ear %.1f dB louder, other channels silent", 10 * std::log10 (br / bl));
    }
    {   // silence stays silence
        double mx = 0; for (int m = 0; m < 4; ++m) { auto dp = std::make_unique<Dsp>(); auto& d = *dp; d.prepare (48000); P p = defaults(); p[pShatter] = 100; p[pRepeat] = 70; p[pSurface] = 2; p[pHuman] = 100; std::vector<double> in (96000, 0.0); auto o = run (d, p, in, (OutMode) m, 1); for (auto& c : o.c) for (double x : c) mx = std::max (mx, std::abs (x)); }
        CHECK (mx == 0.0, "silence in, silence out in all four layouts (%g)", mx);
    }
    {   // the tail ends, and the engine sleeps
        auto dp = std::make_unique<Dsp>(); auto& d = *dp; d.prepare (48000); P p = defaults(); p[pShatter] = 80; p[pSurface] = 2; std::vector<double> in (48000 * 4, 0.0); in[100] = 1; auto o = run (d, p, in); double e = 0; for (size_t i = 48000 * 3; i < in.size(); ++i) e = std::max (e, std::abs (o.c[0][i])); CHECK (e < 1e-6 && d.finished(), "3 s after a click with a 1.4 s pattern: %.1e, finished %d", e, (int) d.finished());
    }
    {   // Tighten: the pattern becomes a tone at Tone
        for (float hz : { 80.f, 110.f, 220.f, 523.f }) { auto dp = std::make_unique<Dsp>(); auto& d = *dp; d.prepare (48000); P p = defaults(); p[pTighten] = 100; p[pTone] = hz; p[pRepeat] = 75; p[pMix] = 100; p[pSpread] = 0; std::vector<double> in (48000, 0.0); in[1000] = 1; auto o = run (d, p, in);
            // autocorrelation peak near the period
            const double per = 48000 / hz; double best = -1; double bl = 0; for (double L = per * 0.8; L < per * 1.25; L += 1) { double s = 0; for (int i = 1500; i < 12000; ++i) s += o.c[0][(size_t) i] * o.c[0][(size_t) i + (size_t) std::lround (L)]; if (s > best) { best = s; bl = std::lround (L); } } const double cents = 1200 * std::log2 (per / bl); CHECK (std::abs (cents) < 1200 * std::log2 (1 + 1.0 / per), "Tighten 100 %% at %.0f Hz: the period is %.0f samples (%.1f cents, a whole sample is %.1f)", hz, bl, cents, 1200 * std::log2 (1 + 1 / per)); }
    }
    printf (fails ? "%d FAILED\n" : "all ok\n", fails); return fails;
}
