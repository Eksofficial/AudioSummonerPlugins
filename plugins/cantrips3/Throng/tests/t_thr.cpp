// Offline checks for Throng's engine on synthetic speech-like sound (a buzz with formants, syllables, an s and a p).
#include "ThrongDsp.h"
#include <chrono>
#include <cstdio>
#include <vector>

static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (! (c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static const double SR = 48000.0;

// a few seconds of fake speech: syllables of a 130 Hz buzz through two formants, an s (noise above 5 kHz) and a p (a low pop)
static std::vector<double> speech (double secs, double f0 = 130.0, bool pops = true)
{
    const int n = (int) (secs * SR);
    std::vector<double> x ((size_t) n, 0.0);
    sk::Rng r; r.seed (99);
    sk::Biquad f1, f2, hp; f1.bandpass (SR, 700.0, 4.0); f2.bandpass (SR, 1800.0, 5.0); hp.highpass (SR, 5500.0);
    double ph = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / SR, syl = std::max (0.0, std::sin (6.2831853 * 3.0 * t));
        ph += f0 * (1.0 + 0.03 * std::sin (6.2831853 * 5.0 * t)) / SR; if (ph >= 1.0) ph -= 1.0;
        const double buzz = (ph < 0.5 ? 1.0 : -1.0) * 0.5 + (ph - 0.5) * 0.5;
        double v = (f1.process (buzz) + 0.6 * f2.process (buzz)) * 0.9 * syl;
        const double ts = std::fmod (t, 1.0);
        if (ts > 0.62 && ts < 0.78) v += hp.process (r.bip()) * 0.5;       // an s
        if (pops && ts > 0.90 && ts < 0.93) v += std::sin (6.2831853 * 60.0 * ts) * 0.8;   // a p
        x[(size_t) i] = v * 0.4;
    }
    return x;
}

struct Result { std::vector<std::vector<double>> ch; double secs = 0; };

static Result run (const std::vector<double>& in, std::vector<float> prm, int numIn, thr::Dsp* keep = nullptr)
{
    thr::Dsp local; thr::Dsp& d = keep ? *keep : local;
    d.prepare (SR); d.setParams (prm.data());
    Result R; R.ch.assign (8, std::vector<double> (in.size(), 0.0));
    double inb[8] = {}, out[8];
    auto t0 = std::chrono::steady_clock::now();
    for (size_t i = 0; i < in.size(); ++i)
    {
        for (int k = 0; k < 8; ++k) inb[k] = 0.0;
        if (numIn >= 6) inb[2] = in[i]; else { inb[0] = inb[1] = in[i]; }
        d.processMulti (inb, numIn, out);
        for (int k = 0; k < 8; ++k) R.ch[(size_t) k][i] = out[k];
    }
    R.secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    return R;
}

static std::vector<float> defaults()
{
    std::vector<float> p (thr::kNumParams);
    for (int i = 0; i < thr::kNumParams; ++i) p[(size_t) i] = thr::kParams[i].def;
    return p;
}

static double power (const std::vector<double>& x, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b; ++i) s += x[i] * x[i]; return s / (double) (b - a); }
static double totalPower (const Result& R, size_t a, size_t b) { double s = 0; for (auto& c : R.ch) s += power (c, a, b); return s; }
static double db (double p) { return 10.0 * std::log10 (std::max (p, 1.0e-20)); }

static double goertzel (const std::vector<double>& x, double f, size_t a, size_t b)
{
    double re = 0, im = 0;
    for (size_t i = a; i < b; ++i) { const double w = 6.2831853 * f * (double) i / SR; re += x[i] * std::cos (w); im += x[i] * std::sin (w); }
    return (re * re + im * im) / (double) ((b - a) * (b - a));
}

