// Masquerade offline test.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Masquerade/Source plugins/alternative/Masquerade/tests/t_mum.cpp -o /tmp/t_mum && /tmp/t_mum
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <random>
#include <vector>
#include "MasqueradeDsp.h"

using namespace mum;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (! (c)) { ++fails; printf ("  FAIL: "); printf (__VA_ARGS__); printf ("\n"); } } while (0)
using Sig = std::vector<float>;
using Multi = std::vector<std::vector<float>>;
static double SR = 48000.0;

static std::vector<float> defaults() { std::vector<float> p (kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def; return p; }
static std::vector<float> with (std::initializer_list<std::pair<int, float>> kv, std::vector<float> p = defaults()) { for (auto& k : kv) p[(size_t) k.first] = k.second; return p; }
static std::vector<float> neutralP() { return with ({ { pVariation, 0 }, { pSFollow, 25 } }); }
static double db (double x) { return 20.0 * std::log10 (std::max (x, 1e-12)); }
static double cents (double a, double b) { return 1200.0 * std::log2 (a / b); }

//==============================================================================
// synthetic speech: a harmonic source (-12 dB/oct) through a Klatt cascade of 4 formants, syllable
// envelopes, f0 contours, plus S (4.5-10 kHz noise) and T (a burst and aspiration) between syllables
struct Truth { std::vector<std::pair<int, int>> voiced, sib; };
struct SpeechOpts { double f0 = 120.0, f0Spread = 0.0, glide = 0.0; double F[4] { 700, 1220, 2600, 3500 }; double seconds = 4.0; bool consonants = true; double level = 0.25; uint32_t seed = 1; double flutterHz = 0.0, flutterDepth = 0.0; };

struct Klatt
{
    double A = 1, B = 0, C = 0, y1 = 0, y2 = 0;
    void set (double sr, double F, double BW) { C = -std::exp (-2 * kPi * BW / sr); B = 2 * std::exp (-kPi * BW / sr) * std::cos (2 * kPi * F / sr); A = 1 - B - C; }
    double run (double x) { const double y = A * x + B * y1 + C * y2; y2 = y1; y1 = y; return y; }
};

static Sig makeSpeech (const SpeechOpts& o, Truth* tr = nullptr, double sr = SR)
{
    std::mt19937 rng (o.seed);
    auto U = [&] (double a, double b) { return std::uniform_real_distribution<double> (a, b) (rng); };
    std::normal_distribution<double> g (0.0, 1.0);
    const int n = (int) (o.seconds * sr);
    Sig x ((size_t) n, 0.0f);
    Klatt k[4]; const double bw[4] = { 90, 110, 160, 250 };
    for (int i = 0; i < 4; ++i) k[i].set (sr, o.F[i], bw[i]);
    sk::Biquad hpS, hpS2, lpS; hpS.highpass (sr, 4500, 0.7); hpS2.highpass (sr, 4500, 0.7); lpS.lowpass (sr, 10000, 0.7);
    double ph = 0.0, lp = 0.0;
    int pos = (int) (0.15 * sr);
    int syl = 0;
    while (pos < n - (int) (0.4 * sr))
    {
        const int len = (int) (U (0.18, 0.30) * sr);
        const double f0a = o.f0 * (1.0 + o.f0Spread * U (-1, 1)), f0b = f0a * (1.0 + o.glide * U (-1, 1));
        const double amp = U (0.7, 1.0);
        for (int i = 0; i < len && pos + i < n; ++i)
        {
            const double t = (double) i / len;
            const double env = std::pow (std::sin (kPi * t), 0.7) * amp;
            const double f0 = (f0a + (f0b - f0a) * t) * (1.0 + o.flutterDepth * std::sin (2 * kPi * o.flutterHz * (double) (pos + i) / sr));
            ph += 2 * kPi * f0 / sr; if (ph > 2 * kPi) ph -= 2 * kPi;
            double s = 0.0;
            const int nh = (int) (7500.0 / f0);
            for (int h = 1; h <= nh; ++h) s += std::sin (h * ph) / h;
            lp = 0.75 * lp + 0.25 * s;     // another -6 dB / oct above ~2 kHz
            double y = lp;
            for (auto& r : k) y = r.run (y);
            x[(size_t) (pos + i)] += (float) (env * y);
        }
        if (tr) tr->voiced.push_back ({ pos + len / 5, pos + len * 4 / 5 });
        pos += len;
        // a gap, sometimes with a consonant
        const int gap = (int) (U (0.06, 0.12) * sr);
        if (o.consonants && syl % 2 == 1)
        {
            const bool isS = (syl / 2) % 2 == 0;
            const int cl = isS ? (int) (U (0.10, 0.14) * sr) : (int) (0.05 * sr);
            const int c0 = pos + (gap - cl) / 2;
            for (int i = 0; i < cl && c0 + i < n; ++i)
            {
                const double t = (double) i / cl;
                double e = isS ? std::pow (std::sin (kPi * t), 0.5) * 0.35 : (i < (int) (0.006 * sr) ? 1.0 : 0.25 * std::exp (-(i - 0.006 * sr) / (0.015 * sr)));
                double v = g (rng);
                double y = isS ? lpS.process (hpS2.process (hpS.process (v))) * 2.0 : v * 0.35;
                x[(size_t) (c0 + i)] += (float) (e * y);
            }
            if (tr) tr->sib.push_back ({ c0, c0 + cl });
        }
        pos += gap;
        ++syl;
    }
    // level
    double pk = 0; for (float v : x) pk = std::max (pk, (double) std::abs (v));
    for (auto& v : x) v = (float) (v * o.level / pk * 2.0);
    return x;
}

//==============================================================================
// measurements (independent of the engine's own estimators)
static double frameF0 (const float* x, int n, double sr)
{
    const int W = 2048;
    if (n < W + (int) (sr / 60)) return 0.0;
    const int tMin = (int) (sr / 600), tMax = (int) (sr / 60);
    std::vector<double> r ((size_t) tMax + 2, 0.0);
    double e0 = 0; for (int i = 0; i < W; ++i) e0 += (double) x[i] * x[i];
    for (int t = tMin; t <= tMax; ++t)
    {
        double c = 0, e1 = 0;
        for (int i = 0; i < W; ++i) { c += (double) x[i] * x[i + t]; e1 += (double) x[i + t] * x[i + t]; }
        r[(size_t) t] = c / std::sqrt (e0 * e1 + 1e-30);
    }
    double best = 0; int bt = -1;
    for (int t = tMin + 1; t < tMax; ++t) if (r[(size_t) t] > best && r[(size_t) t] >= r[(size_t) t - 1] && r[(size_t) t] >= r[(size_t) t + 1]) { best = r[(size_t) t]; bt = t; }
    if (bt < 0 || best < 0.5) return 0.0;
    int pick = bt;
    for (int t = tMin + 1; t < bt; ++t) if (r[(size_t) t] >= 0.92 * best && r[(size_t) t] >= r[(size_t) t - 1] && r[(size_t) t] >= r[(size_t) t + 1]) { pick = t; break; }
    const double y0 = r[(size_t) pick - 1], y1 = r[(size_t) pick], y2 = r[(size_t) pick + 1], den = y0 - 2 * y1 + y2;
    const double d = std::abs (den) > 1e-12 ? 0.5 * (y0 - y2) / den : 0.0;
    return sr / (pick + d);
}

// median f0 over loud frames (within 10 dB of the loudest), every 1024 samples
static double medianF0 (const Sig& x, double sr = SR)
{
    const int hop = 1024, W = 2048 + (int) (sr / 60) + 2;
    std::vector<double> lv;
    for (int s = 0; s + W < (int) x.size(); s += hop) { double e = 0; for (int i = 0; i < 2048; ++i) e += (double) x[(size_t) (s + i)] * x[(size_t) (s + i)]; lv.push_back (e); }
    double mx = 0; for (double v : lv) mx = std::max (mx, v);
    std::vector<double> f;
    for (size_t j = 0; j < lv.size(); ++j)
        if (lv[j] > mx * 0.1) { const double v = frameF0 (x.data() + j * hop, W, sr); if (v > 0) f.push_back (v); }
    if (f.empty()) return 0.0;
    std::sort (f.begin(), f.end());
    return f[f.size() / 2];
}

// long-term spectral envelope of the loud voiced frames: mean power spectrum (4096 Hann), smoothed +-200 Hz, dB
struct Env { std::vector<double> hz, dbv; };
static Env envelopeOf (const Sig& x, double sr = SR, double smoothHz = 200.0)
{
    const int N = 4096, half = N / 2;
    Fft fft; fft.init (N);
    std::vector<double> re (N), im (N), P ((size_t) half + 1, 0.0), lv;
    for (int s = 0; s + N < (int) x.size(); s += N / 4) { double e = 0; for (int i = 0; i < N; ++i) e += (double) x[(size_t) (s + i)] * x[(size_t) (s + i)]; lv.push_back (e); }
    double mx = 0; for (double v : lv) mx = std::max (mx, v);
    int j = 0;
    for (int s = 0; s + N < (int) x.size(); s += N / 4, ++j)
    {
        if (lv[(size_t) j] < mx * 0.15) continue;
        // skip frames whose energy is mostly above 4 kHz (S)
        for (int i = 0; i < N; ++i) { re[(size_t) i] = x[(size_t) (s + i)] * (0.5 - 0.5 * std::cos (2 * kPi * i / N)); im[(size_t) i] = 0; }
        fft.run (re.data(), im.data(), false);
        double lo = 0, hi = 0;
        for (int k = 1; k <= half; ++k) { const double p = re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k]; (k * sr / N < 3000 ? lo : hi) += p; }
        if (hi > lo) continue;
        for (int k = 0; k <= half; ++k) P[(size_t) k] += re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k];
    }
    const int w = (int) (smoothHz / (sr / N));
    std::vector<double> S ((size_t) half + 1, 0.0);
    for (int k = 0; k <= half; ++k) { double a = 0; int c = 0; for (int q = std::max (0, k - w); q <= std::min (half, k + w); ++q) { a += P[(size_t) q]; ++c; } S[(size_t) k] = a / c; }
    Env e;
    for (int i = 0; i < 96; ++i)
    {
        const double hz = 150.0 * std::pow (5000.0 / 150.0, i / 95.0);
        const double b = hz / (sr / N); const int k0 = (int) b; const double fr = b - k0;
        e.hz.push_back (hz); e.dbv.push_back (10 * std::log10 (S[(size_t) k0] * (1 - fr) + S[(size_t) k0 + 1] * fr + 1e-30));
    }
    return e;
}
static double envAtHz (const Env& e, double hz)
{
    if (hz <= e.hz.front()) return e.dbv.front();
    if (hz >= e.hz.back()) return e.dbv.back();
    for (size_t i = 1; i < e.hz.size(); ++i) if (e.hz[i] >= hz) { const double t = (hz - e.hz[i - 1]) / (e.hz[i] - e.hz[i - 1]); return e.dbv[i - 1] + (e.dbv[i] - e.dbv[i - 1]) * t; }
    return e.dbv.back();
}
// correlation of b's envelope with a's envelope moved by ratio (b(f) against a(f / ratio)), 150 Hz .. hiHz
static double envCorr (const Env& a, const Env& b, double ratio = 1.0, double hiHz = 4000.0)
{
    std::vector<double> u, v;
    for (size_t i = 0; i < b.hz.size(); ++i)
    {
        const double f = b.hz[i];
        if (f > hiHz || f / ratio < 150.0) continue;
        u.push_back (envAtHz (a, f / ratio)); v.push_back (b.dbv[i]);
    }
    double mu = 0, mv = 0; for (size_t i = 0; i < u.size(); ++i) { mu += u[i]; mv += v[i]; }
    mu /= u.size(); mv /= v.size();
    double c = 0, su = 0, sv = 0; for (size_t i = 0; i < u.size(); ++i) { c += (u[i] - mu) * (v[i] - mv); su += (u[i] - mu) * (u[i] - mu); sv += (v[i] - mv) * (v[i] - mv); }
    return c / std::sqrt (su * sv + 1e-30);
}
// the formant ratio that best maps a's envelope onto b's
static double bestWarp (const Env& a, const Env& b)
{
    double best = -2, at = 1;
    for (double r = 0.6; r <= 1.45; r += 0.0025) { const double c = envCorr (a, b, r, 4000.0); if (c > best) { best = c; at = r; } }
    return at;
}
static double peakNear (const Env& e, double lo, double hi)
{
    double best = -1e9, at = 0;
    for (size_t i = 1; i + 1 < e.hz.size(); ++i)
        if (e.hz[i] >= lo && e.hz[i] <= hi && e.dbv[i] > best && e.dbv[i] >= e.dbv[i - 1] && e.dbv[i] >= e.dbv[i + 1])
        {
            best = e.dbv[i];
            const double y0 = e.dbv[i - 1], y1 = e.dbv[i], y2 = e.dbv[i + 1], den = y0 - 2 * y1 + y2;
            const double d = std::abs (den) > 1e-9 ? 0.5 * (y0 - y2) / den : 0.0;
            at = 150.0 * std::pow (5000.0 / 150.0, (i + d) / 95.0);
        }
    return at;
}

