// Offline test of Apothecary's Track mode engine and Doctor (plain C++, no JUCE).
// g++ -std=c++17 -O2 -I Common/Source -I plugins/standalones/Apothecary/Source plugins/standalones/Apothecary/tests/track_test.cpp -o /tmp/track_test && /tmp/track_test
// SYNTHETIC sounds only (harmonic "voices", noise bursts, sines): this checks the maths and timing, not how the Doctor's guesses sound on a real
// voice, hit or ambience in a DAW.
#include "ApothecaryTrackDsp.h"
#include <chrono>
#include <cstdio>
#include <random>

using namespace apo::trk;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
static const double SR = 48000.0;
struct Sig { std::vector<double> l, r; };

static std::vector<float> defaults() { std::vector<float> v (kNumTrackParams); for (int i = 0; i < kNumTrackParams; ++i) v[(size_t) i] = kTrackParams[i].def; return v; }
static Sig run (Engine& e, const Sig& in, const std::vector<float>& p, bool stereo = true)
{
    e.setParams (p.data()); Sig o; o.l.resize (in.l.size()); o.r.resize (in.l.size()); double x[2];
    for (size_t i = 0; i < in.l.size(); ++i) { e.process (in.l[i], in.r[i], x, stereo); o.l[i] = x[0]; o.r[i] = x[1]; }
    return o;
}
static Sig mono (const std::vector<double>& x) { return { x, x }; }
static std::vector<double> sine (double f, double amp, double len) { std::vector<double> x ((size_t) (len * SR)); for (size_t i = 0; i < x.size(); ++i) x[i] = amp * std::sin (2 * M_PI * f * (double) i / SR); return x; }
static double rmsDb (const std::vector<double>& x, double a, double b) { double s = 0; size_t n = 0; for (size_t i = (size_t) (a * SR); i < x.size() && i < (size_t) (b * SR); ++i, ++n) s += x[i] * x[i]; return 10 * std::log10 (s / std::max<size_t> (1, n) + 1e-18); }
static bool finite (const Sig& s) { for (double v : s.l) if (! std::isfinite (v)) return false; for (double v : s.r) if (! std::isfinite (v)) return false; return true; }
static double gainAt (double f, double amp, const std::vector<float>& p) { Engine e; e.prepare (SR); const auto in = mono (sine (f, amp, 2.0)); const auto o = run (e, in, p); return rmsDb (o.l, 1.0, 2.0) - rmsDb (in.l, 1.0, 2.0); }

