#pragma once

// Conflagration utility modules, each after a eurorack module and simplified:
//   Ember     (Arcaico Invictus M.E.G.)   two envelopes: Cycle, AR or ASR, with end-of-cycle gates and a blend of the two.
//   Shroud    (Ritual Electronics Fascina) two linear VCAs with attenuverters, an anti-click slew and a gain that saturates or limits.
//   Gathering (After Later Bartender)      a four channel mixer with level, balance, two returns and two sends.
//   Bell      (a clock divider / multiplier).
//   Runes     (Malekko Varigate 4+)        a four channel, eight step sequencer: a gate and a (quantised) CV for each channel, glide per step.
//   Sigil     (Bela Gliss)                 a drawn waveform: loop it as an LFO, fire it as an envelope, hold it under a gate; draw it with the mouse.

#include "ConflagrationGraph.h"

namespace cfl
{
    //==========================================================================
    class EmberModule : public Module
    {
    public:
        const char* type() const override { return "ember"; }
        const char* title() const override { return "Ember"; }
        std::vector<PortDef> ins() const override { return { { "trigA", "Trig A", Sig::Gate }, { "trigB", "Trig B", Sig::Gate }, { "time", "Time CV", Sig::Control } }; }
        std::vector<PortDef> outs() const override
        {
            return { { "a", "Env A", Sig::Control }, { "eocA", "End A", Sig::Gate }, { "b", "Env B", Sig::Control }, { "eocB", "End B", Sig::Gate }, { "mix", "Blend", Sig::Control } };
        }
        static constexpr int kModes = 3;
        static inline const char* const kModeNames[kModes] = { "Cycle", "AR", "ASR" };
        std::vector<ParamDef> params() const override
        {
            return { { "modeA", "Mode A", 1.0f / 6.0f * 3.0f, kModeNames, kModes }, { "atkA", "Attack A", 0.3f }, { "decA", "Decay A", 0.45f },
                     { "modeB", "Mode B", 0.5f, kModeNames, kModes }, { "atkB", "Attack B", 0.2f }, { "decB", "Decay B", 0.6f },
                     { "blend", "Blend", 0.0f }, { "curve", "Curve", 0.5f }, { "depth", "Depth", 1.0f } };
        }
        void reset() override { e[0] = e[1] = {}; prevTrig[0] = prevTrig[1] = false; }
        static double timeOf (double v) { return 0.002 * std::pow (30000.0, v); }       // 2 ms .. 60 s

        void process (const Context&, const Val* in, Val* out) override
        {
            const double dt = 1.0 / sr, cvScale = std::pow (2.0, -3.0 * std::clamp (in[2].l, -1.0, 1.0));
            const double curve = std::pow (2.0, (param (7) - 0.5) * 4.0);
            double y[2];
            for (int k = 0; k < 2; ++k)
            {
                const bool high = in[k].l > 0.5, rise = high && ! prevTrig[k]; prevTrig[k] = high;
                const int mode = stepOf (param (k * 3), kModes);
                const double atk = timeOf (param (k * 3 + 1)) * cvScale, dec = timeOf (param (k * 3 + 2)) * cvScale;
                step (e[k], mode, atk, dec, rise, high, dt);
                y[k] = std::pow (std::clamp (e[k].x, 0.0, 1.0), curve);
            }
            const double b = param (6);
            const double dp = param (8);
            out[0] = { y[0] * dp, 0.0 }; out[2] = { y[1] * dp, 0.0 }; out[4] = { (y[0] * (1.0 - b) + y[1] * b) * dp, 0.0 };
            out[1] = { e[0].eoc > 0 ? 1.0 : 0.0, 0.0 }; out[3] = { e[1].eoc > 0 ? 1.0 : 0.0, 0.0 };
            for (auto& s : e) if (s.eoc > 0) --s.eoc;
        }
    private:
        struct Stage { double x = 0.0; int st = 0; int eoc = 0; };      // st: 0 idle, 1 attack, 2 sustain, 3 decay
        void step (Stage& s, int mode, double atk, double dec, bool rise, bool high, double dt)
        {
            if (rise) s.st = 1;
            if (mode == 0 && s.st == 0) s.st = 1;                            // a cycle runs by itself
            if (mode == 2 && ! high && (s.st == 1 || s.st == 2)) s.st = 3;   // ASR: letting go starts the decay
            if (s.st == 1)
            {
                s.x += dt / std::max (atk, 1.0e-4);
                if (s.x >= 1.0) { s.x = 1.0; s.st = (mode == 2 && high) ? 2 : 3; }
            }
            else if (s.st == 3)
            {
                s.x -= dt / std::max (dec, 1.0e-4);
                if (s.x <= 0.0) { s.x = 0.0; s.eoc = std::max (2, (int) (0.005 * sr)); s.st = mode == 0 ? 1 : 0; }
            }
        }
        Stage e[2]; bool prevTrig[2] { false, false };
    };

