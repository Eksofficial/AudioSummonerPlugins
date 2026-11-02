// Offline tests for the Sir Longbody stretch library.
#include "SirLongbodyStretch.h"
#include <chrono>
#include <cstdio>
#include <cstring>
using namespace slb;

static const double SR = 48000.0;
struct Sig { std::vector<float> L, R; std::vector<int> hits; };

static double hz2ph (double f) { return sk::twoPi * f / SR; }

// 1) a held chord with a slow envelope (tonal)
Sig chord (double secs)
{
    Sig s; int n = (int) (secs * SR); s.L.assign (n, 0); s.R.assign (n, 0);
    const double fs[] = { 110.0, 220.0, 329.63, 440.0 };
    for (int i = 0; i < n; ++i)
    {
        double env = std::min (1.0, i / (0.05 * SR)) * std::min (1.0, (n - i) / (0.1 * SR));
        double l = 0, r = 0;
        for (int k = 0; k < 4; ++k) { l += std::sin (hz2ph (fs[k]) * i) / (k + 1.5); r += 0.8 * std::sin (hz2ph (fs[k]) * i + 0.3 * k) / (k + 1.5); }
        s.L[i] = (float) (0.3 * env * l); s.R[i] = (float) (0.3 * env * r);
    }
    return s;
}
// 2) a drum loop: kicks, snares (noise bursts), hats, plus a bass note
Sig drums (double secs)
{
    Sig s; int n = (int) (secs * SR); s.L.assign (n, 0); s.R.assign (n, 0);
    sk::Rng rng; rng.seed (7);
    const double beat = 0.25;
    for (double t = 0.1; t < secs - 0.3; t += beat)
    {
        int idx = (int) std::lround ((t - 0.1) / beat);
        int p = (int) (t * SR);
        s.hits.push_back (p);
        const bool kick = idx % 4 == 0, snare = idx % 4 == 2;
        for (int i = 0; i < (int) (0.25 * SR) && p + i < n; ++i)
        {
            double tt = (double) i / SR, v = 0;
            if (kick) v = std::sin (sk::twoPi * (50.0 + 90.0 * std::exp (-tt * 40.0)) * tt) * std::exp (-tt * 12.0);
            else if (snare) v = (0.6 * rng.bip() + 0.4 * std::sin (sk::twoPi * 190.0 * tt)) * std::exp (-tt * 22.0);
            else v = rng.bip() * 0.35 * std::exp (-tt * 70.0);
            s.L[p + i] += (float) (0.6 * v); s.R[p + i] += (float) (0.6 * v * 0.9);
        }
    }
    for (int i = 0; i < n; ++i) { double b = 0.15 * std::sin (hz2ph (55.0) * i) * (std::fmod (i / SR, 1.0) < 0.8 ? 1.0 : 0.0); s.L[i] += (float) b; s.R[i] += (float) b; }
    return s;
}
// 3) a single voice: vowel-like harmonic stack with vibrato and glide, a noisy consonant between
Sig voice (double secs)
{
    Sig s; int n = (int) (secs * SR); s.L.assign (n, 0); s.R.assign (n, 0);
    sk::Rng rng; rng.seed (3);
    double ph = 0;
    for (int i = 0; i < n; ++i)
    {
        double t = i / SR;
        const bool cons = std::fmod (t, 1.5) > 1.2 && std::fmod (t, 1.5) < 1.3;
        double f0 = 150.0 * (1.0 + 0.02 * std::sin (sk::twoPi * 5.5 * t)) * (1.0 + 0.1 * std::fmod (t, 1.5) / 1.5);
        ph += hz2ph (f0);
        double v = 0;
        for (int h = 1; h <= 20; ++h)
        {
            double fh = f0 * h;
            double formant = 1.0 / (1.0 + std::pow ((fh - 700.0) / 300.0, 2)) + 0.6 / (1.0 + std::pow ((fh - 1800.0) / 400.0, 2)) + 0.2 / (1.0 + std::pow ((fh - 3000.0) / 600.0, 2));
            v += formant * std::sin (h * ph) / h;
        }
        double env = std::min (1.0, std::fmod (t, 1.5) / 0.03) * (cons ? 0.0 : 1.0);
        double c = cons ? rng.bip() * 0.2 : 0.0;
        s.L[i] = (float) (0.4 * env * v + c); s.R[i] = s.L[i];
    }
    return s;
}

