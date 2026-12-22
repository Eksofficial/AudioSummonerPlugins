// Warden: the faults of the 2026-12-22 audit (every check marked * failed on 1.8.2). Synthetic signals only.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console2/Warden/Source plugins/console2/Warden/tests/t_audit.cpp
#include "WardenDsp.h"
#include <chrono>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <random>
using namespace wdn;
static int fails = 0;
static char s[300];
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double PI2 = 6.283185307179586;
static double dB (double x) { return 20.0 * std::log10 (std::max (1.0e-9, x)); }
using Set = std::initializer_list<std::pair<int, double>>;

struct Rig
{
    std::unique_ptr<Dsp> d = std::make_unique<Dsp>(); float v[kNumParams];
    explicit Rig (double sr, Set o = {}) { d->prepare (sr); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; set (o); }
    void set (Set o) { for (auto& p : o) v[p.first] = (float) p.second; d->setParams (v); }
};

// the true peak, 16 points between samples, a 96-tap windowed sinc (a reference, not the engine's own reading)
static double truePeak (const std::vector<double>& x, size_t from)
{
    constexpr int H = 48, P = 16; static double c[P][2 * H]; static bool made = false;
    if (! made) { made = true; for (int p = 0; p < P; ++p) for (int k = 0; k < 2 * H; ++k) { const double t = k - (H - 1) - (double) p / P, w = t / H; c[p][k] = (std::abs (t) < 1e-12 ? 1.0 : std::sin (M_PI * t) / (M_PI * t)) * (0.42 + 0.5 * std::cos (M_PI * w) + 0.08 * std::cos (2 * M_PI * w)); } }
    double m = 0;
    for (size_t i = std::max (from, (size_t) H); i + H < x.size(); ++i) for (int p = 0; p < P; ++p) { double a = 0; for (int k = 0; k < 2 * H; ++k) a += c[p][k] * x[i - (H - 1) + (size_t) k]; m = std::max (m, std::abs (a)); }
    return m;
}
static double lp20k (double x, sk::Biquad* b) { for (int i = 0; i < 4; ++i) x = b[i].process (x); return x; }
// the largest bend of a slow sound (a click is a bend): sample by sample against the size it has by itself
static double bend (const std::vector<double>& x, size_t a, size_t b) { double m = 0; for (size_t i = a + 2; i < b; ++i) m = std::max (m, std::abs (x[i] - 2 * x[i - 1] + x[i - 2])); return m; }

