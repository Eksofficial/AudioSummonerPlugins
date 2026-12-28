// Aether Voice (1.24.0, Engine Sound = New) offline test. Synthetic: it cannot say how a real singer sounds.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Aether/Source plugins/alternative/Aether/tests/t_voice.cpp
#include "AetherDsp.h"
#include <chrono>
#include <cstdio>
#include <memory>
#include <random>
using namespace aet; using V = std::vector<float>;
static const double PI = 3.14159265358979; static int fails = 0;
static void check (bool ok, const char* w, double v = 0) { std::printf ("%s %s (%.4g)\n", ok ? "ok  " : "FAIL", w, v); if (! ok) ++fails; }
struct Set { int id; float v; };
static std::array<float, kNumParams> table (std::vector<Set> s) { std::array<float, kNumParams> p; for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def; for (auto& q : s) p[(size_t) q.id] = q.v; return p; }
static double cpu = 0;
static V run (std::vector<Set> s, const V& x, double sr, V* right = nullptr, float side = 0.5f)
{
    auto d = std::make_unique<Dsp>(); d->prepare (sr); d->setParams (table (s).data()); d->reset(); const size_t L = (size_t) d->getLatencySamples(); V y (x.size()); if (right) right->resize (x.size());
    const auto t0 = std::chrono::steady_clock::now();
    for (size_t i = 0; i < x.size() + L; ++i) { double o[8]; const double v = i < x.size() ? x[i] : 0; d->process (v, right ? side * v : v, o); if (i >= L) { y[i - L] = (float) o[0]; if (right) (*right)[i - L] = (float) o[1]; } }
    cpu = 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / ((double) x.size() / sr); return y;
}
static double throat (double f) { return 0.05 + std::exp (-std::pow ((f - 700) / 160, 2)) + 0.6 * std::exp (-std::pow ((f - 1200) / 220, 2)) + 0.4 * std::exp (-std::pow ((f - 2600) / 320, 2)); }
// a voice: harmonics through the throat, first = the level of the first harmonic against its own
static V voice (double sr, double f0, double secs, double first = 1.0, double noise = 1e-4, double vib = 0)
{
    std::mt19937 g (2); std::normal_distribution<double> Z (0, 1); V x ((size_t) (sr * secs)); double ph = 0;
    for (size_t i = 0; i < x.size(); ++i) { const double t = i / sr, f = f0 * (1 + vib * std::sin (2 * PI * 5 * t)); ph += f / sr; double s = 0; for (int k = 1; k * f < 7500; ++k) s += (k == 1 ? first : 1.0) * throat (k * f) / k * std::cos (2 * PI * k * ph); x[i] = (float) (0.25 * std::min (1.0, t / 0.02) * s + noise * Z (g)); }
    return x;
}
static double level (const V& x, double sr, double f, double a, double b) { double re = 0, im = 0, ws = 0; for (size_t i = (size_t) (a * sr); i < (size_t) (b * sr); ++i) { const double u = (i / sr - a) / (b - a), w = 0.5 - 0.5 * std::cos (2 * PI * u); re += w * x[i] * std::cos (2 * PI * f * i / sr); im += w * x[i] * std::sin (2 * PI * f * i / sr); ws += w; } return 20 * std::log10 (2 * std::sqrt (re * re + im * im) / ws + 1e-9); }
static double rms (const V& x, double sr, double a, double b) { double s = 0; size_t n = 0; for (size_t i = (size_t) (a * sr); i < (size_t) (b * sr); ++i) { s += (double) x[i] * x[i]; ++n; } return 10 * std::log10 (s / n + 1e-14); }
// harmonics of f0 against everything else, in the whole band
static double pure (const V& y, double sr, double f0) { double h = 0; for (int k = 1; k * f0 < 7000; ++k) h += 0.5 * std::pow (10, level (y, sr, k * f0, 0.6, 1.6) / 10); const double all = std::pow (10, rms (y, sr, 0.6, 1.6) / 10); return 10 * std::log10 (h / std::max (1e-12, std::fabs (all - h))); }
int main()
{
    const double sr = 48000, R = std::pow (2, 4 / 12.0);
    {   // the pitch moves, the throat stays: harmonic levels against the same voice really at the new pitch
        for (double f0 : { 110.0, 200.0, 330.0 }) for (float st : { -7.0f, 4.0f, 12.0f })
        {
            const double f1 = f0 * std::pow (2, st / 12); const V x = voice (sr, f0, 1.8), t = voice (sr, f1, 1.8), y = run ({ { pMode, 1 }, { pPitch, st } }, x, sr); double m = 0, s = 0; int n = 0; std::vector<double> e;
            for (int k = 1; k * f1 < 3500; ++k) { const double lt = level (t, sr, k * f1, 0.6, 1.6); if (lt < -60) continue; e.push_back (level (y, sr, k * f1, 0.6, 1.6) - lt); m += e.back(); ++n; }
            m /= n; for (double v : e) s += (v - m) * (v - m); s = std::sqrt (s / n); char w[90]; std::snprintf (w, 90, "%.0f Hz by %+.0f st: harmonics against the true ones, dB off", f0, st); check (s < 6.5 && std::fabs (m) < 5.0, w, s);
        }
    }
    {   // the pulse's phase never hangs on the first harmonic
        for (double first : { 1.0, 0.1, 0.0 }) { const V x = voice (sr, 200, 1.8, first, 0.0008); const double p = pure (run ({ { pMode, 1 }, { pPitch, 4 } }, x, sr), sr, 200 * R); char w[90]; std::snprintf (w, 90, "first harmonic at %.1f: harmonics over the rest, dB", first); check (p > 18, w, p); }
        const V x = voice (sr, 110, 1.8, 0.1, 0.0005, 0.01); check (std::fabs (rms (run ({ { pMode, 1 }, { pPitch, 4 } }, x, sr), sr, .6, 1.6) - rms (x, sr, .6, 1.6)) < 4, "thin low voice with vibrato keeps its level, dB", rms (run ({ { pMode, 1 }, { pPitch, 4 } }, x, sr), sr, .6, 1.6) - rms (x, sr, .6, 1.6));
    }
    {   // settings that do not apply change nothing; Low Detail does not double the voice
        const V x = voice (sr, 200, 1.2); const V a = run ({ { pMode, 1 }, { pPitch, 5 } }, x, sr);
        for (int id : { (int) pLock, (int) pLowDetail, (int) pFTrack }) { const V b = run ({ { pMode, 1 }, { pPitch, 5 }, { id, 1 } }, x, sr); double m = 0; for (size_t i = 0; i < a.size(); ++i) m = std::max (m, (double) std::fabs (a[i] - b[i])); check (m == 0, kParams[id].name, m); }
        const V b = run ({ { pMode, 1 }, { pPitch, 5 }, { pBody, 100 } }, x, sr); double m = 0; for (size_t i = 0; i < a.size(); ++i) m = std::max (m, (double) std::fabs (a[i] - b[i])); check (m == 0, "Body", m);
    }
    {   // Keep Formants holds a high voice's level (1.23 lost up to 17 dB)
        const V x = voice (sr, 440, 1.5); const double n = rms (run ({ { pPitch, 3 }, { pLock, 1 } }, x, sr), sr, .5, 1.4) - rms (x, sr, .5, 1.4); check (n > -5, "Spectral, Keep Formants, 440 Hz at +3 st: level, dB", n);
    }
    {   // S beside a vowel stays, a hi-hat over a chord does not hold the chord back
        V x = voice (sr, 200, 1.8); std::mt19937 g (4); std::normal_distribution<float> Z (0, 1); float p = 0; for (size_t i = (size_t) (1.0 * sr); i < (size_t) (1.15 * sr); ++i) { const float z = Z (g); x[i] = 0.06f * (z - p); p = z; }
        const V y = run ({ { pMode, 1 }, { pPitch, 7 } }, x, sr); double d = 0, e = 0; const size_t a = (size_t) (1.05 * sr), b = (size_t) (1.10 * sr); for (size_t i = a; i < b; ++i) { d += std::pow (y[i] - x[i], 2); e += x[i] * x[i]; } check (d < 0.35 * e, "the S stays (what is left when it is taken away)", d / e);
        V c ((size_t) (1.8 * sr)); for (size_t i = 0; i < c.size(); ++i) { double s = 0; for (double f : { 110.0, 138.59, 164.81 }) for (int k = 1; k < 9; ++k) s += std::sin (2 * PI * k * f * i / sr) / k; const double t = std::fmod (i / sr, 0.2); const float z = Z (g); c[i] = (float) (0.06 * s + 0.2 * (z - p) * std::exp (-40 * t)); p = z; }
        const V q = run ({ { pMode, 1 }, { pPitch, 5 } }, c, sr); const double up = level (q, sr, 110 * std::pow (2, 5 / 12.0), .5, 1.7), old = level (q, sr, 110, .5, 1.7); const V sp = run ({ { pPitch, 5 }, { pLock, 1 } }, c, sr); const double ref = level (sp, sr, 110 * std::pow (2, 5 / 12.0), .5, 1.7) - level (sp, sr, 110, .5, 1.7);
        std::printf ("     chord with hi-hats, new note over the old one: Voice %.1f dB, Spectral with Keep Formants %.1f dB\n", up - old, ref); check (up - old > ref - 6, "chord with hi-hats: about as Spectral does it, dB", up - old - ref);
    }
    {   // stereo: a scaled right channel stays scaled, linked or not; opposite channels keep their level
        const V x = voice (sr, 200, 1.2); for (float ln : { 1.0f, 0.0f }) for (float sd : { 0.5f, -1.0f }) { V r; const V y = run ({ { pMode, 1 }, { pPitch, 4 }, { pLink, ln } }, x, sr, &r, sd); double m = 0; for (size_t i = 0; i < y.size(); ++i) m = std::max (m, (double) std::fabs (r[i] - sd * y[i])); check (m < 0.03 && rms (y, sr, .4, 1.1) > rms (x, sr, .4, 1.1) - 4, "right channel keeps its place", m); }
    }
    for (double s2 : { 44100.0, 48000.0, 96000.0, 192000.0 }) for (float q : { 0.0f, 1.0f, 2.0f })
    {
        const V x = voice (s2, 220, 1.4); const V n = run ({ { pMode, 1 }, { pQuality, q } }, x, s2), y = run ({ { pMode, 1 }, { pPitch, 4 }, { pQuality, q } }, x, s2); double m = 0; for (size_t i = 0; i < x.size(); ++i) m = std::max (m, (double) std::fabs (n[i] - x[i]));
        const double up = level (y, s2, 220 * R * 3, .5, 1.3), old = level (y, s2, 660, .5, 1.3); char w[90]; std::snprintf (w, 90, "%.0f Hz, %s: 0 st is the input, cpu %.0f %%; new pitch over the old, dB", s2, kQualityNames[(int) q], cpu); check (m == 0 && up - old > 15, w, up - old);
    }
    {   // everything changing while it runs
        std::mt19937 g (5); std::uniform_real_distribution<float> U (0, 1); double pk = 0; bool fin = true; auto d = std::make_unique<Dsp>(); d->prepare (sr); auto p = table ({ { pMode, 1 } }); double ph = 0, f = 150;
        for (int k = 0; k < 48000 * 40; ++k) { if (k % 3001 == 0) { const int j = (int) (U (g) * kNumParams) % kNumParams; const auto& q = kParams[j]; p[(size_t) j] = q.lo + U (g) * (q.hi - q.lo); if (q.kind) p[(size_t) j] = std::round (p[(size_t) j]); if (U (g) < .8f) p[pMode] = 1; p[pOutput] = 0; d->setParams (p.data()); f = 60 + 700 * U (g); } ph += f / sr; double v = 0; for (int h = 1; h < 12; ++h) v += .15 * std::sin (2 * PI * h * ph) / h; if ((k / 9000) % 4 == 3) v = .5 * U (g) - .25; if ((k / 9000) % 7 == 6) v = 0; double o[8]; d->process (v, .7 * v, o); fin = fin && std::isfinite (o[0]); pk = std::max (pk, std::fabs (o[0])); }
        check (fin && pk <= 1.0, "random settings for 40 s: finite, peak", pk);
    }
    std::printf (fails ? "%d FAILED\n" : "all passed\n", fails); return fails != 0;
}
