// Gurdy offline checks, through the kit's Dsp wrapper (GurdyDsp.h). Synthetic: MIDI, window events and a host
// clock are made up here. Checks: no NaN or runaway level, every instrument, pad and punch-in sounds, the same
// seed repeats exactly, host-locked steps land on the sixteenths (swing too), presets and the saved pattern come
// back, Lock Randomness (dsp = pristine) keeps the pattern, and CPU at 44.1, 48, 96 and 192 kHz.
// 0.2.0 adds a check for each fix of the 2026-12-12 audit (B1 to B11; "proto" runs the prototype's behaviour for a
// before figure where it helps) and for each new feature (damping, bend, wheel, pedal, record, patterns and chain,
// accents, the save format, the MIDI file, the stems).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Gurdy/Source plugins/instruments/Gurdy/tests/gurdy_test.cpp
#include "GurdyExport.h"
#include <numeric>
#include <chrono>
#include <cstdio>
#include <memory>

using namespace gdy;
using View = Dsp::View;

static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static std::vector<float> defaults()
{
    std::vector<float> v (kNumParams);
    for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def;
    return v;
}

struct Rig
{
    std::unique_ptr<Dsp> d = std::make_unique<Dsp>();
    std::vector<float> v = defaults();
    double sr; double bpm = 120, ppq = 0; bool playing = false;
    double peak = 0; long nonFinite = 0;
    std::vector<float> L;   // the left channel of everything played
    explicit Rig (double rate, unsigned seed = 7, bool proto = false) : sr (rate) { d->engine().proto = proto; d->prepare (sr); d->regenerate (seed); d->setParams (v.data()); }
    long t() const { return (long) L.size(); }
    // one host block of n samples; returns the block's peak
    double run (int n, std::vector<float>* rec = nullptr)
    {
        d->setTransport (bpm, ppq, playing); d->setParams (v.data());
        double pk = 0;
        for (int i = 0; i < n; ++i)
        {
            double o[8] = {};
            d->process (0, 0, o);
            for (int c = 0; c < 8; ++c) if (! std::isfinite (o[c])) ++nonFinite;
            pk = std::max ({ pk, std::abs (o[0]), std::abs (o[1]) });
            L.push_back ((float) o[0]);
            for (int c = 2; c < 8; ++c) if (o[c] != 0.0) ++nonFinite;   // L/R only
            if (rec) { rec->push_back ((float) o[0]); rec->push_back ((float) o[1]); }
        }
        if (playing) ppq += n * bpm / 60.0 / sr;
        peak = std::max (peak, pk);
        return pk;
    }
    double seconds (double s, std::vector<float>* rec = nullptr, int bs = 512) { double pk = 0; const long n = (long) (s * sr); for (long i = 0; i < n; i += bs) pk = std::max (pk, run ((int) std::min<long> (bs, n - i), rec)); return pk; }
    void midi (int type, int ch, int a, int b = 100) { d->midiEvent (type, ch, a, b); }
};

static double rmsOf (const std::vector<float>& x, long a, long b) { double s = 0; long n = 0; for (long i = std::max (0L, a); i < b && i < (long) x.size(); ++i) { s += (double) x[(size_t) i] * x[(size_t) i]; ++n; } return n ? std::sqrt (s / (double) n) : 0.0; }
static double meanOf (const std::vector<float>& x, long a, long b) { double s = 0; long n = 0; for (long i = std::max (0L, a); i < b && i < (long) x.size(); ++i) { s += x[(size_t) i]; ++n; } return n ? s / (double) n : 0.0; }
static double peakOf (const std::vector<float>& x, long a, long b) { double m = 0; for (long i = std::max (0L, a); i < b && i < (long) x.size(); ++i) m = std::max (m, (double) std::abs (x[(size_t) i])); return m; }
static double maxStep (const std::vector<float>& x, long a, long b) { double m = 0; for (long i = std::max (1L, a); i < std::min ((long) x.size(), b); ++i) m = std::max (m, std::abs ((double) x[(size_t) i] - x[(size_t) i - 1])); return m; }
static double maxD2 (const std::vector<float>& x, long a, long b) { double m = 0; for (long i = std::max (2L, a); i < std::min ((long) x.size(), b); ++i) m = std::max (m, std::abs ((double) x[(size_t) i] - 2.0 * x[(size_t) i - 1] + x[(size_t) i - 2])); return m; }
static double goertzel (const std::vector<float>& x, long a, long n, double sr, double f)
{
    const double w = 2 * PI * f / sr; double re = 0, im = 0;
    for (long i = 0; i < n; ++i) { const double win = 0.5 - 0.5 * std::cos (2 * PI * (double) i / (double) (n - 1)); re += x[(size_t) (a + i)] * win * std::cos (w * (double) i); im += x[(size_t) (a + i)] * win * std::sin (w * (double) i); }
    return std::sqrt (re * re + im * im);
}
// the fundamental near `expect` (autocorrelation with a parabolic peak)
static double f0Of (const std::vector<float>& x, long a, long n, double sr, double expect)
{
    std::vector<double> y (x.begin() + a, x.begin() + a + n); const double mu = std::accumulate (y.begin(), y.end(), 0.0) / (double) n; for (auto& v : y) v -= mu;
    const int lo = std::max (2, (int) std::floor (sr / (expect * 1.26))), hi = std::min ((int) n / 2, (int) std::ceil (sr / (expect / 1.26)));
    std::vector<double> r ((size_t) hi + 2, 0.0);
    for (int k = lo - 1; k <= hi + 1; ++k) { double sm = 0, e0 = 0, e1 = 0; for (long i = 0; i + k < n; ++i) { sm += y[(size_t) i] * y[(size_t) (i + k)]; e0 += y[(size_t) i] * y[(size_t) i]; e1 += y[(size_t) (i + k)] * y[(size_t) (i + k)]; } r[(size_t) k] = sm / std::sqrt (e0 * e1 + 1e-30); }
    int best = lo; for (int k = lo; k <= hi; ++k) if (r[(size_t) k] > r[(size_t) best]) best = k;
    const double a1 = r[(size_t) best - 1], b1 = r[(size_t) best], c1 = r[(size_t) best + 1], den = a1 - 2 * b1 + c1;
    return sr / ((double) best + (den != 0 ? 0.5 * (a1 - c1) / den : 0.0));
}
static double cents (double f, double ref) { return 1200.0 * std::log2 (f / ref); }
static int rSlapRow() { return 1; }   // the frame slap
static double midiHz (int m) { return 440.0 * std::pow (2.0, (m - 69) / 12.0); }
static void quiet (std::vector<float>& v) { v[pReverb] = 0; v[pEcho] = 0; v[pConsort] = 0; v[pDrive] = 0; v[pDrone] = 0; v[pPlay] = 0; }

