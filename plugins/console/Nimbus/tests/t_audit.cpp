// Nimbus 1.23.0 audit: one check (or more) for every fix; all of it on synthetic sound. Fails on 1.22.0.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Nimbus/Source plugins/console/Nimbus/tests/t_audit.cpp
#include "NimbusDsp.h"
#include <chrono>
#include <cstdio>
#include <functional>
#include <memory>
using namespace nmb;
static int fails = 0, total = 0;
static void check (bool ok, const char* w, double a = 0, double b = 0) { ++total; std::printf ("%s %s  (%.4g, %.4g)\n", ok ? "ok  " : "FAIL", w, a, b); if (! ok) ++fails; }
struct Rig
{
    std::unique_ptr<Dsp> d = std::make_unique<Dsp>(); float v[kNumParams]; double sr; int slots; long t = 0; double out[8] = {};
    Rig (double s = 48000, int sl = 2) : sr (s), slots (sl) { d->prepare (sr); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pMix] = 100; v[pReverb] = 0; v[pCeiling] = 0; v[pScatter] = 0; v[pSpread] = 0; v[pTexture] = 0; }
    void set (std::initializer_list<std::pair<int, float>> l) { for (auto& k : l) v[k.first] = k.second; d->setParams (v); }
    using Fn = std::function<double (double)>;
    std::vector<double> run (double secs, const Fn& l, const Fn& r, int ch = 0) { std::vector<double> o ((size_t) (secs * sr)); for (auto& y : o) { const double x = t++ / sr; double in[8] = { l (x), r (x) }; d->processMulti (in, slots, out); y = out[ch]; } return o; }
    std::vector<double> run (double secs, const Fn& l, int ch = 0) { return run (secs, l, l, ch); }
};
static Rig::Fn tone (double f, double a = 0.3) { return [=] (double t) { return a * std::sin (6.283185307179586 * f * t); }; }
static double rms (const std::vector<double>& x, size_t a = 0, size_t b = 0) { if (! b) b = x.size(); double e = 0; for (size_t i = a; i < b; ++i) e += x[i] * x[i]; return std::sqrt (e / (double) std::max<size_t> (1, b - a)); }
static double peak (const std::vector<double>& x) { double p = 0; for (double y : x) p = std::max (p, std::abs (y)); return p; }
static double db (double x) { return 20 * std::log10 (x + 1e-12); }
static double bend (const std::vector<double>& x) { double m = 0; for (size_t i = 3; i < x.size(); ++i) m = std::max (m, std::abs (x[i] - 3 * x[i - 1] + 3 * x[i - 2] - x[i - 3])); return m; }       // a click: the largest third difference
// what is above 2 kHz (a steep high-pass, its start left out)
static double high (const std::vector<double>& x) { std::vector<double> y; sk::Biquad h[4]; for (auto& b : h) b.highpass (48000, 2000); for (double v : x) { for (auto& b : h) v = b.process (v); y.push_back (v); } return rms (y, 2000); }
// the level of one frequency
static double at (const std::vector<double>& x, double f, double sr) { double c = 0, s = 0; for (size_t i = 0; i < x.size(); ++i) { const double w = 0.5 - 0.5 * std::cos (6.283185307179586 * (double) i / (double) x.size()); c += w * x[i] * std::cos (6.283185307179586 * f * (double) i / sr); s += w * x[i] * std::sin (6.283185307179586 * f * (double) i / sr); } return 4 * std::sqrt (c * c + s * s) / (double) x.size(); }

