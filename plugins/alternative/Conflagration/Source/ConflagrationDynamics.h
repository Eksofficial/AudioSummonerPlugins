#pragma once

// Conflagration tone and dynamics modules, each after a eurorack module and simplified:
//   Altar  (NANO Modules CEQ)       a DJ-style three band EQ (each band can be killed) and a compressor you can push into saturation.
//   Scythe (Cosmotronic Messor)     a feed-forward stereo compressor with a side-chain filter, an external key, a Warm mode, a ratio that
//                                   goes past infinity to reshape transients, and the gain reduction as an output.
//   Scorch (Cosmotronic Aphelion)   three distortions (soft clip, wavefolder, RAT-style) blended by Character, a low cut, +12 dB, and a DJ filter.

#include "ConflagrationGraph.h"

namespace cfl
{
    namespace dyn
    {
        inline double dbOf (double lin) { return 20.0 * std::log10 (std::max (lin, 1.0e-9)); }
        inline double levelGain (double v) { return sk::dbToLin ((v - 0.8) * 30.0); }          // 0.8 is unity, 1 is +6 dB
        // a Linkwitz-Riley 24 dB split: two Butterworth sections in series
        struct Lr4
        {
            sk::Biquad lo[2], hi[2];
            void set (double sr, double f) { for (auto& b : lo) b.lowpass (sr, f, 0.7071); for (auto& b : hi) b.highpass (sr, f, 0.7071); }
            void reset() { for (auto& b : lo) b.reset(); for (auto& b : hi) b.reset(); }
            inline void split (double x, double& l, double& h) { l = lo[1].process (lo[0].process (x)); h = hi[1].process (hi[0].process (x)); }
        };
    }

    //==========================================================================
    class AltarModule : public Module
    {
    public:
        const char* type() const override { return "altar"; }
        const char* title() const override { return "Altar"; }
        std::vector<PortDef> ins() const override { return { { "in", "In", Sig::Audio } }; }
        std::vector<PortDef> outs() const override { return { { "out", "Out", Sig::Audio } }; }
        static inline const char* const kSpeed[2] = { "Fast", "Slow" };
        std::vector<ParamDef> params() const override
        {
            return { { "low", "Low", 0.5f }, { "mid", "Mid", 0.5f }, { "high", "High", 0.5f }, { "comp", "Comp", 0.3f }, { "speed", "Speed", 0.25f, kSpeed, 2 }, { "level", "Level", 0.8f } };
        }
        void prepare (double s) override { Module::prepare (s); reset(); }
        void reset() override
        {
            for (auto& c : ch) { c.a.reset(); c.b.reset(); }
            env = 0.0; grDb = 0.0;
            for (auto& c : ch) { c.a.set (sr, 220.0); c.b.set (sr, 2400.0); }
        }
        // 0 is dead silent (the band is killed), 0.5 is flat, 1 is +6 dB
        static double bandGain (double v)
        {
            if (v <= 0.002) return 0.0;
            return v >= 0.5 ? sk::dbToLin ((v - 0.5) * 12.0) : sk::dbToLin (-48.0 * std::pow ((0.5 - v) * 2.0, 1.5));
        }
        void process (const Context&, const Val* in, Val* out) override
        {
            const double gl = bandGain (param (0)), gm = bandGain (param (1)), gh = bandGain (param (2));
            double y[2];
            for (int c = 0; c < 2; ++c)
            {
                const double x = c == 0 ? in[0].l : in[0].r;
                double lo, rest, mid, hi; ch[c].a.split (x, lo, rest); ch[c].b.split (rest, mid, hi);
                y[c] = lo * gl + mid * gm + hi * gh;
            }
            // the compressor: one knob, a lower threshold and a higher ratio together, then the makeup
            const double amt = param (3);
            const bool slow = stepOf (param (4), 2) == 1;
            const double at = slow ? 0.03 : 0.005, rl = slow ? 0.4 : 0.08;
            const double peak = std::max (std::abs (y[0]), std::abs (y[1]));
            const double ca = std::exp (-1.0 / (at * sr)), cr = std::exp (-1.0 / (rl * sr));
            env = peak > env ? ca * env + (1.0 - ca) * peak : cr * env + (1.0 - cr) * peak;
            const double thr = -4.0 - amt * 30.0, ratio = 1.0 + amt * 7.0, over = dyn::dbOf (env) - thr;
            const double knee = 6.0;
            double target = 0.0;
            if (over > knee * 0.5) target = -over * (1.0 - 1.0 / ratio);
            else if (over > -knee * 0.5) { const double u = over + knee * 0.5; target = -(u * u / (2.0 * knee)) * (1.0 - 1.0 / ratio); }
            grDb = target;
            const double mk = sk::dbToLin (amt * 10.0 + (-grDb) * 0.0), g = sk::dbToLin (grDb) * mk * dyn::levelGain (param (5));
            double l = y[0] * g, r = y[1] * g;
            if (amt > 0.6) { const double d = 1.0 + (amt - 0.6) * 6.0; l = std::tanh (l * d) / d * (1.0 + (d - 1.0) * 0.4); r = std::tanh (r * d) / d * (1.0 + (d - 1.0) * 0.4); }   // pushed hard it saturates
            out[0] = { l, r };
        }
    private:
        struct Chan { dyn::Lr4 a, b; };
        Chan ch[2]; double env = 0.0, grDb = 0.0;
    };

