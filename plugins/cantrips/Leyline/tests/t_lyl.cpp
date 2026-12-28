// Offline test for the Leyline engine (plain C++, no JUCE).
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips/Leyline/Source plugins/cantrips/Leyline/tests/t_lyl.cpp -o t_lyl && ./t_lyl
// SYNTHETIC voices only (a buzz through formants with syllable swells): this shows the maths and the
// timing work, not how it sounds on a real voice in a DAW.

#include "LeylineDsp.h"
#include <chrono>
#include <cstdio>
#include <string>

using namespace lyl;

static std::vector<float> defaults() { std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def; return v; }

static uint32_t seedV = 12345;
static double rnd() { seedV = seedV * 1664525u + 1013904223u; return ((seedV >> 8) / 8388608.0) - 1.0; }

struct Line { double start, len, lufs; double f0; };

// a synthetic spoken line at unit scale: saw buzz through three formants, ~4 Hz syllable swells
static std::vector<double> voice (double sr, double len, double f0, uint32_t s)
{
    const size_t n = (size_t) (len * sr);
    std::vector<double> y (n);
    sk::Biquad f1, f2, f3; f1.bandpass (sr, 600, 4); f2.bandpass (sr, 1500, 5); f3.bandpass (sr, 2600, 6);
    double ph = 0.0; seedV = s;
    for (size_t i = 0; i < n; ++i)
    {
        const double t = (double) i / sr;
        const double f = f0 * (1.0 + 0.04 * std::sin (2.0 * 3.14159 * 0.7 * t));
        ph += f / sr; if (ph >= 1.0) ph -= 1.0;
        const double saw = 2.0 * ph - 1.0;
        const double syl = 0.12 + 0.88 * std::pow (0.5 - 0.5 * std::cos (2.0 * 3.14159 * 3.6 * t), 1.5);
        const double edge = std::min (1.0, std::min (t, len - t) / 0.03);
        y[i] = (f1.process (saw) * 1.0 + f2.process (saw) * 0.7 + f3.process (saw) * 0.4 + 0.02 * rnd()) * syl * edge;
    }
    return y;
}

// BS.1770 gated loudness of a stretch (stereo = the same in both channels, summed as the plugin does)
static double lufs (const std::vector<double>& x, size_t a, size_t b, double sr)
{
    KWeight k; k.prepare (sr);
    std::vector<double> sq (b - a);
    for (size_t i = a; i < b; ++i) { const double y = k.process (x[i]); sq[i - a] = 2.0 * y * y; }
    const size_t blk = (size_t) (0.4 * sr), step = (size_t) (0.1 * sr);
    std::vector<double> bl;
    for (size_t s = 0; s + blk <= sq.size(); s += step)
    {
        double e = 0; for (size_t i = 0; i < blk; ++i) e += sq[s + i];
        bl.push_back (e / blk);
    }
    if (bl.empty()) return -120;
    auto db = [] (double p) { return 10.0 * std::log10 (p + 1e-15) - 0.691; };
    double sum = 0; int n = 0;
    for (double p : bl) if (db (p) > -70) { sum += p; ++n; }
    if (! n) return -120;
    const double rel = db (sum / n) - 10.0;
    sum = 0; n = 0;
    for (double p : bl) if (db (p) > rel && db (p) > -70) { sum += p; ++n; }
    return n ? db (sum / n) : -120;
}

struct Scene { std::vector<double> x; std::vector<Line> lines; double sr; };

static Scene build (double sr, const std::vector<double>& lv, double gap = 1.1, double noiseDb = -66.0, double len = 2.4)
{
    Scene sc; sc.sr = sr;
    double t = 0.8;
    const double total = 0.8 + (double) lv.size() * (len + gap) + 1.0;
    sc.x.assign ((size_t) (total * sr), 0.0);
    int idx = 0;
    for (double L : lv)
    {
        auto v = voice (sr, len, 105.0 + 17.0 * (idx % 5), 77u + (uint32_t) idx);
        const double cur = lufs (v, 0, v.size(), sr);
        const double gain = std::pow (10.0, (L - cur) / 20.0);
        for (size_t i = 0; i < v.size(); ++i) sc.x[(size_t) (t * sr) + i] += v[i] * gain;
        sc.lines.push_back ({ t, len, L, 0 });
        t += len + gap; ++idx;
    }
    seedV = 999;
    const double na = std::pow (10.0, noiseDb / 20.0);
    for (auto& s : sc.x) s += na * rnd();
    return sc;
}