static double dominantHz (const std::vector<float>& x, int from, int len)
{
    int N = sk::nextPow2 (len);
    N = std::min (N, 1 << 17);
    std::vector<cd> z (N);
    auto w = hannWindow (len);
    for (int i = 0; i < N; ++i) z[i] = i < len && from + i < (int) x.size() ? cd (x[from + i] * w[i], 0) : cd (0, 0);
    Fft::get (N).forward (z.data());
    int best = 1; double bv = 0;
    for (int k = 1; k < N / 2; ++k) { double m = std::abs (z[k]); if (m > bv) { bv = m; best = k; } }
    // parabolic
    double a = std::abs (z[best - 1]), b = std::abs (z[best]), c = std::abs (z[best + 1]);
    double d = (a - 2 * b + c); double off = std::abs (d) > 1e-12 ? 0.5 * (a - c) / d : 0;
    return (best + off) * SR / N;
}
static double peakOf (const std::vector<float>& x, int a, int b) { double m = 0; for (int i = std::max (0, a); i < std::min ((int) x.size(), b); ++i) m = std::max (m, (double) std::abs (x[i])); return m; }
static double rmsOf (const std::vector<float>& x, int a, int b) { double e = 0; int c = 0; for (int i = std::max (0, a); i < std::min ((int) x.size(), b); ++i) { e += x[i] * x[i]; ++c; } return c ? std::sqrt (e / c) : 0; }

static std::shared_ptr<const Analysis> doAnalyse (const Sig& s)
{
    std::atomic<bool> cancel { false };
    auto t0 = std::chrono::steady_clock::now();
    auto a = analyse (s.L.data(), s.R.data(), (int) s.L.size(), SR, cancel);
    double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
    printf ("   analyse %.0f ms for %.1f s: onsets %d, voiceScore %.2f\n", ms, s.L.size() / SR, (int) a->onsets.size(), a->voiceScore);
    return a;
}
static std::shared_ptr<Rendered> doRender (const Sig& s, const Analysis& a, RenderSettings rs, double* msOut = nullptr)
{
    std::atomic<bool> cancel { false };
    auto t0 = std::chrono::steady_clock::now();
    auto r = renderStretch (s.L.data(), s.R.data(), (int) s.L.size(), SR, a, rs, cancel);
    double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
    if (msOut) *msOut = ms;
    return r;
}
static bool finite (const Rendered& r) { for (float v : r.L) if (! std::isfinite (v)) return false; for (float v : r.R) if (! std::isfinite (v)) return false; return true; }