    //==========================================================================
    class ShroudModule : public Module
    {
    public:
        const char* type() const override { return "shroud"; }
        const char* title() const override { return "Shroud"; }
        std::vector<PortDef> ins() const override { return { { "in1", "In 1", Sig::Audio }, { "cv1", "CV 1", Sig::Control }, { "in2", "In 2", Sig::Audio }, { "cv2", "CV 2", Sig::Control } }; }
        std::vector<PortDef> outs() const override { return { { "out1", "Out 1", Sig::Audio }, { "out2", "Out 2", Sig::Audio } }; }
        static inline const char* const kClip[2] = { "Soft", "Hard" };
        std::vector<ParamDef> params() const override
        {
            return { { "att1", "CV 1", 1.0f }, { "att2", "CV 2", 1.0f }, { "level", "Level", 0.8f }, { "gain", "Gain", 0.0f }, { "clip", "Clip", 0.25f, kClip, 2 }, { "snap", "Snap", 0.6f } };
        }
        void reset() override { gs[0] = gs[1] = 0.0; fol = 0.0; }
        void process (const Context&, const Val* in, Val* out) override
        {
            const double tau = 0.0003 * std::pow (30.0, 1.0 - param (5)), a = std::exp (-1.0 / (tau * sr));
            const double lvl = 1.25 * param (2), boost = std::pow (10.0, 24.0 * param (3) / 20.0);
            const bool hard = stepOf (param (4), 2) == 1;
            for (int ch = 0; ch < 2; ++ch)
            {
                const Val x = (ch == 1 && ! connected (2)) ? in[0] : in[ch * 2];      // In 2 is In 1 until something is patched in
                const double att = param (ch) * 2.0 - 1.0;
                const double target = connected (ch * 2 + 1) ? in[ch * 2 + 1].l * att : 1.0;
                gs[ch] = a * gs[ch] + (1.0 - a) * target;                          // the anti-click: a fast slew on the gain
                double l = x.l * gs[ch] * lvl, r = x.r * gs[ch] * lvl;
                if (boost > 1.001) { l *= boost; r *= boost; if (hard) { l = std::clamp (l, -1.0, 1.0); r = std::clamp (r, -1.0, 1.0); } else { l = std::tanh (l); r = std::tanh (r); } }
                out[ch] = { l, r };
            }
        }
    private:
        double gs[2] { 0, 0 }, fol = 0.0;
    };

    //==========================================================================
    class GatheringModule : public Module
    {
    public:
        const char* type() const override { return "gathering"; }
        const char* title() const override { return "Gathering"; }
        std::vector<PortDef> ins() const override
        {
            return { { "in1", "1", Sig::Audio }, { "in2", "2", Sig::Audio }, { "in3", "3", Sig::Audio }, { "in4", "4", Sig::Audio }, { "retA", "Return A", Sig::Audio }, { "retB", "Return B", Sig::Audio } };
        }
        std::vector<PortDef> outs() const override { return { { "main", "Main", Sig::Audio }, { "sendA", "Send A", Sig::Audio }, { "sendB", "Send B", Sig::Audio } }; }
        std::vector<ParamDef> params() const override
        {
            return { { "l1", "Level 1", 0.8f }, { "l2", "Level 2", 0.8f }, { "l3", "Level 3", 0.8f }, { "l4", "Level 4", 0.8f },
                     { "p1", "Pan 1", 0.5f }, { "p2", "Pan 2", 0.5f }, { "p3", "Pan 3", 0.5f }, { "p4", "Pan 4", 0.5f },
                     { "sa", "Send A", 0.0f }, { "sb", "Send B", 0.0f } };
        }
        void process (const Context&, const Val* in, Val* out) override
        {
            double mL = 0, mR = 0, aL = 0, aR = 0, bL = 0, bR = 0;
            for (int i = 0; i < 4; ++i)
            {
                const double pan = param (4 + i) * 2.0 - 1.0, gl = pan > 0 ? 1.0 - pan : 1.0, gr = pan < 0 ? 1.0 + pan : 1.0;   // balance
                bL += in[i].l * gl; bR += in[i].r * gr;                                                                      // Send B is before the fader
                const double g = 1.25 * param (i);
                const double l = in[i].l * g * gl, r = in[i].r * g * gr;
                mL += l; mR += r; aL += l; aR += r;                                                                          // Send A is after it
            }
            const double sa = param (8), sb = param (9);
            out[0] = { mL + in[4].l + in[5].l, mR + in[4].r + in[5].r };
            out[1] = { aL * sa, aR * sa };
            out[2] = { bL * sb, bR * sb };
        }
    };