int main()
{
    const auto in = speech (6.0);
    const size_t a = (size_t) (1.0 * SR), b = in.size();

    // 1. no NaN, bounded, every style / harmony / space / layout / group size
    {
        bool bad = false; double peak = 0;
        for (int numIn : { 1, 2, 6, 8 })
            for (int st = 0; st < 3; ++st)
                for (int hm = 0; hm < 5; ++hm)
                    for (int sp = 0; sp < 3; ++sp)
                        for (float g : { 0.0f, 20.0f, 100.0f })
                        {
                            auto p = defaults();
                            p[thr::pStyle] = (float) st; p[thr::pHarmony] = (float) hm; p[thr::pSpace] = (float) sp; p[thr::pGroup] = g; p[thr::pHarmAmt] = 100.0f; p[thr::pVariety] = 100.0f; p[thr::pSpread] = 100.0f; p[thr::pRoom] = 100.0f;
                            const auto R = run (speech (1.5), p, numIn);
                            for (auto& c : R.ch) for (double v : c) { if (! std::isfinite (v)) bad = true; peak = std::max (peak, std::abs (v)); }
                        }
        CHECK (! bad, "non-finite output");
        CHECK (peak < 1.05, "peak %.3f", peak);
        std::printf ("1. all modes finite, peak %.3f\n", peak);
    }

    // 2. the group stays as loud as the voice as it grows
    {
        double lo = 1e9, hi = -1e9;
        for (int style = 0; style < 3; ++style)
        {
            const double ref = db (power (in, a, b));
            std::printf ("2. style %d  group -> output level vs input (dB):", style);
            for (float g : { 0.0f, 10.0f, 25.0f, 50.0f, 75.0f, 100.0f })
            {
                auto p = defaults(); p[thr::pGroup] = g; p[thr::pStyle] = (float) style; p[thr::pRoom] = 0.0f; p[thr::pHarmony] = 0.0f;
                const auto R = run (in, p, 2);
                const double d = db (totalPower (R, a, b)) - ref;
                std::printf (" %+.1f", d);
                lo = std::min (lo, d); hi = std::max (hi, d);
            }
            std::printf ("\n");
        }
        CHECK (hi - lo < 4.0, "level moves %.1f dB across group sizes and styles", hi - lo);
    }

    // 3. group 0 is the voice: the lead, delayed by the latency, in the middle
    {
        auto p = defaults(); p[thr::pGroup] = 0.0f; p[thr::pRoom] = 0.0f; p[thr::pDeEss] = 0.0f;
        thr::Dsp d; const auto R = run (in, p, 2, &d);
        const int lat = d.getLatencySamples();
        double corr = -1.0; int bestLag = 0;
        for (int l = lat - 6; l <= lat + 6; ++l)
        {
            double num = 0, da = 0, db2 = 0;
            for (size_t i = a; i < b; ++i) { if (std::fmod ((double) i / SR, 1.0) > 0.85) continue; const double o = R.ch[0][i], x = in[i - (size_t) l]; num += o * x; da += o * o; db2 += x * x; }
            const double c = num / std::sqrt (da * db2 + 1e-30);
            if (c > corr) { corr = c; bestLag = l; }
        }
        std::printf ("3. group 0 vs the voice: latency %d samples (%.1f ms), best lag %d, correlation %.3f\n", lat, 1000.0 * lat / SR, bestLag, corr);
        CHECK (std::abs (bestLag - lat) <= 2, "the lead is not at the reported latency");
        CHECK (corr > 0.95, "group 0 is not the voice (%.3f)", corr);
    }

    // 4. seeds repeat; another seed is another crowd; another style is another sound
    {
        auto p = defaults(); p[thr::pGroup] = 70.0f;
        const auto r1 = run (in, p, 2), r2 = run (in, p, 2);
        auto q = p; q[thr::pSeed] = 7.0f;
        const auto r3 = run (in, q, 2);
        double d12 = 0, d13 = 0;
        for (size_t i = 0; i < in.size(); ++i) { d12 = std::max (d12, std::abs (r1.ch[0][i] - r2.ch[0][i])); d13 = std::max (d13, std::abs (r1.ch[0][i] - r3.ch[0][i])); }
        std::printf ("4. same seed max diff %.2g, other seed %.3f\n", d12, d13);
        CHECK (d12 == 0.0, "same seed differs");
        CHECK (d13 > 0.01, "other seed is the same crowd");
    }

    // 5. the de-esser takes the s down, and the group does not hiss more than the voice
    {
        const size_t s0 = (size_t) (0.64 * SR), s1 = (size_t) (0.76 * SR);
        sk::Biquad h; h.highpass (SR, 5500.0);
        auto hf = [&] (const Result& R, size_t off) { double s = 0; for (size_t i = s0 + off; i < s1 + off; ++i) { const double v = h.process (R.ch[0][i] + R.ch[1][i]); s += v * v; } return s; };
        auto p = defaults(); p[thr::pGroup] = 60.0f; p[thr::pRoom] = 0.0f; p[thr::pDeEss] = 0.0f;
        thr::Dsp d0; const auto off = run (in, p, 2, &d0);
        p[thr::pDeEss] = 100.0f;
        const auto on = run (in, p, 2, &d0);
        const size_t lat = (size_t) d0.getLatencySamples();
        h.reset(); const double e0 = hf (off, lat); h.reset(); const double e1 = hf (on, lat);
        std::printf ("5. the s: highs with De-ess off vs on: %.1f dB\n", db (e1 / e0));
        CHECK (e1 < e0 * 0.5, "the de-esser takes less than 3 dB off the s (%.1f dB)", db (e1 / e0));
    }

    // 6. the p: the lows of the pop fall with De-ess
    {
        const size_t s0 = (size_t) (0.89 * SR), s1 = (size_t) (0.95 * SR);
        auto p = defaults(); p[thr::pGroup] = 0.0f; p[thr::pRoom] = 0.0f; p[thr::pDeEss] = 0.0f;
        thr::Dsp d0; const auto off = run (in, p, 2, &d0);
        p[thr::pDeEss] = 100.0f;
        const auto on = run (in, p, 2, &d0);
        const size_t lat = (size_t) d0.getLatencySamples();
        const double e0 = power (off.ch[0], s0 + lat, s1 + lat), e1 = power (on.ch[0], s0 + lat, s1 + lat);
        std::printf ("6. the p: %.1f dB\n", db (e1 / e0));
        CHECK (e1 < e0 * 0.8, "the pop is not softened (%.1f dB)", db (e1 / e0));
    }

    // 7. harmony: octaves put power an octave above and below the voice's pitch (a clean voice, no pop, no de-esser)
    {
        const auto clean = speech (6.0, 130.0, false);
        auto p = defaults(); p[thr::pGroup] = 100.0f; p[thr::pRoom] = 0.0f; p[thr::pHarmony] = 0.0f; p[thr::pLead] = 0.0f; p[thr::pVariety] = 20.0f; p[thr::pDeEss] = 0.0f;
        const auto off = run (clean, p, 2);
        p[thr::pHarmony] = 1.0f; p[thr::pHarmAmt] = 100.0f;
        const auto on = run (clean, p, 2);
        auto band = [&] (const Result& R, double f) { double s = 0; for (int k = 0; k < 41; ++k) s += goertzel (R.ch[0], f * (0.9 + 0.005 * k), a, b); return s; };
        const double lowGain = db (band (on, 65.0) / band (off, 65.0));
        p[thr::pHarmony] = 2.0f;
        const auto fifths = run (clean, p, 2);
        const double fifthGain = db (band (fifths, 195.0) / band (off, 195.0));
        std::printf ("7. octaves: power at 65 Hz %+.1f dB; fifths: power at 195 Hz (a fifth above 130) %+.1f dB\n", lowGain, fifthGain);
        CHECK (lowGain > 6.0, "the octave below does not appear");
        CHECK (fifthGain > 6.0, "the fifth does not appear");
    }

    // 8. placement: spread 0 is in front, spread 100 on 5.1 reaches the rear
    {
        auto p = defaults(); p[thr::pGroup] = 100.0f; p[thr::pRoom] = 0.0f; p[thr::pLead] = 0.0f; p[thr::pSpread] = 0.0f;
        const auto front = run (in, p, 6);
        double fr = power (front.ch[0], a, b) + power (front.ch[1], a, b) + power (front.ch[2], a, b), rr = power (front.ch[4], a, b) + power (front.ch[5], a, b);
        p[thr::pSpread] = 100.0f;
        const auto wide = run (in, p, 6);
        double fr2 = power (wide.ch[0], a, b) + power (wide.ch[1], a, b) + power (wide.ch[2], a, b), rr2 = power (wide.ch[4], a, b) + power (wide.ch[5], a, b);
        std::printf ("8. 5.1 rear / front: spread 0 %.1f dB, spread 100 %.1f dB; LFE %.2g\n", db (rr / fr), db (rr2 / fr2), power (wide.ch[3], a, b));
        CHECK (rr2 / fr2 > 0.15, "spread 100 does not reach the rear");
        CHECK (rr / fr < rr2 / fr2, "spread 0 is not more frontal");
        CHECK (power (wide.ch[3], a, b) == 0.0, "the LFE is not silent");
        p[thr::pSpread] = 0.0f;
        const auto st = run (in, p, 2);
        std::printf ("   stereo spread 0: L %.1f dB, R %.1f dB\n", db (power (st.ch[0], a, b)), db (power (st.ch[1], a, b)));
        CHECK (std::abs (db (power (st.ch[0], a, b)) - db (power (st.ch[1], a, b))) < 1.0, "stereo is not centred at spread 0");
    }

    // 9. the room adds a tail
    {
        auto p = defaults(); p[thr::pRoom] = 0.0f; p[thr::pSpace] = 1.0f;
        const auto dry = run (in, p, 2);
        p[thr::pRoom] = 100.0f;
        const auto wet = run (in, p, 2);
        const size_t t0 = (size_t) (4.1 * SR), t1 = (size_t) (4.3 * SR);   // the voice has a gap at 4.3 to 4.6 s? (syllables at 3 Hz: use the quietest part)
        double dr = 0, we = 0; for (size_t i = t0; i < t1; ++i) { dr += dry.ch[0][i] * dry.ch[0][i]; we += wet.ch[0][i] * wet.ch[0][i]; }
        std::printf ("9. room in a gap: %.1f dB over dry\n", db (we / std::max (dr, 1e-12)));
        CHECK (we > dr * 1.0, "room adds nothing");
    }

    // 10. cpu
    {
        auto p = defaults(); p[thr::pGroup] = 100.0f; p[thr::pHarmony] = 3.0f; p[thr::pStyle] = 2.0f; p[thr::pRoom] = 80.0f; p[thr::pSpread] = 100.0f;
        const auto R2 = run (in, p, 2), R8 = run (in, p, 8);
        std::printf ("10. cpu at group 100, crowd, harmony, room: stereo %.1f %% of real time, 7.1 %.1f %%\n", 100.0 * R2.secs / 6.0, 100.0 * R8.secs / 6.0);
        CHECK (R8.secs / 6.0 < 0.25, "too slow");
    }

    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