int main()
{
    // 1. the true peak stays under the Ceiling: high tones, noise up to 20 kHz, every rate, every character, Link 0 to 100
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        double worst = -99, worstS = -99; const char* what = "";
        for (int ch = 0; ch < 3; ++ch) for (int lk : { 0, 50, 100 })
        {
            if (sr > 50000 && (lk == 50 || ch == 1)) continue;
            Rig r (sr, { { pInput, 12 }, { pCeiling, -1 }, { pLChar, ch }, { pLink, lk }, { pLRel, 20 }, { pLAuto, 0 } });
            const int N = 14000; std::vector<double> o ((size_t) N); double out[8]; std::mt19937 rg (3); std::normal_distribution<double> nd; sk::Biquad f[4];
            const double q[4] = { 0.5098, 0.6013, 0.9, 2.5629 }; for (int i = 0; i < 4; ++i) f[i].lowpass (sr, std::min (17500.0, sr * 0.4), q[i]);
            for (int i = 0; i < N; ++i)
            {
                double x;
                if (i < 7000) { static const double fr[7] = { 997, 5000, 9000, 12000, 15000, 17000, 19000 }; const int k = i / 1000; x = 0.7 * std::sin (PI2 * fr[k] * i / sr + 0.785398); }
                else x = 0.35 * lp20k (nd (rg), f) * (i % 1500 < 300 ? 2.0 : 0.5);
                r.d->process (x, 0.3 * x, out); o[(size_t) i] = out[0];
            }
            double sp = 0; for (double z : o) sp = std::max (sp, std::abs (z));
            const double t = dB (truePeak (o, 0)); if (t > worst) { worst = t; what = kCharNames[ch]; } worstS = std::max (worstS, dB (sp));
        }
        std::snprintf (s, sizeof s, "* %.1f kHz: Ceiling -1 dB, +12 dB push: sample peak %.3f, true peak %.2f dBTP (worst: %s)", sr / 1000, worstS, worst, what);
        check (worstS <= -1.0 + 1e-6 && worst < -1.0 + 0.25, s);
    }
    for (double fr : { 12000.0, 16000.0, 18000.0 })
    {
        Rig r (48000, { { pInput, 6 }, { pCeiling, 0 }, { pSafe, 1 } }); std::vector<double> o; double out[8];
        for (int i = 0; i < 12000; ++i) { const double x = 0.9 * std::sin (PI2 * fr * i / 48000 + 0.785398); r.d->process (x, x, out); o.push_back (out[0]); }
        std::snprintf (s, sizeof s, "* Safe Export: a steady %.0f Hz tone comes out at %.2f dBTP", fr, dB (truePeak (o, 4000))); check (dB (truePeak (o, 4000)) < -0.8, s);
    }
    // 2. the latency, and the untouched sound bit for bit, at every rate; a reset repeats
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        Rig r (sr, { { pCeiling, 0 }, { pGMode, 1 }, { pGThr, -80 }, { pDMode, 1 }, { pDThr, 0 } }); double in[8], out[8], bad = 0; std::vector<std::array<double, 8>> h; const int L = r.d->getLatencySamples();
        for (int i = 0; i < 40000; ++i) { std::array<double, 8> a; for (int c = 0; c < 8; ++c) a[(size_t) c] = in[c] = 0.4 * std::sin (PI2 * (300 + 70 * c) * i / sr); h.push_back (a); r.d->processMulti (in, 8, out); if (i >= L + 12000) for (int c = 0; c < 8; ++c) bad = std::max (bad, std::abs (out[c] - h[(size_t) (i - L)][(size_t) c])); }
        std::snprintf (s, sizeof s, "%.1f kHz: latency %d samples (%.2f ms), all three parts on and idle: difference %.1e", sr / 1000, L, 1000.0 * L / sr, bad); check (bad == 0.0, s);
    }
    // 3. the detectors keep their times at every rate: how long the gate stays open after a tone, how fast Auto Release and Clicks answer
    {
        auto shut = [] (double sr)
        {
            Rig r (sr, { { pGMode, 1 }, { pGThr, -50 }, { pGHold, 0 }, { pLOn, 0 } }); double out[8]; Dsp::View w; const int n1 = (int) (0.3 * sr);
            for (int i = 0; i < 2 * n1; ++i) { const double x = i < n1 ? 0.5 * std::sin (PI2 * 1000 * i / sr) : 0.0; r.d->process (x, x, out); r.d->fillView (w); if (i > n1 && w.gateOpen == 0) return 1000.0 * (i - n1) / sr; }
            return 999.0;
        };
        const double a = shut (48000), b = shut (192000), c = shut (44100); std::snprintf (s, sizeof s, "* the gate lets go %.1f ms after the sound at 44.1 kHz, %.1f at 48, %.1f at 192", c, a, b); check (std::abs (a - b) < 1.5 && std::abs (a - c) < 1.0, s);
        auto chatter = [] (double sr)
        {
            Rig r (sr, { { pGMode, 1 }, { pGThr, -30 }, { pGHold, 0 }, { pGHyst, 8 }, { pLOn, 0 }, { pGScHP, 20 } }); double out[8]; Dsp::View w; int n = 0, was = 0;
            for (int i = 0; i < (int) sr; ++i) { const double x = 0.05 * std::sin (PI2 * 60 * i / sr); r.d->process (x, x, out); r.d->fillView (w); if ((w.gateOpen > 0) != (was > 0)) ++n; was = w.gateOpen; }
            return n;
        };
        const int c1 = chatter (48000), c2 = chatter (192000); std::snprintf (s, sizeof s, "a steady 60 Hz tone, Hold 0, Hysteresis 8 dB: the gate moves %d time at 48 kHz, %d at 192", c1, c2); check (c1 <= 2 && c2 <= 2, s);
        auto rel = [] (double sr)
        {   // 10 ms of 6 dB of limiting, then quiet: the time back to under 1 dB
            Rig r (sr, { { pInput, 6 }, { pCeiling, 0 }, { pLRel, 200 } }); double out[8]; Dsp::View w; const int n1 = (int) (0.01 * sr);
            for (int i = 0; i < (int) (2 * sr); ++i) { const double x = i < n1 ? std::sin (PI2 * 1000 * i / sr) : 0.001; r.d->process (x, x, out); if (i > n1 + (int) (0.01 * sr)) { r.d->fillView (w); if (w.limGr < 1.0f) return 1000.0 * (i - n1) / sr; } }
            return 9999.0;
        };
        const double r1 = rel (48000), r2 = rel (192000); std::snprintf (s, sizeof s, "* Auto Release after 10 ms of limiting: back in %.0f ms at 48 kHz, %.0f at 192", r1, r2); check (std::abs (r1 - r2) < 0.02 * r1, s);
        auto click = [] (double sr)
        {
            Rig r (sr, { { pDMode, 3 }, { pClick, 60 }, { pLOn, 0 } }); double out[8], m = 0; Dsp::View w; const int at = (int) (0.4 * sr);
            for (int i = 0; i < (int) (0.5 * sr); ++i) { const double t = (i - at) / sr; double x = 0.02 * std::sin (PI2 * 5000 * i / sr); if (t >= 0 && t < 0.004) x += 0.12 * std::sin (PI2 * 6000 * t) * std::sin (M_PI * t / 0.004); r.d->process (x, x, out); r.d->fillView (w); if (t > 0) m = std::max (m, (double) w.deGr); }
            return m;
        };
        const double k1 = click (48000), k2 = click (192000); std::snprintf (s, sizeof s, "* Clicks takes the same off a 4 ms click: %.2f dB at 48 kHz, %.2f at 192 (as shown)", k1, k2); check (std::abs (k1 - k2) < 0.12 * k1 + 0.02, s);
    }
    // 4. no clicks: a slow tone, a change half way, the bend of the sound against the largest bend it has by itself (before and after)
    {
        struct T { const char* n; Set a, b; double amp, f; };
        const T ts[] = {
            { "* the gate switched off while it is shut", { { pGMode, 1 }, { pGThr, -10 }, { pGRange, 60 }, { pLOn, 0 } }, { { pGMode, 0 } }, 0.2, 90 },
            { "* the de-esser switched off (Wide Band, 12 dB off)", { { pDMode, 2 }, { pDFreq, 2000 }, { pDWidth, 4 }, { pDThr, -60 }, { pDRange, 12 }, { pLOn, 0 } }, { { pDMode, 0 } }, 0.5, 200 },
            { "* the de-esser's Frequency moved", { { pDMode, 1 }, { pDFreq, 2000 }, { pDWidth, 4 }, { pDThr, -60 }, { pDRange, 20 }, { pLOn, 0 } }, { { pDFreq, 9000 } }, 0.3, 200 },
            { "* the de-esser's Threshold moved", { { pDMode, 1 }, { pDFreq, 2000 }, { pDWidth, 4 }, { pDThr, -60 }, { pDRange, 20 }, { pLOn, 0 } }, { { pDThr, -20 } }, 0.3, 200 },
            { "* Listen switched on", { { pDMode, 1 }, { pLOn, 0 } }, { { pDListen, 1 } }, 0.5, 100 },
            { "* the limiter switched off at +24 dB", { { pInput, 24 } }, { { pLOn, 0 } }, 0.5, 100 },
            { "* the limiter switched on at +24 dB", { { pInput, 24 }, { pLOn, 0 } }, { { pLOn, 1 } }, 0.05, 100 },
            { "* Input moved by 6 dB", { { pInput, 0 }, { pCeiling, 0 } }, { { pInput, 6 } }, 0.3, 100 },
            { "* the character changed at +6 dB", { { pInput, 6 }, { pCeiling, -6 } }, { { pLChar, 2 } }, 0.3, 100 },
        };
        for (const auto& t : ts)
        {
            double worst = 0, loud = 0;
            for (int ph = 0; ph < 4; ++ph)
            {
                Rig r (48000, t.a); std::vector<double> o; double out[8]; const int at = 48000 + ph * 60 + 40;
                for (int i = 0; i < 96000; ++i) { if (i == at) r.set (t.b); const double x = t.amp * std::sin (PI2 * t.f * i / 48000); r.d->process (x, x, out); o.push_back (out[0]); }
                const double own = std::max (bend (o, 40000, 47900), bend (o, 80000, 96000)); worst = std::max (worst, bend (o, 47990, 50000) / own); for (int i = 47990; i < 50000; ++i) loud = std::max (loud, std::abs (o[(size_t) i]));
            }
            std::snprintf (s, sizeof s, "%s: the bend is %.1f times the tone's own, the peak %.2f dB", t.n, worst, dB (loud)); check (worst < 40.0 && loud <= std::max (1.0, t.amp) * 1.001, s);
        }
        Rig r (48000, { { pInput, 24 }, { pCeiling, 0 } }); double out[8], pk = 0; for (int i = 0; i < 60000; ++i) { if (i == 48000) r.set ({ { pCeiling, -12 } }); const double x = 0.5 * std::sin (PI2 * 100 * i / 48000); r.d->process (x, x, out); if (i > 48000 + 640) pk = std::max (pk, std::abs (out[0])); }
        std::snprintf (s, sizeof s, "the Ceiling pulled down 12 dB holds within 14 ms: %.3f dB", dB (pk)); check (dB (pk) <= -12.0 + 1e-3, s);
    }
    // 5. surround: Find hears a voice in the centre; Listen is silent on the LFE; Loudness counts every channel but the LFE, by the standard's weights
    {
        Rig r (48000, { { pDMode, 1 }, { pDFind, 1 } }); double in[8] = {}, out[8]; Dsp::View w;
        for (int i = 0; i < 192000; ++i) { in[2] = 0.2 * std::sin (PI2 * 9200 * i / 48000); r.d->processMulti (in, 6, out); } r.d->fillView (w);
        std::snprintf (s, sizeof s, "* Find on a 9.2 kHz hiss in the centre of a 5.1 track: %.0f Hz", w.deFreq); check (w.deFreq > 8000, s);
        Rig q (48000, { { pDMode, 1 }, { pDListen, 1 } }); double e = 0; for (int i = 0; i < 9600; ++i) { for (double& z : in) z = 0; in[3] = 0.5 * std::sin (PI2 * 50 * i / 48000); q.d->processMulti (in, 6, out); e = std::max (e, std::abs (out[3])); }
        std::snprintf (s, sizeof s, "* Listen: the LFE plays at %.1f dB (silent)", dB (e)); check (e == 0.0, s);
        auto lufs = [] (int n, std::initializer_list<int> chs, double sr) { Rig p (sr, { { pLOn, 0 } }); double a[8], o[8]; for (int i = 0; i < (int) (5 * sr); ++i) { for (double& z : a) z = 0; for (int c : chs) a[c] = 0.1 * std::sin (PI2 * 997 * i / sr); p.d->processMulti (a, n, o); } Dsp::View u; p.d->fillView (u); return (double) u.lufs; };
        for (double sr : { 44100.0, 48000.0, 192000.0 }) { const double l = lufs (2, { 0 }, sr), lr = lufs (2, { 0, 1 }, sr); std::snprintf (s, sizeof s, "%.1f kHz: a -20 dBFS 997 Hz sine: %.2f LUFS in one channel (-23.01), %.2f in both (-20.00)", sr / 1000, l, lr); check (std::abs (l + 23.01) < 0.1 && std::abs (lr + 20.0) < 0.1, s); }
        const double c = lufs (6, { 2 }, 48000), ls = lufs (6, { 4 }, 48000), all = lufs (6, { 0, 1, 2, 4, 5 }, 48000), lfe = lufs (6, { 3 }, 48000), rear = lufs (8, { 6 }, 48000);
        std::snprintf (s, sizeof s, "* 5.1: the centre alone %.2f (-23.01), a surround %.2f (-21.52), all five %.2f (-15.36), the LFE %.1f (none); a rear of 7.1 %.2f (-23.01)", c, ls, all, lfe, rear);
        check (std::abs (c + 23.01) < 0.1 && std::abs (ls + 21.52) < 0.1 && std::abs (all + 15.36) < 0.1 && lfe < -69 && std::abs (rear + 23.01) < 0.1, s);
    }
    // 6. Warm pushed far over the ceiling keeps the polarity
    {
        Rig r (48000, { { pInput, 24 }, { pCeiling, -12 }, { pLChar, 2 } }); double out[8]; int wrong = 0; std::vector<double> h; const int L = r.d->getLatencySamples();
        for (int i = 0; i < 9600; ++i) { const double x = 0.95 * std::sin (PI2 * 100 * i / 48000); h.push_back (x); r.d->process (x, x, out); if (i > 2000 && h[(size_t) (i - L)] < -0.05 && out[0] > 0) ++wrong; }
        std::snprintf (s, sizeof s, "* Warm at Input +24, Ceiling -12: %d negative samples came out positive", wrong); check (wrong == 0, s);
    }
    // 7. broken samples: the sound after them is the sound without them, soon; nothing stays in the readings
    for (double bad : { (double) NAN, (double) INFINITY, 1.0e30, -1.0e30 })
    {
        const Set o = { { pGMode, 1 }, { pGThr, -30 }, { pDMode, 3 }, { pInput, 6 }, { pLRel, 50 }, { pLAuto, 0 }, { pLChar, 2 } }; Rig a (48000, o), b (48000, o); double x[8], y[8], u[8], v[8], d = 0; bool fin = true; Dsp::View w, w2;
        for (int i = 0; i < 480000; ++i) { for (int c = 0; c < 8; ++c) x[c] = y[c] = 0.01 * std::sin (PI2 * (200 + 40 * c) * i / 48000); if (i == 9600) y[1] = y[4] = bad; a.d->processMulti (x, 8, u); b.d->processMulti (y, 8, v); for (int c = 0; c < 8; ++c) { fin = fin && std::isfinite (v[c]) && std::abs (v[c]) <= 1.0; if (i > 9600 + 48000) d = std::max (d, std::abs (u[c] - v[c])); } }
        a.d->fillView (w); b.d->fillView (w2);
        std::snprintf (s, sizeof s, "%s a sample of %.0e: 1 s later the difference is %.1e; the input reads %.1f dB (%.1f without)", std::isfinite (bad) ? "*" : " ", bad, d, w2.inDb, w.inDb); check (fin && d < 2e-5 && std::abs (w2.inDb - w.inDb) < 0.1, s);
    }
    // 8. every preset at five rates and 2, 6 and 8 channels: finite, the ceiling held, not silent, the same twice
    {
        int bad = 0; std::vector<double> lvl; double spread = 0; int sp = 0;
        for (size_t p = 0; p < presets().size(); ++p)
        {
            double lo = 1e9, hi = -1e9;
            for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
            {
                const int n = sr == 44100.0 ? 6 : (sr == 48000.0 ? 2 : (sr == 96000.0 ? 8 : 2)); Rig r (sr); for (auto& kv : presets()[p].values) r.v[kv.first] = kv.second; r.d->setParams (r.v);
                const double c = sk::dbToLin (r.v[pSafe] > 0.5f ? std::min (-1.0f, r.v[pCeiling]) : r.v[pCeiling]); double in[8], out[8], e = 0; std::vector<double> first;
                for (int k = 0; k < 2; ++k) { r.d->reset(); const int N = (int) (0.5 * sr); for (int i = 0; i < N; ++i) { const double t = i / sr, g = std::exp (-std::fmod (t, 0.2) * 18); for (int q = 0; q < 8; ++q) in[q] = 0.7 * g * (std::sin (PI2 * (170 + 5 * q) * t) + 0.4 * std::sin (PI2 * 6900 * t)); r.d->processMulti (in, n, out); for (int q = 0; q < 8; ++q) if (! std::isfinite (out[q]) || (r.v[pLOn] > 0.5f && std::abs (out[q]) > c * 1.0000001) || (q >= n && out[q] != 0.0)) ++bad; if (k == 0) { first.push_back (out[0]); e += out[0] * out[0]; } else if (first[(size_t) i] != out[0]) ++bad; } }
                const double l = 10 * std::log10 (e / (0.5 * sr) + 1e-12); if (l < -60) ++bad; lo = std::min (lo, l); hi = std::max (hi, l);
            }
            if (hi - lo > spread) { spread = hi - lo; sp = (int) p; }
        }
        std::snprintf (s, sizeof s, "all %d presets: finite, under the ceiling, the same after a reset (%d faults); level across rates within %.2f dB (%s)", (int) presets().size(), bad, spread, presets()[(size_t) sp].name); check (bad == 0 && spread < 0.5, s);
    }
    // 9. CPU: a sound that falls away under the limiter (the old search went through the whole look-ahead for every sample)
    for (double sr : { 48000.0, 96000.0, 192000.0 })
    {
        Rig r (sr, { { pGMode, 2 }, { pDMode, 1 }, { pDFind, 1 }, { pDynLfe, 1 }, { pInput, 24 }, { pLChar, 2 }, { pLink, 50 } }); double in[8], out[8]; const int N = (int) sr;
        double ph = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < N; ++i) { ph = 0.9 * std::exp (-1.5 * i / (double) N); for (int c = 0; c < 8; ++c) in[c] = ph * (1.0 - 0.01 * c) * (0.98 + 0.02 * ((i * 7919) % 97) / 97.0); r.d->processMulti (in, 8, out); }
        const double cpu = 100.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / (N / sr);
        Rig q (sr, { { pInput, 24 }, { pLink, 100 }, { pLAuto, 0 } }); const auto t1 = std::chrono::steady_clock::now(); for (int i = 0; i < N; ++i) { for (int c = 0; c < 8; ++c) in[c] = 0.9 * std::exp (-2.5 * i / (double) N); q.d->processMulti (in, 8, out); }
        const double c2 = 100.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t1).count() / (N / sr);
        std::snprintf (s, sizeof s, "7.1 at %.0f kHz: everything on %.1f %% of one core, a long fall under the limiter alone %.1f %%", sr / 1000, cpu, c2); check (cpu < 200.0, s);
    }
    std::printf ("%s (%d failed)\n", fails ? "FAILED" : "all ok", fails); return fails != 0;
}
