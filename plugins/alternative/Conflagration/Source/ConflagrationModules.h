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
        std::string valueText (int k, float v) const override { return k == 0 ? dbText (1.25 * v) : std::string(); }
    };

    // the world: the sum of every Out is what the plugin returns
    class OutModule : public Module
    {
    public:
        const char* type() const override { return "out"; }
        const char* title() const override { return "Out"; }
        std::vector<PortDef> ins() const override { return { { "in", "In", Sig::Audio } }; }
        // Level, and Pan (a balance: 50 % leaves the sound as it was, so patches from before the dial sound the same)
        std::vector<ParamDef> params() const override { return { { "level", "Level", 0.8f }, { "pan", "Pan", 0.5f } }; }
        bool isSink() const override { return true; }
        Val sinkValue() const override { return v; }
        void process (const Context&, const Val* in, Val*) override
        {
            const double g = 1.25 * param (0), p = param (1), gl = std::min (1.0, 2.0 * (1.0 - p)), gr = std::min (1.0, 2.0 * p);
            v = { in[0].l * g * gl, in[0].r * g * gr };
            peakL = std::max (std::abs (v.l), peakL * 0.99985); peakR = std::max (std::abs (v.r), peakR * 0.99985);   // a meter: a peak that falls slowly
        }
        std::string valueText (int k, float v_) const override
        {
            if (k == 0) return dbText (1.25 * v_);
            if (k == 1) { const int c = (int) std::lround ((v_ - 0.5f) * 200.0f); return c == 0 ? "C" : (c < 0 ? "L" : "R") + std::to_string (std::abs (c)); }
            return {};
        }
        float meterL() const { return (float) peakL; }
        float meterR() const { return (float) peakR; }
    private:
        Val v; double peakL = 0.0, peakR = 0.0;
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

    // Filter, after Modbap's Meridian: four kinds (OTA, Ladder, Comb, Formant), four modes, Drive, a Phase shift, a Ping that rings it and a
    // low-pass gate. Dials: Cutoff, Reso, Type, Mode, Drive, Phase, LPG, Ping. The Cutoff CV moves the cutoff by up to two octaves.
    //   OTA     a 12 dB state-variable filter: LP, HP, BP, Notch
    //   Ladder  a 24 dB zero-delay ladder: LP, HP, BP, Notch (they come from the four stages)
    //   Comb    a delay tuned to the Cutoff: LP = positive feedback (every harmonic), HP = negative feedback (odd harmonics),
    //           BP = a damped, ringing resonator, Notch = feed-forward (notches at the harmonics)
    //   Formant three vowel resonances; Cutoff sweeps A E I O U, Reso is how sharp, Mode picks the voice (Bass, Tenor, Alto, Soprano)
    // Ping: a gate on the third jack hits the filter with a click, so a high Reso rings. LPG: the same gate opens the filter and the level
    // like a vactrol, and they close again.
    class FilterModule : public Module
    {
    public:
        static inline const char* const kTypes[4] = { "OTA", "Ladder", "Comb", "Formant" };
        static inline const char* const kModes[4] = { "LP", "HP", "BP", "Notch" };
        const char* type() const override { return "filter"; }
        const char* title() const override { return "Filter"; }
        std::vector<PortDef> ins() const override { return { { "in", "In", Sig::Audio }, { "cv", "Cutoff CV", Sig::Control }, { "ping", "Ping", Sig::Gate } }; }
        std::vector<PortDef> outs() const override { return { { "out", "Out", Sig::Audio } }; }
        std::vector<ParamDef> params() const override
        {
            return { { "cut", "Cutoff", 0.55f }, { "res", "Reso", 0.3f }, { "type", "Type", 0.0f, kTypes, 4 }, { "mode", "Mode", 0.0f, kModes, 4 },
                     { "drive", "Drive", 0.0f }, { "phase", "Phase", 0.0f }, { "lpg", "LPG", 0.0f }, { "pingamt", "Ping", 0.5f } };
        }
        void prepare (double s) override { Module::prepare (s); ringL.init ((int) (0.0275 * s) + 8); ringR.init ((int) (0.0275 * s) + 8); ffL.init ((int) (0.0275 * s) + 8); ffR.init ((int) (0.0275 * s) + 8); reset(); }
        void reset() override
        {
            for (int c = 0; c < 2; ++c) { ic1[c] = ic2[c] = 0.0; for (auto& v : ls[c]) v = 0.0; for (auto& b : fb[c]) { b[0] = b[1] = 0.0; } for (auto& v : apz[c]) v = 0.0; cdamp[c] = 0.0; }
            ringL.clear(); ringR.clear(); ffL.clear(); ffR.clear(); tick = 0; env = 0.0; lastGate = false; pingLeft = 0.0;
        }
        static double cutoffHz (double v, double cv) { return 80.0 * std::pow (250.0, v) * std::pow (2.0, cv * 2.0); }
        std::string valueText (int k, float v) const override
        {
            if (k == 0) return stepOf (param (2), 4) == 3 ? std::string() : hzText (cutoffHz (v, 0.0));     // a Formant filter's dial is a vowel, not a frequency
            return {};
        }

        void process (const Context&, const Val* in, Val* out) override
        {
            const int ty = stepOf (param (2), 4), md = stepOf (param (3), 4);
            const double reso = param (1), drive = param (4), phase = param (5), lpg = param (6);
            // the gate: Ping clicks the filter; LPG opens it like a vactrol
            const bool gate = in[2].l > 0.5, haveGate = connected (2);
            if (gate && ! lastGate) pingLeft = param (7) * 0.5;
            lastGate = gate;
            const double target = gate ? 1.0 : 0.0;
            env += (target - env) * (target > env ? 1.0 - std::exp (-1.0 / (0.002 * sr)) : 1.0 - std::exp (-1.0 / (0.18 * sr)));
            double lpgOpen = 1.0;
            if (haveGate && lpg > 0.001) lpgOpen = env;
            double impulse = pingLeft; pingLeft = 0.0;

            if ((tick++ & 7) == 0)
            {
                double cut = cutoffHz (param (0), in[1].l);
                if (haveGate && lpg > 0.001) cut *= std::pow (2.0, -(1.0 - env) * lpg * 7.0);
                fc = sk::clampd (cut, 20.0, sr * 0.45);
                g = std::tan (sk::pi * fc / sr);
                const double q = 0.7 + reso * 7.3, kk = 1.0 / q;
                a1 = 1.0 / (1.0 + g * (g + kk)); a2 = g * a1; a3 = g * a2; kSvf = kk;
                G = g / (1.0 + g); kLad = std::min (3.9, reso * 4.0);
                apK = (g - 1.0) / (g + 1.0);
                combDelay = std::clamp (sr / fc, 3.0, (double) ringL.size - 6.0);
            }
            const double dg = 1.0 + drive * 8.0, dcomp = 0.5 / std::tanh (0.5 * dg);
            double ch[2] = { in[0].l + impulse, in[0].r + impulse }, res[2];
            for (int c = 0; c < 2; ++c)
            {
                double x = ch[c];
                if (drive > 0.01) x = std::tanh (x * dg) * dcomp;
                double y = 0.0;
                switch (ty)
                {
                    case 0: y = ota (c, x, md); break;
                    case 1: y = ladder (c, x, md); break;
                    case 2: y = comb (c, x, md, reso); break;
                    default: y = formant (c, x, md, reso); break;
                }
                if (phase > 0.01)                                    // Phase: four all-pass stages at the cutoff mixed back in (notches that sweep with it)
                {
                    double ap = y;
                    for (int s = 0; s < 4; ++s) { const double v = ap - apK * apz[c][s]; const double o = apK * v + apz[c][s]; apz[c][s] = v; ap = o; }
                    y = y * (1.0 - 0.5 * phase) + ap * (0.5 * phase);
                }
                res[c] = y * ((haveGate && lpg > 0.001) ? (1.0 - lpg) + lpg * lpgOpen : 1.0);
            }
            out[0] = { res[0], res[1] };
        }

    private:
        double ota (int c, double x, int md)
        {
            const double v3 = x - ic2[c], v1 = a1 * ic1[c] + a2 * v3, v2 = ic2[c] + a2 * ic1[c] + a3 * v3;
            ic1[c] = 2.0 * v1 - ic1[c]; ic2[c] = 2.0 * v2 - ic2[c];
            const double lp = v2, bp = v1 * kSvf, hp = x - kSvf * v1 - v2;
            return md == 0 ? lp : md == 1 ? hp : md == 2 ? bp : lp + hp;
        }
        double ladder (int c, double x, int md)
        {
            // a zero-delay-feedback ladder: four one-pole stages y = G * in + (1 - G) * s, with the loop solved for the sample
            const double G2 = G * G, G4 = G2 * G2, om = 1.0 - G;
            const double sg = G * G2 * om * ls[c][0] + G2 * om * ls[c][1] + G * om * ls[c][2] + om * ls[c][3];
            const double y4lin = (G4 * x + sg) / (1.0 + kLad * G4);
            const double u = std::tanh (x - kLad * y4lin);
            double in_ = u, y[4];
            for (int s = 0; s < 4; ++s) { const double v = (in_ - ls[c][s]) * G; y[s] = v + ls[c][s]; ls[c][s] = y[s] + v; in_ = y[s]; }
            const double lp = y[3], hp = u - 4.0 * y[0] + 6.0 * y[1] - 4.0 * y[2] + y[3], bp = 4.0 * (y[1] - 2.0 * y[2] + y[3]) * 1.5;
            return md == 0 ? lp : md == 1 ? hp : md == 2 ? bp : lp + hp;
        }
        double comb (int c, double x, int md, double reso)
        {
            sk::Ring& fbr = c == 0 ? ringL : ringR; sk::Ring& ffr = c == 0 ? ffL : ffR;
            const double fbk = reso * 0.97;
            double y;
            if (md == 3) { y = x - (0.5 + 0.5 * reso) * ffr.read (combDelay); ffr.push (x); return y * 0.7; }   // feed-forward: notches at the harmonics
            double d = fbr.read (combDelay);
            if (md == 2) { const double damp = sk::lpCoef (std::max (300.0, fc * 2.0), sr); cdamp[c] = damp * cdamp[c] + (1.0 - damp) * d; d = cdamp[c]; }
            y = x + (md == 1 ? -fbk : fbk) * d;
            if (! std::isfinite (y)) y = 0.0;
            fbr.push (std::clamp (y, -8.0, 8.0));
            return y / (1.0 + fbk * 0.6);
        }
        double formant (int c, double x, int md, double reso)
        {
            // the vowels A E I O U (a tenor's three formants), moved up or down for the voice
            static const double F[5][3] = { { 650, 1080, 2650 }, { 400, 1700, 2600 }, { 290, 1870, 2800 }, { 400, 800, 2600 }, { 350, 600, 2700 } };
            static const double bank[4] = { 0.85, 1.0, 1.15, 1.3 };
            const double pos = param (0) * 4.0; const int i0 = std::clamp ((int) pos, 0, 3); const double fr = pos - i0;
            const double q = (3.0 + reso * 16.0), gains[3] = { 1.0, 0.6, 0.35 };
            double sum = 0.0;
            for (int f = 0; f < 3; ++f)
            {
                const double hz = std::min (sr * 0.45, (F[i0][f] + (F[i0 + 1][f] - F[i0][f]) * fr) * bank[md] * std::pow (2.0, 0.0));
                const double gg = std::tan (sk::pi * hz / sr), kk = 1.0 / q, aa1 = 1.0 / (1.0 + gg * (gg + kk)), aa2 = gg * aa1, aa3 = gg * aa2;
                const double v3 = x - fb[c][f][1], v1 = aa1 * fb[c][f][0] + aa2 * v3, v2 = fb[c][f][1] + aa2 * fb[c][f][0] + aa3 * v3;
                fb[c][f][0] = 2.0 * v1 - fb[c][f][0]; fb[c][f][1] = 2.0 * v2 - fb[c][f][1];
                sum += v1 * kk * gains[f];
            }
            return sum * 1.8;
        }
        double g = 0.1, a1 = 1.0, a2 = 0.0, a3 = 0.0, kSvf = 1.0, G = 0.1, kLad = 0.0, apK = 0.0, fc = 1000.0, combDelay = 48.0, env = 0.0, pingLeft = 0.0;
        double ic1[2] {}, ic2[2] {}, ls[2][4] {}, fb[2][3][2] {}, apz[2][4] {}, cdamp[2] {};
        sk::Ring ringL, ringR, ffL, ffR;
        int tick = 0; bool lastGate = false;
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
}