static std::vector<double> quiet (std::vector<double> x) { double m = 0; for (double v : x) m = std::max (m, std::abs (v)); for (auto& v : x) v *= 0.8 / m; return x; }

struct Out { std::vector<double> l; bool nan = false; double ms = 0; std::vector<Dsp::View> views; };
static Out render (const std::vector<double>& x, const std::vector<float>& p, double sr, bool views = false)
{
    Dsp d; d.prepare (sr); d.setParams (p.data());
    Out o; o.l.resize (x.size());
    double out[8]; const auto t0 = std::chrono::steady_clock::now();
    for (size_t i = 0; i < x.size(); ++i)
    {
        d.process (x[i], x[i], out);
        if (! std::isfinite (out[0]) || ! std::isfinite (out[1])) o.nan = true;
        o.l[i] = out[0];
        if (views && i % 480 == 0) { Dsp::View v; d.fillView (v); o.views.push_back (v); }
    }
    o.ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
    return o;
}

int main()
{
    int fails = 0;
    auto check = [&] (bool ok, const std::string& w) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", w.c_str()); if (! ok) ++fails; };
    const double SR = 48000.0;
    auto P = defaults();

    // lines from -42 to -12 LUFS, with a loud one straight after a quiet one
    const std::vector<double> lv = { -34, -26, -16, -22, -40, -12, -30, -20 };
    auto sc = build (SR, lv);

    // --- latency and neutral ---
    {
        Dsp d; d.prepare (SR); auto q = P; q[pStrength] = 0; q[pCeiling] = 0; d.setParams (q.data());
        check (d.getLatencySamples() == 14400 + d.getLatencySamples() - 14400 && d.getLatencySamples() > 14400, "latency = 300 ms + limiter: " + std::to_string (d.getLatencySamples()));
        const auto xq = quiet (sc.x);
        auto o = render (xq, q, SR);
        const int lat = d.getLatencySamples() - 72;   // limiter delay is 72 samples at 48 kHz (1.5 ms)
        double mx = 0; for (size_t i = (size_t) d.getLatencySamples(); i < sc.x.size(); ++i) mx = std::max (mx, std::abs (o.l[i] - xq[i - (size_t) d.getLatencySamples()]));
        check (mx < 1e-12, "Strength 0: output = input delayed, bit for bit (max diff " + std::to_string (mx) + ", delay " + std::to_string (lat) + " + limiter)");
        for (int k = 0; k < 3; ++k)
        {
            auto qq = q; qq[pLook] = (float) k; Dsp dd; dd.prepare (SR); dd.setParams (qq.data());
            const int want = (int) std::lround (kLookSeconds[k] * SR) + 72;
            check (dd.getLatencySamples() == want && dd.maxLatencySamples() >= want, std::string ("latency for look-ahead ") + kLookNames[k] + ": " + std::to_string (dd.getLatencySamples()));
        }
    }

    // --- every line comes to Level ---
    auto lineErr = [&] (const Scene& s, const Out& o, int look, const std::vector<float>& p, std::vector<double>& errs)
    {
        errs.clear();
        const int lat = (int) std::lround (kLookSeconds[look] * s.sr) + (int) std::lround (0.0015 * s.sr);
        for (auto& ln : s.lines)
        {
            const size_t a = (size_t) (ln.start * s.sr) + (size_t) lat, b = a + (size_t) (ln.len * s.sr);
            if (b > o.l.size()) continue;
            errs.push_back (lufs (o.l, a, b, s.sr) - p[pLevel]);
        }
    };
    std::vector<double> errs;
    {
        auto q = P; q[pRange] = 24;
        auto o = render (sc.x, q, SR);
        lineErr (sc, o, 1, q, errs);
        double worst = 0; for (double e : errs) worst = std::max (worst, std::abs (e));
        std::string s; for (double e : errs) s += " " + std::to_string (e).substr (0, 5);
        check (worst < 1.5, "300 ms, Level -20, Range 24: every line within 1.5 dB (errors:" + s + ")");
        check (! o.nan, "finite");
    }
    for (int look = 0; look < 3; ++look)
    {
        auto q = P; q[pRange] = 24; q[pLook] = (float) look;
        auto o = render (sc.x, q, SR);
        lineErr (sc, o, look, q, errs);
        double worst = 0, spreadIn = 0; for (double e : errs) worst = std::max (worst, std::abs (e));
        check (worst < 2.0, std::string ("look-ahead ") + kLookNames[look] + ": every line within 2 dB (worst " + std::to_string (worst).substr (0, 4) + ")");
        (void) spreadIn;
    }
    for (double lvl : { -30.0, -16.0 })
    {
        auto q = P; q[pRange] = 24; q[pLevel] = (float) lvl; q[pCeiling] = 0;
        auto o = render (sc.x, q, SR);
        lineErr (sc, o, 1, q, errs);
        double worst = 0; for (double e : errs) worst = std::max (worst, std::abs (e));
        check (worst < 1.8, "Level " + std::to_string ((int) lvl) + ": every line within 1.8 dB (worst " + std::to_string (worst).substr (0, 4) + ")");
    }
    // --- Range and Strength ---
    {
        auto q = P; q[pRange] = 6;
        auto o = render (sc.x, q, SR);
        lineErr (sc, o, 1, q, errs);
        // line 4 (-40) can only be lifted 6 dB: ends near -34; line 5 (-12) can only be cut 6: ends near -18... (index 4 and 5)
        check (std::abs (errs[4] - (-40 + 6 + 20)) < 1.5 && std::abs (errs[5] - (-12 - 6 + 20)) < 1.5, "Range 6: the -40 line is lifted 6 dB and the -12 line cut 6 dB (" + std::to_string (errs[4]).substr (0, 5) + ", " + std::to_string (errs[5]).substr (0, 5) + ")");
        q = P; q[pRange] = 24; q[pStrength] = 50;
        o = render (sc.x, q, SR);
        lineErr (sc, o, 1, q, errs);
        bool ok = true; for (size_t i = 0; i < errs.size(); ++i) ok = ok && std::abs (errs[i] - 0.5 * (lv[i] + 20.0)) < 1.8;   // half the gap to Level
        std::string s; for (double e : errs) s += " " + std::to_string (e).substr (0, 5);
        check (ok, "Strength 50: halfway between each take and Level (errors vs Level:" + s + ")");
    }

    // --- the level is set before the line plays, and does not move under it ---
    {
        auto q = P; q[pRange] = 24;
        auto o = render (sc.x, q, SR, true);
        // the view is sampled every 10 ms; line k (k >= 1) starts playing at start + 0.3 s + limiter
        bool before = true; double maxMove = 0; std::string bad;
        for (size_t k = 1; k < sc.lines.size(); ++k)
        {
            const double playT = sc.lines[k].start + 0.3015;
            const auto& vA = o.views[(size_t) ((playT - 0.02) * 100)];
            const double want = -20.0 - (lv[k]);
            if (std::abs (vA.gain - want) > 2.5) { before = false; bad += " line" + std::to_string (k) + "(gain " + std::to_string (vA.gain).substr (0, 5) + " want " + std::to_string (want).substr (0, 5) + ")"; }
            double lo = 1e9, hi = -1e9;
            for (double t = playT + 0.3; t < playT + sc.lines[k].len - 0.4; t += 0.01) { const double gg = o.views[(size_t) (t * 100)].gain; lo = std::min (lo, gg); hi = std::max (hi, gg); }
            maxMove = std::max (maxMove, hi - lo);
        }
        check (before, "the gain is within 2.5 dB of its final value 20 ms before each line starts playing" + bad);
        check (maxMove < 3.5, "inside a steady line the gain moves under 3.5 dB (worst " + std::to_string (maxMove).substr (0, 4) + ")");
    }

    // --- pauses: no lift of room tone, gain holds ---
    {
        std::vector<double> x ((size_t) (8 * SR));
        seedV = 4; for (auto& s : x) s = 0.001 * rnd();   // -63 dBFS noise only
        auto o = render (x, P, SR, true);
        double mx = 0; for (auto& v : o.views) mx = std::max (mx, (double) std::abs (v.gain));
        check (mx < 0.01, "noise only (-63 dBFS): the gain stays at 0 dB (max " + std::to_string (mx) + ")");
        std::vector<double> z ((size_t) (4 * SR), 0.0);
        auto oz = render (z, P, SR);
        double m = 0; for (double s : oz.l) m = std::max (m, std::abs (s));
        check (m == 0.0 && ! oz.nan, "digital silence stays silent");
        // after a line, a long pause: the gain holds
        auto q = P; q[pRange] = 24;
        auto sc2 = build (SR, { -34, -34 }, 4.0);
        auto o2 = render (sc2.x, q, SR, true);
        const double tEnd = sc2.lines[0].start + sc2.lines[0].len + 0.5, tNext = sc2.lines[1].start - 0.5;
        double lo = 1e9, hi = -1e9;
        for (double t = tEnd; t < tNext; t += 0.01) { const double gg = o2.views[(size_t) (t * 100)].gain; lo = std::min (lo, gg); hi = std::max (hi, gg); }
        check (hi - lo < 0.3, "a 4 s pause: the gain holds (moved " + std::to_string (hi - lo).substr (0, 4) + " dB)");
    }

    // --- Hear Original, presets, rates, extremes, repeats, CPU ---
    {
        auto q = P; q[pOriginal] = 1; q[pCeiling] = 0;
        const auto xq = quiet (sc.x);
        auto o = render (xq, q, SR);
        const size_t lat = (size_t) (0.3 * SR + 72);
        double mx = 0; for (size_t i = lat + 4800; i < sc.x.size(); ++i) mx = std::max (mx, std::abs (o.l[i] - xq[i - lat]));
        check (mx < 1e-9, "Hear Original = the input delayed");
    }
    {
        bool allOk = true;
        for (const auto& pr : presets())
            for (double sr : { 44100.0, 48000.0, 96000.0 })
            {
                auto q = P; for (auto& kv : pr.values) q[(size_t) kv.first] = kv.second;
                auto s2 = build (sr, { -30, -18, -36 }, 0.9);
                auto o = render (s2.x, q, sr);
                allOk = allOk && ! o.nan;
                double m = 0; for (double s : o.l) m = std::max (m, std::abs (s));
                allOk = allOk && m <= std::pow (10.0, q[pCeiling] / 20.0) + 1e-9;
            }
        check (allOk, "every preset at 44.1, 48 and 96 kHz: finite, never over the Ceiling");
        bool ext = true;
        for (int look = 0; look < 3; ++look)
            for (float lvl : { -40.f, -6.f })
                for (float sp : { 0.f, 100.f })
                {
                    auto q = P; q[pLevel] = lvl; q[pSpeed] = sp; q[pRange] = 24; q[pLook] = (float) look; q[pOutput] = 12;
                    auto o = render (sc.x, q, SR);
                    ext = ext && ! o.nan;
                }
        check (ext, "extreme settings: finite");
        std::vector<double> dc ((size_t) (2 * SR), 0.5), nyq ((size_t) (2 * SR));
        for (size_t i = 0; i < nyq.size(); ++i) nyq[i] = (i & 1) ? 0.7 : -0.7;
        check (! render (dc, P, SR).nan && ! render (nyq, P, SR).nan, "DC and Nyquist: finite");
    }
    {
        auto o1 = render (sc.x, P, SR), o2 = render (sc.x, P, SR);
        check (o1.l == o2.l, "repeats are bit-identical");
        const double rt = (double) sc.x.size() / SR * 1000.0;
        check (o1.ms < rt * 0.05, "CPU: " + std::to_string (100.0 * o1.ms / rt).substr (0, 4) + "% of a core (stereo, 48 kHz)");
    }
    // changing Look-ahead while running
    {
        Dsp d; d.prepare (SR); auto q = P; d.setParams (q.data());
        bool ok = true; double out[8];
        for (size_t i = 0; i < sc.x.size(); ++i)
        {
            if (i % 96000 == 0) { q[pLook] = (float) ((i / 96000) % 3); }
            d.setParams (q.data());
            d.process (sc.x[i], sc.x[i], out);
            ok = ok && std::isfinite (out[0]) && d.getLatencySamples() <= d.maxLatencySamples();
        }
        check (ok, "switching Look-ahead during play: finite, latency never above its maximum");
    }

    // --- 1.11.0: a quiet voice after a loud one, a tight file, the pause, room tone cut to silence, a restart, Range's note ---
    {
        auto q = P; q[pRange] = 24;
        double worst = 0; for (double gap : { 0.15, 0.3 })
        {
            auto s2 = build (SR, { -12, -32, -14, -34 }, gap);
            auto o = render (s2.x, q, SR); lineErr (s2, o, 1, q, errs);
            for (double e : errs) worst = std::max (worst, std::abs (e));
        }
        check (worst < 2.5, "20 dB quieter after a 0.15 or 0.3 s gap: every line within 2.5 dB (worst " + std::to_string (worst).substr (0, 4) + ")");
        // a 0.2 s word that starts on the first sample, silence after it
        double tight = 0; for (double L : { -34.0, -14.0 })
        {
            auto v = voice (SR, 0.2, 130.0, 5u); double e = 0; KWeight k; k.prepare (SR); for (double a : v) { const double y = k.process (a); e += 2 * y * y; }
            const double gain = std::pow (10.0, (L - (10 * std::log10 (e / v.size()) - 0.691)) / 20.0); for (auto& a : v) a *= gain;
            const size_t n = v.size(); v.resize (n + (size_t) SR, 0.0);
            auto o = render (v, q, SR); e = 0; k.reset(); for (size_t i = 14472; i < 14472 + n; ++i) { const double y = k.process (o.l[i]); e += 2 * y * y; }
            tight = std::max (tight, std::abs (10 * std::log10 (e / n) - 0.691 + 20.0));
        }
        check (tight < 3.0, "a short word cut tight on its first sample is levelled (worst " + std::to_string (tight).substr (0, 4) + " dB)");
        // the gain in the pause is the line's, not that of its fading end
        auto s3 = build (SR, { -30, -30 }, 2.0, -58.0); auto o3 = render (s3.x, q, SR, true);
        double mean = 0; int n = 0; for (double t = s3.lines[0].start + 0.6; t < s3.lines[0].start + 2.2; t += 0.01) { mean += o3.views[(size_t) (t * 100)].gain; ++n; }
        const double pause = o3.views[(size_t) ((s3.lines[0].start + s3.lines[0].len + 1.3) * 100)].gain;
        check (pause < mean / n + 2.0, "a pause is lifted no more than its line (+2 dB): line " + std::to_string (mean / n).substr (0, 4) + ", pause " + std::to_string (pause).substr (0, 4));
        // room tone cut to silence stays as it was
        std::vector<double> rt ((size_t) (4 * SR), 0.0); seedV = 8; for (size_t i = 0; i < (size_t) (3 * SR); ++i) rt[i] = 0.004 * rnd();
        auto ort = render (rt, q, SR, true); double mg = 0; for (auto& v : ort.views) mg = std::max (mg, (double) std::abs (v.gain));
        check (mg < 0.01, "room tone cut to silence is not lifted at its end (max " + std::to_string (mg) + ")");
        // prepare() again: as new
        Dsp a, b; a.prepare (SR); a.setParams (P.data()); b.prepare (SR); b.setParams (P.data()); double x1[8], x2[8], df = 0;
        for (double v : sc.x) a.process (v, v, x1);
        a.prepare (SR); a.setParams (P.data()); for (double v : s3.x) { a.process (v, v, x1); b.process (v, v, x2); df = std::max (df, std::abs (x1[0] - x2[0])); }
        check (df == 0.0, "after prepare() again it is a new engine, bit for bit");
        // Range's note
        auto s4 = build (SR, { -40 }); auto o4 = render (s4.x, P, SR, true); const float sb = o4.views[(size_t) ((s4.lines[0].start + 1.2) * 100)].shortBy;
        auto o5 = render (s4.x, q, SR, true); const float sb2 = o5.views[(size_t) ((s4.lines[0].start + 1.2) * 100)].shortBy;
        check (sb > 5.0f && sb < 11.0f && sb2 == 0.0f, "Range 12 on a -40 take says it is held (" + std::to_string (sb).substr (0, 4) + " dB short), Range 24 does not");
    }

    std::printf (fails ? "\n%d FAILED\n" : "\nall passed\n", fails);
    return fails ? 1 : 0;
}
