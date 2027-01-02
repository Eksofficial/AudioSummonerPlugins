// Liturgy 1.9: page 2 additions (Choir Spread, Vault Pre-delay, Machine Tone, Glitch types).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch4/Liturgy/Source plugins/batch4/Liturgy/tests/t_page2.cpp -o <out>
// Run `t_page2 hash` for the bit-identity hashes (defaults, every preset, three inputs); the same command on the old engine must print the same lines.
// Run `t_page2` for the checks of the new parameters (only when the engine has them).
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include "LiturgyDsp.h"
using namespace ltg;
static const double SR = 48000;

static std::vector<float> voice (double sec)
{
    const int n = (int) (sec * SR); std::vector<float> a ((size_t) n);
    double ph = 0; sk::Rng r; r.seed (3);
    for (int i = 0; i < n; ++i)
    {
        const double t = i / SR, syl = std::fmod (t, 0.22) / 0.22;
        const bool talk = std::fmod (t, 1.9) < 1.5;
        const double env = talk ? std::pow (std::sin (3.14159 * syl), 0.8) : 0.0;
        const double f = 120.0 * (1.0 + 0.1 * std::sin (t * 2.3));
        ph += f / SR; ph -= std::floor (ph);
        double s = 0; for (int h = 1; h < 30; ++h) { const double hf = h * f; s += std::sin (6.2832 * ph * h) / h * (1.0 / (1.0 + std::pow ((hf - 700.0 - 400.0 * std::sin (t * 3)) / 500.0, 2.0))); }
        a[(size_t) i] = (float) (0.25 * env * s + 0.01 * env * r.bip());
    }
    return a;
}
static std::vector<float> noiseIn (double sec) { std::vector<float> a ((size_t) (sec * SR)); sk::Rng r; r.seed (9); for (auto& x : a) x = (float) (0.2 * r.bip()); return a; }
static std::vector<float> clicksIn (double sec) { std::vector<float> a ((size_t) (sec * SR), 0.0f); for (size_t i = 0; i < a.size(); i += (size_t) (SR * 0.25)) a[i] = 0.8f; return a; }

struct Res { std::vector<float> L, R; bool nan = false; };
static Res run (const std::vector<float>& in, const std::vector<float>& p, unsigned seed, int tail = 0)
{
    auto d = std::make_unique<Dsp>(); d->prepare (SR); d->regenerate (seed); d->setParams (p.data());
    Res r; double o[8];
    const size_t N = in.size() + (size_t) tail;
    for (size_t i = 0; i < N; ++i)
    {
        const double x = i < in.size() ? in[i] : 0.0;
        d->process (x, x, o);
        if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) r.nan = true;
        r.L.push_back ((float) o[0]); r.R.push_back ((float) o[1]);
    }
    return r;
}
static std::vector<float> defaults() { std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def; return v; }
static std::vector<float> withPreset (const sk::Preset& pr) { auto v = defaults(); for (auto& kv : pr.values) v[(size_t) kv.first] = kv.second; return v; }
static unsigned long long fnv (const Res& r)
{
    unsigned long long h = 1469598103934665603ull;
    for (size_t i = 0; i < r.L.size(); ++i) for (float f : { r.L[i], r.R[i] }) { unsigned u; std::memcpy (&u, &f, 4); h = (h ^ u) * 1099511628211ull; }
    return h;
}

