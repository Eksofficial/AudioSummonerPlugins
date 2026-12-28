#pragma once

// Conflagration modules made from engines the suite already has: Stair (SkShepard.h), Echo (SkDsp.h Ring), Reverb (SkDsp.h Fdn8)
// and Pitch (Aether's engine).

#include "ConflagrationGraph.h"
#include "SkShepard.h"
#include "../../Aether/Source/AetherEngine.h"

namespace cfl
{
    // Stair: an endless Shepard tone that climbs or sinks forever (the voice layout of Penrose and Ouroboros's Climb).
    class StairModule : public Module
    {
    public:
        const char* type() const override { return "stair"; }
        const char* title() const override { return "Stair"; }
        std::vector<PortDef> ins() const override { return { { "rate", "Rate CV", Sig::Control } }; }
        std::vector<PortDef> outs() const override { return { { "out", "Out", Sig::Audio } }; }
        std::vector<ParamDef> params() const override { return { { "rate", "Climb", 0.6f }, { "base", "Base", 0.3f }, { "narrow", "Narrow", 0.35f }, { "level", "Level", 0.4f } }; }
        void reset() override { U = 0.0; for (auto& p : ph) p = 0.0; }
        void process (const Context&, const Val* in, Val* out) override
        {
            const double octPerSec = (param (0) * 2.0 - 1.0) * 2.0 + in[0].l * 2.0;       // -2 .. +2 octaves a second, and the control adds
            U += octPerSec / sr; U -= std::floor (U);
            sk::shep::Voice v[sk::shep::kMaxVoices];
            sk::shep::layout (U, sk::shep::kMaxVoices, param (2), 0.0, v);
            const double f0 = 27.5 * std::pow (8.0, param (1)) * 4.0;                      // the centre pitch, 110 Hz to 880 Hz
            double s = 0.0;
            for (int k = 0; k < sk::shep::kMaxVoices; ++k)
            {
                const double f = f0 * std::pow (2.0, v[k].oct);
                if (f > sr * 0.45) continue;
                ph[k] += f / sr; ph[k] -= std::floor (ph[k]);
                s += std::sin (sk::twoPi * ph[k]) * v[k].amp;
            }
            const double g = param (3) * 0.8;
            out[0] = { s * g, s * g };
        }
    private:
        double U = 0.0, ph[sk::shep::kMaxVoices] {};
    };

    // Echo: a delay with a tone control in its loop; Wow turns it into a tape (a drifting delay time and a soft clip in the loop).
    class EchoModule : public Module
    {
    public:
        const char* type() const override { return "echo"; }
        const char* title() const override { return "Echo"; }
        std::vector<PortDef> ins() const override { return { { "in", "In", Sig::Audio }, { "cv", "Time CV", Sig::Control } }; }
        std::vector<PortDef> outs() const override { return { { "out", "Out", Sig::Audio } }; }
        std::vector<ParamDef> params() const override { return { { "time", "Time", 0.5f }, { "fb", "Feedback", 0.4f }, { "tone", "Tone", 0.6f }, { "wow", "Wow", 0.0f }, { "mix", "Mix", 0.4f } }; }
        void prepare (double s) override { Module::prepare (s); ringL.init ((int) (2.2 * s)); ringR.init ((int) (2.2 * s)); drift.set (s, 0.6); reset(); }
        void reset() override { rng.seed (77u); drift.v = drift.target = 0.5; drift.timer = 0.0; ringL.clear(); ringR.clear(); lpL = lpR = 0.0; cur = -1.0; n = 0; }
        static double secondsOf (double v) { return 0.01 * std::pow (150.0, v); }                     // 10 ms .. 1.5 s
        std::string valueText (int k, float v) const override { return k == 0 ? msText (secondsOf (v)) : k == 2 ? hzText (800.0 * std::pow (20.0, v)) : std::string(); }
        void process (const Context&, const Val* in, Val* out) override
        {
            const double target = secondsOf (param (0)) * std::pow (2.0, in[1].l) * sr;
            if (cur < 0.0) cur = target;
            cur += (target - cur) * 0.0004;                                                           // time changes glide (a tape-like pitch bend, no click)
            const double wow = param (3);
            const double mod = wow * ((drift.process (rng) - 0.5) * 0.02 + 0.002 * std::sin (6.2831853 * 0.4 * (double) n++ / sr)) * cur;
            const double d = std::clamp (cur + mod, 8.0, (double) ringL.size - 8.0);
            const double kept = fresh (d), eL = ringL.read (d) * kept, eR = ringR.read (d) * kept;
            const double damp = sk::lpCoef (800.0 * std::pow (20.0, param (2)), sr);                    // Tone: 800 Hz .. 16 kHz
            lpL = damp * lpL + (1.0 - damp) * eL; lpR = damp * lpR + (1.0 - damp) * eR;
            const double fb = param (1) * 0.95;
            auto loop = [&] (double x) { return wow > 0.01 ? std::tanh (x * (1.0 + wow)) / (1.0 + wow * 0.5) : x; };
            ringL.push (loop (in[0].l + lpL * fb)); ringR.push (loop (in[0].r + lpR * fb));
            const double m = param (4);
            out[0] = { in[0].l * (1.0 - m * 0.5) + eL * m, in[0].r * (1.0 - m * 0.5) + eR * m };
        }
    private:
        sk::Ring ringL, ringR; sk::Drift drift; sk::Rng rng; double lpL = 0, lpR = 0, cur = -1.0; long long n = 0;
    };