// HF (> 4 kHz) energy over ranges
static double hfEnergy (const Sig& x, const std::vector<std::pair<int, int>>& rg, double sr = SR)
{
    sk::Biquad a, b, c, d; a.highpass (sr, 4000, 0.5412); b.highpass (sr, 4000, 1.3066); c.highpass (sr, 4000, 0.5412); d.highpass (sr, 4000, 1.3066);
    std::vector<double> y (x.size());
    for (size_t i = 0; i < x.size(); ++i) y[i] = d.process (c.process (b.process (a.process (x[i]))));
    double e = 0; for (auto& r : rg) for (int i = r.first; i < r.second && i < (int) y.size(); ++i) e += y[(size_t) i] * y[(size_t) i];
    return e;
}

// speech span: first to last 10 ms block above -35 dB of the loudest
static double speechSpan (const Sig& x, double sr = SR)
{
    const int B = (int) (0.01 * sr);
    std::vector<double> e;
    for (size_t s = 0; s + B <= x.size(); s += B) { double a = 0; for (int i = 0; i < B; ++i) a += (double) x[s + i] * x[s + i]; e.push_back (a); }
    double mx = 0; for (double v : e) mx = std::max (mx, v);
    int f = -1, l = -1;
    for (size_t i = 0; i < e.size(); ++i) if (e[i] > mx * 3.2e-4) { if (f < 0) f = (int) i; l = (int) i; }
    return f < 0 ? 0.0 : (l - f + 1) * 0.01;
}
// syllable envelope (10 ms RMS dB, floor -50) for an intelligibility proxy
static std::vector<double> sylEnv (const Sig& x, double sr = SR, double timeScale = 1.0)
{
    const int B = (int) (0.01 * sr * timeScale);
    std::vector<double> e;
    for (size_t s = 0; s + B <= x.size(); s += B) { double a = 0; for (int i = 0; i < B; ++i) a += (double) x[s + i] * x[s + i]; e.push_back (a / B); }
    double mx = 1e-30; for (double v : e) mx = std::max (mx, v);
    for (auto& v : e) v = std::max (-50.0, 10 * std::log10 (v / mx + 1e-30));
    return e;
}
static double corrVec (const std::vector<double>& a, const std::vector<double>& b)
{
    const size_t n = std::min (a.size(), b.size());
    double ma = 0, mb = 0; for (size_t i = 0; i < n; ++i) { ma += a[i]; mb += b[i]; } ma /= n; mb /= n;
    double c = 0, sa = 0, sb = 0; for (size_t i = 0; i < n; ++i) { c += (a[i] - ma) * (b[i] - mb); sa += (a[i] - ma) * (a[i] - ma); sb += (b[i] - mb) * (b[i] - mb); }
    return c / std::sqrt (sa * sb + 1e-30);
}
static bool finiteAll (const Sig& x) { for (float v : x) if (! std::isfinite (v)) return false; return true; }
static double peakOf (const Sig& x) { double p = 0; for (float v : x) p = std::max (p, (double) std::abs (v)); return p; }

// one offline take of a mono signal
static Sig take1 (const std::vector<float>& p, const Sig& x, int take = 0, TakeInfo* info = nullptr, double sr = SR)
{
    Multi in { x }, out;
    if (! renderTake (p.data(), take, in, sr, out, info)) return {};
    return out[0];
}

