#pragma once
// Cabal: Room and Width, after the effects and before the big stage. Plain C++, no allocation after prepare(), no JUCE.
// (The file and struct keep their old name from the Weight stage, whose compressor and saturation are gone: OTT is in CabalOtt.h.)
//
// Two controls (globals g_room, g_width, 0..100 %), so that a stack of layers sits in one place:
//   Room    a short, dark room of early reflections (7 to 45 ms, different left and right): it puts the layers in one place and gives width.
//   Width   wider sides, and a mid that is delayed and set against itself on the sides (it cancels in mono, so mono stays as it was).
// Both at 0 is bit-identical to no stage. Changes glide over 20 ms. Stereo only: surround passes through.
#include <algorithm>
#include <cmath>
#include <vector>

namespace cnc
{
    struct Weight
    {
        void prepare (double rate)
        {
            sr = rate; const int most = (int) (0.05 * sr) + 4; line.assign ((size_t) (2 * most), 0.0f); size = most;
            static constexpr float tl[kTaps] = { 7.1f, 11.3f, 16.9f, 23.7f, 31.3f, 41.9f }, tr[kTaps] = { 8.3f, 13.1f, 18.7f, 26.9f, 35.3f, 45.1f };
            for (int k = 0; k < kTaps; ++k) { tapL[k] = std::min (most - 2, (int) (tl[k] * 0.001 * sr)); tapR[k] = std::min (most - 2, (int) (tr[k] * 0.001 * sr)); }
            haas = std::min (most - 2, (int) (0.011 * sr));
            glide = 1 - (float) std::exp (-1.0 / (0.02 * sr));
            lpRoom = 1 - (float) std::exp (-6.2831853 * 4500 / sr); hpRoom = 1 - (float) std::exp (-6.2831853 * 160 / sr);
            hpSide = 1 - (float) std::exp (-6.2831853 * 300 / sr);
            reset();
        }
        void reset()
        {
            std::fill (line.begin(), line.end(), 0.0f); at = 0; r = d = 0; first = true;
            fr = fh = 0; sh = 0;
        }
        bool asleep() const { return r < 1e-6f && d < 1e-6f && quiet > sr; }

        // room, width 0..1; ch: nch channels of n samples, in place
        void process (float* const ch[8], int nch, float room, float width, int n)
        {
            if (first) { r = room; d = width; first = false; }
            if (room <= 0 && width <= 0 && r < 1e-6f && d < 1e-6f)
            {
                r = d = 0; if (quiet > sr) return;                       // the room's last reflections still run out
                quiet += n; if (quiet > sr) std::fill (line.begin(), line.end(), 0.0f);      // and are not heard again later
            }
            else quiet = 0;
            if (nch != 2) return;
            for (int i = 0; i < n; ++i)
            {
                r += (room - r) * glide; d += (width - d) * glide;
                float L = ch[0][i], R = ch[1][i];
                // ---- room: one feed, dark and without the lows, read by taps that differ left and right
                const float mid = 0.5f * (L + R);
                fr += (mid - fr) * lpRoom; fh += (fr - fh) * hpRoom; line[(size_t) at] = fr - fh; line[(size_t) (at + size)] = mid;
                if (r > 1e-6f)
                {
                    float wl = 0, wr = 0; float g = 1;
                    for (int k = 0; k < kTaps; ++k) { wl += g * read (0, tapL[k]); wr += g * read (0, tapR[k]); g *= -0.78f; }
                    L += r * 0.5f * wl; R += r * 0.5f * wr;
                }
                // ---- width: the sides wider, and the mid set against itself above 300 Hz
                if (d > 1e-6f)
                {
                    const float m = 0.5f * (L + R), sd = 0.5f * (L - R) * (1 + 1.2f * d);
                    const float dl = read (1, haas); sh += (dl - sh) * hpSide; const float ex = (dl - sh) * 0.6f * d;
                    L = m + sd + ex; R = m - sd - ex;
                }
                ch[0][i] = L; ch[1][i] = R;
                at = at + 1 == size ? 0 : at + 1;
            }
        }

    private:
        static constexpr int kTaps = 6;
        float read (int which, int back) const { int k = at - back; if (k < 0) k += size; return line[(size_t) (k + which * size)]; }
        double sr = 48000; std::vector<float> line; int size = 1, at = 0, haas = 1, tapL[kTaps] {}, tapR[kTaps] {}; long quiet = 0;
        float glide = 0, lpRoom = 0, hpRoom = 0, hpSide = 0, r = 0, d = 0, fr = 0, fh = 0, sh = 0;
        bool first = true;
    };
}