int main()
{
    // 1) each instrument (MIDI, channel 1) sounds, stays finite and under 0 dBFS
    for (int inst = 0; inst < 8; ++inst)
    {
        Rig r (48000); r.v[pPlay] = 0; r.v[pInst] = (float) inst; r.v[pDrone] = 0;
        r.run (64);
        for (int n : { 50, 57, 62, 69 }) r.d->midiEvent (1, 1, n, 100);
        const double on = r.seconds (1.0);
        for (int n : { 50, 57, 62, 69 }) r.d->midiEvent (2, 1, n, 0);
        r.seconds (6.0);
        const double tail = r.run (512);
        std::printf ("%-12s peak %.3f, after release %.5f, voices left %d\n", kInstNames[inst], on, tail, r.d->engine().voiceCount());
        CHECK (on > 0.05, "%s is silent", kInstNames[inst]);
        CHECK (on < 1.0, "%s clips", kInstNames[inst]);
        CHECK (r.nonFinite == 0, "%s non-finite or off-channel output", kInstNames[inst]);
    }

    // 2) every pad (MIDI channel 10, notes 36..47) and the punch-ins (notes 24..31)
    {
        Rig r (44100); r.v[pPlay] = 0; r.v[pDrone] = 0;
        for (int p = 0; p < kKit; ++p)
        {
            r.d->midiEvent (1, 10, 36 + p, 110);
            const double pk = r.seconds (0.4);
            CHECK (pk > 0.02, "pad %s is silent (%.4f)", kKitNames[p], pk);
            r.seconds (1.6);
        }
        r.d->midiEvent (1, 1, 62, 100);
        for (int i = 0; i < kPunch; ++i)
        {
            r.d->midiEvent (1, 10, 24 + i, 100); r.seconds (0.3);
            View vw; r.d->fillView (vw);
            CHECK (vw.punch[i], "punch-in %s did not engage", kPunchNames[i]);
            r.d->midiEvent (2, 10, 24 + i, 0); r.seconds (0.2);
        }
        r.d->midiEvent (2, 1, 62, 0);
        CHECK (r.nonFinite == 0 && r.peak < 1.0, "kit: non-finite or clipping (peak %.3f)", r.peak);
        std::printf ("kit and punch-ins: peak %.3f\n", r.peak);
    }

    // 3) the same seed repeats exactly; another seed differs
    {
        auto take = [] (unsigned seed) { Rig r (48000, seed); r.playing = true; std::vector<float> o; r.seconds (4.0, &o); return o; };
        const auto a = take (11), b = take (11), c = take (12);
        CHECK (a == b, "same seed does not repeat");
        CHECK (a != c, "different seeds give the same render");
    }

    // 4) host-locked steps: each step lands within one 32-sample block of its sixteenth, with and without swing
    for (const double swing : { 0.0, 40.0 })
    {
        Rig r (48000); r.bpm = 100; r.playing = true; r.v[pSwing] = (float) swing;
        r.v[pInst] = 4;   // pattern steps are easy to see in View.step
        int last = -1; long n = 0, worst = 0, steps = 0;
        const double sw = swing / 100.0 * 0.6, sixteenth = 48000 * 60.0 / 100 / 4;
        while (n < (long) (48000 * 6))
        {
            r.run (64); n += 64;
            View vw; r.d->fillView (vw);
            if (vw.step != last && vw.step >= 0)
            {
                // where it should have started (from ppq 0), in samples
                const long k = steps; const long pair = k / 2;
                const double want = pair * 2 * sixteenth + ((k % 2) ? sixteenth * (1 + sw) : 0.0);
                worst = std::max (worst, std::abs ((long) want - (n - 64)));
                CHECK (vw.step == (int) (k % 16), "host step %d, expected %ld", vw.step, k % 16);
                last = vw.step; ++steps;
            }
        }
        std::printf ("host clock, swing %.0f%%: %ld steps, worst onset %ld samples from the grid (view polled every 64)\n", swing, steps, worst);
        CHECK (worst <= 96, "host step timing off by %ld samples", worst);
        CHECK (steps >= 39, "too few host steps (%ld)", steps);
    }

    // 5) stopping the host stops the pattern; Free run plays without it
    {
        Rig r (48000); r.playing = true; r.seconds (1.0);
        r.playing = false; r.seconds (0.2);
        View vw; r.d->fillView (vw); CHECK (! vw.running && vw.step < 0, "pattern kept running after the host stopped");
        r.v[pSync] = 1; r.seconds (0.5); r.d->fillView (vw); CHECK (vw.running && vw.step >= 0, "Free run does not play");
        r.v[pPlay] = 0; r.seconds (0.2); r.d->fillView (vw); CHECK (! vw.running, "Pattern On off does not stop it");
    }

    // 6) presets set the pattern; the session text brings it back; Lock Randomness keeps it
    {
        Rig r (48000);
        r.d->presetApplied (2); r.run (32);
        View vw; r.d->fillView (vw);
        CHECK (vw.bank.p[vw.bank.cur].mel[0] == 5 && vw.bank.p[vw.bank.cur].drums[0][3] == 1, "Tavern pattern not loaded");
        r.d->event (Dsp::evDrumCell, 11, 5, 1); r.d->event (Dsp::evMelCell, 7, -1, 0); r.run (32);
        const std::string saved = r.d->saveExtra();
        Rig q (48000);
        CHECK (q.d->loadExtra (saved), "loadExtra refused");
        CHECK (! q.d->loadExtra (saved), "a second loadExtra before the block should wait");
        q.run (32);
        View w2; q.d->fillView (w2);
        CHECK (w2.bank.p[w2.bank.cur].drums[11][5] == 1 && w2.bank.p[w2.bank.cur].mel[7] == -1 && w2.bank.p[w2.bank.cur].mel[0] == 5, "saved pattern did not come back");
        Dsp pristine; pristine.prepare (48000); pristine.regenerate (7);
        *q.d = pristine; q.run (32); q.d->fillView (w2);
        CHECK (w2.bank.p[w2.bank.cur].drums[11][5] == 1, "Lock Randomness restart lost the pattern");
        CHECK (q.d->engine().voiceCount() == 0 || w2.running, "restart left voices");
    }

    // 7) record: a pad hit while the pattern plays lands on the step
    {
        Rig r (48000); r.v[pSync] = 1; r.d->presetApplied (4); r.run (32);
        r.d->event (Dsp::evRecord, 1, 0, 0); r.seconds (0.3);
        r.d->event (Dsp::evDrum, 8, 0, 0); r.run (32);
        View vw; r.d->fillView (vw); int hits = 0; for (int s = 0; s < 16; ++s) hits += vw.bank.p[vw.bank.cur].drums[8][s];
        CHECK (hits == 1, "record wrote %d anvil steps, expected 1", hits);
    }

    // 8) voice cap: 60 held bell notes keep at most 32 voices
    {
        Rig r (48000); r.v[pPlay] = 0; r.v[pInst] = 7;
        for (int k = 0; k < 60; ++k) { r.d->midiEvent (1, 1, 40 + k, 90); r.run (64); }
        CHECK (r.d->engine().voiceCount() <= 32, "%d voices", r.d->engine().voiceCount());
        CHECK (r.nonFinite == 0 && r.peak < 1.0, "60 bells: non-finite or clipping (peak %.3f)", r.peak);
        std::printf ("60 bells: %d voices, peak %.3f\n", r.d->engine().voiceCount(), r.peak);
    }

    // 9) CPU: the Estampie pattern with the drone and a held four-note chord, all effects on
    for (const double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        Rig r (sr); r.playing = true; r.v[pInst] = 1;
        for (int n : { 50, 57, 62, 65 }) r.d->midiEvent (1, 1, n, 100);
        const auto t0 = std::chrono::steady_clock::now();
        r.seconds (10.0);
        const double el = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("CPU at %.0f Hz: %.2f%% of one core (10 s rendered in %.3f s), peak %.3f\n", sr, el / 10.0 * 100, el, r.peak);
        CHECK (r.nonFinite == 0, "non-finite at %.0f Hz", sr);
    }


    //==========================================================================
    // 0.2.0: the audit's bugs (B1 to B11)

    // B1) a host's re-prepare keeps a pattern you made (0.1.0 loaded Estampie again)
    {
        Rig r (44100); r.d->event (Dsp::evClear, 0, 0, 0); r.d->event (Dsp::evDrumCell, 7, 3, 1); r.run (64);
        r.d->prepare (96000); r.sr = 96000; r.run (64);
        View vw; r.d->fillView (vw); int on = 0; for (auto& row : vw.bank.p[0].drums) for (auto c : row) on += c;
        CHECK (vw.bank.p[0].drums[7][3] == 1 && on == 1, "B1: re-prepare changed the pattern (%d cells on)", on);
    }

    // B2) Tape stop after a long silence plays silence, not audio from 10.9 s before (0.1.0: a 0.497 peak)
    for (bool proto : { true, false })
    {
        Rig r (48000, 7, proto); quiet (r.v); r.v[pInst] = 6; r.run (64);
        for (int n : { 50, 57, 62, 65 }) r.midi (1, 1, n, 110);
        r.seconds (2.0); for (int n : { 50, 57, 62, 65 }) r.midi (2, 1, n, 0);
        r.seconds (9.5);
        r.midi (1, 10, 29, 100); const long a = r.t(); r.seconds (0.05);
        const double pk = peakOf (r.L, a + 32, a + 480);
        std::printf ("B2 tape stop after 9.5 s of silence (%s): peak in the first 10 ms %.4f\n", proto ? "before" : "after", pk);
        if (! proto) CHECK (pk < 0.005, "B2: tape stop played stale audio (peak %.4f)", pk);
    }

    // B3) every punch-in engages and lets go without a click: the largest 2nd difference in the 10 ms after, against a
    // steady recorder tone's (0.1.0: x6 for Repeat, Tape stop and Crush, x29 for Cathedral). The Crush's own steps are its
    // sound, so it is measured over its 5 ms crossfade's first 0.5 ms only.
    {
        double worstOn = 0, worstOff = 0; int wOn = 0, wOff = 0;
        for (int i = 0; i < kPunch; ++i)
        {
            Rig r (48000); quiet (r.v); r.v[pInst] = 4; r.run (64);
            r.midi (1, 10, 31, 100); r.midi (2, 10, 31, 0);   // (the Crush's first use: its held sample starts fresh)
            r.midi (1, 1, 69, 110); r.seconds (0.6);
            const double steady = maxD2 (r.L, r.t() - 9600, r.t());
            const long win = i == 7 ? 24 : 480;
            r.midi (1, 10, 24 + i, 100); r.run (32); const long a = r.t() - 32; r.seconds (0.4);
            const double on = maxD2 (r.L, a, a + 32 + win) / steady;
            r.midi (2, 10, 24 + i, 0); r.run (32); const long b = r.t() - 32; r.seconds (0.2);
            const double off = i == 7 ? 0.0 : maxD2 (r.L, b, b + 32 + win) / steady;
            if (on > worstOn) { worstOn = on; wOn = i; }
            if (off > worstOff) { worstOff = off; wOff = i; }
        }
        std::printf ("B3 punch-ins: worst engage 2nd difference x%.2f of the steady tone's (%s), worst release x%.2f (%s)\n", worstOn, kPunchNames[wOn], worstOff, kPunchNames[wOff]);
        CHECK (worstOn < 2.0 && worstOff < 2.0, "B3: a punch-in clicks (engage x%.2f, release x%.2f)", worstOn, worstOff);
        // the Sink's and Rise's filters keep no stale state between uses
    }

    // B4) the Shawm and the Bagpipe carry no DC (0.1.0: Shawm chord DC 45 % of its RMS)
    for (int inst : { 2, 3 })
    {
        Rig r (48000); quiet (r.v); r.v[pInst] = (float) inst; r.run (64);
        for (int n : { 45, 52, 57, 61 }) r.midi (1, 1, n, 110);
        r.seconds (2.0);
        const double dc = meanOf (r.L, r.t() - 48000, r.t()), rms = rmsOf (r.L, r.t() - 48000, r.t());
        std::printf ("B4 %s chord: DC %+.4f, %.1f %% of the RMS\n", kInstNames[inst], dc, 100.0 * std::abs (dc) / rms);
        CHECK (std::abs (dc) < 0.03 * rms, "B4: %s DC %.4f (RMS %.3f)", kInstNames[inst], dc, rms);
    }

    // B5) Volume, Reverb and a tempo change under the Echo move smoothly (0.1.0: x3.5, x13 and x18.7)
    {
        Rig r (48000); quiet (r.v); r.v[pInst] = 4; r.run (64); r.midi (1, 1, 69, 110); r.seconds (0.6);
        const double st = maxStep (r.L, r.t() - 9600, r.t());
        r.v[pVolume] = 10; const long a = r.t(); r.seconds (0.1);
        const double vol = maxStep (r.L, a, a + 2400) / st;
        Rig e (48000); quiet (e.v); e.v[pInst] = 4; e.v[pEcho] = 100; e.v[pRepeats] = 60; e.v[pSync] = 1; e.run (64);
        e.midi (1, 1, 69, 110); e.seconds (2.0); const double est = maxD2 (e.L, e.t() - 14400, e.t());
        e.v[pTempo] = 140; const long b = e.t(); e.seconds (0.3);
        const double echo = maxD2 (e.L, b, b + 4800) / est;
        Rig v (48000); quiet (v.v); v.v[pInst] = 6; v.v[pReverb] = 100; v.run (64);
        for (int n : { 50, 57, 62 }) v.midi (1, 1, n, 110);
        v.seconds (1.0); for (int n : { 50, 57, 62 }) v.midi (2, 1, n, 0);
        v.seconds (0.3); const double vst = maxD2 (v.L, v.t() - 4800, v.t());
        v.v[pReverb] = 0; const long c = v.t(); v.seconds (0.1);
        const double rev = maxD2 (v.L, c, c + 2400) / vst;
        std::printf ("B5 steps: Volume 80->10 %% x%.2f of the steady step, Echo tempo 126->140 x%.2f, Reverb 100->0 x%.2f\n", vol, echo, rev);
        CHECK (vol < 1.3 && echo < 1.5 && rev < 1.5, "B5: a parameter jumps (volume x%.2f, echo x%.2f, reverb x%.2f)", vol, echo, rev);
    }

    // B6) Drive is level matched and has no step at the bottom of its range (0.1.0: +2.6 dB at 2 %, +5.4 dB at 15 %)
    {
        auto level = [] (float drive)
        {
            Rig r (48000); quiet (r.v); r.v[pInst] = 4; r.v[pDrive] = drive; r.run (64); r.midi (1, 1, 62, 100); r.seconds (0.8);
            return rmsOf (r.L, r.t() - 19200, r.t());
        };
        const double l0 = level (0), l2 = level (2), l15 = level (15);
        const double d2 = 20 * std::log10 (l2 / l0), d15 = 20 * std::log10 (l15 / l0);
        std::printf ("B6 Drive on a recorder D4: 2 %% %+.2f dB, 15 %% %+.2f dB against 0 %%\n", d2, d15);
        CHECK (std::abs (d2) < 0.5 && std::abs (d15) < 1.5, "B6: Drive changes the level (%+.2f dB at 2 %%, %+.2f dB at 15 %%)", d2, d15);
    }

    // B7) the lute's fundamental decays in its design time at every note and rate (0.1.0: up to -171 dB/s for -35)
    for (double sr : { 44100.0, 96000.0 })
    {
        double worst = 0; int worstNote = 0;
        for (int note = 48; note <= 96; note += 6)
        {
            Rig r (sr); quiet (r.v); r.v[pInst] = 0; r.v[pMacro0 + 2] = 0; r.seconds (0.1);
            const long t0s = r.t(); r.midi (1, 1, note, 100); r.seconds (1.2);
            const double f = 440.0 * std::pow (2.0, (note - 69) / 12.0), ring = 0.5 + kDefaultMacros[0][3] * 6.0, T = ring * std::pow (220.0 / f, 0.35);
            const long n = (long) (0.08 * sr);
            const double a = goertzel (r.L, t0s + (long) (0.15 * sr), n, sr, f), b = goertzel (r.L, t0s + (long) (0.95 * sr), n, sr, f);
            const double off = std::abs (20 * std::log10 (b / a) / 0.8 + 60.0 / T);
            if (off > worst) { worst = off; worstNote = note; }
        }
        std::printf ("B7 lute at %.0f Hz: fundamental decay within %.1f dB/s of its design (worst at note %d)\n", sr, worst, worstNote);
        CHECK (worst < 4.0, "B7: lute decay off by %.1f dB/s at note %d, %.0f Hz", worst, worstNote, sr);
    }

    // B8) the drone has one octave rule: the same after a key change, a re-prepare and a restart (0.1.0: 146.8 or 293.7 Hz)
    for (int oct : { 0, 2 })
    {
        Rig r (48000); r.v[pOctave] = (float) oct; r.run (64);
        const double first = r.d->engine().droneTune (2);
        r.v[pKey] = 3; r.run (64); r.v[pKey] = 2; r.run (64);
        const double afterKey = r.d->engine().droneTune (2);
        r.d->prepare (48000); r.run (64);
        const double afterPrep = r.d->engine().droneTune (2);
        CHECK (std::abs (first - afterKey) < 0.01 && std::abs (first - afterPrep) < 0.01, "B8: drone %0.2f / %0.2f / %0.2f Hz", first, afterKey, afterPrep);
        if (oct == 2) std::printf ("B8 drone with Octave High: %.2f Hz at first, %.2f after a key change, %.2f after a re-prepare\n", first, afterKey, afterPrep);
    }

    // B9) a stolen voice, a retriggered Dragon and Panic fade out instead of cutting (0.1.0: a 0.092 jump on the 33rd note)
    {
        Rig r (48000); quiet (r.v); r.v[pInst] = 4; r.run (64);
        for (int k = 0; k < 32; ++k) { r.midi (1, 1, 50 + k, 90); r.run (64); }
        r.seconds (0.5); const double st = maxStep (r.L, r.t() - 9600, r.t());
        r.midi (1, 1, 90, 90); const long a = r.t(); r.seconds (0.05);
        const double steal = maxStep (r.L, a, a + 480) / st;
        Rig g (48000); quiet (g.v); g.run (64); g.midi (1, 10, 47, 120); g.seconds (0.5);
        const double gst = maxStep (g.L, g.t() - 4800, g.t());
        g.midi (1, 10, 47, 120); const long b = g.t(); g.seconds (0.05);
        const double dragon = maxStep (g.L, b, b + 480) / gst;
        Rig p (48000); quiet (p.v); p.v[pInst] = 4; p.run (64); p.midi (1, 1, 69, 110); p.seconds (0.5);
        const double pst = maxStep (p.L, p.t() - 9600, p.t());
        p.d->event (Dsp::evPanic, 0, 0, 0); const long c = p.t(); p.seconds (0.05);
        const double panic = maxStep (p.L, c, c + 480) / pst, after = rmsOf (p.L, c + 480, c + 960);
        std::printf ("B9 steps: 33rd note x%.2f of the steady step, Dragon retrigger x%.2f, Panic x%.2f (RMS 10-20 ms after Panic %.6f)\n", steal, dragon, panic, after);
        CHECK (steal < 1.3 && dragon < 1.5 && panic < 1.3 && after < 1e-4, "B9: a voice is cut (steal x%.2f, dragon x%.2f, panic x%.2f)", steal, dragon, panic);
    }

    // B10) host-clocked steps do not depend on the host's block size (0.1.0: differed between 1 and 512)
    {
        auto take = [] (int bs) { Rig r (48000); r.playing = true; r.bpm = 128; r.seconds (4.0, nullptr, bs); return r.L; };
        const auto ref = take (512);
        double worst = 0; for (int bs : { 1, 7, 333, 2048 }) { const auto o = take (bs); for (size_t i = 0; i < ref.size(); ++i) worst = std::max (worst, (double) std::abs (o[i] - ref[i])); }
        std::printf ("B10 host clock: largest difference between host blocks of 1, 7, 333, 2048 and 512: %.2e\n", worst);
        CHECK (worst < 1e-6, "B10: output depends on the host's block size (%.2e)", worst);
    }

    // B11) the smaller ones
    {
        // a factory preset's pattern is taken in by the audio thread, at the next block
        Rig r (48000); r.run (64);
        r.d->presetApplied (2);
        View vw; r.d->fillView (vw);
        CHECK (vw.bank.p[vw.bank.cur].mel[0] == 1, "B11: a preset wrote the pattern from the message thread");
        r.run (64); r.d->fillView (vw);
        CHECK (vw.bank.p[vw.bank.cur].mel[0] == 5, "B11: the preset's pattern was not taken in");
        // a huge number in a saved pattern is clamped; a newer version is read as far as it is known
        Bank b; CHECK (Dsp::textToBank ("gurdy1;" + std::string (12 * 17, '0') + "99999999999999999999,-77777777777,3", b), "B11: gurdy1 refused");
        CHECK (b.p[0].mel[0] == 10 && b.p[0].mel[1] == -1 && b.p[0].mel[2] == 3, "B11: huge numbers %d %d %d", b.p[0].mel[0], b.p[0].mel[1], b.p[0].mel[2]);
        Bank c; CHECK (Dsp::textToBank ("gurdy3;cur=2;future=9;C=1000000000000000|5!,0,-1;", c) && c.cur == 2 && c.p[2].drums[0][0] == 1 && c.p[2].mel[0] == 5 && c.p[2].macc[0] == 1,
                       "B11: a newer version was not read");
        Bank d0; CHECK (! Dsp::textToBank ("gurdyX;", d0) && ! Dsp::textToBank ("hello", d0), "B11: garbage taken as a pattern");
        // GM kick (note 35, channel 10) plays the frame drum, as note 36 does, not the Dragon
        auto hit = [] (int note) { Rig q (48000); quiet (q.v); q.run (64); q.midi (1, 10, note, 110); q.seconds (0.5); return q.L; };
        CHECK (hit (35) == hit (36), "B11: note 35 on channel 10 is not the frame drum");
        // All Sound Off silences at once (with a short fade); All Notes Off releases
        for (int kind : { 1, 0 })
        {
            Rig q (48000); quiet (q.v); q.v[pInst] = 6; q.run (64);
            for (int n : { 50, 57, 62 }) q.midi (1, 1, n, 110);
            q.seconds (0.5);
            const std::uint8_t k = (std::uint8_t) kind; q.d->setAllOffKinds (&k, 1);
            q.midi (3, 1, 0, 0); const long a = q.t(); q.seconds (0.05);
            const double r10 = rmsOf (q.L, a + 240, a + 480), st = maxStep (q.L, a - 4800, a), cut = maxStep (q.L, a, a + 480);
            if (kind == 1) CHECK (r10 < 1e-5 && cut < 1.3 * st, "B11: All Sound Off left %.5f (step x%.2f)", r10, cut / st);
            else CHECK (r10 > 0.01, "B11: All Notes Off cut the notes (%.5f)", r10);
            std::printf ("B11 %s on a chant chord: RMS 5-10 ms after %.6f\n", kind ? "All Sound Off (CC 120)" : "All Notes Off (CC 123)", r10);
        }
    }

    //==========================================================================
    // 0.2.0: new controls and workflow

    // Bells damping: off by default; 50 % damps a released bell
    {
        double at1s[2] {};
        for (int k = 0; k < 2; ++k)
        {
            Rig r (48000); quiet (r.v); r.v[pInst] = 7; r.v[pBellDamp] = k ? 50.0f : 0.0f; r.run (64);
            r.midi (1, 1, 60, 110); r.seconds (0.05); r.midi (2, 1, 60, 0); const long a = r.t(); r.seconds (1.0);
            at1s[k] = rmsOf (r.L, a + 45600, a + 48000);
        }
        std::printf ("Bells damping: RMS 1 s after the note-off %.5f at 0 %%, %.6f at 50 %%\n", at1s[0], at1s[1]);
        CHECK (kParams[pBellDamp].def == 0.0f && at1s[0] > 0.01 && at1s[1] < 0.001, "Bells damping does not damp (%.5f, %.6f)", at1s[0], at1s[1]);
    }
    // pitch bend: 2 semitones by default, then 12
    {
        Rig r (48000); quiet (r.v); r.v[pInst] = 2; r.run (64); r.midi (1, 1, 57, 110); r.seconds (0.6);
        const double f0 = f0Of (r.L, r.t() - 9600, 9600, 48000, 220);
        r.midi (5, 1, 16383, 0); r.seconds (0.4); const double up = f0Of (r.L, r.t() - 9600, 9600, 48000, 247);
        r.v[pBendRange] = 12; r.midi (5, 1, 0, 0); r.seconds (0.4); const double dn = f0Of (r.L, r.t() - 9600, 9600, 48000, 110);
        std::printf ("pitch bend on a shawm A3: %+.1f c at rest, %+.1f c full up (2 st), %+.1f c full down (12 st)\n", cents (f0, 220), cents (up, 220), cents (dn, 220));
        CHECK (kParams[pBendRange].def == 2.0f && std::abs (cents (up, 220) - 200) < 5 && std::abs (cents (dn, 220) + 1200) < 5, "pitch bend off");
    }
    // the mod wheel pushes the chosen shape control towards 100 %
    {
        Rig r (48000); quiet (r.v); r.v[pInst] = 2; r.v[pWheel] = 2; r.run (64);
        const double m0 = r.d->engine().macros[2][1]; r.midi (4, 1, 1, 127); r.seconds (0.1);
        const double m1 = r.d->engine().macros[2][1]; r.midi (4, 1, 1, 0); r.seconds (0.3);
        CHECK (m1 > 0.98 && std::abs (r.d->engine().macros[2][1] - m0) < 1e-3, "mod wheel: %.3f -> %.3f -> %.3f", m0, m1, r.d->engine().macros[2][1]);
    }
    // the sustain pedal holds released notes until it is let up
    {
        Rig r (48000); quiet (r.v); r.v[pInst] = 4; r.run (64);
        r.midi (4, 1, 64, 127); r.midi (1, 1, 60, 100); r.seconds (0.2); r.midi (2, 1, 60, 0); r.seconds (0.5);
        const double held = rmsOf (r.L, r.t() - 4800, r.t());
        r.midi (4, 1, 64, 0); r.seconds (1.5);
        CHECK (held > 0.05 && r.d->engine().voiceCount() == 0, "sustain pedal: held RMS %.4f, voices after %d", held, r.d->engine().voiceCount());
    }
    // Record: MIDI into the pattern on show, on the nearest step; channel 10 into the drum rows, other channels as the nearest degree
    {
        Rig r (48000); r.v[pSync] = 1; r.v[pTempo] = 120; quiet (r.v); r.v[pPlay] = 1; r.v[pSync] = 1;
        r.d->event (Dsp::evClear, 0, 0, 0); r.d->event (Dsp::evRecord, 1, 0, 0); r.run (32);
        r.seconds (0.5 - 32.0 / 48000 + 0.01);                 // just after step 4 (a sixteenth is 0.125 s)
        r.midi (1, 10, 38, 100); r.midi (1, 1, 64, 100);    // the battle tom; E4 in D Dorian is degree 9
        r.run (64);
        View vw; r.d->fillView (vw);
        const auto& p = vw.bank.p[0];
        CHECK (p.drums[2][4] == 1 && p.mel[4] == 9, "record: tom at step 5 %d, melody step 5 %d", p.drums[2][4], p.mel[4]);
    }
    // four patterns: a change while playing waits for the bar; MIDI notes 12 to 15 choose; the chain plays in turn
    {
        Rig r (48000); r.v[pSync] = 1; r.v[pTempo] = 120; r.run (32);
        r.seconds (0.6); r.midi (1, 10, 13, 100); r.run (64);
        View vw; r.d->fillView (vw);
        CHECK (vw.bank.cur == 0 && vw.queued == 1, "pattern B should wait for the bar (cur %d, queued %d)", vw.bank.cur, vw.queued);
        r.seconds (1.5); r.d->fillView (vw);
        CHECK (vw.bank.cur == 1 && vw.queued < 0, "pattern B did not take over at the bar (cur %d)", vw.bank.cur);
        Rig h (48000); h.playing = true; h.d->event (Dsp::evChainSlot, 1, 2, 0); h.d->event (Dsp::evChainSlot, 2, -1, 0); h.d->event (Dsp::evChainSlot, 3, -1, 0);
        h.d->event (Dsp::evChain, 1, 0, 0);
        std::string seen;
        for (int bar = 0; bar < 4; ++bar) { h.seconds (1.0); View w; h.d->fillView (w); seen += (char) ('A' + w.bank.cur); h.seconds (1.0); }
        h.ppq = 4 * 7; h.seconds (0.2); View w; h.d->fillView (w); seen += (char) ('A' + w.bank.cur);
        CHECK (seen == "ACACC", "chain A C on the host's bars, then a jump to bar 8 (C): %s", seen.c_str());
    }
    // an accented step plays louder
    {
        auto peakWith = [] (int cell)
        {
            Rig r (48000); quiet (r.v); r.v[pPlay] = 1; r.v[pSync] = 1; r.d->event (Dsp::evClear, 0, 0, 0); r.d->event (Dsp::evDrumCell, 2, 0, (float) cell);
            r.seconds (0.1); return r.peak;
        };
        const double a = peakWith (1), b = peakWith (2);
        std::printf ("accent: a tom on step 1 peaks at %.3f, accented %.3f\n", a, b);
        CHECK (b > a * 1.15, "accent is not louder (%.3f vs %.3f)", b, a);
    }
    // the save format: gurdy2 round trip, gurdy1 still loads into A
    {
        Rig r (48000); r.d->presetApplied (3); r.run (64);
        r.d->event (Dsp::evDrumCell, 1 * 16 + 4, 9, 2); r.d->event (Dsp::evMelCell, 2 * 64 + 3, 7, 1); r.d->event (Dsp::evChainSlot, 5, 3, 0); r.d->event (Dsp::evChain, 1, 0, 0); r.run (64);
        const std::string t = r.d->saveExtra();
        Bank b; CHECK (t.rfind ("gurdy3;", 0) == 0 && Dsp::textToBank (t, b) && Dsp::bankToText (b) == t, "gurdy3 round trip");
        CHECK (b.p[1].drums[4][9] == 2 && b.p[2].mel[3] == 7 && b.p[2].macc[3] == 1 && b.chain[5] == 3 && b.chainOn, "gurdy3 fields lost");
        // 0.4.0's text still loads: sixteen steps, the old length and step
        std::string v2 = "gurdy2;cur=1;chain=1;order=01;A="; for (int k = 0; k < 12; ++k) v2 += std::string (k == 0 ? "2000100010001000" : "0000000000000000") + (k < 11 ? "/" : "");
        v2 += "|1,-1,3!,0,5,-1,-1,-1,0,0,0,0,0,0,0,8;";
        Bank o2;
        CHECK (Dsp::textToBank (v2, o2) && o2.cur == 1 && o2.p[0].drums[0][0] == 2 && o2.p[0].drums[0][4] == 1 && o2.p[0].mel[2] == 3 && o2.p[0].macc[2] == 1
               && o2.p[0].mel[15] == 8 && o2.p[0].length() == 16 && o2.p[0].stepRate() == 1, "gurdy2 (0.4.0's text) did not load");
        Bank o; const std::string v1 = "gurdy1;x...............;................;................;................;................;................;................;................;................;................;................;................;3,-1,0,2";
        CHECK (Dsp::textToBank (v1, o) && o.p[0].drums[0][0] == 0 && o.p[0].mel[0] == 3 && o.p[0].mel[1] == -1 && o.p[0].mel[3] == 2, "gurdy1 did not load");
        std::string v1b = "gurdy1;1000000000000000"; for (int k = 0; k < 11; ++k) v1b += ";0000000000000000"; v1b += ";4,0";
        CHECK (Dsp::textToBank (v1b, o) && o.p[0].drums[0][0] == 1 && o.p[0].mel[0] == 4 && o.cur == 0, "gurdy1 (0.1.0's own text) did not load");
    }
    // the MIDI file: a header, three tracks, a note-on for every hit and melody note
    {
        Bank b; Dsp tmp; tmp.prepare (48000); tmp.presetApplied (3); std::vector<float> v = defaults(); tmp.setParams (v.data()); b = tmp.readBank();
        const auto f = xport::patternToMidi (b, false, 2, 0, 0, 112, 0.0);
        int ons = 0, tracks = 0;
        for (size_t i = 0; i + 3 < f.size(); ++i) if (f[i] == 'M' && f[i + 1] == 'T' && f[i + 2] == 'r' && f[i + 3] == 'k') ++tracks;
        for (size_t i = 0; i + 2 < f.size(); ++i) if ((f[i] == 0x90 || f[i] == 0x99) && f[i + 1] < 128 && f[i + 2] > 0 && f[i + 2] < 128) ++ons;
        int want = 0; const auto& p = b.p[b.cur]; for (auto& row : p.drums) for (auto c : row) want += c ? 1 : 0; for (auto m : p.mel) want += m > 0 ? 1 : 0;
        CHECK (f.size() > 14 && f[0] == 'M' && f[1] == 'T' && f[2] == 'h' && f[3] == 'd' && tracks == 3 && ons >= want && ons <= want + 2, "MIDI file: %d tracks, %d note-ons for %d", tracks, ons, want);
        std::printf ("MIDI file of Ride out: %zu bytes, %d tracks, %d note-ons (%d in the pattern)\n", f.size(), tracks, ons, want);
    }
    // the stems: five stereo files of the right length, finite, the drone stem silent with the drone off, the loop's start carrying the tails
    {
        xport::StemJob j; j.params = defaults(); j.params[pDrone] = 0; j.params[pReverb] = 60;
        Dsp tmp; tmp.prepare (48000); tmp.presetApplied (2); tmp.setParams (j.params.data()); j.bank = tmp.readBank();
        j.sr = 48000; j.bpm = 120; j.bars = 2; j.seed = 9;
        xport::StemResult res; std::atomic<bool> cancel { false }; std::atomic<float> prog { 0 };
        const auto t0 = std::chrono::steady_clock::now();
        const bool ok = xport::renderStems (j, res, cancel, &prog);
        const double el = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        bool finite = true; for (int c = 0; c < kStems; ++c) for (float x : res.L[c]) finite = finite && std::isfinite (x);
        const long n = (long) res.L[stMix].size();
        const double mix = rmsOf (res.L[stMix], 0, n), drums = rmsOf (res.L[stDrums], 0, n), mel = rmsOf (res.L[stMelody], 0, n), drone = rmsOf (res.L[stDrone], 0, n),
                     fxStart = rmsOf (res.L[stFx], 0, 480), peak = peakOf (res.L[stMix], 0, n);
        std::printf ("stems: 2 bars at 120 bpm, %ld samples in %.2f s; RMS mix %.3f drums %.3f melody %.3f drone %.5f, fx in the first 10 ms %.4f, mix peak %.3f\n",
                     n, el, mix, drums, mel, drone, fxStart, peak);
        CHECK (ok && n == 192000 && finite && prog.load() == 1.0f, "stems: render failed (%ld samples)", n);
        CHECK (mix > 0.03 && drums > 0.01 && mel > 0.01 && drone < 1e-6 && fxStart > 1e-3 && peak < 1.0, "stems: levels off");
        // the same job renders the same stems (Lock Randomness's seed)
        xport::StemResult again; xport::renderStems (j, again, cancel);
        CHECK (again.L[stMix] == res.L[stMix], "stems: the same job differs");
        std::atomic<bool> stop { true }; xport::StemResult none;
        CHECK (! xport::renderStems (j, none, stop), "stems: cancel ignored");
    }


    //==========================================================================
    // 0.5.0: long patterns, step rates, chance, repeats, octaves, the generator and the song presets
    {
        CHECK ((int) presets().size() == 5 + gen::kNumSongs, "%d presets for %d songs", (int) presets().size(), gen::kNumSongs);
        std::printf ("0.5.0: %d presets (%d songs)\n", (int) presets().size(), gen::kNumSongs);
    }
    // the save format keeps a long pattern, its step and its extras, and steps past the length
    {
        Bank b; Pattern& p = b.p[2]; p.len = 40; p.rate = 2; p.drums[3][37] = 2; p.dx[3][37] = sx::make (2, 3, 0); p.mel[39] = 9; p.mx[39] = sx::make (1, 2, 1); p.macc[39] = 1;
        b.p[0].len = 8; b.p[0].drums[0][50] = 1;   // a step past the length
        const std::string t = Dsp::bankToText (b); Bank o;
        CHECK (Dsp::textToBank (t, o) && Dsp::bankToText (o) == t && o.p[2].length() == 40 && o.p[2].stepRate() == 2 && o.p[2].drums[3][37] == 2
               && sx::chance (o.p[2].dx[3][37]) == 2 && sx::repeats (o.p[2].dx[3][37]) == 3 && o.p[2].mel[39] == 9 && sx::octave (o.p[2].mx[39]) == 1
               && sx::repeats (o.p[2].mx[39]) == 2 && o.p[2].macc[39] == 1 && o.p[0].length() == 8 && o.p[0].drums[0][50] == 1, "gurdy3: a long pattern did not come back");
        // a damaged text never reads past its end or into nonsense
        for (size_t cut = 0; cut < t.size(); cut += 7) { Bank z; Dsp::textToBank (t.substr (0, cut), z); for (auto& q : z.p) CHECK (q.length() >= 1 && q.length() <= kMaxSteps, "a cut text gave a bad length"); }
    }
    // the host's clock: a 64-step pattern counts to 64; at 1/8 the steps fall on the eighths
    {
        for (int rate : { 1, 0, 3 })
        {
            Rig r (48000); r.v[pSync] = 0; r.playing = true; quiet (r.v); r.v[pPlay] = 1;
            r.d->event (Dsp::evPatShape, 0, 64, (float) rate); r.run (32);
            const int spb = stepsPerBeat (rate); bool ok = true; int bad = -1, last = -1, steps = 0, wraps = 0;
            for (long n = 0; n < 48000L * 9; n += 64)
            {
                r.run (64);
                View vw; r.d->fillView (vw);
                if (vw.step != last && vw.step >= 0)
                {
                    if (last >= 0 && vw.step != (last + 1) % 64 && ok) { ok = false; bad = vw.step; }
                    if (vw.step == 0 && last == 63) ++wraps;
                    last = vw.step; ++steps;
                }
            }
            // 9 s at 120 bpm: 18 beats
            const int want = 18 * spb;
            ok = ok && std::abs (steps - want) <= 1 && wraps == want / 64;
            if (! ok && bad < 0) bad = steps;
            CHECK (ok, "rate %d: host steps off (%d, %d steps)", rate, bad, steps);
        }
    }
    // a chain of a 1/16 pattern and a 1/8 one: each lasts its bar, the steps follow the new step
    {
        Rig h (48000); h.playing = true; quiet (h.v); h.v[pPlay] = 1; h.v[pSync] = 0;
        h.d->event (Dsp::evPatShape, 0, 16, 1); h.d->event (Dsp::evPatShape, 1, 8, 0);
        h.d->event (Dsp::evChainSlot, 2, -1, 0); h.d->event (Dsp::evChainSlot, 3, -1, 0); h.d->event (Dsp::evChain, 1, 0, 0);
        std::string seen; int stepB = -1;
        for (int bar = 0; bar < 4; ++bar) { h.seconds (1.0); View w; h.d->fillView (w); seen += (char) ('A' + w.bank.cur); if (w.bank.cur == 1) stepB = w.step; h.seconds (1.0); }
        CHECK (seen == "ABAB", "chain of a 1/16 and a 1/8 pattern: %s", seen.c_str());
        CHECK (stepB == 3 || stepB == 4, "the 1/8 pattern at half its bar is on step %d", stepB);
        // a jump back to the start: pattern A, step 0
        h.ppq = 0.02; h.seconds (0.05); View w; h.d->fillView (w);
        CHECK (w.bank.cur == 0 && w.step == 0, "a loop back to the start plays A step 0 (%c step %d)", 'A' + w.bank.cur, w.step);
    }
    // free run: a 48-step 1/16 triplet pattern wraps at 48
    {
        Rig r (48000); r.v[pSync] = 1; r.v[pTempo] = 120; quiet (r.v); r.v[pPlay] = 1;
        r.d->event (Dsp::evPatShape, 0, 48, 2); r.run (32);
        r.seconds (2.0 + 0.5 / 12.0);   // 2 s = 4 beats = 24 steps, then half a step
        View a; r.d->fillView (a);
        r.seconds (2.0);
        View b2; r.d->fillView (b2);
        CHECK (std::abs (a.step - 24) <= 1 && (b2.step <= 1 || b2.step >= 47), "free run at 1/16T: step %d after 2 s, %d after 4 s", a.step, b2.step);
    }
    // repeats: a slap that repeats four times hits again a quarter of a step on; chance plays some of the hits
    {
        auto render = [] (std::uint8_t x, int steps, std::vector<float>& out)
        {
            Rig r (48000); r.v[pSync] = 1; r.v[pTempo] = 120; quiet (r.v); r.v[pPlay] = 1; r.v[pKitDecay] = 0;
            r.d->event (Dsp::evClear, 0, 0, 0); r.d->event (Dsp::evPatShape, 0, steps, 1);
            for (int s = 0; s < steps; ++s) { r.d->event (Dsp::evDrumCell, rSlapRow (), (float) s, 1); r.d->event (Dsp::evStepX, (float) s, (float) rSlapRow (), (float) x); }
            r.run (32); const long t0 = r.t();
            r.seconds (steps * 0.125 + 0.2);
            out.assign (r.L.begin() + t0, r.L.end());
        };
        std::vector<float> one, four;
        render (sx::make (0, 1, 0), 1, one); render (sx::make (0, 4, 0), 1, four);
        // 6000 samples a step at 120 bpm, 48 kHz: the second hit at 1500
        const double a = rmsOf (one, 1500, 1800), b = rmsOf (four, 1500, 1800);
        std::printf ("repeats: a slap's step at 1500 to 1800 samples, RMS %.4f once, %.4f four times\n", a, b);
        CHECK (b > a * 2.0 + 1e-4, "repeats: no second hit (%.4f vs %.4f)", b, a);
        std::vector<float> all, some;
        render (sx::make (0, 1, 0), 64, all); render (sx::make (3, 1, 0), 64, some);
        const double ra = rmsOf (all, 0, (long) all.size()), rs = rmsOf (some, 0, (long) some.size());
        std::printf ("chance: 64 slaps at 25 %%, RMS %.4f of %.4f\n", rs, ra);
        CHECK (rs > ra * 0.2 && rs < ra * 0.8, "chance 25 %%: RMS %.4f of %.4f", rs, ra);
    }
    // a melody step an octave up sounds an octave up
    {
        auto f0 = [] (int oct)
        {
            Rig r (48000); r.v[pSync] = 1; r.v[pTempo] = 60; quiet (r.v); r.v[pPlay] = 1; r.v[pInst] = 4; r.v[pKitLevel] = 0;
            r.d->event (Dsp::evClear, 0, 0, 0); r.d->event (Dsp::evPatShape, 0, 1, 0);
            r.d->event (Dsp::evMelCell, 0, 3, 0); r.d->event (Dsp::evStepX, 0, -1, (float) sx::make (0, 1, oct));
            r.run (32); const long t0 = r.t(); r.seconds (0.4);
            return f0Of (r.L, t0 + 9000, 8192, 48000, oct > 0 ? 2.0 * midiHz (r.d->engine().deg2midi (3)) : midiHz (r.d->engine().deg2midi (3)));
        };
        const double lo = f0 (0), hi = f0 (1);
        std::printf ("octave: %.1f Hz as written, %.1f Hz an octave up (%.0f cents)\n", lo, hi, cents (hi, lo));
        CHECK (std::abs (cents (hi, lo) - 1200.0) < 30.0, "octave up: %.0f cents", cents (hi, lo));
    }
    // the generator: the same seed builds the same song, another seed another; every song is whole and plays cleanly
    {
        Bank x, y, z; gen::makeSong (gen::kSongs[0], x); gen::makeSong (gen::kSongs[0], y);
        gen::Song other = gen::kSongs[0]; other.seed += 1; gen::makeSong (other, z);
        CHECK (Dsp::bankToText (x) == Dsp::bankToText (y) && Dsp::bankToText (x) != Dsp::bankToText (z), "the generator is not deterministic");
        int worstHits = 1 << 30, worstNotes = 1 << 30; double worstPeak = 0, quietest = 1; long nf = 0; int withX = 0;
        for (int i = 0; i < gen::kNumSongs; ++i)
        {
            Rig r (48000); r.playing = true; r.bpm = 120;
            r.d->presetApplied (5 + i);
            // the preset's own parameters, as the kit sets them
            r.v = defaults(); for (auto& o : presets()[(size_t) (5 + i)].values) r.v[(size_t) o.first] = o.second;
            r.v[pSync] = 0; r.v[pPlay] = 1; r.run (32);
            View vw; r.d->fillView (vw);
            bool hasX = false;
            for (int p = 0; p < kPats; ++p)
            {
                const Pattern& pt = vw.bank.p[p]; int hits = 0, notes = 0;
                for (int s = 0; s < pt.length(); ++s) { for (int k = 0; k < kKit; ++k) { hits += pt.drums[k][s] ? 1 : 0; hasX = hasX || pt.dx[k][s] != 0; } notes += pt.mel[s] > 0 ? 1 : 0; hasX = hasX || pt.mx[s] != 0; }
                worstHits = std::min (worstHits, hits); worstNotes = std::min (worstNotes, notes);
                CHECK (pt.length() >= 16, "%s: pattern %c is %d steps", presets()[(size_t) (5 + i)].name, 'A' + p, pt.length());
            }
            withX += hasX ? 1 : 0;
            CHECK (vw.bank.chainOn && vw.bank.chainLen() >= 4 && vw.edited == 0, "%s: no chain", presets()[(size_t) (5 + i)].name);
            const long t0 = r.t();
            const double pk = r.seconds (4.0);
            worstPeak = std::max (worstPeak, pk); quietest = std::min (quietest, rmsOf (r.L, t0, r.t())); nf += r.nonFinite;
        }
        std::printf ("songs: %d, fewest hits in a pattern %d, fewest notes %d, %d with chances, repeats or octaves; peak %.3f, quietest RMS %.4f\n",
                     gen::kNumSongs, worstHits, worstNotes, withX, worstPeak, quietest);
        CHECK (worstHits >= 2 && worstNotes >= 3 && nf == 0 && worstPeak < 1.0 && quietest > 0.01, "songs: a pattern is empty, or a song clips or is silent");
        CHECK (withX >= gen::kNumSongs / 2, "songs: only %d use chances, repeats or octaves", withX);
        // the old presets still set only the pattern on show, sixteen steps
        Rig r (48000); r.d->presetApplied (2); r.run (32); View vw; r.d->fillView (vw);
        CHECK (vw.bank.p[0].length() == 16 && vw.bank.p[0].stepRate() == 1 && ! vw.bank.chainOn, "Tavern no longer sets one 16-step pattern");
    }
    // the MIDI file of a song's chain: every hit, every repeat
    {
        Bank b; gen::makeSong (gen::kSongs[1], b);
        const auto f = xport::patternToMidi (b, true, 2, 0, 0, 112, 0.1);
        int ons = 0; for (size_t i = 0; i + 2 < f.size(); ++i) if ((f[i] == 0x90 || f[i] == 0x99) && f[i + 1] < 128 && f[i + 2] > 0 && f[i + 2] < 128) ++ons;
        int want = 0;
        for (int k = 0; k < b.chainLen(); ++k)
        {
            const auto& p = b.p[b.chainAt (k)];
            for (int s = 0; s < p.length(); ++s) { for (int r = 0; r < kKit; ++r) if (p.drums[r][s]) want += sx::repeats (p.dx[r][s]); if (p.mel[s] > 0) want += sx::repeats (p.mx[s]); }
        }
        std::printf ("MIDI file of %s's chain: %zu bytes, %d note-ons (%d expected)\n", presets()[6].name, f.size(), ons, want);
        CHECK (ons >= want && ons <= want + 4, "song MIDI: %d note-ons for %d", ons, want);
    }

    std::printf (fails == 0 ? "all checks passed\n" : "%d checks failed\n", fails);
    return fails == 0 ? 0 : 1;
}