// live insert: channels x samples in; returns channels x (n + latency) out (kit order for 6 / 8)
static Multi runLive (const std::vector<float>& p, const Multi& in, double sr = SR, int block = 256, bool randomBlocks = false, double* cpuSec = nullptr, Dsp* keep = nullptr)
{
    auto d = std::make_unique<Dsp>();
    d->prepare (sr);
    const int nc = (int) in.size();
    d->setOutput (nc >= 8 ? sk::OutMode::surround71 : (nc >= 6 ? sk::OutMode::surround51 : sk::OutMode::stereo), 0.0);
    std::vector<float> pp = p; pp[(size_t) pMode] = (float) kModeLive;
    const int n = (int) in[0].size(), L = d->getLatencySamples();
    const int outCh = nc >= 6 ? nc : nc;
    Multi out ((size_t) outCh, std::vector<float> ((size_t) (n + L), 0.0f));
    std::mt19937 rng (5);
    double x[8], o[8];
    const auto t0 = std::chrono::steady_clock::now();
    int i = 0;
    while (i < n + L)
    {
        const int b = randomBlocks ? 1 + (int) (rng() % 2048) : block;
        d->setParams (pp.data());
        for (int k = 0; k < b && i < n + L; ++k, ++i)
        {
            for (int c = 0; c < 8; ++c) x[c] = c < nc && i < n ? (double) in[(size_t) c][(size_t) i] : 0.0;
            d->processMulti (x, nc, o);
            for (int c = 0; c < outCh; ++c) out[(size_t) c][(size_t) i] = (float) o[c];
        }
    }
    if (cpuSec) *cpuSec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    if (keep) *keep = *d;
    return out;
}
static Sig dropLatency (const Sig& y, int L, int n) { return Sig (y.begin() + L, y.begin() + L + n); }