    //==========================================================================
    // Bell: the clock, divided and multiplied. A multiplied clock follows the speed of the last two ticks.
    class BellModule : public Module
    {
    public:
        const char* type() const override { return "bell"; }
        const char* title() const override { return "Bell"; }
        std::vector<PortDef> ins() const override { return { { "clock", "Clock", Sig::Clock }, { "reset", "Reset", Sig::Gate } }; }
        std::vector<PortDef> outs() const override
        {
            return { { "d2", "/2", Sig::Clock }, { "d3", "/3", Sig::Clock }, { "d4", "/4", Sig::Clock }, { "d8", "/8", Sig::Clock },
                     { "m2", "x2", Sig::Clock }, { "m3", "x3", Sig::Clock }, { "m4", "x4", Sig::Clock }, { "dn", "/N", Sig::Clock } };
        }
        std::vector<ParamDef> params() const override { return { { "n", "N", 0.3f }, { "swing", "Swing", 0.0f }, { "rate", "Rate", stepValue (0, 4), kRateNames, 4 } }; }
        void reset() override { k = 0; since = 0.0; period = 0.0; for (auto& f : fired) f[0] = f[1] = f[2] = f[3] = true; prevClock = prevReset = false; hc.reset(); }
        void process (const Context& c, const Val* in, Val* out) override
        {
            for (int o = 0; o < 8; ++o) out[o] = {};
            const double ck = connected (0) ? in[0].l : (hc.step (c, HostClock::perQuarterOf (param (2))) ? 1.0 : 0.0);        // no Clock patched: the host's beat
            const bool tick = ck > 0.5 && ! prevClock; prevClock = ck > 0.5;
            const bool rs = in[1].l > 0.5 && ! prevReset; prevReset = in[1].l > 0.5;
            if (rs) k = 0;
            const int divs[4] = { 2, 3, 4, 8 }, nDiv = 2 + (int) std::lround (param (0) * 14.0);
            since += 1.0;
            if (tick)
            {
                for (int i = 0; i < 4; ++i) if (k % divs[i] == 0) out[i].l = 1.0;
                if (k % nDiv == 0) out[7].l = 1.0;
                ++k;
                if (since > 4.0 && since < 20.0 * sr) period = since;
                since = 0.0;
                for (auto& f : fired) f[0] = f[1] = f[2] = f[3] = false;
                out[4].l = out[5].l = out[6].l = 1.0;
            }
            else if (period > 0.0 && since < period * 1.001)
            {
                const double sw = param (1) * 0.5;
                for (int m = 0; m < 3; ++m)
                {
                    const int n = m + 2;
                    for (int i = 1; i < n; ++i)
                        if (! fired[m][i] && since >= ((double) i + ((i & 1) ? sw : 0.0)) * period / (double) n) { fired[m][i] = true; out[4 + m].l = 1.0; }
                }
            }
        }
    private:
        long long k = 0; double since = 0.0, period = 0.0; bool fired[3][4] {}, prevClock = false, prevReset = false; HostClock hc;
    };

