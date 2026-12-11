// Vellum offline checks, through the kit's Dsp wrapper (VellumDsp.h). Synthetic: MIDI, window events and a host
// clock are made up here. Checks: no NaN or runaway level, every instrument, pad and punch-in sounds, the same
// seed repeats exactly, host-locked steps land on the sixteenths (swing too), presets and the saved pattern come
// back, Lock Randomness (dsp = pristine) keeps the pattern, and CPU at 44.1, 48, 96 and 192 kHz.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Vellum/Source plugins/instruments/Vellum/tests/vellum_test.cpp
#include "VellumDsp.h"
#include <chrono>
#include <cstdio>
#include <memory>

using namespace vel;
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
    explicit Rig (double rate, unsigned seed = 7) : sr (rate) { d->prepare (sr); d->regenerate (seed); d->setParams (v.data()); }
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
            for (int c = 2; c < 8; ++c) if (o[c] != 0.0) ++nonFinite;   // L/R only
            if (rec) { rec->push_back ((float) o[0]); rec->push_back ((float) o[1]); }
        }
        if (playing) ppq += n * bpm / 60.0 / sr;
        peak = std::max (peak, pk);
        return pk;
    }
    double seconds (double s, std::vector<float>* rec = nullptr) { double pk = 0; const long n = (long) (s * sr); for (long i = 0; i < n; i += 512) pk = std::max (pk, run ((int) std::min<long> (512, n - i), rec)); return pk; }
};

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
        CHECK (vw.pat.mel[0] == 5 && vw.pat.drums[0][3] == 1, "Tavern pattern not loaded");
        r.d->event (Dsp::evDrumCell, 11, 5, 1); r.d->event (Dsp::evMelCell, 7, -1, 0); r.run (32);
        const std::string saved = r.d->saveExtra();
        Rig q (48000);
        CHECK (q.d->loadExtra (saved), "loadExtra refused");
        CHECK (! q.d->loadExtra (saved), "a second loadExtra before the block should wait");
        q.run (32);
        View w2; q.d->fillView (w2);
        CHECK (w2.pat.drums[11][5] == 1 && w2.pat.mel[7] == -1 && w2.pat.mel[0] == 5, "saved pattern did not come back");
        Dsp pristine; pristine.prepare (48000); pristine.regenerate (7);
        *q.d = pristine; q.run (32); q.d->fillView (w2);
        CHECK (w2.pat.drums[11][5] == 1, "Lock Randomness restart lost the pattern");
        CHECK (q.d->engine().voiceCount() == 0 || w2.running, "restart left voices");
    }

    // 7) record: a pad hit while the pattern plays lands on the step
    {
        Rig r (48000); r.v[pSync] = 1; r.d->presetApplied (4); r.run (32);
        r.d->event (Dsp::evRecord, 1, 0, 0); r.seconds (0.3);
        r.d->event (Dsp::evDrum, 8, 0, 0); r.run (32);
        View vw; r.d->fillView (vw); int hits = 0; for (int s = 0; s < 16; ++s) hits += vw.pat.drums[8][s];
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

    std::printf (fails == 0 ? "all checks passed\n" : "%d checks failed\n", fails);
    return fails == 0 ? 0 : 1;
}
