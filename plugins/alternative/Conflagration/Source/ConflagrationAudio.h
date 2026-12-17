#pragma once

// Conflagration audio modules: Vigil (a gate that watches a key), Offering (a mixer with a tithe), Static (noise with crackle).
// Reuses sk::Env, sk::Pink, sk::Brown, sk::Rng.

#include "ConflagrationGraph.h"

namespace cfl
{
    // Vigil: ducks its input while the Key is loud, and reopens a Hold after the key goes quiet. Ghost leaves a bleed through.
    // With nothing on Key it watches its own input. Its Gate output is high while open.
    class VigilModule : public Module
    {
    public:
        const char* type() const override { return "vigil"; }
        const char* title() const override { return "Vigil"; }
        std::vector<PortDef> ins() const override { return { { "in", "In", Sig::Audio }, { "key", "Key", Sig::Audio } }; }
        std::vector<PortDef> outs() const override { return { { "out", "Out", Sig::Audio }, { "gate", "Open", Sig::Gate } }; }
        std::vector<ParamDef> params() const override { return { { "thresh", "Threshold", 0.5f }, { "hold", "Hold", 0.3f }, { "ghost", "Ghost", 0.1f }, { "fade", "Fade", 0.3f } }; }
        void prepare (double s) override { Module::prepare (s); env.set (s, 0.002, 0.08); reset(); }
        void reset() override { env.v = 0.0; g = 1.0; quietFor = 1 << 30; }
        void process (const Context&, const Val* in, Val* out) override
        {
            const Val& k = connected (1) ? in[1] : in[0];
            const double e = env.process (0.5 * (k.l + k.r));
            const double thr = sk::dbToLin (-60.0 + param (0) * 50.0);                          // -60 .. -10 dB
            if (e > thr) quietFor = 0; else if (quietFor < (1 << 30)) ++quietFor;
            const bool open = quietFor >= (int) (0.01 * sr + param (1) * param (1) * 2.0 * sr);   // after the Hold
            const double ghost = param (2) * 0.5, target = open ? 1.0 : ghost;
            const double fade = 0.003 + param (3) * param (3) * 0.5;
            g += (target - g) * (1.0 - std::exp (-1.0 / (sr * (open ? fade : 0.003))));         // closes fast, reopens over Fade
            out[0] = { in[0].l * g, in[0].r * g };
            out[1] = { open ? 1.0 : 0.0, 0.0 };
        }
    private:
        sk::Env env; double g = 1.0; int quietFor = 1 << 30;
    };

    // Offering: four inputs, a level each, and a Tithe: a share of the mix goes to the second output.
    class OfferingModule : public Module
    {
    public:
        const char* type() const override { return "offering"; }
        const char* title() const override { return "Offering"; }
        std::vector<PortDef> ins() const override { return { { "a", "A", Sig::Audio }, { "b", "B", Sig::Audio }, { "c", "C", Sig::Audio }, { "d", "D", Sig::Audio } }; }
        std::vector<PortDef> outs() const override { return { { "out", "Out", Sig::Audio }, { "tithe", "Tithe", Sig::Audio } }; }
        std::vector<ParamDef> params() const override { return { { "a", "A", 0.8f }, { "b", "B", 0.8f }, { "c", "C", 0.8f }, { "d", "D", 0.8f }, { "tithe", "Tithe", 0.0f } }; }
        void process (const Context&, const Val* in, Val* out) override
        {
            double l = 0.0, r = 0.0;
            for (int i = 0; i < 4; ++i) { const double g = 1.25 * param (i); l += in[i].l * g; r += in[i].r * g; }
            const double t = param (4);
            out[0] = { l * (1.0 - t), r * (1.0 - t) };
            out[1] = { l * t, r * t };
        }
    };

