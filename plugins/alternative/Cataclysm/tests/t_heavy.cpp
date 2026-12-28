// Cataclysm 3.0 engine tests: the dial, the switch to the 2.x engine and the parameter table (plain C++, synthetic sounds only).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Cataclysm/Source plugins/alternative/Cataclysm/tests/t_heavy.cpp -o t_heavy && ./t_heavy
#include "CataclysmDsp.h"
#include "SkMeter.h"
#include <chrono>
#include <cstdio>
#include <memory>
#include <string>

using namespace cat;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (! (c)) { ++fails; std::printf ("FAIL line %d: ", __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
using V = std::vector<double>;
using P = std::vector<float>;
static const double kTwoPi = 6.283185307179586;
static P dial (double h) { P p (kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def; p[pHeavier] = (float) h; return p; }
static double noise (int i, uint32_t salt) { uint32_t x = (uint32_t) i * 2654435761u + salt; x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return (double) (x >> 8) / 8388608.0 - 1.0; }

// ---- sounds (mono), at any rate
struct Sound { const char* name; V x; bool deep; };
template <class F> static V make (double sr, double sec, F f) { V v ((size_t) (sec * sr)); for (size_t i = 0; i < v.size(); ++i) v[i] = f ((double) i / sr, (int) i); return v; }
static V filtered (V v, double sr, double lo, double hi) { sk::Biquad a, b; a.highpass (sr, lo, 0.7071); b.lowpass (sr, hi, 0.7071); for (auto& x : v) x = b.process (a.process (x)); return v; }
static V repeated (const V& one, double sr, double every, double sec) { V v ((size_t) (sec * sr), 0.0); for (int k = 0; k * every < sec; ++k) { const size_t o = (size_t) (k * every * sr); for (size_t i = 0; i < one.size() && o + i < v.size(); ++i) v[o + i] += one[i]; } return v; }
static V scaled (V v, double peak) { double m = 1e-12; for (double x : v) m = std::max (m, std::abs (x)); for (auto& x : v) x *= peak / m; return v; }
static std::vector<Sound> sounds (double sr)
{
    std::vector<Sound> s;
    double ph = 0;
    const V kick = make (sr, 0.45, [&] (double t, int) { ph += (50.0 + 90.0 * std::exp (-t / 0.03)) / sr; return std::sin (kTwoPi * ph) * std::exp (-t / 0.13); });
    ph = 0; const V b808 = make (sr, 0.95, [&] (double t, int) { ph += (45.0 + 60.0 * std::exp (-t / 0.02)) / sr; return std::tanh (1.5 * std::sin (kTwoPi * ph)) * std::exp (-t / 0.5); });
    // (the noise comes from a clock of its own, so every rate hears the same sound)
    auto hiss = [] (double t, uint32_t salt) { const double q = t * 48000.0; const int i = (int) q; const double f = q - i; return noise (i, salt) * (1.0 - f) + noise (i + 1, salt) * f; };
    const V step = filtered (make (sr, 0.4, [&] (double t, int) { return hiss (t, 11) * std::exp (-t / 0.05); }), sr, 180.0, 900.0);
    const V snare = make (sr, 0.4, [&] (double t, int) { return 0.6 * hiss (t, 3) * std::exp (-t / 0.07) + 0.4 * std::sin (kTwoPi * 190.0 * t) * std::exp (-t / 0.08); });
    const V glass = make (sr, 0.9, [] (double t, int) { double y = 0; for (double f : { 1870.0, 2930.0, 4410.0, 6120.0 }) y += std::sin (kTwoPi * f * t) * std::exp (-t * f / 900.0); return y; });
    const V hat = filtered (make (sr, 0.1, [&] (double t, int) { return hiss (t, 4) * std::exp (-t / 0.02); }), sr, 6000.0, 14000.0);
    V voice = make (sr, 3.0, [&] (double t, int i) { static double p; if (i == 0) p = 0; p += 118.0 * (1.0 + 0.02 * std::sin (kTwoPi * 5.0 * t)) / sr; double y = 0; const double ff = 118.0; for (int k = 1; k < 24; ++k) y += std::sin (kTwoPi * k * p) / (1.0 + std::pow (k * ff / 600.0 - 1.0, 2.0) * 3.0); return y * (0.55 + 0.45 * std::sin (kTwoPi * 3.0 * t)); });
    const V horn = make (sr, 3.0, [] (double t, int) { double y = 0; for (int k = 1; k < 9; ++k) y += std::sin (kTwoPi * k * 233.0 * t) / k; return y * std::min (1.0, t / 0.05); });
    V mix = repeated (kick, sr, 0.5, 3.0);
    for (size_t i = 0; i < mix.size(); ++i)
    {
        const double t = (double) i / sr, bar = std::fmod (t, 1.0), beat = std::fmod (t, 0.5);
        mix[i] = 0.7 * mix[i] + 0.25 * std::sin (kTwoPi * 55.0 * t) + 0.1 * std::sin (kTwoPi * 440.0 * t) + 0.08 * std::sin (kTwoPi * 659.0 * t) + (bar >= 0.5 ? 0.3 * hiss (t, 5) * std::exp (-beat / 0.05) : 0.0) + 0.1 * hiss (t, 6) * std::exp (-std::fmod (t, 0.25) / 0.02);
    }
    s.push_back ({ "kick", scaled (repeated (kick, sr, 0.5, 3.0), 0.7), true });
    s.push_back ({ "808", scaled (repeated (b808, sr, 1.0, 3.0), 0.7), true });
    s.push_back ({ "step", scaled (repeated (step, sr, 0.5, 3.0), 0.4), false });
    s.push_back ({ "snare", scaled (repeated (snare, sr, 0.5, 3.0), 0.5), false });
    s.push_back ({ "glass", scaled (repeated (glass, sr, 1.0, 3.0), 0.5), false });
    s.push_back ({ "hat", scaled (repeated (hat, sr, 0.25, 3.0), 0.4), false });
    s.push_back ({ "voice", scaled (voice, 0.4), false });
    s.push_back ({ "horn", scaled (horn, 0.4), false });
    s.push_back ({ "mix", scaled (mix, 0.8), true });
    return s;
}

struct Run { V l, r; double peak = 0; bool finite = true; Dsp::View view; };
static Run run (const P& p, const V& l, const V& r, double sr)
{
    auto d = std::make_unique<Dsp>(); d->prepare (sr); d->setParams (p.data());
    const int lat = d->getLatencySamples(); Run o; double out[8];
    for (size_t i = 0; i < l.size() + (size_t) lat; ++i)
    {
        d->process (i < l.size() ? l[i] : 0.0, i < r.size() ? r[i] : 0.0, out);
        if (! std::isfinite (out[0]) || ! std::isfinite (out[1])) o.finite = false;
        if ((int) i >= lat) { o.l.push_back (out[0]); o.r.push_back (out[1]); }
        o.peak = std::max (o.peak, std::max (std::abs (out[0]), std::abs (out[1])));
        if (i == l.size() / 2) d->fillView (o.view);
    }
    return o;
}
static double band (const V& v, double sr, double lo, double hi, double from = 0.0, double to = 1e9)
{
    sk::Biquad h1, h2, l1, l2; h1.highpass (sr, lo, 0.7071); h2.highpass (sr, lo, 0.7071); l1.lowpass (sr, hi, 0.7071); l2.lowpass (sr, hi, 0.7071);
    double e = 0; size_t n = 0;
    for (size_t i = 0; i < v.size(); ++i) { const double y = l2.process (l1.process (h2.process (h1.process (v[i])))); const double t = (double) i / sr; if (t >= from && t < to) { e += y * y; ++n; } }
    return n ? 10.0 * std::log10 (e / (double) n + 1e-14) : -140.0;
}
static double tone (const V& v, double sr, double hz) { double re = 0, im = 0; const size_t a = v.size() / 2, n = v.size() - a; for (size_t i = a; i < v.size(); ++i) { const double w = 0.5 - 0.5 * std::cos (kTwoPi * (double) (i - a) / (double) n); re += w * v[i] * std::cos (kTwoPi * hz * (double) i / sr); im += w * v[i] * std::sin (kTwoPi * hz * (double) i / sr); } return 10.0 * std::log10 ((re * re + im * im) / (double) (n * n) + 1e-20); }
static double lufs (const V& v, double sr) { sk::LoudMeter m; m.prepare (sr); for (double x : v) m.process (x, x); return m.shortTerm(); }

int main()
{
    const double SR = 48000.0;
    const auto all = sounds (SR);

    // ---- 1. 0 % is the sound itself, however hot; the latency is that of 2.x at every rate
    for (const auto& s : all)
    {
        V hot = s.x; for (auto& x : hot) x *= 1.6;
        const Run o = run (dial (0), hot, hot, SR);
        double worst = 0; for (size_t i = 0; i < hot.size(); ++i) worst = std::max (worst, std::abs (o.l[i] - hot[i]));
        CHECK (worst < 1e-12, "0 %% changes %s by %g", s.name, worst);
    }
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        auto d = std::make_unique<Dsp>(); d->prepare (sr); cat2::Dsp o; o.prepare (sr);
        CHECK (d->getLatencySamples() == o.getLatencySamples(), "latency %d at %g, 2.x had %d", d->getLatencySamples(), sr, o.getLatencySamples());
    }

    // ---- 2. every quarter of the dial is heavier than the last, on every sound, for about the same loudness
    std::printf ("low end (30 to 120 Hz) against loudness, dB more than the sound itself, at 25 50 75 100 %%; loudness at 50 and 100 %%\n");
    for (const auto& s : all)
    {
        const double w0 = band (s.x, SR, 30, 120) - lufs (s.x, SR), l0 = lufs (s.x, SR), t0 = band (s.x, SR, 2500, 12000), m0 = band (s.x, SR, 30, 120);
        double last = 0.0, w[4], loud[4], low[4], tilt[4]; int k = 0;
        for (double h : { 25.0, 50.0, 75.0, 100.0 })
        {
            const Run o = run (dial (h), s.x, s.x, SR);
            loud[k] = lufs (o.l, SR) - l0; w[k] = band (o.l, SR, 30, 120) - lufs (o.l, SR) - w0; low[k] = band (o.l, SR, 30, 120) - m0;
            tilt[k] = low[k] - (band (o.l, SR, 2500, 12000) - t0);        // lows against highs: what is left to move in a sound that is all low end
            const double now = s.deep ? tilt[k] : w[k];
            CHECK (o.finite && o.peak <= std::pow (10.0, -1.0 / 20.0) + 1e-9, "%s at %g: finite %d, peak %f", s.name, h, o.finite, o.peak);
            CHECK (now > last + 0.3, "%s at %g is not heavier than the step before (%.1f after %.1f)", s.name, h, now, last);
            CHECK (std::abs (loud[k]) < (h <= 50 ? 1.3 : 2.5), "%s at %g is %+.1f LU off", s.name, h, loud[k]);
            last = now; ++k;
        }
        std::printf ("  %-6s %5.1f %5.1f %5.1f %5.1f   loudness %+.1f %+.1f\n", s.name, w[0], w[1], w[2], w[3], loud[1], loud[3]);
    }

    // ---- 3. a long low note stays a low note: no buzz an octave up
    {
        const V x = make (SR, 2.0, [] (double t, int) { return 0.4 * std::sin (kTwoPi * 45.0 * t); });
        for (double h : { 50.0, 100.0 }) { const Run o = run (dial (h), x, x, SR); const double f = tone (o.l, SR, 45), up = std::max (tone (o.l, SR, 90), tone (o.l, SR, 135)); CHECK (up - f < -40.0, "a 45 Hz tone at %g has harmonics at %.1f dB", h, up - f); }
        const Run o = run (dial (50), x, x, SR); CHECK (o.view.now.doing == Heavy::pureLow, "the window says %d of a pure low tone", o.view.now.doing);
    }

    // ---- 4. a voice at any pitch gains low end (its own lows never cancel with the layer)
    for (double f0 = 75.0; f0 < 330.0; f0 *= 1.12)
    {
        double ph = 0; const V x = make (SR, 1.5, [&] (double t, int) { ph += f0 * (1.0 + 0.015 * std::sin (kTwoPi * 5.0 * t)) / SR; double y = 0; for (int k = 1; k < 12; ++k) y += std::sin (kTwoPi * k * ph) * (k == 1 ? 0.3 : 1.0 / k); return 0.2 * y; });
        const Run o = run (dial (60), x, x, SR);
        const double d = band (o.l, SR, 30, 120, 0.4) - band (x, SR, 30, 120, 0.4);
        CHECK (d > 2.0, "a voice at %.0f Hz gains only %.1f dB of low end", f0, d);
    }

    // ---- 5. steady: hits alike, the same at any level, the same from any starting point, and it dies with the sound
    for (const char* name : { "kick", "step", "snare" })
        for (const auto& s : all) if (std::string (s.name) == name)
        {
            const Run o = run (dial (60), s.x, s.x, SR);
            const double a = band (o.l, SR, 30, 120, 0.0, 0.45), b = band (o.l, SR, 30, 120, 1.5, 1.95), c = band (o.l, SR, 30, 120, 2.0, 2.45);
            CHECK (std::abs (a - c) < 1.6, "%s: the first hit is %+.1f dB off", name, a - c); CHECK (std::abs (b - c) < 0.3, "%s: hits 4 and 5 differ by %.1f dB", name, b - c);
            V q = s.x; for (auto& x : q) x *= 0.06; const Run oq = run (dial (60), q, q, SR);
            const double lift = band (o.l, SR, 30, 120) - band (s.x, SR, 30, 120), liftQ = band (oq.l, SR, 30, 120) - band (q, SR, 30, 120);
            CHECK (std::abs (lift - liftQ) < 0.5, "%s 24 dB down gains %.1f dB, not %.1f", name, liftQ, lift);
            V late (s.x.begin() + 24000, s.x.end()); const Run ol = run (dial (60), late, late, SR);
            double e = 0, r = 0; for (size_t i = 48000; i + 24000 < o.l.size() && i < ol.l.size(); ++i) { const double z = o.l[i + 24000] - ol.l[i]; e += z * z; r += ol.l[i] * ol.l[i]; }
            CHECK (10.0 * std::log10 ((e + 1e-14) / (r + 1e-14)) < -30.0, "%s renders differently from bar 2 (%.1f dB)", name, 10.0 * std::log10 ((e + 1e-14) / (r + 1e-14)));
        }
    {
        V x = all[6].x; for (size_t i = 72000; i < x.size(); ++i) x[i] = 0.0;
        const Run o = run (dial (100), x, x, SR); CHECK (band (o.l, SR, 20, 400, 2.0, 3.0) < -90.0, "the low end stays after the sound (%.1f dB)", band (o.l, SR, 20, 400, 2.0, 3.0));
    }

    // ---- 6. the dial glides: a jump makes no click
    {
        const V x = make (SR, 1.0, [] (double t, int) { return 0.3 * std::sin (kTwoPi * 45.0 * t); });
        auto d = std::make_unique<Dsp>(); d->prepare (SR); V y; double out[8];
        for (size_t i = 0; i < x.size(); ++i) { if (i % 64 == 0) d->setParams (dial (i < 24000 ? 0.0 : 100.0).data()); d->process (x[i], x[i], out); y.push_back (out[0]); }
        CHECK (band (y, SR, 3000, 20000) < -80.0, "a jump of the dial clicks (%.1f dB)", band (y, SR, 3000, 20000));
    }

    // ---- 7. every sample rate does the same
    for (double sr : { 44100.0, 96000.0 })
    {
        const auto q = sounds (sr);
        for (size_t k = 0; k < q.size(); ++k)
        {
            const Run a = run (dial (60), all[k].x, all[k].x, SR), b = run (dial (60), q[k].x, q[k].x, sr);
            const double da = band (a.l, SR, 30, 120) - band (all[k].x, SR, 30, 120), dbb = band (b.l, sr, 30, 120) - band (q[k].x, sr, 30, 120);
            if (std::string (q[k].name) != "hat" && std::string (q[k].name) != "glass")   // (they have no lows of their own to measure against: the absolute level below)
                CHECK (std::abs (da - dbb) < 1.0, "%s at %g Hz gains %.1f dB, %.1f at 48 kHz", q[k].name, sr, dbb, da);
            CHECK (std::abs (band (a.l, SR, 30, 120) - band (b.l, sr, 30, 120)) < 1.5, "%s at %g Hz: low end %.1f, %.1f at 48 kHz", q[k].name, sr, band (b.l, sr, 30, 120), band (a.l, SR, 30, 120));
        }
    }

    // ---- 8. channels: mono on both sides, a wide sound stays wide, 5.1 and 7.1 share one decision, the LFE gets no layer
    {
        const V& x = all[6].x; const Run st = run (dial (80), x, x, SR);
        auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setParams (dial (80).data()); double out[8]; bool same = true;
        for (size_t i = 0; i < x.size(); ++i) { double in[1] = { x[i] }; d->processMulti (in, 1, out); if (out[0] != out[1] || out[2] != 0.0) same = false; }
        CHECK (same, "a mono track is not the same on both sides");
        CHECK (st.l == st.r, "a mono sound on a stereo track moved");
        V minus = all[3].x; for (auto& v : minus) v = -v; const Run wide = run (dial (60), all[3].x, minus, SR);
        CHECK (band (wide.l, SR, 30, 120) > band (all[3].x, SR, 30, 120) + 4.0, "an out-of-phase sound gains nothing");
        for (int n : { 6, 8 })
        {
            auto e = std::make_unique<Dsp>(); e->prepare (SR); e->setParams (dial (100).data()); const int lat = e->getLatencySamples();
            V o[8]; bool fin = true; double pk = 0;
            for (size_t i = 0; i < x.size() + (size_t) lat; ++i)
            {
                const double a = i < x.size() ? x[i] : 0.0, b = i < x.size() ? all[2].x[i] * 0.15 : 0.0, l = i < x.size() ? 0.1 * std::sin (kTwoPi * 45.0 * (double) i / SR) : 0.0;
                const double in[8] = { a, a, 0.5 * a, l, b, -b, n == 8 ? b : 0.0, n == 8 ? b : 0.0 };
                e->processMulti (in, n, out);
                for (int c = 0; c < 8; ++c) { fin = fin && std::isfinite (out[c]); pk = std::max (pk, std::abs (out[c])); if ((int) i >= lat) o[c].push_back (out[c]); }
            }
            CHECK (fin && pk <= 0.8913, "%d channels: finite %d, peak %f", n, fin, pk);
            if (n == 6) CHECK (band (o[6], SR, 20, 20000) < -130.0 && band (o[7], SR, 20, 20000) < -130.0, "5.1 writes into the 7.1 slots");
            // the top end moves with the level hold and the tilt alone: front and rear by the same amount
            const double f = band (o[0], SR, 2000, 8000, 1.0) - band (x, SR, 2000, 8000, 1.0); V bb = all[2].x; for (auto& v : bb) v *= 0.15; const double r = band (o[4], SR, 2000, 8000, 1.0) - band (bb, SR, 2000, 8000, 1.0);
            CHECK (std::abs (f - r) < 1.0, "%d channels: the front moves by %.1f dB and the rear by %.1f", n, f, r);
            V lf = make (SR, 3.0, [] (double t, int) { return 0.1 * std::sin (kTwoPi * 45.0 * t); });
            const double dl = band (o[3], SR, 20, 200, 1.0) - band (lf, SR, 20, 200, 1.0); CHECK (dl <= 0.05 && dl > -8.0, "%d channels: the LFE moves by %.1f dB", n, dl);
            CHECK (band (o[3], SR, 90, 2000, 1.0) < band (o[3], SR, 20, 60, 1.0) - 20.0, "%d channels: something was added to the LFE", n);
        }
    }

    // ---- 9. a 2.x session: bit for bit the 2.x engine, for every one of its presets, in stereo and 7.1
    {
        const auto& pr = cat2::presets(); const V& x = all[8].x; const V& y = all[3].x;
        for (size_t k = 0; k < pr.size(); ++k)
        {
            const auto ov = sk::presetValues (pr[k], cat2::kParams, cat2::kNumParams);
            P p (kNumParams); for (int i = 0; i < cat2::kNumParams; ++i) p[(size_t) i] = ov[(size_t) i];
            // as the session holds it: Amount turned into the dial, on the dial's own 0.01 step
            p[pHeavier] = (float) (std::round ((double) heavierFor (ov[0]) * 100.0) / 100.0); p[pClassic] = 1.0f;
            CHECK (classicAmount (p[pHeavier]) == ov[0], "%s: Amount %g comes back as %g", pr[k].name, ov[0], classicAmount (p[pHeavier]));
            const int n = k % 6 == 0 ? 8 : 2;
            auto a = std::make_unique<Dsp>(); auto b = std::make_unique<sk::PairMulti<cat2::Dsp>>();
            a->prepare (SR); b->prepare (SR); a->setParams (p.data()); b->setParams (ov.data()); bool same = true; double oa[8], ob[8];
            for (size_t i = 0; i < 36000; ++i) { const double in[8] = { x[i], x[i], y[i], x[i] * 0.3, y[i], y[i], x[i], y[i] }; a->processMulti (in, n, oa); b->processMulti (in, n, ob); for (int c = 0; c < 8; ++c) if (oa[c] != ob[c]) same = false; }
            CHECK (same, "%s does not sound as it did in 2.x", pr[k].name);
        }
        for (int am = 0; am <= 150; ++am)      // every Amount survives, saved (0.01 steps) and as a lane (0..1 of the range)
        {
            const float saved = (float) (std::round ((double) heavierFor ((float) am) * 100.0) / 100.0), lane = (float) am / 150.0f * 100.0f;
            CHECK (classicAmount (saved) == (float) am && classicAmount (lane) == (float) am, "Amount %d comes back as %g and %g", am, classicAmount (saved), classicAmount (lane));
        }
        CHECK (kNumParams == cat2::kNumParams + 1, "the table grew");
        for (int i = 1; i < cat2::kNumParams; ++i)
            CHECK (std::string (kParams[i].id) == cat2::kParams[i].id && kParams[i].lo == cat2::kParams[i].lo && kParams[i].hi == cat2::kParams[i].hi && kParams[i].def == cat2::kParams[i].def
                   && kParams[i].step == cat2::kParams[i].step && kParams[i].skewCentre == cat2::kParams[i].skewCentre && kParams[i].kind == cat2::kParams[i].kind && kParams[i].numChoices == cat2::kParams[i].numChoices, "%s is not the parameter 2.x had", kParams[i].name);
        CHECK (std::string (kParams[0].id) == cat2::kParams[0].id && kParams[0].skewCentre == 0.0f && cat2::kParams[0].skewCentre == 0.0f, "the dial is not on Amount's lane");
    }

    // ---- 10. the switch: no click, no gap, both ways; and a copy of the engine starts afresh (Lock Randomness)
    {
        const V x = make (SR, 2.0, [] (double t, int) { return 0.25 * std::sin (kTwoPi * 220.0 * t); });
        auto d = std::make_unique<Dsp>(); d->prepare (SR); V y; double out[8]; P a = dial (0), b = dial (0); b[pClassic] = 1; b[cat2::pTight] = 0; b[cat2::pSat] = 0;
        for (size_t i = 0; i < x.size(); ++i) { if (i % 64 == 0) d->setParams ((i > 32000 && i < 64000 ? b : a).data()); d->process (x[i], x[i], out); y.push_back (out[0]); }
        CHECK (band (y, SR, 3000, 20000, 0.1) < -70.0, "the switch clicks (%.1f dB)", band (y, SR, 3000, 20000, 0.1));
        double low = 99; for (double t = 0.1; t < 1.9; t += 0.02) low = std::min (low, band (y, SR, 100, 500, t, t + 0.02)); CHECK (low > band (x, SR, 100, 500, 0.5) - 6.5, "the switch leaves a gap (%.1f dB)", low);
        auto e = std::make_unique<Dsp>(), pristine = std::make_unique<Dsp>(); e->prepare (SR); pristine->prepare (SR); V r[2];
        for (int k = 0; k < 2; ++k) { *e = *pristine; e->setParams (dial (70).data()); for (size_t i = 0; i < 40000; ++i) { e->process (all[8].x[i], all[8].x[i], out); r[k].push_back (out[0]); } }
        CHECK (r[0] == r[1], "two renders differ");
    }

    // ---- 11. rough handling: random settings, very hot input, silence, and the cost
    {
        sk::Rng rng; rng.seed (7);
        for (int t = 0; t < 24; ++t)
        {
            P p = dial (0); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = (float) (kParams[i].kind == 0 ? rng.range (kParams[i].lo, kParams[i].hi) : (double) rng.below ((int) kParams[i].hi + 1));
            V x (all[(size_t) t % all.size()].x.begin(), all[(size_t) t % all.size()].x.begin() + 48000); for (auto& v : x) v *= 3.0;
            const Run o = run (p, x, x, SR);
            const bool rests = p[pClassic] < 0.5f && p[pHeavier] <= 0.0f; CHECK (o.finite && (rests || o.peak <= std::pow (10.0, p[pCeiling] / 20.0) + 1e-6), "random %d: finite %d, peak %f over %f", t, o.finite, o.peak, p[pCeiling]);
        }
        const V nil (48000, 0.0); const Run z = run (dial (100), nil, nil, SR); CHECK (z.peak == 0.0, "silence makes %g", z.peak); CHECK (z.view.now.doing == Heavy::silent, "silence is not silent");
        const Run hi = run (dial (100), V (48000, 0.0005), V (48000, 0.0005), SR); CHECK (hi.finite, "a DC offset breaks it");
        for (int n : { 2, 8 })
        {
            auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setParams (dial (60).data()); double out[8]; const V& x = all[8].x; const auto t0 = std::chrono::steady_clock::now();
            for (int k = 0; k < 2; ++k) for (double v : x) { const double in[8] = { v, v, v, v, v, v, v, v }; d->processMulti (in, n, out); }
            const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), len = 2.0 * (double) x.size() / SR;
            std::printf ("cost, %d channels: %.1f %% of one core\n", n, 100.0 * sec / len); CHECK (100.0 * sec / len < 20.0, "too slow");
        }
    }
    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