    //==========================================================================
    // Runes: four channels of eight steps. Each step has a value, a gate and a glide.
    class RunesModule : public Module
    {
    public:
        static constexpr int kCh = 4, kSteps = 8;
        RunesModule()
        {
            const float v[4][8] = { { 0.0f, 0.25f, 0.5f, 0.25f, 0.66f, 0.5f, 0.83f, 0.33f }, { 0.0f, 0.0f, 0.25f, 0.0f, 0.5f, 0.0f, 0.25f, 0.0f },
                                    { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f }, { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f } };
            const int g[4][8] = { { 1, 0, 1, 0, 1, 1, 1, 0 }, { 1, 0, 0, 0, 1, 0, 0, 1 }, { 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0 } };
            for (int c = 0; c < kCh; ++c) for (int s = 0; s < kSteps; ++s) { cv[c][s].store (v[c][s]); fl[c][s].store (g[c][s]); }
        }
        const char* type() const override { return "runes"; }
        const char* title() const override { return "Runes"; }
        std::vector<PortDef> ins() const override { return { { "clock", "Clock", Sig::Clock }, { "reset", "Reset", Sig::Gate } }; }
        std::vector<PortDef> outs() const override
        {
            return { { "g1", "Gate 1", Sig::Gate }, { "g2", "Gate 2", Sig::Gate }, { "g3", "Gate 3", Sig::Gate }, { "g4", "Gate 4", Sig::Gate },
                     { "c1", "CV 1", Sig::Control }, { "c2", "CV 2", Sig::Control }, { "c3", "CV 3", Sig::Control }, { "c4", "CV 4", Sig::Control } };
        }
        static inline const char* const kDirs[4] = { "Fwd", "Back", "Ping", "Rand" };
        static inline const char* const kScales[7] = { "Chrom", "Major", "Minor", "Penta", "Dorian", "Whole", "Free" };
        std::vector<ParamDef> params() const override
        {
            return { { "len", "Steps", 1.0f }, { "dir", "Order", 0.125f, kDirs, 4 }, { "scale", "Scale", stepValue (1, 7), kScales, 7 }, { "range", "Range", 0.34f },
                     { "glide", "Glide", 0.35f }, { "gate", "Gate", 0.5f }, { "rate", "Rate", stepValue (2, 4), kRateNames, 4 } };
        }
        void reset() override { pos = -1; ds = 1; for (auto& g : gateLeft) g = 0; for (auto& c : cvOut) c = 0.0; target[0] = target[1] = target[2] = target[3] = 0.0; prevClock = prevReset = false; since = 0.0; period = 0.0; rng.seed (99u); hc.reset(); }

        // the step data: edited by the window, read by the audio thread
        float stepValueAt (int c, int s) const { return cv[c][s].load (std::memory_order_relaxed); }
        void setStepValue (int c, int s, float v) { cv[c][s].store (std::clamp (v, 0.0f, 1.0f), std::memory_order_relaxed); }
        bool gateAt (int c, int s) const { return (fl[c][s].load (std::memory_order_relaxed) & 1) != 0; }
        bool glideAt (int c, int s) const { return (fl[c][s].load (std::memory_order_relaxed) & 2) != 0; }
        void setGateAt (int c, int s, bool on) { const int f = fl[c][s].load(); fl[c][s].store (on ? (f | 1) : (f & ~1)); }
        void setGlideAt (int c, int s, bool on) { const int f = fl[c][s].load(); fl[c][s].store (on ? (f | 2) : (f & ~2)); }
        int currentStep() const { return cur.load (std::memory_order_relaxed); }
        int lengthNow() const { return 1 + (int) std::lround (param (0) * 7.0); }

        std::string getText() const override
        {
            std::string s;
            for (int c = 0; c < kCh; ++c) for (int t = 0; t < kSteps; ++t) { s += std::to_string ((int) std::lround (cv[c][t].load() * 1000.0f)) + ":" + std::to_string (fl[c][t].load()) + " "; }
            return s;
        }
        void setText (const std::string& s) override
        {
            std::istringstream in (s);
            for (int c = 0; c < kCh; ++c) for (int t = 0; t < kSteps; ++t)
            {
                std::string tok; if (! (in >> tok)) return;
                const auto colon = tok.find (':'); if (colon == std::string::npos) continue;
                try { cv[c][t].store (std::clamp (std::stof (tok.substr (0, colon)) / 1000.0f, 0.0f, 1.0f)); fl[c][t].store (std::stoi (tok.substr (colon + 1)) & 3); } catch (...) {}
            }
        }