// a synthetic voice: harmonics of f0 under a spectral envelope, syllables of random loudness with pauses, sibilant noise bursts,
// optional rumble (a 28 Hz tone), tilt (dB per octave added above 1 kHz) and a boom (a bump at 200 Hz)
struct VoiceOpts { double f0 = 120, rumbleDb = -200, tiltDb = 0, boomDb = 0, sibDb = 0, spreadDb = 8, seconds = 30; unsigned seed = 1; };
static double g_adj[kBands] = {};   // the calibration: dB added at each analysis band so that the "balanced" voice sits on the Dialogue curve
static double envDb (double f)
{
    const double x = std::clamp (std::log2 (f / kBandHz[0]), 0.0, (double) (kBands - 1)); const int i = std::min (kBands - 2, (int) x); const double t = x - i;
    return g_adj[i] * (1 - t) + g_adj[i + 1] * t;
}
static std::vector<double> voice (const VoiceOpts& o)
{
    std::mt19937 rng (o.seed); std::uniform_real_distribution<double> U (0.0, 1.0);
    const size_t n = (size_t) (o.seconds * SR); std::vector<double> x (n, 0.0);
    std::vector<double> amp (80), ph (80); for (int h = 1; h < 80; ++h) { ph[(size_t) h] = U (rng) * 6.28; const double f = o.f0 * h; if (f > 9500) { amp[(size_t) h] = 0; continue; }
        const double db = envDb (f) + o.tiltDb * std::log2 (std::max (1.0, f / 1000.0)) + o.boomDb * std::exp (-std::pow (std::log2 (f / 220.0), 2) * 1.5);
        amp[(size_t) h] = std::pow (10.0, db / 20.0) * 0.025; }
    double t = 0.2; std::normal_distribution<double> N (0, 1); sk::Biquad nb; detail::bandpass (nb, 6500, 0.9, SR);
    while (t < o.seconds - 0.4)
    {
        const double len = 0.15 + 0.25 * U (rng), loud = std::pow (10.0, (-o.spreadDb * U (rng)) / 20.0); const bool sib = U (rng) < 0.5;
        for (size_t i = (size_t) (t * SR); i < (size_t) ((t + len) * SR) && i < n; ++i)
        {
            const double env = std::sin (M_PI * (double) (i - (size_t) (t * SR)) / (len * SR)); double s = 0;
            for (int h = 1; h < 80; ++h) if (amp[(size_t) h] > 0) s += amp[(size_t) h] * std::sin (6.2831853 * o.f0 * h * (double) i / SR + ph[(size_t) h]);
            x[i] += s * env * loud;
        }
        if (sib) for (size_t i = (size_t) ((t + len) * SR); i < (size_t) ((t + len + 0.12) * SR) && i < n; ++i)
            x[i] += nb.process (N (rng)) * 0.03 * std::pow (10.0, (o.sibDb + o.tiltDb * std::log2 (6.5)) / 20.0) * std::sin (M_PI * (double) (i - (size_t) ((t + len) * SR)) / (0.12 * SR));
        t += len + 0.12 + 0.1 + 0.3 * U (rng);
    }
    for (size_t i = 0; i < n; ++i) x[i] += std::pow (10.0, o.rumbleDb / 20.0) * std::sin (2 * M_PI * 28.0 * (double) i / SR);
    return x;
}
static Snapshot hear (const std::vector<double>& x) { Analyzer a; a.prepare (SR); for (double v : x) a.process (v, v); return a.snapshot(); }
template <class T> static void norm (const T* v, double* out) { double m = 0; for (int k = 3; k <= 6; ++k) m += v[k]; m /= 4; for (int k = 0; k < kBands; ++k) out[k] = (double) v[k] - m; }
static void calibrate()
{
    for (int it = 0; it < 6; ++it)
    {
        VoiceOpts o; o.seconds = 12; o.sibDb = 0; const auto s = hear (voice (o)); double M[kBands], T[kBands]; norm (s.bandDb, M); norm (kRoles[rDialogue].curve, T);
        for (int k = 2; k < kBands; ++k) g_adj[k] += 0.8 * (T[k] - M[k]);
        g_adj[1] = g_adj[2] - 4; g_adj[0] = g_adj[2] - 14;
    }
}

