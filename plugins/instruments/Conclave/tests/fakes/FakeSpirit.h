#pragma once
// Stand-ins for engines that are not in the checkout yet. Only found when Source/ has no header of that name (this folder is last in the include path).
#include "ConclaveSpirit.h"
#include <cmath>
namespace cnc
{
    template <int Kind, unsigned Acc> struct FakeSpirit : Spirit
    {
        double sr = 48000, ph = 0; float env = 0, dec = 1, lp = 0; bool down = false; int q = 0; std::uint32_t n = 1;
        void prepare (double s, int) override { sr = s; }
        void start (const NoteInfo& i, const LayerData*, std::uint32_t seed) override { ph = 0; env = 0.2f * i.velocity / 0.787f; n = seed | 1; down = true; q = 0; lp = 0; dec = Kind == 1 ? (float) std::exp (-3.0 / sr) : 1; }
        void release() override { down = false; dec = (float) std::exp (-30.0 / sr); }
        void render (SpiritBlock& b) override
        {
            float top = 0;
            for (int i = 0; i < kBlock; ++i)
            {
                if (i == b.strikeAt) { env = 0.2f * b.strikeVel; ph = 0; }
                ph += b.pitchHz[i] / sr; ph -= std::floor (ph); env *= dec; n = n * 1664525u + 1013904223u; const float ns = (float) (std::int32_t) n / 2147483648.0f;
                const double p = ph + (b.fm ? b.fm[i] * 8 / 6.2831853 : 0); float x = 0;
                if (Kind == 0) x = (float) (std::sin (6.2831853 * p) + 0.4 * std::sin (12.5663706 * p) + 0.2 * std::sin (18.8495559 * p)); else if (Kind == 1) x = (float) std::sin (6.2831853 * p); else { lp += (ns - lp) * 0.2f; x = 2 * lp; }
                x *= env; if (b.excite) { lp += (b.excite[i] - lp) * 0.1f; x += 0.3f * lp; }
                b.outL[i] = b.outR[i] = x; top = std::fmax (top, std::fabs (x));
            }
            q = top < 3e-5f ? q + kBlock : 0;
        }
        bool silent() const override { return q > sr * 0.05; }
        void view (SpiritView& v) const override { v.level = env; }
        unsigned accepts() const override { return Acc; }
        void bodyFilter (const float* in, float* out, int m) override { for (int i = 0; i < m; ++i) { lp += (in[i] - lp) * 0.1f; out[i] = lp; } }
        void choke() override { dec = (float) std::exp (-200.0 / sr); }
    };
}
