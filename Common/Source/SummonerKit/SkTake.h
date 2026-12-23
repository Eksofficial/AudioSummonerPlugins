#pragma once

// The ends of a recorded or loaded sound: how much near-silence it has at each end, and smooth fades that do not
// click. Plain C++ (no JUCE). Used by ARM INPUT's tidy takes (SkCapture.h), Goblin Gate, Loot and the file loader.
// Sir Longbody has its own copy of the same rules (SirLongbodyDsp.h).

#include <algorithm>
#include <cmath>
#include <cstring>

namespace sk
{
    namespace take
    {
        // How many samples of near-silence x has at its start (or, fromEnd, at its end), in 2.5 ms steps: under -54 dB of
        // the peak, or within 6 dB of the track's noise floor (floorPow: its mean square, 0 = not known). A lone blip (up
        // to 20 ms long, 24 dB or more under the peak, with 150 ms of silence between it and the rest) counts as silence.
        // r: the right channel, or null for a mono sound. dropBlips false: a blip is sound (a file somebody chose).
        inline int silentEdge (const float* l, const float* r, int n, double peak, double floorPow, double sr, bool fromEnd, bool dropBlips = true)
        {
            if (r == nullptr) r = l;
            const int B = std::max (16, (int) (0.0025 * sr)), blocks = n / B;
            const double thr = std::max ({ peak * peak * 4.0e-6, 4.0 * floorPow, 1.0e-10 });
            const int gap = (int) (0.15 * sr) / B, blip = (int) (0.02 * sr) / B;
            float pk = 0.0f;
            auto loud = [&] (int b)
            {
                const int i0 = fromEnd ? n - (b + 1) * B : b * B;
                double p = 0.0; pk = 0.0f;
                for (int i = i0; i < i0 + B; ++i)
                {
                    p += 0.5 * ((double) l[i] * l[i] + (double) r[i] * r[i]);
                    pk = std::max (pk, std::max (std::abs (l[i]), std::abs (r[i])));
                }
                return p / B > thr;
            };
            int b = 0;
            while (b < blocks && ! loud (b)) ++b;
            if (b >= blocks) return 0;   // nothing stands out: leave it alone
            if (! dropBlips) return b * B;
            for (;;)
            {
                int end = b, k = b;      // the first run of sound: up to its last loud step before a long gap
                float runPk = 0.0f;
                for (; k < blocks && k - end <= gap && end - b < blip; ++k)
                    if (loud (k)) { end = k; runPk = std::max (runPk, pk); }
                if (end - b >= blip || k - end <= gap || runPk > peak * 0.063) return b * B;
                while (k < blocks && ! loud (k)) ++k;
                if (k >= blocks) return b * B;
                b = k;
            }
        }

        // A raised-cosine fade over the first (or last) len samples.
        inline void fadeEdge (float* x, int n, int len, bool atEnd)
        {
            for (int i = 0; i < len && i < n; ++i)
                x[atEnd ? n - 1 - i : i] *= (float) (0.5 - 0.5 * std::cos (3.14159265358979323846 * i / len));
        }

        // Cuts the near-silence at both ends (5 ms stay before the sound, 20 ms after it) and fades those pads, so an
        // attack is untouched; only a sound that starts or stops in the middle is faded itself. In place; returns the new
        // length. startFaded: the first samples already have their fade, so an untrimmed start gets no second one
        // (or: leave the start of a file that begins hard on its first sample).
        inline int tidy (float* l, float* r, int n, double peak, double floorPow, double sr, bool startFaded, bool dropBlips = true)
        {
            if (n < 64) return n;
            const int padIn = (int) (0.005 * sr), padOut = (int) (0.02 * sr);
            int first = std::max (0, silentEdge (l, r, n, peak, floorPow, sr, false, dropBlips) - padIn);
            const int last = std::min (n, n - silentEdge (l, r, n, peak, floorPow, sr, true, dropBlips) + padOut);
            int len = last - first;
            if (len < 64) { first = 0; len = n; }
            for (float* x : { l, r })
            {
                if (x == nullptr) continue;
                if (first > 0) std::memmove (x, x + first, (size_t) len * sizeof (float));
                if (first > 0 || ! startFaded) fadeEdge (x, len, std::min (padIn, len / 2), false);
                fadeEdge (x, len, std::min (padOut, len / 2), true);
            }
            return len;
        }
    }
}
