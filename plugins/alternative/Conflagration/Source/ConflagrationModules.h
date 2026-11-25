#pragma once

// Conflagration modules, stage 1: Input, Filter, Drive, Out, Return.
// Every dial is 0..1; the mapping to Hz and so on is in each module.

#include "ConflagrationGraph.h"

namespace cfl
{
    // the track
    class InputModule : public Module
    {
    public:
        const char* type() const override { return "input"; }
        const char* title() const override { return "Input"; }
        std::vector<PortDef> outs() const override { return { { "out", "Out", Sig::Audio } }; }
        std::vector<ParamDef> params() const override { return { { "level", "Level", 0.8f } }; }
        void process (const Context& c, const Val*, Val* out) override { const double g = 1.25 * param (0); out[0] = { c.inL * g, c.inR * g }; }
    };

    // the world: the sum of every Out is what the plugin returns
    class OutModule : public Module
    {
    public:
        const char* type() const override { return "out"; }
        const char* title() const override { return "Out"; }
        std::vector<PortDef> ins() const override { return { { "in", "In", Sig::Audio } }; }
        std::vector<ParamDef> params() const override { return { { "level", "Level", 0.8f } }; }
        bool isSink() const override { return true; }
        Val sinkValue() const override { return v; }
        void process (const Context&, const Val* in, Val*) override { const double g = 1.25 * param (0); v = { in[0].l * g, in[0].r * g }; }
    private:
        Val v;
    };

    // delays what goes through it by one sample: the way to make a loop
    class ReturnModule : public Module
    {
    public:
        const char* type() const override { return "return"; }
        const char* title() const override { return "Return"; }
        std::vector<PortDef> ins() const override { return { { "in", "In", Sig::Audio } }; }
        std::vector<PortDef> outs() const override { return { { "out", "Out", Sig::Audio } }; }
        bool breaksCycle() const override { return true; }
        void process (const Context&, const Val* in, Val* out) override { out[0] = in[0]; }
    };

    // a low-pass (a trapezoidal state-variable filter, steady at any cutoff); the control input moves the cutoff by up to two octaves
    class FilterModule : public Module
    {
    public:
        const char* type() const override { return "filter"; }
        const char* title() const override { return "Filter"; }
        std::vector<PortDef> ins() const override { return { { "in", "In", Sig::Audio }, { "cv", "Cutoff CV", Sig::Control } }; }
        std::vector<PortDef> outs() const override { return { { "out", "Out", Sig::Audio } }; }
        std::vector<ParamDef> params() const override { return { { "cut", "Cutoff", 0.55f }, { "res", "Reso", 0.3f } }; }
        void reset() override { for (auto& v : ic1) v = 0.0; for (auto& v : ic2) v = 0.0; tick = 0; }
        static double cutoffHz (double v, double cv) { return 80.0 * std::pow (250.0, v) * std::pow (2.0, cv * 2.0); }
        void process (const Context&, const Val* in, Val* out) override
        {
            if ((tick++ & 7) == 0)
            {
                const double fc = sk::clampd (cutoffHz (param (0), in[1].l), 20.0, sr * 0.45);
                const double q = 0.7 + param (1) * 7.3;
                g = std::tan (sk::pi * fc / sr);
                const double k = 1.0 / q;
                a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2;
            }
            out[0] = { run (0, in[0].l), run (1, in[0].r) };
        }
    private:
        inline double run (int ch, double x)
        {
            const double v3 = x - ic2[ch], v1 = a1 * ic1[ch] + a2 * v3, v2 = ic2[ch] + a2 * ic1[ch] + a3 * v3;
            ic1[ch] = 2.0 * v1 - ic1[ch]; ic2[ch] = 2.0 * v2 - ic2[ch];
            return v2;
        }
        double g = 0.1, a1 = 1.0, a2 = 0.0, a3 = 0.0, ic1[2] {}, ic2[2] {};
        int tick = 0;
    };

    // tanh saturation, level-compensated so a half-scale signal stays about half-scale
    class DriveModule : public Module
    {
    public:
        const char* type() const override { return "drive"; }
        const char* title() const override { return "Drive"; }
        std::vector<PortDef> ins() const override { return { { "in", "In", Sig::Audio }, { "cv", "Amount CV", Sig::Control } }; }
        std::vector<PortDef> outs() const override { return { { "out", "Out", Sig::Audio } }; }
        std::vector<ParamDef> params() const override { return { { "amt", "Amount", 0.4f } }; }
        void process (const Context&, const Val* in, Val* out) override
        {
            const double amt = std::clamp (param (0) + in[1].l * 0.4, 0.0, 1.0);
            const double g = 1.0 + amt * 30.0, comp = 0.5 / std::tanh (0.5 * g);
            out[0] = { std::tanh (in[0].l * g) * comp, std::tanh (in[0].r * g) * comp };
        }
    };

    inline std::unique_ptr<Module> makeModule (const std::string& type)
    {
        if (type == "input") return std::make_unique<InputModule>();
        if (type == "out") return std::make_unique<OutModule>();
        if (type == "return") return std::make_unique<ReturnModule>();
        if (type == "filter") return std::make_unique<FilterModule>();
        if (type == "drive") return std::make_unique<DriveModule>();
        return nullptr;
    }
}
