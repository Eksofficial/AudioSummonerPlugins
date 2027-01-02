#pragma once

// Two cards that lay a sound over the one passing through: Noise (a riser's air) and Tone (a sweeping note). At Level 0, where they rest, what
// comes in goes out untouched; the fire brings them up.

#include "ConflagrationGraph.h"
#include <cmath>

namespace cfl
{
    class NoiseModule : public Module
    {
    public:
        const char* type() const override { return "noise"; }
        const char* title() const override { return "Noise"; }
        std::vector<PortDef> ins() const override { return { { "in", "In", Sig::Audio } }; }
        std::vector<PortDef> outs() const override { return { { "out", "Out", Sig::Audio } }; }
        std::vector<ParamDef> params() const override { return { { "level", "Level", 0.0f }, { "colour", "Colour", 0.5f }, { "width", "Width", 0.7f } }; }
        void reset() override { a = 0x9e3779b9u; b = 0x7f4a7c15u; lo[0] = lo[1] = hi[0] = hi[1] = 0.0; }
        void prepare (double s) override { Module::prepare (s); reset(); }
        void process (const Context&, const Val* in, Val* out) override
        {
            const double level = param (0), colour = param (1), width = param (2);
            out[0] = in[0];
            const double l = rnd (a), r = rnd (b);
            // under the middle a low-pass that opens, over it a high-pass that climbs: sweeping Colour up is the riser
            const double fLo = colour < 0.5 ? 120.0 * std::pow (150.0, colour * 2.0) : 18000.0, fHi = colour > 0.5 ? 30.0 * std::pow (300.0, (colour - 0.5) * 2.0) : 10.0;
            const double kl = 1.0 - std::exp (-6.283185307 * std::min (fLo, sr * 0.45) / sr), kh = 1.0 - std::exp (-6.283185307 * std::min (fHi, sr * 0.45) / sr);
            const double n[2] = { l, l + (r - l) * width };
            double y[2];
            for (int c = 0; c < 2; ++c) { lo[c] += (n[c] - lo[c]) * kl; hi[c] += (lo[c] - hi[c]) * kh; y[c] = lo[c] - hi[c]; }
            const double g = 0.5 * level * level;
            out[0].l += y[0] * g; out[0].r += y[1] * g;
        }
    private:
        static double rnd (unsigned& s) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (double) s / 2147483648.0 - 1.0; }
        unsigned a = 0x9e3779b9u, b = 0x7f4a7c15u; double lo[2] {}, hi[2] {};
    };

    class ToneModule : public Module
    {
    public:
        const char* type() const override { return "tone"; }
        const char* title() const override { return "Tone"; }
        std::vector<PortDef> ins() const override { return { { "in", "In", Sig::Audio } }; }
        std::vector<PortDef> outs() const override { return { { "out", "Out", Sig::Audio } }; }
        static inline const char* const kWaves[4] = { "Sine", "Tri", "Saw", "Square" };
        std::vector<ParamDef> params() const override { return { { "level", "Level", 0.0f }, { "pitch", "Pitch", 0.3f }, { "wave", "Wave", 0.6f, kWaves, 4 }, { "spread", "Spread", 0.3f } }; }
        static double hz (float v) { return 40.0 * std::pow (2.0, 7.0 * (double) v); }     // 40 Hz to 5.1 kHz
        std::string valueText (int k, float v) const override
        {
            if (k != 1) return {};
            const double f = hz (v); char t[24]; if (f < 1000.0) std::snprintf (t, sizeof t, "%dHz", (int) std::lround (f)); else std::snprintf (t, sizeof t, "%.1fk", f / 1000.0); return t;
        }
        void reset() override { ph[0] = 0.0; ph[1] = 0.25; tri[0] = tri[1] = 0.0; }
        void prepare (double s) override { Module::prepare (s); reset(); }
        void process (const Context&, const Val* in, Val* out) override
        {
            const double level = param (0), f = hz (param (1)), spread = param (3) * 0.012; const int wave = stepOf (param (2), 4);
            out[0] = in[0];
            double y[2];
            for (int c = 0; c < 2; ++c)
            {
                const double dt = std::min (0.45, f * (c == 0 ? 1.0 - spread : 1.0 + spread) / sr);
                ph[c] += dt; ph[c] -= std::floor (ph[c]); const double p = ph[c];
                if (wave == 0) y[c] = std::sin (6.283185307 * p);
                else if (wave == 2) y[c] = 2.0 * p - 1.0 - blep (p, dt);
                else
                {
                    const double q = p + 0.5 - std::floor (p + 0.5), sq = (p < 0.5 ? 1.0 : -1.0) + blep (p, dt) - blep (q, dt);
                    if (wave == 3) y[c] = sq * 0.7;
                    else { tri[c] += 4.0 * dt * sq - tri[c] * 0.0005; y[c] = tri[c]; }
                }
            }
            const double g = 0.35 * level * level;
            out[0].l += y[0] * g; out[0].r += y[1] * g;
        }
    private:
        static double blep (double t, double dt) { if (t < dt) { t /= dt; return t + t - t * t - 1.0; } if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; } return 0.0; }
        double ph[2] { 0.0, 0.25 }, tri[2] {};
    };
}
