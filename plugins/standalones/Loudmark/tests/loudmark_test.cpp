// Offline test for LoudmarkDsp.h (no JUCE).
// Build from the repo root:
//   g++ -std=c++17 -O2 -I plugins/standalones/Loudmark/Source plugins/standalones/Loudmark/tests/loudmark_test.cpp -o loudmark_test
#include "LoudmarkDsp.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace loudmark;
static const double kPi = 3.14159265358979323846;
static int failures = 0;

static void check (bool ok, const char* what, double got, double want, double tol)
{
    std::printf ("  [%s] %-46s got %9.3f  want %9.3f +-%.2f\n", ok ? " ok " : "FAIL", what, got, want, tol);
    if (! ok) ++failures;
}
static void near (const char* what, double got, double want, double tol) { check (std::fabs (got - want) <= tol, what, got, want, tol); }
static void le (const char* what, double got, double limit) { check (got <= limit, what, got, limit, 0.0); }

using Buf = std::vector<std::vector<float>>;
static Buf makeBuf (int ch, size_t n) { return Buf ((size_t) ch, std::vector<float> (n, 0.0f)); }

struct Lcg { uint32_t s; explicit Lcg (uint32_t seed) : s (seed) {} float next() { s = s * 1664525u + 1013904223u; return (float) ((s >> 8) * (1.0 / 8388608.0) - 1.0); } };

// Process a buffer through dsp in place, in blocks of varying size. Returns false on NaN/inf/denormal.
static bool run (LoudmarkDsp& d, Buf& b, int block = 512)
{
    const int nCh = (int) b.size();
    const size_t n = b[0].size();
    std::vector<float*> p ((size_t) nCh);
    size_t pos = 0; int k = 0;
    bool clean = true;
    while (pos < n)
    {
        const int len = (int) std::min<size_t> (n - pos, (size_t) (block - (k++ % 3) * 37));
        for (int c = 0; c < nCh; ++c) p[(size_t) c] = b[(size_t) c].data() + pos;
        d.process (p.data(), len);
        pos += (size_t) len;
    }
    for (auto& ch : b) for (float v : ch) if (! std::isfinite (v) || (v != 0.0f && std::fabs (v) < 1.0e-30f)) clean = false;
    return clean;
}

static void sine (std::vector<float>& x, size_t from, size_t to, double fs, double f, double dbfs, double phase = 0.0)
{
    const double a = std::pow (10.0, dbfs / 20.0);
    for (size_t i = from; i < to && i < x.size(); ++i) x[i] = (float) (a * std::sin (2.0 * kPi * f * (double) i / fs + phase));
}

// "Music-like" stereo: pink-ish noise with a slow envelope, a tremolo chord, and decaying kick bursts.
static Buf music (double fs, double seconds, int nCh, uint32_t seed, double gain = 1.0)
{
    const size_t n = (size_t) (fs * seconds);
    Buf b = makeBuf (nCh, n);
    Lcg r (seed);
    double p[3][kMaxChannels] = {};
    for (size_t i = 0; i < n; ++i)
    {
        const double t = (double) i / fs;
        const double env = 0.55 + 0.45 * std::sin (2.0 * kPi * 0.13 * t);
        const double beat = std::fmod (t, 0.5);
        const double kick = 0.5 * std::exp (-beat * 18.0) * std::sin (2.0 * kPi * (55.0 + 90.0 * std::exp (-beat * 30.0)) * beat);
        const double chord = 0.08 * (std::sin (2 * kPi * 220.0 * t) + std::sin (2 * kPi * 277.2 * t) + std::sin (2 * kPi * 329.6 * t))
                             * (0.7 + 0.3 * std::sin (2 * kPi * 4.0 * t));
        for (int c = 0; c < nCh; ++c)
        {
            const double w = r.next();
            p[0][c] = 0.997 * p[0][c] + 0.03 * w;
            p[1][c] = 0.96 * p[1][c] + 0.12 * w;
            p[2][c] = 0.5 * w;
            const double noise = 0.35 * (p[0][c] + p[1][c] + p[2][c]);
            b[(size_t) c][i] = (float) (gain * (env * noise + kick + chord * (c % 2 ? 0.9 : 1.0)));
        }
    }
    return b;
}