int main()
{
    // 1. mono in: both sides of the stereo output
    { Rig r (48000, 1); r.set ({}); auto a = r.run (1, tone (300), 1); check (rms (a, 24000) > 0.05, "mono input: the right side plays", rms (a, 24000)); }
    // 2. grains that would cross the write head: 9 s of 3 kHz, then 2.5 s of 200 Hz, a 1 s Quality: no 3 kHz may be left
    {
        auto two = [] (double t) { return 0.3 * std::sin (6.283185307179586 * (t < 7.0 ? 3000.0 : 200.0) * t); };
        struct C { const char* n; std::initializer_list<std::pair<int, float>> p; bool frz; };
        const C cs[] = { { "Stretch, Position 0, Pitch +12: no sound from 8 s ago", { { pMode, 1 }, { pPosition, 0 }, { pPitch, 12 }, { pDensity, 50 } }, false },
                         { "Stretch frozen, Position 0, Pitch +24", { { pMode, 1 }, { pPosition, 0 }, { pPitch, 24 }, { pDensity, 50 } }, true },
                         { "Looping Delay frozen, Pitch +12, Size 60", { { pMode, 2 }, { pPosition, 0 }, { pPitch, 12 }, { pSize, 60 } }, true } };
        for (auto& c : cs)
        {
            Rig r; r.set (c.p); r.run (9.3, two); if (c.frz) r.set ({ { pFreeze, 1 } });
            r.run (0.4, two); auto o = r.run (1.6, two); const double hi = high (o); check (hi < 0.003, c.n, db (hi), db (rms (o)));
        }
        // the 8 s Quality at Position 100, slow long grains: the write head runs over them
        for (int rev = 0; rev < 2; ++rev)
        {
            Rig r; r.set ({ { pQuality, 6 }, { pPosition, 100 }, { pSize, 100 }, { pPitch, rev ? 0.0f : -24.0f }, { pDensity, 90 }, { pReverse, rev ? 100.0f : 0.0f } }); auto lf = tone (110);
            r.run (9.5, lf); auto o = r.run (4, lf); check (bend (o) < 1.5e-3, rev ? "8 s Quality, Position 100, reversed: no click" : "8 s Quality, Position 100, Pitch -24, Size 100: no click", bend (o) * 1e3);
        }
        // Delay Glide with Pitch up: the bend must not push the grain past the newest sample
        { Rig r; r.set ({ { pMode, 2 }, { pPitch, 12 }, { pPosition, 100 }, { pSize, 100 }, { pDelGlide, 300 } }); r.run (9.3, two); r.set ({ { pPosition, 0 } }); auto o = r.run (1.5, two); const double hi = high (o); check (hi < 0.003 && bend (o) < 0.02, "Delay Glide down with Pitch +12: no old sound, no click", db (hi), bend (o)); }
    }
    // 3. a change of mode: no burst, no click, no long silence, in every direction, with and without Clouds Texture
    {
        double burst = -99, click = 0, hole = 0;
        for (int ct = 0; ct < 2; ++ct) for (int a = 0; a < 4; ++a) for (int b = 0; b < 4; ++b) if (a != b)
        {
            Rig r; r.set ({ { pMode, (float) a }, { pSize, 90 }, { pDensity, 95 }, { pPosition, 50 }, { pCloudsTex, (float) ct }, { pTexture, 40 } }); auto s = tone (110, 0.1);
            r.run (2.5, s); auto o1 = r.run (0.5, s); r.set ({ { pMode, (float) b } }); auto o2 = r.run (0.6, s); r.run (1.5, s); auto o3 = r.run (0.5, s);
            const double lv = std::max (peak (o1), peak (o3)); burst = std::max (burst, db (peak (o2) / lv)); click = std::max (click, bend (o2)); if (std::getenv ("V")) std::printf ("  %d %d %d %g\n", ct, a, b, bend (o2));
            hole = std::max (hole, db (rms (o3)) - db (rms (o2, 4800, 28000)));
        }
        check (burst < 6.0, "mode change (24 ways): no burst, dB over the steady peaks", burst);
        check (click < 0.006, "mode change: no click (largest third difference)", click);
        check (hole < 9.0, "mode change: the new mode is there within 0.1 s", hole);
    }
    // 4. waits: Density 0 to 100; a long frozen loop left; Freeze off in Looping Delay
    {
        double worst = 0; for (int k = 0; k < 6; ++k) { Rig r; r.set ({ { pSize, 100 }, { pDensity, 0 } }); r.run (3 + k * 1.7, tone (300)); r.set ({ { pDensity, 100 }, { pSize, 30 } }); r.run (0.2, tone (300)); int n0 = r.d->grainsSpawned(); r.run (0.3, tone (300)); worst = std::max (worst, r.d->grainsSpawned() > n0 + 3 ? 0.0 : 1.0); }
        check (worst < 0.5, "Density 0 to 100: grains at once, not after a wait drawn at Density 0");
        auto two = [] (double t) { return 0.3 * std::sin (6.283185307179586 * (t < 5.0 ? 3000.0 : 200.0) * t); };
        Rig r; r.set ({ { pMode, 2 }, { pQuality, 5 }, { pSize, 90 }, { pPosition, 20 } }); r.run (4.5, two); r.set ({ { pFreeze, 1 } }); r.run (2, two); r.set ({ { pFreeze, 0 } }); r.run (0.6, two); auto o = r.run (0.4, two);
        check (at (o, 200, 48000) > 0.1 && at (o, 3000, 48000) < 0.01, "Looping Delay, Freeze off: the delay is back, the loop gone", db (at (o, 200, 48000)), db (at (o, 3000, 48000)));
    }
    // 5. a full cloud and a burst: voices are taken without a click
    { double w[2]; for (int k = 0; k < 2; ++k) { Rig r; auto s = tone (110, 0.3); r.set ({ { pSize, 100 }, { pDensity, 100 }, { pQuality, 6 }, { pChargeTime, 1 }, { pDischargeAuto, 0 }, { pDischarge, 100 }, { pTexture, 0 }, { pQuant, 1 } }); r.run (5, s); if (k) r.d->command (Dsp::cmdDischarge); auto o = r.run (0.3, s); w[k] = high (o); } check (w[1] < 1.0e-4, "a full charge released into a full cloud: no click (above 2 kHz; before, after)", db (w[0]), db (w[1])); }
    // 6. Freeze On Beat / Bar in blocks whose edges are the beats; a jumping playhead
    {
        int miss = 0, tries = 0;
        for (double bpm : { 120.0, 100.0, 150.0, 90.0, 75.0 }) for (int q = 1; q < 3; ++q) for (int bl : { 480, 1000, 2000 })
        {
            Rig r; r.set ({ { pFreezeQ, (float) q } }); const double bps = bpm / 60 / 48000, b = q == 1 ? 1 : 4; long n = 0; double in[2] = { 0.1, 0.1 }; Dsp::View w; bool got = false; ++tries;
            auto block = [&] { r.d->setTransport (bpm, (double) n * bps, true); for (int i = 0; i < bl; ++i) r.d->processMulti (in, 2, r.out); n += bl; };
            while ((double) n * bps < 4.3) block(); r.set ({ { pFreeze, 1 } });
            const double due = (std::floor ((double) n * bps / b) + 1) * b; while ((double) n * bps < due + 0.2) block(); r.d->fillView (w); got = w.frozen; if (! got) ++miss;
        }
        check (miss == 0, "Freeze On Beat / Bar never misses the beat (missed, tries)", miss, tries);
        // a one-bar loop, and a jump into the middle of a beat
        Rig r; r.set ({ { pFreezeQ, 2 } }); double in[2] = { 0.1, 0.1 }; Dsp::View w; auto go = [&] (double ppq, int n) { r.d->setTransport (120, ppq, true); for (int i = 0; i < n; ++i) r.d->processMulti (in, 2, r.out); r.d->fillView (w); };
        for (int i = 0; i < 100; ++i) go (4 + i * 0.02, 480); r.set ({ { pFreeze, 1 } }); go (6, 480); go (13.5, 480); const bool early = w.frozen; go (4.0, 480); check (! early && w.frozen, "Freeze On Bar: a jump into a beat waits, a loop back to a bar's start holds", early, w.frozen);
    }
    // 7. a change of Quality: no click (left and right differ), in Granular and Spectral
    {
        double w = 0; for (int m : { 0, 3 }) for (int q : { 1, 4 }) { Rig r; r.set ({ { pMode, (float) m }, { pQuality, q == 1 ? 4.0f : 1.0f }, { pDensity, 90 }, { pSize, 70 } }); auto a = tone (110), b = tone (137, 0.2); r.run (3, a, b, 1); auto o1 = r.run (0.5, a, b, 1); r.set ({ { pQuality, (float) q } }); auto o2 = r.run (2.5, a, b, 1); w = std::max (w, bend (o2)); }
        check (w < 0.003, "Quality stereo / mono: no click (largest third difference)", w);
    }
    // 8. the end of a freeze leaves no click in the buffer
    { double w = 0; for (double hold : { 1.0021, 0.0033 }) { Rig r; auto s = tone (110); r.set ({ { pDensity, 90 }, { pPosition, 40 }, { pSize, 30 } }); r.run (2, s); auto o1 = r.run (0.3, s); r.set ({ { pFreeze, 1 } }); r.run (hold, s); r.set ({ { pFreeze, 0 } }); auto o2 = r.run (1, s); w = std::max (w, bend (o2)); } check (w < 0.006, "Freeze off: the recording joins without a click", w); }
    // 8b. Feedback 85 % dies away in the surround room too, as in stereo (at 100 % the delay may hold: it is soft-clipped)
    { double e[2]; for (int k = 0; k < 2; ++k) { Rig r (48000, k ? 8 : 2); r.set ({ { pMode, 2 }, { pFeedback, 85 }, { pPosition, 30 }, { pOutput, -24 } }); sk::Rng g; g.seed (3); double a = 0, b = 0, in[8] = {}; for (int i = 0; i < 48000 * 20; ++i) { in[0] = in[1] = i < 48000 ? 0.5 * g.bip() : 0.0; r.d->processMulti (in, k ? 8 : 2, r.out); double q = 0; for (double x : r.out) q += x * x; if (i >= 48000 && i < 96000) a += q; if (i >= 48000 * 19) b += q; } e[k] = 10 * std::log10 (b / a + 1e-20); } check (e[1] < -20, "Looping Delay, Feedback 85 on 7.1: dies away (dB in 18 s; stereo)", e[1], e[0]); }
    // 9. toggles: Fold, Clouds Texture, Pre-Delay, Placement
    {
        auto s = tone (110);
        auto ratio = [&] (int slots, std::initializer_list<std::pair<int, float>> base, std::initializer_list<std::pair<int, float>> ch, int out) { Rig r (48000, slots); r.set (base); r.run (2.9023, s, out); r.set (ch); auto o2 = r.run (1.2, s, out); return bend (o2); };
        double a = ratio (2, { { pMode, 2 }, { pCloudsTex, 1 }, { pTexture, 30 }, { pDensity, 70 } }, { { pCloudsTex, 0 } }, 0), b = ratio (2, { { pMode, 2 }, { pTexture, 30 }, { pDensity, 70 } }, { { pCloudsTex, 1 } }, 0);
        check (a < 0.003 && b < 0.003, "Clouds Texture off / on: no click", a, b);
        a = ratio (6, { { pMode, 2 }, { pFold, 0 }, { pPosition, 20 } }, { { pFold, 1 } }, 0); check (a < 0.003, "Fold on: no click recorded", a);
        a = ratio (2, { { pReverb, 100 }, { pRevPre, 10 }, { pMode, 2 } }, { { pRevPre, 14.5f } }, 0); check (a < 0.003, "Pre-Delay change: no click", a);
        a = ratio (8, { { pReverb, 100 }, { pRvPlace, 0 }, { pMode, 2 } }, { { pRvPlace, 2 } }, 4); check (a < 0.003, "Reverb Placement change: no click", a);
        a = ratio (8, { { pMode, 3 }, { pDistance, 100 } }, { { pDistance, 20 } }, 4); check (a < 0.003, "Spectral in 7.1, Radius change: no click", a);
    }
    // 9b. ... and the diffuser and the filters work at once when they were on from the start
    { std::vector<double> o[2]; for (int i = 0; i < 2; ++i) { Rig r; r.set ({ { pMode, 2 }, { pCloudsTex, 1 }, { pTexture, 50 }, { pDensity, i ? 100.0f : 0.0f } }); o[i] = r.run (2, [] (double t) { return std::fmod (t, 0.25) < 0.0005 ? 0.5 : 0.0; }); } check (peak (o[1]) < 0.7 * peak (o[0]) && peak (o[1]) > 0.01, "Clouds Texture: Density smears a click (peak dry, smeared)", peak (o[0]), peak (o[1])); }
    // 10. one broken input sample is gone after a while
    for (double big : { 1.0e6, 1.0e30 }) { double l[2]; for (int k = 0; k < 2; ++k) { Rig r; auto s = tone (300, 0.1); r.set ({ { pReverb, 60 }, { pMix, 50 }, { pFeedback, 30 } }); r.run (2, s); r.d->process (k ? big : 0.0, k ? big : 0.0, r.out); r.run (9, s); l[k] = rms (r.run (0.5, s)); } check (std::abs (db (l[1] / l[0])) < 1.0, "one huge input sample: 9 s later the level is what it would have been (dB)", db (l[1] / l[0]), big); }
    // 11. the same at every sample rate
    {
        auto walk = [] (double sr) { double e = 0; long n = 0; Rig r (sr); r.set ({ { pWkDepth, 100 }, { pWkSpeed, 100 }, { pWkTgt, 0 }, { pDensity, 0 }, { pSize, 0 } }); Dsp::View w; double in[2] = {}; const int st = (int) (sr / 50); for (int i = 0; i < 50 * 80; ++i) { for (int k = 0; k < st; ++k) r.d->processMulti (in, 2, r.out); r.d->fillView (w); e += w.walk * w.walk; ++n; } return std::sqrt (e / (double) n); };
        const double a = walk (48000), b = walk (192000); check (std::abs (b / a - 1) < 0.25, "the Walk goes as far at 192 kHz as at 48 kHz", a, b);
        auto tex = [] (double sr) { Rig r (sr); r.set ({ { pMode, 2 }, { pCloudsTex, 1 }, { pTexture, 25 }, { pDensity, 0 } }); auto s = [] (double t) { return 0.15 * std::sin (6.283185307179586 * 200 * t) + 0.15 * std::sin (6.283185307179586 * 2000 * t); }; r.run (2, s); auto o = r.run (1, s); return db (at (o, 2000, sr) / at (o, 200, sr)); };
        const double c = tex (48000), d = tex (96000); check (std::abs (c - d) < 1.0, "Clouds Texture closes to the same frequency at 96 kHz (2 kHz over 200 Hz, dB)", c, d);
        auto smear = [] (double sr) { Rig r (sr); r.set ({ { pMode, 3 }, { pSize, 100 }, { pDensity, 100 }, { pPosition, 0 } }); auto s = [] (double t) { return t < 2 ? 0.3 * std::sin (6.283185307179586 * 1500 * t) : 0.0; }; r.run (2.0, s); auto a1 = r.run (0.1, s); r.run (0.1, s); auto a2 = r.run (0.1, s); return db (rms (a2) / rms (a1)); };
        const double e = smear (48000), f = smear (96000); check (std::abs (e - f) < 2.5, "Spectral, Size 100: the smear lasts as long at 96 kHz (dB in 0.2 s)", e, f);
    }
    // 12. tempo: fast and slow songs, On Play then Sync
    {
        auto count = [] (double bpm) { Rig r; r.set ({ { pRhMode, 1 }, { pRhLen, 0 }, { pRhRate, 4 }, { pRhSteps, 4 }, { pRhPulses, 4 }, { pSize, 0 } }); double in[2] = {}; for (int b = 0; b < 1000; ++b) { r.d->setTransport (bpm, b * 480.0 * bpm / 60 / 48000, true); for (int i = 0; i < 480; ++i) r.d->processMulti (in, 2, r.out); } return r.d->grainsSpawned(); };
        const int a = count (480), b = count (15); check (std::abs (a - 80) <= 1 && std::abs (b - 3) <= 1, "Rhythm at 480 and 15 bpm: 80 and 3 beats in 10 s", a, b);
        Rig r; r.set ({ { pRhMode, 3 }, { pRhLen, 0 }, { pRhRate, 4 }, { pRhSteps, 4 }, { pRhPulses, 4 }, { pSize, 0 } }); double in[2] = {}; std::vector<double> hit;
        for (int bl = 0; bl < 300; ++bl) { if (bl == 200) r.set ({ { pRhMode, 1 } }); const double p0 = 0.5 + bl * 0.02; r.d->setTransport (120, p0, true); for (int i = 0; i < 480; ++i) { const int n = r.d->grainsSpawned(); r.d->processMulti (in, 2, r.out); if (r.d->grainsSpawned() > n && bl > 205) hit.push_back (p0 + i / 24000.0); } }
        double off = 0; for (double h : hit) off = std::max (off, std::abs (h - std::round (h))); check (! hit.empty() && off < 0.01, "On Play, then Sync: on the song's beats", off, (double) hit.size());
    }
    // 13. a second prepare() renders the same as the first
    { Rig r; auto s = tone (200); auto go = [&] { r.set ({ { pL1Depth, 60 }, { pL1Shape, 4 }, { pJitter, 50 }, { pScatter, 50 }, { pFreezeQ, 1 }, { pFreeze, 1 } }); r.t = 0; return r.run (1.5, s); }; auto a = go(); r.d->prepare (48000); auto b = go(); check (a == b, "prepare() again: the same render"); }
    // 14. Room Size: 180 % and 200 % are different rooms on the right
    { std::vector<double> o[2]; for (int i = 0; i < 2; ++i) { Rig r; r.set ({ { pReverb, 100 }, { pRevSize, i ? 200.0f : 193.0f }, { pMode, 2 }, { pRevMod, 0 } }); o[i] = r.run (1.5, [] (double t) { return t < 0.01 ? 0.5 : 0.0; }); } double e = 0; for (size_t i = 0; i < o[0].size(); ++i) e = std::max (e, std::abs (o[0][i] - o[1][i])); check (e > 1e-4, "Room Size still moves near 200 %", e); }
    // 15. stress: every mode, layout and rate, random settings and changes: finite, under the ceiling
    {
        sk::Rng g; g.seed (11); bool ok = true; double over = 0; auto ns = [&] (double) { return g.bip(); };
        for (int k = 0; k < 60; ++k)
        {
            static const double srs[5] = { 44100, 48000, 88200, 96000, 192000 }; static const int sls[4] = { 1, 2, 6, 8 };
            Rig r (srs[k % 5], sls[k % 4]);
            for (int e = 0; e < 8; ++e) { for (int i = 0; i < kNumParams; ++i) if (g.uni() < 0.4) { const auto& q = kParams[i]; r.v[i] = q.kind == 2 ? (float) g.below (q.numChoices) : (q.kind == 1 ? (float) g.below (2) : (g.uni() < 0.5 ? (g.uni() < 0.5 ? q.lo : q.hi) : (float) g.range (q.lo, q.hi))); } r.set ({}); r.d->setTransport (g.range (0, 600), g.range (0, 50), g.uni() < 0.6); if (g.uni() < 0.3) r.d->command (1 + g.below (2)); for (int c = 0; c < 2; ++c) { auto o = r.run (0.03, ns, g.below (8)); for (double y : o) if (! std::isfinite (y)) ok = false; over = std::max (over, peak (o) - sk::dbToLin (r.v[pCeiling])); } }
        }
        check (ok && over < 1e-6, "random settings, layouts and rates: finite and under the ceiling", over);
    }
    std::printf ("\n%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}