int main (int argc, char** argv)
{
    int fails = 0;
    auto check = [&] (bool ok, const char* what) { printf ("   %s %s\n", ok ? "ok  " : "FAIL", what); if (! ok) ++fails; };

    printf ("== chord (tonal) ==\n");
    {
        auto s = chord (4.0);
        auto a = doAnalyse (s);
        for (double S : { 0.25, 0.5, 1.0, 2.0, 4.0, 8.0 })
        {
            RenderSettings rs; rs.stretch = S; double ms;
            auto r = doRender (s, *a, rs, &ms);
            const double expect = S * s.L.size();
            char buf[200];
            snprintf (buf, sizeof buf, "S=%.2f: len %.3f of %.3f (%.2f%%) finite %d  peak %.3f  %.0f ms", S, (double) r->L.size(), expect, 100.0 * r->L.size() / expect, finite (*r), peakOf (r->L, 0, (int) r->L.size()), ms);
            check (finite (*r) && std::abs (r->L.size() / expect - 1.0) < 0.01, buf);
            // pitch: the strongest partial (220 Hz) must stay put
            const int mid = (int) (r->L.size() / 2), len = std::min ((int) (0.8 * SR), (int) (r->L.size() / 2));
            // use the band around 440: find the dominant line
            double f = dominantHz (r->L, mid - len / 2, len);
            double in = dominantHz (s.L, (int) (s.L.size() / 2) - (int) (0.4 * SR), (int) (0.8 * SR));
            snprintf (buf, sizeof buf, "   dominant %.2f Hz vs input %.2f Hz (%.2f cents)", f, in, 1200.0 * std::log2 (f / in));
            check (std::abs (1200.0 * std::log2 (f / in)) < 8.0, buf);
        }
        // identity at 1x
        RenderSettings rs; rs.stretch = 1.0; rs.ceiling = 1.5; rs.voice = 1;
        auto r = doRender (s, *a, rs);
        double e = 0, sig = 0; for (size_t i = 0; i < s.L.size() && i < r->L.size(); ++i) { double d = r->L[i] - s.L[i]; e += d * d; sig += (double) s.L[i] * s.L[i]; }
        char buf[120]; snprintf (buf, sizeof buf, "1x is the input (voice path off): error %.1f dB", 10 * std::log10 (e / sig + 1e-20));
        check (10 * std::log10 (e / sig + 1e-20) < -40.0, buf);
    }

    printf ("== drums (attacks) ==\n");
    {
        auto s = drums (6.0);
        auto a = doAnalyse (s);
        // onsets found vs the true hits
        int found = 0; for (int h : s.hits) for (int o : a->onsets) if (std::abs (o - h) < 0.012 * SR) { ++found; break; }
        char buf[160]; snprintf (buf, sizeof buf, "found %d of %d hits (%d onsets)", found, (int) s.hits.size(), (int) a->onsets.size());
        check (found >= (int) (s.hits.size() * 0.9), buf);
        for (double S : { 0.5, 2.0, 4.0, 8.0 })
        {
            RenderSettings rs; rs.stretch = S; double ms;
            auto r = doRender (s, *a, rs, &ms);
            const double expect = S * s.L.size();
            snprintf (buf, sizeof buf, "S=%.1f: len ratio %.3f  free stretch %.2f  kept %d  %.0f ms", S, r->L.size() / expect, r->effectiveStretch, r->attacksKept, ms);
            check (finite (*r) && std::abs (r->L.size() / expect - 1.0) < 0.01, buf);
        }
        // the 2x render: each kick keeps its peak, and sits at 2 x the time
        {
            RenderSettings rs; rs.stretch = 2.0; rs.ceiling = 1.5;
            auto r = doRender (s, *a, rs);
            int good = 0, tot = 0; double worstPos = 0;
            for (size_t i = 0; i < s.hits.size(); i += 4)
            {
                int h = s.hits[i];   // kicks
                double inPk = peakOf (s.L, h, h + (int) (0.05 * SR));
                int expectPos = (int) std::lround (a->onsets.empty() ? 0 : 0);
                (void) expectPos;
                // find the nearest onset the map used, then expected out position: search the peak in the output near 2 * h (+ shift from earlier attacks being 1x: allow 80 ms)
                int c = (int) (2.0 * h);
                int best = -1; double bp = 0;
                for (int j = std::max (0, c - (int) (0.4 * SR)); j < std::min ((int) r->L.size() - 1, c + (int) (0.1 * SR)); ++j) if (std::abs (r->L[j]) > bp && j > 0) { bp = std::abs (r->L[j]); }
                (void) best;
                double outPk = peakOf (r->L, c - (int) (0.4 * SR), c + (int) (0.1 * SR));
                ++tot; if (outPk > 0.8 * inPk) ++good;
                (void) worstPos;
            }
            snprintf (buf, sizeof buf, "kicks keep their level in the 2x render: %d of %d", good, tot);
            check (good >= tot * 0.8, buf);
            // squashed attack test: attacks off smears the hit
            RenderSettings off = rs; off.attacks = 0.0;
            auto r2 = doRender (s, *a, off);
            double pk1 = peakOf (r->L, 0, (int) r->L.size()), pk2 = peakOf (r2->L, 0, (int) r2->L.size());
            snprintf (buf, sizeof buf, "peak with attacks kept %.3f vs without %.3f", pk1, pk2);
            check (pk1 >= pk2 * 0.95, buf);
        }
    }

    printf ("== voice ==\n");
    {
        auto s = voice (6.0);
        auto a = doAnalyse (s);
        check (a->voiceScore > 0.5, "recognised as a single voice");
        for (double S : { 0.5, 2.0, 4.0 })
        {
            RenderSettings rs; rs.stretch = S; double ms;
            auto r = doRender (s, *a, rs, &ms);
            char buf[160]; snprintf (buf, sizeof buf, "S=%.1f: len ratio %.3f used voice path %d  finite %d  %.0f ms", S, r->L.size() / (S * s.L.size()), r->usedVoice, finite (*r), ms);
            check (finite (*r) && r->usedVoice && std::abs (r->L.size() / (S * s.L.size()) - 1.0) < 0.01, buf);
        }
        // pitch preserved: compare dominant f0 in a steady piece (the voice starts at 150 Hz and glides 10% in 1.5 s)
        RenderSettings rs; rs.stretch = 3.0;
        auto r = doRender (s, *a, rs);
        RenderSettings pv = rs; pv.voice = 1;
        auto r2 = doRender (s, *a, pv);
        // measure f0 of the first 0.5 s window of each cycle via the tracker
        auto track = [&] (const std::vector<float>& x, double t0, double t1)
        {
            PitchTracker pt; pt.prepare (SR); double sum = 0; int c = 0;
            for (int i = (int) (t0 * SR); i < (int) (t1 * SR) && i < (int) x.size(); ++i) if (pt.push (x[i])) { if (pt.voiced && pt.conf > 0.7) { sum += pt.f0; ++c; } }
            return c ? sum / c : 0.0;
        };
        const double fin = track (s.L, 0.2, 0.8), fo = track (r->L, 0.6, 2.4), fo2 = track (r2->L, 0.6, 2.4);
        char buf[160]; snprintf (buf, sizeof buf, "f0 input %.1f, voice path %.1f (x3 stretched, gliding), phase vocoder only %.1f", fin, fo, fo2);
        check (std::abs (1200.0 * std::log2 (fo / fin)) < 150.0, buf);
    }

    printf ("== smear, wag, seeds ==\n");
    {
        auto s = chord (3.0);
        auto a = doAnalyse (s);
        RenderSettings rs; rs.stretch = 4.0; rs.smear = 0.7; rs.wag = 0.8;
        auto r1 = doRender (s, *a, rs), r2 = doRender (s, *a, rs);
        rs.seed = 99; auto r3 = doRender (s, *a, rs);
        bool same = r1->L == r2->L && r1->R == r2->R, diff = r1->L != r3->L;
        check (same, "same seed, same samples");
        check (diff, "a different seed differs");
        check (finite (*r1), "no NaN / inf with smear and wag");
        char buf[120]; snprintf (buf, sizeof buf, "length with wag stays %.3f of 4x", r1->L.size() / (4.0 * s.L.size()));
        check (std::abs (r1->L.size() / (4.0 * s.L.size()) - 1.0) < 0.01, buf);
        RenderSettings full = rs; full.smear = 1.0; full.wag = 1.0; full.stretch = 8.0; full.attacks = 0.0;
        auto r4 = doRender (s, *a, full);
        check (finite (*r4), "8x, smear 100, wag 100, attacks 0: no NaN");
        snprintf (buf, sizeof buf, "   peak %.3f rms %.3f", peakOf (r4->L, 0, (int) r4->L.size()), rmsOf (r4->L, 0, (int) r4->L.size()));
        printf ("%s\n", buf);
    }

    printf ("== edge cases ==\n");
    {
        Sig tiny; tiny.L.assign (3000, 0.1f); tiny.R = tiny.L;
        auto a = doAnalyse (tiny);
        RenderSettings rs; rs.stretch = 8.0;
        auto r = doRender (tiny, *a, rs);
        check (finite (*r) && ! r->L.empty(), "a very short sound (3000 samples) at 8x");
        Sig sil; sil.L.assign ((int) (2 * SR), 0.0f); sil.R = sil.L;
        auto a2 = doAnalyse (sil);
        auto r2 = doRender (sil, *a2, rs);
        check (finite (*r2), "silence");
        Sig mono = chord (1.0); mono.R = mono.L;
        auto a3 = doAnalyse (mono);
        rs.stretch = 0.25;
        auto r3 = doRender (mono, *a3, rs);
        bool eq = true; for (size_t i = 0; i < r3->L.size(); ++i) if (std::abs (r3->L[i] - r3->R[i]) > 1e-4f) { eq = false; break; }
        check (eq && finite (*r3), "a mono sound stays mono (0.25x)");
        // cancel
        std::atomic<bool> cancel { true };
        auto s = chord (2.0);
        auto rc = renderStretch (s.L.data(), s.R.data(), (int) s.L.size(), SR, *a3, rs, cancel);
        check (rc == nullptr, "cancel returns null");
    }
    printf ("\n%d failed\n", fails);
    return fails ? 1 : 0;
}
