#pragma once

// Nave: a stereo sound in, a 7.1 room out. It is Canopy's upmixer (the plugin's own engine, `cny::Dsp`) as a sink: where an Out is heard in stereo, a Nave
// is heard in eight channels (L R C LFE Ls Rs Lsr Rsr). Any sound of the rack can be spread: a drone, a mix, the whole track. The window shows
// the eight channels as lamps. On a stereo or 5.1 track the extra channels are folded into what the track has.

#include "ConflagrationGraph.h"
#include "../../../../retired/Canopy/Source/CanopyDsp.h"
#include <atomic>
#include <memory>

namespace cfl
{
    class NaveModule : public Module
    {
    public:
        const char* type() const override { return "nave"; }
        const char* title() const override { return "Nave"; }
        std::vector<PortDef> ins() const override { return { { "in", "In", Sig::Audio } }; }
        // the dials: Canopy's eight (centre, surround, depth, room, punch, bass), a slow drift of the ambience and the level; Spread widens a mono sound first
        std::vector<ParamDef> params() const override
        {
            return { { "centre", "Centre", 0.65f }, { "surround", "Surround", 0.5f }, { "depth", "Depth", 0.5f }, { "room", "Room", 0.35f },
                     { "punch", "Punch", 0.5f }, { "bass", "Bass", 0.5f }, { "movement", "Drift", 0.25f }, { "level", "Level", 0.667f }, { "spread", "Spread", 0.4f } };
        }
        bool isSink() const override { return true; }
        const double* sinkMulti() const override { return o; }

        void prepare (double s) override
        {
            Module::prepare (s);
            eng = std::make_unique<cny::Dsp>(); eng->prepare (s); eng->setLayoutMask (0xFF); eng->regenerate (1u);
            spare = std::make_unique<cny::Dsp> (*eng);
            for (double& d : o) d = 0.0;
            tick = 0;
            static const double ms[2][2] = { { 11.3, 17.9 }, { 13.7, 21.1 } };
            for (int c = 0; c < 2; ++c) for (int k = 0; k < 2; ++k) ap[c][k].init ((int) (ms[c][k] * 0.001 * s));
        }
        void reset() override
        {
            if (eng && spare) *eng = *spare;                             // a clean copy: the room, its wobble and its dice start over
            for (auto& side : ap) for (auto& a : side) a.clear();
            for (double& d : o) d = 0.0;
            tick = 0;
        }

        void process (const Context&, const Val* in, Val*) override
        {
            if (! eng) return;
            if ((tick++ & 15u) == 0) apply();
            const double sp = param (8), mono = 0.5 * (in[0].l + in[0].r);        // a mono sound has nothing to spread: two decorrelated copies of it are put to the sides
            const double l = in[0].l * (1.0 - 0.3 * sp) + 0.7 * sp * ap[0][1].run (ap[0][0].run (mono));
            const double r = in[0].r * (1.0 - 0.3 * sp) + 0.7 * sp * ap[1][1].run (ap[1][0].run (-mono));
            double i8[8] = { l, r, 0, 0, 0, 0, 0, 0 };
            eng->processMulti (i8, 8, o);
            for (int k = 0; k < 8; ++k)
            {
                if (! std::isfinite (o[k])) o[k] = 0.0;
                const float a = (float) std::abs (o[k]), cur = lv[k].load (std::memory_order_relaxed);
                lv[k].store (a > cur ? a : cur * 0.9997f, std::memory_order_relaxed);
            }
        }
        // for the window: how loud each of the eight channels has been lately
        float level (int k) const { return k >= 0 && k < 8 ? lv[k].load (std::memory_order_relaxed) : 0.0f; }

    private:
        void apply()
        {
            float v[cny::kNumParams];
            for (int i = 0; i < cny::kNumParams; ++i) v[i] = cny::kParams[i].def;
            v[cny::pCentre] = (float) param (0) * 100.0f;
            v[cny::pSurround] = (float) param (1) * 200.0f;
            v[cny::pDepth] = (float) param (2) * 100.0f;
            v[cny::pRoom] = (float) param (3) * 100.0f;
            v[cny::pPunch] = (float) param (4) * 100.0f;
            v[cny::pBass] = (float) param (5) * 100.0f;
            v[cny::pMovement] = (float) param (6) * 100.0f;
            v[cny::pLevel] = -24.0f + 36.0f * (float) param (7);
            v[cny::pSource] = (float) cny::sStereo;
            eng->setParams (v);
        }
        struct Allpass
        {
            std::vector<double> d; size_t w = 0;
            void init (int n) { d.assign ((size_t) std::max (2, n), 0.0); w = 0; }
            void clear() { std::fill (d.begin(), d.end(), 0.0); w = 0; }
            double run (double x) { const double z = d[w], y = -0.5 * x + z; d[w] = x + 0.5 * y; if (++w >= d.size()) w = 0; return y; }
        };
        Allpass ap[2][2];
        std::unique_ptr<cny::Dsp> eng, spare;
        double o[8] {};
        std::atomic<float> lv[8] {};
        unsigned tick = 0;
    };
}