//==============================================================================
int main (int argc, char** argv)
{
    (void) argc; (void) argv;
    printf ("Masquerade offline test\n");
    Truth tr;
    SpeechOpts so; so.f0 = 120; so.seconds = 4.0;
    const Sig sp = makeSpeech (so, &tr);                         // flat f0 per syllable (pitch accuracy)
    SpeechOpts sv = so; sv.f0Spread = 0.12; sv.glide = 0.08; sv.seed = 3;
    Truth trv; const Sig spv = makeSpeech (sv, &trv);           // varied intonation (formants, characters)
    const int n = (int) sp.size();
    printf ("signals: %.1f s, %d syllables, %d consonants, peak %.1f dBFS, %.1f LUFS\n", n / SR, (int) tr.voiced.size(), (int) tr.sib.size(),
            db (peakOf (sp)), integratedLufs (sp.data(), n, SR));

    // ---- report on the line ----
    {
        LineReport rep;
        CHECK (analyseLine (sp.data(), n, SR, rep), "analyseLine");
        printf ("report: f0 %.1f Hz (%.1f..%.1f), voiced %.0f %%, unvoiced %.0f %%, %d sibilant runs, F1 %.0f F2 %.0f F3 %.0f, %.1f LUFS, S %.1f dB\n",
                rep.medianF0, rep.f0Lo, rep.f0Hi, 100 * rep.voicedFraction, 100 * rep.unvoicedFraction, rep.sibilants, rep.f1, rep.f2, rep.f3, rep.lufs, rep.sibilanceDb);
        CHECK (std::abs (cents (rep.medianF0, 120.0)) < 15.0, "report f0 %.2f", rep.medianF0);
        CHECK (std::abs (rep.f1 - 700) < 120 && std::abs (rep.f2 - 1220) < 150 && std::abs (rep.f3 - 2600) < 250, "report formants %.0f %.0f %.0f", rep.f1, rep.f2, rep.f3);
        CHECK (rep.sibilants >= (int) tr.sib.size() - 1, "sibilant runs %d of %d", rep.sibilants, (int) tr.sib.size());
        // truth: S frames classified unvoiced, vowel cores voiced
        int sOk = 0, sAll = 0, vOk = 0, vAll = 0;
        const int H = frameSizeFor (SR) / 4;
        for (int f = 0; f < rep.nFrames; ++f)
        {
            const int c = f * H;
            for (auto& r : tr.sib) if (c >= r.first + H && c < r.second - H) { ++sAll; if (rep.cls[(size_t) f] == fcUnvoiced) ++sOk; }
            for (auto& r : tr.voiced) if (c >= r.first && c < r.second) { ++vAll; if (rep.cls[(size_t) f] == fcVoiced) ++vOk; }
        }
        printf ("classes: S frames unvoiced %d/%d, vowel cores voiced %d/%d\n", sOk, sAll, vOk, vAll);
        CHECK (sOk >= sAll * 9 / 10 && vOk >= vAll * 9 / 10, "classification");
    }

    // ---- pitch shift accuracy, formant preserving (offline takes and live) ----
    {
        const Env e0 = envelopeOf (sp);
        printf ("pitch (offline): st -> measured f0, error cents, envelope corr, loudness diff\n");
        for (double st : { -12.0, -9.0, -6.0, -4.0, -2.0, -1.0, 1.0, 2.0, 4.0, 6.0, 9.0, 12.0 })
        {
            const Sig y = take1 (with ({ { pPitch, (float) st } }, neutralP()), sp);
            const double f = medianF0 (y), want = 120.0 * std::pow (2.0, st / 12.0);
            const double ec = envCorr (e0, envelopeOf (y));
            const double dl = integratedLufs (y.data(), (int) y.size(), SR) - integratedLufs (sp.data(), n, SR);
            printf ("  %+4.0f st: %7.2f Hz (want %7.2f) %+6.1f c, env corr %.3f, %+.2f dB\n", st, f, want, cents (f, want), ec, dl);
            CHECK (std::abs (cents (f, want)) < 15.0, "pitch %+.0f st: %.1f cents", st, cents (f, want));
            if (std::abs (st) <= 4.0) CHECK (ec >= 0.9, "envelope corr %.3f at %+.0f st", ec, st);
            CHECK (std::abs (dl) <= 1.0, "loudness %+.2f dB at %+.0f st", dl, st);
            CHECK ((int) y.size() == n && finiteAll (y), "length / finite");
        }
        printf ("pitch (live):\n");
        for (double st : { -4.0, 3.0 })
        {
            const Multi y = runLive (with ({ { pPitch, (float) st } }, neutralP()), Multi { sp });
            Dsp tmp; tmp.prepare (SR);
            const Sig o2 = dropLatency (y[0], tmp.getLatencySamples(), n);
            const double f = medianF0 (o2), want = 120.0 * std::pow (2.0, st / 12.0);
            printf ("  %+4.0f st: %7.2f Hz (want %7.2f) %+6.1f c, env corr %.3f\n", st, f, want, cents (f, want), envCorr (e0, envelopeOf (o2)));
            CHECK (std::abs (cents (f, want)) < 15.0, "live pitch %+.0f: %.1f c", st, cents (f, want));
        }
    }

    // ---- formant shift: formants move, f0 stays ----
    {
        // a voice whose f0 moves a lot fills the spectrum, so the formant peaks can be read
        SpeechOpts fo = sv; fo.f0Spread = 0.25; fo.glide = 0.2; fo.seconds = 6.0; fo.seed = 5;
        const Sig sf = makeSpeech (fo);
        const Env e0 = envelopeOf (sf, SR, 120.0);
        const double F1 = peakNear (e0, 450, 950), F2 = peakNear (e0, 1000, 1600), F3 = peakNear (e0, 2200, 3100);
        const double f00 = medianF0 (sf);
        printf ("formant (offline): input F1 %.0f F2 %.0f F3 %.0f (true 700 1220 2600), f0 %.1f\n", F1, F2, F3, f00);
        printf ("  shift: best-fit envelope warp, F1 / F2 / F3 peak ratios, f0 change, moved-envelope corr\n");
        for (double pct : { -30.0, -20.0, -10.0, 10.0, 20.0, 30.0 })
        {
            const double r = 1.0 + pct / 100.0;
            const Sig y = take1 (with ({ { pFormant, (float) pct } }, neutralP()), sf);
            const Env e = envelopeOf (y, SR, 120.0);
            const double g1 = peakNear (e, F1 * r * 0.85, F1 * r * 1.15), g2 = peakNear (e, F2 * r * 0.88, F2 * r * 1.12), g3 = peakNear (e, F3 * r * 0.9, F3 * r * 1.1);
            const double f = medianF0 (y), bw = bestWarp (e0, e);
            const double ec = envCorr (e0, e, r, 4000.0);
            printf ("  %+4.0f %%: warp x%.3f (want %.2f), F1 x%.3f F2 x%.3f F3 x%.3f, f0 %+5.1f c, corr %.3f\n", pct, bw, r, g1 / F1, g2 / F2, g3 / F3, cents (f, f00), ec);
            CHECK (std::abs (bw / r - 1.0) < 0.03, "formant %+.0f%%: warp %.3f", pct, bw);
            CHECK (std::abs (g1 / F1 / r - 1.0) < 0.06 && std::abs (g3 / F3 / r - 1.0) < 0.06, "formant %+.0f%%: F1 / F3 ratio %.3f %.3f", pct, g1 / F1, g3 / F3);
            CHECK (g2 <= 0.0 || std::abs (g2 / F2 / r - 1.0) < 0.08, "formant %+.0f%%: F2 ratio %.3f", pct, g2 / F2);   // F2 sits on F1's skirt: read less well
            CHECK (std::abs (cents (f, f00)) < 15.0, "formant %+.0f%%: f0 %.1f cents", pct, cents (f, f00));
            CHECK (ec >= 0.9, "moved envelope corr %.3f", ec);
        }
        // live formant (+15 %)
        {
            Dsp tmp; tmp.prepare (SR);
            const Multi y = runLive (with ({ { pFormant, 15.0f } }, neutralP()), Multi { sf });
            const Sig o = dropLatency (y[0], tmp.getLatencySamples(), (int) sf.size());
            const double bw = bestWarp (e0, envelopeOf (o, SR, 120.0));
            printf ("  live +15 %%: warp x%.3f, f0 %+.1f c\n", bw, cents (medianF0 (o), f00));
            CHECK (std::abs (bw / 1.15 - 1.0) < 0.03 && std::abs (cents (medianF0 (o), f00)) < 15.0, "live formant");
        }
    }

    // ---- time stretch: duration by the ratio, pitch kept ----
    {
        const double span0 = speechSpan (sp);
        printf ("rate (offline): ratio -> length, speech span ratio, f0 cents\n");
        for (double rt : { 0.7, 0.85, 1.15, 1.4 })
        {
            const Sig y = take1 (with ({ { pRate, (float) rt } }, neutralP()), sp);
            const double lenR = (double) y.size() / n, spanR = speechSpan (y) / span0, f = medianF0 (y);
            printf ("  %.2fx: length x%.4f (want %.4f), span x%.4f, f0 %+.1f c, %+.2f dB\n", rt, lenR, 1.0 / rt, spanR, cents (f, 120.0),
                    integratedLufs (y.data(), (int) y.size(), SR) - integratedLufs (sp.data(), n, SR));
            CHECK (std::abs (spanR * rt - 1.0) < 0.02, "rate %.2f span %.4f", rt, spanR);
            CHECK (std::abs (cents (f, 120.0)) < 15.0, "rate %.2f pitch %.1f c", rt, cents (f, 120.0));
            CHECK (finiteAll (y), "finite");
        }
    }

    // ---- sibilants: HF energy of the S / T ranges ----
    {
        const double e0 = hfEnergy (sp, tr.sib);
        printf ("sibilants (offline): HF energy of the S/T ranges, dB vs input\n");
        for (auto kv : std::vector<std::pair<int, float>> { { pPitch, -4 }, { pPitch, 4 }, { pPitch, 7 }, { pFormant, 20 }, { pFormant, -20 } })
        {
            const Sig y = take1 (with ({ kv }, neutralP()), sp);
            const double d = db (std::sqrt (hfEnergy (y, tr.sib) / e0));
            printf ("  %s %+.0f: %+.2f dB\n", kv.first == pPitch ? "pitch" : "formant", kv.second, d);
            CHECK (std::abs (d) <= 3.0, "sibilant HF %+.2f dB", d);
        }
    }

    // ---- the other controls: intonation, drift and jitter bounds, breath, tone ----
    {
        auto f0Frames = [] (const Sig& x) { LineReport r; analyseLine (x.data(), (int) x.size(), SR, r); return r; };
        const LineReport ri = f0Frames (spv);
        auto spreadOf = [] (const LineReport& r) { std::vector<double> l; for (float f : r.f0) if (f > 0 && std::abs (12 * std::log2 (f / r.medianF0)) < 5.0) l.push_back (12 * std::log2 (f / r.medianF0)); double m = 0, s = 0; for (double v : l) m += v; m /= l.size(); for (double v : l) s += (v - m) * (v - m); return std::sqrt (s / l.size()); };
        const double s0 = spreadOf (ri);
        const double sMono = spreadOf (f0Frames (take1 (with ({ { pIntonation, 0 } }, neutralP()), spv)));
        const double sSing = spreadOf (f0Frames (take1 (with ({ { pIntonation, 150 } }, neutralP()), spv)));
        printf ("intonation: f0 spread %.2f st in, %.2f st at 0 %%, %.2f st at 150 %%\n", s0, sMono, sSing);
        CHECK (sMono < 0.3 * s0 && sSing > 1.3 * s0 && sSing < 1.7 * s0, "intonation");
        // drift: frame by frame against the input (same timing), at most 25 cents
        const LineReport rd = f0Frames (take1 (with ({ { pDrift, 100 } }, neutralP()), spv));
        double mx = 0, rms = 0; int cnt = 0;
        for (int f = 0; f < std::min (ri.nFrames, rd.nFrames); ++f)
            if (ri.f0[(size_t) f] > 0 && rd.f0[(size_t) f] > 0 && ri.cls[(size_t) f] == fcVoiced && rd.cls[(size_t) f] == fcVoiced)
            { const double c = cents (rd.f0[(size_t) f], ri.f0[(size_t) f]); if (std::abs (c) < 200) { mx = std::max (mx, std::abs (c)); rms += c * c; ++cnt; } }
        rms = std::sqrt (rms / std::max (1, cnt));
        printf ("drift 100 %%: pitch wander rms %.1f cents, largest %.1f cents (bound 25 + tracker noise)\n", rms, mx);
        CHECK (rms > 5.0 && mx < 32.0, "drift bounded");
        // jitter: each syllable moves (cross-correlation of 1 ms energy envelopes), at most 12 ms
        {
            const Sig yj = take1 (with ({ { pJitter, 100 } }, neutralP()), spv);
            auto env1 = [] (const Sig& x) { std::vector<double> e; for (size_t s2 = 0; s2 + 48 <= x.size(); s2 += 48) { double a = 0; for (int i = 0; i < 48; ++i) a += (double) x[s2 + i] * x[s2 + i]; e.push_back (std::sqrt (a)); } return e; };
            const auto ea = env1 (spv), eb = env1 (yj);
            double jm = 0, js = 0; int jn = 0;
            for (auto& v2 : trv.voiced)
            {
                const int a = std::max (0, v2.first / 48 - 60), b = std::min ((int) ea.size() - 1, v2.second / 48 + 60);
                double best = -1; int bl = 0;
                for (int lag = -30; lag <= 30; ++lag)
                {
                    double c = 0, e1 = 0, e2 = 0;
                    for (int i = a; i < b; ++i) { const int j = i + lag; if (j < 0 || j >= (int) eb.size()) continue; c += ea[(size_t) i] * eb[(size_t) j]; e1 += ea[(size_t) i] * ea[(size_t) i]; e2 += eb[(size_t) j] * eb[(size_t) j]; }
                    const double r = c / std::sqrt (e1 * e2 + 1e-30);
                    if (r > best) { best = r; bl = lag; }
                }
                jm = std::max (jm, std::abs ((double) bl)); js += (double) bl * bl; ++jn;
            }
            printf ("jitter 100 %%: %d syllables moved rms %.1f ms, largest %.0f ms (bound 12 ms; the envelope match reads +-4 ms)\n", jn, std::sqrt (js / jn), jm);
            CHECK (jm <= 24.0 && std::sqrt (js / jn) >= 1.5, "jitter bounded");   // 12 ms + about one pitch period of mark placement + the +-4 ms envelope match
        }
        // breath: more noise in the vowels (pitch strength down), upper band up, loudness the same
        auto vowelStats = [&] (const Sig& x, double& hf, double& r)
        {
            // energy above 2.5 kHz and the periodicity of that band (normalised autocorrelation at the pitch period)
            sk::Biquad a, b2; a.highpass (SR, 2500, 0.7); b2.highpass (SR, 2500, 0.7);
            std::vector<double> y (x.size()); for (size_t i = 0; i < x.size(); ++i) y[i] = b2.process (a.process (x[i]));
            double eh = 0, et = 0; for (auto& v2 : trv.voiced) for (int i = v2.first; i < v2.second; ++i) { eh += y[(size_t) i] * y[(size_t) i]; et += (double) x[(size_t) i] * x[(size_t) i]; }
            hf = 10 * std::log10 (eh / et);
            double rs = 0; int rn = 0;
            for (auto& v2 : trv.voiced)
            {
                const int c = (v2.first + v2.second) / 2;
                double best = 0;
                for (int t = 300; t < 600; ++t) { double cc = 0, e1 = 0, e2 = 0; for (int i = 0; i < 1200; ++i) { cc += y[(size_t) (c + i)] * y[(size_t) (c + i - t)]; e1 += y[(size_t) (c + i)] * y[(size_t) (c + i)]; e2 += y[(size_t) (c + i - t)] * y[(size_t) (c + i - t)]; } best = std::max (best, cc / std::sqrt (e1 * e2 + 1e-30)); }
                rs += best; ++rn;
            }
            r = rs / rn;
        };
        double h0, r0, h1, r1; vowelStats (spv, h0, r0);
        const Sig yb = take1 (with ({ { pBreath, 70 } }, neutralP()), spv); vowelStats (yb, h1, r1);
        printf ("breath 70 %%: vowel periodicity above 2.5 kHz %.3f -> %.3f, vowel energy above 2.5 kHz %+.1f dB, loudness %+.2f dB\n", r0, r1, h1 - h0,
                integratedLufs (yb.data(), (int) yb.size(), SR) - integratedLufs (spv.data(), (int) spv.size(), SR));
        CHECK (r1 < 0.6 * r0 && h1 > h0 - 1.0, "breath");
        // tone: tilt of the vowel cores (2.5-3.5 kHz against 300-800 Hz)
        auto tilt = [&] (const Sig& x)
        {
            Fft ft; ft.init (4096);
            double lo = 0, hi = 0;
            for (auto& v2 : trv.voiced)
            {
                const int c = (v2.first + v2.second) / 2 - 2048;
                std::vector<double> re (4096), im (4096, 0.0);
                for (int i = 0; i < 4096; ++i) re[(size_t) i] = x[(size_t) (c + i)] * (0.5 - 0.5 * std::cos (2 * kPi * i / 4096));
                ft.run (re.data(), im.data(), false);
                for (int k = 1; k < 2048; ++k) { const double hz = k * SR / 4096, p2 = re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k]; if (hz > 300 && hz < 800) lo += p2; if (hz > 2500 && hz < 3500) hi += p2; }
            }
            return 10 * std::log10 (hi / lo);
        };
        const double t0 = tilt (spv), tUp = tilt (take1 (with ({ { pTone, 50 } }, neutralP()), spv)), tDn = tilt (take1 (with ({ { pTone, -50 } }, neutralP()), spv));
        printf ("tone: vowel tilt (2.5-3.5 kHz vs 0.3-0.8 kHz) %+.1f dB at +50 %%, %+.1f dB at -50 %% (2 dB/oct over ~2.4 oct = 4.9 dB)\n", tUp - t0, tDn - t0);
        CHECK (tUp - t0 > 3.5 && tUp - t0 < 6.0 && tDn - t0 < -3.5 && tDn - t0 > -6.0, "tone tilt");
    }

    // ---- loudness (live, after it settles) ----
    {
        SpeechOpts lo = sv; lo.seconds = 10.0; lo.seed = 9;
        const Sig x = makeSpeech (lo);
        Dsp tmp; tmp.prepare (SR);
        const int L = tmp.getLatencySamples(), m = (int) x.size();
        for (auto p : { with ({ { pPitch, 4 } }, neutralP()), with ({ { pFormant, 20 }, { pBreath, 40 } }, neutralP()), with ({ { pTone, -60 }, { pPitch, -3 } }, neutralP()) })
        {
            const Multi y = runLive (p, Multi { x });
            const Sig o = dropLatency (y[0], L, m);
            const int s0 = (int) (3.0 * SR);
            const double li = integratedLufs (x.data() + s0, m - s0, SR), lo2 = integratedLufs (o.data() + s0, m - s0, SR);
            printf ("loudness (live, 3-10 s): %+.2f dB\n", lo2 - li);
            CHECK (std::abs (lo2 - li) <= 1.0, "live loudness %+.2f", lo2 - li);
        }
    }

    // ---- takes: distinct, bounded, repeatable ----
    {
        auto p = with ({ { pVariation, 60 }, { pTakes, 8 }, { pSeed, 42 } });
        const float var = 0.6f;
        double minD = 1e9;
        bool inRange = true;
        std::vector<TakeSettings> ts;
        for (int i = 1; i <= kMaxTakes; ++i) ts.push_back (takeSettings (p.data(), i));
        for (auto& s : ts)
            inRange = inRange && std::abs (s.offPitch) <= var * kVarPitchSt + 1e-5f && std::abs (s.offFormant) <= var * kVarFormantPct + 1e-5f
                              && std::abs (s.offRate) <= var * kVarRate + 1e-6f && std::abs (s.offTone) <= var * kVarTonePct + 1e-5f && std::abs (s.offBreath) <= var * kVarBreath + 1e-5f;
        for (size_t a = 0; a < ts.size(); ++a)
            for (size_t b = a + 1; b < ts.size(); ++b)
            {
                const double d = std::sqrt (std::pow ((ts[a].offPitch - ts[b].offPitch) / (var * kVarPitchSt), 2) + std::pow ((ts[a].offFormant - ts[b].offFormant) / (var * kVarFormantPct), 2)
                                          + std::pow ((ts[a].offRate - ts[b].offRate) / (var * kVarRate), 2) + std::pow ((ts[a].offTone - ts[b].offTone) / (var * kVarTonePct), 2)
                                          + std::pow ((ts[a].offBreath - ts[b].offBreath) / (var * kVarBreath), 2));
                minD = std::min (minD, d);
            }
        printf ("takes: all takes at Variation 60: offsets in range %s, min pairwise distance %.3f (normalised, 5 dims)\n", inRange ? "yes" : "NO", minD);
        CHECK (inRange, "offsets in range");
        CHECK (minD > 0.25, "takes distinct %.3f", minD);

        auto p8 = with ({ { pVariation, 60 }, { pTakes, 6 }, { pSeed, 42 } });
        std::vector<Take> A, B, C;
        const auto t0 = std::chrono::steady_clock::now();
        CHECK (renderTakes (p8.data(), sp.data(), n, SR, A), "renderTakes");
        const double rt = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        CHECK (renderTakes (p8.data(), sp.data(), n, SR, B), "renderTakes 2");
        auto p8b = p8; p8b[(size_t) pSeed] = 43;
        CHECK (renderTakes (p8b.data(), sp.data(), n, SR, C), "renderTakes 3");
        bool same = A.size() == B.size(), diffSeed = false;
        for (size_t i = 0; same && i < A.size(); ++i) same = A[i].audio == B[i].audio;
        for (size_t i = 0; i < std::min (A.size(), C.size()); ++i) if (A[i].audio != C[i].audio) diffSeed = true;
        printf ("takes: 6 takes rendered in %.2f s (%.1fx real time); same seed bit-identical %s; seed 43 differs %s\n", rt, 6 * n / SR / rt, same ? "yes" : "NO", diffSeed ? "yes" : "NO");
        CHECK (same, "same seed bit-identical");
        CHECK (diffSeed, "different seed differs");
        printf ("  take: pitch off (st) measured, formant off, rate -> length, loudness diff, limiter\n");
        double maxCorr = 0;
        for (size_t i = 0; i < A.size(); ++i)
        {
            const auto& t = A[i].info;
            const double want = 120.0 * std::pow (2.0, t.s.pitchSt / 12.0), f = medianF0 (A[i].audio);
            printf ("  %2d: %+5.2f st (meas %+5.2f), %+5.1f %%, rate %.3f -> x%.3f, %+.2f dB, lim %.1f dB\n", (int) i + 1, t.s.pitchSt, 12 * std::log2 (f / 120.0),
                    t.s.formantPct, t.s.rate, A[i].audio.size() / (double) n, t.outLufs - t.inLufs, t.limitDb);
            CHECK (std::abs (cents (f, want)) < 20.0, "take %d pitch %.1f c", (int) i + 1, cents (f, want));
            CHECK (std::abs (t.outLufs - t.inLufs) <= 1.0, "take loudness");
            for (size_t j = i + 1; j < A.size(); ++j)
            {
                const size_t m = std::min (A[i].audio.size(), A[j].audio.size());
                double c = 0, a2 = 0, b2 = 0; for (size_t k = 0; k < m; ++k) { c += A[i].audio[k] * A[j].audio[k]; a2 += A[i].audio[k] * A[i].audio[k]; b2 += A[j].audio[k] * A[j].audio[k]; }
                maxCorr = std::max (maxCorr, c / std::sqrt (a2 * b2 + 1e-30));
            }
        }
        printf ("  highest waveform correlation between two takes: %.3f\n", maxCorr);
        CHECK (maxCorr < 0.9, "takes audibly different");
    }

    // ---- live: different block sizes give identical output; takes renders repeat ----
    {
        auto p = with ({ { pPitch, -3 }, { pFormant, -8 }, { pBreath, 30 }, { pJitter, 40 }, { pDrift, 50 }, { pIntonation, 70 }, { pTone, -20 } });
        const Multi a = runLive (p, Multi { sp, sp }, SR, 512);
        const Multi b = runLive (p, Multi { sp, sp }, SR, 1, true);
        const Multi c = runLive (p, Multi { sp, sp }, SR, 37);
        CHECK (a == b && a == c, "live block sizes identical");
        const Sig t1 = take1 (p, sp, 3), t2 = take1 (p, sp, 3);
        CHECK (t1 == t2 && ! t1.empty(), "renderTake repeats");
        printf ("block sizes: live output identical for 512 / random 1..2048 / 37: %s; renderTake twice identical: %s\n", a == b && a == c ? "yes" : "NO", t1 == t2 ? "yes" : "NO");
    }

    // ---- latency and transparency ----
    {
        for (double r : { 44100.0, 48000.0, 96000.0 })
        {
            Dsp d; d.prepare (r);
            printf ("latency %.0f Hz: %d samples (%.1f ms)\n", r, d.getLatencySamples(), 1000.0 * d.getLatencySamples() / r);
        }
        Dsp tmp; tmp.prepare (SR);
        const int L = tmp.getLatencySamples();
        Sig imp ((size_t) 24000, 0.0f); imp[5000] = 0.5f;
        for (auto p : { neutralP(), with ({ { pTone, 30 } }, neutralP()), with ({ { pFormant, 10 } }, neutralP()) })
        {
            const Multi y = runLive (p, Multi { imp });
            int at = 0; double mx = 0; for (size_t i = 0; i < y[0].size(); ++i) if (std::abs (y[0][i]) > mx) { mx = std::abs (y[0][i]); at = (int) i; }
            CHECK (at - 5000 == L, "impulse at %d (latency %d)", at - 5000, L);
        }
        printf ("impulse peak at the reported latency (neutral, tone +30, formant +10): checked\n");
        // bit exact when nothing is asked, layouts 1 / 2 / 6 / 8
        for (int nc : { 1, 2, 6, 8 })
        {
            Multi in;
            for (int c = 0; c < nc; ++c) { Sig s2 = sp; for (auto& v : s2) v *= (float) (0.4 + 0.1 * c); in.push_back (s2); }
            const Multi y = runLive (neutralP(), in);
            bool exact = true;
            for (int c = 0; c < nc; ++c) for (int i = 0; i < n; ++i) if ((double) y[(size_t) c][(size_t) (i + L)] != (double) in[(size_t) c][(size_t) i]) { exact = false; break; }
            CHECK (exact, "bit exact %d ch", nc);
            printf ("transparent (all amounts 0), %d ch: bit exact after %d samples: %s\n", nc, L, exact ? "yes" : "NO");
        }
    }

    // ---- layouts: finite, levels, CPU ----
    {
        SpeechOpts lo = sv; lo.seconds = 10.0; lo.seed = 11;
        const Sig x = makeSpeech (lo);
        auto p = with ({ { pPitch, 5 }, { pFormant, 18 }, { pBreath, 30 }, { pJitter, 40 }, { pDrift, 40 }, { pIntonation, 120 }, { pTone, 20 } });
        for (int nc : { 1, 2, 6, 8 })
        {
            Multi in;
            for (int c = 0; c < nc; ++c) { Sig s2 = x; for (auto& v : s2) v *= (float) (c == 2 || nc < 6 ? 1.0 : 0.3); if (nc >= 6 && c == 3) for (auto& v : s2) v *= 0.0f; in.push_back (s2); }
            double cpu = 0;
            const Multi y = runLive (p, in, SR, 256, false, &cpu);
            bool fin = true; double pk = 0;
            for (auto& ch : y) { fin = fin && finiteAll (ch); pk = std::max (pk, peakOf (ch)); }
            const double li = integratedLufs (in[nc >= 6 ? 2 : 0].data(), (int) x.size(), SR), lo2 = integratedLufs (y[nc >= 6 ? 2 : 0].data() + (int) (3 * SR), (int) x.size() - (int) (3 * SR), SR);
            const double pct = 100.0 * cpu / (x.size() / SR);
            printf ("layout %d ch: finite %s, peak %.2f dBFS, speech loudness %+.2f dB, CPU %.2f %% of a core\n", nc, fin ? "yes" : "NO", db (pk), lo2 - li, pct);
            CHECK (fin, "finite %d", nc);
            CHECK (db (pk) <= -1.0 + 0.01, "ceiling %d", nc);
            if (nc == 2) CHECK (pct < 20.0, "CPU %.2f %%", pct);
        }
    }

    // ---- characters ----
    {
        const Env e0 = envelopeOf (spv);
        const auto s0 = sylEnv (spv);
        const double l0 = integratedLufs (spv.data(), (int) spv.size(), SR);
        printf ("characters (take 0 = the character): f0 shift, env corr (moved by the formant ratio), syllable-envelope corr, loudness, peak\n");
        for (int c = 0; c < kNumCharacters; ++c)
        {
            FixTarget f[kCharacterFixCount];
            const int nf = characterFix (c, f);
            auto p = defaults();
            for (int i = 0; i < nf; ++i) p[(size_t) f[i].param] = f[i].value;
            const Sig y = take1 (p, spv, 0);
            const Sig y1 = take1 (p, spv, 1);
            const auto& k = kCharacters[c];
            const double ratio = 1.0 + k.formant / 100.0;
            const double ec = envCorr (e0, envelopeOf (y), ratio, 4000.0);
            const double tc = corrVec (s0, sylEnv (y, SR, 1.0 / k.rate));
            const double dl = integratedLufs (y.data(), (int) y.size(), SR) - l0;
            const bool safe = std::abs (k.pitch) <= 4.0 && std::abs (k.formant) <= 10.0;
            printf ("  %-12s %+5.1f st %+5.1f %% %.2fx: env %.3f, syll %.3f, %+.2f dB, peak %.1f dBFS %s\n", k.name, 12 * std::log2 (std::max (1.0, medianF0 (y)) / medianF0 (spv)),
                    k.formant, k.rate, ec, tc, dl, db (peakOf (y)), safe ? "(safe range)" : "");
            CHECK (finiteAll (y) && finiteAll (y1) && ! y.empty(), "%s finite", k.name);
            CHECK (db (peakOf (y)) <= -1.0 + 0.01, "%s ceiling", k.name);
            CHECK (std::abs (dl) <= 1.0, "%s loudness %+.2f", k.name, dl);
            if (safe) CHECK (ec >= 0.85 && tc >= 0.8, "%s intelligibility env %.3f syll %.3f", k.name, ec, tc);
            else CHECK (ec >= 0.6 && tc >= 0.6, "%s intelligibility env %.3f syll %.3f", k.name, ec, tc);
        }
    }

    // ---- presets ----
    {
        const auto& pr = presets();
        int ok = 0;
        for (auto& ps : pr)
        {
            const auto v = sk::presetValues (ps, kParams, kNumParams);
            const Sig y = take1 (v, spv, 2);
            if (finiteAll (y) && ! y.empty() && db (peakOf (y)) <= -1.0 + 0.01) ++ok; else printf ("  preset %s failed\n", ps.name);
        }
        printf ("presets: %d of %d render finite and under the ceiling (take 2)\n", ok, (int) pr.size());
        CHECK (ok == (int) pr.size() && pr.size() >= 20, "presets");
    }

    // ---- verdict ----
    {
        LineReport rep; analyseLine (sp.data(), n, SR, rep);
        auto show = [] (const Verdict& v) { printf ("  %s", v.headline); for (int i = 0; i < v.n; ++i) printf (" | %s%s", v.line[i].text, v.line[i].nFix ? " [fix]" : ""); printf ("\n"); };
        auto applyAll = [] (const Verdict& v, std::vector<float>& p) { for (int i = 0; i < v.n; ++i) for (int j = 0; j < v.line[i].nFix; ++j) p[(size_t) v.line[i].fix[j].param] = v.line[i].fix[j].value; };
        auto p = defaults();
        Verdict v = verdict (&rep, p.data());
        printf ("verdict:\n"); show (v);
        CHECK (v.state == 0, "defaults believable");
        auto q = with ({ { pPitch, 7 }, { pFormant, -12 }, { pSFollow, 80 }, { pVariation, 5 }, { pTakes, 8 } });
        q[(size_t) pFormant] = 26; q[(size_t) pPitch] = 7;
        v = verdict (&rep, q.data()); show (v);
        CHECK (v.state == 1 && v.n >= 3, "issues found");
        applyAll (v, q);
        Verdict v2 = verdict (&rep, q.data()); show (v2);
        CHECK (v2.state != 1, "fixed");
        auto q2 = q; applyAll (v2, q2);
        CHECK (q2 == q, "fix idempotent");
        auto pu = with ({ { pPitch, -4 }, { pFormant, 12 } });
        v = verdict (&rep, pu.data()); show (v);
        bool puppet = false; for (int i = 0; i < v.n; ++i) puppet = puppet || v.line[i].issue == isPuppet;
        CHECK (puppet, "puppet");
        applyAll (v, pu); CHECK (verdict (&rep, pu.data()).state != 1, "puppet fixed");
        auto og = defaults(); { FixTarget f[kCharacterFixCount]; const int nf = characterFix (9, f); for (int i = 0; i < nf; ++i) og[(size_t) f[i].param] = f[i].value; }
        v = verdict (&rep, og.data()); show (v);
        CHECK (v.state != 1, "creature not flagged");
        auto pk = with ({ { pOutput, 9 } });
        v = verdict (&rep, pk.data()); show (v);
        applyAll (v, pk); CHECK (verdict (&rep, pk.data()).state != 1 && v.state == 1, "peaks fixed");
    }

    // ---- Takes mode: playback of the memory slots, ARM INPUT, latency constant ----
    {
        auto d = std::make_unique<Dsp>();
        d->prepare (SR);
        const int L0 = d->getLatencySamples();
        auto p = defaults();
        d->setParams (p.data());
        // the line in slot 0, two takes in slots 1 and 2 (as the editor's loadMemory does)
        std::vector<Take> tk;
        auto p2 = with ({ { pTakes, 2 }, { pVariation, 50 } });
        renderTakes (p2.data(), sp.data(), n, SR, tk);
        auto& A = d->memAudio(); auto& M = d->memMeta();
        const int cap = d->memSlotCap();
        for (int s = 0; s < 3; ++s)
        {
            const Sig& src = s == 0 ? sp : tk[(size_t) s - 1].audio;
            for (size_t i = 0; i < src.size() && (int) i < cap; ++i) A[(size_t) s * cap + i] = src[i];
            M[(size_t) s * 3] = (float) src.size(); M[(size_t) s * 3 + 1] = 0.5f; M[(size_t) s * 3 + 2] = 1.0f;
        }
        d->memorySwapped();
        Dsp::View v; d->fillView (v);
        CHECK (v.hasSource && v.takesInMemory == 2 && std::abs (v.takeSeconds[0] - tk[0].audio.size() / SR) < 1e-3, "view memory");
        d->command (cmdTake0 + 1);
        double x[8] {}, o[8];
        Sig y;
        for (int i = 0; i < (int) tk[1].audio.size() + 4000; ++i) { x[0] = x[1] = 0.3 * std::sin (i * 0.01); d->processMulti (x, 2, o); y.push_back ((float) o[0]); }
        double err = 0; const int lat = d->getLatencySamples() - d->coreLatencySamples();   // playback only passes the limiter
        for (size_t i = 0; i < tk[1].audio.size(); ++i) err = std::max (err, std::abs (y[i + (size_t) lat] - tk[1].audio[i] * 0.70710678));
        d->fillView (v);
        printf ("Takes mode: take 2 plays back (max error %.2g, input muted), finished %s\n", err, d->finished() ? "yes" : "NO");
        CHECK (err < 1e-6 && d->finished(), "playback");
        // ARM INPUT records the next line into slot 0
        d->command (cmdArm);
        for (int i = 0; i < (int) (SR * 0.3); ++i) { x[0] = x[1] = 0.0; d->processMulti (x, 2, o); }
        for (int i = 0; i < n + (int) (SR * 0.6); ++i) { x[0] = x[1] = i < n ? spv[(size_t) (i % spv.size())] : 0.0; d->processMulti (x, 2, o); }
        d->fillView (v);
        printf ("ARM INPUT: %d capture, line %.2f s\n", v.captures, v.sourceSeconds);
        CHECK (v.captures == 1 && v.sourceSeconds > 2.0, "capture");
        // latency stays the same whatever the settings
        bool same = true;
        for (auto q : { with ({ { pMode, 1 }, { pPitch, 5 } }), with ({ { pMode, 1 }, { pJitter, 100 }, { pRate, 0.7f } }), with ({ { pMode, 0 } }) }) { d->setParams (q.data()); same = same && d->getLatencySamples() == L0; }
        CHECK (same && v.latency == L0, "latency constant");
    }

    // ---- other sample rates ----
    for (double r : { 44100.0, 96000.0 })
    {
        SpeechOpts o2 = so; o2.seconds = 2.5;
        const Sig x = makeSpeech (o2, nullptr, r);
        const Sig y = take1 (with ({ { pPitch, 3 }, { pFormant, 10 } }, neutralP()), x, 0, nullptr, r);
        const double f = medianF0 (y, r), want = 120.0 * std::pow (2.0, 3.0 / 12.0);
        printf ("%.0f Hz: +3 st -> %.2f Hz (%+.1f c), finite %s\n", r, f, cents (f, want), finiteAll (y) ? "yes" : "NO");
        CHECK (std::abs (cents (f, want)) < 15.0 && finiteAll (y), "rate %.0f", r);
    }

    // Pitch Steadiness: the pitch marks follow the detector more slowly, so the output pitch flutters less
    {
        SpeechOpts so; so.seconds = 5.0; so.f0 = 130.0; so.f0Spread = 0.05; so.glide = 0.06; so.seed = 11;
        const Sig sp = makeSpeech (so);
        auto flutter = [&] (float steady)
        {
            const Sig y = take1 (with ({ { pPitch, 3 }, { pVariation, 0 }, { pMatch, 0 }, { pSteady, steady } }), sp);
            LineReport r; analyseLine (y.data(), (int) y.size(), SR, r);
            double sq = 0; int n = 0;
            for (size_t i = 3; i + 3 < r.f0.size(); ++i)
            {
                if (r.f0[i] <= 0) continue;
                double a[7]; int k = 0; bool ok = true;
                for (int d = -3; d <= 3; ++d) { if (r.f0[(size_t) ((int) i + d)] <= 0) { ok = false; break; } a[k++] = r.f0[(size_t) ((int) i + d)]; }
                if (! ok) continue;
                std::sort (a, a + 7); const double c = cents (r.f0[i], a[3]); sq += c * c; ++n;
            }
            return std::sqrt (sq / std::max (1, n));
        };
        const double f0s = flutter (0), f50 = flutter (50), f100 = flutter (100);
        printf ("pitch flutter of the output (cents RMS against its own 7-frame median): steadiness 0 %.2f, 50 %.2f, 100 %.2f\n", f0s, f50, f100);
        CHECK (f100 <= f0s + 1.0, "Pitch Steadiness 100 does not hurt a clean voice (within 1 cent of 0)");
        CHECK (finiteAll (take1 (with ({ { pPitch, 3 }, { pSteady, 100 } }), sp)), "Pitch Steadiness 100: finite");
    }
    // Glide and Pitch Tracking: a voice with a quick pitch flutter comes out steadier
    {
        SpeechOpts so; so.seconds = 5.0; so.f0 = 130.0; so.flutterHz = 11.0; so.flutterDepth = 0.05; so.consonants = false; so.seed = 21;
        const Sig sp = makeSpeech (so);
        auto stats = [&] (std::vector<float> p, double* medOut = nullptr)
        {
            const Sig y = take1 (p, sp);
            LineReport r; analyseLine (y.data(), (int) y.size(), SR, r);
            double sq = 0; int n = 0;
            for (size_t i = 3; i + 3 < r.f0.size(); ++i)
            {
                if (r.f0[i] <= 0) continue;
                double a[7]; int k = 0; bool ok = true;
                for (int d = -3; d <= 3; ++d) { if (r.f0[(size_t) ((int) i + d)] <= 0) { ok = false; break; } a[k++] = r.f0[(size_t) ((int) i + d)]; }
                if (! ok) continue;
                std::sort (a, a + 7); const double c = cents (r.f0[i], a[3]); sq += c * c; ++n;
            }
            if (medOut) *medOut = medianF0 (y, SR);
            CHECK (finiteAll (y), "Glide / Pitch Tracking: finite");
            return std::sqrt (sq / std::max (1, n));
        };
        auto base = [&] { return with ({ { pPitch, 3 }, { pVariation, 0 }, { pMatch, 0 }, { pSteady, 0 } }); };
        double m0, m50, m100, mOff;
        const double s0 = stats (base(), &m0), s50 = stats (with ({ { pGlide, 50 } }, base()), &m50), s100 = stats (with ({ { pGlide, 100 } }, base()), &m100), sOff = stats (with ({ { pTrack, 0 } }, base()), &mOff);
        const double want = 130.0 * std::pow (2.0, 3.0 / 12.0);
        printf ("11 Hz flutter of 5 %%: output flutter (cents RMS vs its 7-frame median) Glide 0 %.1f, 50 %.1f, 100 %.1f, Tracking off %.1f; median pitch %.1f / %.1f / %.1f / %.1f Hz (want %.1f)\n", s0, s50, s100, sOff, m0, m50, m100, mOff, want);
        CHECK (s50 < 0.7 * s0 && s100 < s50, "Glide: more glide, less flutter (%.1f > %.1f > %.1f)", s0, s50, s100);
        CHECK (sOff < 0.4 * s0, "Pitch Tracking off: the fast flutter is gone (%.1f against %.1f)", sOff, s0);
        CHECK (std::abs (cents (m50, want)) < 40.0 && std::abs (cents (m100, want)) < 60.0 && std::abs (cents (mOff, want)) < 60.0, "Glide and Tracking off keep the pitch where Pitch put it");
        // Glide 0 with tracking on is the old engine (bit for bit): the zero-parameter take equals itself with the new controls at their defaults
        const Sig a = take1 (base(), sp), b = take1 (with ({ { pGlide, 0 }, { pTrack, 1 }, { pSibilance, 0 }, { pPlosive, 0 } }, base()), sp);
        CHECK (a == b, "Glide 0, tracking on, Sibilance 0, Plosives 0: unchanged");
        // live and takes both accept them
        Multi lv = runLive (with ({ { pPitch, 3 }, { pGlide, 60 }, { pSibilance, -50 }, { pPlosive, -50 } }), Multi { sp });
        bool fin = true; for (float v : lv[0]) if (! std::isfinite (v)) fin = false;
        CHECK (fin, "live with Glide, Sibilance and Plosives: finite");
    }

    // Sibilance and Plosives: the S sounds and the T bursts move, the vowels do not
    {
        SpeechOpts so; so.seconds = 6.0; so.f0 = 120.0; so.seed = 5;
        Truth tru; const Sig sp = makeSpeech (so, &tru);
        auto segDb = [&] (const Sig& y, const std::vector<std::pair<int, int>>& segs, bool longOnes)
        {
            double e = 0; size_t n = 0;
            for (auto& s : segs)
            {
                const bool isS = s.second - s.first > (int) (0.09 * SR);
                if (isS != longOnes) continue;
                // (the synthetic S sounds start and end on top of the vowels next to them, which are voiced grains: measure the middle of an S)
                const int a = isS ? s.first + (s.second - s.first) * 3 / 10 : s.first, b = isS ? s.second - (s.second - s.first) * 3 / 10 : s.second;
                for (int i = a; i < b && i < (int) y.size(); ++i) { e += (double) y[(size_t) i] * y[(size_t) i]; ++n; }
            }
            return 10.0 * std::log10 (e / std::max<size_t> (1, n) + 1e-20);
        };
        auto vowDb = [&] (const Sig& y)
        {
            double e = 0; size_t n = 0;
            for (auto& s : tru.voiced) for (int i = s.first; i < s.second && i < (int) y.size(); ++i) { e += (double) y[(size_t) i] * y[(size_t) i]; ++n; }
            return 10.0 * std::log10 (e / std::max<size_t> (1, n) + 1e-20);
        };
        auto nb = [&] { return with ({ { pVariation, 0 }, { pMatch, 0 }, { pSFollow, 25 } }); };
        const Sig y0 = take1 (nb(), sp);
        const double s0 = segDb (y0, tru.sib, true), t0 = segDb (y0, tru.sib, false), v0 = vowDb (y0);
        auto dd = [&] (std::vector<float> p) { const Sig y = take1 (p, sp); return std::array<double, 3> { segDb (y, tru.sib, true) - s0, segDb (y, tru.sib, false) - t0, vowDb (y) - v0 }; };
        const auto sibDn = dd (with ({ { pSibilance, -100 } }, nb())), sibUp = dd (with ({ { pSibilance, 100 } }, nb())), plDn = dd (with ({ { pPlosive, -100 } }, nb())), plUp = dd (with ({ { pPlosive, 100 } }, nb()));
        printf ("S segments / T segments / vowels, change in dB: Sibilance -100 %+.1f %+.1f %+.1f; +100 %+.1f %+.1f %+.1f; Plosives -100 %+.1f %+.1f %+.1f; +100 %+.1f %+.1f %+.1f\n",
                sibDn[0], sibDn[1], sibDn[2], sibUp[0], sibUp[1], sibUp[2], plDn[0], plDn[1], plDn[2], plUp[0], plUp[1], plUp[2]);
        CHECK (sibDn[0] < -27.0 && sibDn[0] > -32.0, "Sibilance -100: the S sounds come down about 30 dB (%.1f)", sibDn[0]);
        const auto sib50 = dd (with ({ { pSibilance, -50 } }, nb()));
        CHECK (sib50[0] < -13.0 && sib50[0] > -17.0, "Sibilance -50: about 15 dB (%.1f)", sib50[0]);
        CHECK (sibUp[0] > 3.5 && sibUp[0] < 7.5, "Sibilance +100: the S sounds go up about 6 dB (%.1f)", sibUp[0]);
        CHECK (std::abs (sibDn[2]) < 0.3 && std::abs (sibUp[2]) < 0.3 && std::abs (plDn[2]) < 0.3, "Sibilance and Plosives leave the vowels alone (%.2f %.2f %.2f dB)", sibDn[2], sibUp[2], plDn[2]);
        CHECK (std::abs (plDn[0]) < 2.0, "Plosives -100 leaves the S sounds nearly alone (%.1f dB)", plDn[0]);
        CHECK (plDn[1] < -3.0, "Plosives -100: the T bursts come down (%.1f dB)", plDn[1]);
        CHECK (plUp[1] > 1.5, "Plosives +100: the T bursts go up (%.1f dB)", plUp[1]);
        for (float v : { -100.0f, 100.0f }) CHECK (finiteAll (take1 (with ({ { pSibilance, v }, { pPlosive, v }, { pGlide, 100 }, { pTrack, 0 } }, nb()), sp)), "everything at an extreme: finite");
    }
    printf ("\n%d checks, %d failed\n", checks, fails);
    return fails == 0 ? 0 : 1;
}
