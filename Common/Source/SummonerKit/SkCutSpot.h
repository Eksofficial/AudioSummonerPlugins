#pragma once

// Opt-in, plain C++: where a sound is best cut (Forsaken's look-ahead). Every 2 ms of a sound gets a mark made only from what came
// before it, so a mark never waits and costs the same at every sample. A plugin that hears its input a little early (a delay in front of its
// engine) can then put a cut asked for now on the best mark of the last moments, none of which has been heard yet.
// A good place: loud next to the last 0.4 s, nothing only just begun, level and colour steady for 0.1 s, close to where it was asked for.
// All channels share the marks; the LFE (channel 3) counts only when nothing else sounds. The marks reach back about 0.65 s: a cut is
// the same wherever playback began, once that much has been heard since clear() and the 2 ms grid lies on the host's timeline (anchor()).

#include "SkDsp.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace sk
{
    class CutSpot
    {
    public:
        struct Mark { float score = -100.0f, level = -120.0f; };
        void prepare (double sampleRate, double longestLook)
        {
            sr = sampleRate; hop = std::max (1, (int) std::lround (0.002 * sr));
            frames.assign (kFrames, {}); marks.assign ((size_t) (longestLook * sr / hop) + 8, {});
            kLow = (float) (1.0 - std::exp (-twoPi * 400.0 / sr)); kHigh = (float) (1.0 - std::exp (-twoPi * 3000.0 / sr));
            n = 0; clear();
        }
        // forget what was heard (playback starts, or jumps)
        void clear()
        {
            std::fill (frames.begin(), frames.end(), Frame()); std::fill (marks.begin(), marks.end(), Mark());
            acc = {}; for (int c = 0; c < 8; ++c) lo[c] = mid[c] = 0.0f; since = 0;
        }
        // the 2 ms grid on the host's timeline: right after clear(), with the timeline's place of the next sample
        void anchor (long long samplePos) { const long long want = ((samplePos % hop) + hop) % hop; n += (want - n % hop + hop) % hop; }
        int step() const { return hop; }

        void push (const float* x, int ch)
        {
            for (int c = 0; c < ch; ++c)
            {
                const float v = x[c];
                if (c == 3) { acc.b[0] += 1.0e-4 * v * v; acc.b[1] += 1.0e-4 * v * v; continue; }
                lo[c] += kLow * (v - lo[c]); mid[c] += kHigh * (v - mid[c]);
                const float a = lo[c], b = mid[c] - lo[c], h = v - mid[c];
                acc.b[0] += (double) v * v; acc.b[1] += (double) a * a; acc.b[2] += (double) b * b; acc.b[3] += (double) h * h;
            }
            ++since;
            if (++n % hop == 0)
            {
                Frame& f = frames[(size_t) ((n / hop) % kFrames)];
                for (int i = 0; i < 4; ++i) f.b[i] = acc.b[i] / hop;
                acc = {}; mark (n / hop);
            }
        }
        // How many samples before now the best place of the last `look` samples is (0: here, when there is no better one).
        // early: of two places as good, the earlier one (it is heard the soonest); otherwise the later one (closest to what was asked).
        int choose (int look, bool early = false) const
        {
            const long long now = n / hop; const int most = (int) std::min ((long long) std::min (look / hop, (int) marks.size()), since / hop);
            double best = -90.0; long long at = -1;
            for (int j = 0; j < most; ++j)
            {
                const double away = (double) (early ? most - 1 - j : j) / most, v = marks[place (now - j)].score - 4.0 * away;
                if (v > best) { best = v; at = now - j; }
            }
            return at < 0 ? 0 : (int) (n - at * hop);
        }
        float scoreAt (int back) const { return marks[place ((n - back) / hop)].score; }

    private:
        static constexpr int kFrames = 512;
        struct Frame { double b[4] = {}; };   // all, below 400 Hz, to 3 kHz, above
        size_t place (long long k) const { const long long m = (long long) marks.size(); return (size_t) (((k % m) + m) % m); }
        double db (long long k, int count, int band) const
        {
            double s = 0.0; for (int i = 0; i < count; ++i) s += frames[(size_t) (((k - i) % kFrames + kFrames) % kFrames)].b[band];
            return 10.0 * std::log10 (s / count + 1.0e-12);
        }
        void mark (long long k)
        {
            Mark& m = marks[place (k)]; m = {};
            const double now = db (k, 5, 0); m.level = (float) now;
            if (now < -75.0) return;
            double lvl[40], top = -120.0;                                          // 10 ms at a time, back over 0.4 s
            for (int j = 0; j < 40; ++j) { lvl[j] = j == 0 ? now : db (k - j * 5, 5, 0); top = std::max (top, lvl[j]); }
            double fresh = 0.0;                                                    // has something only just begun?
            for (int j = 0; j < 12; ++j)
            {
                const double a = db (k - j, 2, 0), b = db (k - j - 3, 5, 0), ah = db (k - j, 2, 3), bh = db (k - j - 3, 5, 3);
                if (ah > now - 30.0) fresh = std::max (fresh, std::max (a - b, 0.7 * (ah - bh)));
            }
            double uneven = 0.0, colour = 0.0, w = 0.0, here[3];                    // how steady the last 0.1 s was, the latest counting most
            for (int i = 0; i < 3; ++i) here[i] = std::max (-30.0, db (k, 10, i + 1) - now);
            for (int j = 1; j < 10; ++j)
            {
                const double g = 1.0 - 0.08 * j; w += g; uneven += g * std::min (18.0, std::abs (lvl[j] - now));
                double d = 0.0; for (int i = 0; i < 3; ++i) d = std::max (d, std::min (18.0, std::abs (std::max (-30.0, db (k - j * 5, 5, i + 1) - lvl[j]) - here[i])));
                colour += g * d;
            }
            m.score = (float) (-std::max (0.0, top - now - 3.0) - 2.0 * std::max (0.0, fresh - 6.0) - 0.3 * uneven / w - 0.3 * colour / w);
        }

        double sr = 48000.0;
        int hop = 96;
        long long n = 0, since = 0;
        float kLow = 0, kHigh = 0, lo[8] = {}, mid[8] = {};
        Frame acc;
        std::vector<Frame> frames;
        std::vector<Mark> marks;
    };
}
