#pragma once
// Cabal: the big stage, after Room and Width and before OTT (CabalOtt.h). Plain C++, no allocation after prepare(), no JUCE.
//
//   Sub     a boom of its own under every note: a sine that starts Drop semitones high and falls to Sub tune, gone after Length.
//           Grit rounds it towards a square, so that small speakers hear it. Keys move it half as far as the layers.
//   Punch   the attack of what is below 180 Hz, lifted.
//   Tail    a long, dark reverb of its own that stands back while the sound is loud and comes up behind it; Scale is how long it is.
//   Clip    the sound pushed up to 9 dB into a soft clipper, just before the limiter: shorter peaks, a louder body.
// The Bass dial is how much Sub there is, and scales Punch; the Epic dial scales Tail and Clip.
// All amounts at 0 is bit-identical to no stage. Sub, Punch, Clip and Tail work in surround on the front pair.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace cnc
{
    struct Epic
    {
        struct Set { float sub = 0, tune = 45, drop = 18, decay = 1.4f, grit = 0.3f, punch = 0, tail = 0, tailTime = 4, clip = 0; };      // sub, grit, punch, tail and clip 0..1

        void prepare (double rate)
        {
            sr = rate;
            static constexpr float ms[kLines] = { 37.3f, 43.1f, 53.9f, 61.7f, 71.3f, 79.9f, 89.3f, 97.1f };
            int total = 0; for (int k = 0; k < kLines; ++k) { len[k] = std::max (8, (int) (ms[k] * 0.001 * sr)); start[k] = total; total += len[k]; }
            static constexpr float am[kDiff] = { 4.7f, 7.9f, 12.3f, 17.1f };
            for (int k = 0; k < kDiff; ++k) { alen[k] = std::max (4, (int) (am[k] * 0.001 * sr)); astart[k] = total; total += alen[k]; }
            mem.assign ((size_t) total, 0.0f);
            glide = 1 - (float) std::exp (-1.0 / (0.02 * sr));
            damp = pole (3200); hp = pole (45); low = pole (180);
            fastUp = step (0.001); fastDown = step (0.03); slowUp = step (0.03); slowDown = step (0.12);
            duckUp = step (0.004); duckDown = step (0.35); attack = step (0.0015);
            reset();
        }
        void reset()
        {
            std::fill (mem.begin(), mem.end(), 0.0f); for (auto& p : at) p = 0; for (auto& p : aat) p = 0; for (auto& z : lp) z = 0;
            rumble = 0; lo[0] = lo[1] = lo2[0] = lo2[1] = 0; fast = slow = duck = 0; punch = tail = subNow = 0; clipNow = 0;
            phase = 0; env = target = 0; age = 0; pending = -1; later = {}; ringing = 0; first = true;
        }

        // a note starts at this sample of the block that process() makes next. Several at once: the lowest is heard
        // wait: samples from the key to the boom (a swell before the hit). Eight keys can be waiting; of keys together the lowest booms
        void hit (int sample, int note, float velocity, long wait = 0)
        {
            if (wait <= 0) { if (pending < 0 || note < pendNote) { pending = sample; pendNote = note; pendVel = velocity; } return; }
            const long at_ = wait + sample; Later* free = nullptr;
            for (auto& w : later) { if (w.left == at_) { if (note < w.note) { w.note = note; w.vel = velocity; } return; } if (free == nullptr && w.left < 0) free = &w; }
            if (free != nullptr) *free = { at_, note, velocity };
        }

        void process (float* const ch[8], const Set& s, int n)
        {
            if (first) { punch = s.punch; tail = s.tail; clipNow = s.clip; subNow = s.sub; first = false; }
            for (auto& w : later) if (w.left >= 0) { if (w.left < n) { hit ((int) w.left, w.note, w.vel); w.left = -1; } else w.left -= n; }
            const bool subWants = (s.sub > 0 || subNow > 1e-4f) && (pending >= 0 || env > 0 || target > 0);
            const bool punchOn = s.punch > 0 || punch > 1e-4f, tailOn = s.tail > 0 || tail > 1e-4f;
            if (! tailOn && ringing > 0) { std::fill (mem.begin(), mem.end(), 0.0f); for (auto& z : lp) z = 0; ringing = 0; tail = 0; }
            if (! subWants && ! punchOn && ! tailOn) { pending = -1; env = target = 0; punch = 0; subNow = s.sub; return; }

            const float decay = std::max (0.05f, s.decay);
            const float fall = (float) std::exp (-6.9 / (decay * sr)), dropTau = std::min (0.14f, 0.09f * decay);
            float fb[kLines]; if (tailOn) { ringing = 1; const float t = std::max (0.3f, s.tailTime); for (int k = 0; k < kLines; ++k) fb[k] = (float) std::pow (10.0, -3.0 * len[k] / (t * sr)); }

            for (int i = 0; i < n; ++i)
            {
                float L = ch[0][i], R = ch[1][i];
                // ---- punch
                if (punchOn)
                {
                    punch += (s.punch - punch) * glide;
                    lo[0] += (L - lo[0]) * low; lo2[0] += (lo[0] - lo2[0]) * low; lo[1] += (R - lo[1]) * low; lo2[1] += (lo[1] - lo2[1]) * low;
                    const float m = std::max (std::fabs (lo2[0]), std::fabs (lo2[1]));
                    fast += (m - fast) * (m > fast ? fastUp : fastDown); slow += (m - slow) * (m > slow ? slowUp : slowDown);
                    const float g = 2.4f * punch * std::max (0.0f, fast - slow) / (fast + 1e-4f);
                    L += g * lo2[0]; R += g * lo2[1];
                }
                // ---- sub
                if (i == pending && s.sub > 0)
                {
                    if (env < 1e-4f) phase = 0;
                    target = std::pow (std::max (0.0f, std::min (1.0f, pendVel)), 0.7f); age = 0;
                    hz = std::max (22.0f, std::min (110.0f, s.tune * (float) std::exp2 ((pendNote - 60) / 24.0)));
                }
                float boom = 0;
                if (target > 0 || env > 0)
                {
                    subNow += (s.sub - subNow) * glide;
                    env += (target - env) * attack;
                    const float t = (float) (age / sr); ++age;
                    if (t > 0.08f * decay) target *= fall;      // a short hold, then it falls
                    const float f = hz * (float) std::exp2 (s.drop / 12.0 * std::exp (-t / dropTau));
                    phase += f / sr; if (phase >= 1) phase -= 1;
                    const float g = 0.6f + 3.4f * s.grit; boom = std::tanh (g * (float) std::sin (6.283185307179586 * phase)) / std::tanh (g) * env * subNow * 0.6f;
                    if (target < 1e-4f && env < 2e-4f) { env = target = 0; }
                }
                // ---- tail
                if (tailOn)
                {
                    tail += (s.tail - tail) * glide;
                    const float dry = std::max (std::fabs (L), std::fabs (R));
                    duck += (dry - duck) * (dry > duck ? duckUp : duckDown);
                    float x = 0.5f * (L + R); rumble += (x - rumble) * hp; x -= rumble;
                    for (int k = 0; k < kDiff; ++k) { float& d = mem[(size_t) (astart[k] + aat[k])]; const float y = d - 0.6f * x; d = x + 0.6f * y; x = y; if (++aat[k] == alen[k]) aat[k] = 0; }
                    float v[kLines], sum = 0;
                    for (int k = 0; k < kLines; ++k) { lp[k] += (mem[(size_t) (start[k] + at[k])] - lp[k]) * damp; v[k] = lp[k] * fb[k]; sum += v[k]; }
                    for (int k = 0; k < kLines; ++k) { mem[(size_t) (start[k] + at[k])] = x + v[k] - 0.25f * sum + 1e-20f; if (++at[k] == len[k]) at[k] = 0; }      // Householder: every line feeds every other
                    const float back = tail * 1.4f * (1 - 0.7f * std::min (1.0f, duck * 3));
                    L += back * (lp[0] - lp[2] + lp[4] - lp[6]); R += back * (lp[1] - lp[3] + lp[5] - lp[7]);
                }
                ch[0][i] = L + boom; ch[1][i] = R + boom;
            }
            pending = -1;
        }

        // one frame of the output, before the limiter; amount 0..1
        void clip (double* io, int nch, double ceiling, float amount)
        {
            clipNow += (amount - clipNow) * glide;
            if (clipNow < 1e-4f) { clipNow = 0; return; }
            const double drive = std::pow (10.0, 9.0 * clipNow / 20), top = ceiling, knee = 0.6 * ceiling, room = top - knee;
            for (int c = 0; c < nch; ++c)
            {
                const double x = io[c] * drive, a = std::fabs (x);
                io[c] = a <= knee ? x : std::copysign (knee + room * std::tanh ((a - knee) / room), x);
            }
        }
        bool clipping (float amount) const { return amount > 0 || clipNow > 0; }

    private:
        static constexpr int kLines = 8, kDiff = 4;
        float pole (double f) const { return 1 - (float) std::exp (-6.283185307179586 * f / sr); }
        float step (double secs) const { return 1 - (float) std::exp (-1.0 / (secs * sr)); }
        double sr = 48000, phase = 0; long age = 0;
        std::vector<float> mem; int len[kLines] {}, start[kLines] {}, at[kLines] {}, alen[kDiff] {}, astart[kDiff] {}, aat[kDiff] {};
        float subNow = 0, lp[kLines] {}, rumble = 0, lo[2] {}, lo2[2] {}, fast = 0, slow = 0, duck = 0, punch = 0, tail = 0, clipNow = 0;
        float env = 0, target = 0, hz = 45, pendVel = 0; int pending = -1, pendNote = 0, ringing = 0; struct Later { long left = -1; int note = 0; float vel = 0; }; std::array<Later, 8> later {};
        float glide = 0, damp = 0, hp = 0, low = 0, fastUp = 0, fastDown = 0, slowUp = 0, slowDown = 0, duckUp = 0, duckDown = 0, attack = 0;
        bool first = true;
    };
}
