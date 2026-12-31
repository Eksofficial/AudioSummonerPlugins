#pragma once

// Siegecraft: RENDER, the battle played offline into a take (plain C++, so it can be tested without a DAW).
// 2.18.0: it keeps the host's tempo (Drums on Tempo rendered at 120 BPM whatever the song was), an endless battle is already under way
// when the take starts, and the take ends as the battle does: nothing new starts, what is on its way lands, and the tail rings out.

#include "SiegecraftDsp.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace sgc::take
{
    inline constexpr double kWarmUp = 4.0;     // an endless battle plays this long before the take begins (Waves begin at the call to arms)
    inline constexpr double kMostTail = 20.0;  // the longest ending

    // d: prepared, seeded, its sounds in and ready, its output set. out: one vector a channel, in WAV order (L R C LFE, rears, sides).
    template <class Cancelled>
    bool render (Dsp& d, const float* params, double sr, double bpm, double seconds, int chans, Cancelled&& cancelled,
                 std::vector<std::vector<float>>& out)
    {
        const int from[8] = { 0, 1, 2, 3, chans == 8 ? 6 : 4, chans == 8 ? 7 : 5, 4, 5 };   // 7.1: the engine has sides first
        const bool endless = params[pFlow] < 0.5f;
        const long long warm = endless ? (long long) (kWarmUp * sr) : 0;
        const long long body = (long long) (seconds * sr), most = body + (long long) (kMostTail * sr), quiet = (long long) (0.5 * sr);
        const double tempo = bpm > 1.0 ? bpm : 120.0;
        d.setTransport (tempo, -(double) warm * tempo / (60.0 * sr), true);
        d.setParams (params);
        const long long lat = d.getLatencySamples();
        out.assign ((size_t) chans, {});
        for (auto& c : out) c.reserve ((size_t) most);
        long long still = 0;
        for (long long i = -warm; i < most + lat; ++i)
        {
            if (((i + warm) & 511) == 0)
            {
                if (cancelled()) return false;
                d.setTransport (tempo, (double) i * tempo / (60.0 * sr), true);   // (the take's first sample is a downbeat)
                d.setParams (params);
            }
            if (i == body) d.windDown();
            double o[8] = {};
            d.process (0.0, 0.0, o);
            if (i < lat) continue;
            double peak = 0.0;
            for (int c = 0; c < chans; ++c) { out[(size_t) c].push_back ((float) o[from[c]]); peak = std::max (peak, std::abs (o[from[c]])); }
            still = peak < 3.0e-4 ? still + 1 : 0;   // (-70 dB)
            if (i >= body + lat && still >= quiet) break;
        }
        const size_t n = out[0].size(), fade = std::min (n, (size_t) (0.01 * sr));
        for (auto& c : out) for (size_t i = 0; i < fade; ++i) c[n - 1 - i] *= (float) i / (float) fade;
        return n > 0;
    }
}