int main()
{
    // 1. neutral: the input delayed by the latency, exactly; bypass the same
    {
        std::mt19937 r (3); std::uniform_real_distribution<double> U (-0.1, 0.1); Sig in; for (int i = 0; i < 96000; ++i) { in.l.push_back (U (r)); in.r.push_back (U (r)); }
        Engine e; e.prepare (SR); const auto o = run (e, in, defaults()); const int lat = e.getLatencySamples(); double md = 0;
        for (size_t i = (size_t) lat + 100; i < in.l.size(); ++i) md = std::max (md, std::max (std::abs (o.l[i] - in.l[i - (size_t) lat]), std::abs (o.r[i] - in.r[i - (size_t) lat])));
        std::printf ("neutral: biggest difference from the delayed input %.2e (latency %d)\n", md, lat); CHECK (md < 1e-9, "not neutral");
        auto p = defaults(); p[tBypass] = 1; p[tLevel] = 100; p[tWarmth] = 6; Engine b; b.prepare (SR); const auto ob = run (b, in, p); md = 0;
        for (size_t i = (size_t) lat + 4800; i < in.l.size(); ++i) md = std::max (md, std::abs (ob.l[i] - in.l[i - (size_t) lat]));
        CHECK (md < 1e-6, "bypass is not the delayed input (%.2e)", md);
    }
    // 2. EQ dials land on their frequency; the rumble filter cuts
    {
        struct { int p; double f; } q[5] = { { tWeight, 60 }, { tWarmth, 250 }, { tBody, 500 }, { tPresence, 3500 }, { tAir, 14000 } };
        for (auto& e : q) { auto p = defaults(); p[(size_t) e.p] = 6; const double g = gainAt (e.f, 0.05, p); std::printf ("%s +6 dB at %.0f Hz: %+.2f dB\n", kTrackParams[e.p].name, e.f, g); CHECK (std::abs (g - 6.0) < 1.0 || e.p == tWeight && g > 4.5, "%s gain %.2f", kTrackParams[e.p].name, g); }
        auto p = defaults(); p[tHp] = 100; const double a = gainAt (30, 0.1, p), b = gainAt (1000, 0.1, p); std::printf ("rumble filter 100 Hz: 30 Hz %+.1f dB, 1 kHz %+.2f dB\n", a, b); CHECK (a < -18 && std::abs (b) < 0.2, "rumble filter");
    }
    // 3. de-esser: takes a sibilant burst down and leaves a vowel alone
    {
        VoiceOpts o; o.sibDb = 6; o.seconds = 12; const auto v = mono (voice (o)); auto p = defaults(); p[tDeEss] = 100; p[tDeEssHz] = 6500;
        Engine e0; e0.prepare (SR); const auto d = run (e0, v, defaults()); Engine e1; e1.prepare (SR); const auto s = run (e1, v, p);
        // band energy at 5-8 kHz vs the rest
        auto hi = [] (const std::vector<double>& x) { sk::Biquad b; detail::bandpass (b, 6500, 1.0, SR); double s2 = 0; for (double v2 : x) { const double y = b.process (v2); s2 += y * y; } return 10 * std::log10 (s2 / (double) x.size() + 1e-18); };
        auto lo = [] (const std::vector<double>& x) { sk::Biquad b; detail::bandpass (b, 500, 0.8, SR); double s2 = 0; for (double v2 : x) { const double y = b.process (v2); s2 += y * y; } return 10 * std::log10 (s2 / (double) x.size() + 1e-18); };
        const double dh = hi (s.l) - hi (d.l), dl = lo (s.l) - lo (d.l);
        std::printf ("de-ess 100 %%: the 6.5 kHz band %+.1f dB, the 500 Hz band %+.2f dB\n", dh, dl); CHECK (dh < -2.0 && std::abs (dl) < 0.5, "de-esser");
    }
    // 4. leveler narrows the loud/quiet gap; punch changes peak-to-body; hold loudness reaches its target
    {
        std::vector<double> x; for (int k = 0; k < 6; ++k) { const auto a = sine (500, k % 2 ? 0.02 : 0.2, 1.0); x.insert (x.end(), a.begin(), a.end()); }
        auto p = defaults(); p[tLevel] = 100; p[tLevelThresh] = -30; Engine e; e.prepare (SR); const auto o = run (e, mono (x), p);
        const double inGap = rmsDb (x, 4.5, 5.0) - rmsDb (x, 3.5, 4.0), outGap = rmsDb (o.l, 4.5, 5.0) - rmsDb (o.l, 3.5, 4.0);
        std::printf ("leveler 100 %% from -30 dB: loud/quiet gap %.1f dB -> %.1f dB\n", inGap, outGap); CHECK (outGap < inGap - 4.0, "leveler");
        // clicks with tails
        Sig h; h.l.assign ((size_t) (4 * SR), 0.0); for (int k = 0; k < 8; ++k) { const size_t s0 = (size_t) ((0.2 + 0.5 * k) * SR); for (size_t i = 0; i < 12000 && s0 + i < h.l.size(); ++i) h.l[s0 + i] = 0.4 * std::exp (-(double) i / 2400.0) * std::sin (2 * M_PI * 180 * (double) i / SR) * (i < 240 ? 1.8 : 1.0); } h.r = h.l;
        auto pp = defaults(); pp[tPunch] = 100; Engine ep; ep.prepare (SR); const auto up = run (ep, h, pp); pp[tPunch] = -100; Engine en; en.prepare (SR); const auto dn = run (en, h, pp);
        auto crest = [] (const std::vector<double>& s) { double pk = 0; for (double v : s) pk = std::max (pk, std::abs (v)); return 20 * std::log10 (pk) - rmsDb (s, 0, 4); };
        std::printf ("punch: crest %.1f dB (+100), %.1f dB (-100)\n", crest (up.l), crest (dn.l)); CHECK (crest (up.l) > crest (dn.l) + 1.5, "punch");
        Sig n = mono (std::vector<double>()); { std::mt19937 r (4); std::normal_distribution<double> N (0, 1); for (int i = 0; i < (int) (40 * SR); ++i) { const double v = N (r) * 0.012; n.l.push_back (v); n.r.push_back (v); } }
        auto pr = defaults(); pr[tTargetOn] = 1; pr[tTarget] = -23; Engine er; er.prepare (SR); const auto orr = run (er, n, pr); Engine::View v; er.fillView (v);
        std::printf ("hold loudness: input %.1f LUFS, output %.1f LUFS after 40 s (target -23), rider %+.1f dB\n", v.inLufs, v.outLufs, v.riderDb); CHECK (std::abs (v.outLufs + 23.0) < 1.5, "rider misses the target (%.1f)", v.outLufs);
        // limiter ceiling
        Sig big = mono (sine (200, 0.95, 1.0)); auto pc = defaults(); pc[tOutput] = 12; pc[tCeiling] = -6; Engine el; el.prepare (SR); const auto ol = run (el, big, pc);
        double pk = 0; for (size_t i = 4800; i < ol.l.size(); ++i) pk = std::max (pk, std::abs (ol.l[i])); std::printf ("ceiling -6 dB with +12 dB in: peak %.2f dBFS\n", 20 * std::log10 (pk)); CHECK (pk < std::pow (10.0, -6.0 / 20) + 1e-3, "ceiling");
    }
    // 5. the Doctor: listens, then sets the dials. A voice built to sit on the Dialogue curve, then the same voice spoiled four ways.
    {
        calibrate();
        { VoiceOpts o; o.seconds = 12; const auto s = hear (voice (o)); double M[kBands], T[kBands]; norm (s.bandDb, M); norm (kRoles[rDialogue].curve, T); double d = 0; for (int k = 2; k < kBands; ++k) d += (M[k] - T[k]) * (M[k] - T[k]);
          std::printf ("calibrated voice sits %.1f dB (rms over bands 125 Hz to 8 kHz) from the Dialogue curve\n", std::sqrt (d / 7)); }
        std::printf ("sibilance excess on the calibrated voice, sibilants -9 / -4 / 0 / +4 / +9 dB: ");
        for (double sd : { -9.0, -4.0, 0.0, 4.0, 9.0 }) { VoiceOpts o; o.seconds = 30; o.sibDb = sd; o.seed = 5; std::printf ("%.1f  ", hear (voice (o)).sibExcessDb); } std::printf ("dB\n");
        std::printf ("rumble (below 40 Hz against 250 Hz): clean %.1f dB, rumble -26 dBFS tone %.1f dB\n", hear (voice ([] { VoiceOpts o; o.seconds = 12; return o; }())).rumbleDb, hear (voice ([] { VoiceOpts o; o.seconds = 12; o.rumbleDb = -26; return o; }())).rumbleDb);
        const struct { const char* name; VoiceOpts o; double expect[5]; } cases[] = {   // expect: weight, warmth, presence, air signs (+1 raise, -1 cut, 0 leave); [4] = 1 if the hp should go up
            { "balanced",           { .f0 = 120, .sibDb = 0, .spreadDb = 6, .seconds = 30, .seed = 5 },                      { 0, 0, 0, 0, 0 } },
            { "boomy (+9 dB at 200 Hz)", { .f0 = 100, .boomDb = 9, .sibDb = 0, .spreadDb = 6, .seconds = 30, .seed = 6 },      { -1, -1, 0, 0, 0 } },
            { "dull (-6 dB/oct above 1 kHz)", { .f0 = 120, .tiltDb = -6, .sibDb = 0, .spreadDb = 6, .seconds = 30, .seed = 7 }, { 0, 0, 1, 1, 0 } },
            { "rumbly",             { .f0 = 120, .rumbleDb = -26, .sibDb = 0, .spreadDb = 6, .seconds = 30, .seed = 8 },     { 0, 0, 0, 0, 1 } },
            { "sibilant (+9 dB)",   { .f0 = 120, .sibDb = 9, .spreadDb = 6, .seconds = 30, .seed = 9 },                      { 0, 0, 0, 0, 0 } },
            { "wild dynamics (18 dB)", { .f0 = 120, .sibDb = 0, .spreadDb = 18, .seconds = 30, .seed = 10 },                   { 0, 0, 0, 0, 0 } },
        };
        float deEssFound[6] = {}, levelFound[6] = {}; int ci = 0;
        for (const auto& c : cases)
        {
            const auto v = mono (voice (c.o)); const auto snap = hear (v.l); auto p = defaults(); std::vector<std::string> notes;
            const bool ok = autoSet (snap, rDialogue, p.data(), &notes);
            std::printf ("\n[%s] heard %.1f s; loudness p10/p50/p95 %.1f/%.1f/%.1f; sibilance %.1f dB; rumble %.1f dB\n", c.name, snap.seconds, snap.lufsP10, snap.lufsP50, snap.lufsP95, snap.sibExcessDb, snap.rumbleDb);
            for (const auto& s : notes) std::printf ("   %s\n", s.c_str());
            CHECK (ok, "autoSet refused"); for (int i = 1; i < kNumTrackParams; ++i) CHECK (p[(size_t) i] >= kTrackParams[i].lo - 1e-4 && p[(size_t) i] <= kTrackParams[i].hi + 1e-4, "%s out of range (%.2f)", kTrackParams[i].name, p[(size_t) i]);
            deEssFound[ci] = p[tDeEss]; levelFound[ci] = p[tLevel];
            const int idx[4] = { tWeight, tWarmth, tPresence, tAir };
            for (int k = 0; k < 4; ++k) { if (c.expect[k] > 0) CHECK (p[(size_t) idx[k]] > 1.0f, "%s: %s should be raised (%.1f)", c.name, kTrackParams[idx[k]].name, p[(size_t) idx[k]]);
                                          if (c.expect[k] < 0) CHECK (p[(size_t) idx[k]] < -1.0f, "%s: %s should be cut (%.1f)", c.name, kTrackParams[idx[k]].name, p[(size_t) idx[k]]);
                                          if (c.expect[k] == 0 && ci == 0) CHECK (std::abs (p[(size_t) idx[k]]) <= 4.0f, "%s: %s should be left alone (%.1f)", c.name, kTrackParams[idx[k]].name, p[(size_t) idx[k]]); }
            if (c.expect[4] > 0) CHECK (p[tHp] > kRoles[rDialogue].hpHz + 5, "%s: the rumble filter should go up (%.0f)", c.name, p[tHp]);
            Engine e2; e2.prepare (SR); const auto out = run (e2, v, p); const auto after = hear (out.l);
            auto dist = [&] (const Snapshot& s) { double M[kBands], T[kBands]; norm (s.bandDb, M); norm (kRoles[rDialogue].curve, T); double d = 0; for (int k = 2; k < kBands; ++k) d += (M[k] - T[k]) * (M[k] - T[k]); return std::sqrt (d / 7); };
            std::printf ("   balance distance to the Dialogue curve %.1f dB -> %.1f dB; loudness median %.1f -> %.1f LUFS; spread %.1f -> %.1f LU; sibilance %.1f -> %.1f dB\n", dist (snap), dist (after), snap.lufsP50, after.lufsP50, snap.lufsP95 - snap.lufsP10, after.lufsP95 - after.lufsP10, snap.sibExcessDb, after.sibExcessDb);
            CHECK (dist (after) <= dist (snap) + 0.5, "%s: the balance got worse", c.name);
            CHECK (std::abs (after.lufsP50 + 23.0) < 2.5, "%s: the loudness did not land near -23 (%.1f)", c.name, after.lufsP50);
            ++ci;
        }
        CHECK (deEssFound[4] > deEssFound[0] + 15, "a more sibilant voice should get more de-essing (%.0f vs %.0f)", deEssFound[4], deEssFound[0]);
        CHECK (levelFound[5] > levelFound[0] + 15, "a wilder voice should get more Level (%.0f vs %.0f)", levelFound[5], levelFound[0]);
    }
    // 6. every role and preset value: finite, in range, CPU
    {
        double worst = 0; VoiceOpts o; o.seconds = 6; const auto v = mono (voice (o));
        for (int r = 0; r < kNumRoles; ++r)
        {
            auto p = defaults(); roleDefaults (r, p.data()); p[tTargetOn] = 1; p[tWidth] = 130; Engine e; e.prepare (SR);
            const auto t0 = std::chrono::steady_clock::now(); const auto out = run (e, v, p); worst = std::max (worst, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 6.0 * 100.0);
            CHECK (finite (out), "role %d not finite", r);
        }
        Engine e; e.prepare (SR); Sig s; std::mt19937 rg (9); std::uniform_real_distribution<double> U (0, 1); s = v; double x[2];
        for (size_t i = 0; i < s.l.size(); ++i) { if (i % 4000 == 0) { auto p = defaults(); for (int k = 0; k < kNumTrackParams; ++k) p[(size_t) k] = (float) (kTrackParams[k].lo + U (rg) * (kTrackParams[k].hi - kTrackParams[k].lo)); p[tBypass] = 0; e.setParams (p.data()); }
            e.process (s.l[i], s.r[i], x); CHECK (std::isfinite (x[0]) && std::isfinite (x[1]), "not finite while the dials move"); }
        std::printf ("\nall roles finite; worst CPU %.2f %% of real time (stereo)\n", worst);
    }
    std::printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}
