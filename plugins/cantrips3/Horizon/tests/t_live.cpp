// Horizon live, offline: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Horizon/Source plugins/cantrips3/Horizon/tests/t_live.cpp
// Run it with a number (0 to 6) for one part alone. Generated sounds: they show that it is exact and clean, not that it sounds good.
#include "HorizonDsp.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
using namespace hzn;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (! (c)) { ++fails; std::printf ("  FAIL line %d: ", __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
static const double SR = 48000.0;
using V = std::vector<float>;
static double db (double e) { return 10.0 * std::log10 (e + 1e-15); }

enum { sMusic, sVoice, sEngine, sHits, sNoise, kKinds };
static V make (int kind, double secs, double sr = SR, double every = 0.5)
{
    V v ((size_t) (secs * sr)); sk::Rng r; r.seed (77u + (unsigned) kind); sk::Biquad f1, f2; f1.bandpass (sr, 600, 6); f2.bandpass (sr, 1500, 9); double ph = 0, lp = 0;
    for (size_t i = 0; i < v.size(); ++i)
    {
        const double t = (double) i / sr, tb = std::fmod (t, every); double x = 0;
        switch (kind)
        {
            case sMusic: x = 0.4 * std::sin (sk::twoPi * (50 * tb - 3.0 * std::exp (-tb * 40))) * std::exp (-tb * 8) + 0.05 * r.bip() * std::exp (-std::fmod (t, every / 2) * 60); for (double f : { 220., 277.2, 329.6, 110. }) x += 0.05 * std::sin (sk::twoPi * f * t) + 0.02 * std::sin (sk::twoPi * 3 * f * t); break;
            case sVoice: { const double w = std::fmod (t, 0.83); ph += (125 + 9 * std::sin (5 * t)) / sr; const double q = ph - std::floor (ph) < 0.1 ? 1.0 : -0.11; x = (f1.process (q) + 0.6 * f2.process (q)) * 0.5 * (w < 0.6 ? std::sin (sk::pi * w / 0.6) : 0.0); break; }
            case sEngine: ph += (60 + 15 * std::sin (0.8 * t)) / sr; lp += 0.05 * (r.bip() - lp); x = 0.3 * (std::exp (-(ph - std::floor (ph)) * 6) - 0.17) + 0.4 * lp; break;
            case sHits: x = 0.7 * std::sin (sk::twoPi * 180 * tb) * std::exp (-tb * 22) + 0.2 * r.bip() * std::exp (-tb * 30); break;
            default: x = 0.2 * r.bip();
        }
        v[i] = (float) x;
    }
    return v;
}
struct Run
{   // the engine as a host runs it: blocks, a song position, settings read at the start of a block
    std::unique_ptr<Dsp> d = std::make_unique<Dsp>(); std::vector<float> p; double sr, bpm = 120.0, ppq = 0.0; bool play = true; int block = 256; long long n = 0;
    std::function<void (long long, Run&)> each;         // before every block
    std::function<void (long long, Run&)> at;           // before every sample (MIDI)
    explicit Run (double rate = SR, int mask = 3) : sr (rate) { for (auto& i : kParams) p.push_back (i.def); d->prepare (sr); d->setLayoutMask (mask); d->regenerate (5); }
    void go (const V& x, V& L, V& R)
    {
        L.assign (x.size(), 0); R = L; double out[8];
        for (size_t i = 0; i < x.size(); ++i, ++n)
        {
            if ((i % (size_t) block) == 0) { if (each) each ((long long) i, *this); d->setTransport (bpm, ppq, play); d->setParams (p.data()); }
            if (at) at ((long long) i, *this);
            d->process (x[i], x[i], out); L[i] = (float) out[0]; R[i] = (float) out[1];
            if (play) ppq += bpm / 60.0 / sr;
        }
    }
};
static void bare (std::vector<float>& p) { p[pLens] = 0; p[pDisc] = 0; p[pDecay] = 0; p[pSub] = 0; }   // a fall that leaves nothing after the horizon
static double turn (const V& x, long long i) { return std::abs ((double) x[(size_t) i + 1] - 2.0 * x[(size_t) i] + x[(size_t) i - 1]); }
// the sharpest turn just after a moment, against the track's own around it and what was heard in the 0.1 s before it (about 1 = no click)
static double sharp (const V& o, const V& x, long long at, int w) { double ref = 1e-4, a = 0; for (long long i = at - 1440; i < at + w; ++i) ref = std::max (ref, turn (x, i)); for (long long i = at - 4800; i < at - 3; ++i) ref = std::max (ref, turn (o, i)); for (long long i = at - 2; i < at + w; ++i) a = std::max (a, turn (o, i)); return a / ref; }
static double worst (const V& a, const V& b, double t0, double t1, double sr = SR) { double e = 0; for (size_t i = (size_t) (t0 * sr); i < (size_t) (t1 * sr) && i < a.size(); ++i) e = std::max (e, (double) std::abs (a[i] - b[i])); return e; }
// the first moment after t0 from which the output is the track again (needs a bare fall)
static double backAt (const V& o, const V& x, double t0, double sr = SR) { long long i = (long long) o.size() - 1; while (i > (long long) (t0 * sr) && std::abs (o[(size_t) i] - x[(size_t) i]) < 1e-7) --i; return (double) (i + 1) / sr; }

static void rest()
{
    std::printf ("at rest, and every layout\n");
    for (int mask : { 1, 3, 8, 0x33, 0x37, 0x3f, 0xff })
    {
        auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setLayoutMask (mask); std::vector<float> p; for (auto& i : kParams) p.push_back (i.def); d->setParams (p.data()); d->setOutput (mask > 8 ? sk::OutMode::surround71 : sk::OutMode::stereo, 0);
        sk::Rng r; r.seed (1); double x[8], y[8], e = 0; const bool two = mask < 4 || mask == 8; std::array<double, 8> en {}, tr {};
        p[pLength] = 2; p[pDisc] = 90; bool fin = true;
        for (int i = 0; i < 4 * 48000; ++i)
        {
            for (int c = 0; c < 8; ++c) x[c] = (mask == 1 || mask == 8) ? (c < 2 ? (c == 0 ? 0.3 * r.bip() : x[0]) : 0.0) : (mask >> c & 1) ? 0.3 * r.bip() : 0.0;
            if (i == 48000) { p[pFall] = 1; d->setParams (p.data()); }
            d->processMulti (x, two ? 2 : mask == 0xff ? 8 : 6, y);
            for (int c = 0; c < 8; ++c) { if (i < 48000) e = std::max (e, std::abs (y[c] - x[c])); if (! std::isfinite (y[c])) fin = false; if (i > 96000 && i < 3 * 48000) { en[(size_t) c] += y[c] * y[c] / 48000; tr[(size_t) c] += x[c] * x[c] / 48000; } }
        }
        CHECK (e == 0.0, "layout %02x: at rest it differs by %g", mask, e); CHECK (fin, "layout %02x: not finite", mask);
        for (int c = 0; c < 8; ++c) { const bool has = two ? c < 2 : (mask >> c & 1) != 0; CHECK (has ? en[(size_t) c] > 1e-6 : en[(size_t) c] == 0.0, "layout %02x speaker %d: %g while it falls", mask, c, en[(size_t) c]); }
    }
    {   // a surround track into two speakers: folded as the kit folds it for every plugin
        auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setLayoutMask (0xff); d->setOutput (sk::OutMode::stereo, 0); double x[8] = { .1, .2, .3, .4, .5, .6, .7, .8 }, y[8]; d->processMulti (x, 8, y);
        CHECK (std::abs (y[0] - (0.07 + 0.15 + 0.25 + 0.28)) < 1e-12 && std::abs (y[1] - (0.14 + 0.15 + 0.30 + 0.32)) < 1e-12 && y[2] == 0.0, "fold %g %g", y[0], y[1]);
    }
}
static void joins()
{
    std::printf ("joins\n");
    for (int k = 0; k < kKinds; ++k)
    {
        const V s = make (k, 7); double w = 0;
        for (int i = 0; i < 20; ++i)
        {
            const double t = 1 + i * 0.23 + 0.0137 * (i % 7); const V x (s.begin(), s.begin() + (long) ((t + 0.15) * SR)); Run r; const auto& q = presets()[(size_t) i % 10]; r.p = sk::presetValues (q, kParams, kNumParams); r.p[pMidi] = 1; V L, R;
            r.at = [&] (long long j, Run& u) { if (j == (long long) (t * SR)) u.d->midiEvent (1, 1, 60, 100); }; r.go (x, L, R); w = std::max (w, sharp (L, s, (long long) (t * SR), 480));
        }
        CHECK (w < 1.3, "sound %d: the start is %.2f times as sharp as the track", k, w);
    }
    const V s = make (sMusic, 14); V L, R; double w = 0;
    { Run r; r.p[pMidi] = 1; r.p[pLength] = 4; const double ts[] = { 3, 4.7, 4.76, 4.8, 4.9, 5.0, 5.9 }; r.at = [&] (long long j, Run& u) { for (double t : ts) if (j == (long long) (t * SR)) u.d->midiEvent (1, 1, 60, 100); }; r.go (s, L, R); for (double t : ts) w = std::max (w, sharp (L, s, (long long) (t * SR), 1200)); }
    CHECK (w < 1.6, "a new note while it falls: %.2f", w);
    w = 0; for (double tap : { 0.005, 0.02, 0.05, 0.08, 0.15, 1.2 }) { Run r; r.p[pMidi] = 1; r.p[pBack] = bReleased; r.at = [&] (long long j, Run& u) { if (j == 144000) u.d->midiEvent (1, 1, 60, 100); if (j == 144000 + (long long) (tap * SR)) u.d->midiEvent (2, 1, 60, 0); }; r.go (s, L, R); w = std::max (w, sharp (L, s, 144000 + (long long) (tap * SR), 1200)); }
    CHECK (w < 1.6, "let go early: %.2f", w);
    V tone (48000 * 5); for (size_t i = 0; i < tone.size(); ++i) tone[i] = (float) (0.4 * std::sin (sk::twoPi * 220 * i / SR));
    double bump = -99; for (double tap : { 0.005, 0.02, 0.05, 0.08, 0.15 }) { Run r; r.p[pMidi] = 1; r.p[pBack] = bReleased; r.at = [&] (long long j, Run& u) { if (j == 96000) u.d->midiEvent (1, 1, 60, 100); if (j == 96000 + (long long) (tap * SR)) u.d->midiEvent (2, 1, 60, 0); }; r.go (tone, L, R); for (int i = 96000; i < 110000; i += 218) { double e = 0; for (int k = 0; k < 436; ++k) e += L[(size_t) (i + k)] * L[(size_t) (i + k)]; bump = std::max (bump, db (e / 436 / 0.08)); } }
    std::printf ("  short taps on a tone: loudest bump %.1f dB\n", bump); CHECK (bump < 2.0, "bump %.1f dB", bump);
}
static void landing()
{
    std::printf ("the horizon and the beat\n");
    const V s = make (sNoise, 14); V L, R;
    for (int block : { 32, 256, 1024 })
        for (int choice : { 0, 1, 2, 3 })
        {   // Fall turned on a little late or early: in beats it is back on the beat all the same
            static const int beats[4] = { 0, 4, 6, 8 };
            for (double t : { 1.98, 2.0, 2.06 })
            {
                Run r; r.block = block; bare (r.p); r.p[pLength] = 3; r.p[pFallBeats] = (float) choice; double start = 0;
                r.each = [&] (long long j, Run& u) { if (j >= (long long) (t * SR) && u.p[pFall] < 0.5f) { u.p[pFall] = 1; start = j / SR; } }; r.go (s, L, R);
                const double b = backAt (L, s, 2.5), want = choice == 0 ? start + 3 : 2.0 + beats[choice] * 0.5;
                CHECK (std::abs (b - want) < 1.6 / SR, "block %d, %s from %.3f: back at %.5f, not %.5f", block, kBeatNames[choice], t, b, want);
            }
        }
    {   // a tempo ramp, and a loop
        Run r; bare (r.p); r.p[pFallBeats] = 5; r.block = 64; r.bpm = 120; double landed = -1; const double b0 = 4; r.each = [&] (long long, Run& u) { u.bpm = 120 + 3.0 * std::max (0.0, u.ppq - b0); if (u.ppq >= b0) u.p[pFall] = 1; };
        r.at = [&] (long long, Run& u) { Dsp::View v; if (landed < 0 && u.ppq > 5) { u.d->fillView (v); if (! v.falling) landed = u.ppq; } }; r.go (s, L, R);
        CHECK (std::abs (landed - (b0 + 16)) < 0.02, "a tempo ramp: landed on beat %.3f", landed);
        Run q; bare (q.p); q.p[pFallBeats] = 3; q.block = 64; double wrapped = 0; q.each = [&] (long long, Run& u) { if (u.ppq >= 8) { u.ppq -= 4; wrapped += 4; } if (u.ppq + wrapped >= 6) u.p[pFall] = 1; }; q.go (s, L, R);
        const double b = backAt (L, s, 4.0); CHECK (std::abs (b * 2 - 14) < 0.01, "over a loop: back on beat %.3f of 14", b * 2);
        Run f; bare (f.p); f.p[pFallBeats] = 5; f.block = 64; bool gone = false; f.each = [&] (long long, Run& u) { if (u.ppq >= 4) u.p[pFall] = 1; if (! gone && u.ppq >= 8) { u.ppq = 20.37; gone = true; } }; f.go (s, L, R); { const double at = backAt (L, s, 5.0), beat = 20.37 + (at - 4.0) * 2; CHECK (std::abs (beat - std::floor (beat + 0.5)) < 0.01, "after a jump of 12.37 beats: back on beat %.3f", beat); }
        Run g; bare (g.p); g.p[pFallBeats] = 3; g.each = [] (long long j, Run& u) { u.ppq = 0; if (j >= 96000) u.p[pFall] = 1; }; g.go (s, L, R); { const double at = backAt (L, s, 2.5); CHECK (std::abs (at - 6) < 0.01, "a host without a song position: back at %.3f", at); }
        double be; CHECK (std::abs (Live::secondsFor (Settings::from (q.p.data()), 120, &be) - 4) < 1e-9 && be == 8, "8 beats"); Settings z; z.beats = 7; CHECK (Live::secondsFor (z, 60, &be) == 24.0 && be == 24, "32 beats at 60 are %g", be);
    }
    {   // block sizes, and twice the same
        const V m = make (sMusic, 12); auto run = [&] (int block, V& a) { Run r; r.block = block; r.p[pMidi] = 1; r.p[pFallBeats] = 3; V b; r.at = [] (long long j, Run& u) { if (j == 100001) u.d->midiEvent (1, 1, 60, 100); }; r.go (m, a, b); };
        V a, b, c; run (64, a); run (64, b); run (937, c); CHECK (a == b, "not the same twice"); CHECK (worst (a, c, 0, 12) < 1e-5, "another block size differs by %g", worst (a, c, 0, 12));
    }
}
static void ways()
{
    std::printf ("the ways back, the host and the window\n");
    V L, R; const V s = make (sNoise, 16), en = make (sEngine, 40);
    auto one = [&] (int back, bool click, double heldFor, const V& x, double secs = 4) { Run r; bare (r.p); r.p[pLength] = (float) secs; r.p[pBack] = (float) back; r.p[pAfter] = 1.0f; r.each = [=] (long long j, Run& u) { if (j == 96000) { if (click) u.d->command (cmdFall); else u.p[pFall] = 1; } if (j >= (long long) ((2 + heldFor) * SR / 256) * 256) u.p[pFall] = 0; }; r.go (x, L, R); return backAt (L, x, 2.0) - 2.0; };
    double t;
    t = one (bAtHorizon, false, 99, s); CHECK (std::abs (t - 4) < 0.001, "at the horizon, held: %.3f", t);
    t = one (bAtHorizon, false, 0.5, s); CHECK (std::abs (t - 4) < 0.001, "at the horizon, let go: %.3f", t);
    t = one (bReleased, false, 1.0, s); CHECK (t > 0.99 && t < 1.06, "when released, early: %.3f", t);
    t = one (bReleased, false, 6.0, s); CHECK (t > 5.99 && t < 6.02, "when released, late: %.3f", t);
    t = one (bReleased, true, 0, s); CHECK (std::abs (t - 4) < 0.001, "a click with When released: %.3f", t);
    t = one (bNextSound, false, 0.1, en); CHECK (t > 4.9 && t < 6.0, "on the next sound, on an engine that never rests: %.3f", t);
    { V x = s; for (size_t i = (size_t) (6.1 * SR); i < (size_t) (6.5 * SR); ++i) x[i] = 0; t = one (bNextSound, false, 0.1, x); CHECK (t > 4.49 && t < 4.51, "on the next sound: %.3f", t); }
    {   // a second click brings it back; Stop; Play is a clean start; on before Play; MIDI off by default
        Run r; bare (r.p); r.each = [] (long long j, Run& u) { if (j == 96000 || j == 144128) u.d->command (cmdFall); }; r.go (s, L, R); t = backAt (L, s, 2.5); CHECK (t > 3.0 && t < 3.06, "a second click: back at %.3f", t);
        Run q; q.p[pAfter] = 12; q.each = [] (long long j, Run& u) { if (j == 96000) u.p[pFall] = 1; if (j == 48000 * 4) u.play = false; }; V x = s; for (size_t i = 4 * 48000; i < x.size(); ++i) x[i] = 0; q.go (x, L, R); CHECK (worst (L, x, 4.33, 16) == 0.0, "after Stop %g is left", worst (L, x, 4.33, 16));
        Run m; m.each = [] (long long j, Run& u) { if (j == 48000 / 256 * 256) { u.d->midiEvent (1, 1, 60, 100); } }; m.go (s, L, R); CHECK (worst (L, s, 0, 16) == 0.0, "a note while MIDI is off");
        Run o; bare (o.p); o.p[pLength] = 2; o.p[pFall] = 1; o.play = false; o.each = [] (long long j, Run& u) { u.play = j >= 4 * 48000; }; o.go (s, L, R); t = backAt (L, s, 4.0); CHECK (std::abs (t - 6) < 0.01, "on before Play: falls at Play and is back at %.3f", t);
        {   // Fall left on: it falls at every Play, also after a restart
            Run w; bare (w.p); w.p[pLength] = 2; w.p[pFall] = 1; const V c = make (sNoise, 4); for (int k = 0; k < 3; ++k) { w.each = [] (long long j, Run& u) { u.play = j >= 48128; }; if (k == 2) w.d->restart(); w.go (c, L, R); const double b = backAt (L, c, 0.5); CHECK (std::abs (b - (48128 / SR + 2)) < 0.001, "Fall on at Play, time %d: back at %.3f", k, b); }
        }
        {   // on the next sound, over a noise floor, without the repeat
            V c = make (sHits, 12); sk::Rng g; g.seed (4); for (size_t i = 0; i < c.size(); ++i) { if (i > (size_t) (5 * SR) && i < (size_t) (7.5 * SR)) c[i] = 0; c[i] += (float) (0.001 * g.bip()); }
            for (int lp = 0; lp < 2; ++lp) { Run w; bare (w.p); w.p[pLength] = 3; w.p[pLoop] = (float) lp; w.p[pBack] = bNextSound; w.p[pAfter] = 8; w.each = [] (long long j, Run& u) { u.p[pFall] = j > 143000 && j < 150000 ? 1.0f : 0.0f; }; w.go (c, L, R); const double b = backAt (L, c, 4); CHECK (std::abs (b - 7.5) < 0.02, "on the next sound over a noise floor (repeat %d): back at %.3f", lp, b); }
        }
        const V mu = make (sMusic, 6); auto song = [&] (Run& u, V& a) { V b; u.ppq = 0; u.n = 0; u.go (mu, a, b); }; Run z; z.p[pDecay] = 100; z.each = [] (long long j, Run& u) { u.play = j < 5 * 48000; u.p[pFall] = j > 48000 && j < 3 * 48000 ? 1.0f : 0.0f; }; V a, b; song (z, a); song (z, b); CHECK (a == b, "played twice from the start: differs by %g", worst (a, b, 0, 6));
        Run l; V c; l.p[pDecay] = 100; l.each = z.each; song (l, a); l.d->restart(); l.d->regenerate (5); song (l, c); CHECK (a == c, "Lock Randomness: differs by %g", worst (a, c, 0, 6));
    }
    {   // the kept sound lives through a restart, and auditions over the fall
        Run r; for (int i = 0; i < 24000; ++i) r.d->memAudio()[(size_t) i] = 0.3f * (float) std::sin (0.05 * i); r.d->memMeta()[0] = 24000; r.d->memorySwapped(); r.d->restart(); Dsp::View v; r.d->fillView (v); CHECK (v.hasSound, "the kept sound is gone after a restart");
        r.each = [] (long long j, Run& u) { if (j == 9600 / 256 * 256) u.d->command (cmdFall); if (j == 48128) u.d->command (cmdPlay); }; r.go (make (sNoise, 2), L, R); r.d->fillView (v); CHECK (v.playing && ! v.cut, "the audition does not take over");
    }
}
static void feed()
{
    std::printf ("what falls: loops, one hit, quiet tracks\n");
    // a fall that does not slow down (Pull 1) shows what is in the memory: the hits of a loop must not come twice
    for (double bpm : { 90., 100., 110., 120., 128., 140., 150., 174. })
        for (double off : { 0.0, 0.13, 0.31 })
        {
            const V x = make (sHits, 9, SR, 60 / bpm); Run r; bare (r.p); r.p[pPull] = 1; r.p[pRedshift] = 100; r.p[pDark] = 8000; r.p[pLength] = 6; r.p[pMidi] = 1; V L, R; const double t = 2 * 60 / bpm + 0.8 + off; r.at = [&] (long long j, Run& u) { if (j == (long long) (t * SR)) u.d->midiEvent (1, 1, 60, 100); }; r.go (x, L, R);
            double most = 0; for (double q = t + 0.3; q < t + 3.5; q += 0.02) { double a = 0, b = 0; for (int i = 0; i < 4800; ++i) { a = std::max (a, (double) std::abs (L[(size_t) (q * SR) + (size_t) i])); b = std::max (b, (double) std::abs (x[(size_t) (q * SR) + (size_t) i])); } most = std::max (most, a / (b + 0.02)); }
            CHECK (most < 1.25, "hits at %.0f BPM, from +%.2f s: %.2f times the track", bpm, off, most);
        }
    {   // one hit comes round again, or not
        V x (48000 * 9); const V h = make (sHits, 0.45); std::copy (h.begin(), h.end(), x.begin() + 48000); double e[2];
        for (int lp = 0; lp < 2; ++lp) { Run r; r.p[pLoop] = (float) lp; r.p[pSub] = 0; r.p[pMidi] = 1; r.at = [] (long long j, Run& u) { if (j == 48000) u.d->midiEvent (1, 1, 60, 100); }; V L, R; r.go (x, L, R); double a = 0; for (size_t i = 48000 * 4; i < 48000 * 8; ++i) a += L[i] * L[i]; e[lp] = db (a / (4 * 48000)); }
        std::printf ("  one hit, 3 to 7 s into the fall: %.1f dB repeating, %.1f dB once\n", e[1], e[0]); CHECK (e[1] > -40 && e[1] > e[0] + 10, "repeat");
    }
    {   // one hit in a 30 s fall that hardly slows: it goes on repeating, though the hit itself is long out of the memory
        V x (48000 * 32); const V h = make (sHits, 0.45); std::copy (h.begin(), h.end(), x.begin() + 48000); Run r; bare (r.p); r.p[pPull] = 1; r.p[pLength] = 30; r.p[pMidi] = 1; r.at = [] (long long j, Run& u) { if (j == 48000) u.d->midiEvent (1, 1, 60, 100); }; V L, R; r.go (x, L, R); double a = 0; for (size_t i = 48000 * 27; i < 48000 * 28; ++i) a += L[i] * L[i]; CHECK (db (a / 48000) > -50, "one hit, 26 s into a 30 s fall: %.1f dB", db (a / 48000));
        // and a song that slows down a lot does not leave the fall behind the memory
        const V e = make (sEngine, 60); Run q; bare (q.p); q.p[pPull] = 4; q.p[pFallBeats] = 7; q.p[pDark] = 8000; q.bpm = 64; q.each = [] (long long j, Run& u) { if (j >= 96000) u.p[pFall] = 1; if (j > 192000) u.bpm = 30; }; q.go (e, L, R); const double b = backAt (L, e, 5); CHECK (b < 36, "a song that slows down: the track is back at %.1f s", b);
    }
    for (double g : { 0.01, 0.0 })
    {   // a quiet track is not buried under the tidal note, and silence stays all but silent
        V x = make (sMusic, 11); for (auto& v : x) v *= (float) g; Run r; r.p = sk::presetValues (presets()[7], kParams, kNumParams); r.p[pLength] = 8; r.p[pMidi] = 1; r.at = [] (long long j, Run& u) { if (j == 96000) u.d->midiEvent (1, 1, 60, 100); }; V L, R; r.go (x, L, R); double a = 0, b = 0; for (size_t i = 48000 * 9; i < 48000 * 10; ++i) { a += L[i] * L[i]; b += x[i] * x[i]; }
        std::printf ("  Tidal Drone on a track at %.0f dB: its last second %.1f dB\n", db (b / 48000), db (a / 48000)); CHECK (db (a / 48000) < std::max (-65.0, db (b / 48000) + 12), "too loud");
    }
}
static void extremes()
{
    std::printf ("random settings, knobs that move, the longest falls\n");
    sk::Rng r; r.seed (5); double pk = 0; bool fin = true;
    for (int k = 0; k < 24; ++k)
    {
        const double sr = k % 3 == 0 ? 44100 : k % 3 == 1 ? 48000 : 96000; auto d = std::make_unique<Dsp>(); d->prepare (sr); d->setLayoutMask (k % 2 ? 3 : 0xff); d->setOutput (k % 2 ? sk::OutMode::stereo : sk::OutMode::surround71, 0);
        std::vector<float> p; auto dice = [&] { p.clear(); for (auto& i : kParams) p.push_back (r.chance (0.5) ? (r.chance (0.5) ? i.lo : i.hi) : (float) r.range (i.lo, i.hi)); p[pOutput] = 0; p[pMidi] = 1; p[pBack] = (float) r.below (3); }; dice(); double x[8], y[8];
        for (int i = 0; i < (int) (2 * sr); ++i) { if (i % 512 == 0) { if (r.chance (0.05)) dice(); d->setTransport (r.range (30, 250), i / sr, true); d->setParams (p.data()); if (r.chance (0.03)) d->command (cmdFall); } if (i == 4000 || r.uni() < 3e-5) d->midiEvent (1, 1, 60, 90); if (r.uni() < 3e-5) d->midiEvent (2, 1, 60, 0); for (auto& q : x) q = 0.5 * r.bip(); d->processMulti (x, k % 2 ? 2 : 8, y); for (double q : y) { if (! std::isfinite (q)) fin = false; pk = std::max (pk, std::abs (q)); } }
    }
    std::printf ("  loudest sample %.2f (the track's own is 0.50)\n", pk); CHECK (fin, "not finite"); CHECK (pk < 2.6, "peak %.2f", pk);
    const V s = make (sMusic, 34);
    for (float pull : { 1.0f, 2.2f, 4.0f }) { Run q; q.p[pLength] = 30; q.p[pPull] = pull; q.p[pMidi] = 1; q.at = [] (long long j, Run& u) { if (j == 48000) u.d->midiEvent (1, 1, 60, 100); }; V L, R; q.go (s, L, R); double lo = 0; for (int k = 2; k < 26; ++k) { double e = 0; for (int i = 0; i < 48000; ++i) e += L[(size_t) (48000 * k + i)] * L[(size_t) (48000 * k + i)]; lo = std::min (lo, db (e / 48000)); } CHECK (lo > -50, "30 s at Pull %.1f: a second at %.1f dB", pull, lo); }
    {   // a knob turned while it falls is heard, and does not click
        const V m = make (sEngine, 7); V a, b, R; for (int k = 0; k < 2; ++k) { Run q; q.p[pDisc] = 0; q.p[pDecay] = 0; q.p[pMidi] = 1; q.at = [] (long long j, Run& u) { if (j == 48000) u.d->midiEvent (1, 1, 60, 100); }; if (k) q.each = [] (long long j, Run& u) { if (j == 48000 * 4) { u.p[pDark] = 8000; u.p[pLens] = 100; u.p[pRedshift] = 0; } }; q.go (m, k ? b : a, R); }
        CHECK (worst (a, b, 0, 4) == 0.0 && worst (a, b, 4.2, 7) > 0.01, "the knobs are not followed"); CHECK (sharp (b, m, 48000 * 4, 2400) < 1.3, "a knob clicks: %.2f", sharp (b, m, 48000 * 4, 2400));
    }
}
static void cost()
{
    std::printf ("cost\n");
    for (int n : { 2, 8 }) for (double sr : { 48000., 96000. })
    {
        auto d = std::make_unique<Dsp>(); d->prepare (sr); d->setLayoutMask (n == 2 ? 3 : 0xff); d->setOutput (n == 2 ? sk::OutMode::stereo : sk::OutMode::surround71, 0); std::vector<float> p = sk::presetValues (presets()[4], kParams, kNumParams); p[pDecay] = 50; p[pMidi] = 1; d->setParams (p.data());
        std::vector<double> x (8 * 4096); sk::Rng r; r.seed (1); for (auto& v : x) v = 0.3 * r.bip(); double y[8]; std::vector<double> hits; long long at = 0;
        auto block = [&] { const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 64; ++i, ++at) d->processMulti (&x[(size_t) (8 * (at & 4095))], n, y); return std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() * sr / 64 * 100; };
        auto run = [&] (double secs) { std::vector<double> t; for (int b = 0; b < (int) (secs * sr / 64); ++b) t.push_back (block()); std::sort (t.begin(), t.end()); return t[t.size() / 2]; };
        const double idle = run (0.5); d->midiEvent (1, 1, 60, 90); const double one = run (1.0); for (int k = 0; k < 3; ++k) { d->midiEvent (1, 1, 60, 90); run (0.1); } const double three = run (0.5);
        for (int k = 0; k < 15; ++k) { run (0.05); d->midiEvent (1, 1, 60, 90); hits.push_back (block()); } std::sort (hits.begin(), hits.end());
        std::printf ("  %d speakers, %.0f Hz: at rest %.1f %%, one fall %.1f %%, three %.1f %%, the block of a trigger %.1f %% of its time\n", n, sr, idle, one, three, hits[hits.size() / 2]);
        CHECK (three < 45 && hits[hits.size() / 2] < 60, "too heavy");
    }
}
int main (int argc, char** argv)
{
    void (*const parts[]) () = { rest, joins, landing, ways, feed, extremes, cost };
    for (int i = 0; i < 7; ++i) if (argc < 2 || std::atoi (argv[1]) == i) parts[i]();
    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