        void process (const Context& c, const Val* in, Val* out) override
        {
            since += 1.0;
            const double ck = connected (0) ? in[0].l : (hc.step (c, HostClock::perQuarterOf (param (6))) ? 1.0 : 0.0);        // no Clock patched: the host's beat
            const bool high = ck > 0.5, tick = high && ! prevClock; prevClock = high;
            const bool rs = in[1].l > 0.5 && ! prevReset; prevReset = in[1].l > 0.5;
            const int dir = stepOf (param (1), 4);
            if (rs) { pos = dir == 1 ? 0 : -1; ds = 1; }
            if (tick)
            {
                if (since > 4.0 && since < 20.0 * sr) period = since;
                since = 0.0;
                advance (dir);
                cur.store (pos, std::memory_order_relaxed);
                const int scale = stepOf (param (2), 7), octs = 1 + (int) (param (3) * 3.99);
                const double len = std::max (4.0, (0.05 + 0.9 * param (5)) * (period > 0.0 ? period : 0.25 * sr));
                for (int c = 0; c < kCh; ++c)
                {
                    if (gateAt (c, pos)) gateLeft[c] = (int) len;
                    target[c] = quantise (cv[c][pos].load() * (double) octs * 12.0, scale) / 24.0;
                    glideNow[c] = glideAt (c, pos);
                }
            }
            const double tg = 0.005 + 0.6 * param (4), a = 1.0 - std::exp (-1.0 / (tg * sr));
            for (int c = 0; c < kCh; ++c)
            {
                if (glideNow[c]) cvOut[c] += (target[c] - cvOut[c]) * a; else cvOut[c] = target[c];
                out[c] = { gateLeft[c] > 0 ? 1.0 : 0.0, 0.0 };
                if (gateLeft[c] > 0) --gateLeft[c];
                out[4 + c] = { cvOut[c], 0.0 };
            }
        }
    private:
        void advance (int dir)
        {
            const int len = lengthNow();
            if (dir == 0) pos = (pos + 1) % len;
            else if (dir == 1) pos = (pos - 1 + len) % len;
            else if (dir == 2)
            {
                if (len == 1) pos = 0;
                else { pos += ds; if (pos >= len) { pos = len - 2; ds = -1; } else if (pos < 0) { pos = 1; ds = 1; } }
            }
            else pos = rng.below (len);
            if (pos < 0 || pos >= len) pos = 0;
        }
        static double quantise (double semis, int scale)
        {
            if (scale >= 6) return semis;
            static const std::vector<int> sc[6] = { { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 }, { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 2, 4, 7, 9 }, { 0, 2, 3, 5, 7, 9, 10 }, { 0, 2, 4, 6, 8, 10 } };
            const double oct = std::floor (semis / 12.0), r = semis - oct * 12.0;
            double best = 12.0, bd = 1e9;
            for (int d : sc[scale]) { if (std::abs (r - d) < bd) { bd = std::abs (r - d); best = d; } }
            if (std::abs (r - 12.0) < bd) best = 12.0;
            return oct * 12.0 + best;
        }
        std::atomic<float> cv[kCh][kSteps]; std::atomic<int> fl[kCh][kSteps]; std::atomic<int> cur { -1 };
        int pos = -1, ds = 1, gateLeft[kCh] {}; double cvOut[kCh] {}, target[kCh] {}, since = 0.0, period = 0.0; bool glideNow[kCh] {}, prevClock = false, prevReset = false;
        sk::Rng rng; HostClock hc;
    };

    //==========================================================================
    // Sigil: a waveform you draw. Loop it, fire it once, or let a gate scrub it.
    class SigilModule : public Module
    {
    public:
        static constexpr int kPts = 96;
        SigilModule() { for (int i = 0; i < kPts; ++i) pts[i].store (0.5f + 0.5f * (float) std::sin (6.2831853 * (double) i / (double) kPts)); }
        const char* type() const override { return "sigil"; }
        const char* title() const override { return "Sigil"; }
        std::vector<PortDef> ins() const override { return { { "trig", "Trig", Sig::Gate }, { "rate", "Rate CV", Sig::Control } }; }
        std::vector<PortDef> outs() const override { return { { "curve", "Curve", Sig::Control }, { "touch", "Touch", Sig::Control }, { "end", "End", Sig::Gate } }; }
        static inline const char* const kModes[3] = { "Loop", "Once", "Gate" };
        std::vector<ParamDef> params() const override
        {
            return { { "time", "Time", 0.45f }, { "mode", "Mode", stepValue (0, 3), kModes, 3 }, { "scale", "Scale", 1.0f }, { "offset", "Offset", 0.5f }, { "smooth", "Smooth", 0.15f } };
        }
        void reset() override { phase = 0.0; running = false; prevTrig = false; y = 0.5; }
        static double secondsOf (double v) { return 0.05 * std::pow (1500.0, v); }          // 0.05 s .. 75 s

        float point (int i) const { return pts[std::clamp (i, 0, kPts - 1)].load (std::memory_order_relaxed); }
        void setPoint (int i, float v) { pts[std::clamp (i, 0, kPts - 1)].store (std::clamp (v, 0.0f, 1.0f), std::memory_order_relaxed); }
        void touch (float yv, bool down) { touchY.store (yv, std::memory_order_relaxed); touchDown.store (down, std::memory_order_relaxed); }
        float phaseNow() const { return (float) uiPhase.load (std::memory_order_relaxed); }