    //==========================================================================
    class ScytheModule : public Module
    {
    public:
        const char* type() const override { return "scythe"; }
        const char* title() const override { return "Scythe"; }
        std::vector<PortDef> ins() const override { return { { "in", "In", Sig::Audio }, { "key", "Key", Sig::Audio } }; }
        std::vector<PortDef> outs() const override { return { { "out", "Out", Sig::Audio }, { "gr", "Reduction", Sig::Control } }; }
        static inline const char* const kSc[3] = { "Off", "High-pass", "Low-pass" };
        static inline const char* const kWarm[2] = { "Off", "On" };
        std::vector<ParamDef> params() const override
        {
            return { { "attack", "Attack", 0.3f }, { "release", "Release", 0.45f }, { "thresh", "Thresh", 0.4f }, { "ratio", "Ratio", 0.4f }, { "gain", "Gain", 0.2f },
                     { "sc", "Key filter", stepValue (0, 3), kSc, 3 }, { "scfreq", "Key Hz", 0.4f }, { "warm", "Warm", 0.25f, kWarm, 2 } };
        }
        void reset() override { sc.reset(); gr = 0.0; lv = 0.0; lastMode = -1; }
        void process (const Context&, const Val* in, Val* out) override
        {
            const int mode = stepOf (param (5), 3);
            if ((tick++ & 31) == 0 && (mode != lastMode || param (6) != lastF))
            {
                lastMode = mode; lastF = param (6);
                const double f = 20.0 * std::pow (500.0, param (6));                       // 20 Hz .. 10 kHz
                if (mode == 1) sc.highpass (sr, f, 0.7071); else if (mode == 2) sc.lowpass (sr, f, 0.7071); else sc.bypass();
            }
            const Val& k = connected (1) ? in[1] : in[0];
            const double det = std::abs (sc.process (std::max (std::abs (k.l), std::abs (k.r))));   // the key's level, through the key filter
            const double ac = std::exp (-1.0 / ((0.0001 * std::pow (1000.0, param (0))) * sr)), rc = std::exp (-1.0 / ((0.01 * std::pow (200.0, param (1))) * sr));   // 0.1 ms..100 ms, 10 ms..2 s
            lv = det > lv ? ac * lv + (1.0 - ac) * det : rc * lv + (1.0 - rc) * det;
            const double thr = -param (2) * 40.0, over = dyn::dbOf (lv) - thr;
            const double rt = param (3), slope = rt < 0.8 ? rt / 0.8 * 0.95 : 0.95 + (rt - 0.8) / 0.2 * 0.55;      // 1:1 up to about infinity, then past it: a louder key gets quieter
            double target = 0.0;
            if (over > 1.5) target = -over * slope; else if (over > -1.5) { const double u = over + 1.5; target = -(u * u / 6.0) * slope; }
            target = std::max (target, -60.0);
            const double sm = target < gr ? ac : rc;                                                                 // reduction deepening is the attack, letting go is the release
            gr = sm * gr + (1.0 - sm) * target;
            double l = in[0].l, r = in[0].r;
            if (stepOf (param (7), 2) == 1) { l = std::tanh (l * 1.4) / 1.25; r = std::tanh (r * 1.4) / 1.25; }      // Warm: a little tube
            const double g = sk::dbToLin (gr + param (4) * 24.0);
            out[0] = { l * g, r * g };
            out[1] = { std::clamp (-gr / 24.0, 0.0, 1.0), 0.0 };
        }
    private:
        sk::Biquad sc; double gr = 0.0, lv = 0.0, lastF = -1.0; int lastMode = -1, tick = 0;
    };

