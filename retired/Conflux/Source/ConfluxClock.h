#pragma once

// The shared Conflux clock: host tempo and position, or a free-running tempo when the host is stopped
// (or Sync To Host is off). Advanced by the engine every kCtl samples.

namespace cfx
{
    constexpr int kCtl = 32;          // samples between control updates

    struct Clock
    {
        double sr = 48000.0, bpm = 120.0;
        double beat = 0.0;            // beats elapsed: the host's position while it plays, otherwise a free-running counter
        bool playing = false;         // the host is playing and Sync To Host is on

        // beats in one cycle of a sync choice (index into kSyncNames: 0 Free, 1/1 .. 1/8.)
        static double beatsPer (int sync)
        {
            static const double t[12] = { 0.0, 4.0, 2.0, 1.0, 0.5, 0.25, 0.125, 2.0 / 3.0, 1.0 / 3.0, 1.0 / 6.0, 1.5, 0.75 };
            return t[sync < 0 ? 0 : (sync > 11 ? 11 : sync)];
        }
        // cycles per second: the beat division at the current tempo, or freeHz when the sync is Free
        double hz (int sync, double freeHz) const { return sync <= 0 ? freeHz : bpm / (60.0 * beatsPer (sync)); }
        // seconds in one cycle
        double seconds (int sync, double freeSeconds) const { return sync <= 0 ? freeSeconds : 60.0 * beatsPer (sync) / bpm; }
        // phase 0..1 of a sync division on the shared beat (0 when Free)
        double phase (int sync) const
        {
            if (sync <= 0) return 0.0;
            const double b = beatsPer (sync), x = beat / b;
            return x - (double) (long long) x;
        }
    };
}