        std::string getText() const override
        {
            static const char* hex = "0123456789abcdef"; std::string s;
            for (int i = 0; i < kPts; ++i) { const int v = (int) std::lround (pts[i].load() * 255.0f); s += hex[v >> 4]; s += hex[v & 15]; }
            return s;
        }
        void setText (const std::string& s) override
        {
            auto h = [] (char c) { return c >= '0' && c <= '9' ? c - '0' : (c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1); };
            for (int i = 0; i < kPts && (size_t) (i * 2 + 1) < s.size(); ++i)
            {
                const int a = h (s[(size_t) i * 2]), b = h (s[(size_t) i * 2 + 1]);
                if (a >= 0 && b >= 0) pts[i].store ((float) (a * 16 + b) / 255.0f);
            }
        }

        void process (const Context&, const Val* in, Val* out) override
        {
            const int mode = stepOf (param (1), 3);
            const double speed = std::pow (2.0, 3.0 * std::clamp (in[1].l, -1.0, 1.0)) / (secondsOf (param (0)) * sr);
            const bool high = in[0].l > 0.5, rise = high && ! prevTrig; prevTrig = high;
            double endPulse = 0.0;
            if (mode == 0) { if (rise) phase = 0.0; phase += speed; if (phase >= 1.0) { phase -= 1.0; endPulse = 1.0; } }
            else if (mode == 1)
            {
                if (rise) { phase = 0.0; running = true; }
                if (running) { phase += speed; if (phase >= 1.0) { phase = 1.0; running = false; endPulse = 1.0; } }
            }
            else { if (high) { phase += speed; if (phase >= 1.0) { phase -= 1.0; endPulse = 1.0; } } }
            uiPhase.store (phase, std::memory_order_relaxed);
            const double fp = std::clamp (phase, 0.0, 1.0) * (double) (kPts - 1);
            const int i0 = (int) fp, i1 = std::min (i0 + 1, kPts - 1); const double fr = fp - i0;
            const double v = pts[i0].load (std::memory_order_relaxed) * (1.0 - fr) + pts[i1].load (std::memory_order_relaxed) * fr;
            const double sm = std::exp (-1.0 / ((0.0005 + 0.2 * param (4)) * sr));
            y = sm * y + (1.0 - sm) * v;
            out[0] = { std::clamp ((y * 2.0 - 1.0) * param (2) + (param (3) * 2.0 - 1.0), -1.0, 1.0), 0.0 };
            out[1] = { touchDown.load (std::memory_order_relaxed) ? (double) touchY.load (std::memory_order_relaxed) * 2.0 - 1.0 : 0.0, 0.0 };
            out[2] = { endPulse, 0.0 };
        }
    private:
        std::atomic<float> pts[kPts]; std::atomic<float> touchY { 0.5f }; std::atomic<bool> touchDown { false }; std::atomic<double> uiPhase { 0.0 };
        double phase = 0.0, y = 0.5; bool running = false, prevTrig = false;
    };

    //==========================================================================
    // Atten and Invert: two tiny cards for between modules. Atten turns a control or gate signal down; Invert turns it over (a gate becomes its opposite).
    class AttenModule : public Module
    {
    public:
        const char* type() const override { return "atten"; }
        const char* title() const override { return "Atten"; }
        std::vector<PortDef> ins() const override { return { { "in", "In", Sig::Control } }; }
        std::vector<PortDef> outs() const override { return { { "out", "Out", Sig::Control } }; }
        std::vector<ParamDef> params() const override { return { { "amount", "Amount", 0.5f } }; }
        void process (const Context&, const Val* in, Val* out) override { out[0] = { in[0].l * param (0), 0.0 }; }
    };

    class InvertModule : public Module
    {
    public:
        const char* type() const override { return "invert"; }
        const char* title() const override { return "Invert"; }
        std::vector<PortDef> ins() const override { return { { "in", "In", Sig::Control } }; }
        std::vector<PortDef> outs() const override { return { { "out", "Out", Sig::Control } }; }
        static inline const char* const kModes[2] = { "CV", "Gate" };
        std::vector<ParamDef> params() const override { return { { "mode", "Mode", 0.25f, kModes, 2 } }; }
        void process (const Context&, const Val* in, Val* out) override
        {
            out[0] = { stepOf (param (0), 2) == 1 ? (in[0].l > 0.5 ? 0.0 : 1.0) : -in[0].l, 0.0 };     // CV: turned over; Gate: on becomes off
        }
    };
}