    // Reverb: the kit's eight-line feedback delay network (Hollow's and Warband's tail).
    class ReverbModule : public Module
    {
    public:
        const char* type() const override { return "reverb"; }
        const char* title() const override { return "Reverb"; }
        std::vector<PortDef> ins() const override { return { { "in", "In", Sig::Audio } }; }
        std::vector<PortDef> outs() const override { return { { "out", "Out", Sig::Audio } }; }
        std::vector<ParamDef> params() const override { return { { "size", "Size", 0.5f }, { "decay", "Decay", 0.5f }, { "tone", "Tone", 0.6f }, { "mix", "Mix", 0.3f } }; }
        void prepare (double s) override { Module::prepare (s); fdn.prepare (s, 2.5, 5151u); reset(); }
        void reset() override { fdn.restart(); last[0] = last[1] = last[2] = -1.0; tick = 0; }
        void process (const Context&, const Val* in, Val* out) override
        {
            if ((tick++ & 31) == 0 && (param (0) != last[0] || param (1) != last[1] || param (2) != last[2]))
            {
                last[0] = param (0); last[1] = param (1); last[2] = param (2);
                fdn.set (0.5 + param (0) * 1.9, 0.3 * std::pow (40.0, param (1)), 1500.0 * std::pow (10.0, param (2)), 1.0);   // Decay 0.3 .. 12 s, Tone 1.5 .. 15 kHz
            }
            double l, r; fdn.process (0.5 * (in[0].l + in[0].r), l, r);
            if (const double k = oldTail(); k < 1.0) { l *= k; r *= k; }
            const double m = param (3);
            out[0] = { in[0].l * (1.0 - m * 0.6) + l * m * 1.4, in[0].r * (1.0 - m * 0.6) + r * m * 1.4 };
        }
    protected:
        void clearTail() override { fdn.reset(); }
    private:
        sk::Fdn8 fdn; double last[3] { -1, -1, -1 }; int tick = 0;
    };

    // Pitch: Aether's live shifter as a module (the Live quality: its latency, 1024 samples at 48 kHz, is reported to the host).
    class PitchModule : public Module
    {
    public:
        const char* type() const override { return "pitch"; }
        const char* title() const override { return "Pitch"; }
        std::vector<PortDef> ins() const override { return { { "in", "In", Sig::Audio }, { "cv", "Pitch CV", Sig::Control } }; }
        std::vector<PortDef> outs() const override { return { { "out", "Out", Sig::Audio } }; }
        std::vector<ParamDef> params() const override { return { { "semi", "Pitch", 0.5f }, { "formant", "Formant", 0.5f }, { "mix", "Mix", 1.0f } }; }
        void prepare (double s) override { Module::prepare (s); engine.prepare (s); aether::Params p; p.quality = 0; p.mix = 1.0f; engine.set (p); reset(); }   // set now, so the latency is the Live one from the start
        void reset() override { engine.reset(); dry.clear(); dryR.clear(); lastSemi = 1e9; lastFormant = -1.0; tick = 0; }
        int latency() const override { return engine.latency(); }
        void process (const Context&, const Val* in, Val* out) override
        {
            if ((tick++ & 63) == 0)
            {
                const double semi = std::round ((param (0) * 48.0 - 24.0 + in[1].l * 12.0) * 20.0) / 20.0;   // a twentieth of a semitone steps
                if (semi != lastSemi || param (1) != lastFormant)
                {
                    lastSemi = semi; lastFormant = param (1);
                    aether::Params p; p.quality = 0; p.semitones = (float) std::clamp (semi, -24.0, 24.0); p.formant = param (1) * 24.0f - 12.0f; p.mix = 1.0f; p.link = true;
                    engine.set (p);
                }
            }
            float a = (float) in[0].l, b = (float) in[0].r;
            engine.process ((float) in[0].l, (float) in[0].r, a, b);
            const double m = param (2);
            // the dry path is delayed to line up with the shifted one
            const double dl = dry.push (in[0].l, engine.latency()), dr = dryR.push (in[0].r, engine.latency());
            out[0] = { dl * (1.0 - m) + a * m, dr * (1.0 - m) + b * m };
        }
    private:
        struct Delay
        {
            std::vector<double> buf = std::vector<double> (16384, 0.0); int pos = 0;
            void clear() { std::fill (buf.begin(), buf.end(), 0.0); pos = 0; }
            double push (double x, int d)
            {
                buf[(size_t) pos] = x; const int rp = (pos - std::clamp (d, 0, 16000) + 16384) & 16383; pos = (pos + 1) & 16383; return buf[(size_t) rp];
            }
        };
        aether::Engine engine; Delay dry, dryR; double lastSemi = 1e9, lastFormant = -1.0; int tick = 0;
    };
}
