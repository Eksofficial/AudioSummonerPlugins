// Conjure: the editor's STOP and PANIC (Dsp::event 24 / 25) and the host-stop rule, offline, no JUCE.
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Conjure/Source plugins/instruments/Conjure/tests/t_stop.cpp -o t_stop && ./t_stop

#include "ConjureRender.h"
#include <cstdio>

using namespace conjure;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
static const double SR = 48000.0;

static std::vector<float> presetVec (int i)
{
    std::vector<float> v ((size_t) kNumParams);
    for (int k = 0; k < kNumParams; ++k) v[(size_t) k] = params()[k].def;
    for (const auto& kv : presets()[(size_t) i].values) v[(size_t) kv.first] = kv.second;
    return v;
}
static double run (Dsp& d, const std::vector<float>& v, double secs, double* peakOut = nullptr, bool* bad = nullptr)
{
    const int n = (int) (secs * SR); double pk = 0.0;
    for (int i = 0; i < n; ++i)
    {
        if (i % 64 == 0) d.setParams (v.data());
        double o[8]; d.process (0.0, 0.0, o);
        if (bad && (! std::isfinite (o[0]) || ! std::isfinite (o[1]))) *bad = true;
        pk = std::max (pk, std::max (std::abs (o[0]), std::abs (o[1])));
    }
    if (peakOut) *peakOut = pk;
    return pk;
}

int main()
{
    bool bad = false;
    for (int i = 0; i < kLoopPresets; ++i)
        for (int how = 0; how < 3; ++how)       // 0: STOP, 1: PANIC, 2: the host stops
        {
            Dsp d; d.prepare (SR); d.regenerate (3);
            const auto v = presetVec (loopPreset (i));
            d.setTransport (120.0, 0.0, how == 2);
            d.setParams (v.data()); d.midiEvent (1, 1, 60, 100);
            run (d, v, 1.5, nullptr, &bad);
            CHECK (d.engine().loopHeld(), "%s: not looping before the stop", loopName (i));
            if (how == 0) d.event (24, 0, 0, 0);
            else if (how == 1) d.event (25, 0, 0, 0);
            else d.setTransport (120.0, 0.0, false);
            double tail = 0.0;
            run (d, v, how == 0 ? 0.6 : 0.1, nullptr, &bad);           // STOP fades in a few ms; PANIC is at once
            CHECK (! d.engine().loopHeld(), "%s (%d): loop still held", loopName (i), how);
            if (how != 2)
            {
                CHECK (d.engine().activeVoices() == 0, "%s (%d): %d voices left", loopName (i), how, d.engine().activeVoices());
                run (d, v, 0.1, &tail, &bad);
                // STOP leaves the shared reverb tail to ring out; PANIC clears it
                if (how == 1) CHECK (tail < 1e-4, "%s: panic left %.6f", loopName (i), tail);
            }
            run (d, v, 9.0, nullptr, &bad);
            run (d, v, 1.0, &tail, &bad);
            CHECK (d.engine().activeVoices() == 0 && tail < 1e-3, "%s (%d): still sounding after 10 s (%d voices, %.5f)", loopName (i), how, d.engine().activeVoices(), tail);
        }
    {
        // STOP also ends a one-shot with a long tail and drops waiting chain steps
        Dsp d; d.prepare (SR); d.regenerate (5);
        auto v = presetVec (eventPreset (evExplosion));
        d.setParams (v.data()); d.midiEvent (1, 1, 60, 127);
        double pk = 0.0; run (d, v, 0.2, &pk, &bad);
        CHECK (pk > 0.01 && d.engine().activeVoices() > 0, "explosion does not sound");
        d.event (24, 0, 0, 0);
        run (d, v, 0.3, &pk, &bad);
        CHECK (d.engine().activeVoices() == 0, "one-shot survived STOP");
        // a second play after STOP works
        d.midiEvent (1, 1, 60, 127); run (d, v, 0.2, &pk, &bad);
        CHECK (pk > 0.01, "no sound after STOP");
    }
    {
        // the host stopping leaves ordinary one-shots alone
        Dsp d; d.prepare (SR); d.regenerate (5);
        auto v = presetVec (eventPreset (evHit));
        d.setTransport (120.0, 0.0, true);
        d.setParams (v.data()); d.midiEvent (1, 1, 60, 127);
        run (d, v, 0.02, nullptr, &bad);
        d.setTransport (120.0, 0.0, false);
        CHECK (d.engine().activeVoices() > 0, "host stop cut a one-shot");
    }
    CHECK (! bad, "NaN");
    std::printf (fails ? "%d FAILED\n" : "t_stop: all ok\n", fails);
    return fails ? 1 : 0;
}