static double kGainDb (double fs, double f)
{
    detail::Biquad s, h; detail::kWeighting (fs, s, h);
    auto mag = [&] (const detail::Biquad& q) {
        const double w = 2 * kPi * f / fs;
        const double cr = q.b0 + q.b1 * std::cos (w) + q.b2 * std::cos (2 * w), ci = -q.b1 * std::sin (w) - q.b2 * std::sin (2 * w);
        const double dr = 1 + q.a1 * std::cos (w) + q.a2 * std::cos (2 * w), di = -q.a1 * std::sin (w) - q.a2 * std::sin (2 * w);
        return std::sqrt ((cr * cr + ci * ci) / (dr * dr + di * di));
    };
    return 20 * std::log10 (mag (s) * mag (h));
}

static Readout meterBuf (double fs, Buf b, int mode = kModeMeter)
{
    LoudmarkDsp d; d.prepare (fs, (int) b.size()); d.setMode (mode); d.startMeasure();
    run (d, b);
    return d.readout();
}

int main()
{
    std::printf ("K-weighting @48k vs BS.1770 table\n");
    {
        detail::Biquad s, h; detail::kWeighting (48000.0, s, h);
        near ("shelf b0", s.b0, 1.53512485958697, 1e-9);
        near ("shelf b1", s.b1, -2.69169618940638, 1e-9);
        near ("shelf b2", s.b2, 1.19839281085285, 1e-9);
        near ("shelf a1", s.a1, -1.69065929318241, 1e-9);
        near ("shelf a2", s.a2, 0.73248077421585, 1e-9);
        near ("hp a1", h.a1, -1.99004745483398, 1e-9);
        near ("hp a2", h.a2, 0.99007225036621, 1e-9);
    }

    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        std::printf ("997 Hz -20 dBFS stereo sine, fs %.0f (K gain at 997 Hz %.3f dB)\n", fs, kGainDb (fs, 997.0));
        const double expect = -0.691 + 10 * std::log10 (2 * 0.5 * 0.01) + 2 * kGainDb (fs, 997.0) / 2.0 * 1.0;
        Buf b = makeBuf (2, (size_t) (fs * 10));
        sine (b[0], 0, b[0].size(), fs, 997.0, -20.0); sine (b[1], 0, b[1].size(), fs, 997.0, -20.0);
        Readout r = meterBuf (fs, b);
        near ("integrated (EBU: -20.0)", r.integrated, -20.0, 0.1);
        near ("integrated vs exact BS.1770 expectation", r.integrated, expect, 0.02);
        near ("momentary", r.momentary, -20.0, 0.1);
        near ("short-term", r.shortTerm, -20.0, 0.1);
        near ("max true peak (-20 dBTP)", r.maxTruePeakDb, -20.0, 0.1);
        near ("LRA of steady tone", r.lra, 0.0, 0.1);
        Buf m = makeBuf (1, (size_t) (fs * 5)); sine (m[0], 0, m[0].size(), fs, 997.0, 0.0);
        near ("mono 0 dBFS sine = -3.01 LUFS", meterBuf (fs, m).integrated, -3.01, 0.1);
    }

    const double fs = 48000.0;
    std::printf ("Gating (EBU Tech 3341)\n");
    {
        Buf b = makeBuf (2, (size_t) (fs * 80));
        for (auto& c : b) { sine (c, 0, (size_t) (fs * 10), fs, 1000, -36); sine (c, (size_t) (fs * 10), (size_t) (fs * 70), fs, 1000, -23); sine (c, (size_t) (fs * 70), c.size(), fs, 1000, -36); }
        near ("case 3: -36/-23/-36 (10/60/10 s) -> I", meterBuf (fs, b).integrated, -23.0, 0.1);
        Buf q = makeBuf (2, (size_t) (fs * 60));
        const double seg[5] = { -72, -36, -23, -36, -72 }, len[5] = { 10, 10, 20, 10, 10 };
        for (auto& c : q) { double t = 0; for (int k = 0; k < 5; ++k) { sine (c, (size_t) (fs * t), (size_t) (fs * (t + len[k])), fs, 1000, seg[k]); t += len[k]; } }
        near ("case 4: -72/-36/-23/-36/-72 -> I", meterBuf (fs, q).integrated, -23.0, 0.1);
        Buf s = makeBuf (2, (size_t) (fs * 30));
        for (auto& c : s) sine (c, (size_t) (fs * 10), (size_t) (fs * 20), fs, 1000, -20);
        // 97 full blocks + 3 partial blocks (25/50/75 %) at each edge pass the gates
        near ("10 s silence / tone / silence (edge blocks)", meterBuf (fs, s).integrated, -20.0 + 10 * std::log10 (100.0 / 103.0), 0.02);
    }

    std::printf ("Loudness range (EBU Tech 3342)\n");
    {
        const double pairs[2][2] = { { -20, -30 }, { -20, -15 } }, want[2] = { 10, 5 };
        for (int k = 0; k < 2; ++k)
        {
            Buf b = makeBuf (2, (size_t) (fs * 40));
            for (auto& c : b) { sine (c, 0, (size_t) (fs * 20), fs, 1000, pairs[k][0]); sine (c, (size_t) (fs * 20), c.size(), fs, 1000, pairs[k][1]); }
            near (k ? "case 2: -20/-15 -> LRA" : "case 1: -20/-30 -> LRA", meterBuf (fs, b).lra, want[k], 0.1);
        }
    }

    std::printf ("True peak (inter-sample)\n");
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        Buf b = makeBuf (2, (size_t) (sr * 2));
        for (auto& c : b) sine (c, 0, c.size(), sr, sr / 4, -6.0206, kPi / 4); // samples peak at -9.03 dBFS
        float spk = 0; for (float v : b[0]) spk = std::max (spk, std::fabs (v));
        Readout r = meterBuf (sr, b);
        char what[80]; std::snprintf (what, sizeof what, "fs/4 @45deg 0.5 FS (sample pk %.2f) fs %.0f", 20 * std::log10 (spk), sr);
        check (r.maxTruePeakDb >= -6.4 && r.maxTruePeakDb <= -5.8, what, r.maxTruePeakDb, -6.02, 0.3);
    }

    std::printf ("Meter mode = bit-exact delayed passthrough\n");
    {
        Buf b = music (fs, 5, 2, 7);
        Buf in = b;
        LoudmarkDsp d; d.prepare (fs, 2);
        run (d, b);
        const int D = d.getLatencySamples();
        size_t diff = 0;
        for (int c = 0; c < 2; ++c) for (size_t i = (size_t) D; i < b[0].size(); ++i) if (std::memcmp (&b[(size_t) c][i], &in[(size_t) c][i - (size_t) D], 4)) ++diff;
        check (diff == 0, "samples differing from input delayed by latency", (double) diff, 0, 0);
        std::printf ("  latency %d samples (%.2f ms)\n", D, 1000.0 * D / fs);
    }

    std::printf ("Match mode: measure, stop, play again\n");
    {
        Spec specs[kNumSpecs];
        for (int k = 0; k < kNumSpecs; ++k) specs[k] = kSpecs[k];
        specs[kSpecCustom] = { "Custom", -18.0f, -0.5f, 1.0f };
        for (double sr : { 44100.0, 48000.0, 96000.0 })
            for (int k = 0; k < kNumSpecs; ++k)
            {
                if (sr != 48000.0 && k != kSpecStreaming && k != kSpecEbuR128) continue;
                LoudmarkDsp d; d.prepare (sr, 2); d.setSpec (specs[k]); d.setMode (kModeMatch);
                Buf a = music (sr, 30, 2, 11, 0.25);
                d.startMeasure(); bool ok = run (d, a);
                Readout before = d.readout();
                d.stopMeasure();
                Readout mid = d.readout();
                Buf b = music (sr, 30, 2, 11, 0.25);
                ok &= run (d, b);
                Readout r = d.readout();
                char what[120];
                std::snprintf (what, sizeof what, "%s @%.0f: I after (in %.2f, gain %+.2f)", specs[k].name, sr, before.integrated, mid.storedGainDb);
                near (what, r.integrated, specs[k].targetLufs, 0.1);
                std::snprintf (what, sizeof what, "  max TP <= ceiling, pass=%d, needed %+.2f", (int) r.pass, r.gainNeededDb);
                le (what, r.maxTruePeakDb, specs[k].ceilingDbtp);
                if (! ok || ! r.pass) { std::printf ("  [FAIL] NaN/denormal or pass flag false\n"); ++failures; }
            }
    }

    std::printf ("Limiter never exceeds ceiling (hard material, +20 dB)\n");
    {
        struct Case { const char* name; Buf b; };
        std::vector<Case> cases;
        cases.push_back ({ "music +20 dB", music (fs, 20, 2, 3, 2.5) });
        Buf sq = makeBuf (2, (size_t) (fs * 10));
        for (auto& c : sq) for (size_t i = 0; i < c.size(); ++i) c[i] = (std::fmod (i * 997.0 / fs, 1.0) < 0.5) ? 0.9f : -0.9f;
        cases.push_back ({ "naive square 997 Hz 0.9 FS", sq });
        Buf q4 = makeBuf (2, (size_t) (fs * 10)); for (auto& c : q4) sine (c, 0, c.size(), fs, fs / 4, 0.0, kPi / 4);
        cases.push_back ({ "fs/4 45deg sine 0 dBTP", q4 });
        Buf cl = makeBuf (2, (size_t) (fs * 10)); Lcg r (5);
        for (auto& c : cl) for (size_t i = 0; i < c.size(); ++i) c[i] = (i % 4801 < 3) ? (r.next() > 0 ? 1.0f : -1.0f) : 0.01f * r.next();
        cases.push_back ({ "full-scale clicks on quiet noise", cl });
        for (auto& cs : cases)
            for (float ceil : { -1.0f, -2.0f, -0.1f })
            {
                LoudmarkDsp d; d.prepare (fs, 2); d.setSpec (-8.0f, ceil, 1.0f); d.setMode (kModeMatch);
                d.startMeasure(); d.stopMeasure(); // no measurement -> 0 dB static gain, limiter on
                Buf b = cs.b; run (d, b);
                // independent TP measurement of the output
                detail::TruePeak tp; tp.prepare (2); float pk = 0;
                for (int c = 0; c < 2; ++c) for (float v : b[(size_t) c]) pk = std::max (pk, tp.push (c, v));
                char what[120]; std::snprintf (what, sizeof what, "%s, ceiling %.1f", cs.name, ceil);
                le (what, 20 * std::log10 (pk), ceil);
            }
        {
            LoudmarkDsp d; d.prepare (fs, 2); d.setSpec (-8.0f, -1.0f, 1.0f); d.setMode (kModeMatch);
            Buf a = music (fs, 20, 2, 3, 0.25); d.startMeasure(); run (d, a); d.stopMeasure();
            Buf b = music (fs, 20, 2, 3, 0.25); run (d, b);
            Readout r = d.readout();
            std::printf ("  match to -8 LUFS / -1 dBTP: gain %+.2f dB, I %.2f, max TP %.2f, GR %.2f dB\n", r.storedGainDb, r.integrated, r.maxTruePeakDb, r.limiterGrDb);
            le ("  max TP of heavily limited match", r.maxTruePeakDb, -1.0);
        }
    }

    std::printf ("Ride mode\n");
    {
        LoudmarkDsp d; d.prepare (fs, 2); d.setSpec (kSpecs[kSpecEbuR128]); d.setMode (kModeRide);
        Buf q = music (fs, 40, 2, 21, 0.1); run (d, q);
        Readout r1 = d.readout();
        near ("quiet section (input ~-33) short-term after 40 s", r1.shortTerm, -23.0, 1.0);
        Buf l = music (fs, 40, 2, 22, 1.0); run (d, l);
        Readout r2 = d.readout();
        near ("loud section (input ~-13) short-term after 40 s", r2.shortTerm, -23.0, 1.0);
        std::printf ("  rider gain quiet %+.2f dB, loud %+.2f dB\n", r1.appliedGainDb, r2.appliedGainDb);
        Buf vq = music (fs, 40, 2, 23, 0.02); run (d, vq); // input ~-47: needs +24, range-limited
        near ("very quiet input: rider stops at +12 dB", d.readout().appliedGainDb, 12.0, 0.05);
        le ("  max TP", r2.maxTruePeakDb, -1.0);
        const float before = d.readout().appliedGainDb;
        Buf s = makeBuf (2, (size_t) (fs * 10)); run (d, s);
        near ("gain frozen across 10 s of silence", d.readout().appliedGainDb, before, 0.05);
    }

    std::printf ("Surround layouts\n");
    {
        const double mono = -3.0103 - 20.0; // -20 dBFS 997 Hz sine on one channel
        for (int nCh : { 6, 8 })
            for (int c = 0; c < nCh; ++c)
            {
                Buf b = makeBuf (nCh, (size_t) (fs * 5)); sine (b[(size_t) c], 0, b[0].size(), fs, 997, -20);
                const double want = c == 3 ? -120.0 : (c >= 4 ? mono + 10 * std::log10 (1.41) : mono);
                char what[80]; std::snprintf (what, sizeof what, "%d ch, tone on channel %d", nCh, c);
                near (what, meterBuf (fs, b).integrated, want, 0.1);
            }
        Buf b = makeBuf (8, (size_t) (fs * 5));
        for (auto& c : b) sine (c, 0, c.size(), fs, 997, -20);
        near ("7.1, tone on all (LFE excluded)", meterBuf (fs, b).integrated, mono + 10 * std::log10 (3 + 4 * 1.41), 0.1);
    }

    std::printf ("Silence, NaN, determinism\n");
    {
        LoudmarkDsp d; d.prepare (fs, 8); d.setMode (kModeRide);
        Buf a = music (fs, 5, 8, 1); bool ok = run (d, a);
        Buf s = makeBuf (8, (size_t) (fs * 60));
        auto t0 = std::chrono::steady_clock::now();
        ok &= run (d, s);
        double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        bool zero = true; for (auto& c : s) for (size_t i = (size_t) fs; i < c.size(); ++i) if (c[i] != 0.0f) zero = false;
        Readout r = d.readout();
        check (ok, "no NaN/denormal in output", ok, 1, 0);
        check (zero, "silence in -> exact zeros out (after tail)", zero, 1, 0);
        near ("momentary after silence", r.momentary, -120, 0);
        near ("short-term after silence", r.shortTerm, -120, 0);
        near ("true peak after silence", r.truePeakDb, -120, 0);
        std::printf ("  60 s of 7.1 silence: %.1f ms\n", secs * 1000);
        Buf n1 = makeBuf (2, 48000); n1[0][1000] = NAN;
        LoudmarkDsp e; e.prepare (fs, 2); run (e, n1);
        Buf n2 = music (fs, 5, 2, 9); run (e, n2);
        check (std::isfinite (e.readout().momentary) && e.readout().momentary > -40, "meters recover after a NaN input sample", e.readout().momentary, -20, 20);
        Buf x1 = music (fs, 10, 2, 4), x2 = x1;
        LoudmarkDsp f1, f2; f1.prepare (fs, 2); f2.prepare (fs, 2); f1.setMode (kModeRide); f2.setMode (kModeRide);
        run (f1, x1, 512); run (f2, x2, 512);
        check (x1 == x2, "two runs give identical output", x1 == x2, 1, 0);
    }

    std::printf ("CPU\n");
    for (int mode : { kModeMeter, kModeRide })
    {
        Buf b = music (48000, 30, 8, 2, 0.5);
        LoudmarkDsp d; d.prepare (48000, 8); d.setMode (mode);
        auto t0 = std::chrono::steady_clock::now();
        run (d, b, 512);
        double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("  7.1 @48k, %s: %.2f ms per second of audio (%.2f %% of one core)\n", mode ? "Ride" : "Meter", secs * 1000 / 30, secs / 30 * 100);
    }

    std::printf (failures ? "\n%d FAILURE(S)\n" : "\nALL PASSED\n", failures);
    return failures ? 1 : 0;
}