int main (int argc, char** argv)
{
    const auto in1 = voice (4.0), in2 = noiseIn (3.0), in3 = clicksIn (3.0);
    if (argc > 1 && std::string (argv[1]) == "hash")
    {
        int n = 0;
        auto line = [&] (const std::string& name, const std::vector<float>& p)
        {
            std::printf ("%-24s %016llx %016llx %016llx\n", name.c_str(), fnv (run (in1, p, 11, 20000)), fnv (run (in2, p, 12)), fnv (run (in3, p, 13, 30000)));
            ++n;
        };
        line ("defaults", defaults());
        for (const auto& pr : presets()) line (pr.name, withPreset (pr));
        return 0;
    }
#ifdef LTG_HAS_PAGE2
    int fails = 0;
    auto check = [&] (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what); if (! ok) ++fails; };
    auto base = defaults();
    const auto ref = run (in1, base, 11, 20000);

    // defaults are neutral
    check (kParams[pSpread].def == 50.0f && kParams[pPreDelay].def == 0.0f && kParams[pTone].def == 0.0f, "defaults: Spread 50, Pre-delay 0, Tone 0");
    for (int t = 0; t < 5; ++t) check (kParams[pGtStutter + t].def == 1.0f, "defaults: every glitch type on");

    // finite and bounded at the extremes, on voices and noise
    for (int combo = 0; combo < 8; ++combo)
    {
        auto p = withPreset (presets()[5]);
        p[pSpread] = (combo & 1) ? 100.0f : 0.0f; p[pPreDelay] = (combo & 2) ? 80.0f : 0.0f; p[pTone] = (combo & 4) ? 100.0f : -100.0f;
        p[pGlitch] = 90.0f; p[pChamber] = 80.0f;
        const auto r = run (in2, p, 5, 20000);
        double pk = 0; for (size_t i = 0; i < r.L.size(); ++i) pk = std::max (pk, (double) std::max (std::abs (r.L[i]), std::abs (r.R[i])));
        check (! r.nan && pk <= 1.0, "extremes finite, peak <= 1.0");
    }

    // Choir Spread: 0 puts the choir copies in the middle (L = R), 100 spreads them wider than the default
    {
        auto p = base; p[pAwakening] = 100; p[pVocoder] = 0; p[pCant] = 0; p[pChoir] = 100; p[pSource] = 0; p[pLead] = 0; p[pChamber] = 0; p[pDepth] = 0; p[pGlitch] = 0; p[pMetal] = 0; p[pRobot] = 0;
        auto width = [&] (float sp) { p[pSpread] = sp; auto r = run (in1, p, 11); double s = 0, m = 0; for (size_t i = 0; i < r.L.size(); ++i) { const double a = r.L[i], b = r.R[i]; s += (a - b) * (a - b); m += (a + b) * (a + b); } return std::sqrt (s / (m + 1e-12)); };
        const double w0 = width (0), w50 = width (50), w100 = width (100);
        std::printf ("     side/mid: spread 0 -> %.4f, 50 -> %.4f, 100 -> %.4f\n", w0, w50, w100);
        check (w0 < 1.0e-3 && w50 > 0.02 && w100 > w50, "Choir Spread: 0 is centred, then wider with the value");
    }

    // Vault Pre-delay: the first reverb energy after a click arrives later by about the set time
    {
        auto p = base; p[pAwakening] = 100; p[pChamber] = 100; p[pMix] = 100; p[pGlitch] = 0; p[pSource] = 0; p[pLead] = 100; p[pVocoder] = 0; p[pCant] = 0; p[pChoir] = 0;
        std::vector<float> click (96000, 0.0f); click[1000] = 0.8f;
        // the reverb alone = the render with the room minus the render without it; its onset is where it first reaches 5 % of its own peak
        auto onset = [&] (float ms) {
            p[pPreDelay] = ms; p[pChamber] = 100; const auto w = run (click, p, 3);
            p[pChamber] = 0;   const auto d = run (click, p, 3);
            double pk = 0; for (size_t i = 0; i < w.L.size(); ++i) pk = std::max (pk, (double) std::abs (w.L[i] - d.L[i]));
            for (size_t i = 0; i < w.L.size(); ++i) if (std::abs (w.L[i] - d.L[i]) > 0.05 * pk) return i;
            return (size_t) 0; };
        const size_t a0 = onset (0), a60 = onset (60);
        std::printf ("     reverb onset: sample %zu at 0 ms, %zu at 60 ms (%.1f ms later)\n", a0, a60, 1000.0 * ((double) a60 - (double) a0) / SR);
        check (a60 > a0 + (size_t) (0.05 * SR) && a60 < a0 + (size_t) (0.07 * SR), "Vault Pre-delay: the room arrives about 60 ms later");
    }

    // Machine Tone: brighter raises the high band and lowers the low band, darker does the opposite; 0 leaves the sound untouched
    {
        auto p = base; p[pGlitch] = 0; p[pChamber] = 0;
        auto bands = [&] (float t) { p[pTone] = t; auto r = run (in2, p, 5); double lo = 0, hi = 0, a = 0, b = 0; for (size_t i = 1; i < r.L.size(); ++i) { const double x = r.L[i]; lo += (a = 0.97 * a + 0.03 * x, a * a); const double d = x - a; hi += d * d; (void) b; } return std::pair<double, double> (lo, hi); };
        const auto n0 = bands (0), up = bands (100), dn = bands (-100);
        std::printf ("     low/high energy: flat %.1f/%.1f, bright %.1f/%.1f, dark %.1f/%.1f\n", n0.first, n0.second, up.first, up.second, dn.first, dn.second);
        check (up.second / up.first > n0.second / n0.first && dn.second / dn.first < n0.second / n0.first, "Machine Tone: bright lifts the highs, dark lowers them");
    }

    // Glitch types: with only Freeze on, every glitch is a freeze; none on means no glitches; the count follows
    {
        auto p = base; p[pAwakening] = 100; p[pGlitch] = 100; p[pGlitchChance] = 100; p[pGlitchRate] = 8; p[pChamber] = 0;
        auto only = [&] (int which) { for (int t = 0; t < 5; ++t) p[pGtStutter + t] = (t == which) ? 1.0f : 0.0f; };
        auto countAndTypes = [&] (bool& allSame, int& type) {
            auto d = std::make_unique<Dsp>(); d->prepare (SR); d->regenerate (21); d->setParams (p.data());
            double o[8]; int seen = -1; allSame = true; int last = 0; int n = 0; Dsp::View v;
            for (size_t i = 0; i < in1.size() * 3; ++i) { d->process (in1[i % in1.size()], in1[i % in1.size()], o); if ((i & 255) == 0) { d->fillView (v); if (v.glitchCount != last) { last = v.glitchCount; ++n; if (seen < 0) seen = v.glitchType; else if (v.glitchType != seen) allSame = false; } } }
            type = seen; return n; };
        bool same = false; int ty = -1;
        only (1); const int nF = countAndTypes (same, ty);
        check (nF > 3 && same && ty == 1, "Glitch types: only Freeze on gives only freezes");
        only (4); const int nD = countAndTypes (same, ty);
        check (nD > 3 && same && ty == 4, "Glitch types: only Dropout on gives only dropouts");
        for (int t = 0; t < 5; ++t) p[pGtStutter + t] = 0.0f;
        const int n0 = countAndTypes (same, ty);
        check (n0 == 0, "Glitch types: none on gives no glitches");
    }

    // all presets (the 21 older and the 21 added in 1.10): finite, under the ceiling, a sane level, and none the same as another
    {
        const auto& ps = presets();
        check (ps.size() == 100, "100 presets");
        std::vector<std::vector<double>> feat;
        double lo = 1e9, hi = -1e9; int bad = 0;
        const double rin = std::sqrt ([&] { double a = 0; for (float x : in1) a += (double) x * x; return a / in1.size(); }());
        for (size_t k = 0; k < ps.size(); ++k)
        {
            const auto r = run (in1, withPreset (ps[k]), 11, 24000);
            double pk = 0, e = 0, sd = 0, md = 0; double bandE[5] = { 0, 0, 0, 0, 0 }; double lp1 = 0, lp2 = 0, lp3 = 0, lp4 = 0;
            for (size_t i = 0; i < r.L.size(); ++i)
            {
                const double a = r.L[i], b = r.R[i];
                pk = std::max (pk, std::max (std::abs (a), std::abs (b))); e += 0.5 * (a * a + b * b); sd += (a - b) * (a - b); md += (a + b) * (a + b);
                lp1 += (a - lp1) * 0.026; lp2 += (a - lp2) * 0.063; lp3 += (a - lp3) * 0.126; lp4 += (a - lp4) * 0.24;   // ~200 Hz, 500 Hz, 1 kHz, 2 kHz
                bandE[0] += lp1 * lp1; bandE[1] += (lp2 - lp1) * (lp2 - lp1); bandE[2] += (lp3 - lp2) * (lp3 - lp2); bandE[3] += (lp4 - lp3) * (lp4 - lp3); bandE[4] += (a - lp4) * (a - lp4);
            }
            const double rms = std::sqrt (e / r.L.size()), db = 20.0 * std::log10 (rms / rin + 1e-9);
            lo = std::min (lo, db); hi = std::max (hi, db);
            if (r.nan || pk > 0.95 || db < -14.0 || db > 8.0) { ++bad; std::printf ("     check %s: peak %.3f, level %+.1f dB%s\n", ps[k].name, pk, db, r.nan ? ", NaN" : ""); }
            std::vector<double> f; for (double b : bandE) f.push_back (10.0 * std::log10 (b / r.L.size() + 1e-12));
            f.push_back (db); f.push_back (10.0 * std::log10 (sd / (md + 1e-12) + 1e-6));
            feat.push_back (f);
        }
        std::printf ("     level out/in over all presets: %+.1f to %+.1f dB\n", lo, hi);
        check (bad == 0, "every preset: finite, peak <= 0.95, level between -14 and +8 dB of the input");
        double nearest = 1e9; size_t na = 0, nb = 0;
        for (size_t a = 21; a < ps.size(); ++a)
            for (size_t b = 0; b < ps.size(); ++b)
            {
                if (a == b) continue;
                double d = 0; for (size_t i = 0; i < feat[a].size(); ++i) d += (feat[a][i] - feat[b][i]) * (feat[a][i] - feat[b][i]);
                d = std::sqrt (d);
                if (d < nearest) { nearest = d; na = a; nb = b; }
            }
        std::printf ("     closest pair involving a new preset: %s / %s (distance %.1f)\n", ps[na].name, ps[nb].name, nearest);
        check (nearest > 1.0, "no new preset sounds the same as another (spectrum, level and width)");
    }
    std::printf ("%s\n", fails ? "SOME CHECKS FAILED" : "all checks passed");
    return fails ? 1 : 0;
#else
    std::printf ("(this engine has no page 2 parameters; only the hash mode applies)\n");
    return 0;
#endif
}
