#pragma once

// AtlasAir.h: the air outdoors (courtyard, canyon, forest, open air). Plain C++17, no JUCE.
//
// Until 1.29.0 Atlas used Hollow's exterior tail: 8 delay lines of 8 to 23 ms in the forest. That is about one resonance every 9 Hz, each 2 Hz wide, so
// they were heard one by one (a metallic ring, up to 15 dB over what lay between them), on top of seven fixed slaps in the first 28 ms (a comb). Here:
//   input -> three short all-passes -> 16 lines (40 to 98 ms in the forest: about one resonance a Hz), slowly modulated, three decay bands
//   input -> 64 scattered echoes a speaker, thinning out over the first 70 to 120 ms (trunks, walls, cliffs), each speaker its own set
// The loudness and the decay of each type are close to what they were. A level change glides; a change of type fades out, is set up again and fades in;
// Off fades out and forgets its tail.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace atl
{
    class OutdoorAir
    {
    public:
        static constexpr int kLines = 16, kSpeakers = 7, kDiffusers = 3, kScatter = 64, kTypes = 4;

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            len = 64; while ((double) len < 0.32 * sr) len <<= 1; mask = len - 1;
            for (auto& l : line) l.assign ((size_t) len, 0.0f);
            for (auto& d : dif) d.assign ((size_t) len, 0.0f);
            hist.assign ((size_t) len, 0.0f);
            kLvl = (float) (1.0 - std::exp (-1.0 / (0.030 * sr))); fadeStep = (float) (1.0 / (0.030 * sr));
            reset();
        }
        void reset()   // exactly as a fresh one: the next set() takes effect at once
        {
            clear();
            cur = want = -1; lvl = lvlT = 0.0f; fade = 1.0f; on = false;
        }

        // type 0 to 3 (courtyard, canyon, forest, open air), anything under 0 is off; cheap to call at every control step
        void set (int type, double levelDb)
        {
            want = type < 0 ? -1 : std::min (type, kTypes - 1);
            if (want < 0) return;
            if (levelDb != dbNow) { dbNow = levelDb; lin = (float) std::pow (10.0, levelDb / 20.0); }
            lvlT = lin;
            if (cur < 0) { build (want); clear(); lvl = lvlT; fade = 1.0f; on = true; }   // it was silent: nothing to fade
        }
        bool sounding() const { return on; }   // false once it is off and faded out

        // out: 8 channels in the kit's order (L R C LFE Ls Rs Lsr Rsr), overwritten
        void process (const float* in, float* const* out, int n)
        {
            static const int spk[kSpeakers] = { 0, 1, 2, 4, 5, 6, 7 };
            float inPeak = 0.0f, tailPeak = 0.0f;
            for (int j = 0; j < n; ++j) inPeak = std::max (inPeak, std::abs (in[j]));
            if (cur < 0 || (idle && inPeak == 0.0f && want == cur))
            {
                for (int c = 0; c < 8; ++c) std::fill (out[c], out[c] + n, 0.0f);
                lvl = lvlT;
                return;
            }
            idle = false;
            for (int i = 0; i < kLines; ++i)
            {
                phase[i] += rate[i] * (float) n / (float) sr; if (phase[i] > kTwoPi) phase[i] -= kTwoPi;
                modStep[i] = (depth * std::sin (phase[i]) - mod[i]) / (float) n;
            }
            for (int j = 0; j < n; ++j)
            {
                if (want != cur)
                {
                    fade -= fadeStep;
                    if (fade <= 0.0f)
                    {
                        clear();
                        if (want < 0) { cur = -1; fade = 1.0f; on = false; for (int c = 0; c < 8; ++c) std::fill (out[c] + j, out[c] + n, 0.0f); return; }
                        build (want); fade = 0.0f; lvl = lvlT;
                    }
                }
                else if (fade < 1.0f) fade = std::min (1.0f, fade + fadeStep);
                lvl += (lvlT - lvl) * kLvl;
                const float g = lvl * fade, ge = g * earlyGain, gt = g * tailGain;

                hist[(size_t) w] = std::isfinite (in[j]) ? in[j] : 0.0f;
                float x = hist[(size_t) ((w - pre) & mask)];
                for (int k = 0; k < kDiffusers; ++k)
                {
                    float* r = dif[k].data(); const float d = r[(w - difLen[k]) & mask], v = x - 0.6f * d;
                    r[w] = v; x = 0.6f * v + d;
                }
                float h[kLines];
                for (int i = 0; i < kLines; ++i)
                {
                    mod[i] += modStep[i];
                    const float p = (float) lineLen[i] + mod[i]; const int q = (int) p; const float f = p - (float) q;
                    const float* L = line[i].data();
                    const float a = L[(w - q + 1) & mask], b = L[(w - q) & mask], c = L[(w - q - 1) & mask], d = L[(w - q - 2) & mask];
                    const float c1 = 0.5f * (c - a), c2 = a - 2.5f * b + 2.0f * c - 0.5f * d, c3 = 0.5f * (d - a) + 1.5f * (b - c);
                    const float v = ((c3 * f + c2) * f + c1) * f + b;
                    z1[i] += (v - z1[i]) * aLow; z2[i] += (v - z2[i]) * aHigh;
                    h[i] = gLow[i] * z1[i] + gMid[i] * (z2[i] - z1[i]) + gHigh[i] * (v - z2[i]);
                }
                for (int s = 1; s < kLines; s <<= 1)
                    for (int i = 0; i < kLines; i += 2 * s)
                        for (int k = i; k < i + s; ++k) { const float a = h[k], b = h[k + s]; h[k] = a + b; h[k + s] = a - b; }
                for (int i = 0; i < kLines; ++i) line[i][(size_t) w] = 0.25f * (h[(i + 5) & 15] + (((i * 11) >> 1) & 1 ? x : -x));
                for (int s = 0; s < kSpeakers; ++s)
                {
                    float e = 0.0f; const float* H = hist.data();
                    for (int k = 0; k < kScatter; ++k) e += scatGain[s][k] * H[(w - scatLen[s][k]) & mask];
                    zScat[s] += (e - zScat[s]) * aScat;
                    out[spk[s]][j] = ge * zScat[s] + gt * h[2 * s + 1];
                }
                out[3][j] = 0.0f;
                w = (w + 1) & mask;
            }
            for (int i = 0; i < kLines; ++i) tailPeak = std::max (tailPeak, std::abs (z2[i]));
            // nothing going in and nothing left: rest until something comes
            quiet = inPeak == 0.0f && tailPeak < 1.0e-7f ? quiet + n : 0;
            if ((double) quiet > 0.35 * sr && want == cur) { clear(); idle = true; }
        }

    private:
        static constexpr float kTwoPi = 6.2831853f;
        struct Type { float t0, t1, rtLow, rtMid, rtHigh, preMs, spreadMs, tailDb, earlyDb, lpHz; };   // the lines from t0 to t1 (s), the decay in three bands (s), then the levels
        static const Type& type (int i)
        {
            static const Type t[kTypes] = {
                { 0.034f, 0.083f, 1.60f, 1.65f, 0.80f, 12.0f,  70.0f,  -4.0f,  -9.0f, 6000.0f },    // courtyard: close walls
                { 0.060f, 0.150f, 4.40f, 4.60f, 1.80f, 45.0f, 120.0f,   0.0f, -13.0f, 4500.0f },    // canyon: late and long
                { 0.040f, 0.098f, 1.15f, 1.35f, 0.50f,  6.0f,  75.0f,  -7.5f,  -9.0f, 5000.0f },    // forest: trunks all round, leaves take the top
                { 0.040f, 0.098f, 0.75f, 0.60f, 0.25f, 20.0f,  90.0f, -15.0f, -15.0f, 4000.0f } };  // open air: faint
            return t[i];
        }
        static bool prime (int n) { for (int k = 3; k * k <= n; k += 2) if (n % k == 0) return false; return true; }

        void clear()
        {
            for (auto& l : line) std::fill (l.begin(), l.end(), 0.0f);
            for (auto& d : dif) std::fill (d.begin(), d.end(), 0.0f);
            std::fill (hist.begin(), hist.end(), 0.0f);
            z1.fill (0.0f); z2.fill (0.0f); zScat.fill (0.0f); mod.fill (0.0f); modStep.fill (0.0f); phase = phase0;
            quiet = 0; idle = false; w = 0;
        }
        void build (int ty)
        {
            const Type& t = type (ty); cur = ty;
            uint32_t s = 0x9e37u + 77u * (uint32_t) ty;
            auto u = [&s] { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) ((double) s * (1.0 / 4294967296.0)); };
            double total = 0.0;
            for (int i = 0; i < kLines; ++i)
            {
                int d = (int) (sr * t.t0 * std::pow (t.t1 / t.t0, ((float) ((i * 7) % kLines) + 0.8f * u()) / (float) kLines)) | 1;
                while (! prime (d)) d += 2;
                lineLen[i] = d; total += d / sr;
                phase0[i] = kTwoPi * u(); rate[i] = kTwoPi * (0.15f + 0.55f * u());
                auto g = [&] (float rt) { return (float) std::pow (10.0, -3.0 * d / sr / rt); };
                gLow[i] = g (t.rtLow); gMid[i] = g (t.rtMid); gHigh[i] = g (t.rtHigh);
            }
            phase = phase0; depth = (float) (0.00035 * sr);
            aLow = (float) (1.0 - std::exp (-kTwoPi * 300.0 / sr)); aHigh = (float) (1.0 - std::exp (-kTwoPi * 2500.0 / sr)); aScat = (float) (1.0 - std::exp (-kTwoPi * t.lpHz / sr));
            static const float difMs[kDiffusers] = { 1.9f, 3.1f, 5.3f };
            for (int k = 0; k < kDiffusers; ++k) difLen[k] = std::max (1, (int) (difMs[k] * 0.001 * sr)) | 1;
            pre = (int) (t.preMs * 0.001 * sr);
            for (int sp = 0; sp < kSpeakers; ++sp)
            {
                float e = 0.0f;
                for (int k = 0; k < kScatter; ++k)
                {
                    const float f = ((float) k + u()) / (float) kScatter, ms = t.preMs + t.spreadMs * (0.55f * f * f + 0.45f * f);
                    scatLen[sp][k] = (int) (ms * 0.001 * sr);
                    const float a = std::pow (10.0f, -0.7f * f), sg = u() < 0.5f ? -1.0f : 1.0f;
                    scatGain[sp][k] = a * sg * (0.6f + 0.8f * u()); e += scatGain[sp][k] * scatGain[sp][k];
                }
                for (auto& g : scatGain[sp]) g /= std::sqrt (2.6f * e);
            }
            earlyGain = std::pow (10.0f, t.earlyDb / 20.0f);
            tailGain = std::pow (10.0f, t.tailDb / 20.0f) * std::sqrt (13.8f * (float) total / (float) kLines / t.rtMid) * 0.475f;
        }

        double sr = 48000.0, dbNow = 1.0e9;
        int len = 64, mask = 63, w = 0, pre = 0, cur = -1, want = -1, quiet = 0;
        bool on = false, idle = false;
        float lin = 1.0f, lvl = 0.0f, lvlT = 0.0f, fade = 1.0f, fadeStep = 0.001f, kLvl = 0.001f, earlyGain = 0.0f, tailGain = 0.0f, depth = 0.0f, aLow = 0.0f, aHigh = 0.0f, aScat = 1.0f;
        std::vector<float> line[kLines], dif[kDiffusers], hist;
        int lineLen[kLines] {}, difLen[kDiffusers] {}, scatLen[kSpeakers][kScatter] {};
        float scatGain[kSpeakers][kScatter] {};
        std::array<float, kLines> phase {}, phase0 {}, rate {}, mod {}, modStep {}, gLow {}, gMid {}, gHigh {}, z1 {}, z2 {};
        std::array<float, kSpeakers> zScat {};
    };
}
