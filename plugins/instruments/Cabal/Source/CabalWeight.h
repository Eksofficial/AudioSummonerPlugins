#pragma once
// Cabal: the weight stage, after the effects and before Main. Plain C++, no allocation after prepare(), no JUCE.
//
// Three controls (globals g_weight, g_room, g_width, 0..100 %), so that a stack of layers sounds like one full sound before anything is set:
//   Weight  holds the layers together: a soft saturation that leaves quiet parts alone and rounds the peaks, a parallel compressor that lifts
//           the body and the tail (fast in, slow out, mixed under the dry sound), and a little warmth from saturated lows.
//   Room    a short, dark room of early reflections (7 to 45 ms, different left and right): it puts the layers in one place and gives width.
//   Width   wider sides, and a mid that is delayed and set against itself on the sides (it cancels in mono, so mono stays as it was).
// All three at 0 is bit-identical to no stage. Changes glide over 20 ms. In surround only Weight works, on every channel, linked: the detector and both saturations read the length of the whole set of channels, so a sound
// keeps its level wherever it is panned (on one speaker alone it is exactly what a channel by itself would get).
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
            glide = 1 - (float) std::exp (-1.0 / (0.02 * sr)); atk = 1 - (float) std::exp (-1.0 / (0.004 * sr)); rel = 1 - (float) std::exp (-1.0 / (0.16 * sr));
            lpRoom = 1 - (float) std::exp (-6.2831853 * 4500 / sr); hpRoom = 1 - (float) std::exp (-6.2831853 * 160 / sr);
            lpLow = 1 - (float) std::exp (-6.2831853 * 150 / sr); hpSide = 1 - (float) std::exp (-6.2831853 * 300 / sr);
            reset();
        }
        void reset()
        {
            std::fill (line.begin(), line.end(), 0.0f); at = 0; env = 0; w = r = d = 0; first = true;
            fr = fh = 0; lo[0] = lo[1] = 0; sh = 0; for (auto& x : lpSat) x = 0;
        }
        bool asleep() const { return w < 1e-6f && r < 1e-6f && d < 1e-6f && quiet > sr; }

        // weight, room, width 0..1; ch: nch channels of n samples, in place
        void process (float* const ch[8], int nch, float weight, float room, float width, int n)
        {
            if (first) { w = weight; r = room; d = width; first = false; }
            if (weight <= 0 && room <= 0 && width <= 0 && w < 1e-6f && r < 1e-6f && d < 1e-6f)
            {
                w = r = d = 0; if (quiet > sr) return;                       // the room's last reflections still run out
                quiet += n;
            }
            else quiet = 0;
            const bool stereo = nch == 2;
            for (int i = 0; i < n; ++i)
            {
                w += (weight - w) * glide; r += (room - r) * glide; d += (width - d) * glide;
                // ---- weight: detector on the loudest channel (stereo), on all of them together (surround)
                float peak = 0, lowAll = 0;
                if (stereo) for (int c = 0; c < nch; ++c) peak = std::max (peak, std::fabs (ch[c][i]));
                else { for (int c = 0; c < nch; ++c) if (c != kLfe) peak += ch[c][i] * ch[c][i]; peak = std::sqrt (peak); }
                const float speakers = peak; if (! stereo && nch > kLfe) peak = std::max (peak, std::fabs (ch[kLfe][i]));      // the LFE is not a place in the room: it saturates by itself
                env += (peak - env) * (peak > env ? atk : rel);
                const float lvl = 20 * std::log10 (env + 1e-9f), over = std::max (0.0f, lvl - kThresh), gr = over * (1 - 1 / kRatio);
                const float comp = std::pow (10.0f, (kMakeup - gr) / 20);
                const float drive = 1 + 6 * w, sat = 0.8f * w, par = 1.1f * w, warm = 1.6f * w, trim = 1 / (1 + 1.4f * w);
                float bend = 1, hum = 1;                                        // surround: one gain for every channel's saturation and warmth
                if (! stereo && w > 1e-6f)
                {
                    for (int c = 0; c < nch; ++c) { auto& z = lpSat[std::min (c, 7)]; z += (ch[c][i] - z) * lpLow; if (c != kLfe) lowAll += z * z; }
                    lowAll = std::sqrt (lowAll);
                    if (speakers > 1e-9f) bend = std::tanh (drive * speakers) / (drive * speakers);
                    if (lowAll > 1e-9f) hum = std::tanh (2 * lowAll) / (2 * lowAll);
                }
                for (int c = 0; c < nch; ++c)
                {
                    float x = ch[c][i]; if (w > 1e-6f)
                    {
                        const bool alone = stereo || c == kLfe;
                        const float s = alone ? std::tanh (drive * x) / drive : x * bend; float y = x + sat * (s - x);
                        auto& z = lpSat[std::min (c, 7)]; if (stereo) z += (x - z) * lpLow; y += warm * (alone ? std::tanh (2 * z) : 2 * z * hum) * 0.5f;
                        y += par * x * comp; x = y * trim;
                    }
                    ch[c][i] = x;
                }
                if (! stereo) continue;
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
        static constexpr int kTaps = 6, kLfe = 3; static constexpr float kThresh = -34, kRatio = 6, kMakeup = 8;
        float read (int which, int back) const { int k = at - back; if (k < 0) k += size; return line[(size_t) (k + which * size)]; }
        double sr = 48000; std::vector<float> line; int size = 1, at = 0, haas = 1, tapL[kTaps] {}, tapR[kTaps] {}; long quiet = 0;
        float glide = 0, atk = 0, rel = 0, lpRoom = 0, hpRoom = 0, lpLow = 0, hpSide = 0, env = 0, w = 0, r = 0, d = 0, fr = 0, fh = 0, lo[2] {}, sh = 0, lpSat[8] {};
        bool first = true;
    };
}
