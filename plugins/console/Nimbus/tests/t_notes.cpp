// Nimbus 1.26.0: Notes (one control for scales and chords), Rhythm in every mode, Follow's Auto Range, and what an old session turns into.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Nimbus/Source plugins/console/Nimbus/tests/t_notes.cpp   (./a.out [part 0..3], or all)
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <vector>
#define private public
#include "NimbusDsp.h"
#undef private
using namespace nmb;
static int fails = 0;
static void check (bool ok, const char* fmt, double a = 0, double b = 0, double c = 0, double d = 0) { std::printf (ok ? "ok   " : "FAIL "); std::printf (fmt, a, b, c, d); std::printf ("\n"); if (! ok) ++fails; }
using Set = std::function<void (float*, double)>;
static double line (double t)                                                       // a sung line in A minor: a new note every half second
{
    static const int n[8] = { 57, 60, 64, 62, 65, 64, 59, 60 }; const int k = (int) (t * 2.0) % 8; const double u = std::fmod (t, 0.5), f = 440.0 * std::pow (2.0, (n[k] - 69) / 12.0);
    double y = 0; for (int h = 1; h < 6; ++h) y += std::sin (6.283185307179586 * f * h * t) / (h * std::sqrt ((double) h)); return 0.2 * y * std::min (1.0, std::min (u, 0.5 - u) / 0.02);
}
struct Run { std::vector<double> l; double peak = 0, step = 0, rms = 0; bool nan = false; };
static Run go (double sr, int ch, double sec, const Set& set, const std::function<double (double)>& src = line, bool playing = true, double tail = 0)
{
    Dsp d; d.prepare (sr); float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
    Run r; double x[8] = {}, y[8], p[8] = {}; const int N = (int) ((sec + tail) * sr);
    for (int n = 0; n < N; ++n)
    {
        const double t = n / sr; if (n % 256 == 0) { set (v, t); d.setParams (v); d.setTransport (120.0, t * 2.0, playing); }
        const double s = t < sec ? src (t) : 0.0; for (int c = 0; c < ch; ++c) x[c] = c == 3 ? 0.0 : s;
        d.processMulti (x, ch, y);
        for (int c = 0; c < ch; ++c) { r.nan |= ! std::isfinite (y[c]); r.peak = std::max (r.peak, std::abs (y[c])); r.step = std::max (r.step, std::abs (y[c] - p[c])); p[c] = y[c]; r.rms += y[c] * y[c]; }
        r.l.push_back (y[0]);
    }
    r.rms = 10.0 * std::log10 (r.rms / N + 1e-20); return r;
}
// the share of the energy between 130 and 1100 Hz that sits on the pitch classes of `set`
static double share (const std::vector<double>& y, unsigned set)
{
    double in = 0, all = 0; const int n = 8192;
    for (int m = 48; m < 85; ++m)
    {
        const double w = 6.283185307179586 * 440.0 * std::pow (2.0, (m - 69) / 12.0) / 48000.0; double e = 0;
        for (size_t at = 48000; at + n < y.size(); at += n) { std::complex<double> s; for (int i = 0; i < n; ++i) s += y[at + i] * (0.5 - 0.5 * std::cos (6.283185307179586 * i / n)) * std::polar (1.0, -w * i); e += std::norm (s); }
        all += e; if ((set >> (m % 12)) & 1u) in += e;
    }
    return 100.0 * in / all;
}
// the level on the pulses over the level in the rests, dB (5 of 16, 1/16 at 120 bpm)
static double beat (const std::vector<double>& y)
{
    double best = -99;
    for (int lag = 0; lag < 12; ++lag)
    {
        double e[2] = {}, n[2] = {};
        for (size_t i = 57600; i < y.size(); ++i) { const double st = ((double) i / 48000.0 - lag * 0.01) / 0.125; const int k = (int) std::floor (st) % 16; const int on = (k * 5) % 16 < 5; e[on] += y[i] * y[i]; n[on] += 1; }
        best = std::max (best, 10.0 * std::log10 ((e[1] / n[1] + 1e-20) / (e[0] / n[0] + 1e-20)));
    }
    return best;
}
int main (int argc, char** argv)
{
    const int only = argc > 1 ? std::atoi (argv[1]) : -1;
    if (only < 0 || only == 0)
        for (int m = 0; m < 4; ++m)
        {
            auto wet = [m] (float* v) { v[pMode] = (float) m; v[pMix] = 100; v[pReverb] = 0; v[pScatter] = 0; };
            const unsigned am = 1u << 9 | 1u << 0 | 1u << 4;
            const double off = share (go (48000, 2, 6, [&] (float* v, double) { wet (v); }).l, am), on = share (go (48000, 2, 6, [&] (float* v, double) { wet (v); v[pQuant] = 8; v[pFollowPitch] = 100; v[pRoot] = 9; v[pJitter] = 20; }).l, am);
            check (on > (m == 3 ? 48.0 : 60.0), "mode %.0f, A Minor Chord in a key over a melody: %.0f %% of the sound on A, C and E", m, on); (void) off;
            const auto a = go (48000, 2, 4, [&] (float* v, double) { wet (v); }), b = go (48000, 2, 4, [&] (float* v, double) { wet (v); v[pQuant] = 10; });
            check (std::abs (a.rms - b.rms) < 3.5, "mode %.0f, a chord of four notes is as loud as one: %+.1f dB", m, b.rms - a.rms);
            auto pad = [] (double t) { double y = 0; for (double f : { 110.3, 164.1, 219.2, 277.9, 331.7, 443.1, 551.3, 662.9 }) y += std::sin (6.283185307179586 * f * t); return 0.06 * y; };     // (a single tone can cancel against its own echo)
            const auto r = go (48000, 2, 6, [&] (float* v, double) { v[pMode] = (float) m; v[pRhMode] = 1; }, pad);
            const auto s = go (48000, 2, 6, [&] (float* v, double) { v[pMode] = (float) m; v[pRhMode] = 1; }, pad, false);
            check (beat (r.l) > 8.0 && beat (s.l) > 8.0, "mode %.0f, Rhythm at the default Mix: pulses %.1f dB over the rests, with the song stopped %.1f dB", m, beat (r.l), beat (s.l));
        }
    if (only < 0 || only == 1)
    {
        for (double sr : { 44100.0, 96000.0 }) for (int ch : { 2, 8 }) for (int m = 0; m < 4; ++m)
        {
            bool nan = false; double pk = 0;
            for (int q : { 5, 8, 11 }) { const auto r = go (sr, ch, 1.2, [&] (float* v, double t) { v[pMode] = (float) m; v[pQuant] = (float) q; v[pFollowPitch] = q == 8 ? 0.0f : 100.0f; v[pRhMode] = 1; v[pJitter] = 30; v[pChordSpread] = 50; v[pFolAmt] = 100; v[pFreeze] = t > 0.7; }); nan |= r.nan; pk = std::max (pk, r.peak); }
            check (! nan && pk < 1.0, "%.0f Hz, %.0f channels, mode %.0f with everything on: peak %.2f", sr, ch, m, pk);
        }
    }
    if (only < 0 || only == 2)
        for (int m = 0; m < 4; ++m)
        {
            auto low = [] (double t) { return 0.3 * std::sin (6.283185307179586 * 80.0 * t); };
            const auto o = go (48000, 2, 2, [&] (float* v, double) { v[pMode] = (float) m; }, low), r = go (48000, 2, 2, [&] (float* v, double t) { v[pMode] = (float) m; v[pRhMode] = std::fmod (t, 0.6) < 0.4; }, low);
            check (r.step < 3.0 * o.step + 0.02, "mode %.0f, no click from Rhythm on a low sine: largest step %.4f, without %.4f", m, r.step, o.step);
            const auto q = go (48000, 2, 2.5, [&] (float* v, double t) { v[pMode] = (float) m; v[pQuant] = (float) ((int) (t * 9.0) % 13); v[pRoot] = (float) ((int) (t * 5.0) % 12); v[pFollowPitch] = 100; });
            check (! q.nan && q.peak < 1.0, "mode %.0f, Notes and Root swept while playing: peak %.2f", m, q.peak);
            const auto f = go (48000, 2, 2, [&] (float* v, double) { v[pMode] = (float) m; v[pQuant] = 10; v[pFeedback] = 100; v[pMix] = 100; v[pReverb] = 0; }, line, true, 10);
            double e = 0; for (size_t i = f.l.size() - 9600; i < f.l.size(); ++i) e += f.l[i] * f.l[i]; e = 10.0 * std::log10 (e / 9600.0 + 1e-20);
            check (e < -30.0, "mode %.0f, a chord at Feedback 100 dies away: %.0f dB after 10 s", m, e);
        }
    if (only < 0 || only == 3)
    {
        Dsp d; d.prepare (48000); float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pQuant] = 8; v[pFollowPitch] = 100; v[pRoot] = 9; d.setParams (v);
        double x[2], y[8]; auto play = [&] (double f, double s) { for (int n = 0; n < s * 48000; ++n) { x[0] = x[1] = 0.3 * std::sin (6.283185307179586 * f * n / 48000.0); d.processMulti (x, 2, y); } };
        play (261.63, 1.2); v[pFreeze] = 1; d.setParams (v); play (329.63, 1.0);
        check (d.pcBehind (20000) == 0 && d.trackedPC == 4, "frozen on a C while an E is sung: the grains still count from the C");
        // Follow: Auto Range swings both ways round the knob; the old range only pushes up
        auto travel = [] (float aut, double& lo, double& hi) { Dsp e; e.prepare (48000); float w[kNumParams]; for (int i = 0; i < kNumParams; ++i) w[i] = kParams[i].def; w[pFolAmt] = 80; w[pFolAuto] = aut; e.setParams (w); double q[2], o[8]; lo = 1; hi = 0; for (int n = 0; n < 192000; ++n) { const double t = n / 48000.0; q[0] = q[1] = (std::fmod (t, 1.0) < 0.5 ? 0.3 : 0.004) * std::sin (6.283185307179586 * 200.0 * t); e.processMulti (q, 2, o); if (n > 96000) { lo = std::min (lo, e.density); hi = std::max (hi, e.density); } } };
        double a, b, c, h; travel (1, a, b); travel (0, c, h); check (a < 0.45 && b > 0.65 && c > 0.55, "Follow at 80 %% moves Density (55) from %.2f to %.2f; without Auto Range %.2f to %.2f", a, b, c, h);
        // an old session
        float o[kNumParams]; for (int i = 0; i < kNumParams; ++i) o[i] = kParams[i].def; o[pChord] = 2; o[pQuant] = 5; o[pFollowPitch] = 60; o[pRhMode] = 1; upgradeOld (o);
        check (o[pRhLen] == 0 && o[pFolAuto] == 0 && o[pRhDry] == 0 && o[pChord] == 2 && o[pQuant] == 0 && o[pFollowPitch] == 60 && o[pRhMode] == 1, "an old Granular session keeps its chord, its single grains and its Follow");
        o[pMode] = 3; o[pQuant] = 5; o[pRhMode] = 2; upgradeOld (o); check (o[pChord] == 0 && o[pQuant] == 5 && o[pRhMode] == 0 && o[pFollowPitch] == 0, "an old Spectral session keeps Quantize; its chord and Rhythm did nothing and go off");
    }
    std::printf ("%s (%d failed)\n", fails ? "FAILED" : "all passed", fails); return fails ? 1 : 0;
}
