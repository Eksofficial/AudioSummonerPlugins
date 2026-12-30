#pragma once

// Chantry 2's crowd (plain C++), the first Chantry's: up to sixteen voices round you, each a late, drifting, filtered copy of the input at its own
// place. They come in one by one. Menace turns them darker, rougher and shakier. With Crowd at 0 it adds nothing.

#include "ChantryParams.h"
#include "SkDsp.h"
#include "SkPlace.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace chy
{
    class Crowd
    {
    public:
        static constexpr int kVoices = 16;

        void prepare (double rate)
        {
            sr = rate; ring.init ((int) (0.25 * sr) + 16);
            auto at48 = [this] (double c) { return sr == 48000.0 ? c : 1.0 - std::pow (1.0 - c, 48000.0 / sr); };
            cVoice = at48 (0.0008); cPeak = 1.0 - at48 (0.0003); glide = 1.0 - std::exp (-1.0 / (0.03 * sr)); smK = 1.0 - sk::timeCoef (0.010, sr);
            reset();
        }
        void reset()
        {
            ring.clear(); for (auto& v : cv) v = Voice(); tick = 0; act = 0.0; outPk = 0.0; placed = false; levelS = -1.0;
            for (int q = 0; q < kVoices; ++q) angDeg[q] = sk::Place::wrap ((0.5 + (double) q * 2.399963229728653) * 57.29577951308232);    // (so the window has places to show before anyone comes)
        }
        void setParams (const float* p)
        {
            count = p[pCrowd]; type = std::clamp ((int) std::lround (p[pCrowdType]), 0, 3); level = sk::dbToLin (p[pCrowdLvl]);
            scatter = p[pCrowdScatter] * 0.01; detune = p[pCrowdDetune] * 0.01; menace = p[pMenace] * 0.01; rearLin = sk::dbToLin (p[pRearLvl]);
        }

        // in = the sound as one channel; out = what the crowd adds to each slot (L R C LFE Ls Rs Lsr Rsr)
        void process (double in, int slots, double* out)
        {
            for (int c = 0; c < 8; ++c) out[c] = 0.0;
            if ((tick++ & 15) == 0) { if (tick > (1 << 30)) tick -= (1 << 30) - 256; update (slots); }
            ring.push (in);                                     // always listening, so a crowd that comes back does not replay old sound
            if (! (count > 0.0 || act > 0.0005)) return;
            normS += (norm - normS) * smK; levelS += (level - levelS) * smK;
            act = 0.0; double sum = 0.0;
            for (int q = 0; q < kVoices; ++q)
            {
                Voice& c = cv[(size_t) q];
                const double tg = std::clamp (count - q, 0.0, 1.0);
                c.g += (tg - c.g) * cVoice; act = std::max (act, c.g);
                c.d0 += (c.d0T - c.d0) * glide; c.depth += (c.depthT - c.depth) * glide; c.drive += (c.driveT - c.drive) * glide; c.hpK += (c.hpKT - c.hpK) * glide; c.lpK += (c.lpKT - c.lpK) * glide; c.trem += (c.tremT - c.trem) * glide;
                if (c.g < 0.0002) { c.lvl *= 0.999; c.turning = false; continue; }
                // the three slow waves turn by a rotation, set right from their phases at every control step
                if (! c.turning || (tick & 15) == 1)
                {
                    c.turning = true; const double p0[3] = { c.ph, c.tph, c.bph }, r0[3] = { c.rate, c.trRate, c.bRate };
                    for (int w = 0; w < 3; ++w) { const double a = sk::twoPi * p0[w], b = sk::twoPi * r0[w] / sr; c.wS[w] = std::sin (a); c.wC[w] = std::cos (a); c.tS[w] = std::sin (b); c.tC[w] = std::cos (b); }
                }
                for (int w = 0; w < 3; ++w) { const double q0 = c.wS[w]; c.wS[w] = q0 * c.tC[w] + c.wC[w] * c.tS[w]; c.wC[w] = c.wC[w] * c.tC[w] - q0 * c.tS[w]; }
                c.ph += c.rate / sr; if (c.ph > 1.0) c.ph -= 1.0; c.tph += c.trRate / sr; if (c.tph > 1.0) c.tph -= 1.0; c.bph += c.bRate / sr; if (c.bph > 1.0) c.bph -= 1.0;
                double y = ring.readCubic (std::clamp (c.d0 + c.depth * c.wS[0], 2.0, (double) (ring.size - 8)));
                c.hpS = c.hpK * c.hpS + (1.0 - c.hpK) * y; y -= c.hpS;
                c.lpS = c.lpK * c.lpS + (1.0 - c.lpK) * y; c.lpS2 = c.lpK * c.lpS2 + (1.0 - c.lpK) * c.lpS; y = c.lpS2;
                const double s = c.wS[1], trem = 1.0 - c.trem * (0.5 + 0.5 * s) * (0.5 + 0.5 * s);
                y *= trem * (0.75 + 0.25 * c.wS[2]);
                if (c.drive > 1.001) y = std::tanh (y * c.drive) / std::sqrt (c.drive);
                y *= c.g * levelS * normS; c.lvl = std::max (c.lvl * cPeak, std::abs (y)); sum += std::abs (y);
                for (int ch = 0; ch < slots; ++ch) out[ch] += y * c.pan[ch] * kGain;
            }
            outPk = std::max (outPk * cPeak, sum);
        }

        void fillView (std::array<float, kVoices>& lvl, std::array<float, kVoices>& ang, float& n, float& men, float& loud) const
        {
            for (int q = 0; q < kVoices; ++q) { lvl[(size_t) q] = (float) std::min (1.0, cv[(size_t) q].lvl * 4.0); ang[(size_t) q] = (float) angDeg[q]; }
            n = (float) count; men = (float) menace; loud = (float) std::min (1.0, outPk * 2.0);
        }

    private:
        static constexpr double kGain = 0.52;                   // as loud as it was in the first Chantry at its default Mix
        struct Voice { double wS[3] {}, wC[3] {}, tS[3] {}, tC[3] {}; bool turning = false; double tremT = 0.0, hpKT = 0.0, lpKT = 0.0, d0T = 800.0, depthT = 0.0, driveT = 1.0, d0 = 800.0, depth = 0.0, rate = 0.5, ph = 0.0, tph = 0.0, bph = 0.0, trRate = 5.0, bRate = 0.3, trem = 0.0, drive = 1.0, hpK = 0.0, lpK = 0.0, hpS = 0.0, lpS = 0.0, lpS2 = 0.0, g = 0.0, lvl = 0.0, r0 = 0, r1 = 0, r2 = 0, r3 = 0, pan[8] {}; bool init = false; };
        static double hash01 (unsigned s, int a) { unsigned long long z = ((unsigned long long) s * 0x9E3779B97F4A7C15ull) ^ ((unsigned long long) (a + 1) * 0xBF58476D1CE4E5B9ull); z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; z ^= z >> 31; return (double) (z >> 11) * (1.0 / 9007199254740992.0); }

        // the voices' character for the type and the menace, and where each sits
        void update (int slots)
        {
            const std::array<double, 7> key { count, (double) type, menace, scatter, detune, rearLin, (double) slots };
            if (! (count > 0.0 || act > 0.0005) || (placed && key == last)) return;
            last = key;
            struct Cfg { double d0, dSpan, rate0, rateSpan, depthMs, hp, lp, trem, trRate, drive; };
            static const Cfg cf[4] = { { 8.0, 40.0, 0.3, 0.7, 0.8, 900.0, 7500.0, 0.5, 9.0, 1.0 }, { 14.0, 55.0, 0.4, 0.8, 2.0, 150.0, 5000.0, 0.1, 0.5, 1.0 },
                                       { 10.0, 80.0, 0.6, 1.0, 2.8, 90.0, 2800.0, 0.15, 3.0, 1.5 }, { 2.0, 22.0, 5.5, 3.5, 3.5, 1800.0, 9000.0, 0.35, 14.0, 1.0 } };
            const Cfg& C = cf[type]; const double m = menace;
            norm = 5.0 / std::sqrt (std::max (1.0, count));
            if (! placed) normS = norm;
            if (levelS < 0.0) levelS = level;
            for (int q = 0; q < kVoices; ++q)
            {
                Voice& c = cv[(size_t) q];
                if (! c.init) { c.init = true; auto h = [&] (int a) { return hash01 (777u + (unsigned) q * 31u, a); }; c.r0 = h (1); c.r1 = h (2); c.r2 = h (3); c.r3 = h (4); c.ph = h (5); c.tph = h (6); c.bph = h (7); }
                const double dm = C.d0 + 1.6 * C.dSpan * scatter * c.r0 + 0.6 * q;
                c.d0T = std::max (3.0, dm * 0.001 * sr * (1.0 + 0.4 * m));
                c.rate = C.rate0 + C.rateSpan * c.r1;
                c.depthT = 2.0 * C.depthMs * 0.001 * sr * detune * (0.4 + 0.6 * c.r2) * (1.0 + 1.2 * m);
                c.depthT = std::min (c.depthT, c.d0T - 2.0 > 0.0 ? c.d0T - 2.0 : 0.0);
                c.hpKT = std::exp (-sk::twoPi * C.hp * (type == 2 ? 1.0 - 0.3 * m : 1.0) / sr);
                c.lpKT = std::exp (-sk::twoPi * std::min (0.45 * sr, C.lp * (type == 3 ? 1.0 + 0.3 * m : 1.0 - 0.55 * m)) / sr);
                c.tremT = std::min (0.95, C.trem + 0.5 * m * (1.0 - C.trem)); c.trRate = C.trRate * (0.7 + 0.6 * c.r3) * (1.0 + 0.5 * m);
                c.bRate = 0.15 + 0.4 * c.r3; c.driveT = C.drive + 4.0 * m;
                if (! placed) { c.d0 = c.d0T; c.depth = c.depthT; c.drive = c.driveT; c.hpK = c.hpKT; c.lpK = c.lpKT; c.trem = c.tremT; }
                const double a = 0.5 + (double) q * 2.399963229728653 + 0.9 * c.r1;       // each voice keeps its own place (a golden-angle walk)
                angDeg[q] = sk::Place::wrap (a * 57.29577951308232);
                for (int ch = 0; ch < 8; ++ch) c.pan[ch] = 0.0;
                if (slots <= 2) { const double p = std::clamp (std::sin (a) * 0.82, -1.0, 1.0), th = (p + 1.0) * 0.25 * sk::pi; if (slots == 1) c.pan[0] = 1.0; else { c.pan[0] = std::cos (th) * 1.4142; c.pan[1] = std::sin (th) * 1.4142; } }
                else { double gg[8]; sk::Place::gains (slots, angDeg[q], 1.0, gg); for (int ch = 0; ch < slots; ++ch) c.pan[ch] = ch == 3 ? 0.0 : gg[ch] * (ch >= 4 ? rearLin : 1.0); }
            }
            placed = true;
        }

        sk::Ring ring; std::array<Voice, kVoices> cv; std::array<double, 7> last {};
        double sr = 48000.0, count = 0.0, level = 0.5, levelS = -1.0, scatter = 0.5, detune = 0.4, menace = 0.0, rearLin = 1.0, act = 0.0, norm = 1.0, normS = 1.0, outPk = 0.0, angDeg[kVoices] {};
        double cVoice = 0.0008, cPeak = 0.9997, glide = 0.001, smK = 0.002; int type = 1, tick = 0; bool placed = false;
    };
}