    // Static: noise from white to pink to brown, with crackle (pops that come and go).
    class StaticModule : public Module
    {
    public:
        const char* type() const override { return "static"; }
        const char* title() const override { return "Static"; }
        std::vector<PortDef> outs() const override { return { { "out", "Out", Sig::Audio } }; }
        std::vector<ParamDef> params() const override { return { { "colour", "Colour", 0.5f }, { "crackle", "Crackle", 0.0f }, { "level", "Level", 0.5f } }; }
        void prepare (double s) override { Module::prepare (s); reset(); }
        void reset() override { rl.seed (11u); rr.seed (23u); pl = Pink(); pr = Pink(); bl = Brown(); br = Brown(); popL = popR = 0.0; }
        void process (const Context&, const Val*, Val* out) override
        {
            const double col = param (0), g = 1.25 * param (2) * 0.5;
            const double wl = rl.bip(), wr = rr.bip();
            const double a = col < 0.5 ? 1.0 - col * 2.0 : 0.0, b = col < 0.5 ? col * 2.0 : 2.0 - col * 2.0, c = col < 0.5 ? 0.0 : col * 2.0 - 1.0;   // white, pink, brown
            double l = a * wl * 0.5 + b * pl.process (wl) * 1.6 + c * bl.process (wl) * 1.2;
            double r = a * wr * 0.5 + b * pr.process (wr) * 1.6 + c * br.process (wr) * 1.2;
            const double dens = param (1) * param (1) * 200.0 / sr;                               // up to 200 pops a second
            if (rl.uni() < dens) popL = rl.bip() * 5.0;
            if (rr.uni() < dens) popR = rr.bip() * 5.0;
            l += popL; r += popR; popL *= 0.6; popR *= 0.6;
            out[0] = { l * g, r * g };
        }
    private:
        using Pink = sk::Pink; using Brown = sk::Brown;
        sk::Rng rl, rr; Pink pl, pr; Brown bl, br; double popL = 0.0, popR = 0.0;
    };

    // Siren: a plain tone generator to try the rest of the rack with. Five waves, a pitch you can bend with a control (1.0 = two octaves up),
    // and a gate: with nothing on Gate it drones; with a gate it plays a note that dies away over Decay.
    class SirenModule : public Module
    {
    public:
        static inline const char* const kWaves[5] = { "Sine", "Triangle", "Saw", "Square", "Pulse" };
        const char* type() const override { return "siren"; }
        const char* title() const override { return "Siren"; }
        std::vector<PortDef> ins() const override { return { { "pitch", "Pitch CV", Sig::Control }, { "gate", "Gate", Sig::Gate } }; }
        std::vector<PortDef> outs() const override { return { { "out", "Out", Sig::Audio } }; }
        std::vector<ParamDef> params() const override
        {
            return { { "wave", "Wave", 0.0f, kWaves, 5 }, { "pitch", "Pitch", 0.45f }, { "decay", "Release", 0.4f }, { "level", "Level", 0.5f }, { "width", "Width", 0.5f }, { "attack", "Attack", 0.1f }, { "sustain", "Sustain", 0.8f } };
        }
        void reset() override { ph = 0.0; env = 0.0; lastGate = false; stage = 0; }
        static double hzOf (double v) { return 27.5 * std::pow (2.0, v * 6.0); }        // A0 up six octaves (55 Hz is a fifth of the way)
        std::string valueText (int k, float v) const override { return k == 1 ? hzText (hzOf (v)) : std::string(); }
        void process (const Context&, const Val* in, Val* out) override
        {
            const int wave = stepOf (param (0), 5);
            const double f = std::clamp (hzOf (param (1)) * std::pow (2.0, in[0].l * 2.0), 8.0, sr * 0.45), dt = f / sr;
            // with a gate patched in, the Siren has its own VCA: attack, a short fall to the sustain, and the release when the gate lets go
            const bool gated = connected (1), gate = in[1].l > 0.5;
            if (gate && ! lastGate) stage = 1;
            if (! gate) stage = 3;
            lastGate = gate;
            double amp = 1.0;
            if (gated)
            {
                if (stage == 1) { env += 1.0 / (sr * (0.001 + param (5) * param (5) * 1.5)); if (env >= 1.0) { env = 1.0; stage = 2; } }
                else if (stage == 2) { const double sus = param (6); env = sus + (env - sus) * std::exp (-1.0 / (sr * 0.12)); }
                else env *= std::exp (-1.0 / (sr * (0.02 + param (2) * param (2) * 3.0)));
                amp = env;
            }
            double v;
            const double pw = 0.1 + 0.8 * param (4);
            switch (wave)
            {
                case 0: v = std::sin (sk::twoPi * ph); break;
                case 1: v = ph < 0.5 ? 4.0 * ph - 1.0 : 3.0 - 4.0 * ph; break;
                case 2: v = 2.0 * ph - 1.0 - blep (ph, dt); break;
                case 3: v = (ph < 0.5 ? 1.0 : -1.0) + blep (ph, dt) - blep (std::fmod (ph + 0.5, 1.0), dt); break;
                default: v = (ph < pw ? 1.0 : -1.0) + blep (ph, dt) - blep (std::fmod (ph + 1.0 - pw, 1.0), dt); break;
            }
            ph += dt; ph -= std::floor (ph);
            const double o = v * amp * param (3) * 1.2;
            out[0] = { o, o };
        }
    private:
        static double blep (double t, double dt)                                         // a band-limited step
        {
            if (t < dt) { t /= dt; return t + t - t * t - 1.0; }
            if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
            return 0.0;
        }
        double ph = 0.0, env = 0.0; int stage = 0; bool lastGate = false;
    };
}