    //==========================================================================
    class ScorchModule : public Module
    {
    public:
        const char* type() const override { return "scorch"; }
        const char* title() const override { return "Scorch"; }
        std::vector<PortDef> ins() const override { return { { "in", "In", Sig::Audio }, { "drive", "Drive CV", Sig::Control } }; }
        std::vector<PortDef> outs() const override { return { { "out", "Out", Sig::Audio } }; }
        static inline const char* const kBoost[2] = { "0 dB", "+12 dB" };
        static inline const char* const kCut[2] = { "Off", "On" };
        std::vector<ParamDef> params() const override
        {
            return { { "drive", "Drive", 0.4f }, { "char", "Character", 0.0f }, { "boost", "Boost", 0.25f, kBoost, 2 }, { "cut", "Low cut", 0.25f, kCut, 2 },
                     { "filter", "Filter", 0.5f }, { "mix", "Mix", 1.0f }, { "level", "Level", 0.8f } };
        }
        void reset() override { for (auto& c : ch) { c.hp.reset(); c.lp.reset(); c.f1.reset(); c.f2.reset(); c.rat = 0.0; } lastFilt = -1.0; lastCut = -1; tick = 0; }
        void prepare (double s) override { Module::prepare (s); for (auto& c : ch) c.hp.highpass (s, 150.0, 0.7071); reset(); }
        static double fold (double x) { return std::sin (std::clamp (x, -3.0, 3.0) * 1.5707963); }
        void process (const Context&, const Val* in, Val* out) override
        {
            const double drv = std::clamp (param (0) + in[1].l * 0.5, 0.0, 1.0);
            const double pre = sk::dbToLin (drv * 30.0 + (stepOf (param (2), 2) == 1 ? 12.0 : 0.0));
            const double chr = param (1), wOd = chr < 0.5 ? 1.0 - chr * 2.0 : 0.0, wFd = chr < 0.5 ? chr * 2.0 : 1.0 - (chr - 0.5) * 2.0, wRat = chr < 0.5 ? 0.0 : (chr - 0.5) * 2.0;
            const bool cut = stepOf (param (3), 2) == 1;
            const double f = param (4) + in[1].l * 0.0;
            if ((tick++ & 31) == 0 && (f != lastFilt))
            {
                lastFilt = f;
                if (f < 0.5) { const double hz = 20000.0 * std::pow (80.0 / 20000.0, (0.5 - f) * 2.0); for (auto& c : ch) { c.f1.lowpass (sr, hz, 0.8); c.f2.lowpass (sr, hz, 0.8); } }
                else { const double hz = 20.0 * std::pow (8000.0 / 20.0, (f - 0.5) * 2.0); for (auto& c : ch) { c.f1.highpass (sr, hz, 0.8); c.f2.highpass (sr, hz, 0.8); } }
            }
            const bool flat = std::abs (f - 0.5) < 0.02;
            const double mix = param (5), lvl = dyn::levelGain (param (6)), ratLp = sk::lpCoef (3500.0, sr);
            double y[2];
            for (int c = 0; c < 2; ++c)
            {
                const double dry = c == 0 ? in[0].l : in[0].r;
                double x = cut ? ch[c].hp.process (dry) : dry;
                x *= pre;
                const double od = std::tanh (x), fd = fold (x * 0.5) * 0.9;
                ch[c].rat = ratLp * ch[c].rat + (1.0 - ratLp) * x;                                   // the RAT's op-amp runs out of speed up high
                const double rx = ch[c].rat * 1.5, rt = rx > 0.0 ? 0.75 * std::tanh (rx / 0.75 * 2.5) : 0.6 * std::tanh (rx / 0.6 * 2.5);
                double wet = od * wOd + fd * wFd + rt * 1.1 * wRat;
                wet *= 0.7;
                y[c] = dry * (1.0 - mix) + wet * mix;
                if (! flat) y[c] = ch[c].f2.process (ch[c].f1.process (y[c]));                       // the DJ filter sits after the distortion
                y[c] *= lvl;
            }
            out[0] = { y[0], y[1] };
        }
    private:
        struct Chan { sk::Biquad hp, lp, f1, f2; double rat = 0.0; };
        Chan ch[2]; double lastFilt = -1.0; int lastCut = -1, tick = 0;
    };
}
